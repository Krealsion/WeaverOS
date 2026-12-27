// What is installed: put in from a .zip, opened and closed by its name, upgraded, taken back to the version before, and
// taken out. The folder of what is installed knows what is there (core/apps/folder.hpp), and the session what runs, so that
// each is told in one place and whoever asks is told the same.
//
// A newer version is never put over the one there is. It lies beside it as its `next` until the person has allowed it
// and it runs; then app.json says so, and until then, when they say no, and when it cannot begin, the one there is goes on.
// Whether a load waits, was allowed or came to nothing is seen here each turn from what is left of it. approvals.cpp knows of
// none of this, but for a no to a newer version, which it hands on (`said_no`): it is none to the application.

#include "desk.hpp"
#include "session.hpp"
#include "small.hpp"

#include <zen/content_id.hpp>

#include <algorithm>
#include <format>

namespace living {

namespace {

bool same_file(const fs::path& a, const fs::path& b) { return a.lexically_normal() == b.lexically_normal(); }

/// These mean something else where a name is asked for.
bool has_a_meaning(const std::string& name) {
  return std::ranges::any_of(std::initializer_list<const char*>{"core", "seed", "all", "root"}, [&](const char* each) { return same_name(name, each); });
}
std::string to_the_minute(const std::string& at) { return at.substr(0, 16); }
} // namespace

std::string Session::as_written(const std::string& name) const {
  if (const apps::App* a = _apps.named(name)) return a->name;
  for (const auto& p : _pieces)
    if (same_name(p->name, name)) return p->name;
  for (const Request& r : _requests)
    if (same_name(r.name, name)) return r.name;
  for (const Absent& a : _absent)
    if (same_name(a.load.name, name)) return a.load.name;
  return name;
}

bool Session::is_weave(const std::string& name) {
  const Absent* gone = absent_named(name);
  const Request* waits = request_named(name);
  return weave_named(name) || (gone && gone->weave) || (waits && waits->kind == Request::Kind::Weave) || _store.find("weave." + name);
}

// ---- which of its versions is which ----

bool Session::is_next(const std::string& name, const fs::path& file) const {
  const apps::App* a = _apps.named(name);
  return a && a->next && same_file(file, _apps.library_of(*a, a->next));
}

bool Session::is_installed(const std::string& name, const fs::path& file) const {
  const apps::App* a = _apps.named(name);
  return a && ((a->now && same_file(file, _apps.library_of(*a, a->now))) || is_next(name, file));
}

bool Session::has_other_files(const msg::Load& m) const {
  const apps::App* a = _apps.named(m.name);
  const loom::host::AuthorityRule* rule = _store.find(m.name);
  if (!a || !a->now || !rule || !rule->may_run) return false;
  std::error_code bad;
  const fs::path file = fs::absolute(path_of(m.path), bad);
  if (is_installed(m.name, file) && (m.assets.empty() || same_file(fs::absolute(path_of(m.assets), bad), file.parent_path() / "assets"))) return false;
  return loom::file_content_id_or_empty(utf8(file)) == rule->content_id;
}

fs::path Session::installed_library(const std::string& name, const fs::path& remembered) const {
  const apps::App* a = _apps.named(name);
  if (!a || !a->trouble.empty()) return remembered;
  // What waited to be loaded as its next asks again; whatever else was remembered, the one there is now is loaded.
  const bool waited = a->next && remembered.parent_path().filename() == std::to_string(a->next.n);
  return _apps.library_of(*a, waited || !a->now ? a->next : a->now);
}

/// Which of what was set aside this version last kept: its name, or an empty one for the copy that WeaverOS 0.1.0 made. Nothing: there is none.
std::optional<std::string> Session::last_kept_by(const apps::App& a, const apps::Version& v) const {
  if (const auto own = copies_of(a.name).newest_of(build_of(a, v).id)) return own->name;
  std::error_code none;
  return fs::is_directory(_apps.kept_as(a, v), none) ? std::optional(std::string()) : std::nullopt;
}

bool Session::is_as_it_was(const std::string& name) const {
  const apps::App* a = _apps.named(name);
  return a && a->as_it_was;
}

std::string Session::came_in(const std::string& name, const std::string& own) {
  apps::App* a = _apps.named(name);
  if (!a || !a->next) return {};
  const apps::Version was = a->now;
  const bool back = a->next.n == a->before.n;
  // Where the number could not be had this time, the one that was known goes on being what the next is held against.
  if (!back && was && !a->next.account && places::same_repo(was.repo, a->next.repo)) a->next.account = was.account, a->next.repository = was.repository;
  a->next.unsaid.clear();
  std::string why;
  if (!_apps.settle(*a, &why)) {
    if (std::exchange(_apps_trouble, why) != why) note(name, "which version runs could not be written down, and is tried again: " + why, true);
    return {};
  }
  add_place(*a);
  const std::string is = a->now.called();
  if (!was) return std::format("'{}' {} is installed, and open", name, is);
  if (back) {
    const bool copy = !a->as_it_was && own.empty() && last_kept_by(*a, a->now);
    return std::format("'{}' is back at {} from {}, {}. `back {}` returns to {}{}", name, is, was.called(), a->as_it_was ? "with what it kept when that came" : own.empty() ? "and goes on with what it keeps" : own, name, was.called(),
                       copy ? ", and `back " + name + " --as-it-was` gives this one what it kept when " + was.called() + " came" : "");
  }
  const int which = apps::newer(a->now.version, was.version);
  return std::format("'{}' goes from {} to {}{}, {}. `back {}` returns to {}", name, was.called(), was.called() != is ? is : was.build == a->now.build ? is + " with other files" : "another build of " + is,
                     which < 0 ? ", WHICH IS OLDER" : "", own.empty() ? "and goes on with what it keeps" : own, name, was.called());
}

void Session::forget_decision(const std::string& artifact) {
  std::string why;
  if (const loom::host::AuthorityRule* rule = _store.find(artifact); rule && rule->may_run && !_store.forget(artifact, &why)) note("", "what was decided about '" + artifact + "' could not be forgotten: " + why, true);
  const bool folder = _folders.erase(artifact) + _had_a_yes.erase(artifact) > 0;
  if (std::erase_if(_rebuilds, [&](const Rebuilds& r) { return r.artifact == artifact; }) || folder) write_rebuilds();
  if (_speech.erase(artifact)) (void)write_decisions(&why);
}

void Session::stop_asking(const std::string& name) {
  // Not left open: a no to what is asked there would be one to all that is called so.
  for (auto it = _asked.begin(); it != _asked.end();) {
    if (it->second.name != name) ++it;
    else _asker->drop(it->first), it = _asked.erase(it);
  }
}

void Session::nothing_came(const std::string& name) {
  apps::App* a = _apps.named(name);
  if (!a || !a->next) return;
  const std::string is = a->next.called(), why = a->now ? "; " + a->now.called() + " goes on" : ", and nothing of it is left";
  // It may have been allowed, and not have begun all the same.
  if (const Piece* p = piece_named(a->name)) allow_again(a->name, p->running, p->boxed);
  else if (a->now) allow_again(a->name, _apps.library_of(*a, a->now), a->now.boxed);
  else forget_decision(a->name);
  std::string bad;
  const std::string whose = a->name; // `a` may go
  if (!_apps.forget_next(*a, &bad)) note(whose, "what was unpacked of it is not taken away: " + bad, true);
  note(whose, is + " is not put in" + why, false);
}

void Session::was_opened(const std::string& name) {
  if (_dropping == name && !_bringing_back) _apps.done_beside("dropping.json"), _dropping.clear(); // it is wanted after all
  apps::App* a = _apps.named(name);
  if (!a || a->closed.empty()) return;
  a->closed.clear();
  std::string why;
  if (!_apps.write(*a, &why)) note(name, why, true);
}

std::string Session::was_closed(const std::string& name) {
  apps::App* a = _apps.named(name);
  if (!a || !a->trouble.empty()) return {};
  const std::string whose = a->name, waited = a->next ? a->next.called() : "";
  if (a->next) stop_asking(whose), nothing_came(whose);
  a = _apps.named(whose);
  if (!a) return "'" + whose + "' " + waited + " waited for the person's decision, and is not installed";
  a->closed = local_time();
  std::string why;
  if (!_apps.write(*a, &why)) note(whose, why, true);
  return std::format("'{}' is closed, and what it keeps is put down. `launch {}` opens it again{}", whose, whose, waited.empty() ? "" : ". " + waited + ", which waited for the person's decision, is not put in: `take` it again for that");
}

// ---- putting in ----

bool Session::take(const std::string& zip, const std::string& by, const who::Standing& as, std::string* key, std::string* words) {
  if (zip.find("://") != std::string::npos) return *words = zip + " is no file on this PC. `get` fetches an application from GitHub, by its name or the address of its page; what another place has, your browser saves, and `take` puts it in", false;
  std::error_code bad;
  const fs::path file = fs::absolute(path_of(zip), bad);
  // The last place is a person's: were all of them an agent's, over and over, nobody else could put anything in.
  if (_taking.size() >= (who::may(who::Rule::take_last_place, as) ? most_taking : most_taking - 1)) return *words = std::format("{} are being unpacked already; ask again in a moment", _taking.size()), false;
  auto t = std::make_unique<Taking>();
  t->key = *key = std::format("take-{}", _next_taking++), t->by = by, t->as = as, t->zip = utf8(file.filename());
  // Not in the session's turn: all the windows would stand still for a large one, and for a PC that does not answer.
  t->thread = std::jthread([this, file, to = t.get()](std::stop_token stop) {
    try {
      std::error_code none;
      const fs::file_status is = fs::status(file, none);
      if (fs::is_directory(is)) to->got.why = utf8(file) + " is a folder, and `take` wants the .zip itself";
      else if (!fs::is_regular_file(is)) to->got.why = "there is no " + utf8(file);
      else to->got = _apps.unpack(file, stop);
    } catch (const std::exception& e) {
      to->got = {.why = std::string("it could not be unpacked: ") + e.what()};
    }
    to->done = true;
  });
  _taking.push_back(std::move(t));
  return true;
}

bool Session::put_in(apps::Unpacked u, const std::string& by, const who::Standing& as, std::string* words) {
  const auto no = [&](std::string why) { return _apps.leave(u), *words = std::move(why), false; };
  const std::string name = u.name;
  const apps::Version v = u.version;
  if (has_a_meaning(name)) return no("nothing is called '" + name + "' here: that word means something else to the session. Whoever made it has to give it another name");
  if (const std::string here = as_written(name); here != name) return no("there is '" + here + "' already, and names that differ in case alone are one. If it is the same application, whoever made it has to write its name as it was; if it is another, `drop " + here + "` comes first");
  if (!piece_named(name))
    if (const std::string taken = name_taken(name); !taken.empty()) return no(taken);
  if (const Absent* gone = absent_named(name); (gone && gone->weave) || std::ranges::any_of(_requests, [&](const Request& r) { return r.name == name && r.kind == Request::Kind::Weave; }))
    return no("a weave is called '" + name + "' here, though it does not run now, and what it keeps goes by its name: `unload-weave " + name + "` comes first, if nobody needs it");
  // What they answer is about what they read. Another in its place would run by their yes, or be refused by their no.
  if (const Request* r = request_named(name); r && r->question) return no("the person is being asked about " + r->owner + "'s '" + name + "' now, and what they say is about that one; ask again once they have answered (`approvals wait " + name + "` says when)");

  const loom::host::AuthorityRule* rule = _store.find(name);
  if (rule && !rule->may_run) return no("'" + name + "' is denied by the person. As root, `lift " + name + "` takes that back, and then it can be put in");
  if (std::string said; said_no_to(name, v.build, by, &said)) return no(said);
  const apps::App* had = _apps.named(name);
  if (had && !had->trouble.empty()) return no(had->trouble + ": `drop " + name + "` takes it out, and then it can be put in anew");
  if (had && _apps.there(*had, had->now) && had->now.sum == v.sum) {
    _apps.leave(u);
    if (apps::App with = *had; with.now.other.empty() && !v.other.empty() && with.now.build == v.build) { // from before that was written down
      std::string bad;
      with.now.other = v.other, with.now.other_build = v.other_build;
      if (_apps.write(with, &bad)) *_apps.named(name) = std::move(with);
      else note(name, bad, true);
    }
    const std::string there = std::format("'{}' {} is installed already, out of the same .zip", name, had->now.called());
    if (piece_named(name)) return *words = there + ", and open", true;
    const bool ok = launch(name, by, words);
    return *words = there + ". " + *words, ok;
  }
  if (had && _apps.there(*had, had->before) && had->before.sum == v.sum) return _apps.leave(u), go_back(name, false, by, words);
  if (had && had->now) {
    if (had->refused(v) && !who::may(who::Rule::take_what_was_refused, as)) return no(who::no(who::Rule::take_what_was_refused, name));
    // A .zip that only has other files than the one there is is a person's to hand in. Of one that was fetched it is known whose it is, and that decides
    // whether the person is asked (is_asked_though_allowed).
    if (rule && rule->may_run && rule->content_id == v.build && v.repo.empty() && !who::may(who::Rule::take_other_files, as)) return no(who::no(who::Rule::take_other_files, name));
  }

  std::string why;
  const Piece* const runs = piece_named(name);
  const std::string elsewhere = runs && !is_installed(name, runs->file) ? utf8(runs->file) : "";
  u.version.by = by, u.version.at = local_time();
  if (!_apps.add(std::move(u), &why)) return *words = why, false;
  const bool ok = bring_in(name, by, words);
  if (ok && !elsewhere.empty()) *words += ". What ran under that name until now, " + elsewhere + ", is left as it is";
  if (ok || request_named(name)) return *words += v.boxed ? "; it is boxed" : "; it is NATIVE, and can do on this PC what you can", true;
  // It waits for nothing, so nothing is left of it; and what could not run is no application here.
  nothing_came(name);
  *words = std::format("{} {} is not put in: {}", name, v.called(), *words);
  return false;
}

bool Session::bring_in(const std::string& name, const std::string& by, std::string* words) {
  const apps::App* a = _apps.named(name);
  const fs::path library = _apps.library_of(*a, a->next);
  const std::string is = a->next.called(), was = a->now ? a->now.called() : "";
  // Its version, and the words of its maker, are those of the code that came in its .zip, and of no other.
  if (loom::file_content_id_or_empty(utf8(library)) != a->next.build) return *words = std::format("the code of '{}' {} at {} is not the one that was put in: somebody changed it. `take` its .zip for that", name, is, utf8(library)), false;
  const bool ok = piece_named(name) ? reload(name, utf8(library), nullptr, words, by) : load({name, utf8(library), utf8(library.parent_path() / "assets"), false}, by, nullptr, words);
  if (const Request* r = ok ? nullptr : request_named(name); r && same_file(path_of(r->file), library))
    *words = std::format("'{}' {} is unpacked, and waits for the person's answer in the session's own dialog: it {} once they allow it. `approvals wait {}` hears the answer", name, is,
                         was.empty() ? "is installed, and opens," : "takes the place of " + was, name);
  return ok;
}

void Session::came_from(const std::string& name, const places::Release& r, bool followed) {
  // Put in by hand, and the very file that its release has: from now on it is known where a newer one would be.
  apps::App* a = _apps.named(name);
  if (!a || !a->now || (!followed && !a->now.repo.empty()) || !r.sha256.starts_with(a->now.sum)) return;
  const std::string was = a->now.repo;
  apps::App known = *a;
  known.now.repo = r.repo, known.now.release = r.tag;
  std::string why;
  if (!_apps.write(known, &why)) return note(name, why, true);
  *a = known;
  if (!was.empty() && !places::same_repo(was, r.repo)) follow_place(was, r.repo); // one that they added themselves is by the new name in their own list, too
}

std::string origin(const apps::Version& v) {
  if (!v.repo.empty()) return places::shown(v.repo) + ", its release " + v.release;
  return v.from.empty() ? "a file" : "the file \"" + v.from + "\"";
}

std::string Session::version_words(const Request& r) const {
  if (!is_next(r.name, path_of(r.file))) return {};
  const apps::App& a = *_apps.named(r.name);
  std::string from = ", from " + origin(a.next);
  for (const Careful& each : careful_of(a.name)) from += ". " + each.whole;
  if (const std::string unknown = hands_not_known(a); !unknown.empty()) from += ". " + unknown.substr(0, unknown.size() - 1);
  const std::uintmax_t kept = a.now ? 0 : apps::Keeps(_options.home, a.name).size();
  if (r.build != a.next.build) return "\nVersion: NOT KNOWN, as its code was changed after it was put in";
  if (!a.now) return "\nVersion: " + a.next.called() + ", new here" + from + (kept ? ". It is given what was kept under this name before, " + apps::size_words(kept) : "");
  return std::format("\nVersion: {}{}, in place of {}{}", a.next.called(), a.next.n == a.before.n ? ", going back" : apps::newer(a.next.version, a.now.version) < 0 ? ", WHICH IS OLDER" : "", a.now.called(), from);
}

bool Session::has_another(const std::string& name) const {
  const apps::App* a = _apps.named(name);
  return (a && a->now) || std::ranges::any_of(_pieces, [&](const auto& p) { return p->name == name; });
}

bool Session::said_no(const Request& r) {
  apps::App* a = _apps.named(r.name);
  if (!has_another(r.name) || !is_next(r.name, path_of(r.file))) return false;
  const Request denied = r; // it goes now
  a->denied = a->now && a->now.build == denied.build ? a->next.sum : denied.build; // where the code is the one there is, the no was to what lies beside it
  drop_request(denied.name, denied.kind);
  const std::string words = std::format("the person said no to '{}' {}: {} stays, and may run as before", a->name, a->next.called(), a->now ? a->now.called() : "what runs");
  note(denied.name, words, false);
  nothing_came(denied.name);
  remember_pieces();
  tell(_desk_id, Answered{denied.name, false, words});
  return true;
}

// ---- opening, and going back ----

bool Session::launch(const std::string& asked, const std::string& by, std::string* words) {
  const std::string name = as_written(asked);
  if (Piece* p = piece_named(name)) {
    if (p->stopped) return reload(name, "", nullptr, words, by);
    const bool away = p->out_of_sight();
    if (away) p->screen->reveal();
    p->paused = false;
    return *words = "'" + name + "' is open" + (away ? " again, where it was put away" : " already"), true;
  }
  const apps::App* a = _apps.named(name);
  if (!a) {
    if (absent_named(name)) return load_absent(name, nullptr, words);
    if (weave_named(name)) return *words = "'" + name + "' is a weave, with no window to open; it runs", false;
    return *words = "nothing called '" + name + "' is installed" + (to_be_had().named(name) ? " yet: `get " + name + "` fetches it" : ". `apps` lists what is, and what can be had"), false;
  }
  if (!a->trouble.empty()) return *words = a->trouble, false;
  if (!a->now) return bring_in(name, by, words) || request_named(name);
  if (!_apps.there(*a, a->now))
    return *words = std::format("the files of '{}' {} are gone from {}. `take` its .zip again{}, or `drop {}`", name, a->now.called(), utf8(_apps.folder_of(*a, a->now)),
                                _apps.there(*a, a->before) ? ", `back " + name + "` for " + a->before.called() : "", name), false;
  const fs::path library = _apps.library_of(*a, a->now);
  if (load({name, utf8(library), utf8(library.parent_path() / "assets"), false}, by, nullptr, words)) return *words = std::format("'{}' {} is open", name, a->now.called()), true;
  return request_named(name) != nullptr;
}

bool Session::go_back(const std::string& asked, bool as_it_was, const std::string& by, std::string* words) {
  const std::string name = as_written(asked);
  apps::App* a = _apps.named(name);
  if (!a && as_it_was && piece_named(name)) return has_as_it_was(name, words); // by whoever makes it, and never installed
  if (!a || !a->trouble.empty()) return *words = a ? a->trouble : "nothing called '" + name + "' is installed", false;
  if (a->next) return *words = std::format("'{}' {} waits for the person's answer; that comes first", name, a->next.called()), false;
  const bool is_back = a->now.n < a->before.n; // by an earlier `back`: then only what it kept is wanted as it was
  if (as_it_was && !a->before) return has_as_it_was(name, words);
  const auto then = as_it_was ? last_kept_by(*a, is_back ? a->now : a->before) : std::nullopt;
  if (as_it_was && !then) return *words = "there is no copy of what '" + name + "' kept then", false;
  std::string why;
  if (as_it_was && is_back) {
    std::optional<apps::Copy> now;
    bool is_new = false;
    const Piece* const p = piece_named(name);
    if ((p && !is_down(*p, &why)) || !copies_of(name).make(kept_by(name), "it was to be as it was", &now, &is_new, &why)) return *words = "what it keeps now could not be set aside first, so nothing is done: " + why, false;
    a->as_it_was = true, a->copy = *then;
    return _apps.write(*a, &why) ? puts_back(*a, words) : (*words = why, false);
  }
  if (!a->before) return *words = std::format("there is no version of '{}' before {} here", name, a->now.called()), false;
  if (!_apps.there(*a, a->before)) return *words = std::format("the files of '{}' {} are gone from {}", name, a->before.called(), utf8(_apps.folder_of(*a, a->before))), false;
  apps::App going = *a;
  going.next = going.before, going.as_it_was = as_it_was, going.copy = then.value_or("");
  if (!_apps.write(going, &why)) return *words = why, false;
  *a = going;
  // A person goes back to what they had allowed: that very code had their yes, and it is that code still.
  std::optional<loom::host::AuthorityRule> had;
  if (const loom::host::AuthorityRule* now = _store.find(name); now && now->may_run && is_person(by) && _had_a_yes.contains(name)) {
    const auto& yes = _had_a_yes[name];
    if (const std::string build = a->next.build; std::ranges::find(yes, build) != yes.end() && loom::file_content_id_or_empty(utf8(_apps.library_of(*a, a->next))) == build) {
      had = *now;
      loom::host::AuthorityRule rule = *now;
      rule.content_id = build, rule.send = speech_for(name, is_boxed(_apps.library_of(*a, a->next)));
      rule.note = by + " goes back to this build, which they had allowed";
      if (!put_for_build(rule, &why)) note(name, "it could not be recorded that they had allowed it: " + why, true);
    }
  }
  const bool ok = bring_in(name, by, words);
  if (!ok && !request_named(name)) {
    if (had && !_store.put(*had, &why)) note(name, why, true); // what goes on is as it was allowed
    nothing_came(name);
  }
  return ok || request_named(name);
}

bool Session::puts_back(apps::App& a, std::string* words) {
  const std::string name = a.name, called = a.now.called();
  const bool runs = piece_named(name);
  std::string why;
  if (Piece* const p = piece_named(name)) p->to_pick_up = true, (void)unload(name, &why); // what it keeps now has been set aside
  const apps::Copies copies = copies_of(name);
  const bool ok = a.copy.empty() ? apps::Keeps(_options.home, name).put_back(_apps.kept_as(a, a.now), [&] { _apps.about_to(); }, &why) : copies.put_back(a.copy, &why, true);
  _held.forget(name);
  if (!ok) return note(name, why, true), *words = why + "; it is tried again as the session starts", false;
  const std::string a_copy = a.copy;
  a.as_it_was = false, a.copy.clear();
  forget_set_changes(name);
  if (!_apps.write(a, &why) || !copies.taken_by(build_of(a, a.now), &why, a_copy)) note(name, why, true);
  *words = std::format("'{}' {} has what it kept when the other version took its place", name, called);
  note(name, *words, false);
  if (std::string opened; runs && !launch(name, a.now.by, &opened)) *words += ", and is closed: " + opened;
  return true;
}

// ---- taking out ----

bool Session::finish_drop(const std::string& name, bool delete_kept, std::string* words) {
  // Each of these can be done twice, for one that was cut short.
  std::string ignored;
  stop_asking(name);
  if (piece_named(name) || request_named(name) || absent_named(name)) (void)unload(name, &ignored);
  forget_decision(name);
  std::string why;
  if (delete_kept) {
    _apps.about_to();
    if (!apps::Keeps(_options.home, name).remove(&why) || !copies_of(name).remove(&why)) return *words = why, false;
    _held.forget(name);
  }
  return _apps.remove(name, &why) || (*words = why, false);
}

bool Session::drop(const std::string& asked, bool keep, bool delete_kept, std::string* words) {
  const std::string name = as_written(asked);
  if (keep && delete_kept) return *words = "--keep and --delete-kept are each other's opposite: say one", false;
  const apps::App* a = _apps.named(name);
  Piece* const p = piece_named(name);
  if (!a && !p && is_weave(name)) return *words = "'" + name + "' is a weave, and no application: `unload-weave " + name + "` takes it out, and what it keeps stays", false;
  const Absent* gone = absent_named(name);
  const Request* waits = request_named(name);
  if (p) (void)put_down(*p); // so that it is counted as it is
  std::uintmax_t size = Held::good_name(name) ? apps::Keeps(_options.home, name).size() : 0;
  if (Held::good_name(name))
    for (const apps::Copy& each : copies_of(name).all()) size += each.bytes; // it goes with the rest, and is worth as much
  if (!a && !p && !gone && !waits && !size) return *words = "nothing here is called '" + name + "': `apps` lists what is", false;
  if (size && !keep && !delete_kept)
    return *words = std::format("nothing is done yet: '{}' keeps {}. `drop {} --keep` leaves that for when it is put in again, and `drop {} --delete-kept` deletes it for good", name, apps::size_words(size), name, name), false;

  // What the files are that are left be, for one that was never installed.
  const std::string is = a && a->now ? " " + a->now.called() : "", elsewhere = a ? "" : p ? utf8(p->file) : gone ? gone->load.path : waits ? waits->file : "";
  const bool allowed = _store.find(name) && _store.find(name)->may_run, denied = _store.find(name) && !_store.find(name)->may_run, only_kept = !a && !p && !gone && !waits;
  // Written down first, so that one that is cut short is finished at the next start.
  zen::Kept row(zen::Kept::Map{});
  row["name"] = name, row["delete_kept"] = delete_kept;
  std::error_code bad;
  fs::create_directories(_apps.where(), bad);
  std::string why;
  if (!_apps.write_beside("dropping.json", row.to_text(), &why)) return *words = why, false;
  if (!finish_drop(name, delete_kept, &why)) return _dropping = name, note(name, "it could not be taken out whole, which is done at the next start: " + why, true), *words = "it is not taken out whole yet: " + why + ". That is done as the session starts the next time", false;
  _apps.done_beside("dropping.json");
  *words = "'" + name + "'" + is + (only_kept ? " was taken out before" : " is taken out");
  if (!elsewhere.empty()) *words += ". It was never installed, and its files stay where they are: " + elsewhere;
  if (allowed) *words += ". Whatever is put in under that name asks the person anew";
  if (denied) *words += ". It stays denied: as root, `lift " + name + "` takes that back";
  *words += !size ? ". It kept nothing" : delete_kept ? ". What it kept, " + apps::size_words(size) + ", is deleted" : ". What it kept, " + apps::size_words(size) + ", stays, and goes on in what is put in under that name; `drop " + name + " --delete-kept` deletes it";
  note(name, *words, false);
  return true;
}

// ---- as the session begins, and each turn ----

void Session::begin_apps() {
  _apps.clear();
  for (const apps::App& a : _apps.all())
    if (!a.trouble.empty()) note(a.name, a.trouble, true);
  if (const auto text = read_file(_apps.where() / "dropping.json")) {
    const auto row = zen::Kept::from_text(*text);
    const zen::Kept *name = row ? row->find("name") : nullptr, *del = row ? row->find("delete_kept") : nullptr;
    if (std::string why; name && name->as_text() && Held::good_name(*name->as_text())) {
      _dropping = *name->as_text();
      const bool ok = _dropped = finish_drop(_dropping, del && del->as_bool().value_or(false), &why);
      note(_dropping, ok ? "it was being taken out as the session ended, and is out now" : "it could not be taken out whole, which is tried at the next start: " + why, !ok);
    }
  }
  // What it kept is put back before it has begun with anything else.
  for (std::size_t i = 0; i < _apps.all().size(); ++i)
    if (apps::App& a = *_apps.named(_apps.all()[i].name); a.as_it_was && !a.next)
      if (std::string words; !puts_back(a, &words)) note(a.name, words, true);
}

void Session::go_on_with_apps() {
  if (_options.alone) return;
  std::vector<std::pair<std::string, std::string>> waited;
  for (const apps::App& a : _apps.all())
    if (a.next && !request_named(a.name)) waited.emplace_back(a.name, a.next.by);
  for (const auto& [name, by] : waited) {
    std::string words;
    if (!bring_in(name, by, &words) && !request_named(name)) nothing_came(name);
  }
}

void Session::apps_turn() {
  for (std::size_t i = 0; i < _taking.size();) {
    if (!_taking[i]->done) {
      tell_how_far(*_taking[i]);
      ++i;
      continue;
    }
    const std::unique_ptr<Taking> t = std::move(_taking[i]);
    _taking.erase(_taking.begin() + std::ptrdiff_t(i));
    t->thread.join();
    std::string words;
    bool ok = false;
    const bool fetched = !t->repo.empty();
    const std::string whose = t->only_looks || t->is_newest ? "" : t->got.name;
    if (t->only_looks || t->is_newest) ok = true, words = t->got.why;
    else if (!t->got.why.empty()) words = (fetched || t->own_text ? "" : t->zip + " could not be taken: ") + t->got.why;
    else ok = put_in(std::move(t->got), t->by, t->as, &words);
    if (t->is_newest) came_from(t->release->name, *t->release, !t->along.empty());
    if (ok && t->by_address) {
      const std::string name = t->release->name;
      _by_address.insert_or_assign(name, *t->release);
      if (const apps::App* a = _apps.named(name); a && a->now && !a->next) add_place(*a); // it was here already
    }
    // Whether something of what was kept is missing in it is known once it has begun, and belongs into the answer.
    if (const Piece* const p = ok ? piece_named(whose) : nullptr; p && p->aside) {
      drain(), pick_up_waiting(), drain();
      if (Piece* const now = piece_named(whose)) {
        std::string lacks = now->aside ? look_what_is_missing(*now) : now->lacks_said;
        if (!lacks.empty()) words += ". " + lacks;
      }
    }
    if (ok && fetched && who::is(who::Who::person, t->as) && request_named(t->release->name)) words = is_here(*t);
    if (ok && !t->along.empty()) words = t->along + ". " + words;
    if (!ok) note("", t->by + (fetched ? " asked for " : t->own_text ? " asked for the next version of " : " asked to put in ") + log::as_said(short_of(t->zip, 80)) + ": " + words, false);
    tell(_desk_id, Answered{t->key, ok, words});
  }
  for (std::size_t i = 0; i < _apps.all().size(); ++i) {
    if (!_apps.all()[i].next && !_apps.all()[i].as_it_was) continue;
    const apps::App a = _apps.all()[i]; // copied: each of these may change it, or take it away
    const Piece* p = piece_named(a.name);
    if (a.next && p && is_next(a.name, p->file)) {
      // Another program may hold its app.json. Each try stands still for a second, and so do all the others with it.
      if (now_ms() < _apps_again) continue;
      _apps_wait = std::clamp(_apps_wait * 2, 2000.0, 60'000.0), _apps_again = now_ms() + _apps_wait;
      if (const std::string words = came_in(a.name); !words.empty()) note(a.name, words, false), remember_pieces(), _apps_again = _apps_wait = 0;
    } else if (a.next && !request_named(a.name) && !_options.alone) { // with nothing brought back, the next start asks again
      nothing_came(a.name);
      if (!_apps.named(a.name)) return; // the rest in the next turn
    } else if (a.as_it_was && !a.next) {
      std::string words;
      if (!puts_back(*_apps.named(a.name), &words)) _apps.named(a.name)->as_it_was = false; // it is, on the disk, and the next start tries again
    }
  }
}

// ---- what there is ----

msg::App Session::look_at(const std::string& name) {
  msg::App out;
  out.name = name;
  out.keeps = std::int64_t(apps::Keeps(_options.home, name).size());
  const apps::App* a = _apps.named(name);
  if (a && a->now) {
    const apps::Version& v = a->now;
    out.version = v.called(), out.about = v.about, out.source = v.source, out.kind = v.boxed ? "boxed" : "native";
    out.installed = true, out.by = v.by, out.at = v.at, out.from = v.from, out.place = v.repo.empty() ? "" : places::address_of(v.repo), out.file = utf8(_apps.library_of(*a, v));
    if (a->before) out.before = a->before.called();
  } else if (a && a->next) {
    const apps::Version& v = a->next;
    out.version = v.called(), out.about = v.about, out.source = v.source, out.kind = v.boxed ? "boxed" : "native", out.by = v.by, out.at = v.at, out.from = v.from, out.place = v.repo.empty() ? "" : places::address_of(v.repo), out.file = utf8(_apps.library_of(*a, v));
  }
  if (a && a->now && a->next) out.next = a->next.called();
  if (a && !a->trouble.empty()) out.trouble = a->trouble, out.installed = true;
  if (a && a->now && !_apps.there(*a, a->now)) out.trouble = "its files are gone from " + utf8(_apps.folder_of(*a, a->now)) + ": `take` its .zip again, or `drop` it";
  if (const loom::host::AuthorityRule* rule = _store.find(name); a && a->now && rule && !rule->may_run) out.trouble = "you denied it, and it runs no more: as root, `lift " + name + "` takes that back";
  const std::string or_back = a && a->before ? ". `back " + name + "` returns to " + a->before.called() : "";
  if (const Piece* p = piece_named(name)) {
    out.state = p->stopped ? "stopped" : p->screen->hidden() ? "put away" : p->paused ? "paused" : "open";
    out.since = p->since;
    if (out.trouble.empty()) out.trouble = p->unkept;
    if (out.trouble.empty()) out.trouble = p->lacks.empty() ? "" : lacks_words(name);
    if (!p->trouble.empty() && out.trouble.empty()) out.trouble = p->trouble + or_back;
    if (!is_installed(name, p->file)) {
      if (a && a->trouble.empty()) out.trouble = "what runs is not what is installed, but " + p->owner + "'s " + utf8(p->file);
      else if (a) out.file = utf8(p->file);
      else out.version = "build " + loom::file_content_id_or_empty(utf8(p->running)).substr(0, 8), out.file = utf8(p->file), out.by = p->owner;
      out.kind = p->boxed ? "boxed" : "native";
    }
    return out;
  }
  if (const Request* r = request_named(name); r && (!a || !a->now)) {
    out.state = "waits";
    if (!a) out.version = "build " + r->build.substr(0, 8), out.kind = r->boxed ? "boxed" : "native", out.by = r->owner, out.file = r->file;
    return out;
  }
  if (const Absent* gone = absent_named(name); gone && !gone->weave) {
    out.state = "not running";
    if (out.trouble.empty()) out.trouble = gone->why + or_back;
    if (!a) out.by = gone->owner, out.file = gone->load.path;
    return out;
  }
  if (a && out.trouble.empty()) out.trouble = lacks_words(name);
  out.state = a ? a->trouble.empty() ? "closed" : "not running" : "gone";
  if (a) out.since = a->closed;
  return out;
}

namespace {
std::string how_it_is(const msg::App& a) {
  if (a.state == "waits") return "waits for the person's answer";
  if (a.state == "gone") return "taken out, or never here";
  return a.state + (a.since.empty() ? "" : " since " + to_the_minute(a.since));
}
std::string keeps_words(const msg::App& a) { return a.keeps ? "keeps " + apps::size_words(std::uintmax_t(a.keeps)) : "keeps nothing"; }

std::string all_of(const msg::App& a) {
  std::string out = a.name + (a.version.empty() ? "" : " " + a.version) + (a.kind.empty() ? "" : ", " + a.kind) + (a.about.empty() ? "" : ": " + a.about);
  const auto line = [&](const std::string& words) { out += "\n  " + words; };
  line(how_it_is(a) + ", " + keeps_words(a));
  if (!a.trouble.empty()) line("TROUBLE: " + a.trouble);
  if (!a.next.empty()) line(a.next + " waits for the person's answer, to take its place");
  if (!a.at.empty()) line(std::format("put in by {} at {}, from {}", a.by, to_the_minute(a.at), a.place.empty() ? a.from : a.place + ". `get " + a.name + "` looks whether there is a newer one"));
  else if (a.state == "gone") line("nothing by that name is installed: `drop " + a.name + " --delete-kept` deletes what is still kept");
  else if (!a.installed) line("never installed: it is " + a.by + "'s, from the folder it was built in");
  if (!a.before.empty()) line("before it there was " + a.before + ": `back " + a.name + "` returns to that");
  if (!a.source.empty()) line("its source, as its maker says: " + a.source);
  if (!a.file.empty()) line("its library: " + a.file);
  return out;
}
} // namespace

msg::Apps Session::look_apps(const std::string& asked) {
  msg::Apps out;
  for (const auto& p : _pieces) (void)put_down(*p); // so that what each keeps is counted as it is
  if (!asked.empty()) {
    const std::string name = as_written(asked);
    const bool weave = !_apps.named(name) && !piece_named(name) && is_weave(name);
    if (Held::good_name(name) && !weave) {
      msg::App a = look_at(name);
      const std::string offer = a.installed ? "" : offer_words(name);
      if (a.state != "gone" || a.keeps) out.words = all_of(a) + (trust_words(name).empty() ? "" : "\n  " + trust_words(name)) + (aside_words(name).empty() ? "" : "\n  " + aside_words(name)) + (offer.empty() ? "" : "\n" + offer), out.all.push_back(std::move(a));
      else if (!offer.empty()) return out.words = offer, (void)offered(&out.to_be_had), std::erase_if(out.to_be_had, [&](const msg::Offer& o) { return !same_name(o.name, name); }), out;
    }
    if (out.all.empty()) out.words = weave ? "'" + name + "' is a weave, and no application: `who " + name + "` tells of it" : "nothing here is called '" + name + "'";
    return out;
  }
  // By their names: what is installed; what runs, waits or did not come back without being so; and what only something
  // that was here still keeps.
  std::vector<std::string> names[3];
  std::set<std::string> known;
  const auto add = [&](int which, const std::string& name) {
    if (known.insert(name).second) names[which].push_back(name);
  };
  for (const apps::App& a : _apps.all()) add(0, a.name);
  for (const auto& p : _pieces) add(1, p->name);
  for (const Request& r : _requests)
    if (r.kind == Request::Kind::Piece) add(1, r.name);
  for (const Absent& a : _absent)
    if (!a.weave) add(1, a.load.name);
  for (const auto& w : _weaves) known.insert(w->name);
  for (const Request& r : _requests) known.insert(r.name);
  for (const Absent& a : _absent) known.insert(a.load.name);
  for (const loom::host::AuthorityRule& r : _store.rules())
    if (r.artifact.starts_with("weave.")) known.insert(r.artifact.substr(6)); // out now, and what it keeps is its own
  for (const std::string& name : apps::Keeps::names(_options.home)) add(2, name);

  std::size_t name = 0, version = 0, how = 0, keeps = 0;
  for (auto& each : names) {
    std::ranges::sort(each);
    for (const std::string& n : each) {
      out.all.push_back(look_at(n));
      const msg::App& a = out.all.back();
      name = std::max(name, a.name.size()), version = std::max(version, a.version.size()), how = std::max(how, how_it_is(a).size()), keeps = std::max(keeps, keeps_words(a).size());
    }
  }
  for (const msg::App& a : out.all) {
    if (!a.installed && a.state == "gone") {
      out.words += std::format("{:<{}}  nothing by that name is here, and it {} still: `drop {} --delete-kept` deletes that\n", a.name, name, keeps_words(a), a.name);
      continue;
    }
    std::string row = std::format("{:<{}}  {:<{}}  {:<6}  {:<{}}  {:<{}}  {}", a.name, name, a.version, version, a.kind, how_it_is(a), how, keeps_words(a), keeps,
                                  !a.installed && a.at.empty() ? "NOT INSTALLED: it is " + a.by + "'s, from " + a.file : a.by.empty() ? a.about : "by " + a.by + (a.about.empty() ? "" : ": " + a.about));
    out.words += row.substr(0, row.find_last_not_of(' ') + 1) + "\n";
    if (!a.trouble.empty()) out.words += "    TROUBLE: " + a.trouble + "\n";
    if (!a.next.empty()) out.words += "    " + a.next + " waits for the person's answer, to take its place\n";
  }
  const std::string more = offered(&out.to_be_had);
  if (out.all.empty()) out.words = more.empty() ? "No application is here yet. `take <file.zip>` puts one in.\n" : "No application is here yet.\n";
  if (!more.empty()) out.words += "\n" + more;
  return out;
}

// ---- the desk ----

namespace {
void answer(loom::Mail& mail, bool ok, const std::string& words) {
  if (ok) (void)mail.answer(loom::Result{words});
  else (void)mail.answer(loom::Refused{words});
}
} // namespace

void Desk::does(const msg::Take& m, loom::Mail& mail) {
  std::string key, words;
  if (!_s->take(m.path, _s->who(mail.sender()), _s->standing(mail.sender()), &key, &words)) return answer(mail, false, words);
  _awaiting.emplace_back(key, mail.defer_answer());
}

void Desk::does(const msg::Launch& m, loom::Mail& mail) {
  std::string words;
  const bool ok = _s->launch(m.name, _s->who(mail.sender()), &words);
  answer(mail, ok, words);
}

void Desk::does(const msg::Move& m, loom::Mail& mail) {
  std::string words;
  const std::string key = _s->ask_move(m, _s->who(mail.sender()), _s->standing(mail.sender()), &words);
  if (key.empty()) return answer(mail, false, words);
  _awaiting.emplace_back(key, mail.defer_answer());
}
void Desk::does(const msg::Back& m, loom::Mail& mail) {
  std::string words;
  const bool ok = _s->go_back(m.name, m.as_it_was, _s->who(mail.sender()), &words);
  answer(mail, ok, words);
}

void Desk::does(const msg::Drop& m, loom::Mail& mail) {
  std::string words;
  const bool ok = _s->drop(m.name, m.keep, m.delete_kept, &words);
  answer(mail, ok, words);
}

void Desk::does(const msg::LookApps& m, loom::Mail& mail) { (void)mail.answer(_s->look_apps(m.name)); }

} // namespace living
