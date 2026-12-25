#include "errand.hpp"

#include <zengine/words.hpp>

#include <mutex>
#include <thread>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace terminal {

struct Errand::Impl {
  std::mutex m;
  std::vector<std::string> lines;
  std::optional<unsigned long> code;
  std::function<void()> news;
  HANDLE to = nullptr;
};

Errand::Errand(std::string what, const Start& line, const std::filesystem::path& folder, bool hears)
    : _what(std::move(what)), _(std::make_shared<Impl>()) {
  SECURITY_ATTRIBUTES handed{sizeof handed, nullptr, TRUE};
  HANDLE read = nullptr, write = nullptr;
  ::CreatePipe(&read, &write, &handed, 0);
  ::SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0);
  HANDLE nothing = nullptr;
  if (hears) ::CreatePipe(&nothing, &_->to, &handed, 1 << 16), ::SetHandleInformation(_->to, HANDLE_FLAG_INHERIT, 0);
  else nothing = ::CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &handed, OPEN_EXISTING, 0, nullptr);
  // Only these are handed on, whatever else in this program could be.
  HANDLE those[] = {write, nothing};
  SIZE_T room = 0;
  ::InitializeProcThreadAttributeList(nullptr, 1, 0, &room);
  std::vector<char> list(room);
  STARTUPINFOEXW how{};
  how.StartupInfo.cb = sizeof how;
  how.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
  how.StartupInfo.hStdInput = nothing, how.StartupInfo.hStdOutput = how.StartupInfo.hStdError = write;
  how.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(list.data());
  ::InitializeProcThreadAttributeList(how.lpAttributeList, 1, 0, &room);
  ::UpdateProcThreadAttribute(how.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, those, sizeof those, nullptr, nullptr);
  PROCESS_INFORMATION made{};
  std::wstring own = line;
  const BOOL ok = ::CreateProcessW(nullptr, own.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr,
                                   folder.empty() ? nullptr : folder.c_str(), &how.StartupInfo, &made);
  const DWORD error = ::GetLastError();
  ::DeleteProcThreadAttributeList(how.lpAttributeList);
  ::CloseHandle(write), ::CloseHandle(nothing);
  if (!ok) {
    ::CloseHandle(read);
    _->lines.push_back("it could not be started: Windows' error " + std::to_string(error));
    _->code = 1;
    return;
  }
  ::CloseHandle(made.hThread);
  std::thread([state = _, read, process = made.hProcess] {
    std::string rest;
    const auto keep = [&](std::string s) {
      if (!s.empty() && s.back() == '\r') s.pop_back();
      std::lock_guard lock(state->m);
      if (state->lines.size() < 5000) state->lines.push_back(zen::detail::whole_text(s));
      if (state->news) state->news();
    };
    char bytes[4096];
    for (DWORD n = 0; ::ReadFile(read, bytes, sizeof bytes, &n, nullptr) && n > 0;) {
      rest.append(bytes, n);
      for (std::size_t end; (end = rest.find('\n')) != std::string::npos; rest.erase(0, end + 1)) keep(rest.substr(0, end));
    }
    if (!rest.empty()) keep(rest);
    // What it started may hold the pipe longer than it lives, and the other way about.
    ::WaitForSingleObject(process, INFINITE);
    DWORD code = 1;
    ::GetExitCodeProcess(process, &code);
    ::CloseHandle(process), ::CloseHandle(read);
    std::lock_guard lock(state->m);
    state->code = code;
    if (state->news) state->news();
  }).detach();
}
Errand::~Errand() {
  std::lock_guard lock(_->m);
  _->news = nullptr;
  if (_->to) ::CloseHandle(std::exchange(_->to, nullptr));
}
void Errand::tell(const std::string& row) {
  const std::string all = row + "\n";
  DWORD wrote = 0;
  if (_->to) ::WriteFile(_->to, all.data(), DWORD(all.size()), &wrote, nullptr);
}
void Errand::on_news(std::function<void()> what) {
  std::lock_guard lock(_->m);
  _->news = std::move(what);
}

std::vector<std::string> Errand::said() {
  std::lock_guard lock(_->m);
  return std::exchange(_->lines, {});
}
std::optional<unsigned long> Errand::ended() {
  std::lock_guard lock(_->m);
  return _->lines.empty() ? _->code : std::nullopt;
}

} // namespace terminal
