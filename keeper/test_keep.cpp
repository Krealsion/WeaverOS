// How the keeper goes on after each end of the session, and what it says brought it down. That it does so to
// a real one is tried in kit/checks/kept_up.py.
#include "keep.hpp"
#include "names.hpp"
#include "system.hpp"

#include <zengine/rehearsal.hpp>

#include <chrono>
#include <string>
#include <thread>
#include <utility>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

using keeper::Course;

ZEN_TEST("one that does not get going is waited for longer each time, up to a minute") {
  Course c;
  std::string waits;
  for (int i = 0; i < 8; ++i) waits += std::to_string(int(c.ended(0xC0000005, 1).wait)) + " ";
  ZEN_CHECK_SAME(waits, std::string("2 4 8 16 32 60 60 60 "));
  ZEN_CHECK(c.ended(0xC0000005, 500).wait == 0); // it did get going: it is started again at once
  ZEN_CHECK_SAME(int(c.ended(1, 1).wait), 2);
}

ZEN_TEST("asked to end is no failure, however soon") {
  Course c;
  for (int i = 0; i < 6; ++i) ZEN_CHECK(c.ended(0, 0.5).wait == 0);
  ZEN_CHECK(!c.alone());
}

ZEN_TEST("a new program that cannot stay up three times running gives way to the one before") {
  Course c;
  c.new_program();
  ZEN_CHECK(!c.ended(1, 1).put_back && !c.ended(1, 1).put_back && c.ended(1, 1).put_back);
  c.was_put_back();
  for (int i = 0; i < 5; ++i) ZEN_CHECK(!c.ended(1, 1).put_back); // there is no other to put back
  c.new_program(), (void)c.ended(1, 1), (void)c.ended(0, 300); // it did stay up
  ZEN_CHECK(!c.ended(1, 1).put_back && !c.ended(1, 1).put_back && !c.ended(1, 1).put_back);
}

ZEN_TEST("four times down running, it is started with nothing in it") {
  Course c;
  std::string alone;
  for (int i = 0; i < 6; ++i) alone += c.alone() ? "alone " : "whole ", (void)c.ended(0xC0000409, 30);
  ZEN_CHECK_SAME(alone, std::string("whole whole whole whole alone alone "));
  (void)c.ended(0xC0000409, 3600);
  ZEN_CHECK(!c.alone());
}

ZEN_TEST("where there is no display, neither its pieces nor its program are taken for the cause") {
  Course c;
  c.new_program();
  std::string waits;
  for (int i = 0; i < 6; ++i) {
    const Course::Next next = c.ended(living::no_display, 0.2);
    ZEN_CHECK(!next.put_back && !c.alone());
    waits += std::to_string(int(next.wait)) + " ";
  }
  ZEN_CHECK_SAME(waits, std::string("2 4 8 16 32 60 "));
  ZEN_CHECK(keeper::brought_down(living::no_display, {}).starts_with("there is no display") && !keeper::brought_down(3, {}).starts_with("there is no display"));
}

ZEN_TEST("what brought it down is said in words") {
  using keeper::brought_down;
  const std::vector<std::string> asked{"2026-12-23 10:00:00 asked to end by ada: a new program"}, trouble{"2026-12-23 10:00:00 loaded", "2026-12-23 10:00:01 TROUBLE [x] it fell", "2026-12-23 10:00:02 last"};
  ZEN_CHECK_SAME(brought_down(0, asked), std::string("asked to end by ada: a new program"));
  ZEN_CHECK_SAME(brought_down(0, {}), std::string("it ended by itself, asked by nobody"));
#if defined(_WIN32)
  ZEN_CHECK_SAME(brought_down(0xC0000005, trouble), std::string("code 0xc0000005: an access violation; its last trouble: TROUBLE [x] it fell"));
  ZEN_CHECK(brought_down(1, asked).starts_with("code 1: it was killed"));
#else // which tells apart what ended by itself and what a signal ended
  ZEN_CHECK_SAME(brought_down(1, trouble), std::string("code 1: its own failure (session.out says what, where its log does not); its last trouble: TROUBLE [x] it fell"));
#endif
  ZEN_CHECK_SAME(keeper::lasting(93784) + ", " + keeper::lasting(0.4), std::string("1d 2h 3m 4s, 0s"));
}

#if !defined(_WIN32)
namespace {
/// How this one ended, as a keeper that started it is told, and one that did not.
std::pair<std::string, std::string> how_it_ended(const std::string& script) {
  std::string why;
  const unsigned long id = keeper::started("/bin/sh", {"-c", script}, "/", "/dev/null", &why);
  const keeper::Process mine(id);
  const std::string to_its_own = keeper::named(mine.wait(), true);
  return {to_its_own, mine.alive() ? "alive" : "gone"};
}
} // namespace

ZEN_TEST("a process that ended by itself is told from one a signal ended") {
  ZEN_CHECK_SAME(how_it_ended("exit 1").first, std::string("code 1: its own failure (session.out says what, where its log does not)"));
  ZEN_CHECK(how_it_ended("kill -SEGV $$").first.starts_with("signal 11 (SIGSEGV): "));
  ZEN_CHECK(how_it_ended("kill -KILL $$").first.starts_with("signal 9 (SIGKILL): it was killed"));
  ZEN_CHECK_SAME(how_it_ended("exit 0").second, std::string("gone"));
}

ZEN_TEST("one that is started apart is nobody's child, and is waited for all the same") {
  std::string why;
  const unsigned long id = keeper::started_apart("/bin/sh", {"-c", "sleep 0.5; exit 3"}, "/", &why);
  const keeper::Process it(id);
  ZEN_CHECK_SAME(why, std::string());
  ZEN_CHECK(id != 0 && it.alive() && !it.program().empty());
  const std::string how = keeper::named(it.wait(), true);
  // From Linux 6.15 on it is told how; before, that it is over.
  ZEN_CHECK(how.starts_with("code 3: ") || how.starts_with("how it ended could not be seen"));
  ZEN_CHECK(!it.alive());
}

ZEN_TEST("one that is told to end does, whatever it is doing") {
  std::string why;
  const keeper::Process it(keeper::started_apart("/bin/sh", {"-c", "trap '' TERM; sleep 60"}, "/", &why));
  ZEN_CHECK(it.alive());
  it.end();
  (void)it.wait();
  ZEN_CHECK(!it.alive());
}
#else
namespace {
/// Whether this one has a window that is shown; the window of a console is its program's.
bool shows_a_window(unsigned long id) {
  std::pair<unsigned long, bool> seen{id, false};
  ::EnumWindows([](HWND w, LPARAM at) -> BOOL {
    auto& [whose, shown] = *reinterpret_cast<std::pair<unsigned long, bool>*>(at);
    DWORD owner = 0;
    ::GetWindowThreadProcessId(w, &owner);
    return shown = shown || (owner == whose && ::IsWindowVisible(w)), !shown;
  }, reinterpret_cast<LPARAM>(&seen));
  return seen.second;
}
} // namespace

ZEN_TEST("one that is started apart shows no window: who closed it would end the keeper") {
  ::SetEnvironmentVariableW(L"WEAVEROS_MAY_END_WITH_ME", L"1"); // from an agent's shell too: it is ended below
  std::string why;
  const unsigned long id = keeper::started_apart(R"(C:\Windows\System32\ping.exe)", {"-n", "30", "127.0.0.1"}, R"(C:\Windows)", &why);
  const keeper::Process it(id);
  ZEN_CHECK_SAME(why, std::string());
  bool shown = false;
  for (int i = 0; i < 20 && !shown; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50)), shown = shows_a_window(id);
  ZEN_CHECK(it.alive());
  ZEN_CHECK(!shown);
  it.end(); // at once, though it would go on for a while
  (void)it.wait();
  ZEN_CHECK(!it.alive());
}

ZEN_TEST("where all that is started is held and ends with whoever asked, it is not, and why is said") {
  ::SetEnvironmentVariableW(L"WEAVEROS_MAY_END_WITH_ME", nullptr);
  const HANDLE job = ::CreateJobObjectW(nullptr, nullptr); // as an agent's program makes one for its shell
  ZEN_CHECK(job && ::AssignProcessToJobObject(job, ::GetCurrentProcess()));
  std::string why;
  ZEN_CHECK_SAME(keeper::started_apart(R"(C:\Windows\System32\ping.exe)", {"-n", "1", "127.0.0.1"}, R"(C:\Windows)", &why), 0ul);
  ZEN_CHECK(why.find("Open WeaverOS from the Start menu") != std::string::npos);
}
#endif
