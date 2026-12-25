// What a person does to the window's places with the mouse and with keys, and how it is taken back. The rules are in
// arrangement.cpp and steps.cpp, where a test reaches them; here they meet the window.

#include "terminal.hpp"

#include <algorithm>

namespace terminal {

using namespace zen;
using Clock = std::chrono::steady_clock;

void Terminal::changed(const std::string& name, const Arrangement& was, const std::string& run) {
  Arranged& it = _arranged[_full];
  it.steps.did(name, was, it.is, run);
  set_up_places(), keep_arrangement();
}

void Terminal::came_back(const Arrangement& was) {
  for (auto& [place, in] : _in)
    if (was.what(place) != arrangement().what(place)) in.settings = false, in.chosen.clear(), in.open.clear();
  const bool gone = !arrangement().has(at_place());
  set_up_places(), keep_arrangement();
  if (gone) go_to(arrangement().you());
}

void Terminal::take_back() {
  Arranged& it = _arranged[_full];
  const Arrangement was = it.is;
  std::string name;
  if (!it.steps.back(it.is, &name)) return notice("nothing is left to take back");
  came_back(was), notice("taken back: " + name + (_keys.of("do-again").empty() ? "" : "   \xc2\xb7   " + _keys.of("do-again") + ": again"));
}
void Terminal::do_again() {
  Arranged& it = _arranged[_full];
  const Arrangement was = it.is;
  std::string name;
  if (!it.steps.forth(it.is, &name)) return notice("nothing was taken back");
  came_back(was), notice("done again: " + name);
}

void Terminal::notice(std::string words) { _notice = std::move(words), _noticed = Clock::now(); }

void Terminal::look_at_hands() {
  if (!_notice.empty() && Clock::now() - _noticed > std::chrono::seconds(5)) _notice.clear();
}

} // namespace terminal
