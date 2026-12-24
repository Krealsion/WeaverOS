#include "system.hpp"

#include <small.hpp>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <windows.h>

#include <aclapi.h>
#include <sddl.h>
#include <userenv.h>

#include <algorithm>
#include <format>
#include <fstream>

namespace keeper {

using living::utf8;

const char* const system_name = "Windows";

namespace {
HANDLE handle(std::intptr_t h) { return reinterpret_cast<HANDLE>(h); }
} // namespace

// ---- processes ----

Process::Process(unsigned long id) : _id(id) {
  if (const HANDLE h = ::OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id)) _h = reinterpret_cast<std::intptr_t>(h);
}
Process::~Process() {
  if (_h != none) ::CloseHandle(handle(_h));
}
std::string Process::program() const {
  wchar_t f[2000];
  DWORD n = 2000;
  if (_h == none || !::QueryFullProcessImageNameW(handle(_h), 0, f, &n)) return {};
  std::string name = utf8(fs::path(std::wstring(f, n)).filename());
  std::ranges::transform(name, name.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; });
  return name;
}
bool Process::alive() const { return _h != none && ::WaitForSingleObject(handle(_h), 0) == WAIT_TIMEOUT; }
std::string Process::began() const {
  FILETIME at{}, end, kernel, user;
  if (_h == none || !::GetProcessTimes(handle(_h), &at, &end, &kernel, &user)) return {};
  return std::to_string(std::uint64_t(at.dwHighDateTime) << 32 | at.dwLowDateTime);
}
std::int64_t Process::began_at() const {
  const std::string at = began(); // in tenths of a millionth of a second, since 1601
  return at.empty() ? 0 : std::int64_t(std::stoull(at) / 10'000'000) - 11'644'473'600;
}
unsigned long Process::wait() const {
  DWORD code = 1;
  if (_h != none) ::WaitForSingleObject(handle(_h), INFINITE), ::GetExitCodeProcess(handle(_h), &code);
  return code;
}

void Process::end() const {
  if (const HANDLE h = alive() ? ::OpenProcess(PROCESS_TERMINATE, FALSE, _id) : nullptr) ::TerminateProcess(h, 1), ::CloseHandle(h);
}

namespace {
const char* meaning(unsigned long code) {
  switch (code) {
  case 0xC0000005: return "an access violation";
  case 0xC0000409: return "a fail-fast (a stack buffer overrun, or std::terminate)";
  case 0xC00000FD: return "a stack overflow";
  case 0xC0000374: return "a corrupted heap";
  case 0xC0000135: return "a missing DLL";
  case 0xC0000142: return "a DLL that failed to start";
  case 0x40010004: return "being killed (debugger or task manager)";
  case 0xC000013A: return "Ctrl+C";
  case 1: return "its own failure (its log says what)";
  default: return "a cause its code does not name";
  }
}
} // namespace

std::string named(unsigned long code, bool silent) {
  if (code == 1 && silent) return "code 1: it was killed (taskkill /F ends a program with 1), or failed naming no trouble";
  return code > 255 ? std::format("code 0x{:x}: {}", code, meaning(code)) : std::format("code {}: {}", code, meaning(code));
}

fs::path own_program() {
  wchar_t me[4096] = {};
  ::GetModuleFileNameW(nullptr, me, 4096);
  return me;
}
unsigned long own_number() { return ::GetCurrentProcessId(); }
void speak_utf8() { ::SetConsoleOutputCP(CP_UTF8); }

bool hold(const fs::path& file) {
  // Whoever holds its first byte; others may read it.
  const HANDLE lock = ::CreateFileW(file.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr);
  return lock != INVALID_HANDLE_VALUE && ::LockFile(lock, 0, 0, 1, 0);
}

bool held(const fs::path& file) {
  // A session lets nobody open its own, and it is gone with the session.
  const HANDLE its = ::CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
  if (its == INVALID_HANDLE_VALUE) return ::GetLastError() == ERROR_SHARING_VIOLATION;
  char first = 0;
  DWORD n = 0;
  const bool locked = !::ReadFile(its, &first, 1, &n, nullptr) && ::GetLastError() == ERROR_LOCK_VIOLATION; // as `hold` does it
  ::CloseHandle(its);
  return locked;
}

// ---- starting one ----

namespace {

std::wstring quoted(const std::wstring& a) {
  std::wstring out = L"\"";
  std::size_t slashes = 0;
  for (const wchar_t c : a) {
    if (c == L'"') out.append(slashes + 1, L'\\');
    slashes = c == L'\\' ? slashes + 1 : 0;
    out += c;
  }
  return out.append(slashes, L'\\') + L"\"";
}

std::wstring line_of(const fs::path& program, const std::vector<std::string>& words) {
  std::wstring line = quoted(program.wstring());
  for (const std::string& a : words) line += L" " + quoted(living::path_of(a).wstring());
  return line;
}

/// The person's environment as Windows has it, and not what the program that asks was given: a session lives longer than
/// that one, and is not to be other for having been started from a shell with words of its own.
struct TheirEnvironment {
  void* block = nullptr;
  TheirEnvironment() {
    HANDLE token = nullptr;
    if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY | TOKEN_DUPLICATE, &token)) return;
    if (!::CreateEnvironmentBlock(&block, token, FALSE)) block = nullptr;
    ::CloseHandle(token);
  }
  ~TheirEnvironment() {
    if (block) ::DestroyEnvironmentBlock(block);
  }
};

} // namespace

unsigned long started(const fs::path& program, const std::vector<std::string>& words, const fs::path& folder, const fs::path& into, std::string* why) {
  std::wstring line = line_of(program, words);
  SECURITY_ATTRIBUTES handed{sizeof handed, nullptr, TRUE};
  const HANDLE out = ::CreateFileW(into.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, &handed, OPEN_ALWAYS, 0, nullptr);
  const HANDLE nothing = ::CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &handed, OPEN_EXISTING, 0, nullptr);
  STARTUPINFOW how{sizeof how};
  how.dwFlags = STARTF_USESTDHANDLES, how.hStdInput = nothing, how.hStdOutput = how.hStdError = out;
  PROCESS_INFORMATION made{};
  const BOOL ok = ::CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, folder.c_str(), &how, &made);
  if (!ok) *why = std::format("Windows' error {}", ::GetLastError());
  ::CloseHandle(out), ::CloseHandle(nothing);
  if (ok) ::CloseHandle(made.hThread), ::CloseHandle(made.hProcess);
  return ok ? made.dwProcessId : 0;
}

unsigned long started_apart(const fs::path& program, const std::vector<std::string>& words, const fs::path& folder, std::string* why) {
  // As any program starts another. On Windows that one goes on when this one ends, but for one thing: a program may be held
  // in a job, which ends with whoever made it, and all that is started in there with it. A job that lets go is left; Windows
  // puts some programs into one of those when they are opened with a double-click. One that does not is an agent's shell.
  BOOL held = FALSE;
  (void)::IsProcessInJob(::GetCurrentProcess(), nullptr, &held);
  const TheirEnvironment theirs;
  std::wstring line = line_of(program, words);
  STARTUPINFOW how{sizeof how};
  PROCESS_INFORMATION made{};
  const DWORD flags = CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP | (theirs.block ? CREATE_UNICODE_ENVIRONMENT : 0);
  const auto start = [&](DWORD more) { return ::CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, flags | more, theirs.block, folder.c_str(), &how, &made); };
  BOOL ok = start(held ? CREATE_BREAKAWAY_FROM_JOB : 0);
  if (!ok && held && ::GetLastError() == ERROR_ACCESS_DENIED) {
    // For the person's own session that is a no. A check, and an agent for a session of its own, say that they know.
    wchar_t knows[8];
    if (::GetEnvironmentVariableW(L"WEAVEROS_MAY_END_WITH_ME", knows, 8) == 0)
      return *why = "what this was started from, such as an agent's shell, holds on to all that is started in it, and would end the session with itself. "
                    "Open WeaverOS from the Start menu, or type `start` in its window", 0;
    ok = start(0);
  }
  if (!ok) return *why = std::format("Windows' error {}", ::GetLastError()), 0;
  ::CloseHandle(made.hThread), ::CloseHandle(made.hProcess);
  return made.dwProcessId;
}

// ---- a port, and another account ----

int free_port(int first) {
  WSADATA data;
  if (::WSAStartup(MAKEWORD(2, 2), &data) != 0) return first;
  int found = first;
  for (int port = first; port < first + 100; ++port) {
    const SOCKET s = ::socket(AF_INET, SOCK_STREAM, 0);
    const BOOL alone = TRUE;
    ::setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&alone), sizeof alone);
    sockaddr_in at{};
    at.sin_family = AF_INET, at.sin_port = ::htons(u_short(port)), at.sin_addr.s_addr = ::htonl(INADDR_LOOPBACK);
    const bool ok = ::bind(s, reinterpret_cast<const sockaddr*>(&at), sizeof at) == 0;
    ::closesocket(s);
    if (ok) {
      found = port;
      break;
    }
  }
  ::WSACleanup();
  return found;
}

namespace {
/// Open this to the system, to this account and to that one, which may do no more than `may`, and to nobody else. What is
/// made in a folder later is as open as the folder (`inherited`). Nothing when it is so, or why not.
std::string open_to(const fs::path& what, BYTE* theirs, DWORD may, bool inherited) {
  BYTE ours[SECURITY_MAX_SID_SIZE], system[SECURITY_MAX_SID_SIZE];
  {
    HANDLE token = nullptr;
    BYTE user[300];
    DWORD n = 0, m = SECURITY_MAX_SID_SIZE;
    const bool ok = ::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &token) && ::GetTokenInformation(token, TokenUser, user, sizeof user, &n) &&
                    ::CopySid(SECURITY_MAX_SID_SIZE, ours, reinterpret_cast<TOKEN_USER*>(user)->User.Sid) && ::CreateWellKnownSid(WinLocalSystemSid, nullptr, system, &m);
    if (token) ::CloseHandle(token);
    if (!ok) return "Windows would not say who you are";
  }
  EXPLICIT_ACCESSW all[3] = {};
  DWORD rows = 0;
  const auto let = [&](BYTE* sid, DWORD access) {
    EXPLICIT_ACCESSW& e = all[rows++];
    e.grfAccessPermissions = access, e.grfAccessMode = SET_ACCESS, e.grfInheritance = inherited ? SUB_CONTAINERS_AND_OBJECTS_INHERIT : NO_INHERITANCE;
    e.Trustee.TrusteeForm = TRUSTEE_IS_SID, e.Trustee.ptstrName = reinterpret_cast<LPWSTR>(sid);
  };
  let(system, FILE_ALL_ACCESS), let(ours, FILE_ALL_ACCESS);
  if (!::EqualSid(ours, theirs)) let(theirs, may);
  PACL list = nullptr;
  std::wstring at = what.wstring();
  const DWORD made = ::SetEntriesInAclW(rows, all, nullptr, &list);
  const DWORD closed = made == ERROR_SUCCESS ? ::SetNamedSecurityInfoW(at.data(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, nullptr, nullptr, list, nullptr) : made;
  if (list) ::LocalFree(list);
  return closed == ERROR_SUCCESS ? std::string() : std::format("Windows would not close {} to others (error {})", utf8(what), closed);
}
bool look_up(const std::string& account, BYTE* sid) {
  DWORD n = SECURITY_MAX_SID_SIZE, m = 300;
  wchar_t domain[300];
  SID_NAME_USE use{};
  return ::LookupAccountNameW(nullptr, living::path_of(account).c_str(), sid, &n, domain, &m, &use) && use == SidTypeUser;
}
} // namespace

std::optional<fs::path> shown_to(const std::string& account, const fs::path& folder, std::string* why) {
  BYTE theirs[SECURITY_MAX_SID_SIZE];
  if (!look_up(account, theirs)) return *why = "Windows knows no account '" + account + "'", std::nullopt;
  std::error_code bad;
  fs::remove_all(folder, bad); // it may have been another account's
  fs::create_directories(folder, bad);
  if (*why = open_to(folder, theirs, FILE_GENERIC_READ | FILE_GENERIC_EXECUTE, true); !why->empty()) return fs::remove_all(folder, bad), std::nullopt;
  return folder;
}

std::optional<fs::path> hand_to(const std::string& account, const fs::path& folder, const std::string& name, const std::string& words, std::string* why) {
  const fs::path to = folder / name;
  // Whose it is to be, before anything is made.
  BYTE theirs[SECURITY_MAX_SID_SIZE];
  if (!look_up(account, theirs)) return *why = "Windows knows no account '" + account + "'", std::nullopt;
  std::error_code bad;
  fs::create_directories(folder, bad);
  fs::remove(to, bad);
  { std::ofstream(to, std::ios::binary); }
  // Closed to everyone else before anything is in it.
  if (*why = open_to(to, theirs, FILE_GENERIC_READ | DELETE, false); !why->empty()) return fs::remove(to, bad), std::nullopt;
  {
    std::ofstream out(to, std::ios::binary | std::ios::trunc); // written in place, as a new file would be open to others
    out << words;
    if (!out.flush()) return *why = utf8(to) + " could not be written", std::nullopt; // a full disk says so here
  }
  return to;
}

} // namespace keeper
