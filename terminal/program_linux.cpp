#include "program.hpp"
#include "shell_says.hpp"
#include "desk_door.hpp"
#include "hold.hpp"

#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/eventfd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <mutex>
#include <thread>
#include <utility>

namespace terminal {

namespace {
constexpr std::size_t most_held = 1024 * 1024;
constexpr std::size_t most_typed = 4 * 1024 * 1024; ///< and not read by the program: then no more is taken
constexpr int last_words = 80; ///< milliseconds without a word, after which one that has ended has said all

void close(int& f) {
  if (f >= 0) ::close(f);
  f = -1;
}
} // namespace

/// This same program is started again as what keeps a tab (hold_linux.cpp), whichever program it is that runs others: the
/// terminal, or a test. So that is looked at before `main` and before anything of the program's own has begun.
[[gnu::constructor]] static void keep_a_tab(int count, char** args) {
  if (count > 2 && std::strcmp(args[1], "--hold") == 0) ::_exit(hold(count - 2, args + 2));
}

struct Program::Impl {
  std::string trouble;
  std::function<void()> wake;
  int screen = -1; ///< this end of its terminal
  int door = -1;   ///< to what keeps it (hold_linux.cpp)
  int poked = ::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
  pid_t keeper = 0;

  mutable std::mutex m; // all below
  std::string held, typed;
  bool over = false, stop = false;
  std::optional<unsigned long> code;
  pid_t id = 0;
  int columns = 0, rows = 0;
  std::thread thread;

  void poke() const {
    const std::uint64_t one = 1;
    (void)!::write(poked, &one, sizeof one);
  }
  /// What the keeper says: "runs <id>", "ended <code>", "cannot <why>". False: it is gone.
  bool hear() {
    char words[64] = {};
    const ssize_t n = ::recv(door, words, sizeof words - 1, MSG_DONTWAIT);
    if (n < 0) return errno == EAGAIN || errno == EINTR;
    const std::string said(words, std::size_t(n));
    const long number = said.find(' ') == std::string::npos ? 0 : std::atol(said.c_str() + said.find(' '));
    std::lock_guard lock(m);
    if (said.starts_with("runs")) id = pid_t(number);
    else if (said.starts_with("ended")) code = (unsigned long)number;
    else if (said.starts_with("cannot")) trouble = "it could not be started: " + std::string(std::strerror(int(number)));
    else if (!code) code = 1; // it was ended by somebody, and what it kept is told to end by its terminal
    return n > 0;
  }

  void work() {
    std::string bytes(64 * 1024, '\0'), now;
    using Clock = std::chrono::steady_clock;
    std::optional<Clock::time_point> since; // it has ended
    bool closed = false; // nobody has the other end of its terminal open, or nobody had when it was last looked at
    while (true) {
      bool room, ended;
      {
        std::lock_guard lock(m);
        if (stop) break;
        room = held.size() < most_held, ended = code.has_value();
        if (ended && !since) since = Clock::now();
        if (now.empty()) now.swap(typed);
      }
      const short wanted = short((room ? POLLIN : 0) | (now.empty() ? 0 : POLLOUT));
      pollfd on[3] = {{poked, POLLIN, 0}, {door, POLLIN, 0}, {closed ? -1 : screen, wanted, 0}};
      const int some = ::poll(on, 3, ended && room ? (closed ? 0 : last_words) : closed ? 100 : -1);
      if (some < 0 && errno != EINTR) break;
      if (some <= 0) on[0].revents = on[1].revents = on[2].revents = 0;
      if (on[0].revents) {
        std::uint64_t n = 0;
        (void)!::read(poked, &n, sizeof n);
      }
      if (on[1].revents && !hear()) {
        close(door);
        if (wake) wake();
      }
      bool said = false;
      if (on[2].revents & POLLOUT) {
        const ssize_t n = ::write(screen, now.data(), now.size());
        if (n > 0) now.erase(0, std::size_t(n));
        else if (n < 0 && errno != EAGAIN && errno != EINTR) now.clear();
      }
      if (closed || (on[2].revents & (POLLIN | POLLHUP | POLLERR))) {
        const ssize_t n = room ? ::read(screen, bytes.data(), bytes.size()) : 0;
        if (room) closed = n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR);
        else if (on[2].revents & POLLHUP) ::usleep(5'000); // what is there waits for room, and this cannot be waited on
        if (n > 0) {
          said = true;
          std::lock_guard lock(m);
          held.append(bytes.data(), std::size_t(n));
        }
      }
      if (said && wake) wake();
      // Something it started may hold its terminal open for as long as it likes, so it is not waited for.
      if (ended && room && ((!said && (some == 0 || closed)) || Clock::now() - *since > std::chrono::seconds(1))) break;
    }
    {
      std::lock_guard lock(m);
      over = true;
    }
    if (wake) wake();
  }
};

Program::Program(const Start& line, int columns, int rows, const std::filesystem::path& folder, std::function<void()> wake, Door* door) : _(std::make_unique<Impl>()) {
  Impl& p = *_;
  p.wake = std::move(wake), p.columns = columns, p.rows = rows;
  int theirs = -1, ends[2] = {-1, -1};
  const auto fail = [&](const char* what, int error) { p.trouble = std::string(what) + ": " + std::strerror(error), close(theirs); };
  p.screen = ::posix_openpt(O_RDWR | O_NOCTTY | O_CLOEXEC | O_NONBLOCK);
  char name[128];
  if (p.screen >= 0 && ::grantpt(p.screen) == 0 && ::unlockpt(p.screen) == 0 && ::ptsname_r(p.screen, name, sizeof name) == 0) theirs = ::open(name, O_RDWR | O_NOCTTY | O_CLOEXEC);
  if (theirs < 0) {
    fail("Linux gave no pseudo terminal", errno);
    return;
  }
  termios how{};
  if (::tcgetattr(theirs, &how) == 0) how.c_iflag |= IUTF8, how.c_cc[VERASE] = 0x7f, (void)::tcsetattr(theirs, TCSANOW, &how); // a letter is taken back whole
  const winsize size{(unsigned short)rows, (unsigned short)columns, 0, 0};
  (void)::ioctl(theirs, TIOCSWINSZ, &size);
  if (::socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, ends) != 0) {
    fail("no socket could be made", errno);
    return;
  }

  std::vector<char*> args{const_cast<char*>("weaveros"), const_cast<char*>("--hold")};
  std::string words = line;
  for (std::size_t at = 0; at <= words.size();) {
    args.push_back(words.data() + at);
    at = std::min(words.find('\0', at), words.size()) + 1;
  }
  args.push_back(nullptr);
  posix_spawn_file_actions_t files;
  ::posix_spawn_file_actions_init(&files);
  if (!folder.empty()) ::posix_spawn_file_actions_addchdir_np(&files, folder.c_str());
  // Put aside first: 0 to 3 may be among them, in a program that was started with one of those closed.
  const int far_screen = ::fcntl(theirs, F_DUPFD_CLOEXEC, 10), far_door = ::fcntl(ends[1], F_DUPFD_CLOEXEC, 10);
  for (int i = 0; i < 3; ++i) ::posix_spawn_file_actions_adddup2(&files, far_screen, i);
  ::posix_spawn_file_actions_adddup2(&files, far_door, 3);
  // A door's far ends are 4 and 5, there and in the program itself (hold_linux.cpp). No other program is told of any.
  int far[2] = {-1, -1};
  const bool given = door && door->far_end(0) >= 0 && door->far_end(1) >= 0;
  for (int i = 0; given && i < 2; ++i) far[i] = ::fcntl(int(door->far_end(i)), F_DUPFD_CLOEXEC, 10), ::posix_spawn_file_actions_adddup2(&files, far[i], 4 + i);
  ::posix_spawn_file_actions_addclosefrom_np(&files, given ? 6 : 4);
  std::vector<char*> around;
  for (char** each = environ; *each; ++each)
    if (std::strncmp(*each, "WEAVEROS_DOOR=", 14) != 0) around.push_back(*each);
  std::string said = "WEAVEROS_DOOR=4 5";
  if (given) around.push_back(said.data());
  around.push_back(nullptr);
  // This same file, also when a newer one is in its place by now.
  const int no = ::posix_spawn(&p.keeper, "/proc/self/exe", &files, nullptr, args.data(), around.data());
  for (const int f : far)
    if (f >= 0) ::close(f);
  if (door) door->given();
  ::posix_spawn_file_actions_destroy(&files);
  ::close(far_screen), ::close(far_door), close(theirs), ::close(ends[1]);
  p.door = ends[0];
  if (no != 0) {
    p.keeper = 0, fail("it could not be started", no);
    return;
  }
  // What it says first is whether the program could be started at all.
  pollfd first{p.door, POLLIN, 0};
  if (::poll(&first, 1, 5000) > 0) (void)p.hear();
  else p.trouble = "it could not be started: what keeps it did not answer";
  if (p.trouble.empty()) p.thread = std::thread([&p] { p.work(); });
}

Program::~Program() {
  Impl& p = *_;
  {
    std::lock_guard lock(p.m);
    p.stop = true;
  }
  p.poke();
  if (p.thread.joinable()) p.thread.join();
  close(p.screen), close(p.door); // the program, and all it started: the keeper sees to it, and ends itself
  if (p.keeper > 0) std::thread([id = p.keeper] { (void)::waitpid(id, nullptr, 0); }).detach();
  close(p.poked);
}

const std::string& Program::trouble() const { return _->trouble; }
unsigned long Program::process() const {
  std::lock_guard lock(_->m);
  return (unsigned long)_->id;
}

bool Program::alone() const {
  std::lock_guard lock(_->m);
  if (_->screen < 0 || _->id <= 0 || ::tcgetpgrp(_->screen) != _->id) return false;
  // What was sent to the background runs on without the screen.
  const std::string id = std::to_string(_->id);
  long child = 0;
  return !(std::ifstream("/proc/" + id + "/task/" + id + "/children") >> child);
}
std::filesystem::path Program::in() const {
  std::error_code none;
  return std::filesystem::read_symlink("/proc/" + std::to_string(process()) + "/cwd", none);
}

std::string Program::take(std::size_t most) {
  std::string out;
  bool was_full = false;
  {
    std::lock_guard lock(_->m);
    was_full = _->held.size() >= most_held;
    if (_->held.size() <= most) out.swap(_->held);
    else out = _->held.substr(0, most), _->held.erase(0, most);
  }
  if (was_full) _->poke();
  return out;
}
void Program::type(std::string_view bytes) {
  if (bytes.empty()) return;
  {
    std::lock_guard lock(_->m);
    if (_->typed.size() + bytes.size() > most_typed) return;
    _->typed += bytes;
  }
  _->poke();
}
void Program::resize(int columns, int rows) {
  std::lock_guard lock(_->m);
  if (_->screen < 0 || (columns == _->columns && rows == _->rows)) return;
  _->columns = columns, _->rows = rows;
  const winsize size{(unsigned short)rows, (unsigned short)columns, 0, 0};
  (void)::ioctl(_->screen, TIOCSWINSZ, &size); // and Linux tells the program
}
std::optional<unsigned long> Program::ended() const {
  std::lock_guard lock(_->m);
  if (!_->trouble.empty()) return 1;
  return _->over && _->held.empty() ? _->code : std::nullopt;
}

// ---- what is started, and finding it ----

Start start_of(const std::filesystem::path& program, const std::vector<std::string>& words) {
  Start line = program.string();
  for (const std::string& each : words) line += '\0' + each.substr(0, each.find('\0'));
  return line;
}

std::string shown(const Start& start) {
  if (start.find('\0') == std::string::npos) return start; // a file by itself
  std::string out;
  for (std::size_t at = 0; at <= start.size();) {
    const std::size_t end = std::min(start.find('\0', at), start.size());
    std::string word = start.substr(at, end - at);
    if (word.empty() || word.find_first_of(" \t\n\"'\\|&;<>()$`*?[]#~") != std::string::npos) { // as it would have to be typed
      std::string quoted = "'";
      for (const char c : word) quoted += c == '\'' ? "'\\''" : std::string(1, c);
      word = quoted + "'";
    }
    out += (at > 0 ? " " : "") + word;
    at = end + 1;
  }
  return out;
}

namespace {

/// A command taken apart as a shell does it, with '...', "..." and \. What a shell would fill in or join, nothing here does;
/// so it is said, and not handed on as if it were a letter like any other.
struct Taken {
  std::vector<std::string> words;
  std::string wrong;
  char shells = 0; ///< the letter that is a shell's to do
};
Taken take_apart(const std::string& s) {
  Taken out;
  std::string word;
  bool in = false;
  for (std::size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    if (c == ' ' || c == '\t' || c == '\n') {
      if (in) out.words.push_back(std::exchange(word, {}));
      in = false;
      continue;
    }
    if (c == '~' && !in && (i + 1 == s.size() || s[i + 1] == '/' || s[i + 1] == ' ')) {
      const char* home = std::getenv("HOME");
      word += home ? home : "~", in = true;
      continue;
    }
    in = true;
    if (c == '\'') {
      const std::size_t end = s.find('\'', i + 1);
      if (end == std::string::npos) return out.wrong = "a ' is not closed", out;
      word += s.substr(i + 1, end - i - 1), i = end;
    } else if (c == '"') {
      for (++i; i < s.size() && s[i] != '"'; ++i) {
        if (s[i] == '\\' && i + 1 < s.size() && std::strchr("\"\\$`", s[i + 1])) ++i;
        else if (s[i] == '$' || s[i] == '`') out.shells = s[i];
        word += s[i];
      }
      if (i == s.size()) return out.wrong = "a \" is not closed", out;
    } else if (c == '\\') {
      if (i + 1 < s.size()) word += s[++i];
    } else {
      if (std::strchr("|&;<>()$`*?[", c)) out.shells = c;
      word += c;
    }
  }
  if (in) out.words.push_back(word);
  return out;
}

bool can_run(const std::filesystem::path& file) {
  std::error_code none;
  return std::filesystem::is_regular_file(file, none) && ::access(file.c_str(), X_OK) == 0;
}

} // namespace

Start shell_of(const std::string& word) {
  const char* own = std::getenv("SHELL");
  const std::filesystem::path shell = own && *own == '/' && can_run(own) ? own : "/bin/sh";
  // Only bash can be asked so far. `env` puts it around the shell, and is that shell from then on.
  if (word.empty() || shell.filename() != "bash" || !can_run("/usr/bin/env")) return start_of(shell, {});
  return start_of("/usr/bin/env", {"PROMPT_COMMAND=" + bash_says(word), shell.string()});
}

Found find_program(const std::string& command, const std::filesystem::path& folder) {
  Taken t = take_apart(command);
  if (!t.wrong.empty()) return {{}, t.wrong, {}};
  if (t.words.empty()) return {{}, "there is no program in it", {}};
  if (t.shells) {
    std::string quoted;
    for (const char c : command) quoted += c == '\'' ? "'\\''" : std::string(1, c);
    return {{}, std::string("`") + t.shells + "` is for a shell to do, and there is none in between", "run sh -c '" + quoted + "'   or put it in quotes"};
  }
  const std::string name = t.words.front();
  t.words.erase(t.words.begin());
  std::error_code none;
  if (name.find('/') != std::string::npos) {
    const std::filesystem::path file = (folder / name).lexically_normal();
    if (can_run(file)) return {start_of(file, t.words), {}, {}};
    return {{}, "'" + name + "' " + (!std::filesystem::exists(file, none) ? "is not there" : std::filesystem::is_directory(file, none) ? "is a folder, and no program" : "is a file, and may not be run"), {}};
  }
  // Not in the folder it runs in, also when the PATH has an empty place in it, which means that one: a file dropped there would be it.
  const char* path = std::getenv("PATH");
  const std::string all = path ? path : "/usr/local/bin:/usr/bin:/bin";
  for (std::size_t at = 0; at <= all.size();) {
    const std::size_t end = std::min(all.find(':', at), all.size());
    const std::filesystem::path in = all.substr(at, end - at);
    if (in.is_absolute() && can_run(in / name)) return {start_of(in / name, t.words), {}, {}};
    at = end + 1;
  }
  return {{}, "there is no program called '" + name + "' on your PATH", {}};
}

void renew_path() {}

} // namespace terminal
