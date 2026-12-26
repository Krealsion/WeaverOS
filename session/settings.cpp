// What can be set of an application: how it is meant to be, and not how far it has come (live.cpp has both).
//
// Its maker says what there is, in `options.json` among its files, in the form of WeaverOS's own options (core/options/app_options.hpp).
// The application keeps a value for each under the name `settings`. What its person wants otherwise stands in a small file of theirs,
// `settings/<name>.txt` in the session's home, with a row for each.
//
// So two things count, the upper one before the lower: what is theirs, and what its maker meant. The application's own memory of them
// does not: as it begins it is given what counts now, each time, or a new version could mean what it likes and nobody would see it.
//
// A change made by hand while it runs is theirs from then on. It is marked as one that was not kept yet, until it is kept or taken
// back, also after a restart. It is written down once it was borne for as long as live.cpp watches for a fall: so nothing that brings the
// application down gets into the file.
//
// What the application sets itself is theirs as well, and waits for no yes: a hand moved a slider in its window. It is written down once it
// rests for as long.

#include "inside.hpp"
#include "desk.hpp"
#include "session.hpp"
#include "small.hpp"

#include <app_options.hpp>

#include <algorithm>
#include <format>

namespace living {

using namespace inside;

namespace {
constexpr double borne_after = 3000;   ///< as live.cpp has it: after a change so many milliseconds ago nothing falls by it any more
constexpr double looks_at_files = 500; ///< whether somebody wrote into one
constexpr double looks_at_own = 1000, writes_own = 10000; ///< what it set itself is looked at and written no more often
constexpr double worth_it = 200; ///< and looked at so much longer apart than one look takes, as all that it keeps is read for it
constexpr std::size_t most_of_a_list = 256 * 1024;
constexpr const char* not_kept = "# tried, not kept yet";
const std::string its = "settings/";

/// What the file before is called, beside the one that is made anew.
fs::path before(const fs::path& file) {
  std::string stamp = local_time();
  std::erase_if(stamp, [](char c) { return c == '-' || c == ':'; });
  std::ranges::replace(stamp, ' ', '-');
  return file.parent_path() / (utf8(file.stem()) + ".before-" + stamp + ".txt");
}

/// Where it keeps them: the uppermost of its states that has some.
std::optional<Where> settings_in(const zen::Kept& all) {
  const zen::Kept* states = all.find("states");
  if (!states || !states->list()) return {};
  for (std::size_t i = states->list()->size(); i-- > 0;)
    if (const zen::Kept* own = (*states->list())[i].find("kept"); own && own->map())
      if (const zen::Kept* set = own->find("settings"); set && set->map() && !set->map()->empty()) return Where{i, "settings"};
  return {};
}
} // namespace

/// "letters" of `settings/letters`, when that can be set of it, wherever its states have it; else nothing.
std::string Session::setting_of(const Piece& p, const std::string& path) const {
  if (!p.set.list) return {};
  std::string at = path;
  if (at.starts_with("under ")) at = at.substr(std::min(at.find('/') + 1, at.size()));
  if (!at.starts_with(its)) return {};
  at = at.substr(its.size());
  return p.set.list->place_of(at) < p.set.list->options.size() ? at : std::string{};
}

bool Session::waits_for_a_yes(const Piece& p, const std::string& name) const {
  return std::ranges::any_of(_live, [&](const LiveChange& c) { return c.piece == p.name && setting_of(p, c.path) == name; });
}

fs::path Session::settings_file(const std::string& piece) const { return _options.home / "settings" / (Held::file_name(piece) + ".txt"); }

/// What counts for it now, as it is written in the file.
std::string Session::setting_now(const Piece& p, const std::string& name) const {
  if (const auto at = p.set.waits.find(name); at != p.set.waits.end()) return at->second;
  const living::Options::Value* const v = p.set.yours ? p.set.yours->value(name) : nullptr;
  return v ? v->words : std::string{};
}

/// The limits that its maker said stand where Zengine has those of a value (zengine/allowed.hpp), so that whoever changes one asks once.
void Session::say_limits(const Piece& p, zen::Kept& all) const {
  const auto at = p.set.list ? settings_in(all) : std::nullopt;
  if (!at) return;
  zen::Kept& state = (*all.find("states")->list())[at->state];
  zen::Kept::List rows;
  for (const Option& o : p.set.list->options) {
    const std::string kind = o.kind;
    if (kind != "whole" && kind != "number" && kind != "choice") continue;
    zen::Kept row(zen::Kept::Map{});
    row["path"] = its + o.name, row["read"] = false, row["between"] = kind != "choice", row["low"] = o.least, row["high"] = o.most;
    zen::Kept::List names;
    if (kind == "choice")
      for (std::size_t from = 0; from <= std::string_view(o.one_of).size();) {
        const std::string all_of = o.one_of;
        const std::size_t end = std::min(all_of.find('|', from), all_of.size());
        names.push_back(all_of.substr(from, end - from)), from = end + 1;
      }
    row["one_of"] = zen::Kept(std::move(names));
    rows.push_back(std::move(row));
  }
  if (zen::Kept* had = state.find("may"); had && had->list())
    for (zen::Kept& row : *had->list()) rows.push_back(std::move(row)); // what it says itself comes after: the first that is meant counts
  state["may"] = zen::Kept(std::move(rows));
}

// ---- as it begins ----

/// What there is, by its files as they are now, and what of it is its person's.
void Session::read_settings(Piece& p) {
  const std::string folder = p.boxed ? folder_for(p) : utf8(p.assets_folder);
  const fs::path from = path_of(folder) / "options.json";
  std::error_code none;
  std::string json;
  if (!folder.empty() && fs::is_regular_file(from, none) && fs::file_size(from, none) <= most_of_a_list) json = read_file(from).value_or("");
  p.set.lay = true, p.set.lay_next = p.set.lay_after = 0;
  if (json == p.set.json && (p.set.list || json.empty())) return; // the same: it is given them again
  write_settings(p);
  p.set.json = json, p.set.list.reset(), p.set.yours.reset(), p.set.words.clear();
  if (json.empty()) return;
  std::vector<std::string> wrong;
  auto list = options_of_app(p.name, json, &wrong);
  for (std::size_t i = 0; i < wrong.size() && i < 5; ++i) note(p.name, wrong[i], true);
  if (list->options.empty()) return;
  p.set.list = std::move(list);
  read_yours(p);
  heal_settings(p);
}

void Session::read_yours(Piece& p) {
  const fs::path file = settings_file(p.name);
  std::error_code none;
  p.set.stamp = fs::last_write_time(file, none);
  if (none) p.set.stamp = {};
  p.set.yours = living::Options::read(p.set.list, file);
}

/// Another version came. What was set and means nothing to it any more is set aside in the file, with why; what was set aside before and
/// means something to this one is theirs again, as when the version before comes back. Where the file shows all that there is, it is made
/// anew with what is new, and the one before is kept beside it. All of that is said.
void Session::heal_settings(Piece& p) {
  if (!p.set.yours->there()) return;
  const fs::path file = settings_file(p.name);
  const std::string was = read_file(file).value_or("");
  const auto listed = [](const std::vector<std::string>& names) {
    std::string out;
    for (const std::string& each : names) out += (out.empty() ? "" : ", ") + each;
    return out;
  };
  std::vector<std::string> said;
  std::string now = was;
  if (!p.set.yours->strange().empty()) {
    std::vector<std::pair<int, std::string>> aside;
    std::vector<std::string> why;
    for (const living::Options::Said& each : p.set.yours->troubles())
      if (each.row > 0) aside.emplace_back(each.row, each.words.starts_with("there is no option") ? "there is none any more" : "it does not fit any more"), why.push_back(one_line(each.words, 200));
    now = living::Options::set_aside(now, aside);
    std::string all;
    for (const std::string& each : why) all += (all.empty() ? "" : "; ") + each;
    said.push_back(all + ". That is set aside in it, and not lost");
  }
  std::vector<std::string> again;
  now = living::Options::taken_back_in(*p.set.list, now, &again);
  if (!again.empty()) said.push_back("yours again, as this version has it: " + listed(again));
  if (now != was && !write_file(file, now)) return note(p.name, "its settings could not be written", true);
  if (now != was) read_yours(p);
  if (const std::vector<std::string> fresh = p.set.yours->newer(); !fresh.empty()) {
    if (!write_file(before(file), was)) return note(p.name, "its settings are not made anew: the file before could not be kept", true);
    now = p.set.yours->made_anew();
    for (const Option& o : p.set.list->options)
      if (const living::Options::Value& v = *p.set.yours->value(o.name); v.from == living::Options::From::File && waits_for_a_yes(p, o.name)) now = living::Options::with_row(*p.set.list, now, o.name, v.words, not_kept);
    if (!write_file(file, now)) return note(p.name, "its settings could not be written", true);
    read_yours(p), said.push_back("new in it: " + listed(fresh));
  }
  if (said.empty()) return;
  p.set.words = "this version has other settings than your file knew: ";
  for (const std::string& each : said) p.set.words += (&each == &said.front() ? "" : ". ") + each;
  note(p.name, p.set.words, false);
  // A change of one that means nothing any more waits for nobody's yes.
  const auto gone = std::erase_if(_live, [&](const LiveChange& c) {
    if (c.piece != p.name || !c.path.contains(its)) return false;
    const std::string name = setting_of(p, c.path);
    return name.empty() || !misfit(p.set.list->options[p.set.list->place_of(name)], written(c.now), nullptr).empty();
  });
  if (gone) write_live();
}

/// It is given what counts, where it has another. False: it has not said yet where it keeps them.
bool Session::lay_settings(Piece& p) {
  if (!p.set.list) return true;
  const auto all = kept_of(p);
  const auto at = all ? settings_in(*all) : std::nullopt;
  if (!at) return false;
  p.set.own.clear(), p.set.own_until = now_ms() + looks_at_own * 10; // what it has until it has heard this is no wish of anybody's
  for (const Option& o : p.set.list->options) {
    const std::string whole = Where{at->state, its + o.name}.whole();
    const zen::Kept* const is = all->at(whole);
    if (!is) continue; // it was built with another list than the one beside it
    std::string why;
    const auto to = read_as(*is, setting_now(p, o.name), {}, &why);
    if (!to) note(p.name, std::format("its setting {} is of another kind in it than in its options.json: {}", o.name, why), true);
    else if (!as_asked(*is, *to)) tell(p.id, zen::msg::Change{whole, zen::as_bytes(to->to_bytes())});
  }
  return true;
}

// ---- while it runs ----

/// It was changed by hand, and bears it so far.
void Session::set_by_hand(Piece& p, const std::string& path, const zen::Kept& value) {
  const std::string name = setting_of(p, path);
  if (name.empty()) return;
  std::string words;
  if (!misfit(p.set.list->options[p.set.list->place_of(name)], written(value), &words).empty()) return;
  p.set.waits[name] = words, p.set.waits_since = now_ms();
}

void Session::write_settings(Piece& p) {
  if (p.set.waits.empty() || !p.set.list) return;
  const fs::path file = settings_file(p.name);
  std::error_code none;
  fs::create_directories(file.parent_path(), none);
  const auto was = read_file(file);
  std::string text = was.value_or(living::Options::begun(*p.set.list));
  for (const auto& [name, words] : p.set.waits) {
    const Option& o = p.set.list->options[p.set.list->place_of(name)];
    text = living::Options::with_row(*p.set.list, text, name, words == o.value ? std::nullopt : std::optional(words), waits_for_a_yes(p, name) ? not_kept : "");
  }
  // Left with nothing in it but our own two rows it is as if there were none.
  if (text == living::Options::begun(*p.set.list)) fs::remove(file, none);
  else if (text != was && !write_file(file, text)) return note(p.name, "what was set of it could not be written into " + utf8(file), true);
  p.set.waits.clear();
  read_yours(p);
}

/// What it has otherwise than it was given: somebody set that in its own window. One that never took what it was given says nothing by
/// that, as when it holds a value to limits of its own. `ends`: it closes now, and a slider that was moved just before is not forgotten.
void Session::own_settings(Piece& p, bool ends) {
  if (!p.set.list || p.set.lay || !p.id.valid() || p.stopped || broke_down(p) || (!ends && !well(p))) return;
  const double now = now_ms();
  // One that takes no step sets nothing, and is left in peace.
  if (!ends && p.steps_taken == p.set.own_steps && now > p.set.own_until && std::ranges::none_of(p.set.own, [](const auto& each) { return !each.second.words.empty(); })) return;
  p.set.own_steps = p.steps_taken;
  const auto all = kept_of(p);
  const auto at = all ? settings_in(*all) : std::nullopt;
  if (!at) return;
  std::set<std::string> set;
  for (const Option& o : p.set.list->options) {
    const zen::Kept* const is = all->at(Where{at->state, its + o.name}.whole());
    std::string why, words;
    const auto counts = is ? read_as(*is, setting_now(p, o.name), {}, &why) : std::nullopt;
    if (!counts) continue;
    Piece::Set::Own& own = p.set.own[o.name];
    if (as_asked(*is, *counts)) own = {.agreed = true};
    else if (own.agreed && misfit(o, written(*is), &words).empty()) {
      if (own.words != words) own.words = words, own.since = now;
      if (ends || (now - own.since >= borne_after && now - p.set.own_wrote >= writes_own)) set.insert(o.name);
    }
  }
  p.set.own_next = now + std::max(looks_at_own, (now_ms() - now) * worth_it);
  if (set.empty()) return;
  for (const std::string& name : set) p.set.waits[name] = p.set.own[name].words, p.set.own[name] = {.agreed = true};
  p.set.own_wrote = now;
  if (std::erase_if(_live, [&](const LiveChange& c) { return c.piece == p.name && set.contains(setting_of(p, c.path)); })) write_live(); // a hand did it since
  else ++_live_news;
  write_settings(p);
}

/// Each turn: what is to be given, to be written, and whether somebody wrote into a file themselves, which counts as they save it.
void Session::settings_turn() {
  const double now = now_ms();
  const bool look = now - _settings_looked > looks_at_files;
  if (look) _settings_looked = now;
  for (const auto& each : _pieces) {
    Piece& p = *each;
    if (!p.set.list || p.to_pick_up || !p.id.valid()) continue;
    if (p.set.lay && look && now >= p.set.lay_next) { // it began in a state that has none, and may have another by now
      p.set.lay = !lay_settings(p);
      p.set.lay_after = std::clamp(p.set.lay_after * 2, looks_at_files, 60000.0), p.set.lay_next = now + p.set.lay_after;
    }
    if (!p.set.waits.empty() && now - p.set.waits_since > borne_after && well(p)) write_settings(p);
    if (!look || !p.set.waits.empty()) continue;
    if (now >= p.set.own_next) own_settings(p, false);
    std::error_code none;
    const auto stamp = fs::last_write_time(settings_file(p.name), none);
    if ((none ? fs::file_time_type{} : stamp) == p.set.stamp) continue;
    read_yours(p);
    for (std::size_t i = 0; i < p.set.yours->troubles().size() && i < 5; ++i) note(p.name, p.set.yours->sentence(p.set.yours->troubles()[i]), true);
    // What they wrote is theirs, and no change that waits to be kept.
    const auto gone = std::erase_if(_live, [&](const LiveChange& c) {
      const std::string name = c.piece == p.name ? setting_of(p, c.path) : "";
      std::string words;
      return !name.empty() && misfit(p.set.list->options[p.set.list->place_of(name)], written(c.now), &words).empty() && words != setting_now(p, name);
    });
    if (gone) write_live();
    else ++_live_news;
    (void)lay_settings(p);
  }
}

/// What is theirs, with what is not written down yet: it was changed a moment ago.
living::Options Session::with_waits(const Piece& p) const {
  living::Options out = *p.set.yours;
  for (const auto& [name, words] : p.set.waits) out.settle(name, words, "a change by hand");
  return out;
}

// ---- for who asks ----

/// So that somebody can write in it: every one of them stands there, those that nobody set behind a #. What they wrote beside their rows
/// themselves is no part of that, so where there is such a thing the file before is kept.
bool Session::open_settings(Piece& p, std::string* words) {
  write_settings(p);
  if (p.set.yours->shows_all()) return true;
  const fs::path file = settings_file(p.name);
  std::error_code none;
  fs::create_directories(file.parent_path(), none);
  const std::string was = read_file(file).value_or("");
  std::string now = p.set.yours->made_anew(), bare = living::Options::begun(*p.set.list);
  for (const Option& o : p.set.list->options) {
    const living::Options::Value& v = *p.set.yours->value(o.name);
    if (v.from != living::Options::From::File) continue;
    const bool marked = waits_for_a_yes(p, o.name);
    if (marked) now = living::Options::with_row(*p.set.list, now, o.name, v.words, not_kept);
    bare = living::Options::with_row(*p.set.list, bare, o.name, v.words, marked ? not_kept : "");
  }
  const auto rows = [](const std::string& text) {
    std::vector<std::string> out;
    for (std::size_t at = 0; at < text.size();) {
      const std::size_t end = std::min(text.find('\n', at), text.size());
      out.push_back(text.substr(at, end - at)), at = end + 1;
    }
    return std::ranges::sort(out), out;
  };
  if (!was.empty() && rows(was) != rows(bare)) {
    const fs::path old = before(file);
    if (!write_file(old, was)) return *words = "it is not made with every row: the file before could not be kept", false;
    *words = "the one before, with what you wrote beside your rows, is " + utf8(old);
  }
  if (!write_file(file, now)) return *words = utf8(file) + " could not be written", false;
  read_yours(p);
  return true;
}

msg::Settings Session::look_settings(const msg::LookSettings& m, bool person) {
  msg::Settings out;
  Piece* const p = piece_named(m.name);
  if (!p) return out.words = "nothing called '" + one_line(m.name, 60) + "' is open", out;
  out.name = p->name;
  if (!p->set.list) return out.words = "'" + p->name + "' says nothing that can be set of it", out;
  const auto all = kept_of(*p);
  const auto at = all ? settings_in(*all) : std::nullopt;
  if (!at) return out.words = "what can be set of '" + p->name + "' was settled as it was built", out;
  out.words = p->set.words;
  if (person) {
    if (std::string words; m.open && (!open_settings(*p, &words) || !words.empty())) out.words = words;
    out.file = utf8(settings_file(p->name)), out.shown = with_waits(*p).shown(m.what, true);
  }
  for (const Group& g : p->set.list->groups)
    for (const Option& o : p->set.list->options) {
      if (std::string_view(o.group) != g.id) continue;
      msg::Setting s;
      s.path = (at->state + 1 == all->find("states")->list()->size() ? "" : "under " + std::to_string(at->state) + "/") + its + o.name;
      s.name = o.name, s.group = g.title, s.kind = o.kind, s.meant = o.value, s.says = o.says;
      if (person) s.yours = setting_now(*p, o.name), s.mine = s.yours != s.meant;
      out.rows.push_back(std::move(s));
    }
  return out;
}

void Desk::does(const msg::LookSettings& m, loom::Mail& mail) { (void)mail.answer(_s->look_settings(m, who::may(who::Rule::look_settings, _s->standing(mail.sender())))); }

} // namespace living
