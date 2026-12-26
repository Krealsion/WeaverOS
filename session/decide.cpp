// What a person decides as root (root.cpp), done: what may run, what each may say, and what was held or
// denied. `root_would` says it before, in the words the row under the line shows; `root_does` does just
// that, once. What is taken back is written beside the home too (holds.cpp), so that an older copy of it
// gives nothing back.

#include "root.hpp"
#include "session.hpp"
#include "small.hpp"

#include <zen/content_id.hpp>

#include <algorithm>
#include <format>

namespace living {

namespace {
using What = RootLine::What;
using Decision = loom::host::AuthorityRule;

std::string listed(const std::vector<std::string>& rules) {
  std::string out;
  for (const std::string& r : rules) out += (out.empty() ? "`" : ", `") + r + "`";
  return out.empty() ? "nothing" : out;
}
} // namespace

std::string Session::where() const { return utf8(_options.home); }

log::Book& Session::root_log() {
  if (!_root_log) {
    std::error_code bad;
    fs::create_directories(_options.home / "private", bad);
    _root_log = std::make_unique<log::Book>(_options.home / "private" / "root.log");
  }
  return *_root_log;
}

loom::WeaveId Session::named(const std::string& name) const {
  for (const auto& p : _pieces)
    if (same_name(p->name, name)) return p->id;
  for (const auto& w : _weaves)
    if (same_name(w->name, name) || w->role == name) return w->id;
  if (_door)
    for (const loom::Connection& c : _door->connections())
      if (c.state == loom::ConnectionState::Admitted && same_name(c.established_name, name)) return c.session;
  return _bus.role_holder(name);
}

std::string Session::who_at(loom::WeaveId id) const {
  const std::string name = who(id);
  if (name != "the session") return name;
  const std::vector<std::string> roles = _bus.roles_of(id);
  return roles.empty() ? "a part of the session" : roles.front();
}

std::string Session::artifact_named(const std::string& name) const {
  if (name == "core") return core_artifact;
  for (const Request& r : _requests)
    if (r.name == name) return r.artifact;
  for (const auto& p : _pieces)
    if (p->name == name) return name;
  for (const auto& w : _weaves)
    if (w->name == name) return "weave." + name;
  for (const std::string& a : {name, "weave." + name})
    if (_store.find(a) || _denied.contains(a)) return a;
  return {};
}

std::vector<std::string> Session::what_a_window_needs() {
  // What a window is made of. Not how it stands among the others (WindowWays): one with no frame, on top of
  // everything, could look like something else.
  std::vector<std::string> out;
  const auto may = [&]<class... M>(const char* role) { (out.push_back(std::format("{} v{} -> role {}", M::zen_name, M::zen_version, role)), ...); };
  using namespace zen::msg;
  may.operator()<Picture, WindowWish, Copy>(zen::role::screen);
  may.operator()<PlaySound, StopSound>(zen::role::sound);
  may.operator()<Save, DropSave, Remember>(zen::role::shelf);
  may.operator()<Note, Quit>(zen::role::conductor);
  return out;
}

bool Session::runs_boxed(const std::string& artifact) const {
  return std::ranges::any_of(_pieces, [&](const auto& p) { return p->name == artifact && p->boxed; }) || std::ranges::any_of(_weaves, [&](const auto& w) { return "weave." + w->name == artifact && w->boxed; });
}

std::vector<std::string> Session::first_speech(const std::string& artifact, bool boxed) const {
  if (const auto at = _speech.find(artifact); at != _speech.end()) return at->second;
  if (!boxed) return {"any shape -> any target"};
  return artifact.starts_with("weave.") ? std::vector<std::string>{} : what_a_window_needs();
}

std::vector<std::string> Session::speech_for(const std::string& artifact, bool boxed) const {
  const Decision* had = _store.find(artifact);
  if (had == nullptr) return first_speech(artifact, boxed);
  // Anything at all is what a native one is given, as it could do as much anyway. A boxed one in its place could not,
  // so it does not come by that with the name.
  if (boxed && !_speech.contains(artifact) && std::ranges::find(had->send, "any shape -> any target") != had->send.end()) return first_speech(artifact, boxed);
  return had->send;
}

bool Session::root_would(What what, const std::string& name, const std::string& rule, std::string* does, std::string* right) const {
  const auto no = [&](std::string why, std::string instead = {}) { return *does = std::move(why), *right = std::move(instead), false; };
  const auto held = std::ranges::find_if(_held_back, [&](const HeldBack& h) { return same_name(h.name, name); });
  const std::string artifact = artifact_named(name);
  const Decision* now = artifact.empty() ? nullptr : _store.find(artifact);
  const bool denied = !artifact.empty() && (_denied.contains(artifact) || (now && !now->may_run));
  const bool runs = std::ranges::any_of(_pieces, [&](const auto& p) { return p->name == artifact; }) || std::ranges::any_of(_weaves, [&](const auto& w) { return "weave." + w->name == artifact; });

  if (what == What::Lift) {
    if (held != _held_back.end())
      return *does = std::format("lifts the hold on {}, held by {} since {}: {} may come in again, be woken, and do what it could before", held->name == "all" ? "every agent" : "'" + held->name + "'", held->by, held->at, held->name == "all" ? "whoever is not held by name" : "it"), true;
    if (denied) return *does = "takes back your denial of '" + name + "': its next load asks you, as anything new does; nothing is allowed by this", true;
    return no("'" + name + "' is neither held nor denied");
  }
  if (artifact.empty()) return no("nothing here is called '" + name + "', and nothing about it is decided");
  switch (what) {
  case What::Allow: {
    if (denied) return no("'" + name + "' is denied", "lift " + name);
    const auto r = std::ranges::find_if(_requests, [&](const Request& each) { return each.name == name; });
    if (r == _requests.end()) return no("nothing about '" + name + "' waits for you: " + decision_of(name));
    return *does = std::format("{}lets '{}'{} run, {}'s, from {}: build {} and no other{}; it {} now, and may say {}", r->kind == Request::Kind::Core ? "" : r->boxed ? "BOXED: " : r->was_boxed ? "NATIVE, and it was boxed until now: " : "NATIVE: ", name, r->kind == Request::Kind::Weave ? " at " + r->weave.role : "", r->owner, r->file, r->build,
                               r->folder.empty() ? "" : ", handed the files in " + r->folder,
                               r->kind == Request::Kind::Core ? "takes the session over" : r->kind == Request::Kind::Reload ? "takes the place of the code that runs" : "is loaded",
                               r->kind == Request::Kind::Core ? "anything" : listed(speech_for(artifact, r->boxed))), true;
  }
  case What::Deny:
    if (denied) return no("'" + name + "' is denied already");
    return *does = std::format("denies '{}': no build of it may run, now and after restarts, until you lift it{}", name,
                               artifact == core_artifact ? "; the core that runs goes on until the session ends"
                               : runs                    ? "; it runs now, and is taken out, what it keeps put down first"
                               : request_waits(name)     ? "; what waits for you is refused"
                                                         : ""), true;
  case What::MaySay:
  case What::MayNotSay: {
    if (artifact == core_artifact) return no("the core is the session itself: what it says is not asked of the bus");
    if (denied) return no("'" + name + "' is denied, and says nothing", "lift " + name);
    if (!now && !runs) return no("'" + name + "' is not decided about yet", "allow " + name);
    // One let in by developer mode has no decision yet: this makes it one, for the build that runs.
    const std::vector<std::string> has = speech_for(artifact, runs_boxed(artifact));
    const bool any = std::ranges::find(has, "any shape -> any target") != has.end();
    const std::string now_and_later = runs ? ", from now on and at each load; it goes on running" : ", from its next load on";
    if (what == What::MayNotSay && rule.empty()) {
      if (has.empty()) return no("'" + name + "' may say nothing already");
      return *does = "'" + name + "' may say NOTHING on the bus any more" + now_and_later + ". It could say " + listed(has), true;
    }
    if (what == What::MayNotSay) {
      if (std::ranges::find(has, rule) == has.end()) return no("'" + name + "' has no rule `" + rule + "`: it may say " + listed(has), "revoke " + name);
      std::vector<std::string> left = has;
      std::erase(left, rule);
      return *does = "'" + name + "' may not say `" + rule + "` any more" + now_and_later + ". It may still say " + listed(left), true;
    }
    loom::LiveAuthority reads;
    std::string bad;
    if (!loom::host::apply_rule(rule, &reads, &bad)) return no(bad, "allow " + name + " <Shape> v1 -> role <role>");
    if (rule.starts_with("observe ")) return no("a rule here is about what is said, and not what is seen");
    if (std::ranges::find(has, rule) != has.end()) return no("'" + name + "' may say that already");
    if (any) return no("'" + name + "' may say anything already, so this would change nothing", "revoke " + name);
    return *does = "'" + name + "' may say `" + rule + "` too" + now_and_later + ". It may say " + listed(has) + " now", true;
  }
  default: return no("that is not root's to decide");
  }
}

bool Session::request_waits(const std::string& name) const {
  return std::ranges::any_of(_requests, [&](const Request& r) { return r.name == name; });
}

bool Session::root_does(What what, const std::string& name, const std::string& rule, const std::string& by, std::string* words) {
  const std::string as = std::format("by {} {} at {}", by, RootPipe::there ? "as root" : "in the session's dialog", local_time());
  const std::string artifact = artifact_named(name);
  switch (what) {
  case What::Allow: {
    Request* r = request_named(name);
    if (!r) return *words = "nothing about '" + name + "' waits any more", false;
    if (r->question) _asker->drop(r->question); // the dialog that asks the same is closed, unanswered
    return decide(*r, Choice::AllowBuild, as, shown(*r), words);
  }
  case What::Deny: {
    if (Request* r = request_named(name)) {
      if (r->question) _asker->drop(r->question);
      std::string ignored;
      (void)decide(*r, Choice::Deny, as, shown(*r), &ignored);
    } else {
      Decision d;
      if (const Decision* had = _store.find(artifact)) d = *had;
      d.artifact = artifact, d.may_run = false, d.trust_rebuilds = false, d.note = "denied " + as;
      if (!_store.put(d, words)) return *words = "the denial could not be recorded: " + *words, false;
      _denied[artifact] = local_time();
      if (!write_decisions(words)) return false;
    }
    end_rebuilds(artifact);
    std::string gone;
    if (piece_named(name)) (void)unload(name, &gone);
    else if (weave_named(name)) (void)unload_weave(name, &gone);
    *words = "'" + name + "' is denied" + (gone.empty() ? "" : "; " + gone);
    note("", *words + ", " + as, false);
    return true;
  }
  case What::Lift: {
    if (const auto held = std::ranges::find_if(_held_back, [&](const HeldBack& h) { return same_name(h.name, name); }); held != _held_back.end()) {
      const HeldBack was = *held;
      _held_back.erase(held);
      if (!write_decisions(words)) return _held_back.push_back(was), false;
      *words = was.name == "all" ? "every agent may come in again, but for those held by name" : "'" + was.name + "' may come in again";
    } else {
      const std::string at = _denied.contains(artifact) ? _denied[artifact] : "";
      _denied.erase(artifact);
      if (!write_decisions(words) || (_store.find(artifact) && !_store.forget(artifact, words))) return _denied[artifact] = at, false;
      *words = "the denial of '" + name + "' is taken back: its next load asks you";
    }
    note("", *words + ", " + as, false);
    return true;
  }
  case What::MaySay:
  case What::MayNotSay: {
    Decision d;
    if (const Decision* had = _store.find(artifact)) d = *had, d.send = speech_for(artifact, runs_boxed(artifact)); // as the row said
    else {
      fs::path running;
      for (const auto& p : _pieces)
        if (p->name == artifact) running = p->running;
      for (const auto& w : _weaves)
        if ("weave." + w->name == artifact) running = w->running;
      d.artifact = artifact, d.may_run = true, d.send = first_speech(artifact, runs_boxed(artifact)), d.content_id = loom::file_content_id_or_empty(utf8(running));
      if (d.content_id.empty()) return *words = "its build could not be read, so nothing could be recorded about it", false;
    }
    if (what == What::MaySay) d.send.push_back(rule);
    else if (rule.empty()) d.send.clear();
    else std::erase(d.send, rule);
    d.note = "what it may say was set " + as;
    const auto had = _speech;
    _speech[artifact] = d.send;
    // Beside the home first: were only that written, an older word would be taken back again at the next start.
    if (!write_decisions(words)) return _speech = had, false;
    if (!_store.put(d, words)) return _speech = had, (void)write_decisions(words), *words = "it could not be recorded", false;
    regrant(artifact);
    *words = "'" + name + "' may say " + listed(d.send) + " from now on";
    note("", *words + ", " + as, false);
    return true;
  }
  default: return *words = "that is not root's to decide", false;
  }
}

// ---- opening it ----

bool Session::open_root(loom::WeaveId sender, msg::RootOpens* out, std::string* words) {
  std::string by;
  if (!person(sender, &by)) {
    root_log().write(local_time(), "root", "TURNED AWAY: " + who(sender) + " asked for root, and is no person of this session", true);
    return *words = "root is for a person of this session: a guest with \"person\": true in guests.json", false;
  }
  if (_root && _root->open()) return *words = "root is open already, for " + _root->by(), false;
  _root.reset(); // one that waits for its window gives way: the newest asking is the one that counts
  if (!_root_wake) _root_wake = std::make_unique<Wake>();
  Root::Setup how{.by = by, .wake = [this] { _root_wake->raise(); }};
  if (_options.root_least) how.least = _options.root_least;
  if (_options.root_idle > 0) how.idle = _options.root_idle;
  auto root = std::make_unique<Root>(this, std::move(how));
  if (!root->trouble().empty()) return *words = root->trouble(), false;
  _root = std::move(root);
  *out = {_root->pipe(), _root->letters(), std::int64_t(own_number())};
  return true;
}

void Session::root_turn() {
  if (_root_wake) _root_wake->lower();
  if (!_root) return;
  _root->turn();
  if (_root->over()) _root.reset();
}

void Desk::does(const msg::OpenRoot&, loom::Mail& mail) {
  msg::RootOpens out;
  std::string words;
  if (!_s->open_root(mail.sender(), &out, &words)) return (void)mail.answer(loom::Refused{words});
  (void)mail.answer(out);
}

bool Session::ask_lift(loom::WeaveId sender, const std::string& name, std::string* words) {
  std::string by, does, right;
  if (!person(sender, &by)) return *words = "only a person of this session lifts a hold or a denial: a guest with \"person\": true in guests.json", false;
  if (!root_would(What::Lift, name, {}, &does, &right)) return *words = does, false;
  if (std::ranges::any_of(_liftings, [&](const auto& l) { return same_name(l.second.name, name); })) return true; // asked already: they hear it too
  Question q;
  q.id = _next_question++, q.key = "lift", q.seed = true;
  q.instruction = by + " asks to lift what was decided about '" + name + "'";
  q.content = "It " + does + ".\n\nAsked by " + by + " at " + local_time() + ".";
  q.allow = "Lift it\nIt is so from now on, and after restarts";
  q.notify = by + " asks to lift what was decided about '" + name + "'. Choose in the dialog.";
  _liftings[q.id] = {name, by, does};
  _asker->ask(std::move(q));
  return true;
}

void Session::lift_answered(int question, bool yes) {
  const Lifting l = _liftings[question];
  _liftings.erase(question);
  std::string does, right, words;
  bool done = false;
  // What was read is what is done: when something else is so by now, nothing is.
  if (!yes) words = "the person did not lift anything about '" + l.name + "': it stays as it was";
  else if (!root_would(What::Lift, l.name, {}, &does, &right) || does != l.does) words = "'" + l.name + "' stands otherwise now than when the person was asked, so nothing was lifted; ask again";
  else done = root_does(What::Lift, l.name, {}, l.by, &words);
  if (!done) note("", words, false);
  tell(_desk_id, Answered{"lift " + l.name, done, words});
}

// The warning itself is in the dialog (ask/main.cpp), where a hand at this machine can say that it was read. Who has none
// there, but works from another machine or with keys on the screen, can do nothing in it that a program could not. So they
// say it as who they are, a person among the session's guests, and after the warning alone. That is no proof that it was
// they: a program that runs as they do can type in the terminal too, or read their secret. There is none to be had, as
// all that such a person can do goes through a program. But none comes in by a press in the dialog, or by mistake: it has to
// read the warning, and to say in the person's name that they did.
bool Session::presses(loom::WeaveId sender, const std::string& how, std::string* words) {
  if (!Asker::tells_programs) return *words = "nothing here tells a program's press from yours, so the dialog takes both", false;
  const std::string since = _presses ? "since " + _presses->at + ", as " + _presses->by + " had seen the warning" : "";
  if (how.empty()) {
    *words = _presses ? "the dialog takes what a program presses in it, " + since + "; `presses refuse` takes that back"
                      : "what a program presses in the dialog is refused, where that can be told: under X11. The first time the dialog warns of it; `presses allow` then says that you have seen that";
    return true;
  }
  std::string by;
  if (!person(sender, &by)) return *words = "only a person of this session says that: a guest with \"person\": true in guests.json", false;
  if (how != "allow" && how != "refuse") return *words = "`presses`, `presses allow` or `presses refuse`, and not '" + how + "'", false;
  if ((how == "allow") == _presses.has_value()) return *words = _presses ? "it is so already, " + since : "it is so already: they are refused", true;
  if (how == "allow" && !_asker->warned()) return *words = "no program has pressed in the dialog since this session began, so there was no warning that you could have seen: it comes with the first such press", false;
  return take_presses(how == "allow", by, words), true;
}

void Session::take_presses(bool yes, const std::string& by, std::string* words) {
  _presses.reset();
  if (yes) _presses = {by, local_time()};
  std::string wrong;
  const bool lasts = write_decisions(&wrong);
  _asker->take_programs(yes);
  *words = yes ? "from now on the dialog takes what a program presses in it, in this session's home, until `presses refuse`. Yours from afar, and any program's too: each answer that is given so stands in the log as a program's"
               : "from now on what a program presses in the dialog is refused again, and warned of";
  note("", by + (yes ? " has seen the warning about programs that press in the dialog: " : " takes it back: ") + *words, yes); // to be found among the troubles
  if (!lasts) *words += "\nIT WILL NOT LAST A RESTART: " + wrong;
}

void Desk::does(const msg::Presses& m, loom::Mail& mail) {
  std::string words;
  if (_s->presses(mail.sender(), m.how, &words)) (void)mail.answer(loom::Result{words});
  else (void)mail.answer(loom::Refused{words});
}

void Desk::does(const msg::Lift& m, loom::Mail& mail) {
  if (!RootPipe::there) {
    std::string words;
    if (!_s->ask_lift(mail.sender(), m.name, &words)) return (void)mail.answer(loom::Refused{words});
    return void(_awaiting.emplace_back("lift " + m.name, mail.defer_answer())); // answered when the person answers
  }
  (void)mail.answer(loom::Refused{"lifting is root's: a person opens root with `root` in the terminal, and says `lift " + m.name + "` there"});
}

} // namespace living
