// `show`: one thing whole, on a page over the window. Escape leaves it, and one is where one was.
//
// Nothing is read as "seen" by it that was not on the page, and the session's own mark of what one has taken is left alone: the
// letters are asked for by their numbers.

#include "line_words.hpp"
#include "outbox.hpp"
#include "place.hpp"
#include "terminal.hpp"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <format>

namespace terminal {

using namespace zen;
using Tone = PageRow::Tone;
using Clock = std::chrono::steady_clock;
using What = ToShow::What;

namespace {
constexpr auto unread = std::chrono::milliseconds(400);
constexpr auto twice = std::chrono::milliseconds(500); ///< as long as a double click takes at most, by Windows' own measure
constexpr const char* top = "top"; ///< the row that is chosen on a letter's page: what is chosen is brought into sight, and that is its beginning
constexpr std::size_t most_listed = 200;

std::string text(const loom::Value& v, const char* field) {
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::Text) ? c->as_text() : std::string{};
}
std::int64_t whole(const loom::Value& v, const char* field) {
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::Int) ? c->as_int() : 0;
}
std::int64_t now_is() { return std::int64_t(std::time(nullptr)); }
/// Its words in one row, for a list.
std::string in_one_row(const std::string& s) {
  std::string out;
  for (const char c : s.substr(0, 600))
    if (c != '\n' && c != ' ') out += c;
    else if (!out.empty() && out.back() != ' ') out += ' ';
  return zen::detail::whole_text(out);
}
} // namespace

// ---- there and back ----

void Terminal::show(const std::string& words) {
  const ToShow t = to_show(words);
  if (t.what == What::All)
    return say(Said::By::Terminal, "", "`show letter 174`           one letter whole, by its number\n`show last letter`          the last that came; `from ada` behind it: from her\n`show letters from ada`     what went between you, the newest first; `show letters`: all of them");
  show_it(t);
}

/// The second of two quick clicks at one spot was meant for the row that opened this page, and not for what lies there now. Any
/// other click is one, however soon it comes.
bool Terminal::one_click_too_many() const {
  const auto in = _in.find(over_all);
  if (!_shown.open || in == _in.end() || Clock::now() - _shown.clicked > twice) return false;
  const Vector2 by = in->second.view->mouse_at() - _shown.clicked_at;
  return std::abs(by.x) < 6 && std::abs(by.y) < 6;
}

void Terminal::open_letter(std::int64_t n) {
  ToShow t{.what = What::Letter, .n = n};
  if (_stood.connected) return show_it(std::move(t));
  what_the_widget_has(), _shown.wants = std::move(t), open_shown();
}
void Terminal::what_the_widget_has() {
  for (const Letter& l : _mail) _box.all.try_emplace(l.n, Written{l.n, l.from, l.to, l.about, l.text, l.when});
}
/// It opens at once, with what is here already: what is typed right behind that key are the words, and in the widget each letter
/// of them would do something else. The others come as soon as the session gives them.
void Terminal::find_letters(std::vector<Stroke> next) {
  if (!(_shown.open && _shown.is.what == What::Letters)) {
    what_the_widget_has(), _shown.wants = ToShow{.what = What::Letters}, _shown.finds = true, open_shown(), _shown.finder.set("");
    if (!_in.contains(over_all)) return void(_shown.finds = false);
    _box.mine.whole = false, ask_for_letters("");
  }
  _shown.finds = true, _pages_old = true, _in[over_all].next = std::move(next);
}

void Terminal::show_it(ToShow t) {
  _shown.wants = std::move(t);
  if (_box.mine.whole && _shown.wants->what == What::Letter && _box.all.contains(_shown.wants->n)) return open_shown(); // it is here already
  _box.mine.whole = false; // what is new since is asked for first
  ask_for_letters("");
}

/// What is wanted is here by now, or is not to be had.
void Terminal::open_shown() {
  ToShow t = *std::exchange(_shown.wants, std::nullopt);
  const auto none = [&](const std::string& words) { return say(Said::By::Trouble, "", words); };
  if (t.what == What::LastLetter) {
    const Written* w = last_to(_box.all, t.name, _settings.name);
    if (!w) return none(t.name.empty() ? "No letter came to you yet." : "No letter came to you from " + t.name + " yet.");
    t = {.what = What::Letter, .n = w->n};
  }
  if (t.what == What::Letter && !_box.all.contains(t.n)) {
    const Written* w = last_to(_box.all, "", _settings.name);
    return none(std::format("There is no letter {} that you may read.{}", t.n, w ? std::format(" The last that came to you is `show letter {}`.", w->n) : ""));
  }
  if (t.what == What::Letters && !_shown.finds && letters_with(_box.all, t.name, t.about, _settings.name).empty())
    return none(t.name.empty() && t.about.empty() ? "There are no letters yet." : "There is no letter " + (t.about.empty() ? "between you and " + t.name : "about " + t.about) + ".");
  show_over(std::move(t));
}
/// On the page over the places, whatever it is.
void Terminal::show_over(ToShow t) {
  if (_in.contains(over_all) && !_shown.open) close_help();
  if (!_in.contains(over_all)) {
    leave_edit();
    _shown.from = at_place(), _shown.before.clear();
    InPlace& in = _in[over_all];
    in.view = &_places->add<PlaceView>();
    in.view->hands = &_hands;
    in.view->on_choose = [this](const std::string& id) { shown_chosen(id, true); };
    in.view->on_clicked_in = [this] { _pages_old = true; };
    in.view->on_menu = [this](const std::string& id, Vector2 at) { row_menu(over_all, id, at); };
    in.view->not_mine = [this](const Stroke& s) { return _keys.wants(s); };
    _shown.open = true;
  } else if (!(_shown.is == t)) _shown.before.push_back(_shown.is);
  shown_is(std::move(t));
  fetch(); // its letter may have come only after a moment, and the keys be elsewhere by then
  go_to(over_all);
}
void Terminal::shown_is(ToShow t) {
  _shown.is = std::move(t), _shown.since = Clock::now(), _pages_old = true;
  InPlace& in = _in[over_all];
  in.chosen = _shown.is.what == What::Letter ? top : "", in.ids.clear(), in.view->body().scroll_to({}), in.view->leave_thing(), in.next.clear(), _shown.things = 0;
  _shown.finds = _shown.is.what == What::Letters && !_shown.finder.text.empty(); // back from one that was found
  if (_shown.is.what != What::Letter) return;
  const Written& w = _box.all.at(_shown.is.n);
  saw_letter(w.n);
  // In the widget too it is no news any more, once nothing older is.
  if (_mail_seen < w.n && std::ranges::none_of(_mail, [&](const Letter& l) { return l.n > _mail_seen && l.n < w.n && small(l.from) != small(_settings.name); })) _mail_seen = w.n;
  if (!w.about.empty()) ask_for_letters(w.about); // others wrote in that talk as well
}
void Terminal::close_shown() {
  const auto at = _in.find(over_all);
  _shown.open = _shown.finds = false, _shown.wants.reset(), _shown.finder.set("");
  if (at == _in.end()) return;
  at->second.view->remove(), _in.erase(at);
  go_to(_in.contains(_shown.from) ? _shown.from : arrangement().you());
}
/// Whatever lies over the places gives way, as something of the line's is to be seen.
void Terminal::clear_over() {
  if (_shown.open) close_shown();
  else close_help();
}
std::string Terminal::over_name() const {
  if (!_shown.open) return "Help";
  if (_shown.is.what == What::Newer) return "Update";
  return _shown.is.what == What::Letter ? "Letter " + std::to_string(_shown.is.n) : "Letters";
}

// ---- the letters ----

void Terminal::ask_for_letters(const std::string& about) {
  if (_box.ask || !_link || !_stood.connected) return;
  const auto shape = _link->shape("living.mail.Take", 1);
  if (!shape) return; // it was asked for by that, and is here in a moment: look_at_shown
  loom::Value v(shape);
  v.set("since", loom::Cell::integer(about.empty() ? _box.mine.next : _box.talks[about].next)).set("about", loom::Cell::text(about)).set("tag", loom::Cell::integer(0));
  _box.asked_about = about, _box.looked = Clock::now();
  _asked[_box.ask = _link->ask({"living.mail"}, v)] = {"", nullptr, Asked::Why::Shown, {}};
}
void Terminal::shown_heard(const Arrival& a) {
  _box.ask = 0;
  const loom::Cell* all = a.kind == Arrival::Kind::Answer && a.value ? a.value->get("letters") : nullptr;
  if (!all) {
    if (std::exchange(_shown.wants, std::nullopt)) say(Said::By::Trouble, "", "The letters are not to be had just now: " + one_line_of(a.words.empty() ? "the session gave none" : a.words));
    return;
  }
  for (const loom::Cell& c : all->as_list()) {
    const loom::Value& l = *c.as_message();
    const std::int64_t n = whole(l, "n");
    _box.all[n] = {n, harmless(text(l, "from")), harmless(text(l, "to")), harmless(text(l, "about")), harmless(text(l, "text"), true), harmless(text(l, "at"))};
  }
  const std::string about = _box.asked_about;
  Mailbox::Read& read = about.empty() ? _box.mine : _box.talks[about];
  const std::int64_t before = std::exchange(read.next, std::max(read.next, whole(*a.value, "next")));
  read.whole = text(*a.value, "words").empty() || read.next == before; // else it says that there are more
  _pages_old = true;
  if (!read.whole) return ask_for_letters(about);
  if (about.empty() && _shown.wants) open_shown();
}
/// While one looks at them, what is new comes by itself.
void Terminal::look_at_shown() {
  if (_shown.open && _in.contains(over_all)) // its page says by which key they are reached
    if (const auto n = _in[over_all].view->many_things(); n && *n != std::exchange(_shown.things, *n)) _pages_old = true;
  if (_box.ask || !(_shown.open || _shown.wants) || (is_away() && !_shown.wants) || (_shown.is.what == What::Newer && !_shown.wants)) return;
  if (_shown.wants) return ask_for_letters("");
  if (Clock::now() - _box.looked < std::chrono::seconds(3) && !_letter_came) return;
  const auto is = _box.all.find(_shown.is.n);
  const std::string about = is == _box.all.end() ? "" : is->second.about;
  ask_for_letters(about.empty() || !_box.asked_about.empty() ? "" : about); // the one, and then the other
}

// ---- its page ----

Page Terminal::shown_page() {
  if (_shown.is.what == What::Newer) return newer_page();
  Page page;
  page.widest = 118;
  const std::string& me = _settings.name;
  const auto who = [&](const Written& w) { return small(w.from) == small(me) ? std::string("you") : w.from; };
  const std::int64_t now = now_is();
  const auto in_a_list = [&](const Written& w) {
    PageRow r{.id = "letter:" + std::to_string(w.n), .words = in_one_row(w.text), .tone = Tone::Faint, .right = told_when(w.at, now), .theirs = small(w.from) != small(me), .rows = 1};
    r.name = who(w) + ":";
    return r;
  };
  if (_shown.is.what == What::Letters) {
    auto all = letters_with(_box.all, _shown.is.name, _shown.is.about, me);
    const std::string& words = _shown.finder.text;
    const std::size_t of = all.size();
    if (_shown.finds || !words.empty()) {
      std::erase_if(all, [&](const Written* w) { return !has_words(*w, words); });
      page.rows.push_back({.words = words, .tone = Tone::Strong, .sign_tone = Tone::Good, .shape = PageRow::Shape::Sheet, .prompt = "find > ", .caret = _shown.finds ? std::ptrdiff_t(_shown.finder.caret) : -1});
      const bool asks = !_box.mine.whole && _stood.connected;
      if (all.empty()) page.rows.push_back({.words = asks ? "One moment: the session is asked for your letters." : of == 0 ? "There are no letters yet." : "No letter has all of these words. Escape has the others back.", .tone = Tone::Faint});
    }
    page.title = "Letters", page.count = (!_shown.is.about.empty() ? "about " + _shown.is.about + ", " : !_shown.is.name.empty() ? "with " + _shown.is.name + ", " : "") + std::to_string(all.size()) + (all.size() < of ? " of " + std::to_string(of) : "");
    for (const Written* w : all) {
      if (page.rows.size() >= most_listed) break;
      PageRow r = in_a_list(*w);
      if (!words.empty()) r.words = around_words(*w, words);
      r.right = std::format("{}   {:>4}", r.right, w->n), r.name = who(*w) + " " + whom_and_what(*w, me) + ":", r.rows = 2;
      page.rows.push_back(std::move(r));
    }
    if (all.size() > most_listed) page.rows.push_back({.words = std::format("The {} newest. An older one opens by its number.", most_listed), .tone = Tone::Faint});
    page.deeds.push_back({"Enter", "Open it", [this] { shown_chosen(_in[over_all].chosen, false); }, true});
    if (!_shown.finds) page.deeds.push_back({"/", "Find one", [this] { find_letters(); }});
  } else {
    const Written w = _box.all.at(_shown.is.n);
    const auto talk = talk_of(_box.all, w.n, me);
    const auto at = std::ranges::find(talk, w.n, &Written::n);
    const Written *before = at != talk.end() && at != talk.begin() ? *std::prev(at) : nullptr, *after = at != talk.end() && std::next(at) != talk.end() ? *std::next(at) : nullptr;
    const bool mine = small(w.from) == small(me);
    page.title = "Letter " + std::to_string(w.n), page.count = talk.size() > 1 ? std::format("{} of {} in this talk", at - talk.begin() + 1, talk.size()) : "";
    PageRow head{.id = top, .words = whom_and_what(w, me), .tone = Tone::Strong, .right = told_when(w.at, now)};
    head.name = who(w);
    // In the order in which they were written: the one before, this one whole, the one after.
    if (before) page.rows.push_back(in_a_list(*before)), page.rows.back().mark = "b";
    page.rows.push_back(std::move(head));
    PageRow it{.words = w.text, .theirs = !mine};
    it.whose = who(w), it.dressed = true;
    page.rows.push_back(std::move(it));
    if (after) page.rows.push_back(in_a_list(*after)), page.rows.back().mark = "n";
    if (_shown.things > 0) {
      PlaceView& view = *_in[over_all].view;
      const bool on = view.on_thing().has_value();
      if (_shown.things > 1) page.deeds.push_back({"Tab", on ? "The next one" : std::format("{} things to take here", _shown.things), [this] { step_in_letter(1); }});
      if (on || _shown.things == 1) page.deeds.push_back({"Enter", !on || view.on_thing()->kind == Thing::Kind::File ? "Take it" : view.on_thing()->kind == Thing::Kind::Command ? "Put it on my line" : "See it whole, and run it", [this] { take_in_letter(); }, true});
    }
    page.deeds.push_back({"r", mine ? "Write on" : "Answer", [this, to = other_in(w, me), about = w.about] { begin_line("post " + (to.find(' ') == std::string::npos ? to : "\"" + to + "\"") + (about.empty() ? "" : " --about " + (about.find(' ') == std::string::npos ? about : "\"" + about + "\"")) + " "); }, true});
    page.deeds.push_back({"c", "Copy it", [words = w.text] { copy_words(words); }});
    if (talk.size() > 1) page.deeds.push_back({"l", "All of this talk", [this, other = other_in(w, me), about = w.about] { show_it({.what = What::Letters, .name = about.empty() ? other : "", .about = about}); }});
  }
  if (!_shown.before.empty()) page.deeds.push_back({"Backspace", "Back", [this] { shown_back(); }});
  page.deeds.push_back({"Escape", "Leave it", [this] { close_shown(); }});
  return page;
}

// ---- its keys ----

void Terminal::shown_back() {
  if (_shown.before.empty()) return close_shown();
  ToShow t = std::move(_shown.before.back());
  _shown.before.pop_back(), shown_is(std::move(t));
}
void Terminal::shown_chosen(const std::string& id, bool by_mouse) {
  if (_shown.is.what == What::Newer) return void((_in[over_all].chosen = id, _newer.by_hand = _pages_old = true));
  if (!id.starts_with("letter:")) return;
  by_mouse = by_mouse && !_by_letter;
  if (by_mouse && one_click_too_many()) return;
  if (by_mouse) _shown.clicked = Clock::now(), _shown.clicked_at = _in[over_all].view->mouse_at();
  show_it({.what = What::Letter, .n = std::atoll(id.c_str() + 7)});
}
/// What is named in a letter, by the keys: Tab goes from one to the next, and Enter does what a click on it does.
void Terminal::step_in_letter(int by) { (void)_in[over_all].view->step_on(by), _pages_old = true; }
void Terminal::take_in_letter() {
  PlaceView& view = *_in[over_all].view;
  _pages_old = true;
  if (view.on_thing()) return void(view.take_thing());
  if (view.step_on(1) && view.many_things() == 1) (void)view.take_thing(); // there is no other that could be meant
}
void Terminal::shown_hears(const std::vector<Stroke>& came) {
  std::vector<Stroke> strokes = _in.contains(over_all) ? std::exchange(_in[over_all].next, {}) : std::vector<Stroke>{};
  strokes.insert(strokes.end(), came.begin(), came.end());
  bool others = false; // the words that are looked for became others in this step, and which letters they leave is seen in the next one
  for (const Stroke& s : strokes) {
    if (!_shown.open || !_in.contains(over_all)) return;
    InPlace& in = _in[over_all];
    ScrollView& body = in.view->body();
    const Page page = in.view->page();
    const double row = theme.text_size * 1.3;
    const auto scroll = [&](double by) { body.scroll_to(body.scrolled() + Vector2{0, by}); };
    const bool letter = _shown.is.what == What::Letter;
    _pages_old = true;
    const auto among = [&](const std::string& mark) {
      for (const Deed& d : page.deeds)
        if (d.mark == mark && d.act) return d.act(), true;
      for (const PageRow& r : page.rows)
        if (r.mark == mark && !mark.empty()) return shown_chosen(r.id, false), true;
      return false;
    };
    if (!(_shown.finds && (s.key == Key::Home || s.key == Key::End)) && in.view->leaf(s)) continue; // where one writes, those two are the line's
    if (_shown.finds && s.key != Key::Up && s.key != Key::Down && s.key != Key::Enter && s.key != Key::PadEnter) {
      if (s.key != Key::Escape) {
        const std::string was = _shown.finder.text;
        if (_shown.finder.takes(s) && _shown.finder.text != was) others = true, in.chosen.clear(), body.scroll_to({}); // the first of those that are left
      } else if (s.again) continue;
      else if (!_shown.finder.text.empty()) others = true, _shown.finder.set("");
      else return close_shown();
      continue;
    }
    if (others) return in.next.assign(strokes.begin() + (&s - strokes.data()), strokes.end()); // an arrow or Enter is meant for those
    if (s.key == Key::Up || s.key == Key::Down) {
      const int by = s.key == Key::Up ? -1 : 1;
      _newer.by_hand = true;
      if (letter) scroll(by * 3 * row);
      else if (const auto at = std::ranges::find(in.ids, in.chosen); !in.ids.empty()) in.chosen = in.ids[std::size_t(std::clamp<std::ptrdiff_t>((at == in.ids.end() ? 0 : at - in.ids.begin()) + by, 0, std::ptrdiff_t(in.ids.size()) - 1))];
    } else if (s.again) continue;
    else if (s.key == Key::Escape) {
      if (!in.view->leave_thing()) return close_shown();
    }
    else if (Clock::now() - _shown.since < unread && !_shown.finds) continue; // what was on its way to the line is no mark here
    else if (s.key == Key::Backspace) in.view->leave_thing() || _shown.before.empty() ? void() : shown_back(); // one step back, and it never leaves
    else if (const bool tab = s.key == Key::Tab && !s.ctrl && !s.alt; letter && (tab || s.key == Key::Enter || s.key == Key::PadEnter) && !in.view->many_things())
      return in.next.assign(strokes.begin() + (&s - strokes.data()), strokes.end()); // it was built anew just now, and is not looked through yet
    else if (letter && tab) step_in_letter(s.shift ? -1 : 1);
    else if (letter && (s.key == Key::Enter || s.key == Key::PadEnter)) return take_in_letter();
    else if (letter && (s.key == Key::Left || s.key == Key::Right)) (void)among(s.key == Key::Left ? "b" : "n");
    else if (s.key == Key::Enter || s.key == Key::PadEnter) (void)among("Enter");
    else if (s.typed == " " && _shown.is.what == What::Newer) (void)among("Space");
    else if (s.typed == " ") scroll(0.85 * body.box().height);
    else if (s.typed == "/" && _shown.is.what == What::Letters) return find_letters({strokes.begin() + (&s - strokes.data()) + 1, strokes.end()});
    else if (!s.typed.empty() && !s.ctrl && !s.alt) (void)among(small(s.typed));
  }
}

} // namespace terminal
