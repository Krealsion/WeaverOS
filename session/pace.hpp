#pragma once

// How many steps a piece takes in a turn of the session. A step is always as long as the next one, and turns are not: with
// a picture to show a turn waits for the screen, which has a rate of its own, and without one it is over in a millisecond.

#include <algorithm>
#include <cmath>

namespace living {

class Pace {
public:
  /// `gone` and `step` in milliseconds: the time since the turn before, and how long a step is.
  int steps(double gone, double step) {
    _gathered += gone;
    // A screen of 60 pictures a second is never quite at that, and a step now and none in the next turn would be seen. So a
    // turn that is close to a step is one, when to wait for another turn is no closer, and as long as what is given away so
    // does not add up: on a faster screen it would, and a second in a piece was over in 0.8.
    const double off = _gathered - step, close = step / 4;
    if (std::abs(off) < close && off > -gone / 2 && std::abs(_given + off) < close) _gathered = step, _given = (_given + off) * 0.99;
    else _gathered += _given, _given = 0;
    const int times = std::max(0, int(_gathered / step + 1e-9));
    _gathered -= times * step;
    if (times > 6) return rest(), 1; // the PC was asleep, or stood still
    return times;
  }
  /// Nothing moves: what goes by meanwhile is not made up for.
  void rest() { _gathered = _given = 0; }

private:
  double _gathered = 0, _given = 0; ///< what is not stepped yet; by how much the steps that were close were not one
};

} // namespace living
