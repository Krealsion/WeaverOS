#include "again.hpp"
#include "place.hpp"
#include "program.hpp"

#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstring>
#include <format>
#include <fstream>
#include <iterator>

namespace terminal {

namespace {
/// Put there by the one that comes, once it is up, for the one that waits: `process` is the latter's.
std::filesystem::path sign_of(unsigned long process) { return Place::here().own() / ("again-" + std::to_string(process)); }
unsigned long long now_ms() { return (unsigned long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
std::intptr_t as_number(void* p) { return reinterpret_cast<std::intptr_t>(p); }
void* as_pointer(std::intptr_t n) { return reinterpret_cast<void*>(n); }
} // namespace

// ---- the one that is to come ----

Next::Next(double after) : _until(now_ms() + (unsigned long long)(after * 1000)) {
  std::error_code none;
  std::filesystem::remove(sign_of(own_process()), none);
  // This program's own words on its command line, but for those that brought it here.
  std::ifstream in("/proc/self/cmdline", std::ios::binary);
  std::string all((std::istreambuf_iterator<char>(in)), {});
  std::vector<std::string> words;
  for (std::size_t at = 0; at < all.size();) {
    const std::size_t end = std::min(all.find('\0', at), all.size());
    words.push_back(all.substr(at, end - at)), at = end + 1;
  }
  for (std::size_t i = 1; i < words.size();) words[i] == "--again" ? void(words.erase(words.begin() + std::ptrdiff_t(i), words.begin() + std::ptrdiff_t(std::min(i + 2, words.size())))) : void(++i);
  if (words.empty()) words.emplace_back();
  words[0] = Place::here().file.string(); // where this one was started from: the newest that is there
  words.insert(words.end(), {"--again", std::to_string(own_process())});
  std::vector<char*> args;
  for (std::string& each : words) args.push_back(each.data());
  args.push_back(nullptr);
  posix_spawnattr_t how;
  ::posix_spawnattr_init(&how);
  ::posix_spawnattr_setflags(&how, POSIX_SPAWN_SETSID); // it is there when this one is not
  posix_spawn_file_actions_t files;
  ::posix_spawn_file_actions_init(&files);
  ::posix_spawn_file_actions_addclosefrom_np(&files, 3);
  pid_t id = 0;
  const int no = ::posix_spawn(&id, args[0], &files, &how, args.data(), environ);
  ::posix_spawn_file_actions_destroy(&files), ::posix_spawnattr_destroy(&how);
  if (no != 0) _why = std::string("it could not be started: ") + std::strerror(no);
  else _process = as_pointer(id);
}

Next::~Next() {
  std::error_code none;
  std::filesystem::remove(sign_of(own_process()), none);
  if (!_process || _came) return;
  ::kill(pid_t(as_number(_process)), SIGKILL), (void)::waitpid(pid_t(as_number(_process)), nullptr, 0);
}

Next::Is Next::look() {
  if (!_why.empty()) return Is::Failed;
  std::error_code none;
  if (_came || std::filesystem::exists(sign_of(own_process()), none)) return _came = true, Is::Up;
  int status = 0;
  if (::waitpid(pid_t(as_number(_process)), &status, WNOHANG) > 0) {
    _process = nullptr;
    return _why = WIFSIGNALED(status) ? std::format("it was ended by signal {}", WTERMSIG(status)) : std::format("it ended with {}", WEXITSTATUS(status)), Is::Failed;
  }
  if (now_ms() > _until) return _why = "it did not come up in time", Is::Failed;
  return Is::Opening;
}

// ---- the one before ----

Before::Before(unsigned long process) : _process(as_pointer(::syscall(SYS_pidfd_open, pid_t(process), 0))), _id(process) {}
Before::~Before() {
  if (as_number(_process) >= 0) ::close(int(as_number(_process)));
}
void Before::i_am_up() {
  _until = now_ms() + 5000;
  std::ofstream(sign_of(_id)) << own_process();
}
bool Before::gone() {
  pollfd on{int(as_number(_process)), POLLIN, 0};
  return as_number(_process) < 0 || ::poll(&on, 1, 0) > 0 || (_until && now_ms() > _until);
}

} // namespace terminal
