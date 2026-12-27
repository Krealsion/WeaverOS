#pragma once

// What is open on the desk, or was put down from it: a place that is minimised, a widget in a window of its own, the window of
// an application. The bar at the foot shows them, in the order in which they come here. Whoever has such things says which there
// are (Terminal::open_things), each time that is asked, and does what is wanted of them. No window is in here.

#include <chrono>
#include <functional>
#include <string>
#include <vector>

namespace terminal {

struct OpenThing {
  enum class Kind { Place, Window, Application };
  Kind kind = Kind::Place;
  std::string id;     ///< "place 104", "window 2", "app garden": the same for as long as it is there
  std::string name;   ///< as its title has it: "Decisions", "The Field"
  std::string count;  ///< said behind it: "3 open"
  bool loud = false;  ///< and that waits for the person
  bool down = false;  ///< it is not to be seen: minimised, or put away
  bool front = false; ///< of all that lie over the desk the one on top, and it has the keys. One of them at most
  std::function<void()> forward;  ///< back to where it stood, over the others, with the keys
  std::function<void()> put_down; ///< out of sight, and nothing of it is lost
  std::function<void()> settings; ///< what can be set of it; none: nothing is
};

/// Which one is in front, and which was until a moment ago: the press on the bar itself takes the keys into the desk's window,
/// and by the time that it is heard nobody is in front any more.
class InFront {
public:
  using Clock = std::chrono::steady_clock;
  static constexpr auto moment = std::chrono::milliseconds(400);
  /// Said in each step.
  void is(const std::string& id, Clock::time_point now) {
    if (id == _id) return;
    if (!_id.empty()) _had = _id, _left = now;
    _id = id;
  }
  bool was(const std::string& id, Clock::time_point now) const { return !id.empty() && (id == _id || (_id.empty() && id == _had && now - _left < moment)); }

private:
  std::string _id, _had;
  Clock::time_point _left{};
};

/// What a press on it in the bar does: the one in front goes down, and any other comes forward.
inline void press(const OpenThing& t, bool in_front) {
  if (const auto& does = in_front && !t.down ? t.put_down : t.forward) does();
}

} // namespace terminal
