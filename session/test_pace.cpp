// A second in a piece is a second, on whatever screen it is shown.

#include "pace.hpp"

#include <zengine/rehearsal.hpp>

#include <algorithm>
#include <initializer_list>

namespace {

constexpr double step = 1000.0 / 60;

struct Went {
  double fast = 0; ///< seconds in the piece for each that went by
  int doubled = 0; ///< turns with more than one step, which are seen
};

/// Two minutes before a screen of this many pictures a second. A turn that drew waits for the screen, and any other is
/// over in a millisecond, as the session's are; 0 is no screen at all.
Went before(double rate) {
  living::Pace pace;
  double now = 0;
  long steps = 0, picture = 0;
  int doubled = 0;
  bool drew = false;
  while (now < 120'000) {
    double next = now + 1.1;
    if (drew && rate > 0) picture = std::max(picture + 1, long(now * rate / 1000 + 0.02) + 1), next = std::max(now + 0.05, double(picture) * 1000 / rate + (picture % 3 - 1) * 0.15);
    const int times = pace.steps(next - now, step);
    now = next, steps += times, doubled += times > 1, drew = times > 0;
  }
  return {double(steps) * step / now, doubled};
}

} // namespace

ZEN_TEST("a piece goes at the same pace on every screen") {
  for (const double rate : {0.0, 50.0, 59.94, 60.0, 72.0, 75.0, 90.0, 100.0, 120.0, 144.0, 165.0, 240.0, 360.0}) {
    const double fast = before(rate).fast;
    ZEN_CHECK(fast > 0.995 && fast < 1.005);
  }
}

ZEN_TEST("before a screen of 60, which is never quite that, each picture has one step") {
  ZEN_CHECK_SAME(before(60).doubled, 0);
  ZEN_CHECK_SAME(before(59.94).doubled, 0);
}

ZEN_TEST("a PC that was asleep goes on with one step, and what lies still makes nothing up") {
  living::Pace pace;
  ZEN_CHECK_SAME(pace.steps(3'600'000, step), 1);
  ZEN_CHECK_SAME(pace.steps(1, step), 0);
  (void)pace.steps(9, step), pace.rest();
  ZEN_CHECK_SAME(pace.steps(9, step), 0);
}
