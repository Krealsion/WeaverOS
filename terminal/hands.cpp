// What a person does to the window's places with the mouse and with keys, and how it is taken back. The rules are in
// arrangement.cpp and steps.cpp, where a test reaches them; here they meet the window.

#include "terminal.hpp"

#include <algorithm>
#include <cmath>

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

// ---- the lines between places ----

double Terminal::line_wide() const { return std::round(11 * _larger); }
Arrangement::Least Terminal::least_room() const {
  const double w = _hands->letter(), h = _hands->row(), title = std::ceil(h * 1.9);
  return {{w * 12, title}, title + h * 2, {w * 30, h * 7}};
}

std::vector<std::pair<Component*, Rectangle>> Terminal::lay_hands(const Rectangle&) {
  while (_grips.size() < _lines.size()) {
    const std::size_t which = _grips.size();
    Hold& grip = _hands->add<Hold>();
    grip.taken = [this, which](Vector2 at) { take_line(which, at); };
    grip.moved = [this](Vector2 at) { drag_on(at); };
    grip.let_go = [this](Vector2 at) { drag_on(at), let_go_of_it(false); };
    grip.on_double_click([this, which] { even_line(which); });
    _grips.push_back(&grip);
  }
  std::vector<std::pair<Component*, Rectangle>> out;
  _hands->seen = {};
  for (std::size_t i = 0; i < _grips.size(); ++i) {
    if (i >= _lines.size()) {
      out.emplace_back(_grips[i], Rectangle{-100, -100, 0, 0});
      continue;
    }
    const Arrangement::Line& l = _lines[i];
    _grips[i]->shape = l.down ? Cursor::Down : Cursor::Across;
    out.emplace_back(_grips[i], l.gap);
    if (_drag ? _drag->line == l.id : _grips[i]->hovered()) _hands->seen.line = l.gap, _hands->seen.held = _drag.has_value();
  }
  return out;
}

void Terminal::move_line(int line, Way way, double by) {
  const auto is = std::ranges::find(_lines, line, &Arrangement::Line::id);
  if (is == _lines.end()) return;
  Arrangement& a = arrangement();
  const Arrangement was = a;
  if (a.line_to(*is, is->at() + (way == Way::Right || way == Way::Down ? by : -by))) changed("the line between " + a.between(line) + " moved", was, "line " + std::to_string(line));
}

/// They are where they were before the mouse went down.
void Terminal::keys_back() {
  go_to(_keys_at);
  if (const auto had = _in.find(_keys_at); _wrote && had != _in.end()) had->second.view->write();
}

void Terminal::take_line(std::size_t which, Vector2 at) {
  keys_back(); // a line has no use for them
  if (which >= _lines.size()) return;
  const Arrangement::Line& l = _lines[which];
  _drag = Drag{_grips[which], l.id, at, (l.down ? at.y : at.x) - l.at(), arrangement()};
}

void Terminal::drag_on(Vector2 at) {
  if (!_drag) return;
  _stirred = _mouse_stirred = Clock::now();
  const Vector2 by = at - _drag->from;
  if (!_drag->goes && std::abs(by.x) + std::abs(by.y) < 3) return;
  _drag->goes = true;
  const auto is = std::ranges::find(_lines, _drag->line, &Arrangement::Line::id);
  if (is != _lines.end()) (void)arrangement().line_to(*is, (is->down ? at.y : at.x) - _drag->off);
}

void Terminal::let_go_of_it(bool as_it_was) {
  if (!_drag) return;
  const Drag was = *std::exchange(_drag, std::nullopt);
  if (!was.goes) return;
  if (as_it_was) return arrangement() = was.was, notice("left as it was");
  changed("the line between " + arrangement().between(was.line) + " moved", was.was);
}

void Terminal::even_line(std::size_t which) {
  if (which >= _lines.size()) return;
  const Arrangement was = arrangement();
  if (const int line = _lines[which].id; arrangement().even(line)) changed("even room for " + arrangement().between(line), was);
}

void Terminal::notice(std::string words) { _notice = std::move(words), _noticed = Clock::now(); }

void Terminal::look_at_hands() {
  if (_drag && !_drag->by->held()) let_go_of_it(true); // the press ended somewhere that nobody heard, as when the window went away
  _keys_at = at_place();
  const auto has = _in.find(_keys_at);
  _wrote = has != _in.end() && has->second.view->writing();
  if (!_notice.empty() && Clock::now() - _noticed > std::chrono::seconds(5)) _notice.clear();
}

} // namespace terminal
