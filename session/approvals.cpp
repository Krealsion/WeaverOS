// The person's approvals, in the session's own turn. Unless developer mode is on, a load, reload or
// new core of a build nobody has decided on is held as a request, and the person is asked in a
// dialog of the session's own (asker.cpp). What they choose is recorded in Loom's standing
// decisions, `<home>/loom-authority.json`, the file and form `loom-host`'s `authority` command
// writes, and what waited is tried again. "Allow its rebuilds until" is kept beside it, in
// `<home>/approvals.json`, since a standing decision has no time in it.
//
// Only the dialog decides. The answers are read here from the asker, which hears nothing from the
// bus; the desk's shapes for approvals ask and wait, and carry no decision.

#include "names.hpp"
#include "desk.hpp"
#include "session.hpp"
#include "small.hpp"

#include <line_words.hpp>
#include <zen/content_id.hpp>
#include <zengine/kept.hpp>

#include <algorithm>
#include <chrono>
#include <ctime>
#include <format>
#include <fstream>
#include <iterator>

namespace living {

namespace {

using Decision = loom::host::AuthorityRule;

constexpr const char* say_anything = "any shape -> any target";
constexpr std::int64_t day = 24 * 60 * 60;

std::int64_t now_seconds() { return std::int64_t(std::time(nullptr)); }

std::string at_text(std::int64_t t, const char* form = "%Y-%m-%d %H:%M:%S") {
  const std::time_t when = std::time_t(t);
  std::tm tm{};
#if defined(_WIN32)
  localtime_s(&tm, &when);
#else
  localtime_r(&when, &tm);
#endif
  char out[32];
  std::strftime(out, sizeof out, form, &tm);
  return out;
}

std::string brief(const std::string& build) {
  return build.empty() ? "(unknown)" : build.substr(0, 8);
}

bool says_anything(const Decision& r) {
  return std::find(r.send.begin(), r.send.end(), say_anything) != r.send.end();
}

constexpr int most_asked = 5; ///< questions of one guest's that wait for the person at once
constexpr std::size_t cores_kept = 5;

std::string what_it_is(const Request& r) {
  switch (r.kind) {
  case Request::Kind::Piece: return "the piece '" + r.name + "'";
  case Request::Kind::Weave: return "the weave '" + r.name + "' at '" + r.weave.role + "'";
  case Request::Kind::Reload: return "new code under '" + r.name + "'";
  case Request::Kind::Core: return "a new session core";
  }
  return r.name;
}

std::string build_words(const Request& r) {
  if (r.moved) return std::format("build {}, allowed before, and now at another role; {}", brief(r.build), r.boxed ? "boxed" : "native");
  if (r.rebuild && r.build == r.pinned && r.folder.empty()) return std::format("build {}, allowed before; {}", brief(r.build), r.boxed ? "boxed" : "native");
  if (r.rebuild && r.build == r.pinned) return std::format("build {}, allowed before, and now with the files in {}; boxed", brief(r.build), r.folder);
  if (r.rebuild)
    return std::format("build {}, a rebuild: the build allowed before was {}", brief(r.build),
                       brief(r.pinned));
  return std::format("build {}, new: nothing about it is decided yet{}", brief(r.build), r.kind == Request::Kind::Core ? "" : r.boxed ? "; boxed" : "; native");
}

} // namespace

// ---- the policy ----

bool Session::let_in(const loom::AdmissionRequest& req) {
  // The two questions a person would otherwise be asked, answered by developer mode: an artifact
  // with no decision, and a build that changed since one. A denial still refuses, and nothing is
  // recorded, so the mode turned off asks about each of them.
  const Decision* rule = _store.find(req.name);
  if (rule != nullptr && (!rule->may_run || rule->content_id.empty() || rule->trust_rebuilds ||
                          rule->content_id == req.build.content_id()))
    return false;
  if (!req.build.identified()) return false;
  if (req.kind != loom::AdmissionKind::Reload) _let_in.insert(req.name);
  note("", std::format("{}: let in WITHOUT ASKING by developer mode (build {}, {})", req.name,
                       brief(req.build.content_id()), req.path), false);
  return true;
}

loom::AdmissionPolicy Session::approvals_policy() {
  return [this, inner = _store.policy()](const loom::AdmissionRequest& req) {
    if (req.stage == loom::AdmissionStage::Speak) {
      // Next to nothing, for good; what its decision lets it say is installed behind the load, and
      // can be taken back while it runs (speech.cpp).
      if (_let_in.erase(req.name)) return loom::AdmissionVerdict::admit(loom::host::admitted_baseline(), "developer mode");
      // What it wants it says only now, once it is open in its box; and it has said and heard nothing yet.
      if (_unasked && _unasked->artifact == req.name) {
        const Decision before = *std::exchange(_unasked, std::nullopt);
        const std::string build = req.build.content_id();
        if (const std::string more = wants_more(req.declared, before); !more.empty()) {
          std::string why;
          if (!_store.put(before, &why)) note(req.name, why, true);
          _undecided = Undecided{.artifact = req.name, .build = build, .pinned = before.content_id, .rebuild = true, .boxed = true, .folder = _asking_folder, .wants = more};
          return loom::AdmissionVerdict::refuse("it wants more than the version before, and the person has not said that it may run: " + more);
        }
        if (const Decision* now = _store.find(req.name)) note(req.name, now->note, false);
        had_a_yes(req.name, build);
      }
      return inner(req);
    }
    if (_options.developer && let_in(req)) return loom::AdmissionVerdict::admit(loom::Grant{}, "developer mode");
    const bool asking = !_options.developer;
    if (asking && req.build.identified()) {
      // A build under the person's "rebuilds until" is pinned before the store judges it, so
      // the standing decisions name every build that ran.
      const Decision* rule = _store.find(req.name);
      const std::string& build = req.build.content_id();
      const bool newer = allowed_with_the_first(req);
      if (newer || theirs_and_boxed(req)) {
        Decision a = rule != nullptr ? *rule : Decision{};
        a.artifact = req.name, a.may_run = true, a.trust_rebuilds = false, a.content_id = build;
        a.send = speech_for(a.artifact, true);
        a.note = newer ? std::format("build {}, a newer version of what was allowed, {}, boxed as that was: nobody is asked about that", brief(build), _apps.named(req.name)->next.repo.empty() ? "put in by " + _asking_owner : "from the same account")
                       : std::format("build {}, loaded by {} themselves, and boxed: nobody is asked about that", brief(build), _asking_owner);
        std::string why;
        if (newer) _unasked = *rule; // until it is known what it wants
        if (put_for_build(a, &why)) newer ? void() : note(req.name, a.note, false);
        else note(req.name, "its build could not be recorded: " + why, true);
        if (!_asking_folder.empty()) _folders[req.name] = _asking_folder, write_rebuilds();
        rule = _store.find(req.name);
      }
      // A yes to a day of its builds is about who makes them now, and not about another account at the same address.
      const bool in_other_hands = comes_from_other_hands(req.name);
      const auto allowed = std::find_if(_rebuilds.begin(), _rebuilds.end(), [&](const Rebuilds& r) {
        return !in_other_hands && r.artifact == req.name && r.owner == _asking_owner && r.until > now_seconds() && (!r.boxed || is_boxed(path_of(req.path)));
      });
      const bool changed = rule == nullptr || (rule->may_run && rule->content_id != build);
      if (allowed != _rebuilds.end() && changed) {
        Decision a = rule != nullptr ? *rule : Decision{};
        a.artifact = req.name;
        a.may_run = true;
        a.content_id = build;
        a.send = speech_for(a.artifact, is_boxed(path_of(req.path)));
        a.note = std::format("build {} allowed by the person's \"rebuilds until {}\" for {}",
                             brief(build), allowed->until_text, allowed->owner);
        std::string why;
        if (put_for_build(a, &why)) note("", req.name + ": " + a.note, false);
        else note("", req.name + ": a rebuild under \"rebuilds until\" not recorded: " + why, true);
      }
    }
    loom::AdmissionVerdict v = inner(req);
    if (!v.admitted && asking && req.build.identified()) {
      // Refused for want of a decision, or for a build changed since one: held, and the person
      // asked. A denial is not: the person has answered already.
      const Decision* rule = _store.find(req.name);
      if (rule == nullptr || rule->may_run) {
        for (const loom::host::PendingDecision& p : _store.pending())
          if (p.artifact == req.name && p.content_id == req.build.content_id())
            _undecided = Undecided{req.name, p.content_id, p.pinned, rule != nullptr, is_boxed(path_of(req.path)), _asking_folder};
      }
      _store.clear_pending();
    } else if (v.admitted && asking && is_asked_though_allowed(req.name)) {
      // Its code is allowed already, and is the same: an application that is a text has it from the player of all of them. What it is lies beside that.
      _undecided = Undecided{req.name, req.build.content_id(), req.build.content_id(), true, is_boxed(path_of(req.path)), _asking_folder};
      return loom::AdmissionVerdict::refuse("the person has not said yes to this version, whose code is the one they allowed");
    } else if (v.admitted && asking && !folder_allowed(req.name, _asking_folder, _asking_library)) {
      _undecided = Undecided{req.name, req.build.content_id(), req.build.content_id(), true, true, _asking_folder};
      return loom::AdmissionVerdict::refuse("the person has not said that it may be handed the files in " + _asking_folder);
    } else if (v.admitted && asking && !_asking_role.empty()) {
      // Who stands at a role hears what is said there, so where a weave stands is part of the question. One that comes
      // back from before that was written down stood where it does now.
      const auto [at, first] = _roles.try_emplace(req.name, _bringing_back ? _asking_role : "");
      if (first && _bringing_back) write_rebuilds();
      if (at->second != _asking_role) {
        _undecided = Undecided{.artifact = req.name, .build = req.build.content_id(), .pinned = req.build.content_id(), .rebuild = true, .boxed = is_boxed(path_of(req.path)), .moved = true};
        return loom::AdmissionVerdict::refuse("the person has not said that it may stand at " + _asking_role);
      }
    }
    return v;
  };
}

bool Session::theirs_and_boxed(const loom::AdmissionRequest& req) const {
  if (_asking_library.empty() || !is_person(_asking_owner) || !is_boxed(path_of(req.path)) || is_installed(req.name, _asking_library)) return false;
  const Decision* rule = _store.find(req.name);
  if (rule == nullptr) return !_denied.contains(req.name);
  return rule->may_run && (rule->content_id != req.build.content_id() || !folder_allowed(req.name, _asking_folder, _asking_library));
}

bool Session::comes_from_other_hands(const std::string& name) const {
  const apps::App* a = _apps.named(name);
  if (!a || !a->now || !is_next(name, _asking_library) || a->next.repo.empty() || a->next.n == a->before.n || from_the_same_hands(*a)) return false;
  const auto yes = _agreed.find(name);
  return yes == _agreed.end() || yes->second != a->next.sum; // unless they said yes to this very .zip
}

bool Session::allowed_with_the_first(const loom::AdmissionRequest& req) const {
  const apps::App* a = _apps.named(req.name);
  const Decision* rule = _store.find(req.name);
  if (!a || !a->now || !a->next || !is_next(req.name, _asking_library) || !rule || !rule->may_run) return false;
  const std::string& build = req.build.content_id();
  return is_boxed(path_of(req.path)) && build == a->next.build && build != rule->content_id && goes_with_the_first(*a);
}

bool Session::goes_with_the_first(const apps::App& a) const {
  if (!a.now.boxed || !a.next.boxed) return false;
  if (a.refused(a.next) || _said_no.contains(a.name)) return false; // they said no to it, and may say otherwise now
  if (!is_person(_asking_owner) && (a.next.repo.empty() || a.next.n == a.before.n)) return false; // a file is from whoever hands it in, and going back is the person's to say
  if (_speech.contains(a.name)) return false; // root let that one say more than others may, and who made this one may make other use of it
  if (!from_the_same_hands(a)) return false; // the address alone says nothing of who has it now
  return careful_of(a.name).empty(); // from another place, or nearly somebody else's name
}

bool Session::is_asked_though_allowed(const std::string& name) const {
  const apps::App* a = _apps.named(name);
  if (!a || !a->now || !is_next(name, _asking_library)) return false;
  // What a person hands in themselves, and what they go back to, is by their own hand.
  if (is_person(_asking_owner) && (a->next.repo.empty() || a->next.n == a->before.n)) return false;
  const auto yes = _agreed.find(name);
  return (yes == _agreed.end() || yes->second != a->next.sum) && !goes_with_the_first(*a);
}

std::string Session::wants_more(const loom::CapabilityAsk& ask, const loom::host::AuthorityRule& than) {
  std::vector<std::string> all;
  if (ask.network) all.push_back("use the network");
  if (!ask.filesystem.empty()) all.push_back("have files of yours (" + terminal::harmless(apps::line_of(ask.filesystem, 40)) + ")");
  for (const std::string& role : ask.roles)
    if (!std::ranges::any_of(than.send, [&](const std::string& r) { return r.ends_with("-> role " + role); })) all.push_back("speak to " + terminal::harmless(apps::line_of(role, 60)));
  std::string out;
  for (std::size_t i = 0; i < all.size() && i < 5; ++i) out += (i == 0 ? "" : ", ") + all[i];
  return all.size() > 5 ? out + std::format(", and {} more", all.size() - 5) : out;
}

void Session::had_a_yes(const std::string& artifact, const std::string& build) {
  auto& all = _had_a_yes[artifact];
  if (build.empty() || std::ranges::find(all, build) != all.end()) return;
  all.push_back(build);
  if (constexpr std::size_t most = 20; all.size() > most) all.erase(all.begin());
  write_rebuilds();
}

bool Session::put_for_build(const loom::host::AuthorityRule& next, std::string* why) {
  if (const Decision* had = _store.find(next.artifact); had && had->may_run && had->content_id != next.content_id) _stood[next.artifact] = *had;
  return _store.put(next, why);
}

// ---- requests ----

Request* Session::request_named(const std::string& name) {
  for (Request& r : _requests)
    if (r.name == name) return &r;
  return nullptr;
}

bool Session::drop_request(const std::string& name, Request::Kind kind) {
  const auto same = [&](const Request& r) { return r.name == name && r.kind == kind; };
  return std::erase_if(_requests, same) > 0;
}

bool Session::hold(Request r, std::string* words) {
  if (_undecided) {
    r.build = _undecided->build;
    r.pinned = _undecided->pinned;
    r.rebuild = _undecided->rebuild && !_undecided->pinned.empty();
    r.boxed = _undecided->boxed, r.folder = _undecided->folder, r.moved = _undecided->moved, r.wants = _undecided->wants;
    _undecided.reset();
  }
  if (said_no_to(r.artifact, r.build, r.owner, words)) return false;
  r.at = at_text(now_seconds());
  for (const auto& p : _pieces)
    if (p->name == r.artifact) r.was_boxed = p->boxed;
  for (const auto& w : _weaves)
    if ("weave." + w->name == r.artifact) r.was_boxed = w->boxed;
  if (r.asker.empty()) {
    r.asker = r.kind == Request::Kind::Reload ? "the session, as " + r.owner + "'s file changed"
              : _bringing_back                ? "the session, which brings back what " + r.owner + " had loaded,"
                                              : r.owner;
  }
  auto was = std::find_if(_requests.begin(), _requests.end(),
                          [&](const Request& each) { return each.artifact == r.artifact; });
  const auto asked = [&](const Request& each) { return each.question != 0 && _asker->asking(each.question); };
  if (was != _requests.end() && was->owner != r.owner && asked(*was)) {
    // The person is reading about another's: their answer is about that one and no other.
    return *words = std::format("the person is being asked about {}'s '{}' now; ask again once they "
                                "have answered (`approvals wait {}` says when)", was->owner, r.name, r.name), false;
  }
  if (std::ranges::count_if(_requests, [&](const Request& each) { return each.owner == r.owner && &each != (was == _requests.end() ? nullptr : &*was) && asked(each); }) >= most_asked)
    return *words = std::format("the person has {} questions of {}'s to answer already; ask again after", most_asked, r.owner), false;
  if (was != _requests.end()) {
    // One question an artifact: the latest ask, and the dialog already asking about it goes on. Its answer is about
    // what it says, so when that is not what waits by then, what waits is asked about after it.
    r.id = was->id, r.question = was->question;
    *was = std::move(r);
  } else {
    r.id = _next_request++;
    _requests.push_back(std::move(r));
    was = std::prev(_requests.end());
  }
  if (was->question == 0 || !_asker->asking(was->question)) ask_person(*was);
  const Request& held = *was;
  const char* then = held.kind == Request::Kind::Core     ? "The session hands over to it"
                     : held.kind == Request::Kind::Reload ? "The new code runs"
                                                          : "It loads";
  *words = std::format("'{}' waits for the person's decision about its {}: held as request #{}, "
                       "{}. {} by itself when the "
                       "person allows it; `approvals wait {}` hears the answer",
                       held.name, build_words(held), held.id,
                       _asker->in_the_way().empty() ? "asked of the person in the session's own dialog" : "to be asked of the person, when the dialog can be shown",
                       then, held.name);
  note(held.name, *words, false);
  const bool remembered = held.kind == Request::Kind::Piece || held.kind == Request::Kind::Weave;
  if (remembered && !_bringing_back) remember_pieces();
  return false;
}

std::string Session::bus_words(const Request& r) const {
  const std::vector<std::string> may = speech_for(r.artifact, r.boxed);
  if (std::ranges::find(may, say_anything) != may.end()) return RootPipe::there ? "anything, which `revoke " + r.name + "` as root takes back" : "anything";
  if (may == what_a_window_needs()) return "what its window needs, and no more";
  std::string out;
  for (const std::string& rule : may) out += (out.empty() ? "" : ", ") + rule;
  return out.empty() ? "nothing" : "this and no more: " + out;
}

void Session::ask_person(Request& r) {
  Question q;
  q.id = _next_question++;
  q.key = r.name;
  q.instruction = r.asker + " asks to run " + what_it_is(r) + (r.kind == Request::Kind::Core ? "" : r.boxed ? ", which is BOXED" : r.was_boxed ? ", which is NATIVE now and was boxed" : ", which is NATIVE");
  std::string what;
  switch (r.kind) {
  case Request::Kind::Piece: what = "a piece, with a window of its own"; break;
  case Request::Kind::Weave: what = "a weave with no window, which the pieces ask"; break;
  case Request::Kind::Reload:
    what = "a new build under the running '" + r.name + "'; the old code goes on meanwhile";
    break;
  case Request::Kind::Core:
    what = "a new build of the session itself, in which every piece and weave comes back";
    break;
  }
  const std::string version = version_words(r); // of what is put in from a .zip
  what += version;
  q.content = std::format("What: {}\nBuild: {}\n      ({})\nFile: {}\n{}Whose: {}; asked {}\n\n",
                          what, r.build, build_words(r), terminal::harmless(r.file), r.folder.empty() ? "" : "Its files: all in " + terminal::harmless(r.folder) + "\n",
                          r.owner.empty() ? "nobody's" : r.owner, r.at);
  q.content += r.kind == Request::Kind::Core
                   ? "If allowed, this core runs the session: what it lets run is its to say."
               : r.boxed
                   ? (r.folder.empty() ? std::string("Boxed: it can read no file of yours") : "Boxed: it is handed what is in the folder above, up to 8 MB, and can read no other file of yours") +
                     ", reach no network and start no program. It has its window and what it "
                     "keeps. On the session's bus it may say " + bus_words(r) + "."
                   : std::string(r.was_boxed ? "THE BUILD THAT RUNS NOW IS BOXED, AND THIS ONE IS NOT. " : "") +
                     "If allowed, its code runs inside the session's process, and can do on this machine whatever you "
                     "can. On the session's bus it may say " + bus_words(r) + ".";
  if (!version.empty() && has_another(r.name)) q.deny = "Refuses this version. The one there is stays, and may run as before"; // apps.cpp, said_no
  q.content += r.trusts ? "\nDeny leaves it in its box."
               : !q.deny.empty() ? "\nDeny refuses this version, and the one there is stays."
                   : "\nDeny refuses it, this build and any other, now and after restarts, until you lift it" +
                         std::string(RootPipe::there ? " as root: `root`, then `lift " : ": `lift ") + r.name + "`.";
  if (!r.wants.empty()) q.content += "\nIt says that it wants to " + r.wants + ". A yes lets it run, and gives it none of that.";
  q.later = "Nothing is decided: it is asked again at its next load";
  q.rebuilds = std::format("Allow its rebuilds until {}\nAny {}build of '{}' that {} loads, for 24 "
                           "hours; it is asked again after",
                           at_text(now_seconds() + day, "%Y-%m-%d %H:%M"), r.boxed ? "BOXED " : "", r.name, r.owner);
  if (r.trusts) {
    q.rebuilds.clear(); // it is for this one, and for no other
    q.allow = "Yes, I trust who made it\nThis version alone runs without its box from now on";
    q.deny = "It goes on in its box, and nothing is held against it";
  }
  q.notify = r.asker + " asks to run '" + r.name + "'. Choose in the dialog.";
  if ((q.first = first_look(r))) q.notify = q.first.bold + " WeaverOS asks you in a window.";
  r.question = q.id;
  _asked[q.id] = shown(r);
  _asker->ask(std::move(q));
}

bool Session::runs_core(const fs::path& core) const { return !_core_build.empty() && loom::file_content_id_or_empty(utf8(core)) == _core_build; }

bool Session::may_hand_over(const fs::path& core, const std::string& asker, fs::path* kept, std::string* words) {
  const std::string build = loom::file_content_id_or_empty(utf8(core));
  if (build.empty())
    return *words = "the core at " + utf8(core) + " could not be read to say which build it is",
           false;
  if (_options.developer) return keep_core(core, build, kept, words);
  const Decision* rule = _store.find(core_artifact);
  if (rule != nullptr && !rule->may_run)
    return *words = "a new session core is denied by the person's standing decision", false;
  if (rule != nullptr && rule->content_id == build) return keep_core(core, build, kept, words);
  const auto allowed = std::find_if(_rebuilds.begin(), _rebuilds.end(), [&](const Rebuilds& r) {
    return r.artifact == core_artifact && r.owner == asker && r.until > now_seconds();
  });
  if (allowed != _rebuilds.end()) {
    Decision a = rule != nullptr ? *rule : Decision{};
    a.artifact = core_artifact;
    a.may_run = true;
    a.content_id = build;
    a.note = std::format("build {} allowed by the person's \"rebuilds until {}\" for {}",
                         brief(build), allowed->until_text, asker);
    std::string why;
    if (!_store.put(a, &why))
      return *words = "the core's build could not be recorded: " + why, false;
    note("", "core: " + a.note, false);
    return keep_core(core, build, kept, words);
  }
  Request held;
  held.kind = Request::Kind::Core;
  held.name = "core";
  held.artifact = core_artifact;
  held.owner = held.asker = asker;
  held.file = utf8(core);
  held.build = build;
  held.pinned = rule != nullptr ? rule->content_id : std::string();
  held.rebuild = rule != nullptr && !held.pinned.empty();
  _undecided.reset();
  return hold(std::move(held), words);
}

bool Session::keep_core(const fs::path& core, const std::string& build, fs::path* kept, std::string* words) {
  // The launcher is given these bytes and no others: whatever becomes of the file at `core`, the core
  // that runs is the one that was allowed.
  const fs::path folder = _options.home / "cores";
  std::error_code bad;
  fs::create_directories(folder, bad);
  *kept = folder / ("core-" + build + library_end);
  if (loom::file_content_id_or_empty(utf8(*kept)) != build) {
    fs::copy_file(core, *kept, fs::copy_options::overwrite_existing, bad);
    if (bad || loom::file_content_id_or_empty(utf8(*kept)) != build) {
      const std::string why = bad ? bad.message() : "it was changed as it was read";
      fs::remove(*kept, bad);
      return *words = "the core at " + utf8(core) + " could not be kept: " + why, false;
    }
  }
  fs::last_write_time(*kept, fs::file_time_type::clock::now(), bad); // the newest, for the count below
  std::vector<fs::directory_entry> all;
  for (const auto& e : fs::directory_iterator(folder, bad))
    if (utf8(e.path().filename()).starts_with("core-")) all.push_back(e);
  std::ranges::sort(all, std::greater{}, [&](const auto& e) { return e.last_write_time(bad); });
  const char* running = std::getenv("LIVING_SESSION_CORE"); // it takes over again if the new one cannot
  for (std::size_t i = cores_kept; i < all.size(); ++i)
    if (running == nullptr || path_of(running) != all[i].path()) fs::remove(all[i].path(), bad);
  return true;
}

// ---- the person's answers ----

void Session::approvals_turn() {
  for (const std::string& remark : _asker->remarks()) note("", remark, true);
  if (const std::string why = _asker->in_the_way(); why != _in_the_way) {
    _in_the_way = why;
    note("", why.empty() ? "the person's dialog is shown now" : "the person's dialog cannot be shown: " + why + ". What waits goes on waiting, and it is tried again", !why.empty());
  }
  if (std::string words; _asker->seen() && !_presses) take_presses(true, "whoever sits at this machine, in the dialog itself,", &words);
  for (const Answer& a : _asker->answers()) {
    // Whose hand it was goes with it: into the log, and into what is written down of the decision.
    const std::string hand = a.by_program ? "by a program's press in the session's dialog" : "by the person in the session's dialog";
    if (a.by_program) {
      const std::string about = _liftings.contains(a.id) ? "lifting what was decided about '" + _liftings[a.id].name + "'" : _seed && a.id == _seed->question ? "everything running" : _asked.contains(a.id) ? "'" + _asked[a.id].name + "'" : "what is over";
      const char* said = a.choice == Choice::AllowBuild ? "yes" : a.choice == Choice::AllowRebuilds ? "yes, and to its rebuilds" : a.choice == Choice::Deny ? "no" : a.choice == Choice::No ? "no, for now" : "not now";
      note("", "a program's press answered the dialog's question about " + about + ": " + said + ". No keyboard or mouse of this machine did" +
                   (_presses ? "; such presses are taken since " + _presses->at + ", as " + _presses->by + " had seen the warning" : std::string()), false);
    }
    const bool allowing = a.choice == Choice::AllowBuild || a.choice == Choice::AllowRebuilds;
    if (_liftings.contains(a.id)) {
      lift_answered(a.id, a.choice == Choice::AllowBuild);
      continue;
    }
    if (_seed && a.id == _seed->question) {
      const Seed seed = *std::exchange(_seed, std::nullopt);
      if (!allowing) {
        const std::string words =
            "the person said not now to allowing everything running; nothing is recorded";
        note("", words, false);
        tell(_desk_id, Answered{"seed", false, words});
        continue;
      }
      std::string names, trouble;
      std::size_t count = 0;
      const auto allow = [&](const std::string& artifact, const std::string& name,
                             const std::string& build, bool boxed, const std::string& folder, const std::string& role) {
        Decision rule;
        if (const Decision* had = _store.find(artifact)) rule = *had;
        if (_denied.contains(artifact) || (!rule.artifact.empty() && !rule.may_run)) return void(trouble += " " + name + ": it was denied since you were asked;");
        rule.artifact = artifact;
        rule.may_run = true;
        rule.trust_rebuilds = false;
        rule.content_id = build;
        rule.send = speech_for(artifact, boxed);
        rule.note = std::format("allowed {} with everything running at {}, at {}'s ask", hand, at_text(now_seconds()), seed.asker);
        std::string why;
        if (rule.content_id.empty()) {
          trouble += " " + name + ": its build could not be read;";
        } else if (!_store.put(rule, &why)) {
          trouble += " " + name + ": " + why + ";";
        } else {
          if (!folder.empty()) _folders[artifact] = folder;
          if (!role.empty()) _roles[artifact] = role;
          names += (names.empty() ? "" : ", ") + name + " " + brief(rule.content_id);
          ++count;
        }
      };
      for (const Seed::Row& row : seed.rows) allow(row.artifact, row.name, row.build, row.boxed, row.folder, row.role); // what they were shown
      write_rebuilds();
      std::string words = std::format(
          "the person allowed everything running: {} decision(s) recorded ({})", count, names);
      if (!trouble.empty()) words += "; not recorded:" + trouble;
      note("", words, !trouble.empty());
      tell(_desk_id, Answered{"seed", trouble.empty(), words});
      continue;
    }

    const auto it = std::find_if(_requests.begin(), _requests.end(),
                                 [&](const Request& r) { return r.question == a.id; });
    const Asked about = _asked.contains(a.id) ? _asked[a.id] : Asked{};
    _asked.erase(a.id);
    if (it == _requests.end()) {
      // Taken back while it was asked: nothing waits on it now. A denial is the person's word all the same.
      if (a.choice != Choice::Deny || about.artifact.empty()) continue;
      Decision rule;
      if (const Decision* had = _store.find(about.artifact)) rule = *had;
      rule.artifact = about.artifact, rule.content_id = about.build;
      rule.may_run = false, rule.trust_rebuilds = false;
      rule.note = std::format("denied {} at {}", hand, at_text(now_seconds()));
      std::string why;
      const bool put = _store.put(rule, &why);
      _denied[rule.artifact] = at_text(now_seconds()), end_rebuilds(rule.artifact);
      (void)write_decisions(&why);
      note(about.name, put ? "the person denied '" + about.name + "', which nobody waits for any more: it is refused, now and after restarts"
                           : "the answer about '" + about.name + "' could not be recorded: " + why, !put);
      continue;
    }
    if (it->trusts && !allowing) {
      stays_in_its_box(*it, hand);
      continue;
    }
    if (a.choice == Choice::NotNow) {
      it->question = 0;
      const std::string words = "the person put '" + it->name +
                                "' off: nothing is decided, and it is asked again at its next load";
      note(it->name, words, false);
      tell(_desk_id, Answered{it->name, false, words});
      continue;
    }
    if (a.choice == Choice::No) {
      said_not_now(*it, hand);
      continue;
    }
    if (a.choice == Choice::Deny && said_no(*it)) continue;
    std::string words;
    (void)decide(*it, a.choice, hand + " at " + at_text(now_seconds()), about, &words);
  }
}

bool Session::decide(Request r, Choice choice, const std::string& how, Asked shown, std::string* words) {
  const auto waiting = [&] { return std::ranges::find_if(_requests, [&](const Request& each) { return each.id == r.id; }); };
  _asked.erase(r.question);
  Decision rule;
  const Decision* had = _store.find(r.artifact);
  if (had != nullptr) rule = *had;
  rule.artifact = r.artifact;
  rule.content_id = shown.build;
  rule.may_run = choice != Choice::Deny;
  rule.trust_rebuilds = false;
  // One allowed for the first time may say anything, or what root said it may. Another build of it says what
  // the one before was let say: no more, though its code is new.
  if (rule.may_run && r.kind != Request::Kind::Core) rule.send = speech_for(r.artifact, shown.boxed);
  const char* chose = choice == Choice::Deny ? "denied" : choice == Choice::AllowBuild ? "allowed this build" : "allowed its rebuilds for a day";
  rule.note = std::format("{} {}, asked by {}", chose, how, r.asker);
  std::string why;
  if (!put_for_build(rule, &why)) {
    if (const auto it = waiting(); it != _requests.end()) it->question = 0;
    *words = "the answer about '" + r.name + "' could not be recorded: " + why;
    note(r.name, *words, true);
    tell(_desk_id, Answered{r.name, false, *words});
    return false;
  }
  // Kept beside the home too: no older copy of it takes a denial back.
  if (choice == Choice::Deny) _denied[r.artifact] = at_text(now_seconds()), end_rebuilds(r.artifact);
  if (choice == Choice::Deny || _denied.erase(r.artifact) > 0) (void)write_decisions(&why);
  if (rule.may_run && !shown.folder.empty()) _folders[r.artifact] = shown.folder, write_rebuilds();
  if (rule.may_run && !shown.role.empty()) _roles[r.artifact] = shown.role, write_rebuilds();
  if (_said_no.erase(r.artifact)) write_rebuilds(); // and this is their word on it now
  if (rule.may_run && r.kind != Request::Kind::Core) had_a_yes(r.artifact, rule.content_id);
  if (const apps::App* a = rule.may_run ? _apps.named(r.artifact) : nullptr; a && a->next && a->next.build == rule.content_id) _agreed[r.artifact] = a->next.sum;
  if (apps::App* a = rule.may_run ? _apps.named(r.artifact) : nullptr; a && !a->denied.empty() && (a->denied == rule.content_id || a->refused(a->next))) {
    a->denied.clear(); // they had said no to this version before, and this is their word on it now
    if (!_apps.write(*a, &why)) note(r.name, why, true);
  }
  if (choice == Choice::AllowRebuilds) {
    std::erase_if(_rebuilds, [&](const Rebuilds& b) { return b.artifact == r.artifact && b.owner == r.owner; });
    const std::int64_t until = now_seconds() + day;
    _rebuilds.push_back({r.artifact, r.owner, at_text(until, "%Y-%m-%d %H:%M"), rule.note, until, shown.boxed});
    write_rebuilds();
  }
  if (const auto it = waiting(); it != _requests.end()) _requests.erase(it);
  const bool remembered = r.kind == Request::Kind::Piece || r.kind == Request::Kind::Weave;
  bool ok = false;
  if (choice == Choice::Deny) {
    *words = "the person denied '" + r.name + "': it is refused, now and after restarts";
    if (remembered) remember_pieces();
  } else {
    switch (r.kind) {
    case Request::Kind::Piece: ok = load(r.load, r.owner, nullptr, words); break;
    case Request::Kind::Weave: ok = load_weave(r.weave, r.owner, words); break;
    case Request::Kind::Reload: {
      const Trusting now(&_trusting, r.trusts);
      ok = reload(r.name, r.reload_path, nullptr, words, r.owner);
      break;
    }
    case Request::Kind::Core: {
      fs::path kept;
      ok = may_hand_over(path_of(r.file), r.asker, &kept, words);
      if (ok) hand_over_to(kept), *words = "after this turn the new core takes the session over, and every piece and weave comes back in it with what it kept";
      break;
    }
    }
    // Refused for another reason than the person's: it waits no more, and is not remembered.
    if (!ok && !request_named(r.name) && remembered) remember_pieces();
    *words = std::format("the person {} (build {}): {}", chose, brief(shown.build), *words);
  }
  note(r.name, *words, false);
  tell(_desk_id, Answered{r.name, ok, *words});
  return ok || choice == Choice::Deny;
}

bool Session::ask_seed(const std::string& asker, std::string* words) {
  if (_seed) return *words = "the person is being asked about everything running already", true;
  std::string list;
  std::vector<Seed::Row> rows;
  const auto add = [&](const char* kind, const std::string& artifact, const std::string& name, const std::string& owner,
                       const fs::path& running, bool boxed, const std::string& folder, const std::string& role) {
    rows.push_back({artifact, name, loom::file_content_id_or_empty(utf8(running)), boxed, folder, role});
    list += std::format("  the {} '{}'{}, {}'s, build {}, {}{}\n", kind, name, role.empty() ? "" : " at '" + role + "'", owner, brief(rows.back().build), boxed ? "boxed" : "native", folder.empty() ? "" : ", handed the files in " + folder);
  };
  for (const auto& p : _pieces)
    if (p->id.valid()) add("piece", p->name, p->name, p->owner, p->running, p->boxed, p->boxed ? real_folder(p->assets_folder) : "", "");
  for (const auto& w : _weaves)
    if (w->id.valid()) add("weave", "weave." + w->name, w->name, w->owner, w->running, w->boxed, "", w->role);
  const std::size_t count = rows.size();
  if (count == 0) return *words = "nothing runs now, so there is nothing to allow", false;
  Question q;
  q.id = _next_question++;
  q.key = "seed";
  q.seed = true;
  q.instruction = std::format("{} asks you to allow everything running now ({} pieces and weaves)",
                              asker, count);
  q.content = list + std::format("\nIf allowed, each build is recorded in loom-authority.json as "
                                 "allowed, as it runs now. A native one may say anything on the session's "
                                 "bus, and a boxed one what its window needs, but for what root made of it; a later rebuild of any of them asks "
                                 "you again. Asked {}.",
                                 at_text(now_seconds()));
  q.notify = asker + " asks you to allow everything running now. Choose in the dialog.";
  _seed = Seed{q.id, asker, std::move(rows)};
  _asker->ask(std::move(q));
  note("", std::format("asked the person, at {}'s ask, to allow everything running now ({})", asker,
                       count),
       false);
  *words = std::format("the person is asked to allow everything running now ({}); answered when "
                       "they answer",
                       count);
  return true;
}

bool Session::awaiting(const std::string& name) const {
  if (name == "seed") return _seed.has_value();
  for (const Request& r : _requests)
    if (r.name == name && r.question != 0) return true;
  return false;
}

std::string Session::decision_of(const std::string& name) const {
  for (const Request& r : _requests)
    if (r.name == name)
      return std::format("'{}' waits for the person (request #{}); the person put it off, and it "
                         "is asked again at its next load",
                         name, r.id);
  if (name == "seed") return "the person is not being asked about everything running";
  const std::string core = name == "core" ? core_artifact : "";
  for (const std::string& artifact : {name, "weave." + name, core}) {
    const Decision* rule = artifact.empty() ? nullptr : _store.find(artifact);
    if (rule == nullptr) continue;
    if (!rule->may_run) return "'" + name + "' is denied by the person's standing decision";
    std::string words = "'" + name + "' is allowed, build " + brief(rule->content_id);
    for (const Rebuilds& b : _rebuilds)
      if (b.artifact == artifact && b.until > now_seconds())
        words += ", and its rebuilds by " + b.owner + " until " + b.until_text;
    return words;
  }
  return "nothing is decided about '" + name + "', and nothing about it waits";
}

std::string Session::approvals_list() const {
  std::string out = _options.developer
                        ? "developer mode is on: nothing asks the person; what has no decision is "
                          "let in and noted\n"
                        : "developer mode is off: what has no decision waits for the person's "
                          "dialog\n";
  if (_presses) out += "the dialog takes what programs press in it, since " + _presses->at + ", as " + _presses->by + " had seen the warning\n";
  out += "waiting for the person:\n";
  if (_requests.empty() && !_seed) out += "  nothing\n";
  // The dialog has one question at a time. The terminal counts both kinds, by these words.
  const auto how = [&](int question) -> std::string {
    if (question == 0) return "put off: asked again at its next load";
    const int before = _asker->before(question);
    if (before != 0) return std::format("to be asked, after {} other{}", before, before == 1 ? "" : "s");
    const std::string why = _asker->in_the_way();
    return why.empty() ? "being asked" : "NOT SEEN BY ANYBODY YET: " + why;
  };
  if (_seed)
    out += std::format("  everything running ({}), at {}'s ask; {}\n", _seed->rows.size(),
                       _seed->asker, how(_seed->question));
  for (const Request& r : _requests) {
    out += std::format("  #{} {}: {}; {}'s; asked by {} at {}; {}\n", r.id, what_it_is(r),
                       build_words(r), r.owner, r.asker, r.at, how(r.question));
  }
  out += "decisions, in " + _store.path() + ":\n";
  const auto rules = _store.rules();
  if (rules.empty()) out += "  none\n";
  for (const Decision& r : rules) {
    const std::string what = !r.may_run          ? "denied"
                             : r.trust_rebuilds ? "allowed, any build"
                                                : "allowed, build " + brief(r.content_id);
    out += std::format("  {}: {}{}{}\n", r.artifact, what,
                       says_anything(r) ? ", may say anything" : "",
                       r.note.empty() ? "" : " (" + r.note + ")");
  }
  out += "rebuilds allowed, in " + utf8(_options.home / "approvals.json") + ":\n";
  bool any = false;
  for (const Rebuilds& b : _rebuilds) {
    if (b.until <= now_seconds()) continue;
    any = true;
    out += std::format("  {}, any build {} loads, until {}\n", b.artifact, b.owner, b.until_text);
  }
  if (!any) out += "  none\n";
  if (!_said_no.empty()) {
    out += "no, for now, and asked again when a person asks for it:";
    for (const auto& [artifact, build] : _said_no) out += " " + (artifact == core_artifact ? "the core, build " + brief(build) : artifact);
    out += "\n";
  }
  return out;
}

// ---- "rebuilds until", kept beside the standing decisions ----

void Session::read_rebuilds() {
  _rebuilds.clear(), _folders.clear(), _roles.clear(), _said_no.clear(), _had_a_yes.clear();
  std::ifstream in(_options.home / "approvals.json", std::ios::binary);
  if (!in) return;
  const std::string bytes((std::istreambuf_iterator<char>(in)), {});
  const auto all = zen::Kept::from_text(bytes);
  const zen::Kept* rows = all ? all->find("rebuilds") : nullptr;
  if (!rows || !rows->list())
    return note("", "approvals.json is not a list of rebuilds; none is taken", true);
  for (const auto& [key, into] : {std::pair{"folders", &_folders}, {"roles", &_roles}, {"said_no", &_said_no}})
    if (const zen::Kept* all_of = all->find(key); all_of && all_of->map())
      for (const auto& [artifact, where] : *all_of->map())
        if (where.as_text()) (*into)[artifact] = *where.as_text();
  if (const zen::Kept* had = all->find("had_a_yes"); had && had->map())
    for (const auto& [artifact, builds] : *had->map())
      for (const zen::Kept& each : builds.list() ? *builds.list() : zen::Kept::List{})
        if (each.as_text()) _had_a_yes[artifact].push_back(*each.as_text());
  for (const zen::Kept& row : *rows->list()) {
    const auto text = [&](const char* key) {
      const zen::Kept* k = row.find(key);
      return k && k->as_text() ? *k->as_text() : std::string{};
    };
    Rebuilds b{text("artifact"), text("owner"), text("until_text"), text("note"), 0, text("boxed") == "yes"};
    try {
      b.until = std::stoll(text("until"));
    } catch (const std::exception&) {
      continue;
    }
    if (!b.artifact.empty() && b.until > now_seconds()) _rebuilds.push_back(std::move(b));
  }
}

void Session::end_rebuilds(const std::string& artifact) {
  const bool had = _had_a_yes.erase(artifact) > 0;
  if (std::erase_if(_rebuilds, [&](const Rebuilds& b) { return b.artifact == artifact; }) > 0 || had) write_rebuilds();
}

bool Session::write_rebuilds() {
  std::erase_if(_rebuilds, [](const Rebuilds& b) { return b.until <= now_seconds(); });
  zen::Kept::List rows;
  for (const Rebuilds& b : _rebuilds) {
    zen::Kept row(zen::Kept::Map{});
    row["artifact"] = b.artifact;
    row["owner"] = b.owner;
    row["until"] = std::to_string(b.until);
    row["until_text"] = b.until_text;
    row["note"] = b.note;
    if (b.boxed) row["boxed"] = "yes";
    rows.push_back(std::move(row));
  }
  zen::Kept all(zen::Kept::Map{});
  all["rebuilds"] = zen::Kept(std::move(rows));
  for (const auto& [key, of] : {std::pair{"folders", &_folders}, {"roles", &_roles}, {"said_no", &_said_no}}) {
    zen::Kept each(zen::Kept::Map{});
    for (const auto& [artifact, where] : *of)
      if (!where.empty()) each[artifact] = where;
    all[key] = std::move(each);
  }
  zen::Kept had(zen::Kept::Map{});
  for (const auto& [artifact, builds] : _had_a_yes) {
    zen::Kept each(zen::Kept::List{});
    for (const std::string& build : builds) each.push(build);
    had[artifact] = std::move(each);
  }
  all["had_a_yes"] = std::move(had);
  const bool ok = write_file(_options.home / "approvals.json", all.to_text());
  if (!ok) note("", "approvals.json could not be written: what was said about rebuilds and folders holds until the session ends, and is asked again after", true);
  return ok;
}

// ---- the desk's part: asks and waits, never a decision ----

void Desk::does(const msg::LookApprovals&, loom::Mail& mail) {
  (void)mail.answer(loom::Result{_s->approvals_list()});
}

void Desk::does(const msg::AskSeed& m, loom::Mail& mail) {
  std::string words;
  const std::string by = _s->who(mail.sender());
  if (!_s->ask_seed(by, &words)) return (void)mail.answer(loom::Refused{words});
  if (!m.why.empty()) _s->note("", by + " asked for the seed: " + m.why, false);
  _awaiting.emplace_back("seed", mail.defer_answer()); // answered when the person answers
}

void Desk::does(const msg::AwaitApproval& m, loom::Mail& mail) {
  if (!_s->awaiting(m.name)) return (void)mail.answer(loom::Result{_s->decision_of(m.name)});
  _awaiting.emplace_back(m.name, mail.defer_answer());
}

void Desk::does(const Answered& m, loom::Mail& mail) {
  // The session's own word, after the person's answer was recorded. From anyone else it is not
  // heard: it would decide nothing, but it could tell a waiting guest something untrue.
  if (mail.sender() != _s->conductor_id()) {
    _s->note("", "refused word of an answer about '" + m.name + "' from " +
                     _s->who(mail.sender()) + ": only the person answers, in the session's dialog",
             true);
    (void)mail.answer(loom::Refused{"only the person answers, in the session's own dialog"});
    return;
  }
  for (auto it = _awaiting.begin(); it != _awaiting.end();) {
    if (it->first != m.name) {
      ++it;
      continue;
    }
    if (m.ok) (void)loom::answer_deferred(it->second, mail, loom::Result{m.words});
    else (void)loom::answer_deferred(it->second, mail, loom::Refused{m.words});
    it = _awaiting.erase(it);
  }
}

} // namespace living
