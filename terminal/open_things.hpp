#pragma once

// What is open on the desk, or was put down from it: a place that is minimised, a widget in a window of its own, the window of
// an application. The bar at the foot shows them, in the order in which they come here. Whoever has such things says which there
// are (Terminal::open_things), each time that is asked, and does what is wanted of them. No window is in here.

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
};

/// What a press on it in the bar does: the one in front goes down, and any other comes forward.
inline bool goes_down(const OpenThing& t) { return t.front && !t.down; }
inline void press(const OpenThing& t) {
  if (const auto& does = goes_down(t) ? t.put_down : t.forward) does();
}

} // namespace terminal
