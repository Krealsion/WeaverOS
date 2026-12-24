#include "system.hpp"

#include <arpa/inet.h>
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <pwd.h>
#include <signal.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <format>
#include <fstream>
#include <sstream>
#include <utility>

namespace living {

unsigned long own_number() { return (unsigned long)::getpid(); }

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
    const bool here = at == std::format("{:08X}", ::htonl(INADDR_LOOPBACK)) || at.find_first_not_of('0') == std::string::npos;
    if (here) return {inode, uid_t(std::strtoul(user.c_str(), nullptr, 10))};
  }
  return {};
}

Listener listener(std::uint16_t port) {
  const Listener one = listener("/proc/net/tcp", port);
  return one.socket.empty() ? listener("/proc/net/tcp6", port) : one; // one that listens to both kinds is there
}

} // namespace

std::string stranger_listens(std::uint16_t port) {
  const Listener at = listener(port);
  if (at.socket.empty() || at.account == ::geteuid()) return {};
  const passwd* them = ::getpwuid(at.account);
  return them != nullptr ? them->pw_name : "number " + std::to_string(at.account);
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

// Linux leases a file to read only while nobody has it open to write.
bool written_to(const std::filesystem::path& file) {
  const int f = ::open(file.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK);
  if (f < 0) return false;
  const bool busy = ::fcntl(f, F_SETLEASE, F_RDLCK) < 0 && errno == EAGAIN;
  ::close(f); // and the lease with it
  return busy;
}

Wake::Wake() : _h(::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC)) {}
Wake::~Wake() { ::close(int(_h)); }
void Wake::raise() { (void)!::eventfd_write(int(_h), 1); }
void Wake::lower() {
  eventfd_t n = 0;
  (void)!::eventfd_read(int(_h), &n);
}

namespace {
std::atomic<int> told = 0;
static_assert(std::atomic<int>::is_always_lock_free); // a signal's handler may touch nothing else
void on_told(int signal) { told = signal; }
void hear(void (*handler)(int)) {
  struct sigaction how{};
  how.sa_handler = handler;
  for (const int signal : {SIGTERM, SIGINT, SIGHUP}) (void)::sigaction(signal, &how, nullptr);
}
} // namespace
ToldToEnd::ToldToEnd() { hear(on_told); }
ToldToEnd::~ToldToEnd() { hear(SIG_DFL); } // the handler is this core's, and goes with it
std::string ToldToEnd::how() const {
  const int signal = told;
  return signal ? std::format("SIG{}", ::sigabbrev_np(signal)) : std::string();
}

namespace {
std::function<void()> before_the_end;
int on_gone(void*) { // Xlib ends the process once this returns
  if (const auto first = std::exchange(before_the_end, {})) first();
  return 0;
}
/// By name, as SDL has it: where there is no X11 it is not there, and nothing is missed.
void hear_of_display(int (*handler)(void*)) {
  void* const x11 = ::dlopen("libX11.so.6", RTLD_NOW | RTLD_NOLOAD);
  if (x11 == nullptr) return;
  using Set = void* (*)(int (*)(void*));
  if (const auto set = reinterpret_cast<Set>(::dlsym(x11, "XSetIOErrorHandler"))) (void)set(handler);
  ::dlclose(x11); // SDL has it still
}
} // namespace
DisplayGone::DisplayGone(std::function<void()> first) { before_the_end = std::move(first), hear_of_display(on_gone); }
DisplayGone::~DisplayGone() { before_the_end = {}, hear_of_display(nullptr); } // the handler is this core's, and goes with it

bool box_is_here() { return true; } // or this core would not have been loaded

} // namespace living
