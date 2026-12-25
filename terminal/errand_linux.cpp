#include "errand.hpp"

#include <zengine/words.hpp>

#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cstring>
#include <mutex>
#include <thread>
#include <utility>

namespace terminal {

struct Errand::Impl {
  std::mutex m;
  std::vector<std::string> lines;
  std::optional<unsigned long> code;
  std::function<void()> news;
  int to = -1;
};

Errand::Errand(std::string what, const Start& line, const std::filesystem::path& folder, bool hears) : _what(std::move(what)), _(std::make_shared<Impl>()) {
  int ends[2] = {-1, -1};
  int no = ::pipe2(ends, O_CLOEXEC) == 0 ? 0 : errno;
  int spoken[2] = {-1, -1};
  if (no == 0 && hears) no = ::pipe2(spoken, O_CLOEXEC) == 0 ? 0 : errno;
  pid_t id = 0;
  if (no == 0) {
    std::string words = line;
    std::vector<char*> args;
    for (std::size_t at = 0; at <= words.size();) {
      args.push_back(words.data() + at);
      at = std::min(words.find('\0', at), words.size()) + 1;
    }
    args.push_back(nullptr);
    posix_spawn_file_actions_t files;
    ::posix_spawn_file_actions_init(&files);
    if (!folder.empty()) ::posix_spawn_file_actions_addchdir_np(&files, folder.c_str());
    ::posix_spawn_file_actions_adddup2(&files, ends[1], 1);
    ::posix_spawn_file_actions_adddup2(&files, ends[1], 2);
    if (hears) ::posix_spawn_file_actions_adddup2(&files, spoken[0], 0);
    else ::posix_spawn_file_actions_addopen(&files, 0, "/dev/null", O_RDONLY, 0);
    ::posix_spawn_file_actions_addclosefrom_np(&files, 3);
    posix_spawnattr_t how;
    ::posix_spawnattr_init(&how);
    ::posix_spawnattr_setflags(&how, POSIX_SPAWN_SETSID); // it goes on when the window is gone
    no = ::posix_spawn(&id, args[0], &files, &how, args.data(), environ);
    ::posix_spawnattr_destroy(&how), ::posix_spawn_file_actions_destroy(&files);
    ::close(ends[1]);
    if (hears) ::close(spoken[0]), _->to = spoken[1];
  }
  if (no != 0) {
    if (ends[0] >= 0) ::close(ends[0]);
    _->lines.push_back("it could not be started: " + std::string(std::strerror(no)));
    _->code = 1;
    return;
  }
  std::thread([state = _, read = ends[0], id] {
    std::string rest;
    const auto keep = [&](std::string s) {
      if (!s.empty() && s.back() == '\r') s.pop_back();
      std::lock_guard lock(state->m);
      if (state->lines.size() < 5000) state->lines.push_back(zen::detail::whole_text(s));
      if (state->news) state->news();
    };
    char bytes[4096];
    for (ssize_t n; (n = ::read(read, bytes, sizeof bytes)) > 0 || (n < 0 && errno == EINTR);) {
      if (n > 0) rest.append(bytes, std::size_t(n));
      for (std::size_t end; (end = rest.find('\n')) != std::string::npos; rest.erase(0, end + 1)) keep(rest.substr(0, end));
    }
    if (!rest.empty()) keep(rest);
    // What it started may hold the pipe longer than it lives, and the other way about.
    int status = 0;
    while (::waitpid(id, &status, 0) < 0 && errno == EINTR) {}
    ::close(read);
    std::lock_guard lock(state->m);
    state->code = WIFSIGNALED(status) ? 128 + WTERMSIG(status) : WEXITSTATUS(status);
    if (state->news) state->news();
  }).detach();
}
Errand::~Errand() {
  std::lock_guard lock(_->m);
  _->news = nullptr;
  if (_->to >= 0) ::close(std::exchange(_->to, -1));
}
void Errand::tell(const std::string& row) {
  const std::string all = row + "\n";
  for (std::size_t at = 0; _->to >= 0 && at < all.size();) {
    const ssize_t n = ::write(_->to, all.data() + at, all.size() - at);
    if (n < 0 && errno != EINTR) return;
    if (n > 0) at += std::size_t(n);
  }
}
void Errand::on_news(std::function<void()> what) {
  std::lock_guard lock(_->m);
  _->news = std::move(what);
}

std::vector<std::string> Errand::said() {
  std::lock_guard lock(_->m);
  return std::exchange(_->lines, {});
}
std::optional<unsigned long> Errand::ended() {
  std::lock_guard lock(_->m);
  return _->lines.empty() ? _->code : std::nullopt;
}

} // namespace terminal
