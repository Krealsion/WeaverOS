// A program of a tab on Linux, as it is run there: that all it says arrives, that it is told what a terminal tells, and that
// nothing it starts is there when the tab is not, however far apart that puts itself.

#include "program.hpp"
#include "signal.hpp"

#include <door.hpp>
#include <zengine/rehearsal.hpp>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <thread>

using namespace terminal;

namespace {
/// "@7" in a script or a word: how long a `sleep` takes, as only this run of the test says it.
std::string own(std::string s) {
  static const std::string run = std::format("999.{}", ::getpid()); // one that it forks says the same
  for (std::size_t at; (at = s.find('@')) != std::string::npos;) s.replace(at, 1, run);
  return s;
}
Found shell(const std::string& script) { return {start_of("/bin/sh", {"-c", script}), {}, {}}; }

struct Runs {
  std::unique_ptr<Program> p;
  std::string said;
  explicit Runs(const std::string& script, int columns = 80, int rows = 24) : p(std::make_unique<Program>(shell(own(script)).line, columns, rows, "/", std::function<void()>{})) {}
  bool until(const std::string& words, double seconds = 5) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
    while (said.find(words) == std::string::npos && std::chrono::steady_clock::now() < end) said += p->take(), std::this_thread::sleep_for(std::chrono::milliseconds(2));
    return said.find(words) != std::string::npos;
  }
  long ends(double seconds = 10) { ///< with what; -1: it did not
    const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
    while (!p->ended() && std::chrono::steady_clock::now() < end) said += p->take(), std::this_thread::sleep_for(std::chrono::milliseconds(2));
    return p->ended() ? long(*p->ended()) : -1;
  }
};

/// How many processes there are with this word on their command line.
int with(const std::string& said) {
  const std::string word = own(said);
  int n = 0;
  std::error_code none;
  for (const auto& each : std::filesystem::directory_iterator("/proc", none)) {
    const std::string name = each.path().filename().string();
    if (name.find_first_not_of("0123456789") != std::string::npos || std::atoi(name.c_str()) == ::getpid()) continue;
    std::ifstream in(each.path() / "cmdline", std::ios::binary);
    std::string line;
    std::getline(in, line, '\n'); // which throws nothing when that one has just gone
    n += line.find(word) != std::string::npos;
  }
  return n;
}
bool none_with(const std::string& word, double seconds) {
  const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
  while (with(word) > 0 && std::chrono::steady_clock::now() < end) std::this_thread::sleep_for(std::chrono::milliseconds(20));
  return with(word) == 0;
}
} // namespace

ZEN_TEST("all it says arrives, to the last word, and then how it ended") {
  Runs r("seq 1 200000; printf last; exit 7");
  ZEN_CHECK_SAME(r.ends(20), 7L);
  ZEN_CHECK(r.said.ends_with("200000\r\nlast"));
  ZEN_CHECK_SAME(std::ranges::count(r.said, '\n'), 200000);
  ZEN_CHECK_SAME(Runs("kill -9 $$").ends(), 137L); // as a shell says it
}

ZEN_TEST("what it leaves behind keeps neither its end nor its last words") {
  Runs r("sleep @1 & echo said and done");
  const auto from = std::chrono::steady_clock::now();
  ZEN_CHECK_SAME(r.ends(), 0L);
  ZEN_CHECK(std::chrono::steady_clock::now() - from < std::chrono::seconds(2) && r.said == "said and done\r\n");
  ZEN_CHECK_SAME(with("@1"), 1); // it belongs to the tab, which is there yet
  r.p.reset();
  ZEN_CHECK(none_with("@1", 4));
}

ZEN_TEST("with the tab goes all that was started in it, however it puts itself apart") {
  // In the background, in a session of its own, one that nobody waits for, and one that will not hear of it.
  Runs r("sleep @21 & setsid sleep @22 & (setsid sh -c 'sleep @23 & sleep @24' >/dev/null 2>&1 </dev/null &) ; "
         "nohup sh -c 'trap \"\" HUP TERM; sleep @25' >/dev/null 2>&1 & sleep 0.3; echo all up; cat");
  ZEN_CHECK(r.until("all up"));
  for (const char* each : {"@21", "@22", "@23", "@24", "@25"}) ZEN_CHECK_SAME(with(std::string("sleep\0", 6) + each), 1);
  r.p.reset();
  ZEN_CHECK(none_with("@2", 5));
}

ZEN_TEST("one that starts others as fast as it can is ended too") {
  Runs r("f() { while :; do sleep @3 & sleep 0.01; done; }; trap '' HUP; f & f & echo going; f");
  ZEN_CHECK(r.until("going"));
  std::this_thread::sleep_for(std::chrono::milliseconds(300));
  r.p.reset();
  ZEN_CHECK(none_with("@3", 7));
}

ZEN_TEST("a window that is ended in the middle, by whatever, takes its programs with it") {
  // Another process has the tab, and is killed: it tells nobody.
  const pid_t window = ::fork();
  if (window == 0) {
    Runs r("trap '' HUP; sleep @4 & sleep @4");
    ::pause();
  }
  const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (with("@4") < 3 && std::chrono::steady_clock::now() < end) std::this_thread::sleep_for(std::chrono::milliseconds(20));
  ZEN_CHECK(with("@4") >= 3);
  ::kill(window, SIGKILL), ::waitpid(window, nullptr, 0);
  ZEN_CHECK(none_with("@4", 5));
}

ZEN_TEST("when what keeps a tab is ended itself, the program hears of it and the tab says so") {
  Runs r("trap 'echo told; exit 5' HUP; echo $PPID.; while :; do sleep 0.05; done");
  ZEN_CHECK(r.until("."));
  ::kill(pid_t(std::atol(r.said.c_str())), SIGKILL);
  ZEN_CHECK(r.until("told"));
  ZEN_CHECK_SAME(r.ends(), 1L); // how it ended itself nobody heard
}

ZEN_TEST("one that is asked to end may put down what it has") {
  const std::string file = std::format("/tmp/weaveros-test-program-{}", ::getpid());
  // In a session of its own, which the end of the terminal says nothing to: it hears it from what keeps the tab.
  Runs r("setsid sh -c 'trap \"echo kept > " + file + "; exit\" HUP; echo up; while :; do sleep 0.05; done' & cat");
  ZEN_CHECK(r.until("up"));
  r.p.reset();
  for (int i = 0; i < 200 && !std::filesystem::exists(file); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
  ZEN_CHECK(std::filesystem::exists(file));
  std::filesystem::remove(file);
}

ZEN_TEST("it has a terminal of its own, is told its size and what it is, and hears keys") {
  ::setenv("TMUX", "another", 1), ::setenv("LINES", "7", 1); // as where this was started from a terminal
  Runs r("stty size; echo [$TMUX$LINES]; echo $TERM; trap 'stty size' WINCH; read line; echo \"[$line]\"; while :; do sleep 0.05; done", 100, 30);
  ZEN_CHECK(r.until("xterm-256color"));
  ZEN_CHECK(r.said.starts_with("30 100\r\n[]\r\n"));
  r.p->type("caf\xc3\xa9x\x7f\x7f\x7f" "fe\r"); // a letter of two bytes is taken back whole
  ZEN_CHECK(r.until("[cafe]"));
  r.p->resize(120, 40);
  ZEN_CHECK(r.until("40 120"));
  r.p->type("\x03"); // Ctrl+C is the terminal's to say
  ZEN_CHECK_SAME(r.ends(), 130L);
}

ZEN_TEST("one that floods waits for whoever reads it, and one that reads nothing keeps nobody") {
  Runs r("yes this is said without an end");
  std::this_thread::sleep_for(std::chrono::milliseconds(700));
  ZEN_CHECK(r.p->take(1u << 30).size() < 2u << 20);
  ZEN_CHECK(r.until("without", 1));
  Runs deaf("sleep 100");
  for (int i = 0; i < 100; ++i) deaf.p->type(std::string(100'000, 'x')); // more than it is given room for
  const auto from = std::chrono::steady_clock::now();
  deaf.p.reset();
  ZEN_CHECK(std::chrono::steady_clock::now() - from < std::chrono::milliseconds(500));
}

ZEN_TEST("whose program took a connection is known, and that none did") {
  sockaddr_in at{};
  at.sin_family = AF_INET, at.sin_addr.s_addr = ::htonl(INADDR_LOOPBACK);
  socklen_t size = sizeof at;
  const int door = ::socket(AF_INET, SOCK_STREAM, 0);
  ZEN_CHECK(::bind(door, reinterpret_cast<sockaddr*>(&at), size) == 0 && ::listen(door, 4) == 0 && ::getsockname(door, reinterpret_cast<sockaddr*>(&at), &size) == 0);
  const int first = ::socket(AF_INET, SOCK_STREAM, 0), second = ::socket(AF_INET, SOCK_STREAM, 0);
  ZEN_CHECK(::connect(first, reinterpret_cast<const sockaddr*>(&at), size) == 0);
  int taken = -1;
  std::thread late([&] { std::this_thread::sleep_for(std::chrono::milliseconds(200)), taken = ::accept(door, nullptr, nullptr); });
  const auto from = [](int s) {
    sockaddr_in own{};
    socklen_t n = sizeof own;
    ZEN_CHECK(::getsockname(s, reinterpret_cast<sockaddr*>(&own), &n) == 0);
    return ::ntohs(own.sin_port);
  };
  const auto took = living::who_took(::ntohs(at.sin_port), from(first)); // it waits for that: an answer before would be a guess
  late.join();
  ZEN_CHECK(took && *took == ::geteuid());
  ZEN_CHECK(::connect(second, reinterpret_cast<const sockaddr*>(&at), size) == 0);
  ZEN_CHECK(!living::who_took(::ntohs(at.sin_port), from(second))); // and nobody takes this one
  for (const int s : {first, second, taken, door}) ::close(s);
}

ZEN_TEST("a command is taken apart as a shell does it, and what is a shell's to do is said") {
  const auto say = [](const std::string& command) {
    const Found f = find_program(command, "/tmp");
    return f.line.empty() ? "no: " + f.wrong : shown(f.line);
  };
  ZEN_CHECK_SAME(say("sh -c 'echo \"two  words\"' a\\ b \"c'd\""), std::string("/usr/bin/sh -c 'echo \"two  words\"' 'a b' 'c'\\''d'"));
  ZEN_CHECK_SAME(say("/bin/sh ''"), std::string("/bin/sh ''"));
  const char* home = std::getenv("HOME");
  ZEN_CHECK_SAME(say("ls ~/x ~ a~b"), std::string("/usr/bin/ls ") + home + "/x " + home + " 'a~b'");
  for (const char* line : {"ls | wc", "ls > file", "ls *.c", "echo $HOME", "a; b", "sleep 1 &", "echo `ls`", "echo \"$HOME\""}) {
    const Found f = find_program(line, "/tmp");
    ZEN_CHECK(f.line.empty() && f.wrong.find("is for a shell to do") != std::string::npos && f.right.starts_with("run sh -c '"));
  }
  ZEN_CHECK_SAME(say("echo '$HOME | *'"), std::string("/usr/bin/echo '$HOME | *'"));
  ZEN_CHECK_SAME(say("sh -c 'open"), std::string("no: a ' is not closed"));
  ZEN_CHECK_SAME(say("/etc/passwd"), std::string("no: '/etc/passwd' is a file, and may not be run"));
  ZEN_CHECK_SAME(say("/etc"), std::string("no: '/etc' is a folder, and no program"));
  ZEN_CHECK_SAME(say("no-such-program"), std::string("no: there is no program called 'no-such-program' on your PATH"));
  // A file dropped where it runs is not it, also when the PATH has an empty place in it.
  const std::string dropped = std::format("/tmp/weaveros-dropped-{}", ::getpid());
  std::ofstream(dropped) << "#!/bin/sh\n";
  std::filesystem::permissions(dropped, std::filesystem::perms::owner_all);
  const std::string path = std::getenv("PATH");
  const std::filesystem::path was = std::filesystem::current_path();
  std::filesystem::current_path("/tmp");
  ::setenv("PATH", (":" + path + ":.").c_str(), 1);
  ZEN_CHECK(say(dropped.substr(5)).starts_with("no: ") && say("./" + dropped.substr(5)) == dropped);
  ::setenv("PATH", path.c_str(), 1);
  std::filesystem::current_path(was);
  std::filesystem::remove(dropped);
}
