// What a person does to the window's places with the mouse and with keys, and how it is taken back. The rules are in
// arrangement.cpp and steps.cpp, where a test reaches them; here they meet the window.

#include "line_words.hpp"
#include "terminal.hpp"

#include <zengine/ui/interface.hpp>

#include <small.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>

namespace terminal {

using namespace zen;
using Clock = std::chrono::steady_clock;

void Terminal::changed(bool full, const std::string& name, const Arrangement& was, const std::string& run) {
  Arranged& it = _arranged[full];
  // Whoever wrote into the file since it was last looked at, as while a line was held, loses nothing: that is a step as well, and
  // lies under this one.
  Arrangement mine = std::exchange(it.is, was);
  read_arrangements(false);
  const Arrangement before = std::exchange(it.is, std::move(mine));
  it.steps.did(name, before, it.is, run);
  put_windows_right(), set_up_places(), keep_arrangement(full);
  // Somebody may have done it by a slip of the hand, and does not know of this key. Where all is arranged its row says so already.
  if (const std::string key = _keys.of("take-back"); !_edit && !key.empty() && !(before == it.is)) notice(name + "   \xc2\xb7   " + key + ": back");
}

bool Terminal::in_hand() const {
  const int at = window_with_keys() ? at_place() : 0;
  return at ? full_has(at) : _full;
}
void Terminal::came_back(bool full, const Arrangement& was) {
  const Arrangement& a = _arranged[full].is;
  for (auto& [place, in] : _in)
    if (was.what(place) != a.what(place)) in.settings = false, in.chosen.clear(), in.open.clear();
  const int at = at_place(), stood = window_with_keys(); // where that is meant to stand is otherwise already
  rows_as_remembered(full), put_windows_right(), set_up_places(), keep_arrangement(full);
  if (!holds(at).has(at) || out_of_sight(at)) go_to(arrangement().you());
  else if (window_of(at) != stood) go_to(at); // the keys go with it
}

void Terminal::take_back() {
  read_arrangements(false);
  const bool full = in_hand();
  Arranged& it = _arranged[full];
  const Arrangement was = it.is;
  std::string name;
  std::optional<Colouring> colour;
  if (!it.steps.back(it.is, &name, &colour)) return notice("nothing is left to take back");
  colour ? void(put_colour(*colour)) : came_back(full, was), notice("taken back: " + name + (_keys.of("do-again").empty() ? "" : "   \xc2\xb7   " + _keys.of("do-again") + ": again"));
}
void Terminal::do_again() {
  read_arrangements(false);
  const bool full = in_hand();
  Arranged& it = _arranged[full];
  const Arrangement was = it.is;
  std::string name;
  std::optional<Colouring> colour;
  if (!it.steps.forth(it.is, &name, &colour)) return notice("nothing was taken back");
  colour ? void(put_colour(*colour)) : came_back(full, was), notice("done again: " + name);
}

// ---- the lines between places ----

double Terminal::line_wide() const { return std::round(11 * _larger); }
Arrangement::Least Terminal::least_room() const {
  const double w = _grasp->letter(), h = _grasp->row(), title = std::ceil(h * 1.9);
  return {{w * 12, title}, title + h * 2, {w * 30, h * 7 + title_tall(theme.text_size, h)}};
}

std::vector<std::pair<Component*, Rectangle>> Terminal::lay_hands(const Rectangle&) {
  while (_grips.size() < _lines.size()) {
    const std::size_t which = _grips.size();
    Hold& grip = _grasp->add<Hold>();
    grip.taken = [this, which](Vector2 at) { take_line(which, at); };
    grip.moved = [this](Vector2 at) { drag_on(at); };
    grip.let_go = [this](Vector2 at) { drag_on(at), let_go_of_it(false); };
    grip.on_click([this, which] { clicked_twice() ? even_line(which) : void(); });
    grip.on_context([this](Vector2 at) { ask_colour(at, 0); });
    _grips.push_back(&grip);
  }
  while (_titles.size() < _puts.size()) {
    const std::size_t which = _titles.size();
    Hold& title = _grasp->add<Hold>();
    title.taken = [this, which](Vector2 at) { take_place(which, at); };
    title.moved = [this](Vector2 at) { drag_on(at); };
    title.let_go = [this](Vector2 at) { drag_on(at), let_go_of_it(false); };
    title.on_click([this, which] { // twice, as a window's title does it
      if (_edit && _edit->pressed_on && which < _puts.size() && _edit->pressed_on == _puts[which].place && clicked_still()) return take_part(_grasp->in()->mouse());
      if (!_edit && clicked_twice() && which < _puts.size()) maximise(_puts[which].place);
    });
    title.on_context([this, which](Vector2 at) { which < _puts.size() ? ask_colour(at, _puts[which].place) : void(); });
    _titles.push_back(&title);
  }
  std::vector<std::pair<Component*, Rectangle>> out;
  _grasp->seen = {};
  Grasp::Seen& seen = _grasp->seen;
  const double title = least_room().title.y;
  for (std::size_t i = 0; i < _titles.size(); ++i) {
    // While they are arranged each is taken hold of anywhere; else by its title, and the line where one types has none.
    const bool there = i < _puts.size() && (_edit || arrangement().count() > 1);
    Rectangle b = there ? _puts[i].box : Rectangle{-100, -100, 0, 0};
    if (there && _edit) {
      const bool you = arrangement().what(_puts[i].place) == "you";
      seen.spots.push_back({b, you ? "You, and this stays" : "", you ? b.height : title, _edit->line < 0 && _edit->chosen == _puts[i].place});
    } else if (there) {
      b.height = std::min(b.height, title_tall(theme.text_size, _grasp->row()));
      // What stands at its right end is pressed, and the rest is what one drags.
      const auto in = _in.find(_puts[i].place);
      b.width -= (in == _in.end() ? _you_title->signs() : in->second.view->signs()).seen().width;
    }
    out.emplace_back(_titles[i], b);
  }
  if (_edit && !_edit->lit.empty()) {
    seen.lit_in = _edit->everywhere ? Rectangle{0, 0, width(), height()} : part_box(_edit->chosen);
    for (const Made& m : _edit->everywhere ? _edit->elsewhere : _edit->made)
      if (m.name + "+" + m.meets == _edit->lit) seen.lit = m.at;
    seen.goes_round = std::fmod(std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count() * 24, 12);
    _stirred = std::chrono::steady_clock::now(); // the light goes on
  }
  if (_edit && _edit->chosen < 0) seen.spots.push_back({part_box(_edit->chosen), "", 0, true});
  seen.editing = _edit.has_value(), seen.plain = _edit && (_edit->asks == Editing::Asks::Colour || _edit->asks == Editing::Asks::Colours), seen.frame = _all_places.grown(8);
  for (std::size_t i = 0; i < _grips.size(); ++i) {
    if (i >= _lines.size()) {
      out.emplace_back(_grips[i], Rectangle{-100, -100, 0, 0});
      continue;
    }
    const Arrangement::Line& l = _lines[i];
    _grips[i]->shape = l.down ? Cursor::Down : Cursor::Across;
    out.emplace_back(_grips[i], l.gap);
    if (_edit && _edit->line == l.id) seen.chosen_line = l.gap;
    if (_edit) { // something to see where one can take hold of it
      const double most = l.down ? l.gap.width : l.gap.height, size = std::min(most * 0.5, 44 * _larger), thick = std::round(5 * _larger);
      const Vector2 c = l.gap.center();
      seen.knobs.push_back(l.down ? Rectangle{std::round(c.x - size / 2), std::round(c.y - thick / 2), size, thick} : Rectangle{std::round(c.x - thick / 2), std::round(c.y - size / 2), thick, size});
    }
    if (_drag ? _drag->line == l.id : _grips[i]->hovered()) _grasp->seen.line = l.gap, _grasp->seen.held = _drag.has_value();
    if (_drag && _drag->line == l.id && _drag->met) {
      const Vector2 c = l.gap.center();
      _grasp->seen.rest = l.down ? Rectangle{_all_places.x, std::round(c.y - 1), _all_places.width, 2} : Rectangle{std::round(c.x - 1), _all_places.y, 2, _all_places.height};
      _grasp->seen.says = _drag->met->what;
    }
  }
  if (_drag && _drag->goes && _drag->line < 0) see_drag();
  else see_joints();
  return out;
}

void Terminal::move_line(int line, Way way, double by) {
  const auto is = std::ranges::find(_lines, line, &Arrangement::Line::id);
  if (is == _lines.end()) return;
  Arrangement& a = arrangement();
  const Arrangement was = a;
  if (a.line_to(_lines, line, is->at() + (way == Way::Right || way == Way::Down ? by : -by))) changed("the line between " + a.between(line) + " moved", was, "line " + std::to_string(line));
}

/// They are where they were before the mouse went down.
void Terminal::keys_back() {
  if (_edit) return _grasp->focus();
  if (_front >= 0 && _keys_at == arrangement().you()) return _places->focus(); // which leaves them to the program
  go_to(_keys_at);
  if (const auto had = _in.find(_keys_at); _wrote && had != _in.end()) had->second.view->write();
}

void Terminal::take_line(std::size_t which, Vector2 at) {
  if (which >= _lines.size()) return keys_back();
  const Arrangement::Line& l = _lines[which];
  _drag = Drag{_grips[which], l.id, at, (l.down ? at.y : at.x) - l.at(), arrangement()};
  (void)_drag->by->escaped(), _drag->by->focus();
}

void Terminal::drag_on(Vector2 at) {
  if (!_drag) return;
  _stirred = _mouse_stirred = Clock::now();
  const Vector2 by = at - _drag->from;
  if (!_drag->goes && std::abs(by.x) + std::abs(by.y) < 3) return;
  _drag->goes = true;
  if (_drag->line < 0) {
    // The bar is the window's lower edge: whoever goes there with a place means below all of them.
    if (_desk_bar->count() && at.y >= _desk_bar->box().y) at.y = _all_places.bottom() - 1;
    _drag->drop = arrangement().drop_at(at, _all_places, line_wide(), least_room(), std::round(24 * _larger), _drag->place);
    if (int place = 0; _drag->drop && as_dropped(&place) == arrangement()) _drag->drop.reset(); // it stands there already
    return;
  }
  // From how it was when the button went down, so that what lets go can be taken hold of again.
  const bool free = _drag->by->lets_go();
  Arrangement a = _drag->was;
  auto lines = a.lines(_all_places, line_wide(), least_room());
  _drag->parted = free && a.part(lines, _drag->line);
  if (_drag->parted) lines = a.lines(_all_places, line_wide(), least_room());
  const auto is = std::ranges::find(lines, _drag->line, &Arrangement::Line::id);
  if (is == lines.end()) return;
  double to = std::clamp((is->down ? at.y : at.x) - _drag->off, is->from, std::max(is->from, is->to));
  _drag->met.reset();
  if (!free) {
    Rests found = come_to_rest(to, 0, Moves::Both, stops_for(a, lines, *is), std::round(8 * _larger), {.from = is->from, .to = is->to});
    to = found.at, _drag->met = std::move(found.met);
  }
  (void)a.line_to(lines, _drag->line, to);
  arrangement() = std::move(a);
}

/// Where this line can come to rest: in line with another, and where it halves or thirds its own room or the window.
std::vector<Stop> Terminal::stops_for(const Arrangement& a, const std::vector<Arrangement::Line>& lines, const Arrangement::Line& line) const {
  std::vector<Stop> out;
  for (const Arrangement::Line& l : lines) // those that it is one with come along, and are no place to rest at
    if (a.can_join(line.id, l.id)) out.push_back({l.at(), "one with " + a.between(l.id), l.id});
  const auto parts = [&](double from, double all, const char* of) {
    for (const auto& [share, name] : {std::pair{0.5, "half"}, {1.0 / 3, "a third"}, {2.0 / 3, "two thirds"}}) out.push_back({from + std::round((all - line_wide()) * share), std::string(name) + of, -1});
  };
  const double from = line.down ? line.room.y : line.room.x, all = line.down ? line.room.height : line.room.width;
  parts(from, all, "");
  if (const double window = line.down ? _all_places.height : _all_places.width; window > all + 1) parts(line.down ? _all_places.y : _all_places.x, window, " of the window");
  return out;
}

void Terminal::let_go_of_it(bool as_it_was) {
  if (!_drag) return;
  const Drag was = *std::exchange(_drag, std::nullopt);
  keys_back();
  if (!was.goes) {
    if (was.line >= 0 && _edit) choose_thing(0, was.line);
    else if (was.place) _edit ? choose_thing(was.place) : go_to(was.place);
    else if (!was.what.empty() && !as_it_was && _edit) put_in(was.what, _edit->line < 0 ? _edit->chosen : arrangement().you(), Side::Right);
    return;
  }
  if (as_it_was) return arrangement() = was.was, notice("left as it was");
  if (was.line < 0) {
    if (!was.drop) return;
    if (!was.place && was.drop->side == Side::Middle) { // it takes the place of one that may have something to ask
      const int onto = was.drop->onto;
      const std::string name = std::string(widget_named(was.what)->name) + " in the place of " + called(was.was, onto);
      if (leave_live(onto, [this, onto, what = was.what, name] { put_there(onto, what, name); })) return;
    }
    _drag = was; // as it is asked about once more
    int place = 0;
    Arrangement then = as_dropped(&place);
    const std::string name = said_of_drop();
    _drag.reset();
    arrangement() = std::move(then), changed(name, was.was);
    if (_edit) choose_thing(place);
    return;
  }
  Arrangement& a = arrangement();
  const std::string mine = "the line between " + a.between(was.line);
  if (was.met && was.met->line >= 0 && a.join(was.line, was.met->line)) changed(mine + " is one with " + a.between(was.met->line), was.was);
  else changed(mine + (was.parted ? " goes by itself" : " moved"), was.was);
}

/// Lines that are one, shown where they meet: always while the places are arranged, and else while the mouse has one of them.
/// One that would come of it when one lets go now is shown as well.
void Terminal::see_joints() {
  const Arrangement& a = arrangement();
  Grasp::Seen& seen = _grasp->seen;
  std::vector<int> done;
  for (std::size_t i = 0; i < _lines.size(); ++i) {
    std::vector<int> all = a.joined(_lines[i].id);
    if (_drag && _drag->line == _lines[i].id && _drag->met && _drag->met->line >= 0) {
      for (const int more : a.joined(_drag->met->line)) all.push_back(more);
      all.push_back(_drag->met->line);
    }
    if (all.empty()) continue;
    all.push_back(_lines[i].id);
    std::vector<const Arrangement::Line*> these;
    bool held = false, near = false;
    for (std::size_t k = 0; k < _lines.size(); ++k) {
      if (std::ranges::find(all, _lines[k].id) == all.end()) continue;
      these.push_back(&_lines[k]);
      if (_drag && _drag->line == _lines[k].id) held = true;
      if (!_drag && _grips[k]->hovered()) near = true;
    }
    if (these.size() < 2 || !(held || near || _edit)) continue;
    const bool down = these.front()->down;
    const auto from = [&](const Arrangement::Line* l) { return down ? l->gap.x : l->gap.y; };
    std::ranges::sort(these, {}, from);
    for (std::size_t k = 0; k < these.size(); ++k) {
      if (held || near) seen.along.push_back(these[k]->gap);
      if (!k) continue;
      const Vector2 a1 = these[k - 1]->gap.center(), b1 = these[k]->gap.center();
      const double end = down ? these[k - 1]->gap.right() : these[k - 1]->gap.bottom(), start = from(these[k]);
      Grasp::Seen::Joint one = down ? Grasp::Seen::Joint{{end, a1.y}, {start, b1.y}} : Grasp::Seen::Joint{{a1.x, end}, {b1.x, start}};
      if (start - end < line_wide() * 2) one.a = one.b = (one.a + one.b) * 0.5; // with one line between them it is one spot
      if (std::ranges::find(seen.joints, one) == seen.joints.end()) seen.joints.push_back(one);
    }
  }
}

void Terminal::even_line(std::size_t which) {
  if (which >= _lines.size()) return;
  const Arrangement was = arrangement();
  if (const int line = _lines[which].id; arrangement().even(line)) changed("even room for " + arrangement().between(line), was);
}

// ---- a place taken by its title, or something new ----

void Terminal::take_place(std::size_t which, Vector2 at) {
  if (which >= _puts.size()) return keys_back();
  _drag = Drag{.by = _titles[which], .from = at, .was = arrangement(), .place = _puts[which].place};
  if (_edit) _edit->pressed_on = _edit->line < 0 ? _edit->chosen : 0;
  (void)_drag->by->escaped(), _drag->by->focus();
}
void Terminal::take_new(Hold* by, const std::string& what, Vector2 at) {
  _drag = Drag{.by = by, .from = at, .was = arrangement(), .what = what};
  (void)by->escaped(), by->focus();
}

/// Beside all of them it keeps about what it had.
double Terminal::share_beside_all(Side side) const {
  const auto is = std::ranges::find(_puts, _drag->place, &Arrangement::Put::place);
  const bool across = side == Side::Left || side == Side::Right;
  return std::clamp(100 * (is == _puts.end() ? 0.25 : across ? is->box.width / _all_places.width : is->box.height / _all_places.height), 15.0, 40.0);
}

Arrangement Terminal::as_dropped(int* place) const {
  Arrangement then = arrangement();
  *place = _drag->place;
  if (!_drag->drop) return then;
  const auto& [onto, side] = *_drag->drop;
  const double share = onto ? 50 : share_beside_all(side);
  if (_drag->place) (void)then.move(_drag->place, onto, side, share);
  else *place = then.add(_drag->what, onto, side, share);
  return then;
}

std::string Terminal::said_of_drop() const {
  const Arrangement& a = arrangement();
  const std::string mine = _drag->place ? called(a, _drag->place) : std::string(widget_named(_drag->what)->name);
  if (!_drag->drop) return mine;
  const auto& [onto, side] = *_drag->drop;
  const std::string other = onto ? called(a, onto) : "all of them";
  if (side == Side::Middle) return _drag->place ? mine + " and " + other + " change places" : mine + " in the place of " + other;
  return mine + (side == Side::Left ? " left of " : side == Side::Right ? " right of " : side == Side::Above ? " above " : " below ") + other;
}

/// What comes of it, while it is held: where it would stand, and with whom it would change.
void Terminal::see_drag() {
  Grasp::Seen& seen = _grasp->seen;
  const auto stands = std::ranges::find(_puts, _drag->place, &Arrangement::Put::place);
  if (stands != _puts.end()) seen.from = stands->box;
  if (_drag->place && _drag->place == arrangement().you()) {
    seen.says = "You stay here: put the others around you", seen.from = {};
    return;
  }
  seen.says = said_of_drop();
  if (!_drag->drop) {
    if (!_drag->place && arrangement().count() >= Arrangement::most) seen.says = std::format("a window has {} places at most", Arrangement::most);
    return;
  }
  // Of the places as one sees them, and not as they will be: what it leaves is given to others only once it is let go.
  const auto& [onto, side] = *_drag->drop;
  const auto other = std::ranges::find(_puts, onto, &Arrangement::Put::place);
  Rectangle b = other == _puts.end() ? _all_places : other->box;
  const double part = onto ? 0.5 : share_beside_all(side) / 100;
  if (side == Side::Left || side == Side::Right) b.x += side == Side::Right ? std::round(b.width * (1 - part)) : 0, b.width = std::round(b.width * part);
  if (side == Side::Above || side == Side::Below) b.y += side == Side::Below ? std::round(b.height * (1 - part)) : 0, b.height = std::round(b.height * part);
  seen.goes.push_back(b);
  if (side == Side::Middle && _drag->place) seen.goes.push_back(seen.from);
}

// ---- arranging ----

Rectangle Terminal::drawn_in(const Rectangle& room) const {
  const double by = std::round(_in_by * std::clamp(std::min(room.width, room.height) * 0.018, 6.0, 22.0));
  return {room.x + by, room.y + by, std::max(1.0, room.width - by * 2), std::max(1.0, room.height - by * 2)};
}

void Terminal::toggle_edit() {
  if (_edit) return leave_edit();
  if (_in.contains(over_all)) return; // help lies over them
  int at = at_place();
  if (window_of(at)) at = arrangement().you(), fetch(), _panel->raise(); // it is the first window that is arranged
  _alone = 0, _edit = Editing{.was = arrangement(), .chosen = at, .keys_at = at};
  wear_theme(true);
  (void)_grasp->heard(), _grasp->focus();
}
void Terminal::leave_edit() {
  if (!_edit) return;
  if (_drag) let_go_of_it(true);
  const int to = _edit->keys_at;
  _edit.reset();
  wear_theme(true);
  _keys_at = arrangement().has(to) ? to : arrangement().you(), _wrote = false, keys_back();
}

void Terminal::choose_thing(int place, int line) {
  if (!_edit) return;
  if (place != _edit->chosen || line != _edit->line) _edit->asks = Editing::Asks::Nothing, _edit->row = -1, _edit->everywhere = false, _palette_at = {}; // that is said for each anew, so that nobody colours all by one that he meant alone
  if (line < 0) _edit->chosen = place;
  _edit->line = line;
}
/// Every place and every line, one after the other.
void Terminal::next_thing(bool back) {
  std::vector<std::pair<int, int>> all;
  for (const Arrangement::Put& p : _puts) all.emplace_back(p.place, -1);
  for (const Arrangement::Line& l : _lines) all.emplace_back(0, l.id);
  for (const int edge : {Arrangement::top_row, Arrangement::foot_bar})
    if (part_box(edge).height > 0) all.emplace_back(edge, -1);
  if (all.empty()) return;
  const auto now = std::ranges::find_if(all, [&](const auto& each) { return _edit->line >= 0 ? each.second == _edit->line : each.first == _edit->chosen && each.second < 0; });
  const std::size_t at = now == all.end() ? 0 : (std::size_t(now - all.begin()) + (back ? all.size() - 1 : 1)) % all.size();
  choose_thing(all[at].first, all[at].second);
}

void Terminal::put_in(const std::string& what, int onto, Side side) {
  const Arrangement was = arrangement();
  _edit->asks = Editing::Asks::Nothing;
  if (const std::string instead = std::string(widget_named(what)->name) + " in the place of " + called(was, onto); side == Side::Middle && leave_live(onto, [this, onto, what, instead] { put_there(onto, what, instead); })) return;
  const int made = arrangement().add(what, onto, side);
  if (made < 0) return notice(std::format("a window has {} places at most", Arrangement::most));
  const std::string name = widget_named(what)->name;
  changed(side == Side::Middle ? name + " in the place of " + called(was, onto) : name + (side == Side::Right ? " right of " : " below ") + called(was, onto), was), choose_thing(made);
}

/// By keys: past the one where one types, in exchange with any other, and at the window's edge beside all of them.
void Terminal::move_chosen(Way way) {
  const int place = _edit->chosen;
  if (_edit->line >= 0 || place < 0) return;
  if (place == arrangement().you()) return notice("this is where you type, and it stays: put the others around it");
  const Arrangement was = arrangement();
  const Side side = way == Way::Left ? Side::Left : way == Way::Right ? Side::Right : way == Way::Up ? Side::Above : Side::Below;
  const int other = was.beside(place, way);
  std::string name = called(was, place);
  if (other < 0) {
    if (!arrangement().move(place, 0, side, 25)) return;
    name += std::string(way == Way::Left ? " left of" : way == Way::Right ? " right of" : way == Way::Up ? " above" : " below") + " all of them";
  } else if (other == was.you()) {
    if (!arrangement().move(place, other, side)) return;
    name += std::string(way == Way::Left ? " left of" : way == Way::Right ? " right of" : way == Way::Up ? " above" : " below") + " You";
  } else {
    if (!arrangement().move(place, other, Side::Middle)) return;
    name += " and " + called(was, other) + " change places";
  }
  changed(name, was);
}

/// The line that this one is joined to by a key: the nearest of those it can be one with.
std::vector<Arrangement::Line>::const_iterator Terminal::nearest_to(int line) const {
  const auto mine = std::ranges::find(_lines, line, &Arrangement::Line::id);
  auto best = _lines.end();
  if (mine == _lines.end()) return best;
  for (auto l = _lines.begin(); l != _lines.end(); ++l)
    if (arrangement().can_join(line, l->id) && (best == _lines.end() || std::abs(l->at() - mine->at()) < std::abs(best->at() - mine->at()))) best = l;
  return best;
}

std::vector<Deed> Terminal::deeds_of_chosen() {
  using Asks = Editing::Asks;
  std::vector<Deed> out;
  if (_edit->asks == Asks::Colours || _edit->asks == Asks::Colour) return deeds_of_colours();
  if (_edit->line >= 0) {
    out.push_back({"e", "Even", [this] {
                     const Arrangement was = arrangement();
                     if (arrangement().even(_edit->line)) changed("even room for " + arrangement().between(_edit->line), was);
                   }, false, "as much room on both sides"});
    const int line = _edit->line;
    if (!arrangement().joined(line).empty())
      out.push_back({"j", "Take it apart", [this, line] {
                       const Arrangement was = arrangement();
                       if (arrangement().part(_lines, line)) changed("the line between " + was.between(line) + " goes by itself", was);
                     }, false, "from the lines that it is one with"});
    else if (const auto other = nearest_to(line); other != _lines.end())
      out.push_back({"j", "Join", [this, line, id = other->id, at = other->at()] {
                       Arrangement& a = arrangement();
                       const Arrangement was = a;
                       (void)a.line_to(_lines, line, at);
                       if (a.join(line, id)) changed("the line between " + a.between(line) + " is one with " + a.between(id), was);
                     }, false, "with the line between " + arrangement().between(other->id)});
    return out;
  }
  const int place = _edit->chosen;
  if (place < 0) return out; // it has colours, and nothing else
  if (_edit->asks == Asks::Options) {
    out = std::move(settings_of(place).rows.front().deeds);
    return out;
  }
  if (_edit->asks != Asks::Nothing) {
    static constexpr const char* marks = "asdfghjkl";
    int n = 0;
    for (const WidgetKind& k : widget_kinds())
      if (std::string(k.id) != "you" && std::string(k.id) != "choose")
        out.push_back({std::string(1, marks[n++]), k.name, [this, place, id = std::string(k.id), asks = _edit->asks] { put_in(id, place, asks == Asks::Right ? Side::Right : asks == Asks::Below ? Side::Below : Side::Middle); }});
    return out;
  }
  const auto ask = [this](Asks what) { return [this, what] { _edit->asks = what; }; };
  out.push_back({"r", "Another to the right", ask(Asks::Right)});
  out.push_back({"b", "Another below", ask(Asks::Below)});
  if (place == arrangement().you()) return out;
  out.push_back({"w", "Something else here", ask(Asks::Instead)});
  if (const WidgetKind* kind = widget_named(arrangement().what(place)); kind && !kind->options.empty()) out.push_back({"o", "Options", ask(Asks::Options)});
  out.push_back({"x", "Take it out", [this, place] {
                   if (leave_live(place, [this, place] { close_place(place); })) return;
                   const Arrangement was = arrangement();
                   const int next = was.beside(place, Way::Left) >= 0 ? was.beside(place, Way::Left) : was.you();
                   if (arrangement().close(place)) changed(called(was, place) + " taken out", was), choose_thing(next);
                 }});
  return out;
}

std::vector<Deed> Terminal::deeds_of_edit() {
  std::vector<Deed> out;
  const Steps& steps = _arranged[_full].steps;
  if (_edit->asks != Editing::Asks::Nothing) out.push_back({"Escape", "Back", [this] { _edit->asks = Editing::Asks::Nothing; }});
  if (!steps.next_back().empty()) out.push_back({"z", "Take back", [this] { take_back(); }, false, steps.next_back()});
  if (!steps.next_forth().empty()) out.push_back({"y", "Do again", [this] { do_again(); }, false, steps.next_forth()});
  Arrangement was = _edit->was;
  was.buttons = arrangement().buttons;
  if (was != arrangement()) out.push_back({"0", "All as it was", [this, was] {
                                             const Arrangement now = arrangement();
                                             arrangement() = was, changed("all as it was when you came in", now), came_back(_full, now);
                                             if (!arrangement().has(_edit->chosen)) choose_thing(arrangement().you());
                                           }, false, "when you came in"});
  if (_edit->asks == Editing::Asks::Nothing && _edit->line < 0) out.push_back({"c", "Colour it", [this] { _edit->asks = Editing::Asks::Colours, _edit->row = 0, _edit->rests = _grasp->in()->mouse(); }});
  if (_edit->asks == Editing::Asks::Nothing) out.push_back({"Escape", "Done", [this] { leave_edit(); }, true});
  return out;
}

void Terminal::edit_hears(const std::vector<Stroke>& strokes) {
  using Asks = Editing::Asks;
  for (const Stroke& s : strokes) {
    if (!_edit) return; // one of them was the way out
    const bool ctrl = s.ctrl && !s.alt;
    if (ctrl && !s.again && s.key == key_with('z', Key::Z)) take_back();
    else if (ctrl && !s.again && s.key == key_with('y', Key::Y)) do_again();
    if (s.ctrl || (s.alt && !s.shift)) continue;
    const Way* way = nullptr;
    static constexpr std::pair<Key, Way> ways[] = {{Key::Left, Way::Left}, {Key::Right, Way::Right}, {Key::Up, Way::Up}, {Key::Down, Way::Down}};
    for (const auto& [key, is] : ways)
      if (s.key == key) way = &is;
    if (_edit->line < 0 && (_edit->asks == Asks::Colours || _edit->asks == Asks::Colour) && _edit->made_is != _edit->chosen) look_through(); // it was chosen by a key of this same step
    if ((_edit->asks == Asks::Colours || _edit->asks == Asks::Colour) && !s.shift && !s.alt && !_edit->made.empty()) { // the keys are in the list
      const int n = int(_edit->made.size());
      if (s.key == Key::Up || s.key == Key::Down) {
        _edit->row = std::clamp(_edit->row + (s.key == Key::Up ? -1 : 1), 0, n - 1), _edit->asks = Asks::Colours, _edit->rests = _grasp->in()->mouse();
        continue;
      }
      if ((s.key == Key::Enter || s.key == Key::PadEnter) && !s.again && _edit->row >= 0 && _edit->row < n) {
        take_colour(_edit->made[std::size_t(_edit->row)].name);
        continue;
      }
    }
    if (way) {
      if (_edit->line >= 0) {
        const auto l = std::ranges::find(_lines, _edit->line, &Arrangement::Line::id);
        if (l != _lines.end() && l->down == (*way == Way::Up || *way == Way::Down)) move_line(l->id, *way, s.shift ? 1 : std::round(8 * _larger));
      } else if (s.shift && s.alt) move_line(arrangement().line_of(_edit->chosen, *way), *way, std::round(8 * _larger));
      else if (s.shift && !s.again) move_chosen(*way);
      else if (const int to = s.shift || s.again ? -1 : arrangement().beside(_edit->chosen, *way); to >= 0) choose_thing(to);
      continue;
    }
    if (s.alt || (s.again && _edit->asks != Asks::Colour)) continue; // a colour goes on for as long as its key is held
    if (s.again && s.typed.empty()) continue;
    if (s.key == Key::Tab) next_thing(s.shift);
    else if (s.key == Key::Escape) _edit->asks != Asks::Nothing ? void(_edit->asks = Asks::Nothing) : leave_edit();
    else if (s.typed.size() == 1 || _edit->asks == Asks::Colour) for (const char letter : small(s.typed)) { // of a key that is held, several may come in one step
      if (!_edit) return;
      const std::string mark(1, letter);
      if (mark == "e" && _edit->asks == Asks::Colour) {
        if (!s.again) colour_all(!_edit->everywhere);
        continue;
      }
      if (mark[0] >= '1' && mark[0] <= '9') {
        const auto all = arrangement().boxes({0, 0, 1000, 1000}, 0);
        if (const std::size_t n = std::size_t(mark[0] - '1'); n < all.size()) choose_thing(all[n].place);
        continue;
      }
      std::vector<Deed> all = deeds_of_chosen();
      for (Deed& d : deeds_of_edit()) all.push_back(std::move(d));
      if (const auto is = std::ranges::find(all, mark, &Deed::mark); is != all.end()) is->act();
    }
  }
}

/// What can be done with what is chosen, and with all of it; and what can be put in, to be dragged there.
void Terminal::draw_edit_bar() {
  if (!_edit) return void(_edit_is.clear());
  using Asks = Editing::Asks;
  const Arrangement& a = arrangement();
  if (_edit->line < 0 && _edit->chosen > 0 && !a.has(_edit->chosen)) _edit->chosen = a.you(), _edit->asks = Asks::Nothing;
  const std::string name = _edit->line >= 0 ? "The line between " + a.between(_edit->line) : name_of_part(_edit->chosen);
  std::string about = _edit->asks == Asks::Right ? "What is to stand to the right of " + name + "?" : _edit->asks == Asks::Below ? "What is to stand below " + name + "?" :
                      _edit->asks == Asks::Instead ? "What is to stand in the place of " + name + "?" : _edit->asks == Asks::Options ? name + ", its options:" : _edit->asks == Asks::Colours ? name + ": the arrows go through its list, and Enter takes a row" : _edit->asks == Asks::Colour ? about_colour() : name;
  if (!about.empty()) about[0] = char(std::toupper(std::uint8_t(about[0])));
  const auto mine = deeds_of_chosen(), all = deeds_of_edit();
  std::string is = about + (a.buttons ? "b" : "k") + std::format("{} {} {}", _larger, look().n, _edit->everywhere);
  for (const auto* each : {&mine, &all})
    for (const Deed& d : *each) is += "\x01" + d.mark + d.name + d.faint;
  if (is == _edit_is) return;
  _edit_is = is, _edit_bar->clear();
  const double w = _grasp->letter();
  _edit_bar->spacing(6 * _larger).padding({0, 4 * _larger, 0, 0});
  const std::function<bool()> live = [] { return true; };
  const std::function<void()> first = [] {};
  auto& one = _edit_bar->add<Layout>().wrap().width(fill()).align(Align::Center).spacing(w * 1.6).line_spacing(4 * _larger);
  one.add<Text>(about).font("machine:monospace bold").color([this] { return amber(theme); });
  if (_edit->asks != Asks::Colour) add_deeds(one, mine, a.buttons, live, first); // those stand in the list, under the colour that they are about
  auto& two = _edit_bar->add<Layout>().wrap().width(fill()).align(Align::Center).spacing(w * 1.6).line_spacing(4 * _larger);
  if (_edit->asks == Asks::Nothing) {
    two.add<Text>("Drag in:").font(mono).faint();
    for (const WidgetKind& k : widget_kinds())
      if (std::string(k.id) != "you" && std::string(k.id) != "choose") {
        Chip& chip = two.add<Chip>(k.name);
        chip.taken = [this, &chip, id = std::string(k.id)](Vector2 at) { take_new(&chip, id, at); };
        chip.moved = [this](Vector2 at) { drag_on(at); };
        chip.let_go = [this](Vector2 at) { drag_on(at), let_go_of_it(false); };
      }
  }
  add_deeds(two, all, a.buttons, live, first);
  if (_edit->asks == Asks::Colour)
    _edit_bar->add<Text>("A click takes a colour. The letters turn it, and go on while they are held. `e` is everywhere, or only here. " + kept_in()).font(mono).faint().width(fill());
  if (_edit->asks == Asks::Nothing)
    _edit_bar->add<Text>(_edit->line >= 0 ? "The arrows move it, with Shift by one pixel. Tab goes on to the next." :
                                            "Drag a place onto another: near an edge it comes beside it, in the middle they change. Arrows choose, with Shift they move it. Tab goes round, also to the lines. The list says what a place is made of: a click on a row, or on the thing itself, colours it.")
        .font(mono).faint().width(fill());
}

void Terminal::notice(std::string words) { _notice = std::move(words), _noticed = Clock::now(); }

void Terminal::look_at_hands(double dt) {
  if (_edit ? _in_by < 1 : _in_by > 0) _in_by = std::clamp(_in_by + (_edit ? dt : -dt) / 0.12, 0.0, 1.0), _stirred = Clock::now();
  if (_drag && !_drag->by->held()) let_go_of_it(true); // the press ended somewhere that nobody heard, as when the window went away
  if (_drag) return;
  if (_edit && !_grasp->focused() && !_grasp->in()->open_menu_now()) _grasp->focus(); // a click on what takes no keys
  draw_edit_bar(), draw_palette();
  _keys_at = at_place();
  if (window_of(_keys_at)) _keys_at = arrangement().you(); // what a hand does here gives them back to this window
  const auto has = _in.find(_keys_at);
  _wrote = has != _in.end() && has->second.view->writing();
  if (!_notice.empty() && Clock::now() - _noticed > std::chrono::seconds(5)) _notice.clear();
}

} // namespace terminal
