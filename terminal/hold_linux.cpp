// What keeps a program of a tab, and all that it starts: a process of this same program's, one for each tab, started with
// the program's terminal and a socket to the window (program_linux.cpp). It does what a job does on Windows. Whatever is
// started below it and loses its parent becomes its child, also what puts itself apart as a daemon does; so it finds all of
// them, whether there is a systemd or not. When the window closes the socket, or is gone, however it went, all of them are
// told to end (SIGHUP), and what is still there after a second is ended.
//
// Out of its reach is what somebody else starts for a program, such as systemd when it is asked to (`systemd-run --user`),
// and what runs as another account by then (`sudo`): that is only told, by the terminal that is gone.

#include "hold.hpp"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace terminal {

namespace {

constexpr int door = 3;

double now() {
  timespec t{};
  ::clock_gettime(CLOCK_MONOTONIC, &t);
  return double(t.tv_sec) + double(t.tv_nsec) / 1e9;
}

void say(const char* what, long number) {
  char words[64];
  const int n = std::snprintf(words, sizeof words, "%s %ld", what, number);
  (void)::send(door, words, std::size_t(n), MSG_NOSIGNAL);
}

/// All that run below this one, whoever started them.
std::vector<pid_t> below() {
  std::map<pid_t, std::vector<pid_t>> of;
  std::error_code bad;
  for (const auto& each : std::filesystem::directory_iterator("/proc", bad)) {
    const std::string name = each.path().filename().string();
    if (name.find_first_not_of("0123456789") != std::string::npos) continue;
    std::ifstream in(each.path() / "stat");
    std::string line;
    if (!std::getline(in, line)) continue;
    // "<id> (<name>) <state> <parent> ...", and the name may have anything in it.
    const std::size_t end = line.rfind(')');
    if (end == std::string::npos || end + 4 >= line.size() || line[end + 2] == 'Z') continue;
    of[pid_t(std::atol(line.c_str() + end + 4))].push_back(pid_t(std::atol(name.c_str())));
  }
  std::vector<pid_t> all{::getpid()};
  for (std::size_t i = 0; i < all.size(); ++i)
    if (const auto at = of.find(all[i]); at != of.end()) all.insert(all.end(), at->second.begin(), at->second.end());
  all.erase(all.begin());
  return all;
}

/// What the program finds around it: what kind of terminal this is, and nothing of the one that this was started from.
void put_around() {
  for (const char* gone : {"TERMCAP", "LINES", "COLUMNS", "WINDOWID", "TMUX", "TMUX_PANE", "STY", "WINDOW", "TERM_PROGRAM", "TERM_PROGRAM_VERSION", "VTE_VERSION",
                           "KONSOLE_VERSION", "COLORFGBG", "WT_SESSION", "XDG_ACTIVATION_TOKEN", "DESKTOP_STARTUP_ID", "WEAVEROS_TERMINAL_TOLD"})
    ::unsetenv(gone);
  ::setenv("TERM", "xterm-256color", 1), ::setenv("COLORTERM", "truecolor", 1);
  // What is drawn is UTF-8. Where nothing at all is said about letters, a program would take them for those of 1968.
  if (!std::getenv("LANG") && !std::getenv("LC_ALL") && !std::getenv("LC_CTYPE")) ::setenv("LANG", "C.UTF-8", 1);
}

int code_of(int status) { return WIFSIGNALED(status) ? 128 + WTERMSIG(status) : WEXITSTATUS(status); } // as shells say it

} // namespace

int hold(int count, char** args) {
  if (count < 1) return 2;
  ::fcntl(door, F_SETFD, FD_CLOEXEC);
  (void)::setsid(); // no key that is pressed where the window was started from is for this
  ::prctl(PR_SET_CHILD_SUBREAPER, 1);
  sigset_t children, before;
  ::sigemptyset(&children), ::sigaddset(&children, SIGCHLD);
  ::sigprocmask(SIG_BLOCK, &children, &before);
  const int ends = ::signalfd(-1, &children, SFD_CLOEXEC | SFD_NONBLOCK);
  int failed[2] = {-1, -1};
  if (::pipe2(failed, O_CLOEXEC) != 0) return say("cannot", errno), 1;

  const pid_t program = ::fork();
  if (program < 0) return say("cannot", errno), 1;
  if (program == 0) {
    (void)::setsid();
    (void)::ioctl(0, TIOCSCTTY, 0);
    for (int s = 1; s < 32; ++s) (void)::signal(s, SIG_DFL); // what the window ignores is nothing to it
    ::sigemptyset(&before);
    ::sigprocmask(SIG_SETMASK, &before, nullptr);
    put_around();
    args[count] = nullptr;
    ::execv(args[0], args);
    const int why = errno;
    (void)!::write(failed[1], &why, sizeof why);
    ::_exit(127);
  }
  ::close(failed[1]);
  // The terminal is the program's alone from here on, so that it is closed when the program and all of its own have.
  const int nothing = ::open("/dev/null", O_RDWR | O_CLOEXEC);
  for (int i = 0; i < 3; ++i) ::dup2(nothing, i);
  for (const int s : {SIGHUP, SIGINT, SIGQUIT, SIGPIPE}) (void)::signal(s, SIG_IGN);
  int why = 0;
  if (::read(failed[0], &why, sizeof why) == ssize_t(sizeof why)) return (void)::waitpid(program, nullptr, 0), say("cannot", why), 1;
  ::close(failed[0]);
  say("runs", program);

  const auto look = [&] { // at who has ended
    signalfd_siginfo one;
    while (::read(ends, &one, sizeof one) > 0) {}
    int status = 0;
    for (pid_t id; (id = ::waitpid(-1, &status, WNOHANG)) > 0;)
      if (id == program) say("ended", code_of(status));
  };
  // Until the window has no more use for it: also once the program has ended, as what it left behind belongs to the tab.
  while (true) {
    pollfd on[2] = {{ends, POLLIN, 0}, {door, POLLIN, 0}};
    if (::poll(on, 2, -1) < 0 && errno != EINTR) break;
    if (on[0].revents) look();
    char words[16];
    if (on[1].revents && ::recv(door, words, sizeof words, MSG_DONTWAIT) <= 0) break;
  }
  for (const pid_t each : below()) (void)::kill(each, SIGHUP), (void)::kill(each, SIGCONT);
  for (const double from = now(); now() - from < 6;) {
    look();
    const std::vector<pid_t> left = below();
    if (left.empty()) break;
    // Stopped first, all of them, so that none starts another while it is looked for.
    if (now() - from > 1) {
      for (const pid_t each : left) (void)::kill(each, SIGSTOP);
      for (const pid_t each : below()) (void)::kill(each, SIGKILL);
    }
    ::usleep(20'000);
  }
  return 0;
}

} // namespace terminal
