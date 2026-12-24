#include "signal.hpp"

#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include <cstdlib>
#include <fstream>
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

} // namespace terminal
