#include "program.hpp"
#include "desk_door.hpp"
#include "line_words.hpp"
#include "shell_says.hpp"

#include <zengine/assets.hpp>

#include <algorithm>
#include <condition_variable>
#include <cwchar>
#include <mutex>
#include <thread>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace terminal {

namespace {
constexpr std::size_t most_held = 1024 * 1024;
constexpr std::size_t most_typed = 4 * 1024 * 1024; ///< and not read by the program: then no more is taken
void close(HANDLE& h) {
  if (h && h != INVALID_HANDLE_VALUE) ::CloseHandle(h);
  h = nullptr;
}
} // namespace

struct Program::Impl {
  std::string trouble;
  std::function<void()> wake;
  HPCON console = nullptr;
  HANDLE process = nullptr, job = nullptr, output = nullptr, input = nullptr;
  DWORD id = 0;

  mutable std::mutex m; // all below
  std::condition_variable room, typed_some;
  std::string held, typed;
  bool over = false, stop = false;
  std::optional<unsigned long> code;
  int columns = 0, rows = 0;

  std::thread reads, writes, waits;

  void read_all() {
    std::vector<char> bytes(64 * 1024);
    DWORD n = 0;
    while (::ReadFile(output, bytes.data(), DWORD(bytes.size()), &n, nullptr) && n > 0) {
      std::unique_lock lock(m);
      room.wait(lock, [&] { return held.size() < most_held || stop; });
      if (!stop) held.append(bytes.data(), n); // else it is only read, so that the console can end
      lock.unlock();
      if (wake) wake();
    }
    {
      std::lock_guard lock(m);
      over = true;
    }
    if (wake) wake();
  }
  void write_all() {
    std::unique_lock lock(m);
    while (true) {
      typed_some.wait(lock, [&] { return stop || !typed.empty(); });
      if (stop) return;
      const std::string now = std::exchange(typed, {});
      lock.unlock();
      for (std::size_t at = 0; at < now.size();) {
        DWORD n = 0;
        if (!::WriteFile(input, now.data() + at, DWORD(now.size() - at), &n, nullptr) || n == 0) return;
        at += n;
      }
      lock.lock();
    }
  }
};

Program::Program(const Start& line, int columns, int rows, const std::filesystem::path& folder, std::function<void()> wake, Door* door)
    : _(std::make_unique<Impl>()) {
  Impl& p = *_;
  p.wake = std::move(wake), p.columns = columns, p.rows = rows;
  HANDLE in_read = nullptr, out_write = nullptr;
  const auto fail = [&](const char* what, DWORD error) {
    p.trouble = std::string(what) + ": Windows' error " + std::to_string(error);
    close(in_read), close(out_write);
  };
  if (!::CreatePipe(&in_read, &p.input, nullptr, 0) || !::CreatePipe(&p.output, &out_write, nullptr, 0)) {
    fail("no pipe could be made", ::GetLastError());
    return;
  }
  const HRESULT made = ::CreatePseudoConsole({SHORT(columns), SHORT(rows)}, in_read, out_write, 0, &p.console);
  if (FAILED(made)) {
    p.console = nullptr, fail("Windows gave no pseudo console", DWORD(made));
    return;
  }
  close(in_read), close(out_write); // the console has its own

  p.job = ::CreateJobObjectW(nullptr, nullptr);
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
  limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  ::SetInformationJobObject(p.job, JobObjectExtendedLimitInformation, &limits, sizeof limits);

  SIZE_T room = 0;
  ::InitializeProcThreadAttributeList(nullptr, 3, 0, &room);
  std::vector<char> list(room);
  STARTUPINFOEXW how{};
  how.StartupInfo.cb = sizeof how;
  how.StartupInfo.dwFlags = STARTF_USESTDHANDLES; // none of ours: else a program could be given this one's
  how.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(list.data());
  ::InitializeProcThreadAttributeList(how.lpAttributeList, 3, 0, &room);
  ::UpdateProcThreadAttribute(how.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, p.console, sizeof p.console, nullptr, nullptr);
  // In the job from its first instruction: nothing it starts is outside.
  ::UpdateProcThreadAttribute(how.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST, &p.job, sizeof p.job, nullptr, nullptr);
  // A door's far ends go to this program by name, and nothing else of this one's does. No other is told that there is one,
  // whatever stood around this one as it was started.
  HANDLE given[2] = {};
  std::wstring around;
  if (wchar_t* const all = ::GetEnvironmentStringsW()) {
    for (const wchar_t* at = all; *at; at += std::wcslen(at) + 1)
      if (_wcsnicmp(at, L"WEAVEROS_DOOR=", 14) != 0) around.append(at, std::wcslen(at) + 1);
    ::FreeEnvironmentStringsW(all);
  }
  if (door && door->far_end(0) && door->far_end(1)) {
    for (int i = 0; i < 2; ++i) given[i] = reinterpret_cast<HANDLE>(door->far_end(i));
    ::UpdateProcThreadAttribute(how.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, given, sizeof given, nullptr, nullptr);
    around += L"WEAVEROS_DOOR=" + std::to_wstring(door->far_end(0)) + L" " + std::to_wstring(door->far_end(1)) + L'\0';
  }
  around += L'\0';
  PROCESS_INFORMATION process{};
  std::wstring own = line;
  const BOOL ok = ::CreateProcessW(nullptr, own.data(), nullptr, nullptr, given[0] != nullptr, EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT, around.data(),
                                   folder.empty() ? nullptr : folder.c_str(), &how.StartupInfo, &process);
  const DWORD error = ::GetLastError();
  ::DeleteProcThreadAttributeList(how.lpAttributeList);
  if (door) door->given();
  if (!ok) {
    fail("it could not be started", error);
    return;
  }
  ::CloseHandle(process.hThread);
  p.process = process.hProcess, p.id = process.dwProcessId;

  p.reads = std::thread([&p] { p.read_all(); });
  p.writes = std::thread([&p] { p.write_all(); });
  p.waits = std::thread([&p] {
    ::WaitForSingleObject(p.process, INFINITE);
    DWORD code = 0;
    ::GetExitCodeProcess(p.process, &code);
    HPCON console = nullptr;
    {
      std::lock_guard lock(p.m);
      p.code = code;
      console = std::exchange(p.console, nullptr);
    }
    // The console writes out what it still has and ends, and with it the reading.
    if (console) ::ClosePseudoConsole(console);
    if (p.wake) p.wake();
  });
}

Program::~Program() {
  Impl& p = *_;
  {
    std::lock_guard lock(p.m);
    p.stop = true;
  }
  p.room.notify_all(), p.typed_some.notify_all();
  close(p.job); // the program, and all it started
  if (p.waits.joinable()) p.waits.join();
  if (p.console) ::ClosePseudoConsole(p.console); // it was never started
  if (p.input) ::CancelIoEx(p.input, nullptr);
  close(p.input);
  if (p.writes.joinable()) p.writes.join();
  if (p.reads.joinable()) p.reads.join();
  close(p.output), close(p.process);
}

const std::string& Program::trouble() const { return _->trouble; }
unsigned long Program::process() const { return _->id; }

bool Program::alone() const {
  JOBOBJECT_BASIC_ACCOUNTING_INFORMATION all{};
  return _->job && ::QueryInformationJobObject(_->job, JobObjectBasicAccountingInformation, &all, sizeof all, nullptr) && all.ActiveProcesses == 1;
}
std::filesystem::path Program::in() const { return {}; }

std::string Program::take(std::size_t most) {
  std::string out;
  {
    std::lock_guard lock(_->m);
    if (_->held.size() <= most) out.swap(_->held);
    else out = _->held.substr(0, most), _->held.erase(0, most);
  }
  if (!out.empty()) _->room.notify_all();
  return out;
}
void Program::type(std::string_view bytes) {
  if (bytes.empty()) return;
  {
    std::lock_guard lock(_->m);
    if (_->typed.size() + bytes.size() > most_typed) return;
    _->typed += bytes;
  }
  _->typed_some.notify_all();
}
void Program::resize(int columns, int rows) {
  std::lock_guard lock(_->m);
  if (!_->console || (columns == _->columns && rows == _->rows)) return;
  _->columns = columns, _->rows = rows;
  ::ResizePseudoConsole(_->console, {SHORT(columns), SHORT(rows)});
}
std::optional<unsigned long> Program::ended() const {
  std::lock_guard lock(_->m);
  if (!_->trouble.empty()) return 1;
  return _->over && _->held.empty() ? _->code : std::nullopt;
}

// ---- what is started, and finding it ----

Start start_of(const std::filesystem::path& program, const std::vector<std::string>& words) {
  Start line = L"\"" + program.wstring() + L"\"";
  for (const std::string& each : words) {
    line += L" \""; // as Windows' own programs take a line apart
    std::size_t slashes = 0;
    for (const wchar_t c : zen::detail::path_of(each).wstring()) {
      if (c == L'"') line.append(slashes + 1, L'\\');
      slashes = c == L'\\' ? slashes + 1 : 0;
      line += c;
    }
    line.append(slashes, L'\\');
    line += L'"';
  }
  return line;
}
std::string shown(const Start& start) { return zen::detail::utf8(std::filesystem::path(start)); }

Start shell_of(const std::string& word) {
  wchar_t system[MAX_PATH] = {};
  ::GetSystemDirectoryW(system, MAX_PATH);
  const Start line = L"\"" + std::wstring(system) + L"\\WindowsPowerShell\\v1.0\\powershell.exe\" -NoLogo";
  if (word.empty()) return line;
  // After the person's own profile, as `-Command` comes after that. It takes its words apart as other programs do.
  return start_of({}, {"-NoExit", "-Command", powershell_says(word)}).replace(0, 2, line);
}

void renew_path() {
  const auto said = [](HKEY of, const wchar_t* key) {
    wchar_t out[16384] = {};
    DWORD size = sizeof out;
    return ::RegGetValueW(of, key, L"Path", RRF_RT_REG_SZ, nullptr, out, &size) == ERROR_SUCCESS ? zen::detail::utf8(std::filesystem::path(out)) : std::string{};
  };
  wchar_t now[32767] = {};
  const DWORD n = ::GetEnvironmentVariableW(L"PATH", now, 32767);
  const std::string path = n < 32767 ? zen::detail::utf8(std::filesystem::path(std::wstring(now, n))) : std::string{};
  if (path.empty()) return;
  const std::string more = with_folders_of(path, {said(HKEY_CURRENT_USER, L"Environment"), said(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment")});
  if (more != path) ::SetEnvironmentVariableW(L"PATH", zen::detail::path_of(more).c_str());
}

Found find_program(const std::string& command, const std::filesystem::path& folder) {
  const std::vector<Word> words = words_of(command);
  if (words.empty()) return {{}, "there is no program in it", {}};
  const std::string& name = words.front().text;
  const std::wstring rest = zen::detail::path_of(command.substr(words.front().end)).wstring();
  std::wstring wanted = zen::detail::path_of(name).wstring();
  std::ranges::replace(wanted, L'/', L'\\');
  const std::wstring where = folder.wstring();
  wchar_t found[4096] = {};
  // Not first in the folder it runs in, as Windows' older shell looks: a file dropped there would be it.
  const auto look = [&](const wchar_t* ending) -> bool {
    const bool path = wanted.find(L'\\') != std::wstring::npos;
    const std::wstring whole = path && std::filesystem::path(wanted).is_relative() ? (folder / wanted).lexically_normal().wstring() : wanted;
    return ::SearchPathW(nullptr, whole.c_str(), ending, 4096, found, nullptr) > 0 && !(::GetFileAttributesW(found) & FILE_ATTRIBUTE_DIRECTORY);
  };
  const bool has_ending = std::filesystem::path(wanted).has_extension();
  bool got = has_ending && look(nullptr);
  for (const wchar_t* ending : {L".exe", L".com", L".cmd", L".bat"}) got = got || look(ending);
  if (!got)
    return {{}, "Windows finds no program called '" + name + "'", "run wsl " + command + "   if it is one of Linux's"};
  std::wstring program = found, ending = std::filesystem::path(program).extension().wstring();
  std::ranges::transform(ending, ending.begin(), [](wchar_t c) { return wchar_t(::towlower(c)); });
  if (ending == L".cmd" || ending == L".bat") {
    // cmd reads its words anew, and some letters are commands to it: only plain ones go through.
    if (rest.find_first_of(L"&|<>^%!\"") != std::wstring::npos)
      return {{}, "'" + name + "' is a batch file, and its words may not hold & | < > ^ % ! or quotes", {}};
    return {L"cmd.exe /d /c \"\"" + program + L"\"" + rest + L"\"", {}, {}};
  }
  if (ending != L".exe" && ending != L".com") return {{}, "'" + name + "' is a file, and no program", {}};
  return {L"\"" + program + L"\"" + rest, {}, {}};
}

} // namespace terminal
