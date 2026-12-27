// What an application holds, and cannot be kept. It is put down four times a minute, and where that comes to nothing its person has to hear of it
// while something can still be done, and not from a log a day later. There are three ways to it:
//
// - It was written down, and could not be taken up again: in a box, reading what one holds takes several times the steps of saying it, and there
//   are as many for the one as for the other. So a box can put down three times what it can ever have again. That is tried here beforehand,
//   by the same build, in a place where nobody hears it; and what was seen to come back is set aside (copies.hpp).
// - It holds more than can be put down at all. A box has its steps and its memory for saying what it holds; and a single state is a quarter of a
//   gigabyte at the most, also of a native one.
// - What it says cannot be written: the disk is full, or another program holds the file. For a moment that is nobody's business.
//
// The words are as the guard's (aside.cpp): since when, what is safe, and what one can do. They stand in `apps` and at the foot of the window,
// for as long as it is so: whole for a minute, and then in one small row, as the button that helps may be just there.

#include "session.hpp"
#include "small.hpp"

#include <format>

namespace living {

namespace {
constexpr double a_moment = 10'000;     ///< so long another program may hold its file without a word
constexpr double at_its_foot = 60'000;  ///< what is over stands there for so long, as in aside.cpp
constexpr std::size_t worth_trying = 256 << 10; ///< what is smaller comes back
constexpr double grown = 1.1, shrunk = 0.95;    ///< it is tried again when it is so much larger than the last that did, or smaller than one that did not
std::string to_the_minute(const std::string& at) { return at.substr(0, 16); }

/// Whether this boxed build can take up these bytes: on a bus of its own, which nobody hears and which is never pumped.
/// Nothing: it could not be tried, and why.
std::optional<bool> takes_up(const fs::path& library, const std::string& bytes, std::string* why) {
  loom::Switchboard bus;
  // The very build that runs already, by its person's yes. It may say nothing there, not even what a window needs.
  loom::Kernel kernel(bus, [](const loom::AdmissionRequest&) { return loom::AdmissionVerdict::admit(loom::Grant{}, "it is only tried whether it takes up what it held"); });
  const loom::LoadResult it = kernel.load("tried", utf8(library), "tried");
  if (!it.ok) return *why = it.error, std::nullopt;
  try {
    if (!bus.swap_state(it.id, bytes).revived) return false;
    const auto all = zen::Kept::from_bytes(zen::as_text(zen::held_by(bus, it.id).kept)); // it may have caught by itself that it has no room
    const zen::Kept* const trouble = all ? all->find("trouble") : nullptr;
    return trouble && trouble->as_text() && trouble->as_text()->empty();
  } catch (const std::exception&) {
    return false;
  }
}
} // namespace

/// It was put down. Whether it would come back is tried when it has become so much more than what was seen to.
bool Session::would_come_back(Piece& p, std::size_t bytes) {
  if (!p.boxed || bytes < worth_trying) return p.tried_well = true;
  if (p.tried > 0 && (p.tried_well ? double(bytes) < double(p.tried) * grown : double(bytes) > double(p.tried) * shrunk)) return p.tried_well;
  std::string why;
  const double from = now_ms(); // the module is compiled already, as it runs
  const auto does = takes_up(p.running, read_file(_held.file_of(p.name)).value_or(""), &why);
  if (!does) note(p.name, "whether what it holds would come back could not be tried: " + why, true); // and nobody claims that it would not
  else note(p.name, std::format("what it holds, {}, was tried in {:.0f} ms, and would {}come back", apps::size_words(bytes), now_ms() - from, *does ? "" : "NOT "), false, false);
  p.tried = bytes, p.tried_well = does.value_or(true);
  if (!does) return true;
  if (p.tried_well) { // so there is one to go back to, whatever comes
    p.tried_at = local_time();
    std::optional<apps::Copy> made;
    bool is_new = false;
    if (!copies_of(p.name).make(kept_by(p.name), "it was seen to come back", &made, &is_new, &why)) note(p.name, "what it holds could not be set aside: " + why, true);
    else if (is_new) thin_copies(p.name, kept_by(p.name).id);
  }
  return p.tried_well;
}

/// After each time that it was to be put down.
void Session::see_unkept(Piece& p, const Held::PutDown& done) {
  const bool down = done.was != Held::PutDown::Was::Failed;
  if (down && would_come_back(p, done.bytes)) {
    p.kept_at = local_time(), p.unkept_from = 0;
    if (p.unkept.empty()) return;
    p.unkept.clear(), p.closing_said = false;
    say_at_next_start(p, {});
    note(p.name, "what it holds is kept again", false);
    if (!p.stopped) step(p, 0); // a picture without the words
    return;
  }
  const bool disk = !down && done.bytes > 0; // it said it, and nothing was written
  if (p.unkept_from <= 0) {
    p.unkept_from = now_ms();
    if (!down) note(p.name, without_name(done.words, p.name), true);
  }
  // One that was stopped says that itself, and what it held before is kept.
  if (!p.unkept.empty() || p.stopped || (disk && now_ms() - p.unkept_from < a_moment)) return;
  const std::string since = to_the_minute(down && !p.tried_at.empty() ? p.tried_at : p.kept_at.empty() ? p.since : p.kept_at);
  p.unkept = std::format("Nothing that was done in {} since {} will be there when it is opened again: {}. ", p.name, since,
                         disk ? "its file cannot be written" : down ? "it holds more than it can take up again" : "it holds more than can be written down");
  p.unkept += disk ? "Is the disk full, or does another program hold it? It is tried again all the time" : "Take something out of it, and it is kept again. What it held then is safe";
  say_at_next_start(p, std::format("What was done in {} after {} could not be kept. It has what it held then", p.name, since));
  note(p.name, p.unkept, true);
  p.unkept_whole = now_ms() + at_its_foot;
  if (!p.stopped) step(p, 0);
}

/// Should it end so, this is what its person reads the next time.
void Session::say_at_next_start(const Piece& p, const std::string& words) {
  const apps::Copies copies = copies_of(p.name);
  auto now = copies.now().value_or(apps::Copies::Now{});
  now.unkept = words;
  if (std::string why; !copies.now_is(now, &why)) note(p.name, why, true);
}

/// It begins: what could not be kept the last time is said once, and stays in `apps` as what is missing does.
void Session::say_what_was_not_kept(Piece& p) {
  const apps::Copies copies = copies_of(p.name);
  auto now = copies.now();
  if (!now || now->unkept.empty()) return;
  tell_its_person(p, std::exchange(now->unkept, {}));
}

/// In `apps` for a week, in the notes, and for a minute at the foot of its window.
void Session::tell_its_person(Piece& p, const std::string& words) {
  const apps::Copies copies = copies_of(p.name);
  auto now = copies.now().value_or(apps::Copies::Now{});
  now.unkept.clear(), now.lacks = words, now.since = std::int64_t(std::time(nullptr));
  if (std::string why; !copies.now_is(now, &why)) note(p.name, why, true);
  p.lacks = words, p.lacks_until = now_ms() + at_its_foot;
  note(p.name, words, true);
}

/// It was given what it held, and fell over that. It has the last that was seen to come back, where there is one, or begins without.
void Session::could_not_take_up(Piece& p, const Held::PickUp& got) {
  const std::string lies = got.aside.empty() ? "its file is as it was" : "it lies in " + utf8(got.aside);
  if (const auto last = copies_of(p.name).newest_of(kept_by(p.name).id)) {
    p.gives = last->name;
    p.gives_words = std::format("{} could not take up what it held last, {}, and has what it held at {}. The other is not lost: {}. Whoever made it can say more", p.name, apps::size_words(got.bytes), to_the_minute(last->at), lies);
    return; // in the next turn: this is said while all of them are gone through
  }
  tell_its_person(p, std::format("{} could not take up what it held, {}, and begins without it. It is not lost: {}. Whoever made it can say more", p.name, apps::size_words(got.bytes), lies));
}

void Session::unkept_turn() {
  for (std::size_t i = 0; i < _pieces.size(); ++i) {
    if (Piece& p = *_pieces[i]; !p.unkept.empty() && p.unkept_whole > 0) {
      if (p.out_of_sight()) p.unkept_whole = now_ms() + at_its_foot; // nobody read it yet
      else if (now_ms() > p.unkept_whole) p.unkept_whole = 0, p.stopped ? void() : step(p, 0); // one small row from now on
    }
    if (_pieces[i]->gives.empty()) continue;
    const std::string name = _pieces[i]->name, words = std::exchange(_pieces[i]->gives_words, {}), copy = std::exchange(_pieces[i]->gives, {});
    std::string opened;
    (void)opens_with(name, copy, false, &opened);
    if (Piece* const p = piece_named(name)) tell_its_person(*p, words + opened);
    return; // the list may be another now
  }
}

/// Closing loses what cannot be kept, so that takes a second word.
bool Session::may_close(const std::string& name, std::string* words) {
  Piece* const p = piece_named(name);
  if (!p) return true;
  (void)put_down(*p);
  if (p->unkept.empty() || std::exchange(p->closing_said, true)) return true;
  return *words = std::format("'{}' is not closed yet, as what was done in it would be gone. {}. Or say it once more, and it is closed without that", name, p->unkept), false;
}

std::vector<zen::Mark> Session::unkept_mark(const Piece& p) const {
  if (p.unkept.empty() || !p.screen->wished()) return {};
  if (now_ms() > p.unkept_whole) return at_the_foot(p, "Not all of it is kept: `apps " + p.name + "` says why, and what to do", {}); // what helps may stand just under it
  const std::size_t at = p.unkept.find(". ");
  return at_the_foot(p, p.unkept.substr(0, at + 1), p.unkept.substr(at + 2));
}

} // namespace living
