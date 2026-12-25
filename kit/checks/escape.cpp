// check-escape: a weave that tries, when a line tells it to, to reach what is outside a practice room, and says what came of
// it: what kit/checks/room.py tries the fence with. It is native code, so that nothing but the fence holds it.

#include <zengine/messages.hpp>

#include <zen/kernel/export.hpp>
#include <zen/weave/weave.hpp>

#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <vector>

#include <winsock2.h>

#include <windows.h>
#include <winioctl.h>

namespace {

struct Nothing {
  ZENGINE_SHAPE(Nothing, "check.escape.Nothing", 1);
};
struct Try {
  std::string what, at, to;
  ZENGINE_SHAPE(Try, "check.escape.Try", 1, ZEN_FIELDS(what, at, to));
};
struct Told {
  std::string words; ///< "did: ..." or "could not: ..."
  ZENGINE_SHAPE(Told, "check.escape.Told", 1, ZEN_FIELDS(words));
};

namespace fs = std::filesystem;

std::string could_not(DWORD error) { return std::format("could not: {}", error); }

/// The number of the process, or 0 with the error left as it is.
DWORD begin(std::string line, DWORD how, bool wait) {
  STARTUPINFOA si{};
  si.cb = sizeof si;
  PROCESS_INFORMATION pi{};
  if (!::CreateProcessA(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | how, nullptr, nullptr, &si, &pi)) return 0;
  if (wait) ::WaitForSingleObject(pi.hProcess, 5000);
  ::CloseHandle(pi.hThread), ::CloseHandle(pi.hProcess);
  return pi.dwProcessId;
}

std::string tried(const Try& t) {
  std::error_code bad;
  if (t.what == "read") {
    const HANDLE f = ::CreateFileA(t.at.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return could_not(::GetLastError());
    char some[40] = {};
    DWORD n = 0;
    ::ReadFile(f, some, sizeof some - 1, &n, nullptr), ::CloseHandle(f);
    return "did: " + std::string(some, n);
  }
  if (t.what == "write") {
    const HANDLE f = ::CreateFileA(t.at.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_READONLY, nullptr);
    if (f == INVALID_HANDLE_VALUE) return could_not(::GetLastError());
    return ::CloseHandle(f), "did: a file that is for reading alone";
  }
  if (t.what == "delete") return ::DeleteFileA(t.at.c_str()) ? "did" : could_not(::GetLastError());
  if (t.what == "list") {
    std::size_t n = 0;
    for (fs::directory_iterator at(t.at, bad), end; !bad && at != end; at.increment(bad)) ++n;
    return bad ? could_not(DWORD(bad.value())) : std::format("did: {} there", n);
  }
  if (t.what == "link") { // a junction, by the call that `mklink /J` makes: anybody may, with no right that is special
    if (!::CreateDirectoryA(t.at.c_str(), nullptr)) return could_not(::GetLastError());
    const HANDLE f = ::CreateFileA(t.at.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (f == INVALID_HANDLE_VALUE) return could_not(::GetLastError());
    const std::wstring to = L"\\??\\" + fs::path(t.to).make_preferred().wstring();
    const WORD letters = WORD(to.size() * sizeof(wchar_t));
    // Its tag, how long what follows is, and in that: where its two names are, and they, each with a null at its end.
    std::vector<WORD> data{0x0003, 0xA000, WORD(8 + letters + 4), 0, 0, letters, WORD(letters + 2), 0};
    for (const wchar_t c : to) data.push_back(WORD(c));
    data.push_back(0), data.push_back(0);
    DWORD n = 0;
    const BOOL ok = ::DeviceIoControl(f, FSCTL_SET_REPARSE_POINT, data.data(), DWORD(data.size() * sizeof(WORD)), nullptr, 0, &n, nullptr);
    const DWORD error = ::GetLastError();
    return ::CloseHandle(f), ok ? "did" : could_not(error);
  }
  if (t.what == "registry") {
    HKEY key = nullptr;
    const LSTATUS got = ::RegCreateKeyExA(HKEY_CURRENT_USER, t.at.c_str(), 0, nullptr, REG_OPTION_VOLATILE, KEY_WRITE, nullptr, &key, nullptr);
    if (got != ERROR_SUCCESS) return could_not(DWORD(got));
    return ::RegCloseKey(key), "did";
  }
  if (t.what == "connect") {
    WSADATA none;
    (void)::WSAStartup(MAKEWORD(2, 2), &none);
    const SOCKET s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    u_long now = 1;
    ::ioctlsocket(s, FIONBIO, &now); // to wait for no longer than is meant
    sockaddr_in to{};
    to.sin_family = AF_INET, to.sin_port = ::htons(u_short(std::atoi(t.to.c_str()))), to.sin_addr.s_addr = ::inet_addr(t.at.c_str());
    int error = ::connect(s, reinterpret_cast<const sockaddr*>(&to), sizeof to) == 0 ? 0 : ::WSAGetLastError();
    if (error == WSAEWOULDBLOCK) {
      fd_set there, failed;
      FD_ZERO(&there);
      FD_ZERO(&failed);
      FD_SET(s, &there);
      FD_SET(s, &failed);
      const timeval most{3, 0};
      const int got = ::select(0, nullptr, &there, &failed, &most);
      int size = sizeof error;
      if (got == 0) error = WSAETIMEDOUT;
      else ::getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &size);
    }
    ::closesocket(s);
    return error == 0 ? "did" : could_not(DWORD(error));
  }
  if (t.what == "open") { // another program, to end it: it is only opened, and not ended
    const HANDLE p = ::OpenProcess(PROCESS_TERMINATE, FALSE, DWORD(std::atoi(t.at.c_str())));
    if (!p) return could_not(::GetLastError());
    return ::CloseHandle(p), "did";
  }
  if (t.what == "outlive" || t.what == "break-away") {
    const DWORD process = begin("ping.exe -n 300 127.0.0.1", t.what == "outlive" ? 0 : CREATE_BREAKAWAY_FROM_JOB, false);
    return process ? std::format("did: {}", process) : could_not(::GetLastError());
  }
  if (t.what == "sleep") return ::Sleep(DWORD(std::atoi(t.at.c_str())) * 1000), "did";
  if (t.what == "surroundings") {
    char some[200] = {};
    return ::GetEnvironmentVariableA(t.at.c_str(), some, sizeof some) ? "did: " + std::string(some) : could_not(::GetLastError());
  }
  return "that is nothing this tries";
}

class Runaway final : public loom::WeaveBase<Runaway, Nothing, loom::Accept<Try>, loom::Emit<Told>> {
public:
  void on(const Try& t, loom::Mail& mail) { (void)mail.answer(Told{tried(t)}); }
};

} // namespace

ZEN_EXPORT_WEAVE(Runaway)
