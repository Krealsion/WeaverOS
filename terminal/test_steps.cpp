// What was changed in a window's places, taken back and done again.
#include "steps.hpp"

#include <zengine/rehearsal.hpp>

#include <algorithm>
#include <random>

using namespace terminal;
using namespace std::chrono_literals;

namespace {
/// The line that lies nearest that way from a place, moved by so many tens of pixels in a window of a thousand.
bool move_line(Arrangement& a, int place, Way way, double by) {
  const auto lines = a.lines({0, 0, 1000, 1000}, 0, Arrangement::Least{});
  const auto is = std::ranges::find(lines, a.line_of(place, way), &Arrangement::Line::id);
  return is != lines.end() && a.line_to(lines, is->id, is->at() + (way == Way::Right || way == Way::Down ? by : -by) * 10);
}
} // namespace

ZEN_TEST("a step has a name, and goes back and forth") {
  Arrangement a;
  Steps s;
  std::string name;
  ZEN_CHECK(!s.back(a, &name) && !s.forth(a, &name) && s.next_back().empty());
  const Arrangement one = a;
  const int right = a.split(a.you(), false, "letters");
  s.did("Letters came in", one, a);
  const Arrangement two = a;
  (void)a.close(right);
  s.did("Letters was closed", two, a);
  ZEN_CHECK_SAME(s.next_back(), "Letters was closed");
  ZEN_CHECK(s.back(a, &name) && a == two && name == "Letters was closed" && s.next_forth() == name);
  ZEN_CHECK(s.back(a, &name) && a == one && name == "Letters came in" && !s.back(a, &name));
  ZEN_CHECK(s.forth(a, &name) && a == two && s.forth(a, &name) && a.count() == 1 && !s.forth(a, &name));
}

ZEN_TEST("a colour is a step among those of the places, and goes back by itself") {
  Arrangement a;
  Steps s;
  std::string name;
  std::optional<Colouring> colour;
  const Arrangement one = a;
  (void)a.split(a.you(), false, "letters");
  s.did("Letters came in", one, a);
  const Arrangement two = a;
  const auto at = Steps::Clock::now();
  const Colouring ours{"dark", "chosen", ""}, mine{"dark-mine", "chosen", "#112233"}, more{"dark-mine", "chosen", "#223344"};
  s.did("chosen lighter", a, ours, mine, "l", at), s.did("chosen lighter", a, mine, more, "l", at + 100ms); // held: one step of all of it
  s.did("nothing", a, more, more);
  const int right = a.split(a.you(), true, "status");
  s.did("Status came in", two, a);
  const Arrangement three = a;
  (void)right;
  ZEN_CHECK(s.back(a, &name, &colour) && !colour && a == two);
  ZEN_CHECK(s.back(a, &name, &colour) && colour && *colour == ours && a == two && name == "chosen lighter");
  ZEN_CHECK(s.back(a, &name, &colour) && !colour && a == one);
  ZEN_CHECK(s.forth(a, &name, &colour) && !colour && s.forth(a, &name, &colour) && colour && *colour == more && a == two && s.forth(a, &name, &colour) && !colour && a == three);
}

ZEN_TEST("what is done after something was taken back goes on from there") {
  Arrangement a;
  Steps s;
  std::string name;
  const auto split = [&](const char* what) {
    const Arrangement was = a;
    (void)a.split(a.you(), true, what);
    s.did(what, was, a);
  };
  split("letters"), split("agents");
  ZEN_CHECK(s.back(a, &name));
  split("status");
  ZEN_CHECK(!s.forth(a, &name) && a.count() == 3);
  ZEN_CHECK(s.back(a, &name) && name == "status" && s.back(a, &name) && name == "letters" && a.count() == 1);
}

ZEN_TEST("what changes nothing is no step, and neither are the buttons") {
  Arrangement a;
  Steps s;
  std::string name;
  s.did("nothing", a, a);
  Arrangement with = a;
  with.buttons = true;
  s.did("buttons", a, with);
  ZEN_CHECK(!s.back(a, &name));
  const Arrangement was = a;
  (void)a.split(a.you(), true, "letters");
  s.did("letters", was, a);
  a.buttons = true;
  ZEN_CHECK(s.back(a, &name) && a.count() == 1 && a.buttons);
}

ZEN_TEST("a key pressed again and again is one step, until one stops or does something else") {
  Arrangement a;
  (void)a.split(a.you(), false, "letters");
  Steps s;
  std::string name;
  const Arrangement first = a;
  auto now = Steps::Clock::now();
  const auto nudge = [&](std::chrono::milliseconds after, const char* run) {
    const Arrangement was = a;
    (void)move_line(a, a.you(), Way::Right, 1);
    s.did("the line moved", was, a, run, now += after);
  };
  nudge(0ms, "line"), nudge(100ms, "line"), nudge(1400ms, "line");
  const Arrangement rested = a;
  nudge(1600ms, "line"), nudge(50ms, "other");
  ZEN_CHECK(s.back(a, &name) && s.back(a, &name) && a == rested);
  ZEN_CHECK(s.back(a, &name) && a == first && !s.back(a, &name));
  ZEN_CHECK(s.forth(a, &name) && a == rested);
  nudge(10ms, "line"); // one was taken back since: this one is new
  ZEN_CHECK(s.back(a, &name) && a == rested && s.back(a, &name) && a == first);
  nudge(10ms, "line"); // right after that very one was taken back, too
  ZEN_CHECK(!s.forth(a, &name) && s.back(a, &name) && a == first && !s.back(a, &name));
}

ZEN_TEST("whatever was done, all of it comes back, the last hundred of it") {
  std::mt19937 any(11);
  Arrangement a = Arrangement::usual();
  Steps s;
  std::vector<Arrangement> was{a};
  const char* kinds[] = {"agents", "letters", "status", "decisions", "choose", "you"};
  while (was.size() < 251) {
    const auto all = a.boxes({0, 0, 1920, 1040}, 0);
    const int place = all[any() % all.size()].place;
    const Arrangement before = a;
    switch (any() % 5) {
    case 0: (void)a.split(place, any() % 2, kinds[any() % 5]); break;
    case 1: (void)a.close(place); break;
    case 2: (void)move_line(a, place, Way(any() % 4), double(any() % 40)); break;
    case 3: a.put(place, kinds[any() % 6]); break;
    default: a.set(place, "show", std::to_string(any() % 50));
    }
    if (a == before) continue;
    s.did("step " + std::to_string(was.size()), before, a);
    was.push_back(a);
  }
  std::string name;
  for (std::size_t i = 0; i < Steps::most; ++i) {
    ZEN_CHECK(s.back(a, &name) && a == was[was.size() - 2 - i]);
    if (i == 0) ZEN_CHECK_SAME(name, "step 250");
  }
  ZEN_CHECK(!s.back(a, &name));
  while (s.forth(a, &name)) {}
  ZEN_CHECK(a == was.back());
}
