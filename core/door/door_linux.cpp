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

/// A row of the table that Linux has of its sockets.
struct Row {
  std::string at; ///< the address of this end, in hex, as the processor has it
  std::string state, socket; ///< the number Linux gives it; "0" until a program has it
  std::uint16_t port = 0, from = 0;
  uid_t account = 0;
};
template <class Test>
std::optional<Row> row_of(Test test) {
  for (const char* table : {"/proc/net/tcp", "/proc/net/tcp6"}) { // one that is of both kinds is in the second
    std::ifstream in(table);
    std::string line;
    std::getline(in, line); // what the columns are
    while (std::getline(in, line)) {
      std::istringstream words(line);
      std::string n, local, remote, queue, timer, tries, user, late;
      Row row;
      words >> n >> local >> remote >> row.state >> queue >> timer >> tries >> user >> late >> row.socket;
      const std::size_t here = local.rfind(':'), there = remote.rfind(':');
      if (here == std::string::npos || there == std::string::npos) continue;
      row.at = local.substr(0, here);
      row.port = std::uint16_t(std::strtoul(local.c_str() + here + 1, nullptr, 16)), row.from = std::uint16_t(std::strtoul(remote.c_str() + there + 1, nullptr, 16));
      row.account = uid_t(std::strtoul(user.c_str(), nullptr, 10));
      if (test(row)) return row;
    }
  }
  return std::nullopt;
}
/// What listens on this port here: on 127.0.0.1, on all there are, or on either as IPv6 writes them.
std::optional<Row> listener(std::uint16_t port) {
  return row_of([&](const Row& row) {
    return row.state == "0A" && row.port == port && (row.at == "0100007F" || row.at == "0000000000000000FFFF00000100007F" || row.at.find_first_not_of('0') == std::string::npos);
  });
}

std::string account(uid_t number) {
  const passwd* them = ::getpwuid(number);
  return them != nullptr ? them->pw_name : "number " + std::to_string(number);
}

} // namespace

std::string stranger_listens(std::uint16_t port) {
  const std::optional<Row> at = listener(port);
  return !at || at->account == ::geteuid() ? std::string() : account(at->account);
}

unsigned long who_listens(std::uint16_t port) {
  const std::optional<Row> at = listener(port);
  if (!at) return 0;
  const std::string socket = "socket:[" + at->socket + "]";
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

std::optional<unsigned long> who_took(std::uint16_t port, std::uint16_t from) {
  // Until a program has taken it, it is nobody's: a session takes it at once.
  for (int tries = 0; tries < 400; ++tries) {
    if (tries) ::usleep(5'000);
    if (const auto row = row_of([&](const Row& each) { return each.state != "0A" && each.port == port && each.from == from && each.socket != "0"; })) return row->account;
  }
  return std::nullopt;
}

std::string began(unsigned long) { return {}; }

bool in_a_fence() { return false; }

std::string not_its_door(const Door& door, std::uint16_t from) {
  struct stat is{};
  if (::stat(door.file.c_str(), &is) != 0) return "no session is up here";
  const std::optional<Row> at = from ? std::nullopt : listener(door.port);
  const std::optional<unsigned long> there = from ? who_took(door.port, from) : at ? std::optional<unsigned long>(at->account) : std::nullopt;
  if (!there) return from ? std::format("no program took the connection to 127.0.0.1:{} within two seconds, and nothing was said", door.port)
                          : std::format("nobody listens at 127.0.0.1:{}, where the session was: it is not running now", door.port);
  if (*there == is.st_uid) return {};
  return std::format("a program of the account '{}' is at 127.0.0.1:{}, and the session is one of '{}': nothing was said to it. It may be waiting for your secret",
                     account(uid_t(*there)), door.port, account(is.st_uid));
}

} // namespace living
