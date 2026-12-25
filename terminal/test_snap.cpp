// Where what a hand moves comes to rest. The first cases are Workshop's own, tried with its code on 24 December: a room of 1600
// by 800, with one pane in it from 100 to 460 and from 100 to 300.
#include "snap.hpp"

#include <zengine/rehearsal.hpp>

#include <format>
#include <random>

using namespace terminal;

namespace {
const std::vector<Stop> across{{0, "the edge"}, {1600, "the edge"}, {100, "the pane"}, {460, "the pane"}}, down{{0, "the edge"}, {800, "the edge"}, {100, "the pane"}, {300, "the pane"}};
const Bounds as_there{0, 65536, 12, 65536};

std::string says(double from, double to, Moves m, const std::vector<Stop>& stops, double reach = 8) {
  const Rests r = come_to_rest(from, to - from, m, stops, reach, as_there);
  return std::format("{}..{}{}", r.at, r.at + r.size, r.met ? std::format(" at {}", r.met->at) : "");
}
} // namespace

ZEN_TEST("Workshop's own cases") {
  struct Case {
    const char* what;
    double from, to;
    Moves moves;
    const std::vector<Stop>& stops;
    double reach;
    const char* comes_to;
  };
  const Case cases[] = {
      {"moved, its left edge 8 from the other's right one", 468, 868, Moves::Both, across, 8, "460..860 at 460"},
      {"9 away", 469, 869, Moves::Both, across, 8, "469..869"},
      {"20 away, with the longest reach there was", 480, 880, Moves::Both, across, 11, "480..880"},
      {"its right edge 3 from the room's", 1197, 1597, Moves::Both, across, 8, "1200..1600 at 1600"},
      {"both ends near: the nearer one", 97, 459, Moves::Both, across, 8, "98..460 at 460"},
      {"both as near: the low one", 98, 462, Moves::Both, across, 8, "100..464 at 100"},
      {"out of the room by 5", -5, 395, Moves::Both, across, 8, "0..400 at 0"},
      {"pulled by its right edge, and the left one stays", 600, 1595, Moves::High, across, 8, "600..1600 at 1600"},
      {"pulled by its left edge, and the right one stays", 465, 1000, Moves::Low, across, 8, "460..1000 at 460"},
      {"pulled by the corner: across", 600, 1595, Moves::High, across, 8, "600..1600 at 1600"},
      {"pulled by the corner: and down by itself", 400, 795, Moves::High, down, 8, "400..800 at 800"},
      {"where it would be smaller than it may", 455, 469, Moves::High, across, 8, "455..469"},
      {"and that within reach, which this last one is not", 449, 463, Moves::High, across, 8, "449..463"}, // 11 wide, where 12 are the least
  };
  for (const Case& c : cases) ZEN_CHECK_SAME(std::string(c.what) + ": " + says(c.from, c.to, c.moves, c.stops, c.reach), std::string(c.what) + ": " + c.comes_to);
}

ZEN_TEST("a line has one edge, and comes to the nearest of all that are in reach") {
  const std::vector<Stop> stops{{500, "a line", 3}, {506, "half"}, {700, "a third"}, {700, "another"}};
  const auto at = [&](double from, Bounds within = {}) {
    const Rests r = come_to_rest(from, 0, Moves::Both, stops, 8, within);
    return std::format("{} {}", r.at, r.met ? r.met->what : "free");
  };
  ZEN_CHECK_SAME(at(491), "491 free");
  ZEN_CHECK_SAME(at(492), "500 a line");
  ZEN_CHECK_SAME(at(502), "500 a line");
  ZEN_CHECK_SAME(at(503), "500 a line"); // as near to both
  ZEN_CHECK_SAME(at(504), "506 half");
  ZEN_CHECK_SAME(at(514), "506 half");
  ZEN_CHECK_SAME(at(515), "515 free");
  ZEN_CHECK_SAME(at(699), "700 a third");
  ZEN_CHECK_SAME(at(502, {.from = 502}), "506 half"); // what is out of bounds is passed by for the next
  ZEN_CHECK_SAME(at(502, {.from = 502, .to = 505}), "502 free");
}

ZEN_TEST("it moves nothing further than its reach, and never sticks") {
  std::mt19937 any(3);
  for (int i = 0; i < 20'000; ++i) {
    std::vector<Stop> stops;
    for (int k = int(any() % 6); k-- > 0;) stops.push_back({double(any() % 900), "one"});
    const double at = double(any() % 900), size = double(any() % 3 ? 0 : any() % 300);
    const Moves moves = size > 0 ? Moves(any() % 3) : Moves::Both;
    const Rests r = come_to_rest(at, size, moves, stops, 8, {0, 900, 5, 900});
    const double by = moves == Moves::High ? r.size - size : r.at - at;
    double nearest = 9;
    for (const Stop& s : stops)
      for (const double edge : {at, at + size})
        if (!(edge == at && moves == Moves::High) && !(edge == at + size && moves == Moves::Low && size > 0)) nearest = std::min(nearest, std::abs(s.at - edge));
    if (std::abs(by) > 8 || (!r.met && by != 0) || (r.met && std::abs(by) < nearest) || (moves == Moves::Low && r.at + r.size != at + size) || (moves == Moves::High && r.at != at)) return ZEN_CHECK(!"it comes to the nearest, and by no more than its reach");
  }
}
