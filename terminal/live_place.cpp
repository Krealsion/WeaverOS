// `live garden`: what a running application keeps, in a place of the window, and each value of it under one's hand.
//
// The session says what there is, and answers again when something of it is another. What is under the hand stands still here
// meanwhile, and what the session says to a change is said under the row that it is about.
//
// It has two parts. How it is meant to be: what its maker gave a name and a sentence, which is one's own to set, and stays. And how far
// it has come: all else that it keeps. What an application says nothing of has the second alone.

#include "line_words.hpp"
#include "look.hpp"
#include "terminal.hpp"

#include <zengine/assets.hpp>

#include <algorithm>
#include <charconv>
#include <format>

namespace terminal {

using namespace zen;
using zen::detail::path_of;
using zen::detail::utf8;
using Tone = PageRow::Tone;

using Clock = std::chrono::steady_clock;

namespace {

constexpr const char* the_others = "\x01the others"; ///< the row that has them all in sight again
constexpr auto held_for = std::chrono::milliseconds(900); ///< what was set stands here until the session has said it too

std::string text(const loom::Value& v, const char* field) {
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::Text) ? c->as_text() : std::string{};
}
std::int64_t whole(const loom::Value& v, const char* field) {
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::Int) ? c->as_int() : 0;
}
bool yes(const loom::Value& v, const char* field) {
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::Bool) && c->as_bool();
}
const loom::Cell::Array& list(const loom::Value& v, const char* field) {
  static const loom::Cell::Array none;
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::List) ? c->as_list() : none;
}
std::optional<double> number(const std::string& s) {
  double v = 0;
  const auto got = std::from_chars(s.data(), s.data() + s.size(), v);
  return got.ec == std::errc{} && got.ptr == s.data() + s.size() ? std::optional(v) : std::nullopt;
}

} // namespace

/// `live garden`: in the place that shows such things, in whichever window that stands, or in one that is made beside the line.
void Terminal::live(const std::string& name, bool go) {
  if (small(_live.of) != small(name)) look_into(name);
  int at = 0;
  for (const int place : places_in_order())
    if (holds(place).what(place) == "live") at = place;
  if (!at) {
    Arrangement& a = arrangement();
    const Arrangement was = a;
    at = a.split(a.you(), false, "live");
    if (at < 0) return say(Said::By::Terminal, "", std::format("There are {} places at most. Close one, or have `live` in one of them: its W is for something else.", Arrangement::most));
    changed("Live beside your line", was);
  }
  if (_in.contains(at)) _in[at].settings = false;
  if (go) return go_to(at);
  // In sight, and no more: the next line that is typed is for the line.
  if (holds(at).minimised(at)) minimise(at, false), go_to(arrangement().you());
  if (_alone && _alone != at && window_of(at) == 0) _alone = 0;
  _live.opened = at, _pages_old = true;
}
/// Another application, or none: what is still on its way about the one before is nobody's any more. Were it heard, it would be
/// taken for the answer that is waited for now, and be asked for again, and so on.
void Terminal::look_into(const std::string& name) {
  _asked.erase(_live.ask), _asked.erase(_live.change), _asked.erase(_live.settings_ask);
  _live = {}, _live.of = name;
}

bool Terminal::live_shown() const {
  return std::ranges::any_of(_in, [&](const auto& each) { return each.first != over_all && holds(each.first).what(each.first) == "live"; });
}
/// The places are others than they were. What stands changed live is asked about where one is closed; where it goes with a step
/// that is taken back, or with another way to split the screen, it is said that it stands, once.
void Terminal::live_places_changed() {
  if (_live.leaving >= 0 && holds(_live.leaving).what(_live.leaving) != "live") _live.leaving = -1;
  const bool there = std::ranges::any_of(_arranged, [](const Arranged& each) { return std::ranges::any_of(each.is.places(), [&](int place) { return each.is.what(place) == "live"; }); });
  if (there) _live.said_gone = false;
  else if (live_to_settle() && !std::exchange(_live.said_gone, true))
    say(Said::By::Terminal, "", std::format("What you changed live stands in {}, and no place shows it any more: `live {}` does, and `live {} back --all` takes it back.", one_line_of(_live.of), _live.of, _live.of));
}

void Terminal::look_at_live(double dt) {
  _live.since += dt;
  if (_live.opened && _in.contains(_live.opened))
    if (const int at = std::exchange(_live.opened, 0); _in[at].away) {
      const std::vector<int> all = places_in_order();
      notice("there is no room for Live beside your line: " + mark_of_number(std::size_t(std::ranges::find(all, at) - all.begin()) + 1) + " shows it");
    }
  if (!live_shown() || _live.of.empty() || !_link || !_stood.connected) return;
  send_live();
  if (_live.settings_old) ask_settings();
  // The frame around the application has the colour of this window's theme: with another one it is asked anew.
  if (_live.ask && _live.look != look().n) _asked.erase(std::exchange(_live.ask, 0)), _live.since = 9;
  if (_live.ask || _live.since < (_live.fields.empty() ? 1.0 : 0.08)) return;
  const auto shape = _link->shape("living.LookLive", 1);
  if (!shape) return;
  loom::Value v(shape);
  v.set("name", loom::Cell::text(_live.of)).set("seen", loom::Cell::text(_live.seen)).set("colour", loom::Cell::text(living::theme::hex_of(look().ask)));
  _live.look = look().n, ++_live_looks;
  _live.since = 0, _asked[_live.ask = _link->ask({"living.desk"}, v, 60)] = {"", nullptr, Asked::Why::Live, {}};
}

/// One thing is on its way at a time: while a number is dragged, the last that it was is what goes next. What cannot go yet, as
/// the session has not said what it looks like, goes a step later.
void Terminal::send_live() {
  if (_live.change || !_link) return;
  if (_live.ends) {
    const auto shape = _link->shape("living.EndLive", 1);
    if (!shape) return;
    const auto [n, keep, all, sure] = *std::exchange(_live.ends, {});
    loom::Value v(shape);
    v.set("name", loom::Cell::text(_live.of)).set("n", loom::Cell::integer(n)).set("keep", loom::Cell::boolean(keep)).set("sure", loom::Cell::boolean(sure)).set("all", loom::Cell::boolean(all));
    const auto of = std::ranges::find(_live.changed, n, &LiveChange::n);
    _live.about = of == _live.changed.end() ? "" : of->path, _live.ending = n;
    _asked[_live.change = _link->ask({"living.desk"}, v, 60)] = {"", nullptr, Asked::Why::LiveDone, {}};
    return;
  }
  if (!_live.wants) return;
  const auto shape = _link->shape("living.ChangeLive", 1);
  if (!shape) return;
  loom::Value v(shape);
  v.set("name", loom::Cell::text(_live.of)).set("path", loom::Cell::text(_live.wants->first)).set("to", loom::Cell::text(_live.wants->second)).set("sure", loom::Cell::boolean(false));
  _live.about = _live.wants->first, _live.ending = -1, _live.wants.reset();
  _asked[_live.change = _link->ask({"living.desk"}, v, 60)] = {"", nullptr, Asked::Why::LiveDone, {}};
}

void Terminal::set_live(const std::string& path, const std::string& to) {
  _live.hand = {path, to, Clock::now() + held_for};
  _live.wants = {path, to};
  _live.said.clear();
  send_live(), _pages_old = true;
}

/// Taken back or kept: the change with this number, or all of them.
void Terminal::end_live(std::int64_t n, bool keep, bool all) {
  // Asked again of the same one, right after it said that another value stands there by now.
  const bool sure = _live.sure_of == n && Clock::now() < _live.sure_until;
  _live.ends = {n, keep, all, sure};
  _live.hand = {}, _live.wants.reset(), _live.said.clear();
  send_live(), _pages_old = true;
}

/// What can be set of it, by its maker's words: asked again when one of those is another, or is kept, or taken back.
void Terminal::ask_settings() {
  std::string now;
  for (const LiveValue& v : _live.fields)
    if (v.path.starts_with("settings/") || v.path.contains("/settings/")) now += v.path + "\x01" + v.value + "\x02";
  if (now.empty()) return _live.settings.clear(), _live.settings_of.clear(), void(_live.settings_old = false);
  for (const LiveChange& c : _live.changed) now += std::to_string(c.n) + ",";
  if (now == _live.settings_of || _live.settings_ask || !_link) return void(_live.settings_old = now != _live.settings_of);
  const auto shape = _link->shape("living.LookSettings", 1);
  if (!shape) { // known a moment after it is first wanted. An older session has no such thing, and they stand among the others
    if (_link->no_such_shape("living.LookSettings", 1)) _live.settings_old = false, _pages_old = true;
    else _live.settings_old = true;
    return;
  }
  _live.settings_old = false;
  loom::Value v(shape);
  v.set("name", loom::Cell::text(_live.of)).set("what", loom::Cell::text("")).set("open", loom::Cell::boolean(false));
  _live.settings_of = now, _asked[_live.settings_ask = _link->ask({"living.desk"}, v, 20)] = {"", nullptr, Asked::Why::LiveSet, {}};
}

void Terminal::settings_heard(const Arrival& a) {
  _live.settings_ask = 0;
  if (a.kind != Arrival::Kind::Answer || !a.value || small(text(*a.value, "name")) != small(_live.of)) return;
  _live.settings.clear(), _live.settings_words = harmless(text(*a.value, "words"));
  for (const loom::Cell& c : list(*a.value, "rows")) {
    const loom::Value& f = *c.as_message();
    _live.settings.push_back({text(f, "path"), harmless(text(f, "name")), harmless(text(f, "group")), harmless(text(f, "meant")), harmless(text(f, "yours")), harmless(text(f, "says")), yes(f, "mine")});
  }
  ask_settings(); // something was another before this was heard
}

const Terminal::LiveSetting* Terminal::live_setting(const std::string& path) const {
  const auto at = std::ranges::find(_live.settings, path, &LiveSetting::path);
  return at == _live.settings.end() || path.empty() ? nullptr : &*at;
}

void Terminal::config_heard(const Arrival& a, const Asked& asked) {
  if (a.kind != Arrival::Kind::Answer || !a.value) return say(Said::By::Trouble, "", harmless(a.words));
  const std::string name = harmless(text(*a.value, "name")), words = harmless(text(*a.value, "words"));
  if (name.empty()) { // no such application is open, so it may have been meant for the terminal's own
    const std::string own = read_options().shown(asked.label, false);
    return say(Said::By::Terminal, "", own + (own.starts_with("There is no option") ? " And no application is open that is called so." : ""));
  }
  if (list(*a.value, "rows").empty()) return say(Said::By::Terminal, "", words.empty() ? "nothing can be set of " + name : words);
  if (asked.why == Asked::Why::Config) {
    if (!words.empty()) say(Said::By::Terminal, "", words);
    return say(Said::By::Terminal, "", harmless(text(*a.value, "shown"), true));
  }
  const std::filesystem::path file = path_of(text(*a.value, "file"));
  // A check looks at what is said, and has nobody to close an editor.
  if (const std::string wrong = Place::here().told.empty() && !Place::unseen ? open_text(file) : ""; !wrong.empty()) return say(Said::By::Trouble, "", wrong + ". The file is " + utf8(file));
  say(Said::By::Terminal, "", "What is yours of " + name + " is open: " + utf8(file) + ". Take the # in front of a row away, write your value, and save: it counts at once." + (words.empty() ? "" : " " + words + "."));
  window_ways.hide = would_cover(); // it would lie over the editor
}

void Terminal::live_heard(const Arrival& a, const Asked& asked) {
  const bool good = a.kind == Arrival::Kind::Answer && a.value;
  _pages_old = true;
  if (asked.why == Asked::Why::LiveAll) {
    _live_all_ask = 0, _live_all.clear();
    if (good)
      for (const loom::Cell& c : list(*a.value, "changed")) _live_all.push_back(text(*c.as_message(), "name"));
    return;
  }
  if (asked.why == Asked::Why::LiveDone) {
    _live.change = 0;
    _live.wrong = !good, _live.said = good ? "" : harmless(a.words), _live.said_of = _live.about;
    if (!good) _live.hand = {}, _live.wants.reset(), _live.sure_of = _live.ending, _live.sure_until = Clock::now() + std::chrono::seconds(12);
    const bool all = std::exchange(_live.ending, -1) == 0;
    if (good && all && _live.leaving >= 0) { // what stood is settled, and the place goes as it was told, unasked
      _live.leaving = -1, _live.changed.clear(), _live.seen.clear();
      if (const auto then = std::exchange(_live.then, nullptr)) then();
      return;
    }
    return send_live();
  }
  _live.ask = 0;
  if (!good) return void((_live.words = harmless(a.words), _live.fields.clear(), _live.seen.clear()));
  if (small(text(*a.value, "name")) != small(_live.of) && !text(*a.value, "name").empty()) return; // it is about the one from before
  if (yes(*a.value, "same")) return;
  _live.seen = text(*a.value, "seen"), _live.words = harmless(text(*a.value, "words")), _live.native = yes(*a.value, "native"), _live.more = yes(*a.value, "more");
  _live.fields.clear(), _live.changed.clear();
  for (const loom::Cell& c : list(*a.value, "fields")) {
    const loom::Value& f = *c.as_message();
    LiveValue v;
    v.path = text(f, "path"), v.name = harmless(text(f, "name")), v.kind = text(f, "kind"), v.value = text(f, "value"), v.deep = int(std::clamp<std::int64_t>(whole(f, "deep"), 0, 20));
    v.fixed = yes(f, "fixed"), v.why = harmless(text(f, "why")), v.by = harmless(text(f, "by")), v.low = number(text(f, "low")), v.high = number(text(f, "high"));
    for (const loom::Cell& n : list(f, "names")) v.names.push_back(harmless(n.as_text()));
    _live.fields.push_back(std::move(v));
  }
  for (const loom::Cell& c : list(*a.value, "changed")) {
    const loom::Value& f = *c.as_message();
    _live.changed.push_back({whole(f, "n"), text(f, "path"), harmless(text(f, "was")), harmless(text(f, "now")), harmless(text(f, "by")), text(f, "at"), harmless(text(f, "state"))});
  }
  ask_settings();
}

const LiveValue* Terminal::live_value(const std::string& path) const {
  const auto at = std::ranges::find(_live.fields, path, &LiveValue::path);
  return at == _live.fields.end() || path.empty() ? nullptr : &*at;
}
/// The group that it is in, by where it stands and not by its path: a name may have a stroke in it.
const LiveValue* Terminal::live_over(const LiveValue& v) const {
  for (std::size_t i = std::size_t(&v - _live.fields.data()); i-- > 0;)
    if (_live.fields[i].deep < v.deep || _live.fields[i].head()) return _live.fields[i].head() ? nullptr : &_live.fields[i];
  return nullptr;
}
/// What stands there now: what is under the hand, else what the session said.
std::string Terminal::live_now(const LiveValue& v) const { return _live.hand.path == v.path && Clock::now() < _live.hand.until ? _live.hand.value : v.value; }

/// One value in its row, or a group of them, and under the chosen one what can be done with it.
PageRow Terminal::live_row(int place, const LiveValue& v, int column, const std::string& name) {
  const InPlace& in = _in[place];
  PageRow r;
  const bool chosen = in.chosen == v.path;
  r.id = v.path, r.name = name, r.column = column, r.rows = 1, r.goes_on = r.spare = true; // the value itself is seen in a narrow place too
  auto changed = _live.changed.end(); // the last of it, which is what one key takes back
  for (auto c = _live.changed.begin(); c != _live.changed.end(); ++c)
    if (c->path == v.path) changed = c;
  if (v.group()) {
    const bool open = _live.open.contains(v.path);
    r.sign = open ? "\xe2\x96\xbe" : "\xe2\x96\xb8", r.words = v.value, r.tone = Tone::Faint;
    if (!open && v.kind == "group") { // what is in it, on one row
      std::string of;
      for (const LiveValue& in_it : _live.fields)
        if (in_it.deep == v.deep + 1 && in_it.path.starts_with(v.path + "/")) of += (of.empty() ? "" : " \xc2\xb7 ") + in_it.name + " " + (in_it.group() ? "\xe2\x80\xa6" : shown_as(in_it, live_now(in_it)));
      if (!of.empty()) r.words = of;
    }
    if (std::ranges::any_of(_live.changed, [&](const LiveChange& c) { return c.path.starts_with(v.path + "/"); })) r.right = "changed in it";
    if (chosen) r.deeds.push_back({open ? "\xe2\x86\x90" : "\xe2\x86\x92", open ? "close it" : "open it", [this, path = v.path, open] { open ? void(_live.open.erase(path)) : void(_live.open.insert(path)); }});
    return r;
  }
  const std::string now = live_now(v);
  r.words = shown_as(v, now).empty() ? "(empty)" : harmless(shown_as(v, now));
  r.sign = "\xc2\xb7", r.takes = !v.fixed, r.tone = v.fixed ? Tone::Faint : Tone::Plain;
  const LiveSetting* const set = live_setting(v.path); // of which there is what was meant, and what is one's own
  if (changed != _live.changed.end()) r.sign = "\xe2\x97\x8f", r.sign_tone = Tone::Ask, r.right = (set ? "not kept yet; was " : "was ") + changed->was + (small(changed->by) != small(_settings.name) ? ", by " + changed->by : set ? "" : ", by you");
  else if (set && set->mine) r.sign = "\xe2\x97\x8f", r.sign_tone = Tone::Mine, r.right = "yours; meant " + set->meant;
  else if (v.fixed) r.right = v.why.starts_with("its maker") ? "only to be read" : "not changed here";
  if (v.goes() && !v.yes_or_no()) {
    // A number that goes on by itself is 163 now and 161.66666666666663 a step before. A hand that takes hold of it takes the box that it sees.
    std::string& longest = _live.longest[v.path];
    if (r.words.size() > longest.size()) longest = r.words;
    r.as_wide = longest;
    r.drag = [this, path = v.path](double letters, bool over) {
      const LiveValue* v = live_value(path);
      if (!v) return std::string("(gone)");
      if (_live.drag_of != path) _live.drag_of = path, _live.drag_from = live_now(*v);
      const std::string to = dragged(*v, _live.drag_from, letters);
      if (to != live_now(*v)) set_live(path, to);
      else if (_live.hand.path == path) _live.hand.until = Clock::now() + held_for;
      _live.dragged_at = Clock::now();
      if (over) _live.drag_of.clear();
      return harmless(shown_as(*v, to));
    };
  }
  if (chosen) {
    std::string may = v.kind;
    if (!v.names.empty()) {
      may = "one of ";
      for (std::size_t i = 0; i < v.names.size(); ++i) may += (i ? ", " : "") + (v.names[i].empty() ? std::to_string(i) : v.names[i]);
    } else if (v.low && v.high) may += std::format(", from {} to {}", *v.low, *v.high);
    else if (!v.fixed && !v.yes_or_no()) may += "; no limits are said for it";
    r.more = v.fixed && !v.why.empty() ? v.why : may;
    if (set && !set->says.empty()) r.more = set->says + (set->says.ends_with('.') ? " " : ". ") + char(std::toupper(std::uint8_t(r.more[0]))) + r.more.substr(1) + (set->mine ? "; its maker meant " + set->meant : "") + ".";
    if (!v.fixed) {
      const auto step = [this, path = v.path](long long by) { return [this, path, by] { step_live(path, by); }; };
      if (v.yes_or_no()) r.deeds.push_back({"Space", now == "yes" ? "make it no" : "make it yes", step(1), true});
      else if (v.goes()) r.deeds.push_back({"\xe2\x86\x90", v.names.empty() ? "less" : "the one before", step(-1)}), r.deeds.push_back({"\xe2\x86\x92", v.names.empty() ? "more" : "the next", step(1), true, "with Shift by ten; or drag it"});
      if (!v.yes_or_no()) r.deeds.push_back({"Enter", "write another", [this, place, path = v.path] { write_live(place, path); }});
      if (!v.names.empty() && r.deeds.size() > 1) r.deeds[1].faint = "or drag it";
    }
    if (changed != _live.changed.end()) {
      r.deeds.push_back({"b", "take it back", [this, n = changed->n] { end_live(n, false, false); }, false, "to " + changed->was});
      r.deeds.push_back({"k", "keep it", [this, n = changed->n] { end_live(n, true, false); }, false, set ? "off the list, as yours" : "off the list, as its own"});
      if (!changed->state.empty()) r.talk.push_back({.sign = "!", .words = changed->state, .tone = Tone::Ask, .sign_tone = Tone::Ask});
    } else if (set && set->mine) r.deeds.push_back({"b", "as it was meant", [this, path = v.path, meant = set->meant] { set_live(path, meant); }, false, "back to " + set->meant});
  }
  if (!_live.said.empty() && _live.said_of == v.path) r.talk.push_back({.sign = "\xc3\x97", .words = _live.said, .tone = Tone::Bad, .sign_tone = Tone::Bad});
  return r;
}

/// The page: each value that can be changed in a box of its own, and under the chosen one what can be done with it.
Page Terminal::living_data(int place) {
  Page page;
  InPlace& in = _in[place];
  page.title = "Live", page.widest = 96, page.live = true;
  if (_live.of.empty()) { // which one?
    page.count = "which application?";
    PageRow row;
    static constexpr const char* marks = "asdfhjl";
    std::size_t n = 0;
    if (_status)
      for (const loom::Cell& c : list(*_status, "pieces"))
        if (const std::string name = text(*c.as_message(), "name"); n < 7) row.deeds.push_back({std::string(1, marks[n++]), one_line_of(name), [this, name] { live(name); }});
    if (row.deeds.empty()) return page.calm = !_stood.connected ? "no session is up here" : _status ? "no application is open" : "one moment", page;
    page.rows.push_back(std::move(row));
    return page;
  }
  page.title = "Live: " + one_line_of(_live.of);
  if (!_live.changed.empty()) page.count = std::format("changed live: {}", _live.changed.size()), page.loud = true;
  if (_live.leaving >= 0) {
    PageRow ask{.sign = "?", .words = std::format("{} live {} in {}. What is to become of {}?", _live.changed.size() == 1 ? "One change stands" : std::to_string(_live.changed.size()) + " changes stand", "", one_line_of(_live.of), _live.changed.size() == 1 ? "it" : "them"), .tone = Tone::Strong, .sign_tone = Tone::Ask};
    if (const auto two = ask.words.find("live  in"); two != std::string::npos) ask.words.replace(two, 8, "live in");
    ask.deeds = {{"k", _live.changed.size() == 1 ? "Keep it" : "Keep them", [this] { end_live(0, true, true); }, true, "as its own from now on"},
                 {"b", _live.changed.size() == 1 ? "Take it back" : "Take them back", [this] { end_live(0, false, true); }},
                 {"n", "Not yet", [this] { _live.leaving = -1; }, false, "stay here"}};
    page.rows.push_back(std::move(ask));
    for (const LiveChange& c : _live.changed) page.rows.push_back({.sign = "\xe2\x97\x8f", .words = std::format("{}: {}, and was {}", harmless(c.path), c.now, c.was), .tone = Tone::Faint, .right = c.by, .sign_tone = Tone::Ask});
    if (!_live.said.empty()) page.rows.push_back({.sign = "\xc3\x97", .words = _live.said, .tone = Tone::Bad, .sign_tone = Tone::Bad});
    return page;
  }
  if (_live.fields.empty()) {
    page.calm = _live.words.empty() ? !_stood.connected ? "no session is up here" : "one moment" : _live.words;
    page.deeds.push_back({"g", "Another application", [this] { look_into(""); }});
    return page;
  }
  const LiveValue* const only = live_value(_live.only);
  if (_live.settings.empty() && (_live.settings_ask || _live.settings_old)) return page.calm = "one moment", page; // or they would stand elsewhere at first
  if (!only) page.rows.push_back({.words = "What stands in a box can be changed: drag it, or go to it with the arrows. It counts at once in " + one_line_of(_live.of) + " itself.", .tone = Tone::Faint});

  // The one that is being written has its line under it, in whichever part it stands.
  if (const LiveValue* const v = live_value(_live.writes); v && in.chosen == v->path) {
    page.own.to = v->path, page.own.words = &_live.text, page.own.hint = "what it is to be";
    page.own.does = [this, path = v->path] { return "Enter: it is that in " + one_line_of(_live.of) + " at once; Esc leaves it"; };
    page.own.enter = [this, place, path = v->path] {
      const std::string to = _live.text;
      _live.writes.clear(), _live.text.clear();
      go_to(place), set_live(path, to);
    };
  }
  int widest = 8;
  std::string held; // where the settings stand among what it keeps: they have a part of their own
  for (const LiveSetting& set : _live.settings)
    if (live_value(set.path)) widest = std::max(widest, int(set.name.size())), held = set.path.substr(0, set.path.rfind('/'));
  std::vector<const LiveValue*> seen;
  int shut = 99; // what lies in a group that is folded is not shown
  int others = 0;
  for (const LiveValue& v : _live.fields) {
    if (only && !(&v == only || (!v.head() && only->path.starts_with(v.path + "/")))) {
      others += !v.head() && !v.group();
      continue;
    }
    if (!held.empty() && (v.path == held || (live_setting(v.path) && &v != only))) continue;
    if (!v.head() && v.deep > shut && &v != only) continue;
    shut = v.group() && !_live.open.contains(v.path) ? v.deep : 99;
    seen.push_back(&v);
    if (!v.head()) widest = std::max(widest, v.deep * 2 + int(v.name.size()));
  }
  widest = std::min(widest, 30) + 3;
  if (!held.empty() && !only) {
    const auto mine = std::ranges::count_if(_live.settings, &LiveSetting::mine);
    page.rows.push_back({.words = "How it is meant to be", .tone = Tone::Strong, .right = mine ? std::format("yours: {}", mine) : "as its maker meant it", .apart = true});
    if (!_live.settings_words.empty()) page.rows.push_back({.sign = "!", .words = _live.settings_words, .tone = Tone::Ask, .sign_tone = Tone::Ask});
    std::string group;
    for (const LiveSetting& set : _live.settings) {
      const LiveValue* const v = live_value(set.path);
      if (!v) continue;
      if (set.group != group) page.rows.push_back({.words = group = set.group, .tone = Tone::Faint, .apart = true});
      page.rows.push_back(live_row(place, *v, widest, set.name));
    }
    page.rows.push_back({.words = "How far it has come", .tone = Tone::Strong, .apart = true});
  }
  for (const LiveValue* at : seen) {
    const LiveValue& v = *at;
    if (v.head()) {
      page.rows.push_back({.words = v.name + ", " + v.kind, .tone = Tone::Faint, .apart = page.rows.size() > 1});
      continue;
    }
    PageRow r = live_row(place, v, widest, std::string(std::size_t(v.deep) * 2, ' ') + v.name);
    if (&v == only && std::ranges::none_of(_live.changed, [&](const LiveChange& c) { return c.path == v.path; })) r.sign = "\xe2\x86\x92", r.sign_tone = Tone::Ask, r.tone = Tone::Strong;
    page.rows.push_back(std::move(r));
  }
  if (only) page.rows.push_back({.id = the_others, .sign = "\xe2\x96\xb8", .words = std::format("and {} other values that it keeps", others), .tone = Tone::Faint, .apart = true});
  // One that is no row now: its group was folded, or it is gone.
  if (!_live.said.empty() && std::ranges::none_of(page.rows, [&](const PageRow& r) { return r.id == _live.said_of && !r.id.empty(); }))
    page.rows.push_back({.sign = "\xc3\x97", .words = _live.said, .tone = Tone::Bad, .sign_tone = Tone::Bad, .apart = true});
  for (const LiveChange& c : _live.changed)
    if (!live_value(c.path)) page.rows.push_back({.sign = "\xe2\x97\x8f", .words = harmless(c.path) + " was changed live, and is not there any more", .tone = Tone::Faint, .right = "was " + c.was, .sign_tone = Tone::Ask});
  if (_live.more) page.rows.push_back({.words = "There is more than is shown here.", .tone = Tone::Faint});
  // Where the chosen one has that key itself, it is that one's.
  const LiveSetting* const chosen = live_setting(in.chosen);
  if (!_live.changed.empty() && !(chosen && chosen->mine) && std::ranges::none_of(_live.changed, [&](const LiveChange& c) { return c.path == in.chosen; })) {
    const LiveSetting* const last = live_setting(_live.changed.back().path);
    page.deeds.push_back({"b", "Take back the last", [this] { end_live(_live.changed.back().n, false, false); }, false, last ? last->name : harmless(_live.changed.back().path)});
  }
  if (std::ranges::any_of(_live.settings, &LiveSetting::mine)) page.deeds.push_back({"h", "Hand on what is yours", [this] { begin_line("live " + _live.of + " give "); }, false, "as a small file"});
  page.deeds.push_back({"g", "Another application", [this, place] { if (!leave_live(place, [this] { look_into(""); })) look_into(""); }});
  return page;
}

bool Terminal::live_to_settle() const {
  return std::ranges::any_of(_live.changed, [this](const LiveChange& c) { return !live_setting(c.path); });
}

/// Before a place goes, or is for something else: whether what stands changed has to be asked about there first. `then` is what was
/// meant, and is done once that is settled. Nothing is asked while another place shows the same.
bool Terminal::leave_live(int place, std::function<void()> then) {
  if (holds(place).what(place) != "live" || !live_to_settle()) return false;
  if (std::ranges::any_of(_in, [&](const auto& each) { return each.first != place && each.first != over_all && holds(each.first).what(each.first) == "live"; })) return false;
  _live.leaving = place, _live.then = std::move(then), _live.said.clear(), _live.writes.clear();
  if (_edit) leave_edit(); // the keys are the question's
  if (_in.contains(place)) _in[place].settings = false;
  return go_to(place), true;
}

void Terminal::step_live(const std::string& path, long long by) {
  const LiveValue* v = live_value(path);
  if (!v || !v->goes()) return;
  if (const std::string to = further(*v, live_now(*v), by); to != live_now(*v)) set_live(path, to);
}

/// A line under it, with what stands there now: to be mended, or written over.
void Terminal::write_live(int place, const std::string& path) {
  const LiveValue* v = live_value(path);
  if (!v || v->fixed || v->group()) return;
  InPlace& in = _in[place];
  in.chosen = path, _live.writes = path, _live.text = live_now(*v), _live.said.clear();
  (void)in.view->show(page_of(place), path, in.view->at(), arrangement().buttons);
  in.view->write();
}

/// A key in such a place that is no letter. Whether it was one of its own.
bool Terminal::live_hears(int place, const Stroke& s) {
  InPlace& in = _in[place];
  if (in.chosen == the_others && !s.again && (s.key == Key::Enter || s.key == Key::PadEnter || s.key == Key::Space || s.key == Key::Right)) return in.chosen = std::exchange(_live.only, {}), _pages_old = true;
  const LiveValue* v = live_value(in.chosen);
  if (!v || _live.leaving >= 0) return false;
  const bool side = s.key == Key::Left || s.key == Key::Right;
  if (v->group()) {
    const bool open = _live.open.contains(v->path);
    if (side || (!s.again && (s.key == Key::Enter || s.key == Key::PadEnter || s.key == Key::Space))) {
      if (side ? s.key == Key::Right : !open) _live.open.insert(v->path);
      else if (open) _live.open.erase(v->path);
      else if (const LiveValue* up = live_over(*v); side && up) in.chosen = up->path;
      return _pages_old = true;
    }
    return false;
  }
  if (side && v->goes()) return step_live(v->path, (s.key == Key::Left ? -1 : 1) * (s.shift ? 10 : 1)), true;
  if (side && s.key == Key::Left && !s.again)
    if (const LiveValue* up = live_over(*v)) return in.chosen = up->path, _pages_old = true;
  if (s.again) return side;
  if (s.key == Key::Space && v->yes_or_no()) return step_live(v->path, 1), true;
  if (s.key == Key::Enter || s.key == Key::PadEnter) return v->yes_or_no() ? step_live(v->path, 1) : write_live(place, v->path), true;
  return false;
}

/// A click on a row: a group opens and closes, and of a value it stands there what can be done with it. Nothing that runs is changed
/// by that. In the box that has the value the click is for that: it is written there, and a yes becomes a no.
void Terminal::live_clicked(int place, const std::string& path) {
  if (path == the_others) return _in[place].chosen = std::exchange(_live.only, {}), go_to(place);
  const LiveValue* v = live_value(path);
  InPlace& in = _in[place];
  if (v && v->group()) _live.open.contains(path) ? void(_live.open.erase(path)) : void(_live.open.insert(path));
  const bool box = v && !_by_letter && !v->group() && !v->fixed && in.view->at_box(path) && Clock::now() - _live.dragged_at > std::chrono::milliseconds(300);
  in.chosen = path;
  go_to(place);
  if (box) v->yes_or_no() ? step_live(path, 1) : write_live(place, path);
}

} // namespace terminal
