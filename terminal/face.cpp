// The terminal's places: how the window is split, what stands in each, and what a key or a click does there. How a page is
// drawn is in place_view.cpp, where its rows come from in outbox.cpp and in the session's answers.

#include "line_words.hpp"
#include "otherwise.hpp"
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
std::int64_t now_is() { return std::int64_t(std::time(nullptr)); }
std::string when(const std::string& how, std::int64_t moment) { return how == "none" ? "" : how == "clock" ? clock(moment, now_is()) : ago(moment, now_is()); }
} // namespace

// ---- the arrangements, one for the strip and one for the whole screen, each a file ----

/// `face`: what there is; `face reading`: that one. It is written into the file, where it can be made one's own.
void Terminal::face(const std::string& name) {
  if (name.empty()) {
    std::string out = _full ? "The whole screen can stand so:\n" : "Over the whole screen (" + _keys.of("full") + ") it can stand so:\n";
    for (const Face& f : faces()) out += std::format("  face {:<9} {}\n", f.name, f.says);
    return say(Said::By::Terminal, "", out + "Or as you make it: `keys` says how a place is split, sized and closed. It is kept in " + utf8(arrangement_file(true)));
  }
  const auto& all = faces();
  const auto is = std::ranges::find_if(all, [&](const Face& f) { return small(name) == f.name; });
  if (is == all.end()) return say(Said::By::Trouble, "", "There is none called that. `face` lists them.");
  const bool buttons = _arranged[true].is.buttons;
  if (!_full) toggle_full();
  Arrangement& a = arrangement();
  a = Arrangement::from_text(is->rows, "", nullptr), a.buttons = buttons, _alone = 0;
  while (!_in.empty()) _in.begin()->second.view->remove(), _in.erase(_in.begin()); // the numbers begin anew
  set_up_places(), keep_arrangement(), go_to(a.you());
}

fs::path Terminal::arrangement_file(bool full) const { return Place::here().own() / "faces" / (full ? "full.txt" : "strip.txt"); }

void Terminal::read_arrangements(bool first) {
  for (const bool full : {false, true}) {
    const fs::path file = arrangement_file(full);
    std::error_code none;
    const auto t = fs::last_write_time(file, none);
    const auto stamp = none ? fs::file_time_type{} : t;
    Arranged& it = _arranged[full];
    if (!first && stamp == it.stamp) continue;
    it.stamp = stamp;
    std::vector<std::string> troubles;
    it.is = none ? (full ? Arrangement::usual() : Arrangement()) : Arrangement::from_text(whole_file(file), "faces/" + utf8(file.filename()), &troubles);
    for (const std::string& each : troubles) say(Said::By::Trouble, "faces", each);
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
      _answered[text_of("question")] = {text_of("answer"), text_of("asked"), text_of("since")};
    }
}

void Terminal::keep_arrangement() {
  const fs::path file = arrangement_file(_full);
  Arranged& it = _arranged[_full];
  if (!write_text(file, it.is.to_text(about_file[_full]))) return say(Said::By::Trouble, "faces", utf8(file) + " could not be written, so this is so for now only");
  std::error_code none;
  it.stamp = fs::last_write_time(file, none);
}

/// A view for each place that has something of WeaverOS's own in it. Those that stay keep what was chosen in them.
void Terminal::set_up_places() {
  const Arrangement& a = arrangement();
  for (auto it = _in.begin(); it != _in.end();)
    if (it->first == over_all) ++it; // it lies over whatever there is
    else if (!a.has(it->first) || a.what(it->first) == "you" || it->second.full != _full) {
      const bool had = it->second.view->focused();
      it->second.view->remove();
      it = _in.erase(it);
      if (had) _line->focus();
    } else ++it;
  for (const auto& p : a.boxes({0, 0, 1000, 1000}, 0)) {
    if (a.what(p.place) == "you" || _in.contains(p.place)) continue;
    InPlace& in = _in[p.place];
    in.full = _full;
    in.view = &_places->add<PlaceView>();
    in.view->on_choose = [this, place = p.place](const std::string& id) { choose_row(place, id); };
    in.view->on_clicked_in = [this] { _pages_old = true; };
    in.view->not_mine = [this](const Stroke& s) { return _keys.wants(s); };
  }
  _pages_old = true;
}

int Terminal::at_place() const {
  for (const auto& [place, in] : _in)
    if (in.view->focused()) return place;
  return arrangement().you();
}
void Terminal::go_to(int place) {
  if (_alone && _alone != place) _alone = 0; // one that has the keys is in sight
  if (const auto at = _in.find(place); at != _in.end()) at->second.view->focus();
  else if (_front < 0) _line->focus();
  else // a program has the keys, once nothing of ours has
    for (const auto& [_, in] : _in)
      if (in.view->focused()) _places->focus();
  _pages_old = true;
}

std::vector<std::pair<Component*, Rectangle>> Terminal::lay_places(const Rectangle& room) {
  const double between = std::round(11 * _larger);
  std::vector<std::pair<Component*, Rectangle>> out;
  _places->lines.clear();
  if (const auto help = _in.find(over_all); help != _in.end()) {
    // Over all of them: they are there still, and out of sight.
    const Rectangle away{room.x, room.bottom() + 5000, 10, 10};
    for (const auto& p : arrangement().boxes(room, between))
      if (arrangement().what(p.place) == "you") out.emplace_back(_you, away);
      else if (const auto at = _in.find(p.place); at != _in.end()) out.emplace_back(at->second.view, away);
    out.emplace_back(help->second.view, room);
    return out;
  }
  if (!arrangement().has(_alone)) _alone = 0;
  for (auto p : arrangement().boxes(room, between)) {
    if (_alone && p.place != _alone) p.box = {room.x, room.bottom() + 5000, 10, 10}; // it is there still, and out of sight
    else if (_alone) p.box = room;
    const Rectangle& b = p.box;
    if (_alone) {
      if (arrangement().what(p.place) == "you") _you_box = b, out.emplace_back(_you, b);
      else if (const auto at = _in.find(p.place); at != _in.end()) out.emplace_back(at->second.view, b);
      continue;
    }
    if (b.right() < room.right() - 2) _places->lines.push_back({std::round(b.right() + between / 2), b.y, 1, b.height});
    if (b.bottom() < room.bottom() - 2) _places->lines.push_back({b.x, std::round(b.bottom() + between / 2), b.width, 1});
    if (arrangement().what(p.place) == "you") _you_box = b, out.emplace_back(_you, b);
    else if (const auto at = _in.find(p.place); at != _in.end()) out.emplace_back(at->second.view, b);
  }
  return out;
}

/// What the list of actions has for places. Whether one of them was meant.
bool Terminal::places_hear(const std::function<bool(const char*)>& wanted, const std::vector<Stroke>& strokes) {
  Arrangement& a = arrangement();
  const int here = at_place();
  const auto split = [&](bool down) {
    const int made = a.split(here, down, "choose");
    if (made < 0) return say(Said::By::Terminal, "", std::format("A window has {} places at most.", Arrangement::most));
    set_up_places(), keep_arrangement(), go_to(made);
  };
  if (here == over_all && (wanted("split-right") || wanted("split-down"))) return true; // there is nothing to split
  if (wanted("split-right")) return split(false), true;
  if (wanted("split-down")) return split(true), true;
  if (wanted("buttons")) return a.buttons = !a.buttons, keep_arrangement(), _pages_old = true;
  if (a.count() < 2 || here == over_all) return false;
  if (wanted("alone")) return _alone = _alone ? 0 : here, true;
  for (const auto& [go, line, way] : {std::tuple{"go-left", "line-left", Way::Left}, {"go-right", "line-right", Way::Right}, {"go-up", "line-up", Way::Up}, {"go-down", "line-down", Way::Down}}) {
    if (wanted(go)) {
      if (const int to = a.beside(here, way); to >= 0) go_to(to);
      return true;
    }
    if (wanted(line)) return (void)(a.move_line(here, way, 3) && (keep_arrangement(), true)), true;
  }
  if (wanted("close-place")) return close_place(here), true;
  // Alt+1 and on: by the number that stands at its title.
  if (const auto& chords = _keys.chords("to-place"); !chords.empty())
    for (const Stroke& s : strokes)
      if (!s.again && s.key >= Key::Num1 && s.key <= Key::Num9) {
        Chord c = chords.front();
        c.key = s.key;
        const auto all = a.boxes({0, 0, 1000, 1000}, 0);
        if (const std::size_t n = std::size_t(int(s.key) - int(Key::Num1)); c.is(s) && n < all.size()) return go_to(all[n].place), true;
      }
  return false;
}

void Terminal::close_place(int place) {
  Arrangement& a = arrangement();
  if (a.what(place) == "you") return say(Said::By::Terminal, "", "This is where you type, and it stays. Another place is closed from there.");
  const int next = a.beside(place, Way::Left) >= 0 ? a.you() : a.you();
  if (!a.close(place)) return;
  set_up_places(), keep_arrangement(), go_to(next);
}

void Terminal::choose_row(int place, const std::string& id) {
  InPlace& in = _in[place];
  if (in.chosen == id) in.open = in.open == id ? "" : id;
  in.chosen = id;
  go_to(place);
}

/// The keys of a place that has them: its rows are gone through, and each thing that can be done has its letter.
void Terminal::place_hears(int place, const std::vector<Stroke>& strokes) {
  InPlace& in = _in[place];
  const Page& page = in.view->page();
  std::vector<std::string> ids;
  for (const PageRow& r : page.rows)
    if (!r.id.empty()) ids.push_back(r.id);
  for (const Stroke& s : strokes) {
    if (s.ctrl || s.alt) continue;
    if ((s.key == Key::Up || s.key == Key::Down) && !ids.empty()) {
      const auto at = std::ranges::find(ids, in.chosen);
      const std::ptrdiff_t now = at == ids.end() ? -1 : at - ids.begin();
      in.chosen = ids[std::size_t(std::clamp<std::ptrdiff_t>(now + (s.key == Key::Up ? -1 : 1), 0, std::ptrdiff_t(ids.size()) - 1))], in.open.clear();
      _pages_old = true;
    }
    if (s.key == Key::PageUp || s.key == Key::PageDown) in.view->body().scroll_to(in.view->body().scrolled() + Vector2{0, (s.key == Key::PageUp ? -0.85 : 0.85) * in.view->body().box().height});
    if (s.again) continue;
    if (s.key == Key::Escape) {
      _pages_old = true;
      if (in.settings) in.settings = false;
      else if (!in.open.empty()) in.open.clear();
      else return go_to(arrangement().you());
      continue;
    }
    if ((s.key == Key::Enter || s.key == Key::PadEnter) && !in.chosen.empty()) return in.open = in.open == in.chosen ? "" : in.chosen, void(_pages_old = true);
    if (s.typed.size() != 1) continue;
    // What came under the finger just now was not meant: the key was on its way before it stood there.
    // But what was just answered can be taken back at once.
    const std::string mark = small(s.typed);
    if (Clock::now() - in.changed < unread && mark != "u") return;
    const bool just_answered = Clock::now() - in.answered < unread && mark != "u";
    for (const PageRow& r : page.rows)
      if (!r.mark.empty() && r.mark == mark) return choose_row(place, r.id), void(_pages_old = true);
    const auto among = [&](const std::vector<Deed>& deeds) {
      const auto is = std::ranges::find(deeds, mark, &Deed::mark);
      if (is == deeds.end() || !is->act) return false;
      const auto act = is->act; // the page may be another once it is done
      return act(), _pages_old = true;
    };
    for (const PageRow& r : page.rows)
      if ((r.id.empty() || r.id == in.chosen) && !just_answered && among(r.deeds)) return;
    (void)among(page.deeds);
    return; // one letter does one thing, whatever came with it
  }
}

void Terminal::toggle_full() {
  _full = !_full, set_up_places(), go_to(arrangement().you());
  _panel->opens(opening());
}

/// In the strip nothing stands there, unless it has buttons: it is what it was.
void Terminal::draw_head() {
  const bool in_tab = _front >= 0 && at_place() == arrangement().you(), buttons = arrangement().buttons;
  const std::string is = !_full && !buttons ? "" : std::string(buttons ? "b" : "r") + (in_tab ? "t" : "") + (_full ? "f" : "") + _keys.of("otherwise") + _keys.of("buttons") + _keys.of("full") + std::format("{}", _larger);
  if (is == _bar_is) return;
  _bar_is = is, _bar->clear();
  if (is.empty()) return;
  _bar->spacing((buttons ? 8 : 18) * _larger);
  std::vector<Deed> deeds;
  const auto add = [&](const char* id, std::string name, std::function<void()> act) {
    if (const std::string key = _keys.of(id, in_tab); !key.empty() || buttons) deeds.push_back({key, std::move(name), std::move(act)});
  };
  add("otherwise", action_named("otherwise")->name, [this] { ask_otherwise(); });
  add("buttons", buttons ? "Rows" : "Buttons", [this] { arrangement().buttons = !arrangement().buttons, keep_arrangement(), _pages_old = true; });
  if (buttons) add("split-right", action_named("split-right")->name, [this] {
      if (const int made = arrangement().split(at_place(), false, "choose"); made >= 0) set_up_places(), keep_arrangement(), go_to(made);
    });
  add("full", _full ? "Strip" : "Full screen", [this] { toggle_full(); });
  add_deeds(*_bar, deeds, buttons, [] { return true; }, [this] { go_to(at_place()); });
}

// ---- what somebody would have otherwise ----

void Terminal::ask_otherwise() {
  std::int64_t x = 0, y = 0;
  _panel->where(&x, &y);
  const auto screens = _panel->screens();
  const auto on = std::ranges::find_if(screens, [&](const Rectangle& r) { return r.contains({double(x), double(y)}); });
  const int at = at_place();
  AsItWas was;
  was.look = arrangement().buttons ? "with buttons" : "in rows";
  was.window = std::format("{}, {:.0f} by {:.0f}", _full ? "over the whole screen" : "as a strip", width(), height()) + (screens.size() > 1 && on != screens.end() ? std::format(", on screen {}", on - screens.begin() + 1) : "");
  was.where = at != arrangement().you() ? (at == over_all ? "Help" : widget_named(arrangement().what(at))->name) : _front >= 0 ? "the program " + _tabs[std::size_t(_front)].pane->name() : "your line";
  if (!Place::unseen) was.picture = _panel->picture();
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
  const bool busy = _updates < 3 || (_help && _help->room.talk && (!_help->room.made || _help->room.runs())) || !card.empty() || _next || _before || _closing || !_todo.empty() || !_errands.empty() || !_given.empty() || _letters_since || !_asked.empty() ||
                    std::ranges::any_of(_tabs, [](const Tab& t) { return !t.shown || t.lines.has_value(); });
  const bool still = !busy && now - _stirred > std::chrono::seconds(3);
  rests = _line->asleep = still;
  if (!_beat) {
    _beat = std::make_unique<Beat>();
    _beat->thread = std::jthread([beat = _beat.get(), wake = waker()](std::stop_token over) {
      std::unique_lock lock(beat->m);
      while (!beat->over.wait_for(lock, over, std::chrono::seconds(3), [&] { return over.stop_requested(); }))
        if (beat->beats) wake.wake();
    });
  }
  _beat->beats = still;
}

// ---- where the rows come from ----

void Terminal::look_at_places(double dt) {
  const Arrangement& a = arrangement();
  _sources += dt, _paged += dt;
  if (_in.empty()) return;
  const auto shown = [&](const char* what) { return std::ranges::any_of(_in, [&](const auto& each) { return each.first != over_all && a.what(each.first) == what; }); };
  if (_sources > 1) {
    _sources = 0;
    if (const std::string folder = _options.words("outbox"); !folder.empty()) {
      std::array<fs::file_time_type, 2> stamps{};
      std::error_code none;
      for (std::size_t i = 0; i < 2; ++i)
        if (const auto t = fs::last_write_time(path_of(folder) / (i ? "questions.json" : "status.json"), none); !none) stamps[i] = t;
      if (stamps != _outbox_stamps || folder != _outbox_at) _outbox_stamps = stamps, _outbox_at = folder, _outbox = read_outbox(path_of(folder)), _pages_old = true;
    } else if (!_outbox_at.empty()) _outbox_at.clear(), _outbox = {}, _pages_old = true;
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
      if (shown("status")) ask("living.desk", "living.AskStatus", 1, Asked::Why::Status, _status_ask, 3, _status_since, [](loom::Value&) {});
      if (shown("agents") || shown("status")) ask("living.desk", "living.Who", 1, Asked::Why::People, _people_ask, 4, _people_since, [](loom::Value& v) { v.set("name", loom::Cell::text("")); });
      if (shown("letters")) ask("living.mail", "living.mail.Take", 1, Asked::Why::Mail, _mail_ask, 3, _mail_since, [&](loom::Value& v) {
          v.set("since", loom::Cell::integer(_mail_next)).set("about", loom::Cell::text("")).set("tag", loom::Cell::integer(0));
        });
    }
  }
  send_answers(false);
  if (const auto help = _in.find(over_all); help != _in.end() && _help->pointed != help->second.view->pointed()) _help->pointed = help->second.view->pointed(), _pages_old = true;
  if (!_pages_old && _paged < 1) return; // the times beside things go on by themselves
  if (_in.begin()->second.view->pressed()) return void(_pages_old = true); // once it is let go
  _pages_old = false, _paged = 0;
  int n = 0;
  auto all = a.boxes({0, 0, 1000, 1000}, 0);
  if (_in.contains(over_all)) all.assign(1, {over_all, {}}); // the others are out of sight
  for (const auto& p : all) {
    ++n;
    const auto at = _in.find(p.place);
    if (at == _in.end()) continue;
    InPlace& in = at->second;
    Page page = page_of(p.place);
    // What is chosen stays so, and where it is gone the one that took its place is.
    std::vector<std::string> ids;
    for (const PageRow& r : page.rows)
      if (!r.id.empty()) ids.push_back(r.id);
    if (std::ranges::find(ids, in.chosen) == ids.end()) {
      const auto was = std::ranges::find(in.ids, in.chosen);
      in.chosen = ids.empty() ? "" : ids[std::min<std::size_t>(was == in.ids.end() ? 0 : std::size_t(was - in.ids.begin()), ids.size() - 1)];
      page = page_of(p.place);
    }
    if (ids != in.ids && !in.ids.empty()) in.changed = Clock::now(); // rows came or went under who looks at them
    in.ids = std::move(ids);
    const bool buttons = a.buttons;
    const std::string way = _keys.of("to-place");
    in.view->show(std::move(page), in.view->focused() || p.place == over_all || a.what(p.place) == "decisions" || (buttons && in.view->hovered()) ? in.chosen : "", way.empty() || p.place == over_all ? "" : way.substr(0, way.size() - 1) + std::to_string(n), buttons);
    if (p.place == over_all) _help->down = false;
  }
}

Page Terminal::page_of(int place) {
  if (place == over_all) return help_page();
  const Arrangement& a = arrangement();
  InPlace& in = _in[place];
  const std::string& what = a.what(place);
  const WidgetKind* kind = widget_named(what);
  Page page;
  if (in.settings) page = settings_of(place);
  else if (what == "decisions") page = decisions(place);
  else if (what == "agents") page = workers(place);
  else if (what == "letters") page = mail(place);
  else if (what == "status") page = how_it_is(place);
  else page = choose(place);
  if (page.title.empty()) page.title = kind ? kind->name : what;
  if (what == "choose") return page.deeds.push_back({"x", "Close it", [this, place] { close_place(place); }}), page;
  if (kind && !kind->options.empty()) page.deeds.push_back({"o", in.settings ? "Back" : "Options", [&in] { in.settings = !in.settings; }});
  page.deeds.push_back({"w", "Something else here", [this, place, &in] { arrangement().put(place, "choose"), in.settings = false, in.chosen.clear(), keep_arrangement(); }});
  page.deeds.push_back({"x", "Close it", [this, place] { close_place(place); }});
  return page;
}

Page Terminal::choose(int place) {
  Page page;
  page.title = "What is to stand here?";
  PageRow row;
  static constexpr const char* marks = "asdfghjkl";
  int n = 0;
  for (const WidgetKind& k : widget_kinds())
    if (std::string(k.id) != "you" && std::string(k.id) != "choose")
      row.deeds.push_back({std::string(1, marks[n++]), k.name, [this, place, id = std::string(k.id)] { arrangement().put(place, id), keep_arrangement(); }, false, k.says});
  page.rows.push_back(std::move(row));
  return page;
}

Page Terminal::settings_of(int place) {
  const Arrangement& a = arrangement();
  const WidgetKind* kind = widget_named(a.what(place));
  Page page;
  page.title = std::string(kind->name) + ": options";
  PageRow row;
  row.words = "Each letter takes the next of what it can be. It is written into " + utf8(arrangement_file(_full).filename()) + ".", row.tone = Tone::Faint;
  char mark = 'a';
  for (const WidgetOption& o : kind->options) {
    const std::string is = a.option(place, o.name);
    std::string may;
    for (const std::string& each : o.one_of) may += (may.empty() ? "" : " \xc2\xb7 ") + (each == is ? "[" + each + "]" : each);
    row.deeds.push_back({std::string(1, mark), std::string(o.name) + ": " + is, [this, place, name = std::string(o.name), all = o.one_of, is] {
                           const auto at = std::ranges::find(all, is);
                           arrangement().set(place, name, all[at == all.end() || at + 1 == all.end() ? 0 : std::size_t(at + 1 - all.begin())]), keep_arrangement();
                         }, false, std::string(o.says) + ". " + may});
    if (++mark == 'o') ++mark; // which goes back
  }
  page.rows.push_back(std::move(row));
  return page;
}

// ---- decisions ----

Page Terminal::decisions(int place) {
  const Arrangement& a = arrangement();
  InPlace& in = _in[place];
  Page page;
  if (_waiting > 0) page.rows.push_back({.sign = "!", .words = std::format("The session asks you about {}, in its own dialog. Only there it is decided.", _waiting == 1 ? "one thing" : std::to_string(_waiting) + " things"), .tone = Tone::Ask, .sign_tone = Tone::Ask});
  std::vector<const Question*> open;
  for (const Question& q : _outbox.questions)
    if (!q.answered && !q.done) open.push_back(&q);
  const std::string first = a.option(place, "first");
  if (first != "old") std::ranges::stable_sort(open, std::greater{}, [](const Question* q) { return moment_of(q->since); });
  std::ranges::stable_sort(open, {}, [&](const Question* q) { return q->alert ? 0 : first == "urgent" && !q->blocks.empty() ? 1 : 2; }); // what something waits for goes first
  const std::string who = _outbox.who.empty() ? "your agent" : _outbox.who, why = a.option(place, "why");
  int n = 0, left = 0, at = 0;
  for (const Question* q : open) {
    const auto given = std::ranges::find(_given, q->id, [](const Given& g) { return g.q.id; });
    const auto sent = _answered.find(q->id);
    const bool pending = given != _given.end(), gone = !pending && sent != _answered.end() && sent->second.asked == q->ask && sent->second.since == q->since;
    left += !pending && !gone;
    if (gone && a.option(place, "answered") == "no") continue;
    if (++n > a.number(place, "show")) continue;
    PageRow r;
    r.id = q->id, r.mark = n < 10 ? std::to_string(n) : "", r.unmarked = n > 9, r.sign = q->alert ? "!" : "?", r.sign_tone = q->alert || !q->blocks.empty() || q->id == in.chosen ? Tone::Ask : Tone::Faint, r.words = q->ask, r.right = q->n ? about_of(*q) : "", r.theirs = true;
    const bool chosen = q->id == in.chosen;
    if (chosen) at = n;
    r.rows = chosen ? 0 : a.number(place, "rows"), r.tone = chosen ? Tone::Strong : Tone::Plain;
    if (!q->why.empty() && (why == "all" || (why == "chosen" && chosen))) r.more = q->why;
    if (chosen && !q->blocks.empty()) r.more = "It holds up: " + q->blocks + (r.more.empty() ? "" : "\n" + r.more);
    if (pending) {
      const auto seconds = std::max<std::int64_t>(1, std::chrono::ceil<std::chrono::seconds>(given->until - Clock::now()).count());
      r.sign = "\xe2\x9c\x93", r.sign_tone = Tone::Good, r.more = (given->wrong.empty() ? "You answer: " : "NOT SENT, " + given->wrong + ": ") + given->words; r.more_good = true;
      r.deeds.push_back({"u", "Take it back", [this, id = q->id] { std::erase_if(_given, [&](const Given& g) { return g.q.id == id; }); }, false,
                         given->sent ? "it is on its way" : given->wrong.empty() ? std::format("it goes to {} in {} s", who, seconds) : "or leave it: it is tried again"});
    } else if (gone) r.sign = "\xe2\x9c\x93", r.sign_tone = Tone::Good, r.tone = Tone::Faint, r.more = "You answered: " + sent->second.words + ". " + who + " has not said yet that it was heard.", r.rows = 1;
    else if (chosen) {
      for (std::size_t c = 0; c < q->choices.size(); ++c)
        r.deeds.push_back({std::string(1, char('a' + c)), q->choices[c], [this, q = *q, c, place] { give(q, answer_of(q, c), place); }, q->choices[c] == q->would, q->choices[c] == q->would ? "(" + who + " would)" : ""});
      if (q->choices.empty() && q->alert) r.deeds.push_back({"a", "Seen", [this, q = *q, place] { give(q, answer_of(q, 0), place); }, true});
      if (q->choices.size() < 9) r.deeds.push_back({"i", "In your own words", [this, q = *q, who] { begin_line("post " + who + " --about " + about_of(q) + " " + (q.n ? about_of(q) + ": " : "")); }, q->choices.empty() && !q->alert});
    }
    page.rows.push_back(std::move(r));
  }
  page.count = !left ? "" : at && n > 1 ? std::format("{} of {}", at, n) : std::format("{} open", left), page.loud = left > 0 || _waiting > 0;
  if (n > a.number(place, "show")) page.rows.push_back({.words = std::format("and {} more", n - a.number(place, "show")), .tone = Tone::Faint});
  page.calm = !_outbox.wrong.empty() ? _outbox.wrong : _outbox.there ? "Nothing waits for a word of yours." :
              "Nothing waits here. When an agent of yours keeps what it asks in a folder, name that in your file: `config open`, `outbox = ...`.";
  return page;
}

/// It is on its way with that one key, as nobody looks for a second one; and for some seconds it can be taken back.
void Terminal::give(const Question& q, const std::string& words, int place) {
  if (std::ranges::any_of(_given, [&](const Given& g) { return g.q.id == q.id; })) return;
  _given.push_back({q, words, Clock::now() + take_back_for, false, ""});
  _in[place].answered = Clock::now(); // the same letter, pressed once more, is not for the next one
}

void Terminal::send_answers(bool at_once) {
  for (Given& g : _given) {
    if (g.sent || (!at_once && Clock::now() < g.until)) continue;
    const auto shape = _link && _stood.connected ? _link->shape("living.mail.Post", 1) : nullptr;
    if (!shape || _outbox.who.empty()) {
      g.wrong = _outbox.who.empty() ? "nobody says who asks" : "the session is not there", g.until = Clock::now() + std::chrono::seconds(3), _pages_old = true;
      continue;
    }
    loom::Value v(shape);
    v.set("to", loom::Cell::text(_outbox.who)).set("about", loom::Cell::text(about_of(g.q))).set("text", loom::Cell::text(g.words)).set("tag", loom::Cell::integer(0));
    _asked[_link->ask({"living.mail"}, v)] = {g.q.id, nullptr, Asked::Why::Answer, {_outbox.who}};
    g.sent = true, _pages_old = true;
  }
}

/// A line for the person to go on with. What stood there comes back after it.
void Terminal::begin_line(const std::string& line) {
  if (_front >= 0) to_front(-1);
  put(line, {"", "", line}), go_to(arrangement().you());
}

/// An answer of the session's that a place wants. False: it was asked for by somebody else.
bool Terminal::place_heard(const Arrival& a, const Asked& asked) {
  using Why = Asked::Why;
  const bool good = a.kind == Arrival::Kind::Answer && a.value;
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
      _mail.push_back({whole(l, "n"), harmless(text(l, "from")), harmless(text(l, "to")), harmless(text(l, "about")), harmless(text(l, "text"), true), moment_of(text(l, "at"))});
    }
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
  if (asked.why != Why::Answer) return false;
  const auto g = std::ranges::find(_given, asked.label, [](const Given& each) { return each.q.id; });
  if (g == _given.end()) return true;
  _pages_old = true;
  if (good && yes(*a.value, "ok")) {
    _answered[g->q.id] = {g->words, g->q.ask, g->q.since};
    // Also for a terminal that begins anew before the agent has said that it was heard.
    std::ofstream(Place::here().own() / "answers.jsonl", std::ios::binary | std::ios::app)
        << row_of_words({{"at", living::local_time()}, {"question", g->q.id}, {"to", _outbox.who}, {"answer", g->words}, {"asked", g->q.ask}, {"since", g->q.since}}) << "\n";
    keep_own("answered " + _outbox.who + ": " + g->words), wake(asked.wake);
    say(Said::By::Terminal, "", "Your answer is with " + _outbox.who + ": " + g->words);
    _given.erase(g);
  } else {
    g->sent = false, g->until = Clock::now() + std::chrono::seconds(20);
    g->wrong = good ? one_line_of(text(*a.value, "words")) : one_line_of(a.words);
  }
  return true;
}
std::string Terminal::one_line_of(const std::string& s) { return harmless(s); }

// ---- agents ----

Page Terminal::workers(int place) {
  const Arrangement& a = arrangement();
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
      if (p.name == in.chosen) r.deeds.push_back({"r", "Write to them", [this, n = p.name] { begin_line("post " + n + " "); }});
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
  constexpr const char* rest = "\x01the rest";
  const bool opened = in.open == rest;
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
    if (!std::exchange(said, true)) page.rows.push_back({.id = rest, .sign = opened ? "\xe2\x96\xbe" : "\xe2\x96\xb8", .words = opened ? "only those of the last hour" : others, .tone = Tone::Faint, .right = !(in.view && in.view->focused()) ? "" : opened ? "Enter shuts" : "Enter opens", .sign_tone = wrong && !opened ? Tone::Bad : left && !opened ? Tone::Ask : Tone::Faint});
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
  const Arrangement& a = arrangement();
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
    const bool chosen = id == in.chosen && in.view && in.view->focused(), open = in.open == id || (page.rows.empty() && a.option(place, "newest") == "whole");
    PageRow r;
    r.id = id, r.sign = is_new ? "\xe2\x97\x8f" : "", r.sign_tone = Tone::Ask, r.name = (mine ? "you to " + l->to : l->from) + (l->about.empty() ? "" : ", " + l->about) + ":", r.words = l->text;
    r.theirs = !mine, r.rows = open ? 0 : a.number(place, "rows"), r.tone = is_new || chosen || open ? Tone::Strong : Tone::Faint, r.right = when(time, l->at);
    if (chosen && !mine) r.deeds.push_back({"r", "Answer", [this, to = l->from, about = l->about] { begin_line("post " + to + (about.empty() || about.find(' ') != std::string::npos ? "" : " --about " + about) + " "); }});
    if (chosen) r.deeds.push_back({"Enter", open ? "Shut it" : "Open it", [&in, id, open] { in.open = open ? "" : id; }});
    page.rows.push_back(std::move(r));
  }
  if (in.view && in.view->focused()) _mail_seen = _mail_next; // they stand before the person now
  page.count = fresh ? std::format("{} new", fresh) : "", page.loud = fresh > 0;
  page.calm = _stood.connected ? "No letters yet. Whoever writes to you stands here, and what you type as a sentence goes to your agent." : _stood.words;
  return page;
}

// ---- how it stands ----

Page Terminal::how_it_is(int place) {
  const Arrangement& a = arrangement();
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
      const std::string how = !yes(p, "shown") ? "put away" : yes(p, "paused") ? "paused" : yes(p, "rests") ? "rests" : "open";
      page.rows.push_back({.sign = wrong.empty() ? "\xc2\xb7" : "\xc3\x97", .words = one_line_of(text(p, "name")), .right = how + (a.option(place, "steps") == "yes" ? std::format(", step {}", whole(p, "step")) : ""), .rows = 1, .sign_tone = wrong.empty() ? Tone::Faint : Tone::Bad, .more = wrong});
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
