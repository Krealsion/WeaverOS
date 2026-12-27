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
/// By which it is seen and changed in `live`.
std::string said_path(const zen::Kept& all, const Where& at, const std::string& name) {
  return (at.state + 1 == all.find("states")->list()->size() ? "" : "under " + std::to_string(at.state) + "/") + its + name;
}
} // namespace

void Session::forget_set_changes(const std::string& name) {
  const auto of_what_can_be_set = [](const std::string& path) { return path.starts_with(its) || (path.starts_with("under ") && path.substr(std::min(path.find('/') + 1, path.size())).starts_with(its)); };
  if (std::erase_if(_live, [&](const LiveChange& c) { return c.piece == name && of_what_can_be_set(c.path); })) write_live();
}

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
  if (const auto at = p.set.meant.find(name); at != p.set.meant.end() && (!v || v->from != living::Options::From::File)) return at->second;
  return v ? v->words : std::string{};
}

/// An application that is a text says in it what can be set, and `options.json` says the same of the text among its files. Where it runs by another,
/// what that one means is what it has now, but for what is its person's: a row that was changed is no wish of theirs beside it.
void Session::means_by_its_text(Piece& p) {
  p.set.meant.clear();
  const auto runs = p.set.list ? text_that_runs(p) : std::nullopt;
  if (!runs || is_its_file(p, runs->text)) return;
  const auto all = kept_of(p);
  const auto at = all ? settings_in(*all) : std::nullopt;
  if (!at) return;
  for (const Option& o : p.set.list->options) {
    const living::Options::Value* const v = p.set.yours ? p.set.yours->value(o.name) : nullptr;
    if (p.set.waits.contains(o.name) || (v && v->from == living::Options::From::File)) continue;
    if (const zen::Kept* const is = all->at(Where{at->state, its + o.name}.whole())) p.set.meant[o.name] = written(*is);
  }
}

std::optional<std::string> Session::settings_as_meant(const Piece& p) const {
  auto all = p.set.meant.empty() ? std::nullopt : zen::Kept::from_text(p.set.json);
  zen::Kept* const rows = all ? all->find("options") : nullptr;
  if (!rows || !rows->list()) return {};
  for (zen::Kept& row : *rows->list()) {
    const zen::Kept* const name = row.find("name");
    const auto meant = name && name->as_text() ? p.set.meant.find(*name->as_text()) : p.set.meant.end();
    zen::Kept* const value = meant == p.set.meant.end() ? nullptr : row.find("value");
    std::string why;
    auto to = value ? read_as(*value, meant->second, {}, &why) : std::nullopt;
    if (!to) continue;
    // It means more than the text of before allowed: then that much is allowed.
    for (const auto& [limit, sign] : {std::pair{"least", -1}, std::pair{"most", 1}})
      if (zen::Kept* const is = row.find(limit); is && is->is_number() && to->is_number() && (*to->as_number() - *is->as_number()) * sign > 0) *is = *to;
    *value = std::move(*to);
  }
  return all->to_text() + "\n";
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
  // What came back with this one from before may still be marked as not kept yet, and nobody is asked about it any more.
  if (now.contains(not_kept))
    for (const Option& o : p.set.list->options)
      if (p.set.yours->value(o.name)->from == living::Options::From::File && !waits_for_a_yes(p, o.name)) now = living::Options::with_row(*p.set.list, now, o.name, p.set.yours->value(o.name)->words);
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
  p.set.said = false; // in the notes as it is given them: before that it may turn out to be another program (aside.cpp)
  // A change of one that means nothing any more waits for nobody's yes.
  const auto gone = std::erase_if(_live, [&](const LiveChange& c) {
    if (c.piece != p.name || !c.path.contains(its)) return false;
    const std::string name = setting_of(p, c.path);
    return name.empty() || !misfit(p.set.list->options[p.set.list->place_of(name)], written(c.now), nullptr).empty();
  });
  if (gone) write_live();
}

/// It is given what counts, where it has another. False: not yet, as it has not said where it keeps them, or nobody knows whose that is which is set.
bool Session::lay_settings(Piece& p) {
  if (!p.set.list) return true;
  if (p.aside) return false; // it may be another program than the one that all of this was set of
  const auto all = kept_of(p);
  const auto at = all ? settings_in(*all) : std::nullopt;
  if (!at) return false;
  means_by_its_text(p);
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
  if (!std::exchange(p.set.said, true) && !p.set.words.empty()) note(p.name, p.set.words, false);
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
    const auto meant = p.set.meant.find(name);
    text = living::Options::with_row(*p.set.list, text, name, words == (meant == p.set.meant.end() ? o.value : meant->second) ? std::nullopt : std::optional(words), waits_for_a_yes(p, name) ? not_kept : "");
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
    if (!p.says.empty() && now > p.says_until && !p.to_pick_up) p.says.clear(), step(p, 0); // a picture without it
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
      s.path = said_path(*all, *at, o.name);
      s.name = o.name, s.group = g.title, s.kind = o.kind, s.meant = o.value, s.says = o.says;
      if (person) s.yours = setting_now(*p, o.name), s.mine = s.yours != s.meant;
      out.rows.push_back(std::move(s));
    }
  return out;
}

// ---- to hand on, and to lay on another ----

void Session::give_settings(const msg::GiveSettings& m, std::string* said, bool* ok) {
  const auto no = [&](std::string words) { *said = std::move(words), *ok = false; };
  Piece* const p = piece_named(m.name);
  if (!p) return no("nothing called '" + one_line(m.name, 60) + "' is open");
  if (!p->set.list) return no("'" + p->name + "' says nothing that can be set of it");
  if (!good_name(m.as)) return no("it is called by letters, digits, - and _, and not '" + one_line(m.as, 60) + "'");
  const living::Options mine = with_waits(*p);
  std::vector<std::string> these; // "letters grass"; and "a lot, letters", as one of them may have a blank in it
  const char between = m.only.contains(',') || mine.value(m.only) ? ',' : ' ';
  for (std::size_t at = 0; at < m.only.size();) {
    const std::size_t end = std::min(m.only.find(between, at), m.only.size());
    if (const living::Options::Value* const v = mine.value(m.only.substr(at, end - at))) these.push_back(p->set.list->options[mine.place(*v)].name);
    else if (m.only.find_first_not_of(' ', at) < end) return no(mine.shown(m.only.substr(at, end - at), false));
    at = end + 1;
  }
  for (const std::string& each : these)
    if (mine.value(each)->words == p->set.list->options[p->set.list->place_of(each)].value) return no("'" + each + "' is as its maker meant it, so there is nothing of it to hand on");
  std::string of;
  for (const Option& o : p->set.list->options)
    if (mine.value(o.name)->words != o.value && (these.empty() || std::ranges::find(these, o.name) != these.end())) of += (of.empty() ? "" : ", ") + std::string(o.name);
  if (of.empty()) return no("nothing of '" + p->name + "' is otherwise than its maker meant it, so there is nothing to hand on");
  const std::string text = mine.given(m.as, these);
  const fs::path folder = _options.home / "settings" / "given";
  std::error_code none;
  fs::create_directories(folder, none);
  // One that is there already may have been written in, or be on its way to somebody.
  fs::path file;
  for (int n = 1; n < 1000; ++n) {
    file = folder / (Held::file_name(p->name) + "-" + Held::file_name(m.as) + (n == 1 ? "" : "-" + std::to_string(n)) + ".txt");
    if (!fs::exists(file, none) || read_file(file) == text) break;
  }
  if (!write_file(file, text)) return no(utf8(file) + " could not be written");
  *said = of + ": they are in " + utf8(file) + ". Whoever drops that on the window of their " + p->name + " has them so", *ok = true;
}

void Session::lay_given(const msg::LaySettings& m, const std::string& by, loom::WeaveId asker, std::string* said, bool* ok) {
  const auto no = [&](std::string words) { *said = std::move(words), *ok = false; };
  const Piece* p = piece_named(m.name);
  if (!p) return no("nothing called '" + one_line(m.name, 60) + "' is open");
  const std::string name = p->name;
  fs::path file = path_of(m.path);
  std::string called = "'" + one_line(utf8(file.filename()), 60) + "'";
  std::error_code none;
  // "1.0": what was set of that version, as it was set aside. It is for one that began with nothing of it, and is no other program after all.
  bool aside = false;
  if (const apps::Copies copies = copies_of(name); !fs::exists(file, none))
    for (const apps::Copy& each : copies.all())
      if (!aside && each.of.called == utf8(file.filename())) aside = true, called = "what was set of " + one_line(each.of.called, 60), file = copies.in(each.name) / "settings" / settings_file(name).filename();
  if (aside && !fs::is_regular_file(file, none)) return no("nothing was set of " + one_line(utf8(path_of(m.path).filename()), 60) + " as it was set aside");
  if (!fs::is_regular_file(file, none)) return no("there is no file " + one_line(m.path, 200));
  const auto given = fs::file_size(file, none) <= 64 * 1024 ? living::Options::read_given((aside ? "[" + name + "]\n" : "") + read_file(file).value_or("")) : living::Options::Given{};
  if (given.of.empty()) return no(called + " holds no settings that somebody handed on");
  if (!same_name(given.of, name)) return no(called + " is for '" + one_line(given.of, 60) + "', and this is '" + name + "'");
  if (!p->set.list) return no("'" + name + "' says nothing that can be set of it");
  if (given.rows.empty()) return no(called + " sets nothing");
  std::string laid, so, wrong;
  const auto add = [](std::string& to, const std::string& words) { to += (to.empty() ? "" : "; ") + words; };
  for (const auto& [option, value] : given.rows) {
    p = piece_named(name); // it may be another by now, where a value before was one that it fell by
    const auto all = p ? kept_of(*p) : std::nullopt;
    const auto at = all ? settings_in(*all) : std::nullopt;
    if (!at) return no("what can be set of '" + name + "' was settled as it was built");
    std::string words;
    if (p->set.list->place_of(option) == p->set.list->options.size()) add(wrong, "there is no '" + one_line(option, 60) + "' in this one");
    else if (!misfit(p->set.list->options[p->set.list->place_of(option)], value, &words).empty()) add(wrong, "'" + option + "' stays: " + misfit(p->set.list->options[p->set.list->place_of(option)], value, nullptr));
    else if (setting_now(*p, option) == words) add(so, option);
    else if (bool did = false; change_live({name, said_path(*all, *at, option), value, false}, by, asker, &words, &did), did) {
      // A step with it, so that what it falls by is found here, and not among those that come after it.
      if (Piece* const q = piece_named(name); q && !q->paused && !q->out_of_sight()) step(*q, 1), drain();
      if (falls_by_a_change()) add(wrong, "'" + option + "' stays: it cannot bear " + one_line(value, 60));
      else add(laid, option + " is " + one_line(value, 60));
    }
    else add(wrong, words);
  }
  *ok = !laid.empty() || (wrong.empty() && !so.empty());
  *said = laid.empty() ? "nothing of " + called + " is another now" : called + " is laid on " + name + ": " + laid + ". Each can be taken back, in `live " + name + "`";
  if (!so.empty()) *said += ". So already: " + so;
  if (!wrong.empty()) *said += ". Not laid: " + wrong;
}

/// Somebody let go of a file over its window. It is read here only where it can be what is meant: settings of this application.
void Session::dropped_on(Piece& p, const std::string& path) {
  std::string person;
  for (const auto& [name, row] : _guests)
    if (row.person) person = person.empty() ? name : "somebody at its window";
  live_soon([this, id = p.id, name = p.name, path, person = person.empty() ? "somebody at its window" : person](std::string* said, bool* ok) {
    lay_given({name, path}, person, {}, said, ok);
    note(name, "a file was dropped on its window: " + *said, !*ok);
    if (Piece* const now = piece_named(name)) now->says = *said, now->says_until = now_ms() + 7000, step(*now, 0);
  });
}

std::vector<zen::Mark> Session::words_over(const Piece& p) const {
  if (p.says.empty() || !p.screen->wished()) return {};
  const zen::Vector2 size = p.screen->size() / p.screen->density();
  zen::Graphics g(size, p.assets.get());
  const double letters = 14, side = 10, row = zen::Font::basic()->measure("X", letters).y + 2;
  // Broken where there is a blank, into as many rows as it takes, of which so many are shown.
  std::vector<std::string> rows{""};
  for (std::size_t at = 0; at < p.says.size();) {
    const std::size_t end = std::min(p.says.find(' ', at), p.says.size());
    const std::string word = p.says.substr(at, end - at), with = rows.back().empty() ? word : rows.back() + " " + word;
    if (!rows.back().empty() && zen::Font::basic()->measure(with, letters).x > size.x - side * 2) rows.push_back(word);
    else rows.back() = with;
    at = end + 1;
  }
  const std::size_t most = std::max<std::size_t>(1, std::size_t(size.y / 2 / row));
  if (rows.size() > most) rows.resize(most), rows.back() += " ...";
  const double tall = double(rows.size()) * row + side * 1.4;
  g.fill_rectangle({0, size.y - tall, size.x, tall}, zen::Color::hex(0x14181f).faded(0.94));
  for (std::size_t i = 0; i < rows.size(); ++i) g.draw_text(rows[i], {side, size.y - tall + side * 0.7 + double(i) * row}, letters, zen::colors::white);
  return zen::read_ink(g.take_ink());
}

void Desk::does(const msg::GiveSettings& m, loom::Mail& mail) {
  _awaiting.emplace_back(_s->live_soon([s = _s, m](std::string* said, bool* ok) { s->give_settings(m, said, ok); }), mail.defer_answer());
}
void Desk::does(const msg::LaySettings& m, loom::Mail& mail) {
  _awaiting.emplace_back(_s->live_soon([s = _s, m, by = _s->who(mail.sender()), asker = mail.sender()](std::string* said, bool* ok) { s->lay_given(m, by, asker, said, ok); }), mail.defer_answer());
}
void Desk::does(const msg::LookSettings& m, loom::Mail& mail) { (void)mail.answer(_s->look_settings(m, who::may(who::Rule::look_settings, _s->standing(mail.sender())))); }

} // namespace living
