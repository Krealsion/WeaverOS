#pragma once

// Coming to rest at an edge: what a hand moves comes to the nearest one within a few pixels, and is not held there by anything
// but the hand. Workshop's rule (Zenginev0, desk-gestures/gestures.cpp), for one direction: across and down each have their
// own. Each movement is worked out from where the button went down and never from where it was caught last, so nothing sticks.
// It is for lines between places, whose two edges are one, and as well for a window with its two.

#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace terminal {

/// Somewhere to come to rest, and what it is, as a person says it: "half", "the line between You and Agents".
struct Stop {
  double at = 0;
  std::string what;
  int line = -1; ///< of the arrangement, when it is one
};
/// Which of the two edges the hand moves: both when all of it goes, or the one that it pulls.
enum class Moves { Both, Low, High };
struct Bounds { ///< what is outside of these is not taken
  double from = -std::numeric_limits<double>::infinity(), to = std::numeric_limits<double>::infinity(); ///< for where it begins
  double least = 0, most = std::numeric_limits<double>::infinity();                                     ///< for how long it is
};
struct Rests {
  double at = 0, size = 0;
  std::optional<Stop> met; ///< nothing: it is where the hand has it
};

/// The nearest of all stops wins, and of two that are as near the one that stands first; the low edge is asked before the high
/// one. The edge across from one that is pulled stays.
Rests come_to_rest(double at, double size, Moves moves, const std::vector<Stop>& stops, double reach, const Bounds& within = {});

} // namespace terminal
