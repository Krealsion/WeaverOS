// What each place has at the right end of its title, as a window has it, and the bar at the foot of the desk: what is minimised
// and what is open in a window. What minimised means is the arrangement's (arrangement.cpp); how it looks is in title.cpp and
// bar_view.cpp.

#include "bar_view.hpp"
#include "terminal.hpp"

#include <algorithm>
#include <cmath>
#include <format>

namespace terminal {

using namespace zen;

/// The four, for a place of ours: what each does is what its key does.
std::vector<TitleDeed> Terminal::title_deeds(int place) {
  using Sign = TitleDeed::Sign;
  const auto you = [this, place] { return holds(place).what(place) == "you"; };
  const auto says = [this](Sign sign, const char* action, std::function<bool()> on, const char* off) {
    return [this, sign, action, on = std::move(on), off] { return std::string(on && on() ? off : called(sign)) + (_keys.of(action).empty() ? "" : "   " + _keys.of(action)); };
  };
  const std::function<bool()> large = [this, place] {
    if (const int n = window_of(place)) return _beside[n].is_full;
    return _alone == place;
  };
  const std::function<bool()> set = [this, place] {
    const auto in = _in.find(place);
    return in != _in.end() && in->second.settings;
  };
  return {{Sign::Settings, [this, place] { settings(place); }, says(Sign::Settings, "settings", set, "Back"), set,
           [this, place, you] {
             const WidgetKind* kind = widget_named(holds(place).what(place));
             return you() || (kind && !kind->options.empty());
           }},
          {Sign::Minimise, [this, place] { minimise(place, true); }, says(Sign::Minimise, "minimise", {}, ""), {}, [you] { return !you(); }},
          {Sign::Maximise, [this, place] { maximise(place); }, says(Sign::Maximise, "alone", large, "As it was"), large},
          {Sign::Close, [this, place] { close_place(place); }, says(Sign::Close, "close-place", {}, ""), {}, [you] { return !you(); }}};
}

/// What can be set of it, in its own room. Of the place where one types that is what `config` says.
void Terminal::settings(int place) {
  if (place == over_all) return;
  if (holds(place).what(place) == "you") {
    if (_front >= 0) to_front(-1);
    const living::Options now = read_options();
    say(Said::By::Terminal, "", now.shown("", false) + "\n`config open` opens the file in which you set them.");
    for (const auto& each : now.troubles()) say(Said::By::Trouble, "", now.sentence(each));
    return go_to(place);
  }
  const WidgetKind* kind = widget_named(holds(place).what(place));
  if (!kind || kind->options.empty()) return notice("there is nothing to set here");
  _in[place].settings = !_in[place].settings, _pages_old = true, go_to(place);
}

/// Into the bar, and back to where it was. What was chosen, opened or half written in it is there again.
void Terminal::minimise(int place, bool down) {
  if (place == over_all) return;
  Arrangement& a = holds(place);
  if (a.what(place) == "you") return notice("this is where you type, and it stays in sight");
  const bool full = full_has(place), had = at_place() == place;
  const Arrangement was = a;
  if (!a.minimise(place, down)) return;
  if (_alone) _alone = 0;
  if (down && _edit) choose_thing(a.you());
  changed(full, called(was, place) + (down ? " minimised" : " back from the bar"), was);
  if (!down) go_to(place);
  else if (had) go_to(arrangement().you());
}

/// All that stands in it, in one step.
void Terminal::minimise_window(int n) {
  const bool full = n < 100;
  Arrangement& a = _arranged[full].is;
  const Arrangement was = a;
  const std::string name = names_in(n) + " minimised";
  std::vector<int> in_it;
  for (const int place : a.places())
    if (window_of(place) == n) in_it.push_back(place);
  for (const int place : in_it) (void)a.minimise(place, true);
  changed(full, name, was), go_to(arrangement().you());
}

/// Over all of the window that it stands in, and back; one in a window of its own over all of its screen.
void Terminal::maximise(int place) {
  if (const int n = window_of(place)) return full_window(n);
  if (_alone == place) return void(_alone = 0);
  if (arrangement().has(place) && arrangement().count() > 1) go_to(place), _alone = place;
}

std::string Terminal::mark_of_number(std::size_t n) const {
  const std::string way = _keys.of("to-place");
  return way.empty() || n < 1 || n > 9 ? "" : way.substr(0, way.size() - 1) + std::to_string(n);
}

std::vector<OpenThing> Terminal::open_things() {
  std::vector<OpenThing> out;
  const int keys = window_with_keys();
  const auto counted = [this](int place, OpenThing& t) {
    const auto in = _in.find(place);
    if (in != _in.end() && t.count.empty()) t.count = in->second.view->page().count, t.loud = in->second.view->page().loud;
  };
  std::vector<int> windows;
  for (const bool full : {false, true})
    for (const int place : _arranged[full].is.places()) { // as they stand in the tree, whether up or down: so none changes its place in the bar
      if (_arranged[full].is.minimised(place)) {
        if (full != _full) continue;
        OpenThing t{.kind = meant_for(place) ? OpenThing::Kind::Window : OpenThing::Kind::Place, .id = "place " + std::to_string(place), .name = widget_named(_arranged[full].is.what(place))->name, .down = true};
        counted(place, t);
        t.forward = [this, place] { minimise(place, false); };
        out.push_back(std::move(t));
      } else if (const int n = window_of(place); n && std::ranges::find(windows, n) == windows.end()) {
        windows.push_back(n);
        OpenThing t{.kind = OpenThing::Kind::Window, .id = "place " + std::to_string(place), .name = names_in(n), .front = keys == n};
        counted(place, t);
        t.forward = [this, n] { go_to(first_in(n)); };
        t.put_down = [this, n] { minimise_window(n); };
        out.push_back(std::move(t));
      }
    }
  for (OpenThing& t : open_applications()) out.push_back(std::move(t));
  return out;
}

/// Its number is that of the place, whether it is up or down; what comes after the places is counted on.
std::string Terminal::mark_of(const OpenThing& t, std::size_t others) const {
  const std::vector<int> all = places_in_order();
  if (t.id.starts_with("place ")) {
    const auto is = std::ranges::find(all, std::atoi(t.id.c_str() + 6));
    return is == all.end() ? "" : mark_of_number(std::size_t(is - all.begin()) + 1);
  }
  return mark_of_number(all.size() + others + 1);
}

void Terminal::draw_titles() {
  const int you = arrangement().you();
  if (_you_signs_of != you) _you_signs_of = you, _you_title->signs().are(title_deeds(you));
  const std::vector<int> all = places_in_order();
  _you_title->show(mark_of_number(std::size_t(std::ranges::find(all, you) - all.begin()) + 1), _front < 0 ? "You" : _tabs[std::size_t(_front)].pane->name());
  _you_title->lit = at_place() == you && window_with_keys() == 0 && !_edit, _you_title->tab = _front >= 0;
  _you_title->buttons = arrangement().buttons, _you_title->away = _edit.has_value();
  for (auto& [_, in] : _in) in.view->grasped = _edit && in.window == 0;
}

void Terminal::draw_bar() {
  const std::vector<OpenThing> all = open_things();
  const auto front = std::ranges::find_if(all, &OpenThing::front);
  _in_front.is(front == all.end() ? "" : front->id, std::chrono::steady_clock::now());
  if (_grasp->in() && _grasp->in()->held()) return; // what was pressed is there still when it is let go
  const std::string key = _keys.of("edit");
  std::string is = std::format("{} {} {} {} {}", _larger, look().n, width(), _full, key);
  std::vector<std::string> marks;
  std::size_t others = 0;
  for (const OpenThing& t : all) {
    marks.push_back(mark_of(t, t.id.starts_with("place ") ? 0 : others++));
    is += std::format("\x01{}{}{}{}{}{}\x02{}\x02{}", t.id, int(t.kind), t.down, t.front, t.loud, marks.back(), t.name, t.count);
  }
  if (is == _desk_bar_is) return;
  _desk_bar_is = is, _desk_bar->clear();
  const double between = std::round(6 * _larger);
  _desk_bar->spacing(between).padding({0, std::round(6 * _larger), 0, 0});
  const double plus = _full ? std::round(theme.text_size * 2.4) + between : 0;
  for (std::size_t i = 0; i < all.size(); ++i) _desk_bar->add<BarItem>(all[i], marks[i], [this, id = all[i].id] { return _in_front.was(id, std::chrono::steady_clock::now()); }).max_width(std::max(60.0, (width() - 28 - plus - between * double(all.size() - 1)) / double(all.size())));
  if (!_full) return; // the strip has no room to spare
  _desk_bar->add<Space>().width(fill());
  _desk_bar->add<BarPlus>(key.empty() ? "" : ": " + key, [this] { return _edit.has_value(); }).on_click([this] { toggle_edit(); });
}

/// Alt with a number past the places: what stands in the bar after them.
bool Terminal::number_in_bar(std::size_t n) {
  std::size_t others = places_in_order().size();
  for (const OpenThing& t : open_things())
    if (!t.id.starts_with("place ") && ++others == n) return press(t, t.front), true;
  return false;
}

} // namespace terminal
