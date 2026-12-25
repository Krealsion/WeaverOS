// What the bar at the foot goes by: who is in front, and what a press does.
#include "open_things.hpp"

#include <zengine/rehearsal.hpp>

using namespace terminal;
using namespace std::chrono_literals;

ZEN_TEST("the one in front goes down by a press, and any other comes forward") {
  std::string did;
  OpenThing t{.id = "app field", .forward = [&] { did += "forward "; }, .put_down = [&] { did += "down "; }};
  press(t, false), press(t, true);
  t.down = true; // whatever was in front: what is not to be seen cannot go down
  press(t, true), press(t, false);
  ZEN_CHECK_SAME(did, "forward down forward forward ");
  OpenThing nothing; // who can do neither does nothing
  press(nothing, true), press(nothing, false);
}

ZEN_TEST("who was in front until the press itself counts as in front, and nobody for longer") {
  InFront f;
  auto now = InFront::Clock::now();
  ZEN_CHECK(!f.was("", now) && !f.was("a", now));
  f.is("a", now);
  ZEN_CHECK(f.was("a", now + 1h) && !f.was("b", now));
  f.is("", now += 1min); // the press on the bar took the keys
  ZEN_CHECK(f.was("a", now + 399ms) && !f.was("a", now + 400ms) && !f.was("b", now));
  f.is("", now + 100ms); // said again in each step: it counts from the first
  ZEN_CHECK(!f.was("a", now + 400ms));
  f.is("a", now), f.is("b", now += 1s); // another came in front of it: it is that one now
  ZEN_CHECK(!f.was("a", now) && f.was("b", now));
  f.is("", now += 1s);
  ZEN_CHECK(f.was("b", now + 100ms) && !f.was("a", now + 100ms));
}
