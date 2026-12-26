// The house tour as it is seen (tour.hpp): three rows at the window's foot, under all places, which say what one does and what
// that was. The game that it is played with stands clear of them and of the line. When all is put away in one of its rooms, a
// small strip says how it is had back.

#include "layers.hpp"
#include "line_words.hpp"
#include "look.hpp"
#include "terminal.hpp"

#include <zengine/font.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>

namespace terminal {

using namespace zen;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using Done = TourStep::Done;

namespace {
constexpr auto unread = std::chrono::milliseconds(900); ///< an Enter that comes so soon after another was for that
constexpr const char* plain = "machine:monospace";
constexpr const char* bold = "machine:monospace bold";

/// A sentence with the lines that one types in it: a click on one has it on the prompt, where nothing is done yet.
class TourSay : public Component {
public:
  TourSay(const std::string& say, bool faint, std::function<void(const std::string&)> take) : _words(in_words(say)), _faint(faint), _take(std::move(take)) { width(fill()); }
  int least_rows = 1;
  double size() const { return theme().text_size * 1.1; } ///< a little larger than all else here, as one's eyes are elsewhere
  std::string words() const override {
    std::string out;
    for (const TourWord& w : _words) out += (out.empty() || w.close ? "" : " ") + w.text;
    return out;
  }

protected:
  double letter() const { return font(plain)->advance(U'0', size()); }
  double row() const { return std::round(font(plain)->line_height(size()) * 1.2); }
  /// Where each of them stands, by letters and rows; how many rows there are.
  int stand(double width, std::vector<Vector2>* at) const {
    const int across = std::max(20, int(width / letter()));
    int x = 0, y = 0;
    for (std::size_t i = 0; i < _words.size(); ++i) {
      int with = letters_in(_words[i].text);
      for (std::size_t n = i + 1; n < _words.size() && _words[n].close; ++n) with += letters_in(_words[n].text); // a full stop begins no row
      if (!_words[i].close && x > 0 && x + 1 + with > across) x = 0, ++y;
      else if (!_words[i].close && x > 0) ++x;
      if (at) at->push_back({double(x), double(y)});
      x += letters_in(_words[i].text);
    }
    return y + 1;
  }
  static int letters_in(const std::string& s) { return int(std::ranges::count_if(s, [](char c) { return (std::uint8_t(c) & 0xC0) != 0x80; })); }
  double fit_width(double widest) override { return widest; }
  double fit_height(double width) override { return row() * std::max(least_rows, stand(width, nullptr)); }
  void draw(Graphics& g) override {
    std::vector<Vector2> at;
    (void)stand(box().width, &at);
    const double w = letter();
    _lines.clear();
    for (std::size_t i = 0; i < _words.size(); ++i) {
      const Vector2 p{box().x + at[i].x * w, box().y + at[i].y * row()};
      const bool line = _words[i].is == TourWord::Is::Line;
      const auto letters = g.font(line || _words[i].is == TourWord::Is::Key ? bold : plain);
      g.draw_text(_words[i].text, p, size(), line ? theme().accent : _faint ? theme().faint : theme().text);
      if (!line) continue;
      const Rectangle b{p.x, p.y, w * letters_in(_words[i].text), row()};
      g.fill_rectangle({b.x, b.bottom() - std::round(size() * 0.22), b.width, 1}, theme().accent.faded(b.contains(_mouse) ? 1 : 0.45));
      _lines.emplace_back(b, _words[i].text);
    }
  }
  const std::string* line_at(Vector2 at) const {
    const auto is = std::ranges::find_if(_lines, [&](const auto& l) { return l.first.contains(at); });
    return is == _lines.end() ? nullptr : &is->second;
  }
  void on_press(Vector2 at) override { _pressed = at; }
  void on_release(Vector2 at) override {
    const std::string *from = line_at(_pressed), *to = line_at(at);
    if (from && from == to && _take) _take(std::string(*to));
  }
  bool covers() const override { return true; }
  bool takes_focus() const override { return false; }
  Cursor cursor(Vector2 at) const override { return _mouse = at, line_at(at) ? Cursor::Hand : Cursor::Arrow; }

private:
  std::vector<TourWord> _words;
  bool _faint;
  std::function<void(const std::string&)> _take;
  std::vector<std::pair<Rectangle, std::string>> _lines;
  Vector2 _pressed;
  mutable Vector2 _mouse;
};

fs::path kept_at() { return Place::here().own() / "tour.json"; }
std::string text(const loom::Value& v, const char* field) {
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::Text) ? c->as_text() : std::string{};
}
} // namespace

// ---- into it, through it and out ----

fs::path tour_file() {
#if defined(_WIN32)
  char* value = nullptr;
  std::size_t size = 0;
  std::string by_check = _dupenv_s(&value, &size, "WEAVEROS_CHECK_TOUR") == 0 && value ? value : "";
  std::free(value);
#else
  const char* value = std::getenv("WEAVEROS_CHECK_TOUR");
  const std::string by_check = value ? value : "";
#endif
  return by_check.empty() || Place::here().told.empty() ? Place::here().source / "help" / "tour.json" : zen::detail::path_of(by_check);
}

/// `tour`: where one was, or its first room; `tour 4` and `tour restart`: that one.
void Terminal::tour(const std::string& called) {
  // There no program says how windows lie or where they stand, and no key of this one's puts all of them away.
  if (as_on_linux) return say(Said::By::Terminal, "", "There is no tour on Linux yet. `begin` shows what there is to begin with, and " + _keys.of("help") + " what you can learn by doing it.");
  auto t = std::make_unique<TourHere>();
  t->book = Tour::read(tour_file());
  if (!t->book.wrong.empty()) return say(Said::By::Trouble, "", t->book.wrong + ".");
  t->kept = _tour ? _tour->kept : TourKept::read(kept_at());
  int at = t->book.room(called.empty() ? t->kept.room : called);
  if (at < 0 && !called.empty()) {
    std::string all;
    for (std::size_t i = 0; i < t->book.rooms.size(); ++i) all += std::format("\n  `tour {}`  {}", i + 1, t->book.rooms[i].title);
    return say(Said::By::Trouble, "", "The tour has no room called '" + called + "'. It has these:" + all);
  }
  if (_tour) leave_room();
  leave_edit();
  if (_in.contains(over_all)) clear_over();
  TourKept::Before& before = t->kept.before;
  if (!before.is) before = {true, has_it(t->book.game), to_be_full(), _arranged[true].is.to_text(), _tried, {}, {}};
  else if (!_tour) { // one was in it before: what has been made otherwise since then is none of the tour's to take away
    if (const std::string now = _arranged[true].is.to_text(); now != before.stands_left) before.stands = now;
    if (_tried != before.theme_left) before.theme = _tried;
    t->kept.game = {};
  }
  if (_tour) t->window = _tour->window, t->put = _tour->put;
  t->kept.on = true, t->goes_to = std::max(0, at);
  _tour = std::move(t);
  if (!to_be_full()) toggle_full(); // only there does the key put all of it away, and the game stands over the line and not under it
  _pages_old = true;
}

const TourRoom* Terminal::tour_room() const {
  const int at = _tour ? _tour->book.room(_tour->kept.room) : -1;
  return at < 0 ? nullptr : &_tour->book.rooms[std::size_t(at)];
}
const TourStep* Terminal::tour_step() const {
  const TourRoom* r = tour_room();
  return r && _tour->kept.step < int(r->steps.size()) ? &r->steps[std::size_t(_tour->kept.step)] : nullptr;
}

TourSees Terminal::tour_sees() const {
  TourSees now;
  const auto w = std::ranges::find(_app_windows, small(_tour->book.game), [](const AppWindow& each) { return small(each.piece); });
  now.open = w != _app_windows.end(); // it runs: a session without windows has none of it either
  now.ups = _panel->times_up(), now.session = _stood.connected ? std::int64_t(_stood.process) : 0;
  now.stands = _arranged[true].is.to_text();
  for (const Ground& each : grounds_of(look())) now.looks += living::theme::hex_of(each.color);
  for (const Ink& each : inks_of(look())) now.looks += living::theme::hex_of(each.color);
  now.live = _tour->live;
  return now;
}

void Terminal::enter_room(int at) {
  TourKept& k = _tour->kept;
  const TourRoom& r = _tour->book.rooms[std::size_t(at)];
  k.room = r.id, k.said.clear(), k.stood = _arranged[true].is.to_text();
  _tour->quiet = Clock::now() + unread, _tour->asks = false;
  begin_step(0);
}
void Terminal::begin_step(int n) {
  TourKept& k = _tour->kept;
  k.step = n, k.done = false, k.then = tour_sees();
  if (const TourStep* s = tour_step(); s && !s->opens.empty()) {
    // The place Live beside the line, with that value in sight and chosen: one drag, or one arrow, is all that is left to do.
    const auto places = arrangement().places();
    const bool had = std::ranges::any_of(places, [&](int p) { return arrangement().what(p) == "live"; });
    live(_tour->book.game, false); // the keys stay at the line: a letter there would do something to that place
    _live.only = s->opens;
    for (std::size_t to = s->opens.find('/'); to != std::string::npos; to = s->opens.find('/', to + 1)) _live.open.insert(s->opens.substr(0, to));
    for (const int p : arrangement().places())
      if (arrangement().what(p) == "live") {
        if (!had) _tour->live_place = p;
        _tour->live_shown = p, _tour->opened = false;
      }
  }
  keep_tour();
}
/// What the tour itself put there for this room goes with it.
void Terminal::leave_room() {
  _live.only.clear();
  if (const int p = std::exchange(_tour->live_place, 0); p && arrangement().has(p) && arrangement().what(p) == "live") {
    _live.said_gone = true; // what was changed stands, and the room has said how it is taken back
    const Arrangement was = arrangement();
    if (arrangement().close(p)) changed("Live taken out", was), go_to(arrangement().you());
  }
}
void Terminal::keep_tour() {
  if (!Place::unseen) (void)write_whole(kept_at(), _tour->kept.to_text());
}

/// The next thing in this room, or the next room; after the last one is through.
void Terminal::tour_goes_on() {
  if (const TourRoom* room = tour_room(); _tour->kept.done && room && _tour->kept.step + 1 < int(room->steps.size())) return _tour->kept.said.clear(), begin_step(_tour->kept.step + 1);
  tour_passes();
}
void Terminal::tour_passes() {
  const int at = _tour->book.room(_tour->kept.room);
  leave_room();
  if (at + 1 >= int(_tour->book.rooms.size())) return leave_tour(true);
  enter_room(at + 1);
}

/// `through`: it is over, and begins anew the next time. Else it goes on where one was.
void Terminal::leave_tour(bool through) {
  if (!_tour) return;
  leave_room();
  stand_game(true);
  _panel->way_back("");
  std::error_code none;
  if (through) fs::remove(kept_at(), none);
  else _tour->kept.on = false, _tour->kept.before.stands_left = _arranged[true].is.to_text(), _tour->kept.before.theme_left = _tried, keep_tour(), say(Said::By::Terminal, "", "`tour` goes on where you were.");
  _tour.reset(), _pages_old = true;
}

/// All that it left on this PC, after it was asked once: the game and its run where the tour brought it, how the places stand, and
/// the colours; and the strip again for who had that.
void Terminal::tour_takes_away() {
  const TourKept::Before was = _tour->kept.before;
  const std::string game = _tour->book.game;
  leave_tour(true);
  if (_arranged[true].is.to_text() != was.stands && _full) {
    Arrangement& a = arrangement();
    const Arrangement now = a;
    a = Arrangement::from_text(was.stands, "", nullptr), a.count_from(of_full), a.buttons = now.buttons, _alone = 0;
    while (!_in.empty()) _in.begin()->second.view->remove(), _in.erase(_in.begin()); // the numbers begin anew
    changed("as it was before the tour", now), go_to(a.you());
  }
  if (_tried != was.theme) _tried = was.theme, wear_theme();
  if (!was.had && has_it(game)) _wants = "drop " + game + " --delete-kept"; // as if it were typed, once the session has said what that is
  if (!was.full && to_be_full()) toggle_full();
  say(Said::By::Terminal, "", was.had ? "Your places and colours are as they were before the tour. The game was here before, and stays." : "It is as it was before the tour: the game goes with its run, and your places and colours are as they were.");
}

// ---- in each step ----

void Terminal::look_at_tour(double dt) {
  if (!std::exchange(_tour_looked, true) && Place::again) // this terminal took another one's place, as in one of its rooms
    if (TourKept k = TourKept::read(kept_at()); k.on) {
      auto t = std::make_unique<TourHere>();
      t->book = Tour::read(tour_file());
      if (t->book.wrong.empty() && t->book.room(k.room) >= 0) {
        t->kept = std::move(k), _tour = std::move(t);
        const TourSees now = tour_sees();
        _tour->kept.then.ups = now.ups; // that is counted anew. The rest was so in the one before
      }
    }
  if (!_tour || _turns) return;
  TourHere& t = *_tour;
  if (t.goes_to >= 0) enter_room(std::exchange(t.goes_to, -1));
  const TourRoom* room = tour_room();
  if (!room) return leave_tour(false);

  t.since += dt;
  const TourStep* step = tour_step();
  const bool looks = std::ranges::any_of(room->steps, [](const TourStep& s) { return s.done == Done::Live; });
  if (looks && !t.ask && t.since > 0.3 && _link && _stood.connected && tour_sees().open)
    if (const auto shape = _link->shape("living.LookLive", 1)) {
      loom::Value v(shape); // the game has the frame that says so meanwhile, in the colour in which the place Live has it too
      v.set("name", loom::Cell::text(t.book.game)).set("seen", loom::Cell::text(t.seen)).set("colour", loom::Cell::text(living::theme::hex_of(look().ask)));
      t.since = 0, _asked[t.ask = _link->ask({"living.desk"}, v, 60)] = {"", nullptr, Asked::Why::TourLive, {}};
    }
  if (!_stood.connected && t.ask) _asked.erase(std::exchange(t.ask, 0)), t.live.clear(), t.seen.clear();

  if (step && !t.kept.done) {
    const TourSees now = tour_sees();
    if (step->other && !t.kept.then.live.contains(step->live))
      if (const auto is = now.live.find(step->live); is != now.live.end()) t.kept.then.live[step->live] = is->second, keep_tour();
    if (step->is_done(t.kept.then, now) && (step->done != Done::Back || now.stands == t.kept.stood) && !_drag) {
      // What it was is read before anything else moves. One with nothing to say of it goes on by itself.
      t.kept.said = step->so, _pages_old = true;
      if (step->so.empty() && t.kept.step + 1 < int(room->steps.size())) begin_step(t.kept.step + 1);
      else t.kept.done = true, keep_tour();
    }
    step = tour_step();
  }
  if (step && !t.kept.done && !step->opens.empty() && !t.opened && live_value(step->opens) && _in.contains(t.live_shown)) _in[t.live_shown].chosen = step->opens, t.opened = _pages_old = true;
  _panel->way_back(step && !t.kept.done && !step->away.empty() && tour_sees().open ? tour_words(step->away) : "", theme.panel, theme.text, theme.accent);
  stand_game(false);
  draw_tour();
}

void Terminal::tour_heard(const Arrival& a) {
  if (!_tour) return;
  TourHere& t = *_tour;
  t.ask = 0;
  const loom::Cell* const all = a.kind == Arrival::Kind::Answer && a.value ? a.value->get("fields") : nullptr;
  if (!all || !all->is(loom::Kind::List)) return void((t.live.clear(), t.seen.clear()));
  if (const loom::Cell* same = a.value->get("same"); same && same->is(loom::Kind::Bool) && same->as_bool()) return;
  t.seen = text(*a.value, "seen"), t.knows = true, t.live.clear();
  for (const loom::Cell& c : all->as_list())
    if (const std::string path = text(*c.as_message(), "path"); !path.empty()) t.live[path] = text(*c.as_message(), "value");
}

/// The game's window, clear of the line, of the place Live and of these rows, for as long as one is in a room that has it; put away
/// in one that has not. It stays where a hand puts it, until something else has to stand there. `as_it_was`: the tour is over.
void Terminal::stand_game(bool as_it_was) {
  TourHere& t = *_tour;
  const auto w = std::ranges::find(_app_windows, small(t.book.game), [](const AppWindow& each) { return small(each.piece); });
  if (w == _app_windows.end() || !w->number) return void(t.window = 0);
  Layers& layers = _panel->layers();
  const TourRoom* room = tour_room();
  const bool aside = !as_it_was && room && (room->aside || room->steps.empty());
  if (aside != t.aside) {
    t.aside = aside;
    drive_app(w->piece, aside ? "put-away" : "show");
  }
  Rectangle& is = t.kept.game;
  if (is.width <= 0) {
    is = layers.box_of(w->number); // how it came: its own size, and where it goes back to
    if (is.width <= 0) return;
    keep_tour();
  }
  if (as_it_was) return layers.stand(w->number, is);
  if (aside || !_full || is_away() || layers.is_down(w->number) || _all_places.width <= 1) return;
  const Rectangle window = _panel->box();
  const auto on_desktop = [&](Rectangle r) { return r.x += window.x, r.y += window.y, r; };
  // The line with what came last over it: that is read, while one looks at the game.
  const double row = _grasp->row(), top = _where->box().y - std::round(row * 3.4);
  std::vector<Rectangle> taken{on_desktop({_you_all.x, top, _you_all.width, _all_places.bottom() - top})};
  for (const auto& [place, in] : _in)
    if (in.window == 0 && !in.away && place != over_all && !out_of_sight(place) && holds(place).what(place) == "live") taken.push_back(on_desktop(in.box));
  const Rectangle to = clear_of(on_desktop(_all_places), taken, {is.width, is.height});
  const auto near_to = [](double a, double b) { return std::abs(a - b) < 2; };
  if (t.window == w->number && near_to(to.x, t.put.x) && near_to(to.y, t.put.y) && near_to(to.width, t.put.width) && near_to(to.height, t.put.height)) return;
  t.window = w->number, t.put = to, layers.stand(w->number, to);
}

// ---- what is said, and what a key does ----

std::string Terminal::tour_words(std::string say) const {
  for (const auto& [name, is] : {std::pair<std::string, std::string>{"{hotkey}", _options.words("hotkey")}, {"{take-back}", _keys.of("take-back")}})
    for (std::size_t at; (at = say.find(name)) != std::string::npos;) say.replace(at, name.size(), is);
  return say;
}

/// The one thing that there is to do now.
std::string Terminal::tour_says() const {
  const TourHere& t = *_tour;
  const TourRoom* room = tour_room();
  const TourStep* step = tour_step();
  if (!room || !step) return {};
  const bool open = tour_sees().open, has = has_it(t.book.game);
  if (step->done == Done::Open) return tour_words(has ? step->had : t.no_net ? t.book.no_net : step->say);
  if (!open && !room->aside && _stood.connected) return tour_words(has ? t.book.closed : t.no_net ? t.book.no_net : t.book.absent);
  if (step->done == Done::Live && t.knows && !t.live.contains(step->live) && !step->lacks.empty()) return tour_words(step->lacks);
  return tour_words(step->say);
}

std::vector<Deed> Terminal::deeds_of_tour() {
  const TourHere& t = *_tour;
  if (t.asks) return {{"Enter", "Yes, all of it", [this] { tour_takes_away(); }, true}, {"Escape", "No, it stays", [this] { _tour->asks = false; }}};
  const TourRoom* room = tour_room();
  std::vector<Deed> out;
  if (room && room->steps.empty()) {
    out.push_back({"Enter", "Done", [this] { tour_goes_on(); }, true});
    out.push_back({"Delete", "Take away what the tour left", [this] { _tour->asks = true; }});
    return out;
  }
  // Not by Enter while nothing is done yet: whoever has just come presses that to see what happens.
  if (t.kept.done) out.push_back({"Enter", "On", [this] { tour_goes_on(); }, true});
  else out.push_back({"\xe2\x86\x92", "Pass it by", [this] { tour_passes(); }});
  out.push_back({"Escape", "Leave", [this] { leave_tour(false); }});
  return out;
}

/// Its keys are those that mean nothing on an empty line, so that everything can be typed meanwhile. Whether one was meant for it.
bool Terminal::tour_hears(const std::vector<Stroke>& strokes, int place) {
  if (!_tour || _edit || _front >= 0 || is_away()) return false;
  const bool early = Clock::now() < _tour->quiet || !_panel->enter_counts(); // an Enter that was for something else
  const bool line = place == arrangement().you() && _text.empty() && _stands.id.empty() && _offers.empty();
  const auto in = _in.find(place);
  const bool beside = _tour->kept.done && in != _in.end() && place == _tour->live_shown && _live.writes.empty(); // one has just dragged there
  for (const Stroke& s : strokes) {
    if (s.again || s.ctrl || s.alt || s.shift) continue;
    const std::string mark = s.key == Key::Enter || s.key == Key::PadEnter ? "Enter" : s.key == Key::Escape && line ? "Escape" : s.key == Key::Delete && line ? "Delete" : s.key == Key::Right && line ? "\xe2\x86\x92" : "";
    if (mark.empty() || !(line || beside) || (early && mark == "Enter")) continue;
    const std::vector<Deed> all = deeds_of_tour();
    const auto is = std::ranges::find(all, mark, &Deed::mark);
    if (is == all.end()) continue;
    _tour->quiet = Clock::now() + unread;
    return is->act(), true;
  }
  return false;
}

void Terminal::draw_tour() {
  if (!_tour) return void((_tour_is.empty() ? void() : _tour_bar->clear(), _tour_is.clear()));
  const TourHere& t = *_tour;
  const TourRoom* room = tour_room();
  if (!room) return;
  const int at = t.book.room(room->id);
  const auto deeds = deeds_of_tour();
  std::string was = tour_words(t.kept.said), now = tour_says();
  if (t.asks) {
    was = std::string(t.kept.before.had ? "The places as you moved them, and the colours: they are as they were before the tour, then. The game was here before, and stays."
                                        : "The game with its run, the places as you moved them, and the colours: all of it goes, and it is as it was before the tour.");
    now.clear();
  } else if (t.kept.done) now = t.kept.step + 1 < int(room->steps.size()) ? "And there is one thing more in this room." : "Next: " + t.book.rooms[std::size_t(at) + 1].title;
  std::string is = std::format("{} {} {}\x01{}\x01{}\x01{}\x01{}", at, _larger, look().n, was, now, t.asks, arrangement().buttons);
  for (const Deed& d : deeds) is += "\x01" + d.name;
  if (is == _tour_is || (_grasp->in() && _grasp->in()->held())) return;
  _tour_is = is, _tour_bar->clear();
  const auto take = [this](const std::string& line) { put_by_hand(line, "the tour", {}); };
  _tour_bar->spacing(std::round(3 * _larger)).padding({std::round(12 * _larger), std::round(7 * _larger)}).background([this] { return theme.panel; }).border([this] { return amber(theme).faded(0.55); }, 1).rounded(4);
  auto& one = _tour_bar->add<Layout>().horizontal().width(fill()).align(Align::Center).spacing(_grasp->letter() * 1.6);
  one.add<Text>(room->title).font(bold).color([this] { return amber(theme); });
  one.add<Text>(std::format("{} of {}", at + 1, t.book.rooms.size())).font(plain).faint();
  one.add<Space>().width(fill());
  add_deeds(one, deeds, arrangement().buttons, [this] { return _front < 0 && (at_place() == arrangement().you() || (_tour && _tour->kept.done && at_place() == _tour->live_shown)); }, [] {});
  if (!room->steps.empty() || t.asks) {
    // There is always room for two rows, so that nothing moves as something is done.
    if (was.empty()) std::swap(was, now);
    _tour_bar->add<TourSay>(was, false, take).least_rows = now.empty() ? 2 : 1;
    if (!now.empty()) _tour_bar->add<TourSay>(now, t.kept.done, take);
    return;
  }
  for (const TourRoom::Row& r : room->rows) _tour_bar->add<TourSay>((r.key.empty() ? "" : "*" + _keys.of(r.key) + "* ") + tour_words(r.say), false, take);
}

} // namespace terminal
