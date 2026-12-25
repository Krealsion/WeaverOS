#include "system.hpp"

#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/eventfd.h>
#include <sys/stat.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <format>
#include <utility>

namespace living {

unsigned long own_number() { return (unsigned long)::getpid(); }

namespace {
std::uint64_t ns_of(clockid_t clock) {
  timespec t{};
  ::clock_gettime(clock, &t);
  return std::uint64_t(t.tv_sec) * 1'000'000'000 + std::uint64_t(t.tv_nsec);
}
} // namespace
Worked::Worked() : _began(double(ns_of(CLOCK_MONOTONIC)) / 1e6), _had(ns_of(CLOCK_THREAD_CPUTIME_ID)) {}
double Worked::ms() const { return double(ns_of(CLOCK_THREAD_CPUTIME_ID) - _had) / 1e6; }
double Worked::by_clock() const { return double(ns_of(CLOCK_MONOTONIC)) / 1e6 - _began; }

// Linux leases a file to read only while nobody has it open to write.
bool same_disk(const std::filesystem::path& a, const std::filesystem::path& b) {
  struct stat one{}, two{};
  return ::stat(a.c_str(), &one) == 0 && ::stat(b.c_str(), &two) == 0 && one.st_dev == two.st_dev;
}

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

bool on_a_disk_here(const std::string&) { return true; } // and what is no plain file is not opened (is_library)

bool person_is_at(int*, int*) { return false; }

void wait_no_more(std::jthread&) {} // what it waits for is the disk's to end

bool box_is_here() { return true; } // or this core would not have been loaded

} // namespace living
