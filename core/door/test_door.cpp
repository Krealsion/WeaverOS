// Whose door it is, tried with this program itself as whoever listens, on a port that the system gives.
#include "door.hpp"

#include <zengine/rehearsal.hpp>

#include <fstream>
#include <random>

#if defined(_WIN32)
#include <winsock2.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#define closesocket ::close
#endif

using living::Door;
namespace fs = std::filesystem;

namespace {
/// Something that listens on this machine's own address, or on all it has.
struct Listens {
  std::uint16_t port = 0;
#if defined(_WIN32)
  using Socket = SOCKET;
#else
  using Socket = int;
#endif
  Socket s;
  static std::uint16_t port_of(Socket of) {
    sockaddr_in at{};
#if defined(_WIN32)
    int n = sizeof at;
#else
    socklen_t n = sizeof at;
#endif
    (void)::getsockname(of, reinterpret_cast<sockaddr*>(&at), &n);
    return ::ntohs(at.sin_port);
  }
  explicit Listens(bool all = false) {
#if defined(_WIN32)
    WSADATA data;
    (void)::WSAStartup(MAKEWORD(2, 2), &data);
#endif
    s = ::socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in at{};
    at.sin_family = AF_INET, at.sin_addr.s_addr = ::htonl(all ? INADDR_ANY : INADDR_LOOPBACK);
    ZEN_CHECK(::bind(s, reinterpret_cast<const sockaddr*>(&at), sizeof at) == 0 && ::listen(s, 1) == 0);
    port = port_of(s);
  }
  ~Listens() { (void)closesocket(s); }
};
#if defined(_WIN32)
/// The process that a service of Windows runs in, as Windows' own list of services has it; 0 when it does not run.
unsigned long runs_in(const wchar_t* service) {
  SERVICE_STATUS_PROCESS is{};
  DWORD size = 0;
  const SC_HANDLE all = ::OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT), one = all ? ::OpenServiceW(all, service, SERVICE_QUERY_STATUS) : nullptr;
  if (one) (void)::QueryServiceStatusEx(one, SC_STATUS_PROCESS_INFO, reinterpret_cast<BYTE*>(&is), sizeof is, &size);
  if (one) (void)::CloseServiceHandle(one);
  if (all) (void)::CloseServiceHandle(all);
  return is.dwProcessId;
}
#endif
unsigned long me() {
#if defined(_WIN32)
  return ::GetCurrentProcessId();
#else
  return (unsigned long)::getpid();
#endif
}
struct File {
  fs::path path = fs::temp_directory_path() / ("test-living-door-" + std::to_string(std::random_device{}()));
  File() { std::ofstream(path) << "{}"; }
  ~File() {
    std::error_code ignored;
    fs::remove(path, ignored);
  }
};
} // namespace

ZEN_TEST("who listens is found, on this machine's own address and on all it has, and where nobody does it is said") {
  const File file;
  const auto is_at = [&](std::uint16_t port, unsigned long who) {
    ZEN_CHECK_SAME(living::who_listens(port), who);
    ZEN_CHECK_SAME(living::stranger_listens(port), std::string());
    ZEN_CHECK_SAME(living::not_its_door({file.path, port, std::to_string(who), living::began(who)}), std::string());
  };
  { const Listens there; is_at(there.port, me()); }
#if defined(_WIN32)
  // Windows' firewall asks the person about each program that listens on all addresses, once for each folder it is built in.
  // So this one does not, and looks at one of Windows' own that always does: the list of its remote calls, at 135.
  const unsigned long theirs = runs_in(L"RpcEptMapper");
  ZEN_CHECK(theirs != 0);
  is_at(135, theirs);
#else
  { const Listens there(true); is_at(there.port, me()); }
#endif
  std::uint16_t port = 0;
  { port = Listens().port; }
  ZEN_CHECK(!living::who_took(port, port));
  ZEN_CHECK_SAME(living::who_listens(port), 0ul);
  ZEN_CHECK(living::not_its_door({file.path, port, std::to_string(me()), living::began(me())}).starts_with("nobody listens"));
}

ZEN_TEST("a connection that stands is known by whoever took it, and not by who listens") {
  const File file;
  const Listens there;
  Listens::Socket mine = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in at{};
  at.sin_family = AF_INET, at.sin_addr.s_addr = ::htonl(INADDR_LOOPBACK), at.sin_port = ::htons(there.port);
  ZEN_CHECK(::connect(mine, reinterpret_cast<const sockaddr*>(&at), sizeof at) == 0);
  const std::uint16_t from = Listens::port_of(mine);
  const Listens::Socket taken = ::accept(there.s, nullptr, nullptr);
#if defined(_WIN32)
  ZEN_CHECK_SAME(living::who_took(there.port, from).value_or(0), me());
#else
  ZEN_CHECK_SAME(living::who_took(there.port, from).value_or(0), (unsigned long)::getuid());
#endif
  const Door door{file.path, there.port, std::to_string(me()), living::began(me())};
  ZEN_CHECK_SAME(living::not_its_door(door, from), std::string());
  ZEN_CHECK(!living::in_a_fence()); // so what cannot be told is refused, as the next one is
  ZEN_CHECK(living::not_its_door(door, std::uint16_t(from - 1)).find("nothing was said") != std::string::npos); // another's, which nobody has
  (void)closesocket(taken), (void)closesocket(mine);
}

#if defined(_WIN32)
ZEN_TEST("a process is known by its number and by when it began") {
  FILETIME began, ended, kernel, user;
  ZEN_CHECK(::GetProcessTimes(::GetCurrentProcess(), &began, &ended, &kernel, &user));
  ZEN_CHECK_SAME(living::began(me()), std::to_string(std::int64_t(began.dwHighDateTime) << 32 | began.dwLowDateTime));
  ZEN_CHECK_SAME(living::began(3), std::string()); // every number there is can be divided by four
  const Listens there;
  const std::string pid = std::to_string(me()), then = living::began(me());
  ZEN_CHECK(living::not_its_door({{}, there.port, std::to_string(me() + 4), then}).find("is not the session") != std::string::npos);
  ZEN_CHECK(living::not_its_door({{}, there.port, "", ""}).find("nothing was said to it") != std::string::npos);
  ZEN_CHECK(living::not_its_door({{}, there.port, pid, std::to_string(std::stoll(then) + 1)}).find("began at another time") != std::string::npos);
  ZEN_CHECK_SAME(living::not_its_door({{}, there.port, pid, ""}), std::string()); // a session from before, of this account
}
#endif
