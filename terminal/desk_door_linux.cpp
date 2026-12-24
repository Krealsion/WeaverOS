#include "desk_door.hpp"

#include <fcntl.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <csignal>
#include <mutex>
#include <thread>
#include <utility>

namespace terminal {

struct Door::Impl {
  std::function<void()> wake;
  int reads = -1, writes = -1, ends[2] = {-1, -1}, poked = ::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
  std::thread thread;
  std::atomic<bool> over = false;
  std::mutex m;
  std::vector<std::string> rows;

  void read_all() {
    std::string some, bytes(16 * 1024, '\0');
    while (true) {
      pollfd on[2] = {{reads, POLLIN, 0}, {poked, POLLIN, 0}};
      if (::poll(on, 2, -1) < 0 && errno != EINTR) break;
      if (on[1].revents) break;
      if (!on[0].revents) continue;
      const ssize_t n = ::read(reads, bytes.data(), bytes.size());
      if (n < 0 && (errno == EAGAIN || errno == EINTR)) continue;
      if (n <= 0) break;
      some.append(bytes.data(), std::size_t(n));
      std::unique_lock lock(m);
      for (std::size_t end; (end = some.find('\n')) != std::string::npos; some.erase(0, end + 1)) rows.push_back(some.substr(0, end));
      if (some.size() > most_row || rows.size() > most_rows) break;
      lock.unlock();
      if (wake) wake();
    }
    over = true;
    if (wake) wake();
  }
};

Door::Door(std::function<void()> wake) : _(std::make_unique<Impl>()) {
  Impl& d = *_;
  d.wake = std::move(wake);
  int down[2] = {-1, -1}, up[2] = {-1, -1};
  // Nobody is handed them by what this program starts: one is, by name (program_linux.cpp).
  if (::pipe2(down, O_CLOEXEC) != 0 || ::pipe2(up, O_CLOEXEC) != 0) {
    d.over = true;
    return;
  }
  d.ends[0] = down[0], d.writes = down[1], d.reads = up[0], d.ends[1] = up[1];
  ::fcntl(d.writes, F_SETFL, O_NONBLOCK), ::fcntl(d.reads, F_SETFL, O_NONBLOCK);
  d.thread = std::thread([&d] { d.read_all(); });
}
Door::~Door() {
  Impl& d = *_;
  given();
  const std::uint64_t one = 1;
  (void)!::write(d.poked, &one, sizeof one);
  if (d.thread.joinable()) d.thread.join();
  for (const int f : {d.reads, d.writes, d.poked})
    if (f >= 0) ::close(f);
}
std::intptr_t Door::far_end(int which) const { return _->ends[which]; }
void Door::given() {
  for (int& f : _->ends)
    if (f >= 0) ::close(std::exchange(f, -1));
}
std::vector<std::string> Door::take() {
  std::lock_guard lock(_->m);
  return std::exchange(_->rows, {});
}
void Door::say(const std::string& row) {
  const std::string all = row + "\n";
  if (_->writes < 0) return;
  sigset_t pipe, before;
  ::sigemptyset(&pipe), ::sigaddset(&pipe, SIGPIPE);
  ::pthread_sigmask(SIG_BLOCK, &pipe, &before); // who has gone is no reason to end
  const ssize_t n = ::write(_->writes, all.data(), all.size());
  if (n < 0 && errno == EPIPE) {
    const timespec none{};
    (void)::sigtimedwait(&pipe, nullptr, &none);
  }
  ::pthread_sigmask(SIG_SETMASK, &before, nullptr);
  if (n != ssize_t(all.size())) ::close(std::exchange(_->writes, -1)); // half a row would be worse than none
}
bool Door::open() const { return !_->over; }

} // namespace terminal
