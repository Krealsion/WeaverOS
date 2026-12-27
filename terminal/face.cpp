// The terminal's places: how the window is split, what stands in each, and what a key or a click does there. How a page is
// drawn is in place_view.cpp, where its rows come from in outbox.cpp and in the session's answers.

#include "line_words.hpp"
#include "otherwise.hpp"
#include "steps.hpp"
#include "themes.hpp"
#include "terminal.hpp"

#include <small.hpp>

#include <zengine/assets.hpp>
#include <zengine/font.hpp>

#include <algorithm>
#include <ctime>
#include <format>
#include <fstream>
#include <iterator>

namespace terminal {

using namespace zen;
namespace fs = std::filesystem;
using zen::detail::path_of;
using zen::detail::utf8;
using Clock = std::chrono::steady_clock;
using Tone = PageRow::Tone;

namespace {
constexpr auto take_back_for = std::chrono::seconds(6); ///< an answer that one letter gave goes only then
constexpr auto unread = std::chrono::milliseconds(400); ///< for so long after a row came under a key, that key is not for it
constexpr const char* about_file[] = {
    "How the strip is split. What you do with keys or the mouse is written here, and what you write here counts as soon as you save.",
    "How the whole screen is split. What you do with keys or the mouse is written here, and what you write here counts as soon as you save."};

constexpr auto goes_on = std::chrono::milliseconds(500); ///< a letter that comes so soon after another is of a sentence
constexpr auto and_words = std::chrono::milliseconds(250); ///< but for `i`: somebody may answer, and go on in their own words at once
constexpr auto alone = std::chrono::milliseconds(350);   ///< and one that does much waits so long whether one follows
constexpr const char* earlier = "\x01" "earlier"; ///< the row of Decisions that has all that is over
constexpr const char* the_rest = "\x01the rest"; ///< of the agents: the row that opens and shuts the others
constexpr const char* an_app = "app:";           ///< and a row of Status that is an application, by its name

std::string text(const loom::Value& v, const char* field) {
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::Text) ? c->as_text() : std::string{};
}
bool yes(const loom::Value& v, const char* field) {
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::Bool) && c->as_bool();
}
std::int64_t whole(const loom::Value& v, const char* field) {
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::Int) ? c->as_int() : 0;
}
const loom::Cell::Array& list(const loom::Value& v, const char* field) {
  static const loom::Cell::Array none;
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::List) ? c->as_list() : none;
}
std::string whole_file(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  return in ? std::string(std::istreambuf_iterator<char>(in), {}) : std::string{};
}
/// Of an application that takes each newer build: that it is watched, or since when one is made of what was saved last, as
/// `make --watch` writes it down beside its library.
std::string watched(const std::string& library) {
  const auto said = Kept::from_text(whole_file(path_of(library + ".watched")));
  const Kept* const since = said ? said->find("builds") : nullptr;
  return since && since->as_text() && !since->as_text()->empty() ? ", building since " + harmless(*since->as_text()) : ", watched";
}
std::int64_t now_is() { return std::int64_t(std::time(nullptr)); }
std::string when(const std::string& how, std::int64_t moment) { return how == "none" ? "" : how == "clock" ? clock(moment, now_is()) : ago(moment, now_is()); }
} // namespace

// ---- the arrangements, one for the strip and one for the whole screen, each a file ----

/// `face`: what there is; `face reading`: that one. It is written into the file, where it can be made one's own.
void Terminal::face(const std::string& name) {
  if (name.empty()) {
    std::string out = _full ? "The whole screen can stand so:\n" : "Over the whole screen (" + _keys.of("full") + ") it can stand so:\n";
    for (const Face& f : faces()) out += std::format("  `face {}`{} {}\n", f.name, std::string(9 - std::min<std::size_t>(9, std::string_view(f.name).size()), ' '), f.says);
    return say(Said::By::Terminal, "", out + "Or as you make it: `keys` says how a place is split, sized and closed. It is kept in " + utf8(arrangement_file(true)));
  }
  const auto& all = faces();
  const auto is = std::ranges::find_if(all, [&](const Face& f) { return small(name) == f.name; });
  if (is == all.end()) return say(Said::By::Trouble, "", "There is none called that. `face` lists them.");
  const bool buttons = _arranged[true].is.buttons;
  if (!_full) toggle_full(), turn_full(true); // what follows is for its places
  Arrangement& a = arrangement();
  const Arrangement was = a;
  a = Arrangement::from_text(is->rows, "", nullptr), a.count_from(of_full), a.buttons = buttons, a.edges = was.edges, _alone = 0; // each of these is for one window
  while (!_in.empty()) _in.begin()->second.view->remove(), _in.erase(_in.begin()); // the numbers begin anew
  changed("`face " + std::string(is->name) + "`", was), go_to(a.you());
}

fs::path Terminal::arrangement_file(bool full) const { return Place::here().own() / "faces" / (full ? "full.txt" : "strip.txt"); }

bool Terminal::somebody_writes() {
  std::error_code none;
  const fs::path guests = Place::here().home / "guests.json";
  const auto t = fs::last_write_time(guests, none);
  if (const auto stamp = none ? fs::file_time_type{} : t; std::exchange(_guests_stamp, stamp) != stamp) _has_agents = !agents().empty();
  return _has_agents || !_options.words("outbox").empty();
}

void Terminal::read_arrangements(bool first) {
  for (const bool full : {false, true}) {
    const fs::path file = arrangement_file(full);
    std::error_code none;
    const auto t = fs::last_write_time(file, none);
    const auto stamp = none ? fs::file_time_type{} : t;
    Arranged& it = _arranged[full];
    const bool usual = full && none, writes = usual && somebody_writes();
    if (!first && ((stamp == it.stamp && !(usual && writes && !it.for_agents)) || _drag)) continue; // what a hand holds is not taken out of it
    const bool come = !first && stamp == it.stamp; // the first agent, and nobody has arranged anything yet
    it.for_agents = writes;
    it.stamp = stamp;
    std::vector<std::string> troubles;
    const std::string name = "faces/" + utf8(file.filename());
    const Arrangement was = it.is;
    it.windows.clear();
    it.is = none ? (full ? Arrangement::usual(writes) : Arrangement()) : Arrangement::from_text(take_windows(whole_file(file), name, &it.windows, &troubles), name, &troubles);
    if (full) it.is.count_from(of_full);
    for (const std::string& each : troubles) say(Said::By::Trouble, "faces", each);
    if (come) say(Said::By::Terminal, "", "Letters, Decisions and Agents stand beside your line now, over the whole screen (" + _keys.of("full") + "), as somebody can write to you. `face plain` is as it was.");
    if (!first) it.steps.did(come ? "the places for what an agent writes" : "what you wrote in " + name, was, it.is);
    _windows_old = true;
    if (full == _full) set_up_places();
  }
}

void Terminal::read_answers() {
  std::ifstream in(Place::here().own() / "answers.jsonl", std::ios::binary);
  std::deque<std::string> rows;
  for (std::string row; std::getline(in, row);)
    if (rows.push_back(std::move(row)); rows.size() > 300) rows.pop_front();
  for (const std::string& row : rows)
    if (const auto all = Kept::from_text(row); all && all->map()) {
      const auto text_of = [&](const char* name) { const Kept* v = all->find(name); return v && v->as_text() ? *v->as_text() : std::string{}; };
      if (text_of("instead") == "yes") std::erase_if(_sent, [&](const Sent& s) { return s.question == text_of("question") && !s.says; });
      _sent.push_back({text_of("question"), text_of("answer"), text_of("kind") == "says", text_of("at"), text_of("asked"), text_of("since"), text_of("back") == "yes", text_of("letter") != "no", text_of("to"), text_of("had").empty() ? -1 : std::atoi(text_of("had").c_str()), text_of("over")});
    }
  if (const auto seen = Kept::from_text(whole_file(Place::here().own() / "talks-seen.json")); seen && seen->map()) {
    _talks_known = true;
    for (const auto& [name, n] : *seen->map()) _talks_seen[name] = int(n.as_whole().value_or(0));
  }
}

void Terminal::keep_arrangement() { keep_arrangement(_full); }
void Terminal::keep_arrangement(bool full) {
  const fs::path file = arrangement_file(full);
  Arranged& it = _arranged[full];
  if (!write_text(file, it.is.to_text(about_file[full]) + windows_text(it.windows))) return say(Said::By::Trouble, "faces", utf8(file) + " could not be written, so this is so for now only");
  std::error_code none;
  it.stamp = fs::last_write_time(file, none);
}

/// A view for each place that has something of WeaverOS's own in it. Those that stay keep what was chosen in them.
void Terminal::set_up_places() {
  // Where a place is to be seen: in a window of its own, whichever arrangement the first one shows; there; or nowhere now.
  const auto where = [&](int place) {
    const bool full = !_arranged[0].is.has(place);
    if (!_arranged[full].is.has(place) || _arranged[full].is.what(place) == "you") return -1;
    const int n = window_of(place);
    return n ? n : full == _full ? 0 : -1;
  };
  std::map<int, InPlace> were; // what was chosen in one goes with it into another window
  for (auto it = _in.begin(); it != _in.end();)
    if (it->first == over_all || where(it->first) == it->second.window) ++it; // that one lies over whatever there is
    else {
      const bool had = it->second.view->has_keys() && it->second.window == 0;
      it->second.view->remove();
      if (where(it->first) >= 0) were[it->first] = std::move(it->second);
      else _closed_with[it->first] = {it->second.chosen, it->second.open}; // it may be had back, and one was in the middle of something
      it = _in.erase(it);
      if (had) _line->focus();
    }
  for (Arranged& each : _arranged) {
    each.is.elsewhere.clear();
    for (const int place : each.is.places()) {
      const int n = where(place);
      if (n > 0) each.is.elsewhere.insert(place);
      if (n < 0 || _in.contains(place)) continue;
      InPlace& in = _in[place];
      if (const auto was = were.find(place); was != were.end()) in = std::move(was->second);
      else if (const auto had = _closed_with.extract(place)) std::tie(in.chosen, in.open) = had.mapped();
      in.window = n;
      in.view = &(n ? _beside[n].places : _places)->add<PlaceView>();
      in.view->hands = n ? &_beside[n].hands : &_hands;
      in.view->wears = [this, place] { return look_of(place); };
      in.view->on_choose = [this, place](const std::string& id) { choose_row(place, id); };
      in.view->on_menu = [this, place](const std::string& id, Vector2 at) { row_menu(place, id, at); };
      in.view->on_clicked_in = [this] { _pages_old = true; };
      in.view->not_mine = [this](const Stroke& s) { return _keys.wants(s); };
      in.view->signs().are(title_deeds(place));
      if (n) in.view->focus(); // whoever goes to that window is in it
    }
  }
  _pages_old = true;
  live_places_changed();
}

int Terminal::at_place() const {
  const int n = window_with_keys();
  for (const auto& [place, in] : _in)
    if (in.window == n && in.view->has_keys()) return place;
  for (const auto& [place, in] : _in)
    if (n && in.window == n) return place;
  return arrangement().you();
}
bool Terminal::letters_in_sight() const {
  return !is_away() || std::ranges::any_of(_in, [this](const auto& each) { return each.first != over_all && each.second.window && !each.second.settings && holds(each.first).what(each.first) == "letters" && in_sight(each.second); });
}
void Terminal::fetch() {
  if (is_away()) (void)_panel->show(), _panel->raise();
}
void Terminal::go_to(int place) {
  if (place != over_all && holds(place).minimised(place)) return minimise(place, false); // and then it has the keys
  if (_alone && _alone != place) _alone = 0; // one that has the keys is in sight
  const auto at = _in.find(place);
  if (at != _in.end() && at->second.away) _alone = place; // also where the window has no room for it
  if (at != _in.end()) at->second.view->focus();
  else if (_front < 0) _line->focus();
  else // a program has the keys, once nothing of ours has
    for (const auto& [_, in] : _in)
      if (in.window == 0 && in.view->has_keys()) _places->focus();
  if (const int n = at == _in.end() ? 0 : at->second.window; n != window_with_keys()) {
    if (at != _in.end() && !n) fetch();
    n ? _beside[n].window->raise() : _panel->raise();
  }
  _pages_old = true;
}
/// All that can be gone to by a number: those in the first window, and then those in each other.
std::vector<int> Terminal::places_in_order() const {
  std::vector<int> out;
  // By where they stand in the tree, and one that is minimised keeps its number.
  for (const int place : arrangement().places())
    if (window_of(place) == 0) out.push_back(place);
  for (const auto& [n, _] : _beside)
    for (const Arranged& in : _arranged)
      for (const int place : in.is.places())
        if (window_of(place) == n) out.push_back(place);
  return out;
}
bool Terminal::out_of_sight(int place) const { return place != over_all && holds(place).minimised(place); }
/// The arrangement as this window shows it.
Arrangement Terminal::seen_in(int n) const {
  if (n == 0) return arrangement();
  Arrangement out = _arranged[n < 100].is;
  out.elsewhere.clear();
  for (const int place : out.places())
    if (window_of(place) != n) out.elsewhere.insert(place);
  return out;
}

std::vector<std::pair<Component*, Rectangle>> Terminal::lay_places(const Rectangle& window) {
  Rectangle room = window;
  const double between = line_wide();
  const Arrangement::Least least = least_room();
  room = drawn_in(room);
  std::vector<std::pair<Component*, Rectangle>> out;
  _places->lines.clear(), _places->surfaces.clear(), _lines.clear(), _puts.clear(), _all_places = room;
  if (const auto help = _in.find(over_all); help != _in.end()) {
    // Over all of them: they are there still, and out of sight.
    const Rectangle away{room.x, room.bottom() + 5000, 10, 10};
    for (const auto& p : arrangement().boxes(room, between))
      if (arrangement().what(p.place) == "you") out.emplace_back(_you, away);
      else if (const auto at = _in.find(p.place); at != _in.end()) out.emplace_back(at->second.view, away);
    out.emplace_back(_you_title, away);
    for (auto& [place, in] : _in)
      if (in.window == 0 && out_of_sight(place)) out.emplace_back(in.view, away);
    out.emplace_back(help->second.view, room), _places->surfaces.push_back({room});
    return out;
  }
  if (!arrangement().has(_alone)) _alone = 0;
  _you->padding(arrangement().count() > 1 || _edit ? Sides{std::round(11 * _larger), std::round(8 * _larger)} : Sides{});
  if (!_alone) _lines = arrangement().lines(room, between, least);
  for (const Arrangement::Line& l : _lines)
    _places->lines.push_back(l.down ? Rectangle{l.gap.x, std::round(l.gap.center().y), l.gap.width, 1} : Rectangle{std::round(l.gap.center().x), l.gap.y, 1, l.gap.height});
  for (auto p : arrangement().boxes(room, between, least)) {
    if (!_alone ? !p.away : p.place == _alone) _puts.push_back({p.place, _alone ? room : p.box, p.folded && !_alone});
    if (_alone && p.place != _alone) p.box = {room.x, room.bottom() + 5000, 10, 10}; // it is there still, and out of sight
    else if (_alone) p.box = room;
    else if (p.away) p.box = {room.x, room.bottom() + 5000, std::max(200.0, room.width), 200};
    Rectangle b = p.box;
    const bool you = arrangement().what(p.place) == "you", in_tab = _front >= 0; // a program has a ground of its own, and is drawn under this
    if ((!_alone ? !p.away : p.place == _alone) && !(you && in_tab)) {
      // Alone in its window it is the window, under the row at the top, and has no edge that would take room.
      const bool all = arrangement().count() == 1 && !_edit;
      _places->surfaces.push_back({all ? Rectangle{0, b.y - 2, width(), height() - b.y + 2} : b, ground_of(p.place)});
    }
    if (you) {
      _you_all = b;
      // It has a title as the others have, unless it is all there is.
      const double title = arrangement().count() > 1 || _edit ? title_tall(theme.text_size, _grasp->row()) : 0;
      out.emplace_back(_you_title, title > 0 && !(_alone && _alone != p.place) ? Rectangle{b.x, b.y, b.width, title} : Rectangle{room.x, room.bottom() + 5000, 200, 20});
      b.y += title, b.height = std::max(1.0, b.height - title);
      _you_box = b, out.emplace_back(_you, b);
    }
    else if (const auto at = _in.find(p.place); at != _in.end()) at->second.view->fold(p.folded && !_alone), at->second.box = b, at->second.away = p.away && !_alone, out.emplace_back(at->second.view, b);
  }
  for (auto& [place, in] : _in) // minimised: all that was chosen or half written in it is there still
    if (in.window == 0 && out_of_sight(place)) in.view->fold(false), in.box = {room.x, room.bottom() + 5000, std::max(200.0, room.width), 200}, in.away = false, out.emplace_back(in.view, in.box);
  return out;
}

/// What the list of actions has for places. Whether one of them was meant.
bool Terminal::places_hear(const std::function<bool(const char*)>& wanted, const std::vector<Stroke>& strokes) {
  const int here = at_place(), window = window_with_keys();
  Arrangement& a = here == over_all ? arrangement() : holds(here);
  const auto split = [&](bool down) {
    const Arrangement was = a;
    const int made = a.split(here, down, "choose");
    if (made < 0) return say(Said::By::Terminal, "", std::format("There are {} places at most.", Arrangement::most));
    if (window) a.set(made, "window", a.option(here, "window")); // it stands in the same one
    changed(full_has(here), "a place " + std::string(down ? "below " : "beside ") + called(was, here), was), go_to(made);
  };
  if (here == over_all && (wanted("split-right") || wanted("split-down"))) return true; // there is nothing to split
  if (wanted("split-right")) return split(false), true;
  if (wanted("split-down")) return split(true), true;
  if (wanted("buttons")) return arrangement().buttons = !arrangement().buttons, keep_arrangement(), _pages_old = true;
  if (const auto in = _in.find(here); in != _in.end() && in->second.view->has_keys() && wanted("row-menu")) return row_menu(here, "", in->second.view->under_chosen()), true;
  if (here == over_all) return false;
  if (wanted("take-back")) return take_back(), true;
  if (wanted("do-again")) return do_again(), true;
  if (places_in_order().size() < 2) return false;
  if (wanted("own-window")) return own_window(here), true;
  if (wanted("settings")) return settings(here), true;
  if (wanted("minimise")) return minimise(here, true), true;
  if (wanted("alone")) return maximise(here), true;
  for (const auto& [go, line, way] : {std::tuple{"go-left", "line-left", Way::Left}, {"go-right", "line-right", Way::Right}, {"go-up", "line-up", Way::Up}, {"go-down", "line-down", Way::Down}}) {
    if (wanted(go)) {
      if (const int to = seen_in(window).beside(here, way); to >= 0) go_to(to);
      else if (const int other = window_beside(window, way); other >= 0) go_to(other ? first_in(other) : arrangement().you()); // where a window ends the next begins
      return true;
    }
    if (window && wanted(line)) {
      const Arrangement was = a;
      Arrangement seen = seen_in(window);
      const int which = seen.line_of(here, way);
      const auto lines = seen.lines(_beside[window].places->box(), lines_wide(window), {});
      const auto is = std::ranges::find(lines, which, &Arrangement::Line::id);
      const double by = std::round(_beside[window].window->theme.text_size / 2) * (way == Way::Right || way == Way::Down ? 1 : -1);
      if (is != lines.end() && seen.line_to(lines, which, is->at() + by)) seen.elsewhere = a.elsewhere, a = std::move(seen), changed(full_has(here), "the line between " + seen_in(window).between(which) + " moved", was, "line " + std::to_string(which));
      return true;
    }
    for (const Stroke& s : strokes) // held, it goes on
      if (!window && std::ranges::any_of(_keys.chords(line), [&](const Chord& c) { return c.is(s); })) return move_line(a.line_of(here, way), way, std::round(8 * _larger)), true;
  }
  if (wanted("close-place")) return close_place(here), true;
  // Alt+1 and on: by the number that stands at its title.
  if (const auto& chords = _keys.chords("to-place"); !chords.empty())
    for (const Stroke& s : strokes)
      if (!s.again && s.key >= Key::Num1 && s.key <= Key::Num9) {
        Chord c = chords.front();
        c.key = s.key;
        const auto all = places_in_order();
        if (const std::size_t n = std::size_t(int(s.key) - int(Key::Num1)); c.is(s) && n < all.size()) return window_of(all[n]) ? void() : fetch(), go_to(all[n]), true;
        else if (c.is(s) && number_in_bar(n + 1)) return true;
      }
  return false;
}

void Terminal::close_place(int place) {
  Arrangement& a = holds(place);
  if (a.what(place) == "you") return say(Said::By::Terminal, "", "This is where you type, and it stays. Another place is closed from there.");
  if (leave_live(place, [this, place] { close_place(place); })) return;
  const bool full = full_has(place);
  const std::string name = called(a, place) + (meant_for(place) ? " taken away" : " closed");
  const Arrangement was = a;
  if (!a.close(place)) return;
  changed(full, name, was), go_to(arrangement().you());
}

void Terminal::choose_row(int place, const std::string& id) {
  InPlace& in = _in[place];
  if (place != over_all && holds(place).what(place) == "live" && !in.settings && (live_value(id) || !_live.only.empty())) return live_clicked(place, id);
  if (id.starts_with("alert:")) return show_alert(std::atoll(id.c_str() + 6));
  if (id == earlier) in.unfolded = !in.unfolded;
  if (!_by_letter) _shown.clicked = Clock::now(), _shown.clicked_at = in.view->mouse_at(); // for what may come up under it
  in.chosen = id;
  go_to(place), open_row(place, id);
}
/// The one thing that a row is for, whichever it is and wherever the keys were: a click does it, and Enter. By the arrows one only
/// chooses. It is never anything that cannot be taken back, and nothing that somebody else would hear of.
void Terminal::open_row(int place, const std::string& id) {
  InPlace& in = _in[place];
  _pages_old = true;
  if (place == over_all || in.settings) return;
  const std::string what = holds(place).what(place);
  if (what == "letters") open_letter(std::atoll(id.c_str()));
  else if (what == "agents" && id == the_rest) in.open = in.open == id ? "" : id;
  else if (what == "agents" && _outbox.workers.empty()) show_it({.what = ToShow::What::Letters, .name = id}); // of the others the row itself says it, once it is chosen
  else if (what == "status" && id.starts_with(an_app)) bring_app(id.substr(std::string_view(an_app).size()));
}

namespace {
/// So much of a row's words as a menu has room for, without the signs that they are dressed by.
std::string begins_with(const std::string& s) {
  std::string first = s.substr(0, s.find('\n'));
  for (const char* sign : {"**", "`"})
    for (std::size_t at = 0; (at = first.find(sign, at)) != std::string::npos;) first.erase(at, std::string_view(sign).size());
  std::size_t at = 0, letters = 0;
  while (at < first.size() && letters < 32) at += std::size_t(1), letters += at == first.size() || (std::uint8_t(first[at]) & 0xc0) != 0x80;
  while (at < first.size() && (std::uint8_t(first[at]) & 0xc0) == 0x80) ++at;
  return first.substr(0, at) + (at < first.size() || s.contains('\n') ? "\xe2\x80\xa6" : "");
}
} // namespace

/// All that a row can do, and then what its place can, each with the key that does the same. Without an id it is the row that is chosen.
void Terminal::row_menu(int place, const std::string& id, Vector2 at) {
  InPlace& in = _in[place];
  if (!id.empty()) in.chosen = id;
  go_to(place);
  const Page page = page_of(place); // as it is with the keys in it, and with that row chosen
  const auto opened = Clock::now();
  std::vector<MenuRow> rows;
  bool line = false;
  const auto add = [&](const std::vector<Deed>& deeds) {
    for (const Deed& d : deeds)
      if (d.act) rows.push_back({.words = d.name, .act = [this, place, opened, act = d.act] {
        if (_in.contains(place)) go_to(place);
        if (Clock::now() - opened > unread) act(), _pages_old = true; // an Enter or a click that came with it was not meant for what stands here
      }, .strong = false, .enabled = true, .line_before = std::exchange(line, false), .key = d.mark});
  };
  for (const PageRow& r : page.rows)
    if (!r.id.empty() && r.id == in.chosen) {
      const std::string name = r.name + (r.name.empty() || r.words.empty() ? "" : " ") + begins_with(r.words);
      if (!name.empty()) rows.push_back({.words = name, .strong = true});
      line = true, add(r.deeds);
      for (const PageRow& t : r.talk) add(t.deeds);
    }
  // What follows is about the place, and "Close it" closes that and not the row: so it says of what it is.
  if (std::ranges::any_of(page.deeds, [](const Deed& d) { return bool(d.act); })) {
    const std::string name = place == over_all ? over_name() : widget_named(holds(place).what(place))->name;
    rows.push_back({.words = name, .strong = true, .line_before = !rows.empty()}), line = true, add(page.deeds);
  }
  if (rows.empty()) return;
  _keys_were = place, in.view->open_menu(std::move(rows), at);
  _menu_was = true; // a key opened it, at the end of its step: what comes in the next is the menu's already
}

/// In Decisions a letter does something, and it is where one is asked: so somebody types a sentence there that was meant for a
/// line. A letter answers at once all the same. When others follow right after it, they are keys for as long as each has
/// something to do just then (`key`), as `u` has after an answer; with the first that has nothing it was a sentence. Then all
/// that its letters did is taken back, and it stands on the line for one's own words, where one more Enter is wanted than usual.
bool Terminal::a_sentence(int place, const Stroke& s, bool key) {
  InPlace::Typed& typed = _in[place].typed;
  if (Clock::now() - typed.at > (small(s.typed) == "i" && typed.keys ? and_words : goes_on)) typed = {};
  const bool number = s.typed.size() == 1 && s.typed[0] >= '0' && s.typed[0] <= '9';
  if (number && typed.keys) return typed = {}, false; // of the next row, also right after an answer
  typed.text += s.typed, typed.at = Clock::now();
  const bool same = std::ranges::all_of(typed.text, [&](char c) { return c == typed.text[0]; }); // one key, pressed again
  typed.keys = typed.keys && (key || (same && typed.text.size() > 1));
  if (typed.keys || same) return false;
  for (auto back = typed.back.rbegin(); back != typed.back.rend(); ++back) (*back)();
  typed.back.clear(), typed.later.clear(), _pages_old = true;
  const OwnLine& line = _in[place].view->page().own;
  if (line.to.empty()) return true; // there is nothing that it could be said to
  Own& own = _own[line.to];
  _in[place].view->put(own.text + (own.text.empty() || own.text.ends_with(' ') ? "" : " ") + std::exchange(typed, {}).text);
  if (line.changed) line.changed();
  own.caught = true;
  return true;
}

/// The keys of a place that has them: its rows are gone through, and each thing that can be done has its letter.
void Terminal::place_hears(int place, const std::vector<Stroke>& came) {
  InPlace& in = _in[place];
  std::vector<Stroke> strokes = std::exchange(in.next, {});
  strokes.insert(strokes.end(), came.begin(), came.end());
  const Page& page = in.view->page();
  if (in.view->writing()) { // all but these is the line's, and Enter too
    in.typed = {};
    for (const Stroke& s : strokes)
      if (s.key == Key::Escape && !s.ctrl && !s.alt) return _live.writes.clear(), go_to(place);
    return;
  }
  const bool live = place != over_all && holds(place).what(place) == "live" && !in.settings;
  const bool talks = holds(place).what(place) == "decisions" && !in.settings;
  std::vector<std::string> ids;
  for (const PageRow& r : page.rows)
    if (!r.id.empty()) ids.push_back(r.id);
  if (!talks) in.typed = {};
  else if (!in.typed.later.empty() && strokes.empty() && Clock::now() - in.typed.at > alone) {
    const auto is = std::ranges::find(page.deeds, std::exchange(in.typed, {}).later, &Deed::mark);
    if (is == page.deeds.end() || !is->act) return;
    const auto act = is->act;
    return act(), void(_pages_old = true);
  }
  for (const Stroke& s : strokes) {
    if (s.ctrl || s.alt) continue;
    if (live && live_hears(place, s)) {
      if (in.view->writing()) return in.view->write({strokes.begin() + (&s - strokes.data()) + 1, strokes.end()});
      continue;
    }
    if (live && (s.key == Key::Escape || s.key == Key::Backspace) && !s.again && _live.leaving >= 0) {
      _live.leaving = -1, _pages_old = true;
      continue;
    }
    if ((s.key == Key::Up || s.key == Key::Down) && !ids.empty()) {
      const auto at = std::ranges::find(ids, in.chosen);
      const std::ptrdiff_t now = at == ids.end() ? -1 : at - ids.begin();
      in.chosen = ids[std::size_t(std::clamp<std::ptrdiff_t>(now + (s.key == Key::Up ? -1 : 1), 0, std::ptrdiff_t(ids.size()) - 1))], in.open.clear();
      _pages_old = true;
    }
    if (in.view->leaf(s) || s.again) continue;
    if (s.key == Key::Escape || s.key == Key::Backspace) { // both are one step back, and Backspace never leaves the place
      _pages_old = true;
      if (in.settings) in.settings = false;
      else if (talks && !in.changing.empty()) in.kept = std::exchange(in.changing, "");
      else if (!in.open.empty() && !talks) in.open.clear();
      else if (s.key == Key::Escape && !is_away()) { // what was typed after it in this same step is typed there
        const std::vector<Stroke> rest(strokes.begin() + (&s - strokes.data()) + 1, strokes.end());
        go_to(arrangement().you());
        return _front < 0 ? _line->take(rest) : void();
      }
      continue;
    }
    if ((s.key == Key::Enter || s.key == Key::PadEnter) && talks) {
      return in.chosen == earlier ? choose_row(place, earlier) : in.view->write({strokes.begin() + (&s - strokes.data()) + 1, strokes.end()}), void(_pages_old = true);
    }
    if ((s.key == Key::Enter || s.key == Key::PadEnter) && !in.chosen.empty()) return in.next.assign(strokes.begin() + (&s - strokes.data()) + 1, strokes.end()), open_row(place, std::string(in.chosen));
    const auto has = [&](const PageRow& r) { return std::ranges::contains(r.deeds, small(s.typed), &Deed::mark); };
    if (talks && !s.typed.empty() && a_sentence(place, s, std::ranges::any_of(page.rows, [&](const PageRow& r) { return r.id == in.chosen && (has(r) || std::ranges::any_of(r.talk, has)); }))) {
      if (!page.own.to.empty()) return in.view->write({strokes.begin() + (&s - strokes.data()) + 1, strokes.end()});
      continue;
    }
    if (s.typed.size() != 1) continue;
    if (s.typed == "/" && !in.settings && holds(place).what(place) == "letters") return find_letters({strokes.begin() + (&s - strokes.data()) + 1, strokes.end()});
    in.next.assign(strokes.begin() + (&s - strokes.data()) + 1, strokes.end()); // one letter does one thing, in each step: what comes of it may be another place
    // What came under the finger just now was not meant: the key was on its way before it stood there.
    // But what was just answered can be taken back at once.
    const std::string mark = small(s.typed);
    // Nor is `i` ever lost: the letters after it would each do something else.
    if (talks && s.typed == "I") return; // nobody holds Shift for a key: so a sentence begins
    if (mark == "i" && !page.own.to.empty()) return in.view->write(std::exchange(in.next, {})), void(_pages_old = true);
    if (Clock::now() - in.changed < unread && mark != "u") return;
    if (Clock::now() - in.asked < unread && mark >= "a" && mark <= "h") return;
    const bool just_answered = Clock::now() - in.answered < unread && mark != "u";
    for (const PageRow& r : page.rows)
      if (!r.mark.empty() && r.mark == mark) return choose_row(place, r.id), void(_pages_old = true);
    const auto among = [&](const std::vector<Deed>& deeds) {
      const auto is = std::ranges::find(deeds, mark, &Deed::mark);
      if (is == deeds.end() || !is->act) return false;
      const auto act = is->act; // the page may be another once it is done
      if (!talks) return act(), _pages_old = true;
      const std::vector<Given> given = _given;
      const auto was = std::tuple{in.changing, in.kept, in.open};
      act();
      in.typed.back.push_back([this, place, given, was] {
        const auto in_it = [](const std::vector<Given>& all, const Given& g) { return std::ranges::any_of(all, [&](const Given& each) { return each.q.id == g.q.id && each.words == g.words && each.until == g.until; }); };
        std::erase_if(_given, [&](const Given& g) { return !in_it(given, g); });
        for (const Given& g : given) { // what was taken back by it is said again, but for what has gone meanwhile
          if (in_it(_given, g) || g.until <= Clock::now() || std::ranges::any_of(_sent, [&](const Sent& s) { return s.question == g.q.id && s.words == g.words; })) continue;
          if (!g.own.empty()) _own[g.talk] = {};
          _given.push_back(g);
        }
        std::tie(_in[place].changing, _in[place].kept, _in[place].open) = was;
      });
      return _pages_old = true;
    };
    for (const PageRow& r : page.rows) {
      if ((!r.id.empty() && r.id != in.chosen) || just_answered) continue;
      for (const PageRow& t : r.talk)
        if (among(t.deeds)) return;
      if (among(r.deeds)) return;
    }
    if (talks) in.typed.later = std::ranges::contains(page.deeds, mark, &Deed::mark) ? mark : "";
    else (void)among(page.deeds);
    return; // one letter does one thing, whatever came with it
  }
}

void Terminal::toggle_full() {
  leave_edit();
  if (to_be_full() && !std::exchange(_strip_said, true))
    say(Said::By::Terminal, "", "This is the strip: your line, over whatever else is on the screen. " + _keys.of("full") + ", or Full screen at its top right, has all your places back as they stood.");
  _turns = Turns{!to_be_full(), {width(), height()}};
  _panel->opens(opening()), window_ways.on_top = on_top();
}
void Terminal::turn_full(bool full) {
  _turns.reset();
  if (std::exchange(_full, full) != full) set_up_places(), go_to(arrangement().you());
}

/// In the strip only the way to the whole screen stands there, unless it has buttons.
/// One row, whatever stands in it: were it two when a place has the keys and its name stands there, all below would move under the
/// mouse, and a click would end on something else than it began on.
void Terminal::draw_head() {
  const bool in_tab = _front >= 0 && at_place() == arrangement().you(), buttons = arrangement().buttons;
  std::vector<std::pair<std::string, Deed>> deeds;
  const auto add = [&](const char* id, std::string name, std::function<void()> act) {
    if (const std::string key = _keys.of(id, in_tab); !key.empty() || buttons) deeds.push_back({id, {key, std::move(name), std::move(act)}});
  };
  if (_full || buttons) {
    add("otherwise", action_named("otherwise")->name, [this] { ask_otherwise(); });
    add("buttons", buttons ? "Rows" : "Buttons", [this] { arrangement().buttons = !arrangement().buttons, keep_arrangement(), _pages_old = true; });
    add("help", action_named("help")->name, [this] { toggle_help(); });
    add("edit", _edit ? "Done" : action_named("edit")->name, [this] { toggle_edit(); });
    if (buttons && !_edit) add("split-right", action_named("split-right")->name, [this] {
        const Arrangement was = arrangement();
        const int beside = at_place();
        if (const int made = arrangement().split(beside, false, "choose"); made >= 0) changed("a place beside " + called(was, beside), was), go_to(made);
      });
  }
  add("full", _full ? "Strip" : "Full screen", [this] { toggle_full(); });
  // How many letters have room, of which all are as wide; and first who has the keys, in the longest words there are for it.
  const auto letters = [](const std::string& s) { return double(std::ranges::count_if(s, [](char c) { return (std::uint8_t(c) & 0xC0) != 0x80; })); };
  double room = (width() - 28 - head_between * double(_head->count() - 1)) / _grasp->letter(), who = 0;
  for (const WidgetKind& k : widget_kinds()) who = std::max(who, letters("YOU, in " + std::string(k.name)));
  room -= who;
  for (const char* other : {"newer", "waiting", "tabs", "under way", "notice", "alert"})
    if (const std::string is = root.find(other)->words(); !is.empty()) room -= letters(is) + 2;
  const auto wide = [&] {
    double all = 0;
    for (const auto& [_, d] : deeds) all += letters(d.mark) + 2 + letters(d.name) + (buttons ? 5 : 2);
    return all;
  };
  _standing_fits = wide() + letters(standing()) + 2 <= room;
  for (const char* least : {"split-right", "otherwise", "edit", "help"})
    if (wide() > room) std::erase_if(deeds, [&](const auto& each) { return each.first == least; });
  std::string is = std::string(buttons ? "b" : "r") + std::format("{}", _larger);
  for (const auto& [id, d] : deeds) is += "\x01" + id + d.mark + d.name;
  if (is == _bar_is) return;
  _bar_is = is, _bar->clear();
  if (deeds.empty()) return;
  _bar->spacing((buttons ? 8 : 18) * _larger);
  std::vector<Deed> all;
  for (auto& [_, d] : deeds) all.push_back(std::move(d));
  add_deeds(*_bar, all, buttons, [] { return true; }, [this] { go_to(at_place()); });
}

// ---- what somebody would have otherwise ----

void Terminal::ask_otherwise() {
  std::int64_t x = 0, y = 0;
  _panel->where(&x, &y);
  const auto screens = _panel->screens();
  const auto on = std::ranges::find_if(screens, [&](const Rectangle& r) { return r.contains({double(x), double(y)}); });
  const int at = at_place(), window = window_with_keys();
  AsItWas was;
  was.look = arrangement().buttons ? "with buttons" : "in rows";
  was.window = std::format("{}, {:.0f} by {:.0f}", _full ? "over the whole screen" : "as a strip", width(), height()) + (screens.size() > 1 && on != screens.end() ? std::format(", on screen {}", on - screens.begin() + 1) : "");
  was.where = at != arrangement().you() ? (at == over_all ? over_name() : widget_named(holds(at).what(at))->name) : _front >= 0 ? "the program " + _tabs[std::size_t(_front)].pane->name() : "your line";
  if (window) was.window = std::format("in a window of its own, {:.0f} by {:.0f}", _beside[window].box.width, _beside[window].box.height), was.picture = _beside[window].window->picture(), fetch(), _panel->raise(), _asked_at = at; // the card is in the first
  else if (!Place::unseen) was.picture = _panel->picture();
  card = "What would you have otherwise?";
  Otherwise& asks = push<Otherwise>();
  asks.was = was, asks.done = [this, was](const std::string& words) { keep_otherwise(was, words); };
}

void Terminal::keep_otherwise(const AsItWas& was, const std::string& words) {
  const fs::path folder = Place::here().own() / "otherwise", rows = folder / "otherwise.jsonl";
  std::error_code none;
  fs::create_directories(folder, none);
  std::string at = living::local_time(), name = at;
  std::erase_if(name, [](char c) { return c == '-' || c == ':'; });
  std::ranges::replace(name, ' ', '-');
  const fs::path picture = folder / (name + ".png");
  const bool has = !was.picture.empty() && write_whole(picture, was.picture);
  const std::string row = row_of_words({{"at", at}, {"words", words}, {"look", was.look}, {"window", was.window}, {"where", was.where}, {"picture", has ? utf8(picture) : ""}, {"version", WEAVEROS_VERSION}});
  std::ofstream out(rows, std::ios::binary | std::ios::app);
  if (!(out << row << "\n").flush()) return say(Said::By::Trouble, "", "It could not be kept: " + utf8(rows) + " cannot be written. You wrote: " + words);
  // A letter besides, so that it is heard and not only kept.
  const auto shape = _link && _stood.connected && !_settings.prose_to.empty() ? _link->shape("living.mail.Post", 1) : nullptr;
  if (shape) {
    loom::Value v(shape);
    v.set("to", loom::Cell::text(_settings.prose_to)).set("about", loom::Cell::text("otherwise"));
    v.set("text", loom::Cell::text(words + "\n(" + was.look + ", " + was.window + ", in " + was.where + (has ? "; " + utf8(picture) : "") + ")")).set("tag", loom::Cell::integer(0));
    _asked[_link->ask({"living.mail"}, v)] = {"otherwise", nullptr, Asked::Why::Otherwise, {_settings.prose_to}};
  }
  keep_own("would have otherwise: " + words);
  say(Said::By::Terminal, "", "Kept in " + utf8(rows) + (has ? ", with a picture of this window as it was" : "") + ". " + (shape ? _settings.prose_to + " gets it as a letter." : "Nobody is told of it now."));
}

// ---- at rest ----

void Terminal::look_at_rest(Clock::time_point now) {
  (void)input.typed(); // words are wanted always, and asked for here, as the line does not while it sleeps
  if (!input.happened().empty() || input.mouse_moved() != Vector2{} || _stirred == Clock::time_point{}) _stirred = now;
  if (input.mouse_moved() != Vector2{} || input.held(Mouse::Left)) _mouse_stirred = now;
  // The answer about what a running application keeps waits until that is another, and wakes the window then.
  const bool awaits = std::ranges::any_of(_asked, [](const auto& each) { return each.second.why != Asked::Why::Live && each.second.why != Asked::Why::TourLive; });
  const bool busy = _updates < 3 || (_help && _help->room.talk && (!_help->room.made || _help->room.runs())) || !card.empty() || _next || _before || _closing || !_todo.empty() || !_errands.empty() || !_given.empty() || _letters_since || !_notice.empty() || awaits ||
                    std::ranges::any_of(_tabs, [](const Tab& t) { return !t.shown || t.lines.has_value(); });
  const bool still = !busy && now - _stirred > std::chrono::seconds(3);
  rests = _line->asleep = still;
  const int keys = window_with_keys();
  _line->elsewhere = keys != 0;
  for (const auto& [_, in] : _in) {
    in.view->sleeps(still);
    if (in.view->elsewhere(in.window != keys) && in.window) _beside[in.window].window->stirs();
  }
  if (!_beat) {
    _beat = std::make_unique<Beat>();
    _beat->thread = std::jthread([beat = _beat.get(), wake = waker(), away = &_away](std::stop_token over) {
      std::unique_lock lock(beat->m);
      for (int n = 1; !beat->over.wait_for(lock, over, beat->files.empty() ? std::chrono::milliseconds(3000) : std::chrono::milliseconds(500), [&] { return over.stop_requested(); }); ++n) {
        if (beat->files.empty() || n % 6 == 0) lock.unlock(), away->look(), lock.lock();
        if (!beat->beats) continue;
        if (beat->files.empty() || n % 6 == 0) {
          wake.wake();
          continue;
        }
        const auto files = beat->files;
        const std::string was = beat->stamps;
        lock.unlock();
        if (Themes::stamps_of(files) != was) wake.wake();
        lock.lock();
      }
    });
    watch_theme();
  }
  _beat->beats = still;
}

// ---- where the rows come from ----

void Terminal::look_at_places(double dt) {
  const Arrangement& a = arrangement();
  _sources += dt, _paged += dt;
  if (auto read = _watch.take()) _outbox = std::move(*read), _pages_old = true;
  if (_in.empty()) return send_answers(false);
  look_at_live(dt);
  const auto shown = [&](const char* what) { return std::ranges::any_of(_in, [&](const auto& each) { return each.first != over_all && holds(each.first).what(each.first) == what; }); };
  if (_sources > 1) {
    _sources = 0;
    _watch.look_in(_options.words("outbox"));
    // What the session knows, asked for only where it is to be seen.
    if (_link && _stood.connected) {
      const auto ask = [&](const char* role, const char* name, std::uint32_t version, Asked::Why why, std::uint64_t& under_way, int every, int& since, auto fill) {
        if (under_way || ++since < every) return;
        const auto shape = _link->shape(name, version);
        if (!shape) return;
        loom::Value v(shape);
        fill(v);
        since = 0, _asked[under_way = _link->ask({role}, v)] = {"", nullptr, why, {}};
      };
      if (shown("status") || (shown("live") && _live.of.empty())) ask("living.desk", "living.AskStatus", 1, Asked::Why::Status, _status_ask, 3, _status_since, [](loom::Value&) {});
      if (shown("status")) ask("living.desk", "living.LookLive", 1, Asked::Why::LiveAll, _live_all_ask, 3, _live_all_since, [](loom::Value& v) { v.set("name", loom::Cell::text("")).set("seen", loom::Cell::text("")); });
      if (shown("agents") || shown("status")) ask("living.desk", "living.Who", 1, Asked::Why::People, _people_ask, 4, _people_since, [](loom::Value& v) { v.set("name", loom::Cell::text("")); });
      if (shown("letters")) ask("living.mail", "living.mail.Take", 1, Asked::Why::Mail, _mail_ask, 3, _mail_since, [&](loom::Value& v) {
          v.set("since", loom::Cell::integer(_mail_next)).set("about", loom::Cell::text("")).set("tag", loom::Cell::integer(0));
        });
    }
  }
  send_answers(false);
  if (const auto help = _in.find(over_all); help != _in.end() && !_shown.open && _help->pointed != help->second.view->pointed()) _help->pointed = help->second.view->pointed(), _pages_old = true;
  if (!_pages_old && _paged < 1) return; // the times beside things go on by themselves
  if (std::ranges::any_of(_in, [](const auto& each) { return each.second.view->pressed(); })) return void(_pages_old = true); // once it is let go
  _pages_old = false, _paged = 0;
  look_at_sent();
  int n = 0;
  std::vector<int> all = places_in_order();
  if (_in.contains(over_all)) all.push_back(over_all);
  for (const int place : all) {
    ++n;
    const auto at = _in.find(place);
    if (at == _in.end()) continue;
    InPlace& in = at->second;
    Page page = page_of(place);
    // What is chosen stays so, and where it is gone the one that took its place is.
    std::vector<std::string> ids;
    for (const PageRow& r : page.rows)
      if (!r.id.empty()) ids.push_back(r.id);
    if (std::ranges::find(ids, in.chosen) == ids.end()) {
      const auto was = std::ranges::find(in.ids, in.chosen);
      in.chosen = ids.empty() ? "" : ids[std::min<std::size_t>(was == in.ids.end() ? 0 : std::size_t(was - in.ids.begin()), ids.size() - 1)];
      page = page_of(place);
    }
    if (!in.ids.empty() && (ids.size() < in.ids.size() || !std::equal(in.ids.begin(), in.ids.end(), ids.begin()))) in.changed = Clock::now(); // rows came or went under who looks at them
    if ((place == over_all ? std::string("help") : holds(place).what(place)) == "decisions") { // nor is it meant for what was asked under it just now
      std::string stands = page.own.to;
      for (const PageRow& r : page.rows)
        if (r.id == in.chosen)
          for (const Deed& d : r.deeds)
            if (d.mark <= "h") stands += "\x01" + d.mark + d.name;
      if (stands != in.stood && in.stood_for == in.chosen) in.asked = Clock::now();
      in.stood = std::move(stands), in.stood_for = in.chosen;
    }
    if (in.view->writing() && page.own.to != in.view->page().own.to) continue; // what one writes about is gone from the file: it is written to its end, and said all the same
    in.ids = std::move(ids);
    const bool buttons = a.buttons;
    const std::string way = _keys.of("to-place");
    if (in.view->show(std::move(page), in.view->focused() || place == over_all || (place == over_all ? std::string("help") : holds(place).what(place)) == "decisions" || (place != over_all && holds(place).what(place) == "live") || (buttons && in.view->hovered()) ? in.chosen : "", way.empty() || place == over_all ? "" : way.substr(0, way.size() - 1) + std::to_string(n), buttons) && in.window) _beside[in.window].window->stirs();
    if (place == over_all && in.view->box().width <= 0) _pages_old = true; // it has not been laid out yet, and does not know how wide it is
    if (place == over_all && !_shown.open) _help->down = false;
  }
}

Page Terminal::page_of(int place) {
  if (place == over_all) return _shown.open ? shown_page() : help_page();
  const Arrangement& a = holds(place);
  InPlace& in = _in[place];
  const std::string& what = a.what(place);
  const WidgetKind* kind = widget_named(what);
  Page page;
  if (in.settings) page = settings_of(place);
  else if (what == "decisions") page = decisions(place);
  else if (what == "agents") page = workers(place);
  else if (what == "letters") page = mail(place);
  else if (what == "status") page = how_it_is(place);
  else if (what == "live") page = living_data(place);
  else page = choose(place);
  if (page.title.empty()) page.title = kind ? kind->name : what;
  if (what == "choose") return page.deeds.push_back({"x", "Close it", [this, place] { close_place(place); }}), page;
  if (kind && !kind->options.empty()) page.deeds.push_back({"o", in.settings ? "Back" : "Options", [&in] { in.settings = !in.settings; }});
  if (_live.leaving == place) return page; // it asks something first
  page.deeds.push_back({"w", "Something else here", [this, place, &in] { put_there(place, "choose", "something else for " + called(holds(place), place)), in.settings = false, in.chosen.clear(); }});
  page.deeds.push_back({"v", meant_for(place) ? "Back into the first window" : "A window of its own", [this, place] { own_window(place); }});
  page.deeds.push_back({"x", meant_for(place) ? "Take it away" : "Close it", [this, place] { close_place(place); }}); // the X of a window brings it home
  return page;
}
/// Something else in this place, which stays in the window that it stands in.
void Terminal::put_there(int place, const std::string& what, const std::string& name) {
  if (leave_live(place, [this, place, what, name] { put_there(place, what, name); })) return;
  Arrangement& a = holds(place);
  const Arrangement was = a;
  const std::string window = a.option(place, "window");
  a.put(place, what), a.set(place, "window", window), changed(full_has(place), name, was);
}

Page Terminal::choose(int place) {
  Page page;
  page.title = "What is to stand here?";
  PageRow row;
  static constexpr const char* marks = "asdfghjkl";
  int n = 0;
  for (const WidgetKind& k : widget_kinds())
    if (std::string(k.id) != "you" && std::string(k.id) != "choose")
      row.deeds.push_back({std::string(1, marks[n++]), k.name, [this, place, id = std::string(k.id), name = std::string(k.name)] { put_there(place, id, name + " put in"); }, false, k.says});
  page.rows.push_back(std::move(row));
  return page;
}

Page Terminal::settings_of(int place) {
  const Arrangement& a = holds(place);
  const WidgetKind* kind = widget_named(a.what(place));
  Page page;
  page.title = std::string(kind->name) + ": options";
  PageRow row;
  row.words = "Each letter takes the next of what it can be. It is written into " + utf8(arrangement_file(&a == &_arranged[1].is).filename()) + ".", row.tone = Tone::Faint;
  char mark = 'a';
  for (const WidgetOption& o : kind->options) {
    const std::string is = a.option(place, o.name);
    std::string may;
    for (const std::string& each : o.one_of) may += (may.empty() ? "" : " \xc2\xb7 ") + (each == is ? "[" + each + "]" : each);
    row.deeds.push_back({std::string(1, mark), std::string(o.name) + ": " + is, [this, place, name = std::string(o.name), all = o.one_of, is] {
                           const auto at = std::ranges::find(all, is);
                           const std::string next = all[at == all.end() || at + 1 == all.end() ? 0 : std::size_t(at + 1 - all.begin())];
                           const Arrangement was = holds(place);
                           holds(place).set(place, name, next), changed(full_has(place), called(was, place) + ": " + name + " is " + next, was);
                         }, false, std::string(o.says) + ". " + may});
    if (++mark == 'o') ++mark; // which goes back
  }
  page.rows.push_back(std::move(row));
  return page;
}

// ---- decisions: the talk between the person and who asks ----

std::vector<const Sent*> Terminal::unheard(const Question& q) const {
  std::vector<const Sent*> out;
  for (const Sent& s : _sent)
    if (s.question == q.id) out.push_back(&s);
  return out;
}
/// By the file, and by what was said here since. An answer that is about to be another is one still: nothing looks open that is not.
Turn Terminal::turn_of(const Question& q) const {
  if (const auto g = std::ranges::find(_given, q.id, [](const Given& each) { return each.q.id; }); g != _given.end()) return g->back ? Turn::Yours : Turn::Theirs;
  const auto sent = unheard(q);
  return sent.empty() ? q.turn() : sent.back()->back ? Turn::Yours : Turn::Theirs;
}
bool Terminal::is_open(const Question& q) const {
  bool open = q.open();
  for (const Sent* s : unheard(q)) open = s->back || (open && s->says);
  for (const Given& g : _given)
    if (g.q.id == q.id) open = g.back || (open && g.says);
  return open;
}
std::string Terminal::answer_to(const Question& q) const {
  if (is_open(q)) return {};
  const auto sent = unheard(q);
  if (const auto is = std::ranges::find_if(sent.rbegin(), sent.rend(), [](const Sent* s) { return !s->says; }); is != sent.rend()) return harmless(bare_words((*is)->words));
  for (auto r = q.talk.rbegin(); r != q.talk.rend(); ++r) {
    if (r->mine && r->kind == Remark::Kind::Answers) return harmless(r->words);
    if (!r->mine && r->kind == Remark::Kind::Asks) break;
  }
  return {};
}
const Question* Terminal::question(const std::string& id) const {
  const auto at = std::ranges::find(_outbox.questions, id, &Question::id);
  return at == _outbox.questions.end() ? nullptr : &*at;
}

std::vector<Terminal::Talk> Terminal::talks() const {
  std::vector<Talk> out;
  for (const auto& each : talks_of(_outbox.questions)) {
    Talk t;
    const Question *given = nullptr, *asked = nullptr, *back = nullptr, *latest = nullptr;
    bool theirs = false;
    for (const std::size_t i : each) {
      const Question& q = _outbox.questions[i];
      t.all.push_back(&q), t.size += int(q.talk.size()) + q.done;
      if (std::ranges::any_of(_given, [&](const Given& g) { return g.q.id == q.id; })) given = &q;
      const Turn turn = turn_of(q);
      if (turn == Turn::Yours && (!asked || (q.alert && !asked->alert))) asked = &q;
      theirs |= turn == Turn::Theirs;
      if (is_open(q)) t.open = true, back = back ? back : &q;
      std::int64_t last = q.talk.empty() ? 0 : moment_of(q.talk.back().at);
      bool mine = !q.talk.empty() && q.talk.back().mine;
      for (const Sent* s : unheard(q)) last = std::max(last, moment_of(s->at)), mine = true;
      if (!latest || turn == Turn::Theirs || turn_of(*latest) != Turn::Theirs) latest = &q; // what the other has, or else what was asked last
      if (last >= t.last) t.last = last, t.last_mine = mine;
    }
    t.id = t.all.front()->id;
    t.now = given ? given : asked ? asked : back ? back : latest;
    t.turn = asked ? Turn::Yours : theirs ? Turn::Theirs : Turn::Nobodys;
    out.push_back(std::move(t));
  }
  return out;
}

/// All that is over has been in sight now, and is no news the next time.
void Terminal::saw_talks() {
  if (_outbox.questions.empty()) return;
  std::map<std::string, int> now;
  for (const Talk& t : talks()) now[t.id] = t.size;
  if (now == _talks_seen && _talks_known) return;
  _talks_seen = std::move(now), _talks_known = true;
  Kept all(Kept::Map{});
  for (const auto& [name, n] : _talks_seen) all[name] = std::int64_t(n);
  (void)write_whole(Place::here().own() / "talks-seen.json", all.to_text());
}

Page Terminal::decisions(int place) {
  enum { Waits, Theirs, News, Over, Came };
  const Arrangement& a = holds(place);
  InPlace& in = _in[place];
  Page page;
  if (_waiting > 0) page.rows.push_back({.sign = "!", .words = std::format("The session asks you about {}, in its own dialog. Only there it is decided.", _waiting == 1 ? "one thing" : std::to_string(_waiting) + " things"), .tone = Tone::Ask, .sign_tone = Tone::Ask});
  for (const Alert& call : _alerts)
    if (Clock::now() - call.since >= waits_long) {
      PageRow r{.id = "alert:" + std::to_string(call.n), .sign = "!", .words = call_in_a_row(call.text), .tone = Tone::Strong, .theirs = true, .rows = 2, .sign_tone = Tone::Bad};
      r.name = harmless(call.from) + " calls you:";
      if (in.view && in.view->has_keys() && in.chosen == r.id) r.deeds.push_back({"Enter", "Show it", [this, n = call.n] { show_alert(n); }, true});
      page.rows.push_back(std::move(r));
    }
  if (!_talks_known) saw_talks(); // what was over before anybody looked is no news
  const bool keys = in.view && in.view->has_keys() && in_sight(in), hand = keys || (in.view && in.view->hovered() && Clock::now() - _mouse_stirred < std::chrono::seconds(3)), left = std::exchange(in.had_keys, keys) && !keys;
  if (left) saw_talks();
  if (!keys) in.typed = {}, in.next.clear();
  const std::vector<Talk> all = talks();
  // Another answer is about to be given only while the keys are there, to the one that is open, and as long as nobody heard the first.
  if (!in.changing.empty()) {
    const auto is = std::ranges::find(all, in.chosen, &Talk::id);
    const auto sent = is == all.end() ? std::vector<const Sent*>{} : unheard(*is->now);
    if (!keys || is == all.end() || is->now->id != in.changing) in.kept = std::exchange(in.changing, "");
    else if (std::ranges::all_of(sent, &Sent::says)) in.changing.clear();
  }
  const std::string first = a.option(place, "first"), who = _outbox.who.empty() ? "your agent" : _outbox.who;

  // In their order: what waits, by what it is about; what the other has; what came of the rest since one looked.
  std::vector<const Talk*> order;
  for (const Talk& t : all) order.push_back(&t);
  const auto stands = [&](const Talk& t) {
    if (t.turn == Turn::Yours || t.open) return Waits; // what one asked back about is open too, and stands last there
    if (t.turn == Turn::Theirs) return Theirs;
    const auto seen = _talks_seen.find(t.id);
    return !t.last_mine && (seen == _talks_seen.end() || seen->second != t.size) ? News : Over;
  };
  if (first != "old") std::ranges::stable_sort(order, std::greater{}, [&](const Talk* t) { return stands(*t) == Waits ? moment_of(t->now->since) : t->last; });
  std::ranges::stable_sort(order, {}, [&](const Talk* t) { return stands(*t) != Waits ? 4 : t->turn != Turn::Yours ? 3 : t->now->alert ? 0 : first == "urgent" && !t->now->blocks.empty() ? 1 : 2; }); // what something waits for goes first
  const auto about = [](const Talk& t) { return !t.now->about.empty() ? t.now->about : t.all.front()->about; };
  std::map<std::string, std::size_t> subjects;
  for (std::size_t i = 0; i < order.size(); ++i)
    if (const std::string is = small(about(*order[i])); !is.empty() && stands(*order[i]) == Waits) subjects.emplace(is, i);
  std::vector<std::pair<std::size_t, const Talk*>> by;
  for (std::size_t i = 0; i < order.size(); ++i) {
    const auto with = subjects.find(small(about(*order[i])));
    by.emplace_back(stands(*order[i]) == Waits && with != subjects.end() ? with->second : i, order[i]);
  }
  std::ranges::stable_sort(by, {}, [&](const auto& each) { return std::pair{int(stands(*each.second)), each.first}; });

  // While a hand is there everything stays where it is, whatever comes of it, and what is new comes in under it.
  std::vector<std::pair<const Talk*, int>> rows;
  if (hand && !in.held.empty())
    for (const auto& [id, where] : in.held)
      if (const auto is = std::ranges::find(all, id, &Talk::id); is != all.end()) rows.emplace_back(&*is, where);
  for (const auto& [_, t] : by) {
    const auto had = std::ranges::find(rows, t, [](const auto& each) { return each.first; });
    if (rows.empty() || !hand || in.held.empty()) rows.emplace_back(t, stands(*t));
    else if (had == rows.end()) rows.emplace_back(t, Came);
    else if (had->second == Over && !in.unfolded && stands(*t) != Over) rows.erase(had), rows.emplace_back(t, Came);
  }
  in.held.clear();
  for (const auto& [t, where] : rows) in.held.emplace_back(t->id, where);

  const int waits = int(std::ranges::count(all, Turn::Yours, &Talk::turn)), open = int(std::ranges::count(all, true, &Talk::open)), came = int(std::ranges::count(rows, int(Came), [](const auto& each) { return each.second; })), most = a.number(place, "show");
  if (!hand && waits) // what waits is opened for whoever looks over
    if (const auto is = std::ranges::find(all, in.chosen, &Talk::id); is == all.end() || is->turn != Turn::Yours) in.chosen = rows.front().first->id;
  if (!open && !rows.empty()) page.rows.push_back({.words = "Nothing waits for a word of yours.", .tone = Tone::Faint});
  int n = 0, at = 0, of_these = 0, section = -1, mine = 0;
  const auto more = [&] {
    if (of_these > most) page.rows.push_back({.words = std::format("and {} more", of_these - most), .tone = Tone::Faint});
  };
  for (const auto& [t, where] : rows) {
    if (where != section) {
      more(), section = where, of_these = 0;
      if (where == Theirs && a.option(place, "answered") != "no") page.rows.push_back({.words = who + " has these", .tone = Tone::Faint});
      if (where == News) page.rows.push_back({.words = "since you looked", .tone = Tone::Faint});
      if (where == Came) page.rows.push_back({.words = "just come in", .tone = Tone::Ask});
      if (where == Over) {
        const auto over = std::ranges::count(rows, int(Over), [](const auto& each) { return each.second; });
        page.rows.push_back({.id = earlier, .mark = ++n < 10 ? std::to_string(n) : "", .sign = in.unfolded ? "\xe2\x96\xbe" : "\xe2\x96\xb8", .words = std::format("{} earlier", over), .tone = Tone::Faint, .unmarked = n > 9});
      }
    }
    const bool chosen = t->id == in.chosen;
    mine += t->open;
    if (chosen && t->open) at = mine;
    if ((where == Over && !in.unfolded) || (where == Theirs && a.option(place, "answered") == "no" && !chosen) || ++of_these > most) continue;
    PageRow r = talk_row(*t, place, chosen);
    r.mark = ++n < 10 ? std::to_string(n) : "", r.unmarked = n > 9;
    page.rows.push_back(std::move(r));
    if (chosen) page.own = own_line(*t, place);
  }
  more();
  page.count = (!open ? "" : at && open > 1 ? std::format("{} of {}", at, open) : std::format("{} open", open)) + (came ? std::format("{}{} new", open ? ", " : "", came) : "");
  page.loud = waits > 0 || _waiting > 0 || (!page.rows.empty() && page.rows.front().id.starts_with("alert:"));
  page.calm = !_outbox.wrong.empty() ? _outbox.wrong : _outbox.there ? "Nothing waits for a word of yours." :
              "Nothing waits here. When an agent of yours keeps what it asks in a folder, name that in your file: `config open`, `outbox = ...`.";
  return page;
}

/// What stands for one of them in the list: what it is about, and what is asked, or what was said last.
PageRow Terminal::talk_row(const Talk& t, int place, bool chosen) {
  const Arrangement& a = holds(place);
  const Question& q = *t.now;
  PageRow r;
  r.id = t.id, r.right = q.n ? about_of(q) : "";
  r.name = !q.about.empty() ? q.about : t.all.front()->about;
  if (t.turn == Turn::Yours) r.sign = q.alert ? "!" : "?", r.sign_tone = q.alert || !q.blocks.empty() || chosen ? Tone::Ask : Tone::Faint;
  else if (is_open(q)) r.sign = "\xc2\xbf", r.sign_tone = Tone::Mine; // a question the other way round
  else r.sign = t.turn == Turn::Theirs ? "\xe2\x9c\x93" : "\xc2\xb7", r.sign_tone = t.turn == Turn::Theirs ? Tone::Good : Tone::Faint;
  if (chosen) return open_talk(r, t, place), r;
  r.rows = a.number(place, "rows");
  if (t.turn == Turn::Yours) {
    r.words = q.bare, r.theirs = true, r.tone = r.name.empty() ? Tone::Plain : Tone::Strong;
    if (a.option(place, "why") == "all") r.more = q.why;
    if (q.talk.size() > 1 && !q.talk.back().mine && q.talk[q.talk.size() - 2].mine && q.talk.back().kind != Remark::Kind::Asks) r.right = (_outbox.who.empty() ? "your agent" : _outbox.who) + " answered", r.spare = true, r.sign_tone = Tone::Ask;
    return r;
  }
  if (r.name.empty()) r.name = t.all.front()->bare;
  r.tone = Tone::Faint, r.spare = true;
  const auto sent = unheard(q);
  const auto given = std::ranges::find(_given, q.id, [](const Given& g) { return g.q.id; });
  if (given != _given.end()) r.words = "you: " + harmless(bare_words(given->words)), r.right = "just now";
  else if (!sent.empty()) r.words = "you: " + harmless(bare_words(sent.back()->words)), r.right = sent.back()->letter ? "not heard yet" : "not sent yet";
  else if (!q.talk.empty()) {
    const Remark& last = q.talk.back();
    r.words = (last.mine ? "you: " : "") + harmless(last.words), r.right = trimmed((last.mine ? "heard " : "") + clock(moment_of(last.at), now_is())), r.theirs = !last.mine;
    const auto seen = _talks_seen.find(t.id);
    if (!last.mine && (seen == _talks_seen.end() || seen->second != t.size)) r.tone = Tone::Strong, r.sign = "\xe2\x97\x8f", r.sign_tone = Tone::Good;
  }
  if (is_open(q)) r.tone = Tone::Strong, r.right = "asked back";
  if (t.turn == Turn::Nobodys && r.tone == Tone::Faint) r.rows = 1;
  return r;
}

/// The whole talk, as between two people, and under it what can be answered. One that is only asked yet stands in its row.
void Terminal::open_talk(PageRow& r, const Talk& t, int place) {
  constexpr std::size_t some = 6;
  const Question& q = *t.now;
  const std::int64_t now = now_is();
  const std::string who = _outbox.who.empty() ? "your agent" : _outbox.who, why = holds(place).option(place, "why");
  const auto given = std::ranges::find(_given, q.id, [](const Given& g) { return g.q.id; });
  const bool instead = given == _given.end() && changes(q, place), open = is_open(q), yours = instead || open, whole = _in[place].open == t.id;
  r.tone = Tone::Strong;

  // All that was said, one question after the other, each with its own words; the one that it is about now goes last. By no
  // clock: the person's and that of who asks need not agree.
  struct Line {
    bool asks = false;
    PageRow row;
  };
  std::vector<Line> lines;
  std::string then;
  std::vector<const Question*> order = t.all;
  std::ranges::stable_partition(order, [&](const Question* each) { return each != &q; });
  for (const Question* each : order) {
    std::size_t asked = each->talk.size();
    for (std::size_t i = each->talk.size(); i-- > 0 && asked == each->talk.size();)
      if (each->talk[i].kind == Remark::Kind::Asks && !each->talk[i].mine) asked = i;
    const Turn turn = turn_of(*each);
    const bool waits = is_open(*each);
    const auto last_mine = std::ranges::find_if(each->talk.rbegin(), each->talk.rend(), &Remark::mine);
    for (std::size_t i = 0; i < each->talk.size(); ++i) {
      const Remark& m = each->talk[i];
      if (waits && each != &q && i >= asked) {
        if (i == asked) then += (then.empty() ? "" : "\n") + std::string("after this one: ") + harmless(m.words);
        continue;
      }
      Line l{m.kind == Remark::Kind::Asks && waits && i == asked, {.spare = true}};
      l.row.theirs = !m.mine, l.row.words = m.words + (m.with.empty() ? "" : (m.words.empty() ? "" : "\n") + m.with), l.row.right = clock(moment_of(m.at), now);
      if (m.mine) l.row.name = "you:", l.row.tone = Tone::Mine;
      if (m.mine && &m == &*last_mine && turn == Turn::Theirs) l.row.right = trimmed("heard " + l.row.right);
      if (m.kind == Remark::Kind::Did && !m.mine) l.row.name = "done:", l.row.tone = Tone::Good;
      if (l.asks) l.row.tone = Tone::Strong;
      lines.push_back(std::move(l));
    }
    const auto add = [&](const std::string& words, const std::string& at) { lines.push_back({false, {.words = harmless(bare_words(words), true), .tone = Tone::Mine, .right = at, .name = "you:", .spare = true}}); };
    const bool other = std::ranges::any_of(_given, [&](const Given& g) { return g.q.id == each->id && g.instead; }); // which takes its place
    for (const Sent* s : unheard(*each))
      if (!other || s->says) add(s->words, clock(moment_of(s->at), now));
    for (const Given& g : _given)
      if (g.q.id == each->id) add(g.words, "just now");
  }

  const std::string reason = std::string(yours && !q.blocks.empty() ? "It holds up: " + q.blocks : "") + (why != "none" && !q.why.empty() ? (yours && !q.blocks.empty() ? "\n" : "") + q.why : "");
  if (lines.size() <= 1) r.words = q.bare, r.theirs = true, r.more = reason;
  else {
    if (r.name.empty()) { // then it is called by what was asked first
      r.words = t.all.front()->bare, r.theirs = true;
      if (!lines.front().asks && lines.front().row.theirs) lines.erase(lines.begin());
    }
    const std::size_t cut = !whole && lines.size() > some ? lines.size() - some : 0;
    bool shorter = lines.size() > some;
    for (std::size_t i = cut; i < lines.size(); ++i) {
      PageRow& row = lines[i].row;
      if (lines[i].asks) row.more = reason;
      if (i + 3 < lines.size() && !lines[i].asks) row.rows = whole ? 0 : 3, shorter |= row.words.size() > 120;
      r.talk.push_back(std::move(row));
    }
    if (shorter) {
      PageRow row;
      row.deeds.push_back({"m", whole ? "Less of it" : cut ? std::format("{} said before", cut) : "All of it", [this, place, id = t.id, whole] { _in[place].open = whole ? "" : id; }});
      r.talk.insert(r.talk.begin(), std::move(row));
    }
  }
  if (!then.empty()) r.talk.push_back({.words = then, .tone = Tone::Faint, .theirs = true});

  // And whose turn it is. What one asked back about can be answered all the same.
  const auto sent = unheard(q);
  const std::string answer = answer_to(q);
  const bool back = open && turn_of(q) == Turn::Yours && (given != _given.end() ? given->back : !sent.empty() || (q.taken_back() && q.talk.back().mine));
  bool was_done = false;
  for (const Remark& m : q.talk) was_done = m.mine ? was_done && m.kind != Remark::Kind::Answers : was_done || m.kind == Remark::Kind::Did;
  const std::string undone = was_done ? " " + who + " has to say what becomes of what was done." : "";
  const auto is_answer = [](const Sent* each) { return !each->says; };
  const std::string still = open && !q.choices.empty() ? " You can answer all the same:" : "";
  if (instead) r.talk.push_back({.words = "Another answer, in the place of that one, which stands until you give it:", .tone = Tone::Faint});
  else if (given == _given.end() && _in[place].kept == q.id && !answer.empty()) r.talk.push_back({.words = "Your answer stands: " + answer, .tone = Tone::Good});
  if (instead) {}
  else if (back) {
    if (given == _given.end()) r.talk.push_back({.words = sent.empty() ? "You took your answer back. The question is open again." + undone : sent.back()->letter ? "You took your answer back, and " + who + " has not heard that yet. The question is open again." : "You took your answer back, and " + who + " hears it once the session is there. The question is open again.", .tone = Tone::Faint});
  } else if (!sent.empty() && given == _given.end()) {
    if (sent.back()->letter) r.talk.push_back({.words = (open ? "You asked back, and " + who + " has not heard it yet." : "It is with " + who + ", who has not heard it yet.") + still, .tone = Tone::Faint});
    else if (_post_wrong.empty()) r.talk.push_back({.words = "It is kept, and goes to " + who + " once the session is there." + still, .tone = Tone::Faint});
    else r.talk.push_back({.words = "NOT SENT as a letter: " + _post_wrong + ". It is kept, and tried again." + still, .tone = Tone::Bad});
  } else if (given == _given.end() && turn_of(q) == Turn::Theirs) r.talk.push_back({.words = open ? "You asked back: it is " + who + "'s turn." + still : who + " heard it. What comes of it will stand here.", .tone = Tone::Faint});

  if (yours) {
    for (std::size_t c = 0; c < q.choices.size(); ++c)
      r.deeds.push_back({std::string(1, char('a' + c)), q.choices[c], [this, q, c, place, talk = t.id] { give(q, answer_of(q, c), false, "", talk, place); }, q.choices[c] == q.would, q.choices[c] == q.would ? "(" + who + " would)" : ""});
    if (q.choices.empty() && q.alert) r.deeds.push_back({"a", "Seen", [this, q, place, talk = t.id] { give(q, answer_of(q, 0), false, "", talk, place); }, true});
  }
  if (given != _given.end()) {
    const auto seconds = std::max<std::int64_t>(1, std::chrono::ceil<std::chrono::seconds>(given->until - Clock::now()).count());
    r.deeds.push_back({"u", given->back ? "Let the answer stand" : "Take it back", [this, id = q.id, place] {
                         const auto g = std::ranges::find(_given, id, [](const Given& each) { return each.q.id; });
                         if (g == _given.end()) return;
                         if (Own& own = _own[g->talk]; own.text.empty() && !g->own.empty()) own = {g->own, g->q};
                         if (g->instead || g->back) _in[place].kept = id; // the one before it
                         _given.erase(g), _in[place].stood_for.clear();
                       }, false, given->back ? std::format("else {} hears in {} s that it is taken back", who, seconds) : std::format("it goes to {} in {} s", who, seconds)});
  } else if (instead) r.deeds.push_back({"u", "Leave it as it is", [this, place] { _in[place].kept = std::exchange(_in[place].changing, ""), _in[place].stood_for.clear(); }});
  else if (std::ranges::any_of(sent, is_answer) && !open && !q.done)
    r.deeds.push_back({"u", "Answer otherwise", [this, id = q.id, place] { _in[place].changing = id, _in[place].kept.clear(), _in[place].stood_for.clear(); }});
  if (given == _given.end() && !instead && !answer.empty())
    r.deeds.push_back({"n", "Not answered after all", [this, q, place, talk = t.id] { give(q, words_to(q, q.n > 0 ? "" : not_answered, "back"), true, "", talk, place, true); }, false, "the question is open again"});
}

/// Whether these words decide nothing: when nothing is asked, and when they ask something themselves.
bool Terminal::only_says(const Question& q, const std::string& words, int place) const { return (!is_open(q) && !changes(q, place)) || trimmed(words).ends_with('?'); }
bool Terminal::changes(const Question& q, int place) const {
  const auto in = _in.find(place);
  return in != _in.end() && in->second.changing == q.id && std::ranges::any_of(_sent, [&](const Sent& s) { return s.question == q.id && !s.says; });
}

OwnLine Terminal::own_line(const Talk& t, int place) {
  Own& own = _own[t.id];
  const Question& q = *t.now;
  OwnLine line;
  line.to = t.id, line.words = &own.text;
  line.hint = is_open(q) || changes(q, place) ? q.choices.empty() ? "your answer" : "or in your own words" : t.turn == Turn::Nobodys ? "say something, and it is open again" : "say more";
  // What one began to write about one question is not an answer to another that came in meanwhile.
  line.changed = [this, id = t.id, q] {
    Own& mine = _own[id];
    if (mine.text.empty()) mine.of.reset(), mine.caught = false;
    else if (!mine.of) mine.of = q;
  };
  const auto to = [this, id = t.id, now = q.id] {
    const Own& mine = _own[id];
    const Question* is = question(mine.of ? mine.of->id : now);
    return is ? *is : mine.of ? *mine.of : Question{};
  };
  const auto does = [this, id = t.id, now = q.id, to, place] {
    const Question is = to();
    const std::string which = is.id == now ? "" : ", to " + is.id;
    const std::string& words = _own[id].text;
    const bool instead = changes(is, place), asked = instead || is_open(is);
    if (words.empty()) return asked ? std::string("Enter answers; with ? at its end it asks back") : std::string("Enter says it");
    if (!asked) return is.turn() == Turn::Nobodys ? "Enter says it, and this is open again" + which : "Enter says it" + which;
    if (only_says(is, words, place)) return "Enter asks back" + which + (instead ? "; your answer stands" : "; the question stays open");
    return "Enter: your answer" + which + (instead ? ", in the place of the last" : "");
  };
  line.does = [this, id = t.id, does] { return _own[id].caught ? "This was typed here, and not at your line. The second " + does() : does(); };
  line.enter = [this, id = t.id, to, place] {
    if (std::exchange(_own[id].caught, false)) return;
    const std::string words = trimmed(_own[id].text);
    if (words.empty()) return;
    const Question is = to();
    const bool says = only_says(is, words, place);
    _own[id] = {};
    give(is, words_to(is, words, says ? "says" : ""), says, words, id, place);
    go_to(place);
  };
  return line;
}

/// It is on its way with that one key, as nobody looks for a second one; and for some seconds it can be taken back.
void Terminal::give(const Question& q, const std::string& words, bool says, const std::string& own, const std::string& talk, int place, bool back) {
  if (const auto before = std::ranges::find(_given, q.id, [](const Given& g) { return g.q.id; }); before != _given.end()) {
    if (own.empty() && !before->says) return;
    const Given g = *before; // one says more at once, or answers what one asked back about: what was said before goes now
    _given.erase(before), keep_sent(g);
  }
  const bool instead = !says && changes(q, place);
  if (instead) _in[place].changing.clear();
  if (back) _in[place].kept.clear();
  _given.push_back({q, words, back, says, instead, own, talk, Clock::now() + take_back_for});
  _in[place].answered = Clock::now(), _in[place].stood_for.clear(), _pages_old = true; // the same letter, pressed once more, is not for the next one
}

void Terminal::send_answers(bool at_once) {
  while (!_given.empty() && (at_once || Clock::now() >= _given.front().until)) {
    const Given g = _given.front();
    _given.erase(_given.begin()), keep_sent(g);
  }
  post_next();
}

/// Into the file, which who asks can read without a session, and from where it is taken again when this begins anew.
void Terminal::keep_sent(const Given& g) {
  Sent s{g.q.id, g.words, g.says, living::local_time(), g.q.ask, g.q.since, g.back, false, _outbox.who, g.q.mine, g.q.over};
  if (g.instead) {
    std::erase_if(_sent, [&](const Sent& each) { return each.question == s.question && !each.says; });
    if (g.q.n > 0) s.words = about_of(g.q) + " instead" + s.words.substr(about_of(g.q).size());
  }
  const fs::path file = Place::here().own() / "answers.jsonl";
  std::ofstream out(file, std::ios::binary | std::ios::app);
  if (!(out << row_of_words({{"at", s.at}, {"question", s.question}, {"kind", s.says ? "says" : "answers"}, {"instead", g.instead ? "yes" : "no"}, {"back", g.back ? "yes" : "no"}, {"to", s.to}, {"answer", s.words}, {"asked", s.asked}, {"since", s.since}, {"had", std::to_string(s.had)}, {"over", s.over}, {"letter", "no"}}) << "\n").flush())
    say(Said::By::Trouble, "", utf8(file) + " cannot be written, so what you said goes as a letter alone: " + s.words);
  _sent.push_back(std::move(s)), _pages_old = true;
  if (_sent.size() > 300) _sent.erase(_sent.begin());
}

/// What was heard stands in the talk itself from then on.
void Terminal::look_at_sent() {
  if (_sent.empty()) return;
  for (const Question& q : _outbox.questions) {
    const std::vector<const Sent*> all = unheard(q);
    if (all.empty()) continue;
    const std::vector<bool> heard = heard_of(q, all);
    std::vector<const Sent*> gone;
    for (std::size_t i = 0; i < all.size(); ++i)
      if (heard[i] || (!q.told && all[i]->since != q.since)) gone.push_back(all[i]);
    std::erase_if(_sent, [&](const Sent& s) { return std::ranges::find(gone, &s) != gone.end(); });
  }
}

/// One after the other, in the order in which they were said. Without a session they wait.
void Terminal::post_next() {
  if (_post_ask || Clock::now() < _post_again) return;
  const auto next = std::ranges::find(_sent, false, &Sent::letter);
  if (next == _sent.end()) return;
  if (next->to.empty()) next->to = _outbox.who;
  const auto shape = _link && _stood.connected && !next->to.empty() ? _link->shape("living.mail.Post", 1) : nullptr;
  if (!shape) return;
  loom::Value v(shape);
  v.set("to", loom::Cell::text(next->to)).set("about", loom::Cell::text(next->question)).set("text", loom::Cell::text(next->words)).set("tag", loom::Cell::integer(0));
  _posting = *next, _post_ask = _link->ask({"living.mail"}, v);
  _asked[_post_ask] = {next->question, nullptr, Asked::Why::Answer, {next->to}};
}
bool Terminal::words_go() const {
  return !_given.empty() || _post_ask || (_link && _stood.connected && _post_wrong.empty() && std::ranges::any_of(_sent, [](const Sent& s) { return !s.letter && !s.to.empty(); }));
}

/// A line for the person to go on with. What stood there comes back after it.
void Terminal::begin_line(const std::string& line) {
  if (_front >= 0) to_front(-1);
  _chain.reset(), put(line, {"", "", line}, true), fetch(), go_to(arrangement().you());
}

/// An answer of the session's that a place wants. False: it was asked for by somebody else.
bool Terminal::place_heard(const Arrival& a, const Asked& asked) {
  using Why = Asked::Why;
  const bool good = a.kind == Arrival::Kind::Answer && a.value;
  if (asked.why == Why::Shown) return shown_heard(a), true;
  if (asked.why == Why::Status) return _status_ask = 0, (good ? void(_status = *a.value) : void()), _pages_old = true;
  if (asked.why == Why::People) {
    _people_ask = 0;
    if (good && a.value->get("all")) {
      _people.clear();
      for (const loom::Cell& c : list(*a.value, "all")) _people.push_back({text(*c.as_message(), "name"), text(*c.as_message(), "kind"), text(*c.as_message(), "held"), yes(*c.as_message(), "here")});
      _pages_old = true;
    }
    return true;
  }
  if (asked.why == Why::Mail) {
    _mail_ask = 0;
    if (!good || !a.value->get("letters")) return true;
    for (const loom::Cell& c : list(*a.value, "letters")) {
      const loom::Value& l = *c.as_message();
      if (whole(l, "n") <= _mail_next && _mail_next > 0) continue;
      _mail.push_back({whole(l, "n"), harmless(text(l, "from")), harmless(text(l, "to")), harmless(text(l, "about")), harmless(text(l, "text"), true), moment_of(text(l, "at")), harmless(text(l, "at"))});
    }
    // Who goes to the letters next wants the news: what was chosen there stays so only while somebody is at it.
    if (!list(*a.value, "letters").empty() && !_in.contains(over_all))
      for (auto& [place, in] : _in)
        if (holds(place).what(place) == "letters" && !in.settings && !in.view->has_keys()) in.chosen.clear();
    while (_mail.size() > 300) _mail.pop_front();
    if (!_mail.empty()) _mail_next = std::max(_mail_next, _mail.back().n);
    if (_mail_seen < 0) _mail_seen = _mail_next; // those from before are no news
    return _pages_old = true;
  }
  if (asked.why == Why::Otherwise) {
    if (good && yes(*a.value, "ok")) wake(asked.wake);
    else say(Said::By::Trouble, "", "Your agent did not get it as a letter: " + one_line_of(good ? text(*a.value, "words") : a.words) + ". It is kept in the file all the same.");
    return true;
  }
  if (asked.why == Why::LiveSet) return settings_heard(a), _pages_old = true;
  if (asked.why == Why::Config || asked.why == Why::ConfigOpen) return config_heard(a, asked), true;
  if (asked.why == Why::Live || asked.why == Why::LiveDone || asked.why == Why::LiveAll) return live_heard(a, asked), true;
  if (asked.why != Why::Answer) return false;
  _post_ask = 0, _pages_old = true;
  if (!good || !yes(*a.value, "ok")) {
    _post_wrong = one_line_of(good ? text(*a.value, "words") : a.words), _post_again = Clock::now() + std::chrono::seconds(20);
    return true;
  }
  _post_wrong.clear();
  const auto same = [&](const Sent& s) { return s.question == _posting.question && s.words == _posting.words && s.at == _posting.at; };
  if (const auto s = std::ranges::find_if(_sent, same); s != _sent.end()) s->letter = true;
  // Its row says so too: else the next terminal would send it once more.
  const fs::path file = Place::here().own() / "answers.jsonl";
  std::string all = whole_file(file), row = row_of_words({{"answer", _posting.words}}), at = row_of_words({{"at", _posting.at}});
  row = row.substr(1, row.size() - 2), at = at.substr(1, at.size() - 2);
  for (std::size_t from = 0; from < all.size();) {
    const std::size_t end = std::min(all.find('\n', from), all.size());
    const std::string is = all.substr(from, end - from), no = R"("letter": "no")", no_too = R"("letter":"no")";
    const std::size_t here = std::min(is.rfind(no), is.rfind(no_too));
    if (is.find(row) != std::string::npos && is.find(at) != std::string::npos && here != std::string::npos) {
      all.replace(from + is.find("no", here + 8), 2, "yes");
      (void)write_whole(file, all);
      break;
    }
    from = end + 1;
  }
  keep_own("to " + _posting.to + ": " + _posting.words), wake(asked.wake);
  say(Said::By::Terminal, "", "This is with " + _posting.to + ": " + harmless(_posting.words));
  return true;
}
std::string Terminal::one_line_of(const std::string& s) { return harmless(s); }

// ---- agents ----

Page Terminal::workers(int place) {
  const Arrangement& a = holds(place);
  const InPlace& in = _in[place];
  const std::string show = a.option(place, "show"), time = a.option(place, "time");
  Page page;
  if (_outbox.workers.empty()) {
    // The session knows whom it lets in, and who of them is there.
    int here = 0;
    for (const std::string& name : agents()) {
      const auto is = std::ranges::find_if(_people, [&](const Somebody& each) { return small(each.name) == small(name); });
      const Somebody p{name, "agent", is == _people.end() ? "" : is->held, is != _people.end() && is->here};
      if (show == "going" && !p.here) continue;
      here += p.here;
      PageRow r{.id = p.name, .sign = p.here ? "\xe2\x97\x8f" : "\xe2\x97\x8b", .tone = p.here ? Tone::Plain : Tone::Faint, .right = !p.held.empty() ? "held" : p.here ? "here" : "not here", .sign_tone = Tone::Good, .more = p.held, .name = p.name};
      if (p.name == in.chosen) r.deeds.push_back({"Enter", "Your letters with them", [this, place, n = p.name] { open_row(place, n); }}), r.deeds.push_back({"r", "Write to them", [this, n = p.name] { begin_line("post " + n + " "); }});
      page.rows.push_back(std::move(r));
    }
    page.count = here ? std::format("{} here", here) : "";
    page.calm = _stood.connected ? "No agent is let in yet. `add claude` lets one in that is called so, and `needs claude-code` gets one." : _stood.words;
    return page;
  }
  std::vector<const Worker*> all;
  int going = 0, older = 0, left = 0, wrong = 0;
  const auto fell = [](const Worker& w) { return w.state == "stopped" || w.state == "failed"; };
  const auto waits = [](const Worker& w) { return w.state == "paused" || w.state == "waits"; };
  const bool opened = in.open == the_rest;
  const std::int64_t now = now_is();
  for (const Worker& w : _outbox.workers) {
    going += w.goes();
    // Who works stands there, and who ended within the last hour; the others are one row, that opens.
    if (w.goes() || show == "all" || opened || (show == "recent" && now - moment_of(w.since) < 3600)) all.push_back(&w);
    else if (show != "going") ++older, left += waits(w), wrong += fell(w);
  }
  // First who works, then who did not come to an end, then who is done.
  const auto group = [&](const Worker& w) { return w.goes() ? 0 : fell(w) || waits(w) ? 1 : 2; };
  std::ranges::stable_sort(all, [&](const Worker* x, const Worker* y) { return group(*x) != group(*y) ? group(*x) < group(*y) : moment_of(x->since) > moment_of(y->since); });
  const bool job = a.option(place, "job") == "yes", here = in.view && (in.view->focused() || a.buttons);
  // The row that opens and shuts the others stands over them, so that one is there at once from either side.
  std::string others;
  for (const auto& [n, says] : {std::pair{older - left - wrong, "more are done"}, {left, "paused"}, {wrong, "did not end well"}})
    if (n) others += (others.empty() ? "" : ", ") + std::format("{} {}", n, says);
  bool said = !(older || opened);
  const auto say_rest = [&] {
    if (!std::exchange(said, true)) page.rows.push_back({.id = the_rest, .sign = opened ? "\xe2\x96\xbe" : "\xe2\x96\xb8", .words = opened ? "only those of the last hour" : others, .tone = Tone::Faint, .right = !(in.view && in.view->focused()) ? "" : opened ? "Enter shuts" : "Enter opens", .sign_tone = wrong && !opened ? Tone::Bad : left && !opened ? Tone::Ask : Tone::Faint});
  };
  for (const Worker* w : all) {
    if (page.rows.size() == std::size_t(a.number(place, "most"))) break;
    if (opened && group(*w) == 2) say_rest();
    const bool chosen = w->name == in.chosen && here, bad = fell(*w), waiting = waits(*w);
    PageRow r;
    r.id = w->name, r.sign = w->goes() ? "\xe2\x97\x8f" : bad ? "\xc3\x97" : waiting ? "\xe2\x80\x96" : "\xe2\x9c\x93";
    r.sign_tone = w->goes() ? Tone::Good : bad ? Tone::Bad : waiting ? Tone::Ask : Tone::Faint;
    r.name = w->name, r.words = job ? w->job : "", r.tone = w->goes() ? Tone::Strong : Tone::Faint, r.rows = chosen || w->goes() ? 0 : 1, r.right = when(time, moment_of(w->since));
    if (chosen) r.tone = Tone::Strong, r.more = (w->words.empty() ? (job ? "" : w->job) : (w->goes() ? "" : w->state + ": ") + w->words);
    page.rows.push_back(std::move(r));
  }
  say_rest();
  page.count = going ? std::format("{} going", going) : "none is going now";
  page.calm = "Nobody works for you now.";
  return page;
}

// ---- letters ----

Page Terminal::mail(int place) {
  const Arrangement& a = holds(place);
  InPlace& in = _in[place];
  Page page;
  const bool theirs = a.option(place, "from") != "all";
  const std::string time = a.option(place, "time");
  int fresh = 0;
  for (auto l = _mail.rbegin(); l != _mail.rend(); ++l) {
    const bool mine = small(l->from) == small(_settings.name);
    if (mine && theirs) continue;
    const bool is_new = !mine && l->n > _mail_seen;
    fresh += is_new;
    if (page.rows.size() >= std::size_t(a.number(place, "show"))) continue;
    const std::string id = std::to_string(l->n);
    const bool chosen = id == in.chosen && in.view && in.view->focused(), open = page.rows.empty() && a.option(place, "newest") == "whole";
    PageRow r;
    r.id = id, r.sign = is_new ? "\xe2\x97\x8f" : "", r.sign_tone = Tone::Ask, r.name = (mine ? "you to " + l->to : l->from) + (l->about.empty() ? "" : ", " + l->about) + ":", r.words = l->text;
    r.dressed = true, r.theirs = !mine, r.rows = open ? 0 : a.number(place, "rows"), r.tone = is_new || chosen || open ? Tone::Strong : Tone::Faint, r.right = when(time, l->at);
    if (chosen && !mine) r.deeds.push_back({"r", "Answer", [this, to = l->from, about = l->about] { begin_line("post " + to + (about.empty() || about.find(' ') != std::string::npos ? "" : " --about " + about) + " "); }});
    if (chosen) r.deeds.push_back({"Enter", "Open it", [this, n = l->n] { open_letter(n); }}), r.deeds.push_back({"c", "Copy it", [words = l->text] { copy_words(words); }});
    page.rows.push_back(std::move(r));
  }
  if (!page.rows.empty()) page.deeds.push_back({"/", "Find one", [this] { find_letters(); }});
  if (in.view && in.view->focused() && in_sight(in)) _mail_seen = _mail_next; // they stand before the person now
  page.count = fresh ? std::format("{} new", fresh) : "", page.loud = fresh > 0;
  page.calm = _stood.connected ? "No letters yet. Whoever writes to you stands here, and what you type as a sentence goes to your agent." : _stood.words;
  return page;
}

// ---- how it stands ----

Page Terminal::how_it_is(int place) {
  const Arrangement& a = holds(place);
  const InPlace& in = _in[place];
  Page page;
  if (!_stood.connected) {
    PageRow r{.sign = "\xe2\x97\x8b", .words = _stood.words, .tone = Tone::Ask, .sign_tone = Tone::Ask};
    if (_stood.words == "no session is up here") r.deeds.push_back({"s", "Start it", [this] { then_kit("start", {"start"}); }, true});
    page.rows.push_back(std::move(r));
  } else if (_status) {
    const std::int64_t since = moment_of(text(*_status, "started"));
    page.rows.push_back({.sign = "\xe2\x97\x8f", .words = "the session is up", .right = clock(since, now_is()), .sign_tone = Tone::Good});
    if (yes(*_status, "developer")) page.rows.push_back({.sign = "!", .words = "it asks nobody before something runs (developer mode)", .tone = Tone::Ask, .sign_tone = Tone::Ask});
    int trouble = 0;
    for (const loom::Cell& c : list(*_status, "pieces")) {
      const loom::Value& p = *c.as_message();
      const std::string wrong = one_line_of(text(p, "trouble"));
      trouble += !wrong.empty();
      if (wrong.empty() && a.option(place, "open") != "yes") continue;
      const std::string name = text(p, "name"), id = an_app + name;
      const std::string how = !yes(p, "shown") ? "put away" : yes(p, "paused") ? "paused" : yes(p, "rests") ? "rests" : "open", making = yes(p, "watched") ? watched(text(p, "file")) : "";
      page.rows.push_back({.id = id, .sign = wrong.empty() ? "\xc2\xb7" : "\xc3\x97", .words = one_line_of(name), .right = how + making + (a.option(place, "steps") == "yes" ? std::format(", step {}", whole(p, "step")) : ""), .rows = 1, .sign_tone = wrong.empty() ? Tone::Faint : Tone::Bad, .more = wrong});
      if (id == in.chosen && in.view && (in.view->focused() || a.buttons)) {
        page.rows.back().deeds.push_back({"Enter", "Bring it to the front", [this, place, id] { open_row(place, id); }});
        if (is_a_text(name)) page.rows.back().deeds.push_back({"e", "Open it, and change it", [this, name] { open_app(name, ""); }});
      }
    }
    if (!_live_all.empty()) {
      std::vector<std::string> of = _live_all;
      std::ranges::sort(of);
      const auto same = std::ranges::unique(of);
      of.erase(same.begin(), same.end());
      std::string names;
      for (const std::string& each : of) names += (names.empty() ? "" : ", ") + one_line_of(each);
      page.rows.push_back({.sign = "\xe2\x97\x8f", .words = std::format("changed live: {}, in {}", _live_all.size(), names), .tone = Tone::Ask, .deeds = {{"l", "Show it", [this, name = _live_all.back()] { live(name); }}}, .sign_tone = Tone::Ask});
    }
    if (list(*_status, "pieces").empty()) page.rows.push_back({.sign = "\xc2\xb7", .words = "no application is open", .tone = Tone::Faint});
    page.count = trouble ? std::format("{} in trouble", trouble) : "", page.loud = trouble > 0;
    if (a.option(place, "guests") == "yes") {
      std::string here;
      for (const loom::Cell& g : list(*_status, "guests"))
        if (small(g.as_text()) != small(_settings.name)) here += (here.empty() ? "" : ", ") + g.as_text();
      page.rows.push_back({.sign = "\xc2\xb7", .words = here.empty() ? "nobody else is here" : "here too: " + here, .tone = here.empty() ? Tone::Faint : Tone::Plain});
    }
  } else page.calm = "one moment";
  if (_waiting > 0) page.rows.push_back({.sign = "!", .words = std::format("{} for your answer, in the session's own dialog", _waiting == 1 ? "one thing waits" : std::to_string(_waiting) + " things wait"), .tone = Tone::Ask, .sign_tone = Tone::Ask});
  if (a.option(place, "now") == "yes" && !_outbox.now.empty()) {
    page.rows.push_back({.sign = "\xe2\x96\xb8", .words = _outbox.now, .right = when("ago", moment_of(_outbox.now_since)), .theirs = true, .sign_tone = Tone::Good});
    for (const std::string& next : _outbox.next) page.rows.push_back({.sign = "\xe2\x96\xb9", .words = "then: " + next, .tone = Tone::Faint, .theirs = true});
  }
  return page;
}

} // namespace terminal
