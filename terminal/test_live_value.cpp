#include "live_value.hpp"

#include <zengine/rehearsal.hpp>

using namespace terminal;

namespace {
LiveValue of(const char* kind, std::vector<std::string> names = {}, std::optional<double> low = {}, std::optional<double> high = {}) {
  LiveValue v;
  v.path = v.name = "it", v.kind = kind, v.names = std::move(names), v.low = low, v.high = high;
  return v;
}
} // namespace

ZEN_TEST("a whole number goes by one, and stops where it may go no further") {
  ZEN_CHECK_SAME(further(of("whole number"), "7", 1), "8");
  ZEN_CHECK_SAME(further(of("whole number"), "0", -10), "-10");
  ZEN_CHECK_SAME(further(of("whole number", {}, 0, 4), "3", 10), "4");
  ZEN_CHECK_SAME(further(of("whole number", {}, 0, 4), "3", -10), "0");
  ZEN_CHECK_SAME(further(of("whole number"), "9223372036854775807", 1), "9223372036854775807");
  ZEN_CHECK_SAME(further(of("whole number"), "-9223372036854775808", -10), "-9223372036854775808");
}
ZEN_TEST("one of several goes from name to name") {
  const LiveValue kind = of("whole number", {"Daisy", "Tulip", "Poppy"});
  ZEN_CHECK_SAME(further(kind, "1", 1), "2");
  ZEN_CHECK_SAME(further(kind, "2", 1), "2");
  ZEN_CHECK_SAME(shown_as(kind, "2"), "Poppy");
  ZEN_CHECK_SAME(shown_as(kind, "9"), "9");
  ZEN_CHECK_SAME(shown_as(kind, "-1"), "-1");
  const LiveValue word = of("words", {"sun", "shade"});
  ZEN_CHECK_SAME(further(word, "sun", 1), "shade");
  ZEN_CHECK_SAME(further(word, "night", 1), "sun");
  ZEN_CHECK_SAME(dragged(kind, "0", 6), "2");
}
ZEN_TEST("a number goes by about a hundredth of what it is, and leaves no dust") {
  ZEN_CHECK_SAME(further(of("number"), "240", 1), "250");
  ZEN_CHECK_SAME(further(of("number"), "0.5", 1), "0.51");
  ZEN_CHECK_SAME(further(of("number"), "0", 1), "0.1");
  std::string v = "0.7";
  for (int i = 0; i < 3; ++i) v = further(of("number"), v, 1);
  ZEN_CHECK_SAME(v, "0.73");
  ZEN_CHECK_SAME(further(of("number", {}, 0, 1), "0.99", 10), "1");
  ZEN_CHECK_SAME(further(of("number", {}, 0, 1), "0.005", -10), "0");
}
ZEN_TEST("dragging goes from where the hand began, and there and back is as it was") {
  const LiveValue n = of("whole number"), r = of("number");
  ZEN_CHECK_SAME(dragged(n, "7", 5), "12");
  ZEN_CHECK_SAME(dragged(n, "7", 0), "7");
  ZEN_CHECK_SAME(dragged(n, "5000", 10), "6000");
  ZEN_CHECK_SAME(dragged(r, "0.333333333333", 0), "0.333333333333");
  ZEN_CHECK_SAME(dragged(n, "7", 1e300), "1000000000000007");
}
ZEN_TEST("yes and no turn, and what does not go on stays") {
  ZEN_CHECK_SAME(further(of("yes or no"), "yes", 1), "no");
  ZEN_CHECK_SAME(further(of("yes or no"), "no", -1), "yes");
  for (const char* kind : {"words", "colour", "list", "nothing"}) ZEN_CHECK_SAME(further(of(kind), "x", 1), "x");
  LiveValue fixed = of("whole number");
  fixed.fixed = true;
  ZEN_CHECK_SAME(further(fixed, "7", 1), "7");
  ZEN_CHECK_SAME(dragged(fixed, "7", 9), "7");
  ZEN_CHECK_SAME(further(of("whole number"), "seven", 1), "seven"); // from a session of another kind
}
