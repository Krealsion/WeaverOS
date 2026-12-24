#include "fetch.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <winhttp.h>

#include <charconv>
#include <format>
#include <mutex>

namespace living::fetch {

namespace {

std::wstring wide(const std::string& s) { return {s.begin(), s.end()}; } // an address is ASCII (parts_of)

/// What WinHTTP gave, closed at its end, or by another thread, which is how a wait is ended.
class Handle {
public:
  explicit Handle(HINTERNET h) : _h(h) {}
  ~Handle() { close(); }
  Handle(const Handle&) = delete;
  Handle& operator=(const Handle&) = delete;
  void close() {
    std::lock_guard lock(_m);
    if (_h) ::WinHttpCloseHandle(std::exchange(_h, nullptr));
  }
  HINTERNET get() {
    std::lock_guard lock(_m);
    return _h;
  }
  explicit operator bool() { return get() != nullptr; }

private:
  std::mutex _m;
  HINTERNET _h;
};

std::string header(HINTERNET request, DWORD which) {
  wchar_t out[4096];
  DWORD size = sizeof out;
  if (!::WinHttpQueryHeaders(request, which, WINHTTP_HEADER_NAME_BY_INDEX, out, &size, WINHTTP_NO_HEADER_INDEX)) return {};
  std::string narrow;
  for (DWORD i = 0; i < size / sizeof(wchar_t); ++i) narrow += out[i] < 128 ? char(out[i]) : '?';
  return narrow;
}
std::int64_t number(const std::string& s) {
  std::int64_t n = -1;
  const auto got = std::from_chars(s.data(), s.data() + s.size(), n);
  return !s.empty() && got.ec == std::errc{} && got.ptr == s.data() + s.size() ? n : -1;
}

} // namespace

Answer ask(const Question& q) {
  const Address to = parts_of(q.address);
  const bool here = q.on_this_pc && to.kind == "http" && to.host == "127.0.0.1";
  if (to.host.empty() || (to.kind != "https" && !here)) return {Went::Refused, "that is no https address"};
  const auto failed = [&](const char* at) {
    const DWORD error = ::GetLastError();
    const std::string words = std::format("{}: WinHTTP's error {}", at, error);
    if (q.stop.stop_requested()) return Answer{Went::LetGo, "it was let go"};
    switch (error) {
    case ERROR_WINHTTP_NAME_NOT_RESOLVED:
    case ERROR_WINHTTP_CANNOT_CONNECT:
    case ERROR_WINHTTP_AUTO_PROXY_SERVICE_ERROR: return Answer{Went::NoNetwork, words};
    case ERROR_WINHTTP_TIMEOUT: return Answer{Went::Late, words};
    case ERROR_WINHTTP_SECURE_FAILURE:
    case ERROR_WINHTTP_CLIENT_AUTH_CERT_NEEDED: return Answer{Went::NotShown, words};
    default: return Answer{Went::Half, words}; // the connection went, or what came is no answer
    }
  };

  Handle session(::WinHttpOpen(L"WeaverOS", here ? WINHTTP_ACCESS_TYPE_NO_PROXY : WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
  if (!session) return failed("opening");
  ::WinHttpSetTimeouts(session.get(), 15'000, 15'000, 15'000, 30'000);
  DWORD tls = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
  if (!::WinHttpSetOption(session.get(), WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof tls)) {
    tls = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2; // an older Windows knows no other
    if (!::WinHttpSetOption(session.get(), WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof tls)) return failed("asking for TLS 1.2");
  }
  Handle connection(::WinHttpConnect(session.get(), wide(to.host).c_str(), INTERNET_PORT(to.port), 0));
  if (!connection) return failed("connecting");
  Handle request(::WinHttpOpenRequest(connection.get(), q.only_whether ? L"HEAD" : L"GET", wide(to.path).c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, here ? 0 : WINHTTP_FLAG_SECURE));
  if (!request) return failed("asking");
  // No connection is kept either: one that the other end has closed meanwhile would be the next question's.
  DWORD without = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_KEEP_ALIVE;
  if (!::WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &without, sizeof without)) return failed("asking for nothing more than that");

  const std::stop_callback let_go(q.stop, [&] { request.close(); }); // whatever waits on it fails then
  if (!::WinHttpSendRequest(request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) return failed("asking");
  if (!::WinHttpReceiveResponse(request.get(), nullptr)) return failed("waiting for the answer");
  Answer a{Went::Well};
  a.status = int(number(header(request.get(), WINHTTP_QUERY_STATUS_CODE)));
  a.elsewhere = header(request.get(), WINHTTP_QUERY_LOCATION), a.size = number(header(request.get(), WINHTTP_QUERY_CONTENT_LENGTH)), a.again = number(header(request.get(), WINHTTP_QUERY_RETRY_AFTER));
  if (q.only_whether || a.status != 200) return a;
  const auto ends = [&](Went went, std::string words) { return a.went = went, a.words = std::move(words), a; };
  if (a.size >= 0 && std::uint64_t(a.size) > q.most) return ends(Went::TooMuch, std::format("it is {} bytes", a.size));
  std::uint64_t got = 0;
  for (char part[64 * 1024];;) {
    DWORD n = 0;
    if (!::WinHttpReadData(request.get(), part, sizeof part, &n)) {
      const Answer bad = failed("reading it");
      return ends(bad.went, bad.words);
    }
    if (n == 0) break;
    if ((got += n) > q.most) return ends(Went::TooMuch, "it goes on and on");
    if (q.take && !q.take({part, n})) return ends(Went::LetGo, "no more of it was wanted");
    if (q.stop.stop_requested()) return ends(Went::LetGo, "it was let go");
  }
  if (a.size >= 0 && got != std::uint64_t(a.size)) return ends(Went::Half, std::format("{} of {} bytes came", got, a.size));
  return a;
}

} // namespace living::fetch
