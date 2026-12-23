// What a person decided that no later file may undo: an agent that is held, and a build that was
// denied. Both are kept beside the session's home and not in it (`<home>.decisions.json`), so that a
// new core, a restart, or an older copy of the home put back does not lift them.
//
// A held agent's connections are closed and it is turned away at the door, in words; it is not woken
// (kit/wake), and new code it writes under a watched piece of its own is left alone. Only a person
// holds: a guest that the guests file says is one. Lifting is asked in the session's own dialog,
// since it gives something back.

#include "session.hpp"
#include "small.hpp"

#include <algorithm>
#include <format>

namespace living {

namespace {
std::string text_at(const zen::Kept& row, const char* name) {
  const zen::Kept* v = row.find(name);
  return v && v->as_text() ? *v->as_text() : std::string{};
}
} // namespace

fs::path Session::decisions_file() const {
  return _options.home.parent_path() / (_options.home.filename().wstring() + L".decisions.json");
}

void Session::read_decisions() {
  const auto bytes = read_file(decisions_file());
  if (!bytes) return;
  const auto all = zen::Kept::from_text(*bytes);
  // Not passed over: who was held would then be let in, and nobody would hear of it.
  if (!all || !all->map())
    throw std::runtime_error(utf8(decisions_file()) + " cannot be read, and says whom you hold and what you denied. Mend it, or take it away to begin without");
  if (const zen::Kept* rows = all->find("held"); rows && rows->list())
    for (const zen::Kept& row : *rows->list()) _held_back.push_back({text_at(row, "name"), text_at(row, "by"), text_at(row, "why"), text_at(row, "at")});
  if (const zen::Kept* rows = all->find("denied"); rows && rows->map())
    for (const auto& [artifact, at] : *rows->map()) _denied[artifact] = at.as_text() ? *at.as_text() : "";
  for (const HeldBack& h : _held_back) note("", "held by " + h.by + " since " + h.at + ": " + h.name, false);
  for (const auto& [artifact, at] : _denied) {
    const loom::host::AuthorityRule* now = _store.find(artifact);
    if (now && !now->may_run) continue;
    loom::host::AuthorityRule rule;
    if (now) rule = *now;
    rule.artifact = artifact, rule.may_run = false, rule.trust_rebuilds = false;
    rule.note = "denied by the person at " + at + ", as " + utf8(decisions_file().filename()) + " says";
    std::string why;
    if (!_store.put(rule, &why)) throw std::runtime_error("the denial of '" + artifact + "' could not be put back: " + why);
    note("", "loom-authority.json did not say that '" + artifact + "' is denied, as it was at " + at + ": it is denied again. `lift " + artifact + "` takes that back", true);
  }
}

bool Session::write_decisions(std::string* words) {
  zen::Kept all(zen::Kept::Map{}), held(zen::Kept::List{}), denied(zen::Kept::Map{});
  for (const HeldBack& h : _held_back) {
    zen::Kept row(zen::Kept::Map{});
    row["name"] = h.name, row["by"] = h.by, row["why"] = h.why, row["at"] = h.at;
    held.push(std::move(row));
  }
  for (const auto& [artifact, at] : _denied) denied[artifact] = at;
  all["held"] = std::move(held), all["denied"] = std::move(denied);
  if (write_file(decisions_file(), all.to_text())) return true;
  *words = utf8(decisions_file()) + " could not be written, so it would not last";
  note("", *words, true);
  return false;
}

const HeldBack* Session::held_back(const std::string& name) const {
  const auto g = _guests.find(name);
  if (g != _guests.end() && g->second.person) return nullptr; // a person holds agents, and is none
  const auto at = std::ranges::find_if(_held_back, [&](const HeldBack& h) { return h.name == "all" || same_name(h.name, name); });
  return at == _held_back.end() ? nullptr : &*at;
}

bool Session::person(loom::WeaveId sender, std::string* name) {
  std::string kind, writer;
  if (!space_of(sender, &kind, name, &writer) || kind != "guests") return false;
  read_guests(true);
  const auto g = _guests.find(*name);
  return g != _guests.end() && g->second.person;
}

std::string Session::under_way(const std::string& name) const {
  std::string out;
  const auto add = [&](const std::string& words) { out += "\n  " + words; };
  const auto theirs = [&](const std::string& owner) { return name == "all" ? !(_guests.contains(owner) && _guests.at(owner).person) : same_name(owner, name); };
  for (const Request& r : _requests)
    if (theirs(r.owner) || theirs(r.asker)) add(std::format("'{}', which {} asked for, waits for your answer: nothing is done until then", r.name, r.asker));
  for (const auto& p : _pieces)
    if (theirs(p->owner)) add("the piece " + p->name + ", " + p->owner + "'s, goes on running" + (p->watch ? "; new code for it is not taken in" : ""));
  for (const auto& w : _weaves)
    if (theirs(w->owner)) add("the weave " + w->name + ", " + w->owner + "'s, goes on running" + (w->watch ? "; new code for it is not taken in" : ""));
  const turns::Lock lock = const_cast<Session*>(this)->lock_look(0);
  if (!lock.who.empty() && theirs(lock.who)) add("the lock is " + lock.who + "'s: " + lock.why);
  return out;
}

void Desk::on(const msg::Hold& m, loom::Mail& mail) {
  std::string by, words;
  if (!_s->person(mail.sender(), &by))
    return (void)mail.answer(loom::Refused{"only a person of this session holds an agent: a guest with \"person\": true in guests.json"});
  if (!_s->hold_back(m.name, by, m.why, &words)) return (void)mail.answer(loom::Refused{words});
  (void)mail.answer(loom::Result{words});
}

bool Session::hold_back(const std::string& name, const std::string& by, const std::string& why, std::string* words) {
  const auto g = _guests.find(name);
  if (name != "all" && g == _guests.end()) return *words = "no guest is called '" + name + "' here", false;
  if (g != _guests.end() && g->second.person) return *words = "'" + name + "' is a person, and a hold is for agents", false;
  if (std::ranges::any_of(_held_back, [&](const HeldBack& h) { return same_name(h.name, name); })) return *words = "'" + name + "' is held already", false;
  _held_back.push_back({name, by, why, local_time()});
  const bool lasts = write_decisions(words);
  int closed = 0;
  for (const loom::Connection& c : _door->connections())
    if (!c.established_name.empty() && held_back(c.established_name)) closed += _door->disconnect(c.connection);
  note("", std::format("{} holds {}{}: {} connection(s) closed", by, name == "all" ? "every agent" : name, why.empty() ? "" : " (" + why + ")", closed), false);
  const std::string going = under_way(name);
  *words = std::format("{} held: {} connection(s) closed, and turned away until you lift it{}{}", name == "all" ? "every agent is" : "'" + name + "' is", closed,
                       going.empty() ? "" : ". Under way when it was held:" + going, lasts ? "" : "\nIT WILL NOT LAST A RESTART: " + *words);
  return true;
}

void Desk::on(const msg::Lift& m, loom::Mail& mail) {
  std::string by, words;
  if (!_s->person(mail.sender(), &by))
    return (void)mail.answer(loom::Refused{"only a person of this session lifts what a person decided"});
  if (!_s->ask_lift(m.name, by, &words)) return (void)mail.answer(loom::Refused{words});
  _awaiting.emplace_back("lift " + m.name, mail.defer_answer()); // answered when the person answers
}

bool Session::ask_lift(const std::string& name, const std::string& by, std::string* words) {
  const auto held = std::ranges::find_if(_held_back, [&](const HeldBack& h) { return same_name(h.name, name); });
  std::string artifact;
  for (const std::string& a : {name, "weave." + name, std::string(name == "core" ? core_artifact : "")})
    if (artifact.empty() && !a.empty()) {
      const loom::host::AuthorityRule* rule = _store.find(a);
      if (_denied.contains(a) || (rule && !rule->may_run)) artifact = a;
    }
  if (held == _held_back.end() && artifact.empty()) return *words = "'" + name + "' is neither held nor denied", false;
  if (std::ranges::any_of(_lifts, [&](const auto& l) { return l.second.name == name; })) return *words = "you are being asked about '" + name + "' already", false;
  Question q;
  q.id = _next_question++;
  q.key = "lift-" + name;
  q.seed = true; // yes, or not now: there is no denying it
  if (held != _held_back.end()) {
    q.instruction = name == "all" ? "Let every agent back in?" : "Let '" + name + "' back in?";
    q.content = std::format("Held by {} since {}{}.\n\nIt may then connect, be woken, and do what it could before.", held->by, held->at, held->why.empty() ? "" : ": " + held->why);
    q.allow = "Lift the hold\nIt may come in from now on";
  } else {
    q.instruction = "Take back your denial of '" + name + "'?";
    q.content = "It then waits for your decision again, as anything new does: nothing is allowed by this.";
    q.allow = "Take it back\nIts next load asks you";
  }
  q.notify = by + " asks to lift '" + name + "'. Choose in the dialog.";
  _lifts[q.id] = {name, held != _held_back.end() ? "" : artifact};
  _asker->ask(std::move(q));
  return true;
}

void Session::lifted(const Lifting& l, bool yes) {
  std::string words;
  bool ok = yes;
  if (!yes) words = "nothing was lifted: '" + l.name + "' is as it was";
  else if (l.artifact.empty()) {
    std::erase_if(_held_back, [&](const HeldBack& h) { return same_name(h.name, l.name); });
    ok = write_decisions(&words);
    if (ok) words = l.name == "all" ? "every agent may come in again, but for those held by name" : "'" + l.name + "' may come in again";
  } else {
    _denied.erase(l.artifact);
    ok = write_decisions(&words) && (!_store.find(l.artifact) || _store.forget(l.artifact, &words));
    if (ok) words = "the denial of '" + l.name + "' is taken back: its next load asks you";
  }
  note("", (yes ? "the person lifted '" + l.name + "': " : "") + words, yes && !ok);
  tell(_desk_id, Answered{"lift " + l.name, ok, words});
}

// ---- who ----

void Desk::on(const msg::Who& m, loom::Mail& mail) { (void)mail.answer(_s->who_is(m.name)); }

msg::Someones Session::who_is(const std::string& name) {
  msg::Someones out;
  const auto wanted = [&](const std::string& n) { return name.empty() || same_name(n, name); };
  read_guests(true);
  std::set<std::string> here;
  if (_door)
    for (const loom::Connection& c : _door->connections()) here.insert(c.established_name);
  const auto build = [](const fs::path& running) { return loom::file_content_id_or_empty(utf8(running)).substr(0, 12); };
  for (const auto& [n, g] : _guests) {
    if (!wanted(n) || (name.empty() && !here.contains(n) && !held_back(n))) continue;
    const HeldBack* h = held_back(n);
    out.all.push_back({n, g.person ? "person" : "agent", "", "", "", "anything", h ? std::format("held by {} since {}{}", h->by, h->at, h->why.empty() ? "" : ": " + h->why) : "", here.contains(n)});
  }
  for (const auto& p : _pieces)
    if (wanted(p->name)) out.all.push_back({p->name, "piece", p->owner, build(p->running), utf8(p->file), "anything", "", true});
  for (const auto& w : _weaves)
    if (wanted(w->name)) out.all.push_back({w->name, "weave at " + w->role, w->owner, build(w->running), utf8(w->file), "anything", "", true});
  for (const Absent& a : _absent)
    if (wanted(a.load.name)) out.all.push_back({a.load.name, a.weave ? "weave" : "piece", a.owner, "", a.load.path, "", "not running: " + a.why, false});
  if (out.all.empty()) out.words = name.empty() ? "nobody is here" : "nobody and nothing is called '" + name + "' here";
  return out;
}

} // namespace living
