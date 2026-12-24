// The person's dialog on Linux (approvals.hpp): a program of its own, weaveros-ask, which is beside the session's (ask/
// says why, and what it guards). It is started with the question on a socket that no other program can open, and the
// answer comes back on that and nowhere else. What it says that is no answer, and that it ends without one, leaves the
// question where it is: it is asked again a while later, for as long as it waits.

#include "approvals.hpp"
#include "names.hpp"

#include <zengine/kept.hpp>

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <cstring>

namespace living {

namespace {

namespace fs = std::filesystem;

std::string put(const Question& q, bool programs) {
  zen::Kept all(zen::Kept::Map{});
  all["title"] = "WeaverOS asks you", all["instruction"] = q.instruction, all["content"] = q.content, all["notify"] = q.notify;
  all["later"] = q.later, all["key"] = q.key, all["question"] = std::int64_t(q.id);
  if (programs) all["programs"] = "yes";
  const auto choices = [&](bool first) {
    zen::Kept rows(zen::Kept::List{});
    for (const Button& b : buttons_of(q, first)) {
      zen::Kept row(zen::Kept::Map{});
      row["id"] = std::int64_t(b.id), row["words"] = b.words;
      if (const Choice c = choice_of(b.id, q.seed); c == Choice::AllowBuild || c == Choice::AllowRebuilds) row["allows"] = "yes";
      rows.push(std::move(row));
    }
    return rows;
  };
  all["choices"] = choices(false);
  if (q.first) {
    zen::Kept first(zen::Kept::Map{});
    first["instruction"] = q.first.bold, first["content"] = q.first.plain, first["choices"] = choices(true);
    all["first"] = std::move(first);
  }
  return all.to_text();
}

/// The program, for one question. It goes when this does.
class Window {
public:
  Window(const Question& q, bool programs, std::string* why) {
    std::error_code bad;
    const fs::path program = fs::read_symlink("/proc/self/exe", bad).parent_path() / ask_program;
    int ends[2];
    if (::socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, ends) != 0) {
      *why = std::string("no socket for it could be made: ") + std::strerror(errno);
      return;
    }
    posix_spawn_file_actions_t files;
    ::posix_spawn_file_actions_init(&files);
    ::posix_spawn_file_actions_addopen(&files, 0, "/dev/null", O_RDONLY, 0);
    ::posix_spawn_file_actions_adddup2(&files, ends[1], 3);
    ::posix_spawn_file_actions_addclosefrom_np(&files, 4);
    char* const args[] = {const_cast<char*>(ask_program), nullptr};
    const int no = ::posix_spawn(&_id, program.c_str(), &files, nullptr, args, environ);
    ::posix_spawn_file_actions_destroy(&files);
    ::close(ends[1]);
    _door = ends[0];
    if (no != 0) {
      _id = 0, *why = program.string() + " could not be started: " + std::strerror(no);
      return;
    }
    const std::string words = put(q, programs);
    if (::send(_door, words.data(), words.size(), MSG_NOSIGNAL) != ssize_t(words.size())) *why = std::string("the question could not be handed over: ") + std::strerror(errno);
  }
  ~Window() {
    if (_door >= 0) ::close(_door); // which it takes for the end
    if (_id == 0) return;
    for (int i = 0; i < 100; ++i) {
      if (::waitpid(_id, nullptr, WNOHANG) != 0) return;
      ::usleep(10'000);
    }
    ::kill(_id, SIGKILL), (void)::waitpid(_id, nullptr, 0);
  }
  Window(const Window&) = delete;
  Window& operator=(const Window&) = delete;

  void say(const std::string& words) { (void)!::send(_door, words.data(), words.size(), MSG_NOSIGNAL); }
  /// What it said within a tenth of a second, or nothing. `gone`: it says no more.
  std::string heard(bool* gone) {
    pollfd p{_door, POLLIN, 0};
    char words[2048];
    if (::poll(&p, 1, 100) <= 0) return {};
    const ssize_t n = ::recv(_door, words, sizeof words, 0);
    *gone = n <= 0;
    return n > 0 ? std::string(words, std::size_t(n)) : std::string();
  }

private:
  pid_t _id = 0;
  int _door = -1;
};

} // namespace

const bool Asker::tells_programs = true;

Choice Asker::show(const Question& q) {
  int wait = 0;
  using Clock = std::chrono::steady_clock;
  Clock::time_point remarked{}; // one that goes on pressing fills no log
  while (true) {
    std::string why;
    bool gone = false;
    {
      bool takes = _programs;
      Window window(q, takes, &why);
      while (why.empty()) {
        if (_programs != takes) takes = !takes, window.say(takes ? "take" : "refuse");
        std::string said = window.heard(&gone);
        const bool by_program = said.ends_with(" program") && said != "a program";
        if (by_program) said.resize(said.size() - std::strlen(" program"));
        std::lock_guard lock(_m);
        if (_stop || _dropped == q.id) return Choice::NotNow;
        if (said == "up") _in_the_way.clear(), wait = 0;
        else if (said == "put off") return _by_program = by_program, Choice::NotNow;
        else if (said.starts_with("pressed ")) return _by_program = by_program, choice_of(std::atoi(said.c_str() + 8), q.seed);
        else if (said == "a program") {
          _warned = true;
          if (Clock::now() - remarked < std::chrono::milliseconds(900)) continue;
          remarked = Clock::now();
          _remarks.push_back("a program pressed a button or a key in the dialog about '" + q.key + "', and it was not taken: the dialog says what that means");
        }
        else if (said == "seen") _seen = true;
        else if (said.starts_with("cannot ")) why = said.substr(7);
        else if (gone) why = "its window went before it was answered";
      }
    }
    // Sooner at first, as whoever is at a machine that just came up; then once a minute, for as long as it takes.
    wait = std::min(60, wait ? wait * 2 : 3);
    std::unique_lock lock(_m);
    _in_the_way = why;
    if (_cv.wait_for(lock, std::chrono::seconds(wait), [&] { return _stop || _dropped == q.id; })) return Choice::NotNow;
  }
}

} // namespace living
