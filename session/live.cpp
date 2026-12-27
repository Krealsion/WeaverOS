// `live`: what a running application keeps, as it is now, and one value of it changed while it runs.
//
// An application keeps fields that have names (ZEN_KEEP), and says all of them when the session asks how it stands, as it
// does when they are put down. A change is a message to it, `zengine.Change`, and nobody writes into its memory: Zengine's
// stage, which is in each application, takes the value where it fits the member that it is for, and leaves it where not. So
// this needs no line of the application's.
//
// That it fits the member is not that it fits the application: a kind that is a place in a list of five is not ninety-nine. So
// each change is tried in the same turn, with one look at it. Where the application falls by it, or breaks down, it has the
// value from before again, and whoever changed it is told. For some seconds after, the same is done when it falls then.
//
// What was changed stands in a list until it is taken back, or kept, which means that it is the application's own from then on.

#include "inside.hpp"
#include "desk.hpp"
#include "session.hpp"
#include "small.hpp"

#include <theme.hpp>

#include <algorithm>
#include <format>

namespace living {

using namespace inside;

namespace {

constexpr std::size_t most_changes = 100;
constexpr double tried_for = 3000;  ///< how long after a change a fall is taken for its doing, in milliseconds
constexpr double one_gesture = 700; ///< changes of one field that come so soon after each other are one, also where it goes on by itself meanwhile
constexpr double looks_again = 120; ///< who waits for what is new hears of it so often at most, in milliseconds
constexpr double waits_for = 20000; ///< and hears after so long that nothing was

/// "#f2b84b", as a person's window says it; anything else is the amber that WeaverOS has by itself.
zen::Color colour_said(const std::string& s) {
  const bool is = s.size() == 7 && s[0] == '#' && std::ranges::all_of(s.substr(1), [](unsigned char c) { return std::isxdigit(c) != 0; });
  return zen::Color::hex(is ? std::uint32_t(std::stoul(s.substr(1), nullptr, 16)) : 0xf2b84b);
}

} // namespace

/// All that a piece keeps, as it stands between two of its steps; nothing when it cannot be read.
std::optional<zen::Kept> Session::kept_of(const Piece& p) const {
  try {
    auto all = zen::Kept::from_bytes(zen::as_text(zen::held_by(const_cast<loom::Switchboard&>(_bus), p.id).kept));
    if (!all || !all->map()) return {};
    say_limits(p, *all);
    return all;
  } catch (const std::exception&) {
    return {};
  }
}

msg::LiveFields Session::look_live(const msg::LookLive& m, bool person) {
  msg::LiveFields out;
  if (m.name.empty()) {
    for (const LiveChange& c : _live) out.changed.push_back(change_as_said(c, person));
    if (out.changed.empty()) out.words = "nothing is changed live";
    return out;
  }
  Piece* const p = piece_named(m.name);
  if (!p) return out.words = "nothing called '" + one_line(m.name, 60) + "' is open", out;
  out.name = p->name, out.native = !p->boxed;
  if (person) p->live_until = now_ms() + 1500;
  if (person && p->live_colour != m.colour) p->live_colour = m.colour, p->live = false; // it is drawn anew
  const auto all = kept_of(*p);
  const zen::Kept* states = all ? all->find("states") : nullptr;
  if (!states || !states->list() || states->list()->empty()) return out.words = "'" + p->name + "' does not say what it keeps", out;
  for (const LiveChange& c : _live)
    if (c.piece == p->name) out.changed.push_back(change_as_said(c, person));
  Fields fields = fields_of(*all, person, [&](const std::string& path) {
    const auto c = std::ranges::find_if(_live, [&](const LiveChange& each) { return each.piece == p->name && each.path == path; });
    return c == _live.end() ? std::string{} : c->by;
  });
  // By what is said here, and nothing else: an agent could else tell from it whether a value is the one that it guesses.
  std::string signs;
  for (const msg::LiveField& f : fields.all) signs += f.path + "\n" + f.name + "\n" + f.kind + "\n" + f.value + "\n" + f.why + f.by + "\n";
  for (const auto& c : out.changed) signs += std::format("{} {} {}\n", c.n, c.path, c.state);
  out.seen = std::format("{:016x}", std::hash<std::string>{}(signs));
  if (out.seen == m.seen) return out.same = true, out.changed.clear(), out;
  out.fields = std::move(fields.all), out.more = fields.more;
  if (out.fields.empty()) out.words = "'" + p->name + "' keeps nothing that has a name";
  else if (!person) out.words = "what stands in them is for a person to see: this is what there is, and of which kind";
  return out;
}

msg::LiveChanged Session::change_as_said(const LiveChange& c, bool person) const {
  msg::LiveChanged out;
  out.n = c.n, out.name = c.piece, out.path = c.path, out.by = c.by, out.at = c.at, out.state = c.state;
  if (person) out.was = c.was_said, out.now = c.now_said;
  return out;
}

// ---- a change ----

bool Session::well(const Piece& p) {
  return !p.stopped && !p.quits && !broke_down(p) && std::ranges::none_of(_trapped, [&](loom::WeaveId each) { return each.value == p.id.value; });
}

/// Told to it, and looked at once: whether it stands after that. It may have fallen by it in its box, and been made anew
/// there, or have broken down; or it is not there any more, as what comes of a message may take it out.
bool Session::told_and_well(loom::WeaveId id, const std::string& whole, const zen::Kept& value) {
  const std::size_t before = _trapped.size();
  tell(id, zen::msg::Change{whole, zen::as_bytes(value.to_bytes())});
  drain();
  if (Piece* p = piece_of(id)) step(*p, 0);
  drain();
  Piece* const p = piece_of(id);
  const bool fell = std::any_of(_trapped.begin() + std::ptrdiff_t(std::min(before, _trapped.size())), _trapped.end(), [&](loom::WeaveId each) { return each.value == id.value; });
  return p && !fell && !p->stopped && !p->quits && !broke_down(*p);
}

/// All that it kept once, in the place of what it keeps now; and whether it stands with that.
bool Session::has_again(loom::WeaveId id, zen::Kept all) {
  if (all.map()) std::erase_if(*all.map(), [](const auto& each) { return each.first == "trouble"; });
  tell(id, zen::msg::Recall{zen::as_bytes(all.to_bytes())});
  drain();
  if (Piece* const p = piece_of(id)) step(*p, 0);
  drain();
  Piece* const p = piece_of(id);
  return p && well(*p);
}

/// It has that value again, and goes on from there.
void Session::back_to(loom::WeaveId id, const std::string& whole, const zen::Kept& was) {
  Piece* p = piece_of(id);
  if (p && (broke_down(*p) || p->quits)) {
    // It stands still, or is about to end, until it is given a state. All of it as it is now, but for that value.
    if (std::exchange(p->quits, false)) p->paused = p->ended = false;
    auto all = kept_of(*p);
    if (zen::Kept* at = all ? all->at(whole) : nullptr) {
      *at = was;
      if (all->map()) std::erase_if(*all->map(), [](const auto& each) { return each.first == "trouble"; });
      tell(id, zen::msg::Recall{zen::as_bytes(all->to_bytes())});
      drain();
    }
  }
  // The box gives a piece four falls, and this one was not its own doing: it is made anew there, with that count, and has no
  // files until it is handed them.
  if (p = piece_of(id); p && p->boxed && !p->stopped && !well(*p)) {
    // It may fall over that value as it is given back what it kept, too: then it has all of that but for this one.
    auto all = kept_of(*p);
    zen::Kept* const at = all ? all->at(whole) : nullptr;
    if (at) *at = was;
    if (made_anew(*p, at ? &*all : nullptr)) p->faults = 0, drain();
  }
  if (piece_of(id)) (void)told_and_well(id, whole, was);
  if (p = piece_of(id); p) p->trouble.clear();
  std::erase_if(_trapped, [&](loom::WeaveId each) { return each.value == id.value; }); // that is dealt with, and no trouble of its own
}

bool Session::alter(const std::string& name, const std::string& path, const std::string& words, const zen::Kept* exactly, bool sure, const std::string& by, LiveChange* done, std::string* said) {
  const auto no = [&](std::string why) { return *said = std::move(why), false; };
  Piece* p = piece_named(name);
  if (!p) return no("nothing called '" + one_line(name, 60) + "' is open");
  const loom::WeaveId id = p->id;
  const std::string its = p->name;
  if (p->stopped) return no("'" + p->name + "' is stopped, and hears nothing until it is reloaded");
  if (p->quits) return no("'" + p->name + "' asked to end, and stands still until it plays again");
  if (p->to_pick_up || !_kernel->accepts(p->id, zen::msg::Change::zen_name, zen::msg::Change::zen_version)) return no("'" + p->name + "' does not hear such a change: it was built with another Zengine, or has only just begun");
  const auto all = kept_of(*p);
  const auto where = all ? where_is(*all, path) : std::nullopt;
  const std::string whole = where ? where->whole() : "";
  const zen::Kept* const at = where ? all->at(whole) : nullptr;
  if (!at) return no("there is no '" + one_line(path, 80) + "' in '" + p->name + "' now");
  const zen::Kept was = *at;
  const auto may = limits_at(*all, *where);
  const auto said_of = [&](const zen::Kept& v) { return inside::named(v, may); };
  std::string why;
  const auto to = exactly ? std::optional(*exactly) : read_as(was, words, may, &why);
  if (!to) return no(one_line(path, 80) + " stays as it is: " + why);
  // Its maker said what fits, and by that it was read just now (say_limits).
  const std::string setting = setting_of(*p, path);
  const bool fits = !setting.empty() && std::string_view(p->set.list->options[p->set.list->place_of(setting)].kind) != "words";
  if (*to == was) return no(one_line(path, 80) + " is " + said_of(was) + " already");
  if (std::string(kind_of(*to)) != kind_of(was) && !(to->is_number() && was.is_number())) return no(one_line(path, 80) + " is of another kind by now, and stays as it is");

  // Should a native one bring the session down by it, it comes back as it was put down here, and is not to blame for that: what
  // is tried is written down first.
  if (!p->boxed) {
    if (!sure && !fits && !_may_fall.contains(p->name)) {
      _may_fall.insert(p->name), write_live(); // said once for each, for good
      return no(std::format("CAREFUL: '{}' is native. A value that it cannot bear ends the whole session, with every window, until all of it is back some seconds later. Nothing is changed yet: once more does it, and this is not said again of '{}'", p->name, p->name));
    }
    if (!sure && std::ranges::any_of(_live_fell, [&](const LiveTried& each) { return each.piece == p->name && each.path == one_line(path, 80) && each.to == one_line(written(*to), 60); }))
      return no(std::format("'{}' brought the session down by just that before: {} as {}. It stays as it is", p->name, one_line(path, 80), one_line(written(*to), 60)));
    // While one value is dragged, what it kept before the first of it stands.
    if (now_ms() >= p->tried_until || _live_tried.path != one_line(path, 80)) (void)put_down(*p);
    p->tried_until = now_ms() + tried_for;
    _live_tried = {p->name, one_line(path, 80), one_line(written(*to), 60)};
    write_live();
  }
  const bool paused = p->paused;
  const bool bears = told_and_well(id, whole, *to);
  if (!piece_of(id)) {
    if (_live_tried.piece == its) _live_tried = {}, write_live();
    return no("'" + its + "' closed by it, and is not open any more");
  }
  if (!bears) {
    const char* const how = (p = piece_of(id))->quits ? "wants to end" : p->boxed ? "fell" : "broke down";
    back_to(id, whole, was);
    if (p = piece_of(id); !p) return no("'" + its + "' closed by it, and is not open any more");
    p->tried_until = 0, p->paused = paused;
    if (!p->boxed) _live_tried = {}, write_live();
    return no(std::format("'{}' cannot bear {} as {}: it {} by it, and has {} again", p->name, one_line(path, 80), said_of(*to), how, said_of(was)));
  }
  p = piece_of(id);
  const auto now = kept_of(*p);
  const zen::Kept* const is = now ? now->at(whole) : nullptr;
  if (!is || !as_asked(*is, *to)) {
    if (is && *is != was) return no(std::format("'{}' made {} of it, and not {}", p->name, said_of(*is), said_of(*to)));
    return no(std::format("'{}' did not take it: {} is {} as before, and {} does not fit there", p->name, one_line(path, 80), said_of(was), said_of(*to)));
  }
  set_by_hand(*p, path, *is);
  *done = {.n = 0, .piece = p->name, .path = path, .by = by, .at = local_time(), .state = "", .was = was, .now = *is, .before = was, .was_said = said_of(was), .now_said = said_of(*is), .before_said = said_of(was), .since = now_ms(), .steps = p->steps_taken};
  return true;
}

/// Whoever changed it heard that it is so, a moment before the application fell by it. In one sentence what became of that.
void Session::does_not_stand(const LiveChange& c, const char* how) {
  if (c.asker.valid()) tell(c.asker, msg::OnItsWay{c.piece, std::format("{} {} a moment after its {} was made {}. It goes on, with {} as before", c.piece, how, one_line(c.path, 80), c.now_said, c.before_said)});
}

void Session::change_live(const msg::ChangeLive& m, const std::string& by, loom::WeaveId asker, std::string* said, bool* ok) {
  LiveChange c;
  *ok = alter(m.name, m.path, m.to, nullptr, m.sure, by, &c, said);
  c.asker = asker;
  // What stood there and what was put there is for who changed it. The notes are read by others too, and have the name alone.
  if (!*ok) return note(as_written(m.name), std::format("{} tried to change {} live, and it is as it was", by, one_line(m.path, 80)), false); // `said` has why
  // What one person makes of one field is one change, from where it began. Where the application made something of its own of it
  // in between, that is what the next one is taken back to.
  const auto same = std::ranges::find_if(_live, [&](const LiveChange& each) {
    return each.piece == c.piece && each.path == c.path && each.by == c.by && (as_asked(c.was, each.now) || c.since - each.since < one_gesture);
  });
  if (same != _live.end()) {
    c.n = same->n, c.was = same->was, c.was_said = same->was_said;
    _live.erase(same);
  } else {
    c.n = ++_live_n;
    note(c.piece, std::format("{} changed {} live", by, one_line(c.path, 80)), false);
  }
  *said = std::format("{} of {} is {} now, and was {}. `live {} back` takes it back", one_line(c.path, 80), c.piece, c.now_said, c.was_said, c.piece);
  if (c.now == c.was) { // it was dragged there and back: nothing of it stands
    *said = std::format("{} of {} is {} again", one_line(c.path, 80), c.piece, c.was_said);
    return write_live();
  }
  _live.push_back(std::move(c));
  if (_live.size() > most_changes) _live.erase(_live.begin());
  write_live();
}

void Session::end_live(const msg::EndLive& m, const std::string& by, std::string* said, bool* ok) {
  const std::string name = as_written(m.name);
  std::vector<std::int64_t> these; // the last first, so that each finds what it left
  for (const LiveChange& each : _live)
    if (same_name(each.piece, name) && (m.n == 0 || each.n == m.n)) these.insert(these.begin(), each.n);
  *ok = false;
  if (these.empty()) return void(*said = m.n ? "there is no change " + std::to_string(m.n) + " of '" + one_line(name, 60) + "' in the list" : "nothing of '" + one_line(name, 60) + "' was changed live");
  if (!m.all) these.resize(1);
  int done = 0;
  std::string wrong;
  for (const std::int64_t n : these) {
    std::string words;
    if (end_one(n, m.keep, m.sure, by, &words)) ++done, *said = words;
    else if (wrong.empty()) wrong = words;
  }
  write_live();
  *ok = wrong.empty();
  if (!*ok) *said = done ? std::format("{} of {} are done. {}", done, these.size(), wrong) : wrong;
  else if (these.size() > 1) *said = std::format("{} changes of {} are {}", these.size(), as_written(m.name), m.keep ? "its own from now on" : "taken back");
}

bool Session::end_one(std::int64_t n, bool keep, bool sure, const std::string& by, std::string* said) {
  const auto at = std::ranges::find(_live, n, &LiveChange::n);
  const LiveChange c = *at;
  const std::string what = one_line(c.path, 80);
  if (keep) {
    _live.erase(at);
    note(c.piece, std::format("{} keeps {} as it was changed live", by, what), false);
    if (Piece* const p = piece_named(c.piece); p && !setting_of(*p, c.path).empty()) {
      if (const std::string name = setting_of(*p, c.path); !p->set.waits.contains(name)) p->set.waits[name] = setting_now(*p, name), p->set.waits_since = now_ms() - tried_for; // it stands there already, as one that was not kept
      return *said = what + " stays " + c.now_said + ", and is yours from now on", true;
    }
    return *said = what + " stays " + c.now_said + ", and is its own from now on", true;
  }
  const Piece* const p = piece_named(c.piece);
  if (!p) return *said = "'" + c.piece + "' is not open now. Open it, and it can be taken back", false;
  const auto all = kept_of(*p);
  const auto where = all ? where_is(*all, c.path) : std::nullopt;
  const zen::Kept* const is = where ? all->at(where->whole()) : nullptr;
  if (!is) {
    if (!all) return *said = "'" + c.piece + "' does not say how it stands now, so nothing is taken back", false;
    _live.erase(at);
    return *said = "there is no '" + what + "' in '" + c.piece + "' any more, so there is nothing to take back", false;
  }
  if (!as_asked(*is, c.now) && !as_asked(*is, c.was) && !sure)
    return *said = std::format("{} is {} by now, and not the {} that was set. Taking it back would make it {}: once more does that", what, inside::named(*is, limits_at(*all, *where)), c.now_said, c.was_said), false;
  LiveChange back;
  if (!as_asked(*is, c.was) && !alter(c.piece, c.path, "", &c.was, true, by, &back, said)) return false;
  std::erase_if(_live, [&](const LiveChange& each) { return each.n == n; });
  note(c.piece, std::format("{} took back what was changed live of {}", by, what), false);
  return *said = what + " of " + c.piece + " is " + c.was_said + " again", true;
}

/// Over its picture, while a person looks into it: a frame, and the word for it. It is drawn here and not by the application,
/// which can neither leave it out nor make it look so by itself in another place: over its own picture this lies on top.
std::vector<zen::Mark> Session::live_mark(const Piece& p) const {
  if (!p.live || !p.screen->wished()) return {};
  const zen::Vector2 size = p.screen->size() / p.screen->density();
  zen::Graphics g(size, p.assets.get());
  const zen::Color colour = colour_said(p.live_colour), ink = living::theme::contrast(zen::colors::white, colour) > living::theme::contrast(zen::colors::black, colour) ? zen::colors::white : zen::colors::black;
  g.draw_rectangle({0, 0, size.x, size.y}, colour, 3);
  g.draw_rectangle({3, 3, size.x - 6, size.y - 6}, ink.faded(0.45), 1); // so that it is seen on a picture of that very colour
  const std::string word = "live";
  const zen::Vector2 wide = zen::Font::basic()->measure(word, 13);
  g.fill_rectangle({size.x - wide.x - 19, 0, wide.x + 19, wide.y + 7}, colour, 4);
  g.draw_text(word, {size.x - wide.x - 10, 2}, 13, ink);
  return zen::read_ink(g.take_ink());
}

std::vector<zen::Mark> Session::signs_over(const Piece& p) const {
  std::vector<zen::Mark> out = mark_of(p);
  for (const auto& more : {words_over(p), p.unkept.empty() ? lacks_mark(p) : unkept_mark(p), making_mark(p), live_mark(p)}) out.insert(out.end(), more.begin(), more.end());
  return out;
}

/// Each turn: what was asked, and whether one that was changed a moment ago bears it.
void Session::live_turn() {
  for (LiveLook& look : _live_looks) {
    if (look.told) continue;
    Piece* const p = piece_named(look.m.name);
    if (p && look.person) p->live_until = now_ms() + 1500;
    if (now_ms() < look.next) continue;
    look.next = now_ms() + looks_again;
    // One that took no step and was not told anything stands as it stood.
    if (p && p->steps_taken == look.steps && _live_news == look.news && now_ms() < look.until) continue;
    look.steps = p ? p->steps_taken : 0, look.news = _live_news;
    if (!look_live(look.m, look.person).same || now_ms() >= look.until) look.told = true, tell(_desk_id, LiveNews{look.key});
  }
  std::erase_if(_live_looks, [](const LiveLook& look) { return look.told; });
  for (auto& p : _pieces)
    if (const bool looked = p->live_until > now_ms(); looked != p->live && !p->stopped && !p->to_pick_up) p->live = looked, step(*p, 0); // a picture anew, with the frame or without
  for (auto& [key, does] : std::exchange(_live_asked, {})) {
    std::string said;
    bool ok = false;
    does(&said, &ok);
    tell(_desk_id, Answered{key, ok, said});
  }
  if (!_live_tried.piece.empty()) // it has borne it long enough, or is not there any more
    if (const Piece* p = piece_named(_live_tried.piece); !p || now_ms() > p->tried_until) _live_tried = {}, write_live();
  if (_live.empty()) return;
  for (const LiveChange& c : _live)
    if (const Piece* p = c.looked ? nullptr : piece_named(c.piece); p && !p->to_pick_up && p->steps_taken > 0) {
      look_what_stands(*p);
      break; // the list may be another now
    }
  (void)falls_by_a_change();
}

/// Each change is watched for some seconds. What an application fell by is as it was before that; true when there was one.
bool Session::falls_by_a_change() {
  const double now = now_ms();
  for (std::size_t i = _live.size(); i-- > 0;) { // the last first: it is the likeliest, where several were changed just now
    LiveChange& c = _live[i];
    if (now - c.since > tried_for) continue;
    Piece* const p = piece_named(c.piece);
    if (!p) continue;
    const auto all = kept_of(*p);
    const auto where = all ? where_is(*all, c.path) : std::nullopt;
    if (well(*p)) {
      if (c.tried || p->steps_taken <= c.steps + 2) continue;
      c.tried = true; // it took some steps with it
      const zen::Kept* const is = where ? all->at(where->whole()) : nullptr;
      if (is && as_asked(*is, c.was)) c.state = "it works this out anew at each step, so the change did not stay", write_live();
      continue;
    }
    const LiveChange was = c;
    const char* const how = p->quits ? "wanted to end" : p->boxed ? "fell" : "broke down";
    const loom::WeaveId id = p->id;
    if (where) back_to(id, where->whole(), was.before);
    if (Piece* const back = piece_of(id)) set_by_hand(*back, was.path, was.before);
    const auto at = std::ranges::find(_live, was.n, &LiveChange::n);
    if (at != _live.end() && as_asked(was.before, was.was)) _live.erase(at);
    else if (at != _live.end()) at->now = was.before, at->now_said = was.before_said, at->before = was.was, at->before_said = was.was_said; // it bore that. Should it not, there is where all of it began
    write_live();
    note(was.piece, std::format("it {} right after {} was changed live, so that is as it was before", how, one_line(was.path, 80)), true);
    does_not_stand(was, how);
    return true; // the list is another now
  }
  return false;
}

/// It closed itself. Where that came of a change just now, what it keeps is as it was before, or it would close each time that it is opened.
void Session::ends_by_a_change(const Piece& p) {
  const auto c = std::find_if(_live.rbegin(), _live.rend(), [&](const LiveChange& each) { return each.piece == p.name && now_ms() - each.since < tried_for; });
  if (c == _live.rend()) return;
  const LiveChange was = *c;
  const auto all = kept_of(p);
  if (const auto where = all ? where_is(*all, was.path) : std::nullopt) tell(p.id, zen::msg::Change{where->whole(), zen::as_bytes(was.was.to_bytes())}), drain();
  if (Piece* const its = piece_named(was.piece)) set_by_hand(*its, was.path, was.was);
  std::erase_if(_live, [&](const LiveChange& each) { return each.n == was.n; });
  write_live();
  note(was.piece, std::format("it closed itself right after {} was changed live, so that is as it was before", one_line(was.path, 80)), true);
}

// ---- the list, over a restart ----

void Session::write_live() {
  ++_live_news;
  zen::Kept::List rows;
  for (const LiveChange& c : _live) {
    zen::Kept row(zen::Kept::Map{});
    row["n"] = c.n, row["piece"] = c.piece, row["path"] = c.path, row["by"] = c.by, row["at"] = c.at, row["state"] = c.state, row["was"] = c.was, row["now"] = c.now, row["was_said"] = c.was_said, row["now_said"] = c.now_said;
    rows.push_back(std::move(row));
  }
  zen::Kept all(zen::Kept::Map{});
  all["n"] = _live_n, all["changed"] = zen::Kept(std::move(rows));
  zen::Kept::List told;
  for (const std::string& each : _may_fall) told.push_back(each);
  all["told"] = zen::Kept(std::move(told));
  const auto row_of = [](const LiveTried& each) {
    zen::Kept row(zen::Kept::Map{});
    row["piece"] = each.piece, row["path"] = each.path, row["to"] = each.to;
    return row;
  };
  if (!_live_tried.piece.empty()) all["tried"] = row_of(_live_tried);
  zen::Kept::List fell;
  for (const LiveTried& each : _live_fell) fell.push_back(row_of(each));
  all["fell"] = zen::Kept(std::move(fell));
  if (!write_file(_options.home / "live.json", all.to_text())) note("", "live.json could not be written: what was changed live is known until the session ends", true);
}

void Session::read_live() {
  const auto text = read_file(_options.home / "live.json");
  const auto all = text ? zen::Kept::from_text(*text) : std::nullopt;
  const auto tried_of = [](const zen::Kept& row) {
    const auto words = [&](const char* key) {
      const zen::Kept* k = row.find(key);
      return k && k->as_text() ? *k->as_text() : std::string{};
    };
    return LiveTried{words("piece"), words("path"), words("to")};
  };
  if (const zen::Kept* tried = all ? all->find("tried") : nullptr) _live_tried = tried_of(*tried);
  if (const zen::Kept* fell = all ? all->find("fell") : nullptr; fell && fell->list())
    for (const zen::Kept& each : *fell->list()) _live_fell.push_back(tried_of(each));
  if (const zen::Kept* told = all ? all->find("told") : nullptr; told && told->list())
    for (const zen::Kept& each : *told->list())
      if (each.as_text()) _may_fall.insert(*each.as_text());
  const zen::Kept *rows = all ? all->find("changed") : nullptr, *n = all ? all->find("n") : nullptr;
  if (!rows || !rows->list()) return;
  _live_n = n ? n->as_whole().value_or(0) : 0;
  for (const zen::Kept& row : *rows->list()) {
    const auto words = [&](const char* key) {
      const zen::Kept* k = row.find(key);
      return k && k->as_text() ? *k->as_text() : std::string{};
    };
    const zen::Kept *was = row.find("was"), *now = row.find("now"), *number = row.find("n");
    if (!was || !now || !number || !number->as_whole()) continue;
    _live.push_back({.n = *number->as_whole(), .piece = words("piece"), .path = words("path"), .by = words("by"), .at = words("at"), .state = words("state"), .was = *was, .now = *now, .was_said = words("was_said"), .now_said = words("now_said"), .since = -1e9, .steps = 0, .tried = true, .looked = false});
    _live_n = std::max(_live_n, _live.back().n);
  }
}

/// The session ended by this one: whether it was tried with something just then, which is not its own doing. Said once.
bool Session::fell_by_a_change(const std::string& piece) {
  if (_live_tried.piece.empty()) return false;
  const LiveTried was = std::exchange(_live_tried, {});
  if (was.piece == piece) _live_fell.push_back(was);
  if (_live_fell.size() > most_changes) _live_fell.erase(_live_fell.begin());
  write_live();
  if (was.piece != piece) return false;
  note(piece, std::format("it brought the session down right after {} was changed live. That is as it was before, and is not counted against it", was.path), true);
  return true;
}

/// After a start: a change that went with a fall is on the list no more.
void Session::look_what_stands(const Piece& p) {
  const auto all = kept_of(p);
  if (!all) return;
  bool gone = false;
  for (LiveChange& c : _live) {
    if (c.looked || c.piece != p.name) continue;
    c.looked = true;
    const auto where = where_is(*all, c.path);
    const std::string whole = where ? where->whole() : "";
    const zen::Kept* const is = whole.empty() ? nullptr : all->at(whole);
    if (is && !as_asked(*is, c.was)) continue; // it stands, or is another by now
    note(p.name, std::format("{} was changed live, and is as it was before", one_line(c.path, 80)), false);
    c.n = -1, gone = true;
  }
  if (gone) std::erase_if(_live, [](const LiveChange& c) { return c.n < 0; }), write_live();
}

// ---- the desk ----

void Desk::does(const msg::LookLive& m, loom::Mail& mail) {
  const bool person = who::may(who::Rule::look_live, _s->standing(mail.sender()));
  msg::LiveFields now = _s->look_live(m, person);
  if (!now.same) return (void)mail.answer(now);
  // One wait for each who asks: who asks again has given up on the one before.
  std::erase_if(_looking, [&](const LookWaits& each) {
    if (each.of.value != mail.sender().value) return false;
    (void)loom::answer_deferred(each.answer, mail, now);
    return _s->live_waits_no_more(each.key), true;
  });
  _looking.push_back({_s->live_waits(m, person), mail.sender(), m, person, mail.defer_answer()});
}
void Desk::does(const LiveNews& m, loom::Mail& mail) {
  if (mail.sender() != _s->conductor_id()) return;
  const auto at = std::ranges::find(_looking, m.key, &LookWaits::key);
  if (at == _looking.end()) return;
  (void)loom::answer_deferred(at->answer, mail, _s->look_live(at->m, at->person));
  _looking.erase(at);
}

void Desk::does(const msg::ChangeLive& m, loom::Mail& mail) {
  // It is somebody else's application, and what it keeps: an agent says what it would change, and the person does it.
  _awaiting.emplace_back(_s->live_soon([s = _s, m, by = _s->who(mail.sender()), asker = mail.sender()](std::string* said, bool* ok) { s->change_live(m, by, asker, said, ok); }), mail.defer_answer());
}
void Desk::does(const msg::EndLive& m, loom::Mail& mail) {
  _awaiting.emplace_back(_s->live_soon([s = _s, m, by = _s->who(mail.sender())](std::string* said, bool* ok) { s->end_live(m, by, said, ok); }), mail.defer_answer());
}

std::string Session::live_waits(const msg::LookLive& m, bool person) {
  const Piece* const p = piece_named(m.name);
  _live_looks.push_back({"look-" + std::to_string(++_live_asks), m, person, now_ms() + looks_again, now_ms() + waits_for, p ? p->steps_taken : 0, _live_news, false});
  return _live_looks.back().key;
}
void Session::live_waits_no_more(const std::string& key) {
  std::erase_if(_live_looks, [&](const LiveLook& look) { return look.key == key; });
}

std::string Session::live_soon(std::function<void(std::string*, bool*)> does) {
  _live_asked.emplace_back("live-" + std::to_string(++_live_asks), std::move(does));
  return _live_asked.back().first;
}

} // namespace living
