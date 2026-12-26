// The terminal's places in windows of their own: which are open, where they stand, and what is so when a screen is gone. What a
// window is in the file, and where that is on a screen, is in windows.cpp; the window itself in beside.cpp.

#include "terminal.hpp"

#include <zengine/assets.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace terminal {

using namespace zen;
using Clock = std::chrono::steady_clock;

namespace {
constexpr int of_strip = 100; ///< the strip's windows are counted from there on, as it has a file of its own
}

/// Its arrangement, whichever of the two is to be seen in the first window.
Arrangement& Terminal::holds(int place) { return _arranged[0].is.has(place) ? _arranged[0].is : _arranged[1].is; }
const Arrangement& Terminal::holds(int place) const { return const_cast<Terminal*>(this)->holds(place); }

/// The window that it is meant for, by its file; 0 for the first.
int Terminal::meant_for(int place) const {
  const bool full = !_arranged[0].is.has(place);
  const int n = std::atoi(_arranged[full].is.option(place, "window").c_str());
  return n < 2 || n > 99 ? 0 : full ? n : n + of_strip;
}
/// The one that it stands in: the first, too, where its own is not open, as its screen is gone.
int Terminal::window_of(int place) const {
  if (holds(place).minimised(place)) return 0; // it is kept in the first, out of sight, whichever it comes back to
  const int n = meant_for(place);
  return _beside.contains(n) ? n : 0;
}
int Terminal::window_with_keys() const {
  const Beside* const is = Beside::with_keys();
  for (const auto& [n, own] : _beside)
    if (own.window.get() == is) return n;
  return 0;
}
WindowRow* Terminal::row_of_window(int n) {
  Arranged& in = _arranged[n < of_strip];
  const auto is = std::ranges::find(in.windows, n < of_strip ? n : n - of_strip, &WindowRow::number);
  return is == in.windows.end() ? nullptr : &*is;
}
int Terminal::first_in(int n) const {
  for (const auto& [place, in] : _in)
    if (in.window == n && in.view->has_keys()) return place;
  for (const auto& [place, in] : _in)
    if (in.window == n) return place;
  return arrangement().you();
}
int Terminal::window_beside(int n, Way way) const {
  std::vector<std::pair<int, Rectangle>> all;
  if (!is_away()) all.emplace_back(0, _panel->box());
  for (const auto& [each, own] : _beside) all.emplace_back(each, own.window->box());
  const auto here = std::ranges::find(all, n, [](const auto& each) { return each.first; });
  if (here == all.end()) return -1;
  int best = -1;
  double nearest = 1e18;
  for (const auto& [each, box] : all) {
    if (each == n) continue;
    const Vector2 to = box.center() - here->second.center();
    const double along = way == Way::Left ? -to.x : way == Way::Right ? to.x : way == Way::Up ? -to.y : to.y, aside = way == Way::Left || way == Way::Right ? std::abs(to.y) : std::abs(to.x);
    if (along <= 1 || aside > along * 2) continue;
    if (along + aside < nearest) nearest = along + aside, best = each;
  }
  return best;
}
std::string Terminal::names_in(int n) const {
  std::string out;
  for (const Arranged& in : _arranged)
    for (const int place : in.is.places())
      if (meant_for(place) == n && !in.is.minimised(place)) out += (out.empty() ? "" : ", ") + std::string(widget_named(in.is.what(place))->name);
  return out;
}

/// Those that are wanted and whose screen is there are open, and no others. What stood in one that goes is in the first again.
void Terminal::look_at_windows(Clock::time_point now) {
  if (now - _screens_looked > std::chrono::milliseconds(Beside::tried ? 500 : 2000)) { // none comes or goes unseen for longer
    _screens_looked = now;
    if (auto screens = screens_now(); screens != _screens) _screens = std::move(screens), _windows_old = true;
  }
  if (std::exchange(_windows_old, false)) put_windows_right();
  for (auto& [n, own] : _beside) {
    WindowRow* const row = row_of_window(n);
    if (!row) continue;
    if (own.window->asked_to_close()) {
      const std::string names = names_in(n);
      say(Said::By::Terminal, "", names + (names.find(',') == std::string::npos ? " is" : " are") + " back in the first window. " + _keys.of("own-window") + " gives a place one of its own.");
      return bring_home(n);
    }
    if (own.window->moved()) { // by a hand, or by Win with an arrow
      moved_to(*row, own.window->box(), _screens);
      own.box = own.window->box(), remember_windows(), keep_arrangement(n < of_strip);
      dress_window(n);
    }
    if (own.room != !_alerts.empty() && (!own.window->hovered() || now - _mouse_stirred > std::chrono::milliseconds(1500))) own.room = !own.room, own.window->stirs();
    own.window->title(names_in(n) + "  \xc2\xb7  WeaverOS");
  }
}

void Terminal::put_windows_right() {
  bool other = false;
  for (const bool full : {false, true}) {
    Arranged& in = _arranged[full];
    for (const int place : in.is.places()) { // a number without a row, as a person may write it
      const int n = meant_for(place), of = full ? n : n - of_strip;
      if (n && std::ranges::none_of(in.windows, [&](const WindowRow& r) { return r.number == of; })) {
        const auto stood = _window_stood.find(place);
        in.windows.push_back(stood == _window_stood.end() ? WindowRow{} : stood->second), in.windows.back().number = of;
      }
    }
    for (const WindowRow& r : in.windows) {
      const int n = full ? r.number : r.number + of_strip, screen = screen_of(r, _screens);
      const bool used = std::ranges::any_of(in.is.places(), [&](int place) { return meant_for(place) == n && !in.is.minimised(place); }), open = _beside.contains(n);
      if (used && screen >= 0) {
        const Rectangle box = box_of(r, _screens[std::size_t(screen)]);
        if (!open) other = open_window(n, r, box) || other;
        else if (OwnWindow& own = _beside[n]; own.box != box || own.is_full != r.full) own.window->to(own.box = box, own.is_full = r.full);
        if (_beside.contains(n)) dress_window(n);
      } else if (open) shut_window(n), other = true;
    }
  }
  for (const bool full : {false, true}) // nothing stands in it any more
    std::erase_if(_arranged[full].windows, [&](const WindowRow& r) { return std::ranges::none_of(_arranged[full].is.places(), [&](int place) { return meant_for(place) == (full ? r.number : r.number + of_strip); }); });
  for (auto it = _beside.begin(); it != _beside.end();) // its row is gone from the file
    if (const int n = it->first; (++it, !row_of_window(n))) shut_window(n), other = true;
  if (other) set_up_places();
  remember_windows();
}
/// So that a place that is taken out again, or comes back by the key that takes back, has its window where that was.
void Terminal::remember_windows() {
  for (const Arranged& in : _arranged)
    for (const int place : in.is.places())
      if (const WindowRow* row = row_of_window(meant_for(place))) _window_stood[place] = *row;
}
void Terminal::rows_as_remembered(bool full) {
  std::vector<WindowRow>& rows = _arranged[full].windows;
  rows.clear();
  for (const int place : _arranged[full].is.places())
    if (const int n = meant_for(place), of = full ? n : n - of_strip; n && std::ranges::find(rows, of, &WindowRow::number) == rows.end())
      if (const auto stood = _window_stood.find(place); stood != _window_stood.end()) rows.push_back(stood->second), rows.back().number = of;
}

bool Terminal::open_window(int n, const WindowRow& row, const Rectangle& box) {
  auto made = std::make_unique<Beside>(names_in(n), box, row.full, _places->assets());
  if (!made->wrong().empty()) {
    if (std::exchange(_window_refused, n) != n) say(Said::By::Trouble, "", names_in(n) + " could not have a window of its own: " + made->wrong());
    return false;
  }
  OwnWindow& own = _beside[n];
  own.window = std::move(made), own.box = box, own.is_full = row.full;
  // An alert's button has a row of its own over them, which comes and goes while no hand is there: else what one is about to press
  // would move away under it.
  auto& alert = own.window->ui().root().add<Layout>().horizontal().width(fill()).shown_when([this, n] { return _beside.contains(n) && _beside.at(n).room; });
  alert.add<Space>().width(fill());
  AlertButton::Shows shows = alert_shows();
  shows.key = [this] { return arrangement().buttons ? _keys.of("alert") : std::string{}; };
  alert.add<AlertButton>(std::move(shows)).name("alert");
  own.places = &own.window->ui().root().add<Places>();
  own.places->boxes = [this, n](const Rectangle& room) { return lay_window(n, room); };
  own.hands.find = _hands.find, own.hands.click = _hands.click, own.hands.menu = _hands.menu;
  own.window->ui().root().add<ThingCard>(&own.hands, [this](const Hands::Pointed& p) { return about(p); }).pin(Spot::TopLeft).size(fill(), fill());
  own.window->rests_at([this, n](const Rectangle& hand, std::optional<Moves> x, std::optional<Moves> y) {
    std::vector<Rectangle> others;
    if (_full) others.push_back(_panel->box());
    for (const auto& [each, one] : _beside)
      if (each != n) others.push_back(one.window->box());
    const int on = screen_with(hand, _screens);
    const double reach = alt_is_held() ? 0 : 8 * (on < 0 ? 1 : _screens[std::size_t(on)].scale);
    return at_rest(hand, x, y, _screens, others, reach);
  });
  return true;
}
void Terminal::shut_window(int n) {
  for (auto it = _in.begin(); it != _in.end();) // what is written in one of them stays: it is kept by what it is about
    if (it->second.window == n) it->second.view->remove(), it = _in.erase(it);
    else ++it;
  if (window_with_keys() == n) _panel->raise(); // they are the first one's then, and no other program's
  // The press on "Back into the first window" is in that very window, which is still at it: it goes at the end of this step.
  if (auto it = _beside.extract(n)) _shut.push_back(std::move(it));
}
/// The colours of the first, and letters as large to the eye as there, whatever the scale of its screen.
void Terminal::dress_window(int n) {
  OwnWindow& own = _beside[n];
  const WindowRow* const row = row_of_window(n);
  const int screen = row ? screen_of(*row, _screens) : -1;
  const double scale = screen < 0 ? 1 : _screens[std::size_t(screen)].scale;
  own.window->theme = theme;
  own.window->theme.text_size = std::round((row && row->letters ? row->letters : _letters) * scale);
  own.window->ui().root().padding({10 * scale, 8 * scale});
  own.window->dress(), own.window->stirs();
  _pages_old = true;
}
double Terminal::lines_wide(int n) const { return std::round(_beside.at(n).window->theme.text_size * 0.7); }
std::vector<std::pair<Component*, Rectangle>> Terminal::lay_window(int n, const Rectangle& room) {
  std::vector<std::pair<Component*, Rectangle>> out;
  const Arrangement in = seen_in(n);
  OwnWindow& own = _beside[n];
  own.places->lines.clear(), own.places->surfaces.clear();
  const double between = lines_wide(n);
  for (const auto& p : in.boxes(room, between)) {
    if (const auto at = _in.find(p.place); at != _in.end()) at->second.view->fold(false), at->second.box = p.box, at->second.away = false;
    if (p.box.right() < room.right() - 2) own.places->lines.push_back({std::round(p.box.right() + between / 2), p.box.y, 1, p.box.height});
    if (p.box.bottom() < room.bottom() - 2) own.places->lines.push_back({p.box.x, std::round(p.box.bottom() + between / 2), p.box.width, 1});
    own.places->surfaces.push_back({p.box, ground_of(p.place)});
    if (const auto at = _in.find(p.place); at != _in.end()) out.emplace_back(at->second.view, p.box);
  }
  return out;
}

/// One key takes a place out, and the same brings it back to where it was: it never left the tree.
void Terminal::own_window(int place) {
  Arrangement& a = holds(place);
  if (place == over_all) return;
  if (a.what(place) == "you") return say(Said::By::Terminal, "", "This is where you type, and it stays in the first window. Another place can have a window of its own.");
  const bool full = full_has(place);
  const Arrangement was = a;
  std::string name = called(a, place) + " in a window of its own";
  if (meant_for(place)) {
    a.set(place, "window", ""), name = called(a, place) + " back in the first window";
  } else if (const auto stood = _window_stood.find(place); stood != _window_stood.end()) { // where it was the last time
    WindowRow row = stood->second;
    row.number = free_number(_arranged[full].windows);
    a.set(place, "window", std::to_string(row.number)), _arranged[full].windows.push_back(row);
  } else {
    // It opens on the next screen, where there is one, as large as one reads with ease; else over this one, a little aside.
    WindowRow row{.number = free_number(_arranged[full].windows)};
    const int here = screen_with(_panel->box(), _screens), next = _screens.size() > 1 ? (here + 1) % int(_screens.size()) : here;
    row.screen = std::max(0, next) + 1, row.monitor = next >= 0 ? _screens[std::size_t(next)].monitor : "";
    const double aside = 3.0 * double(_arranged[full].windows.size());
    row.x += aside, row.y += aside;
    a.set(place, "window", std::to_string(row.number));
    _arranged[full].windows.push_back(row);
  }
  _alone = 0;
  changed(full, name, was);
  if (!meant_for(place)) fetch(); // it goes there, and that is said there
  go_to(place);
}
void Terminal::bring_home(int n) {
  const bool full = n < of_strip;
  const Arrangement was = _arranged[full].is;
  const std::string name = names_in(n) + " back in the first window";
  for (const int place : was.places())
    if (window_of(place) == n) _arranged[full].is.set(place, "window", ""); // one that is minimised keeps where it was
  changed(full, name, was), go_to(arrangement().you());
}

void Terminal::full_window(int n) {
  WindowRow* const row = row_of_window(n);
  if (!row) return;
  row->full = !row->full;
  _windows_old = true, keep_arrangement(n < of_strip);
}
void Terminal::window_to_next_screen(int n) {
  WindowRow* const row = row_of_window(n);
  if (!row || _screens.empty()) return;
  const int next = (std::max(0, screen_of(*row, _screens)) + 1) % int(_screens.size());
  row->screen = next + 1, row->monitor = _screens[std::size_t(next)].monitor;
  // As it is written: one word of plain letters.
  moved_to(*row, box_of(*row, _screens[std::size_t(next)]), _screens);
  _windows_old = true, keep_arrangement(n < of_strip);
}

void Terminal::windows_begin(double dt) {
  std::vector<int> all;
  for (const auto& [n, _] : _beside) all.push_back(n);
  for (const int n : all) { // of which a press can shut one, or open another
    const auto at = _beside.find(n);
    if (at == _beside.end()) continue;
    OwnWindow& own = at->second;
    own.hands.news = _hands.news, own.hands.rims = _hands.rims;
    own.window->begin(dt);
    if (!_beside.contains(n)) continue;
    // A click on what takes no keys leaves them with nobody: they are the place's that it is in.
    if (std::ranges::none_of(_in, [n](const auto& each) { return each.second.window == n && each.second.view->has_keys(); }))
      for (auto& [_, in] : _in)
        if (in.window == n && (in.view->box().contains(own.window->input().mouse()) || &in == &_in[first_in(n)])) in.view->focus();
    if (own.window->stirred()) _stirred = Clock::now();
    if (std::ranges::any_of(_in, [n](const auto& each) { return each.second.window == n && each.second.view->writing(); })) own.window->stirs(); // its caret blinks
    if (own.window->input().mouse_moved() != Vector2{}) _mouse_stirred = Clock::now();
  }
}
void Terminal::windows_end(double dt) {
  _shut.clear();
  for (auto& [_, own] : _beside) own.window->end(dt);
}

} // namespace terminal
