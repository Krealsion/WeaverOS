#include "door.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdlib>
#include <format>
#include <fstream>
#include <sstream>

namespace living {

namespace {

struct Listener {
  std::string socket; ///< the number Linux gives it; empty when none listens
  uid_t account = 0;
};
/// What listens on this port here.
Listener listener(const char* table, std::uint16_t port) {
  std::ifstream in(table);
  std::string line;
  std::getline(in, line); // what the columns are
  while (std::getline(in, line)) {
    std::istringstream row(line);
    std::string n, local, remote, state, queue, timer, tries, user, late, inode;
    row >> n >> local >> remote >> state >> queue >> timer >> tries >> user >> late >> inode;
    const std::size_t colon = local.rfind(':');
    if (state != "0A" || colon == std::string::npos || std::strtoul(local.c_str() + colon + 1, nullptr, 16) != port) continue;
    const std::string at = local.substr(0, colon); // in hex, as the processor has it
    // 127.0.0.1, all there are, and both once more as IPv6 writes them.
    const bool here = at == "0100007F" || at == "0000000000000000FFFF00000100007F" || at.find_first_not_of('0') == std::string::npos;
    if (here) return {inode, uid_t(std::strtoul(user.c_str(), nullptr, 10))};
  }
  return {};
}

Listener listener(std::uint16_t port) {
  const Listener one = listener("/proc/net/tcp", port);
  return one.socket.empty() ? listener("/proc/net/tcp6", port) : one; // one that listens to both kinds is there
}

std::string account(uid_t number) {
  const passwd* them = ::getpwuid(number);
  return them != nullptr ? them->pw_name : "number " + std::to_string(number);
}

} // namespace

std::string stranger_listens(std::uint16_t port) {
  const Listener at = listener(port);
  return at.socket.empty() || at.account == ::geteuid() ? std::string() : account(at.account);
}

unsigned long who_listens(std::uint16_t port) {
  std::string socket = listener(port).socket;
  if (socket.empty()) return 0;
  socket = "socket:[" + socket + "]";
  // Whose it is, Linux says of this account's own processes alone; of another's, the door is tried and refused.
  std::error_code bad;
  for (const auto& process : std::filesystem::directory_iterator("/proc", bad)) {
    const std::string name = process.path().filename().string();
    if (name.find_first_not_of("0123456789") != std::string::npos) continue;
    std::error_code closed;
    for (auto each = std::filesystem::directory_iterator(process.path() / "fd", closed); !closed && each != std::filesystem::directory_iterator(); each.increment(closed)) {
      std::error_code gone;
      if (std::filesystem::read_symlink(each->path(), gone) == socket) return std::strtoul(name.c_str(), nullptr, 10);
    }
  }
  return 0;
}

std::string began(unsigned long) { return {}; }

std::string not_its_door(const Door& door) {
  struct stat is{};
  if (::stat(door.file.c_str(), &is) != 0) return "no session is up here";
  const Listener at = listener(door.port);
  if (at.socket.empty()) return std::format("nobody listens at 127.0.0.1:{}, where the session was: it is not running now", door.port);
  if (at.account == is.st_uid) return {};
  return std::format("a program of the account '{}' listens at 127.0.0.1:{}, and the session is one of '{}': nothing was said to it. It may be waiting for your secret",
                     account(at.account), door.port, account(is.st_uid));
}

} // namespace living
