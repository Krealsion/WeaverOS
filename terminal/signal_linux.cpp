#include "signal.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <pwd.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

namespace terminal {

Signal::Signal() : _h(::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK)) {}
Signal::~Signal() { ::close(int(_h)); }
void Signal::raise() {
  const std::uint64_t one = 1;
  (void)!::write(int(_h), &one, sizeof one);
}
void Signal::wait(const std::vector<std::int64_t>& handles, const std::vector<std::int64_t>& writable, int most) {
  std::vector<pollfd> on{{int(_h), POLLIN, 0}};
  for (const std::int64_t h : handles) on.push_back({int(h), POLLIN, 0});
  for (const std::int64_t h : writable) on.push_back({int(h), POLLOUT, 0});
  if (::poll(on.data(), nfds_t(on.size()), most) <= 0 || on[0].revents == 0) return;
  std::uint64_t n = 0;
  (void)!::read(int(_h), &n, sizeof n);
}

bool process_runs(unsigned long id) {
  if (id == 0) return false;
  std::ifstream in("/proc/" + std::to_string(id) + "/stat");
  std::string line;
  if (!std::getline(in, line)) return false;
  const std::size_t end = line.rfind(')'); // one that has ended, and that nobody asked about yet, is still listed
  return end != std::string::npos && end + 2 < line.size() && line[end + 2] != 'Z' && line[end + 2] != 'X';
}

std::optional<std::string> stranger_took(std::int64_t socket, std::uint16_t port) {
  sockaddr_storage own{};
  socklen_t size = sizeof own;
  if (::getsockname(int(socket), reinterpret_cast<sockaddr*>(&own), &size) != 0) return std::string();
  const std::uint16_t from = ::ntohs(own.ss_family == AF_INET6 ? reinterpret_cast<const sockaddr_in6&>(own).sin6_port : reinterpret_cast<const sockaddr_in&>(own).sin_port);
  // Until a program has taken it, it is nobody's: a session takes it at once, and one that does not is told nothing.
  for (int i = 0; i < 400; ++i) {
    bool there = false;
    for (const char* table : {"/proc/net/tcp", "/proc/net/tcp6"}) {
      std::ifstream in(table);
      std::string line;
      std::getline(in, line); // what the columns are
      while (std::getline(in, line)) {
        std::istringstream row(line);
        std::string n, local, remote, state, queue, timer, tries, user, late, inode;
        row >> n >> local >> remote >> state >> queue >> timer >> tries >> user >> late >> inode;
        const auto port_of = [](const std::string& at) { return std::strtoul(at.c_str() + at.rfind(':') + 1, nullptr, 16); };
        if (local.rfind(':') == std::string::npos || remote.rfind(':') == std::string::npos || port_of(local) != port || port_of(remote) != from) continue;
        there = true;
        if (inode == "0") continue;
        const uid_t account = uid_t(std::strtoul(user.c_str(), nullptr, 10));
        if (account == ::geteuid()) return std::string();
        const passwd* them = ::getpwuid(account);
        return them ? std::string(them->pw_name) : "number " + user;
      }
    }
    if (!there && i > 20) return std::string(); // it is gone, which the next word finds out, or this machine tells nothing of it
    ::usleep(5'000);
  }
  return std::nullopt;
}

} // namespace terminal
