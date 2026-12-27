// What somebody made is not lost by another build. Two things, which do not depend on one another:
//
// - Whatever is kept by a name is set aside, whole, before a build is given it that is not the one that kept it (core/apps/copies.hpp). It does
//   not matter whether that is a newer version, the one before, the same text compiled again, or another program: which harm it would do cannot
//   be known, and where it cannot be set aside the other build is not let in.
// - Once that build has taken it up it is looked at from outside whether something has no place there any more (core/apps/missing.hpp), and only
//   then somebody hears of it: in the answer, in `apps`, in the notes, and for a minute at the foot of the window.
//
// The way back: a build that comes again goes on with what is kept now, as what somebody did is theirs and no version's. But where that lacks
// something that this build goes by, and that it had when it last ran, it has what it last kept itself. What was there until then is set aside.
//
// What somebody set is of no version, and stays as it is with all of that. But it is of a program. Where another one comes under the name
// (`another_program`), that begins with nothing set, and what was set goes back with the one that it was set of.

#include "session.hpp"
#include "small.hpp"

#include <missing.hpp>

#include <zen/content_id.hpp>

#include <algorithm>
#include <format>

namespace living {

namespace {
constexpr double at_its_foot = 60'000;            ///< so long it stands at the foot of the window, while that is seen
constexpr std::int64_t in_the_list = 7 * 86'400;  ///< and so long in `apps`, in seconds
constexpr double looks_for = 5000;                ///< whether it has begun, and so says what it keeps
} // namespace

apps::Copies Session::copies_of(const std::string& name) const {
  return apps::Copies(_options.home, name, [this] { _apps.about_to(); });
}

std::string Session::id_of(const fs::path& library, const fs::path& assets) {
  const std::string text = loom::file_content_id_or_empty(utf8(assets / "application.txt")); // it is what one plays that is a text (texts.cpp)
  return loom::file_content_id_or_empty(utf8(library)) + (text.empty() ? "" : "+" + text);
}

apps::Build Session::build_of(const std::string& name, const fs::path& file, const fs::path& running, const fs::path& assets) const {
  apps::Build out{id_of(running, assets), {}};
  if (const apps::App* a = _apps.named(name))
    for (const apps::Version* v : {&a->now, &a->next, &a->before})
      if (*v && file.parent_path().lexically_normal() == _apps.folder_of(*a, *v).lexically_normal()) return out.called = v->called(), out;
  return out.called = "build " + out.id.substr(0, 8), out;
}

apps::Build Session::build_of(const apps::App& a, const apps::Version& v) const { return {id_of(_apps.library_of(a, v), _apps.folder_of(a, v) / "assets"), v.called()}; }

/// Which build what is kept by this name is of; its id is empty where nobody knows.
apps::Build Session::kept_by(const std::string& name) const {
  if (const auto now = copies_of(name).now()) return now->is;
  const apps::App* a = _apps.named(name); // from before that was written down
  return a && a->now ? build_of(*a, a->now) : apps::Build{};
}

bool Session::is_down(loom::WeaveId id, const std::string& name, std::string* why) {
  const Held::PutDown done = _held.put_down(_bus, id, name);
  if (Piece* const p = piece_of(id)) see_unkept(*p, done);
  if (done.was != Held::PutDown::Was::Failed || done.bytes == 0) return true;
  return *why = std::format("what '{}' keeps could not be set aside, and it is given to no other build before that: {}", name, done.words), false;
}
bool Session::is_down(const Piece& p, std::string* why) { return !p.id.valid() || p.to_pick_up || is_down(p.id, p.name, why); }

std::optional<zen::Kept> Session::remembered(const std::string& name, std::optional<zen::Kept> all, const fs::path& assets) {
  const Piece* p = piece_named(name);
  std::error_code none;
  if (!all || !((p && p->set.list) || fs::exists(settings_file(name), none) || (!assets.empty() && fs::is_regular_file(assets / "options.json", none)))) return all;
  if (zen::Kept* states = all->find("states"); states && states->list())
    for (zen::Kept& each : *states->list())
      if (zen::Kept* kept = each.find("kept"); kept && kept->map())
        std::erase_if(*kept->map(), [](const auto& one) { return one.first == "settings" && one.second.map(); });
  return all;
}

bool Session::sets_aside(const std::string& name, const apps::Build& is, const fs::path& assets, Aside* out, std::string* why) {
  *out = {};
  const apps::Build had = kept_by(name);
  out->is = is, out->was = kept_now(name);
  if (had.id == is.id && !is.id.empty()) return true; // the same as before: it goes on with what is kept, also where somebody changed its text and kept nothing
  out->another = true;
  const apps::Copies copies = copies_of(name);
  // Before there is one more. A changed text that nobody kept goes on under another player too: the one among its files does not come again by that.
  const bool same_text = apps::same_text_in(is.id, had.id);
  const auto own = same_text && out->was.id != had.id ? std::nullopt : copies.newest_of(is.id, !same_text);
  out->was_here = own.has_value();
  if (std::string bad; !copies.make(out->was, is.called + " came", &out->copy, &out->is_new, &bad))
    return *why = std::format("what '{}' keeps could not be set aside, and it is given to no other build before that: {}", name, bad), false;
  const apps::App* a = _apps.named(name);
  if (!own || !out->copy || (a && a->as_it_was)) return true; // as it was: a person said what it has
  const auto then = remembered(name, apps::tree_in(copies.state_in(*own)), assets), now = remembered(name, apps::tree_in(copies.state_in(*out->copy)), assets);
  if (!then || !now) return true;
  // Another program was here since, and what is set now is that one's. It has nothing of this one's state either, also where there was little to miss.
  const bool of_another = own->set_since != out->copy->set_since;
  auto lacks = apps::missing(*then, *now, apps::Between::use);
  if (lacks.empty() && of_another && !apps::one_state_is_the_same(*then, *now)) lacks = {apps::all_of_it};
  if (!lacks.empty()) out->own = own, out->own_lacks = apps::in_a_row(lacks), out->own_set = of_another;
  return true;
}

void Session::not_after_all(const std::string& name, const Aside& aside) {
  if (aside.copy && aside.is_new) copies_of(name).take_away(*aside.copy);
}

void Session::has_taken_over(const std::string& name, const Aside& aside) {
  const apps::Copies copies = copies_of(name);
  if (!aside.another && copies.now()) return; // as it was, with what is still to be said of it
  std::string why;
  if (!copies.taken_by(aside.is, &why, aside.own && aside.own_set ? aside.own->name : "")) note(name, "which build it is that keeps something here could not be written down: " + why, true);
  if (aside.is_new) thin_copies(name, aside.is.id);
}

void Session::thin_copies(const std::string& name, const std::string& build) {
  std::set<std::string> here{build};
  if (const apps::App* a = _apps.named(name))
    for (const apps::Version* v : {&a->now, &a->before})
      if (*v) here.insert(build_of(*a, *v).id);
  copies_of(name).thin(here, 0);
}

std::string Session::with_its_own(const Aside& aside) {
  const std::string other = aside.was.called.empty() ? "the other one" : aside.was.called;
  return std::string("with what it last kept itself") + (aside.own_set ? ", and what was set of it then" : "") + ", as " + (aside.own_lacks == apps::all_of_it ? "it can read nothing of what " + other + " keeps" : "what " + other + " keeps has nothing of " + aside.own_lacks) + ". That is set aside";
}

/// The piece that runs is closed and opened again with one of those that were set aside. What is kept now has been set aside itself.
bool Session::opens_with(const std::string& name, const std::string& copy, bool settings, std::string* words) {
  Piece* const p = piece_named(name);
  const msg::Load again{name, utf8(p->file), utf8(p->assets_folder), p->watch};
  const std::string owner = p->owner, of_settings = p->set.words; // which were said as it came, and nobody has read yet
  const apps::Copies copies = copies_of(name);
  const apps::Build is = build_of(name, p->file, p->running, p->assets_folder);
  p->to_pick_up = true, p->aside.reset(); // what it made of the other's is put down nowhere
  std::string ignored, why;
  (void)unload(name, &ignored);
  const bool ok = copies.put_back(copy, &why, settings);
  _held.forget(name);
  if (ok && settings) forget_set_changes(name);
  if (!ok) note(name, why, true);
  else if (!copies.taken_by(is, &why, settings ? copy : "")) note(name, why, true);
  thin_copies(name, is.id);
  std::string opened;
  if (!load(again, owner, nullptr, &opened)) return *words += "; it is closed: " + opened, false;
  if (Piece* const now = piece_named(name); now && !settings && now->set.words.empty() && !of_settings.empty()) now->set.words = of_settings, now->set.said = false;
  if (!ok) *words += "; but " + why;
  return ok;
}

/// `back <name> --as-it-was` where there is no version before: of those that were set aside, and that what runs now can read whole, the newest in
/// which something was missed since; or else the newest.
bool Session::has_as_it_was(const std::string& name, std::string* words) {
  Piece* const p = piece_named(name);
  if (!p) return *words = "'" + name + "' is not open: `launch " + name + "` opens it, and then say it again", false;
  const auto now = p->to_pick_up ? std::nullopt : kept_of(*p);
  if (!now) return *words = "'" + name + "' has only just begun, or does not say what it keeps", false;
  const apps::Copies copies = copies_of(name);
  const auto row = copies.all();
  const auto newest = [&](bool missed) {
    return std::ranges::find_if(row, [&](const apps::Copy& each) {
      const auto then = each.missed || !missed ? remembered(name, apps::tree_in(copies.state_in(each)), p->assets_folder) : std::nullopt;
      return then && apps::missing(*then, *remembered(name, *now, p->assets_folder), apps::Between::use).empty();
    });
  };
  auto fits = newest(true);
  if (fits == row.end()) fits = newest(false);
  if (row.empty()) return *words = "nothing that '" + name + "' kept was ever set aside", false;
  if (fits == row.end()) return *words = std::format("what runs now can read none of the {} that were set aside of '{}' whole. They lie in {}", row.size(), name, utf8(copies.in(row.front().name).parent_path().parent_path())), false;
  std::optional<apps::Copy> made;
  bool is_new = false;
  std::string why;
  if (!is_down(*p, &why) || !copies.make(build_of(name, p->file, p->running, p->assets_folder), "it was to be as it was", &made, &is_new, &why)) return *words = "what it keeps now could not be set aside first, so nothing is done: " + why, false;
  *words = std::format("'{}' has what it kept at {}. What it kept until now is set aside, and the same line brings that back", name, fits->at.substr(0, 16));
  const bool ok = opens_with(name, fits->name, true, words);
  if (ok && fits->missed) copies.missed(*fits, false);
  note(name, *words, !ok);
  return ok;
}

// ---- another program ----

std::string Session::begins_unset(Piece& p, const Aside& aside) {
  const apps::Copies copies = copies_of(p.name);
  std::string why;
  auto now = copies.now().value_or(apps::Copies::Now{.is = aside.is});
  now.set_since = aside.copy->name; // before anything is taken away: from now on each has its own again
  if (!copies.now_is(now, &why) || !copies.unset(&why)) return note(p.name, "it is another program, and begins with what was set of the one before: " + why, true), "";
  forget_set_changes(p.name);
  p.set.waits.clear(), p.set.own.clear(), p.set.words.clear();
  if (p.set.list) read_yours(p), p.set.lay = true, p.set.lay_next = 0;
  const std::string text = read_file(copies.in(aside.copy->name) / "settings" / settings_file(p.name).filename()).value_or("");
  const auto rows = living::Options::read_given("[" + p.name + "]\n" + text).rows;
  if (rows.empty()) return {};
  copies.missed(*aside.copy); // so that it stays as long as one in which something else is missing
  const std::string one = aside.was.called.empty() ? "the one before" : aside.was.called;
  std::string words = std::format("What you set of {} is not set of {}, which is another program", one, aside.is.called);
  if (p.set.list && !aside.was.called.empty()) words += std::format(": `live {} lay {}` sets it here as well", p.name, one.contains(' ') ? '"' + one + '"' : one);
  if (p.set.list) p.set.words = words, p.set.said = false;
  else note(p.name, words, false);
  return words;
}

// ---- what is missing ----

std::string Session::look_what_is_missing(Piece& p) {
  if (!p.aside) return {};
  if (!well(p) || !p.aside->copy) return p.aside.reset(), "";
  const auto now = kept_of(p);
  const zen::Kept* const states = now ? now->find("states") : nullptr;
  if (!states || !states->list() || states->list()->empty()) {
    if (now_ms() > p.aside_until) p.aside.reset();
    return {};
  }
  const Aside aside = *std::exchange(p.aside, {});
  const apps::Copies copies = copies_of(p.name);
  const auto all = apps::tree_in(copies.state_in(*aside.copy)), was = remembered(p.name, all, p.assets_folder);
  const auto lacks = was ? apps::missing(*was, *remembered(p.name, *now, p.assets_folder), apps::Between::nothing) : std::vector<std::string>{};
  std::vector<std::string> can_be_set;
  if (p.set.list)
    for (const Option& o : p.set.list->options) can_be_set.push_back(o.name);
  // One that has been here goes on with what there is, or has its own again: that was settled before it came.
  const std::string unset = !aside.was_here && all && apps::another_program(*all, *now, can_be_set) ? begins_unset(p, aside) : "";
  if (lacks.empty()) return unset;
  const std::string one = aside.was.called.empty() ? "the one before" : aside.was.called;
  const apps::App* const a = _apps.named(p.name);
  std::string words = lacks.front() == apps::all_of_it ? std::format("{} can read nothing of what {} kept. ", aside.is.called, one) : std::format("{} knows nothing of {}, which {} kept. ", aside.is.called, apps::in_a_row(lacks), one);
  if (a && a->before && build_of(*a, a->before).id == aside.was.id) words += std::format("It is not lost: `back {}` returns to {}, with all of it", p.name, one);
  else if (a) words += std::format("It is not lost, but set aside, and there again once {} is put in again", one);
  else words += std::format("It is not lost, but set aside: `back {} --as-it-was` has it, once what runs knows these names again", p.name);
  if (!unset.empty()) words += ". " + unset;
  if (aside.was_here) return note(p.name, words, false), words; // somebody goes back to it, and no alarm is to be made of that
  p.lacks = words, p.lacks_until = now_ms() + at_its_foot;
  copies.missed(*aside.copy);
  std::string why;
  auto is = copies.now().value_or(apps::Copies::Now{});
  is.is = aside.is, is.lacks = p.lacks, is.since = std::int64_t(std::time(nullptr)), is.unkept.clear();
  if (!copies.now_is(is, &why)) note(p.name, why, true);
  note(p.name, p.lacks, true);
  if (!p.stopped) step(p, 0);
  return words;
}

/// Of one that runs and one that is closed: said for a week, and not for ever, as somebody may have meant it so.
std::string Session::lacks_words(const std::string& name) const {
  const auto now = copies_of(name).now();
  return now && std::int64_t(std::time(nullptr)) - now->since < in_the_list ? now->lacks : std::string{};
}

std::string Session::aside_words(const std::string& name) const {
  const auto row = copies_of(name).all();
  std::string out;
  for (std::size_t i = 0; i < row.size() && i < 3; ++i)
    out += std::format("{}what {} kept at {}, {}", i ? "; " : "set aside: ", row[i].of.called.empty() ? "it" : row[i].of.called, row[i].at.substr(0, 16), apps::size_words(row[i].bytes));
  if (row.size() > 3) out += std::format("; and {} older", row.size() - 3);
  return row.empty() ? out : out + ". In " + utf8(copies_of(name).in(row.front().name).parent_path().parent_path());
}

void Session::aside_turn() {
  for (std::size_t i = 0; i < _pieces.size(); ++i) {
    Piece& p = *_pieces[i];
    if (p.aside && !p.to_pick_up) (void)look_what_is_missing(p);
    if (p.lacks_until <= 0) continue;
    if (p.out_of_sight()) p.lacks_until = now_ms() + at_its_foot; // nobody saw it yet
    else if (now_ms() > p.lacks_until) p.lacks_until = 0, p.stopped ? void() : step(p, 0); // a picture without it
  }
}

std::vector<zen::Mark> Session::lacks_mark(const Piece& p) const {
  if (p.lacks_until <= 0 || p.lacks.empty() || !p.screen->wished()) return {};
  const std::size_t at = p.lacks.find(". ");
  return at_the_foot(p, p.lacks.substr(0, at + 1), p.lacks.substr(std::min(at + 2, p.lacks.size())));
}

} // namespace living
