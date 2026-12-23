#include "root_pipe.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <bcrypt.h>
#include <sddl.h>

#include <deque>
#include <format>
#include <mutex>
#include <thread>

namespace living {

namespace {

constexpr DWORD hello_ms = 3000; ///< for the first word of whoever connects: then the next may try

struct Handle {
  HANDLE h = nullptr;
  Handle() = default;
  explicit Handle(HANDLE x) : h(x) {}
  ~Handle() {
    if (h && h != INVALID_HANDLE_VALUE) ::CloseHandle(h);
  }
  Handle(const Handle&) = delete;
  Handle& operator=(const Handle&) = delete;
  operator HANDLE() const { return h; }
};

std::string utf8(const std::wstring& w) {
  std::string s(w.size() * 3, '\0');
  s.resize(std::size_t(std::max(0, ::WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr))));
  return s;
}
std::vector<char> told(HANDLE token, TOKEN_INFORMATION_CLASS what) {
  DWORD n = 0;
  (void)::GetTokenInformation(token, what, nullptr, 0, &n);
  std::vector<char> v(n);
  if (n == 0 || !::GetTokenInformation(token, what, v.data(), n, &n)) v.clear();
  return v;
}
DWORD level_of(HANDLE token) {
  const auto v = told(token, TokenIntegrityLevel);
  if (v.empty()) return 0;
  const PSID s = reinterpret_cast<const TOKEN_MANDATORY_LABEL*>(v.data())->Label.Sid;
  return *::GetSidSubAuthority(s, DWORD(*::GetSidSubAuthorityCount(s) - 1));
}
std::wstring user_of(HANDLE token) {
  const auto v = told(token, TokenUser);
  wchar_t* s = nullptr;
  if (v.empty() || !::ConvertSidToStringSidW(reinterpret_cast<const TOKEN_USER*>(v.data())->User.Sid, &s)) return {};
  std::wstring w = s;
  ::LocalFree(s);
  return w;
}
const char* named(DWORD level) { return level >= 0x4000 ? "System" : level >= 0x3000 ? "High" : level >= 0x2000 ? "Medium" : level >= 0x1000 ? "Low" : "no level"; }

} // namespace

std::string unguessed(std::size_t n, const std::string& of) {
  std::string out;
  while (out.size() < n) {
    UCHAR b[64];
    if (::BCryptGenRandom(nullptr, b, sizeof b, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return {};
    for (const UCHAR x : b)
      if (x < 256 / of.size() * of.size() && out.size() < n) out += of[x % of.size()]; // each as likely as another
  }
  return out;
}

struct RootPipe::Impl {
  std::string name, trouble;
  unsigned least = high;
  std::function<void()> wake;
  std::wstring us;
  HANDLE pipe = INVALID_HANDLE_VALUE;
  Handle stop{::CreateEventW(nullptr, TRUE, FALSE, nullptr)}, some{::CreateEventW(nullptr, FALSE, FALSE, nullptr)};
  mutable std::mutex m; // all below
  std::vector<Knock> knocks;
  std::vector<std::string> in;
  std::deque<std::string> out;
  std::size_t waiting = 0;
  bool is_open = false, is_gone = false;
  std::thread thread;

  /// One overlapped act, waited for. False when it failed, when its time was up, or when all is to stop.
  template <class Act>
  bool does(Act act, DWORD ms, DWORD* n) {
    Handle done{::CreateEventW(nullptr, TRUE, FALSE, nullptr)};
    OVERLAPPED o{};
    o.hEvent = done;
    if (!act(&o) && ::GetLastError() != ERROR_IO_PENDING) return ::GetLastError() == ERROR_PIPE_CONNECTED;
    const HANDLE either[] = {done, stop};
    if (::WaitForMultipleObjects(2, either, FALSE, ms) != WAIT_OBJECT_0) {
      ::CancelIoEx(pipe, &o);
      (void)::GetOverlappedResult(pipe, &o, n, TRUE);
      return false;
    }
    return ::GetOverlappedResult(pipe, &o, n, FALSE);
  }
  bool stopping() const { return ::WaitForSingleObject(stop, 0) == WAIT_OBJECT_0; }

  Knock look() {
    Knock k;
    k.process = [&] { ULONG id = 0; (void)::GetNamedPipeClientProcessId(pipe, &id); return id; }();
    if (Handle p{::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, k.process)}; p.h) {
      wchar_t file[2000];
      DWORD n = 2000;
      if (::QueryFullProcessImageNameW(p, 0, file, &n)) k.file = utf8({file, n});
    }
    DWORD level = 0;
    std::wstring user;
    if (!::ImpersonateNamedPipeClient(pipe)) return k.refused = std::format("the session could not see who it is: Windows' error {}", ::GetLastError()), k;
    {
      Handle token;
      const BOOL ok = ::OpenThreadToken(::GetCurrentThread(), TOKEN_QUERY, TRUE, &token.h);
      const DWORD bad = ::GetLastError();
      if (!::RevertToSelf()) std::terminate(); // to go on as somebody else is worse than not to go on
      if (!ok) return k.refused = std::format("the session could not see its level: Windows' error {}", bad), k;
      level = level_of(token), user = user_of(token);
    }
    k.level = named(level), k.user = user == us ? "this user" : utf8(user);
    if (level < least) k.refused = std::string("it runs at ") + k.level + " integrity, and root is for what Windows' own prompt let through, which runs at High";
    return k;
  }

  void work() {
    std::vector<char> buffer(most);
    while (!stopping()) {
      DWORD n = 0;
      if (!does([&](OVERLAPPED* o) { return ::ConnectNamedPipe(pipe, o); }, INFINITE, &n)) {
        if (stopping()) return;
        ::DisconnectNamedPipe(pipe), ::Sleep(20);
        continue;
      }
      // Whose word it is can be asked once it has said something.
      const bool spoke = does([&](OVERLAPPED* o) { return ::ReadFile(pipe, buffer.data(), DWORD(buffer.size()), nullptr, o); }, hello_ms, &n);
      if (stopping()) return;
      Knock k = spoke ? look() : Knock{};
      if (!spoke) k.refused = "it connected and said nothing";
      const bool in_now = k.refused.empty();
      {
        std::lock_guard lock(m);
        if (knocks.size() < 100) knocks.push_back(std::move(k));
        is_open = in_now;
      }
      if (wake) wake();
      if (in_now) return talk(buffer);
      ::DisconnectNamedPipe(pipe);
    }
  }

  void talk(std::vector<char>& buffer) {
    Handle read{::CreateEventW(nullptr, TRUE, FALSE, nullptr)};
    OVERLAPPED o{};
    bool reading = false;
    DWORD n = 0;
    for (bool good = true; good && !stopping();) {
      if (!reading) {
        ::ResetEvent(read);
        o = {}, o.hEvent = read;
        if (!::ReadFile(pipe, buffer.data(), DWORD(buffer.size()), nullptr, &o) && ::GetLastError() != ERROR_IO_PENDING) break; // too long a message too
        reading = true;
      }
      const HANDLE any[] = {stop, read, some};
      const DWORD which = ::WaitForMultipleObjects(3, any, FALSE, INFINITE);
      if (which == WAIT_OBJECT_0 + 1) {
        reading = false;
        if (!::GetOverlappedResult(pipe, &o, &n, FALSE)) break;
        {
          std::lock_guard lock(m);
          if (in.size() > 1000) break; // nobody types so fast
          in.emplace_back(buffer.data(), n);
        }
        if (wake) wake();
      } else if (which == WAIT_OBJECT_0 + 2) {
        std::deque<std::string> now;
        {
          std::lock_guard lock(m);
          now.swap(out), waiting = 0;
        }
        for (const std::string& each : now)
          good = good && does([&](OVERLAPPED* w) { return ::WriteFile(pipe, each.data(), DWORD(each.size()), nullptr, w); }, 5000, &n);
      } else break;
    }
    if (reading) ::CancelIoEx(pipe, &o), (void)::GetOverlappedResult(pipe, &o, &n, TRUE);
    ::DisconnectNamedPipe(pipe);
    {
      std::lock_guard lock(m);
      is_open = false, is_gone = true;
    }
    if (wake) wake();
  }
};

RootPipe::RootPipe(unsigned least, std::function<void()> wake) : _(std::make_unique<Impl>()) {
  Impl& p = *_;
  p.least = least, p.wake = std::move(wake);
  {
    Handle own;
    if (::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &own.h)) p.us = user_of(own);
  }
  const std::string random = unguessed(24, "abcdefghijklmnopqrstuvwxyz0123456789");
  if (p.us.empty() || random.empty()) {
    p.trouble = "Windows would not say who runs this session, or gave no random letters";
    return;
  }
  const std::string name = "\\\\.\\pipe\\weaveros-root-" + random;
  const std::wstring list = L"D:P(A;;GA;;;" + p.us + L")(A;;GA;;;BA)";
  SECURITY_ATTRIBUTES who{sizeof who, nullptr, FALSE};
  if (!::ConvertStringSecurityDescriptorToSecurityDescriptorW(list.c_str(), SDDL_REVISION_1, &who.lpSecurityDescriptor, nullptr))
    {
    p.trouble = std::format("the pipe's access list could not be made: Windows' error {}", ::GetLastError());
    return;
  }
  p.pipe = ::CreateNamedPipeW(std::wstring(name.begin(), name.end()).c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE | FILE_FLAG_OVERLAPPED,
                              PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, DWORD(most), DWORD(most), 0, &who);
  const DWORD bad = ::GetLastError();
  ::LocalFree(who.lpSecurityDescriptor);
  if (p.pipe == INVALID_HANDLE_VALUE) {
    p.trouble = std::format("the pipe could not be made: Windows' error {}", bad);
    return;
  }
  p.name = name;
  p.thread = std::thread([&p] { p.work(); });
}

RootPipe::~RootPipe() {
  Impl& p = *_;
  ::SetEvent(p.stop);
  if (p.thread.joinable()) p.thread.join();
  if (p.pipe != INVALID_HANDLE_VALUE) ::CloseHandle(p.pipe);
}

const std::string& RootPipe::name() const { return _->name; }
const std::string& RootPipe::trouble() const { return _->trouble; }
std::vector<Knock> RootPipe::knocks() {
  std::lock_guard lock(_->m);
  return std::exchange(_->knocks, {});
}
bool RootPipe::open() const {
  std::lock_guard lock(_->m);
  return _->is_open;
}
bool RootPipe::gone() const {
  std::lock_guard lock(_->m);
  return _->is_gone;
}
std::vector<std::string> RootPipe::take() {
  std::lock_guard lock(_->m);
  return std::exchange(_->in, {});
}
void RootPipe::say(std::string message) {
  if (message.size() > most) message.resize(most);
  {
    std::lock_guard lock(_->m);
    if (!_->is_open || _->waiting + message.size() > most * 64) return; // it does not read: what it misses, it misses
    _->waiting += message.size();
    _->out.push_back(std::move(message));
  }
  ::SetEvent(_->some);
}

} // namespace living
