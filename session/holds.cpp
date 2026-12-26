// What a person decided that no later file may undo: an agent that is held, and a build that was
// denied. Both are kept beside the session's home and not in it (`<home>.decisions.json`), so that a
// new core, a restart, or an older copy of the home put back does not lift them.
//
// A held agent's connections are closed and it is turned away at the door, in words; it is not woken
// (kit/wake), and new code it writes under a watched piece of its own is left alone. Only a person
// holds: a guest that the guests file says is one. Lifting gives something back, so it is root's
// (decide.cpp). What root took from anybody's speech is kept here as well; and that a person has seen the warning about
// programs that press in the dialog, which is taken back here too, and by no older copy given back.

#include "session.hpp"
#include "small.hpp"

#include <secret.hpp>

#include <algorithm>
#include <format>

namespace living {

namespace {
constexpr const char* guests_may_say = "whatever the session's desk, mail, log, lock and store hear, and whatever is loaded hears";
std::string text_at(const zen::Kept& row, const char* name) {
  const zen::Kept* v = row.find(name);
  return v && v->as_text() ? *v->as_text() : std::string{};
}
} // namespace

fs::path Session::decisions_file() const {
  fs::path beside = _options.home;
  return beside += ".decisions.json";
}

void Session::read_decisions() {
  // It lies beside the home, where another account may have had the room to lay one of its own.
  if (const std::string whose = secret::strangers(decisions_file()); !whose.empty())
    throw std::runtime_error(utf8(decisions_file()) + " belongs to the account '" + whose + "', and is to say whom you hold and what you denied. Choose a home in a folder of your own");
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
  if (const zen::Kept* rows = all->find("speech"); rows && rows->map())
    for (const auto& [artifact, rules] : *rows->map()) {
      std::vector<std::string> send;
      if (rules.list())
        for (const zen::Kept& r : *rules.list())
          if (r.as_text()) send.push_back(*r.as_text());
      _speech[artifact] = send;
      const loom::host::AuthorityRule* now = _store.find(artifact);
      if (!now || now->send == send) continue;
      loom::host::AuthorityRule rule = *now;
      rule.send = send, rule.note = "what it may say is as root set it, as " + utf8(decisions_file().filename()) + " says";
      std::string why;
      if (!_store.put(rule, &why)) throw std::runtime_error("what '" + artifact + "' may say could not be put back: " + why);
      note("", "loom-authority.json let '" + artifact + "' say something else than root did: it is as root set it", true);
    }
  if (const zen::Kept* seen = all->find("presses"); seen && seen->map()) {
    _presses = {text_at(*seen, "by"), text_at(*seen, "at")};
    note("", "the dialog takes what programs press in it, since " + _presses->at + ", as " + _presses->by + " had seen the warning: `presses refuse` takes that back", false);
  }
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
    note("", "loom-authority.json did not say that '" + artifact + "' is denied, as it was at " + at + ": it is denied again. As root, `lift " + artifact + "` takes that back", true);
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
  zen::Kept speech(zen::Kept::Map{});
  for (const auto& [artifact, rules] : _speech) {
    zen::Kept row(zen::Kept::List{});
    for (const std::string& r : rules) row.push(r);
    speech[artifact] = std::move(row);
  }
  if (_presses) {
    zen::Kept seen(zen::Kept::Map{});
    seen["by"] = _presses->by, seen["at"] = _presses->at;
    all["presses"] = std::move(seen);
  }
  all["held"] = std::move(held), all["denied"] = std::move(denied), all["speech"] = std::move(speech);
  if (write_file(decisions_file(), all.to_text())) return true;
  *words = utf8(decisions_file()) + " could not be written, so it would not last";
  note("", *words, true);
  return false;
}

std::map<std::string, Guest>::const_iterator Session::guest_named(const std::string& name) const {
  return std::ranges::find_if(_guests, [&](const auto& g) { return same_name(g.first, name); });
}

std::string Session::guest_names() const {
  std::string all;
  for (const auto& [name, g] : _guests) all += (all.empty() ? "" : ", ") + name;
  return short_of(all, 400);
}

const HeldBack* Session::held_back(const std::string& name) const {
  const auto g = guest_named(name);
  if (g != _guests.end() && g->second.person) return nullptr; // a person holds agents, and is none
  const auto at = std::ranges::find_if(_held_back, [&](const HeldBack& h) { return h.name == "all" || same_name(h.name, name); });
  return at == _held_back.end() ? nullptr : &*at;
}

who::Standing Session::standing(loom::WeaveId sender) {
  std::string kind, name, writer;
  auto g = _guests.cend();
  if (space_of(sender, &kind, &name, &writer) && kind == "guests") read_guests(true), g = _guests.find(name);
  const bool there = g != _guests.cend();
  return {.person = there && g->second.person, .nobody = std::ranges::none_of(_guests, [](const auto& each) { return each.second.person; }), .pass = there && !g->second.fingerprint.empty()};
}

void Session::keep_turned_away(who::Rule rule, loom::WeaveId sender) {
  if (rule == who::Rule::open_root) root_log().write(local_time(), "root", "TURNED AWAY: " + who(sender) + " asked for root, and is no person of this session", true);
}

bool Session::person(loom::WeaveId sender, std::string* name) {
  std::string kind, writer;
  if (!space_of(sender, &kind, name, &writer) || kind != "guests") return false;
  read_guests(true);
  const auto g = _guests.find(*name);
  return g != _guests.end() && g->second.person;
}

bool Session::may_end(loom::WeaveId sender) {
  std::string name;
  return person(sender, &name) || std::ranges::none_of(_guests, [](const auto& g) { return g.second.person; });
}

bool Session::by_a_pass(loom::WeaveId sender) {
  std::string kind, name, writer;
  if (!space_of(sender, &kind, &name, &writer) || kind != "guests") return false;
  const auto g = _guests.find(name);
  return g != _guests.end() && !g->second.fingerprint.empty();
}

std::string Session::not_to_be_named(loom::WeaveId sender, const std::string& path, bool library) {
  std::string name;
  if (!on_a_disk_here(path) && !person(sender, &name))
    return "a path is on a disk of this PC, such as C:\\pieces\\counter.dll, and '" + path + "' is not: only a person names another";
  if (library && !path.empty() && by_a_pass(sender) && !is_library(path_of(path))) return "there is no library at " + path + " that can be loaded";
  return {};
}

std::string Session::look_first(std::string library, std::string folder, std::function<bool(std::string*)> then) {
  auto l = std::make_unique<Looking>();
  const std::string key = l->key = std::format("look-{}", _next_looking++);
  l->then = std::move(then);
  l->thread = std::jthread([library = std::move(library), folder = std::move(folder), to = l.get()] {
    std::error_code none;
    if (!library.empty() && !is_library(path_of(library))) to->why = "there is no library at " + library + " that can be loaded";
    else if (!folder.empty() && !fs::is_directory(path_of(folder), none)) to->why = "there is no folder at " + folder + ", for its pictures and sounds";
    to->done = true;
  });
  _looking.push_back(std::move(l));
  return key;
}

std::string Session::look_apart(std::function<void(std::stop_token)> look, std::function<bool(std::string*)> then) {
  auto l = std::make_unique<Looking>();
  const std::string key = l->key = std::format("look-{}", _next_looking++);
  l->then = std::move(then);
  l->thread = std::jthread([look = std::move(look), to = l.get()](std::stop_token stop) {
    try {
      look(stop);
    } catch (const std::exception& e) {
      to->why = std::string("it could not be looked at: ") + e.what();
    }
    to->done = true;
  });
  _looking.push_back(std::move(l));
  return key;
}

void Session::looked_turn() {
  for (std::size_t i = 0; i < _looking.size();) {
    if (!_looking[i]->done) {
      ++i;
      continue;
    }
    const std::unique_ptr<Looking> l = std::move(_looking[i]);
    _looking.erase(_looking.begin() + std::ptrdiff_t(i));
    std::string words = l->why;
    const bool ok = words.empty() && l->then(&words);
    tell(_desk_id, Answered{l->key, ok, words});
  }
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

void Desk::does(const msg::Hold& m, loom::Mail& mail) {
  std::string by, words;
  if (!_s->person(mail.sender(), &by))
    return (void)mail.answer(loom::Refused{"only a person of this session holds an agent: a guest with \"person\": true in guests.json"});
  if (!_s->hold_back(m.name, by, m.why, &words)) return (void)mail.answer(loom::Refused{words});
  (void)mail.answer(loom::Result{words});
}

bool Session::hold_back(const std::string& asked, const std::string& by, const std::string& why, std::string* words) {
  const auto g = guest_named(asked);
  const std::string name = same_name(asked, "all") ? "all" : g != _guests.end() ? g->first : "";
  if (name.empty()) return *words = "no guest is called '" + asked + "' here; the guests are " + guest_names(), false;
  if (g != _guests.end() && g->second.person) return *words = "'" + name + "' is a person, and a hold is for agents", false;
  if (std::ranges::any_of(_held_back, [&](const HeldBack& h) { return same_name(h.name, name); })) return *words = "'" + name + "' is held already", false;
  _held_back.push_back({name, by, short_of(why, 1000), local_time()});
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

// ---- who ----

void Desk::does(const msg::Who& m, loom::Mail& mail) { (void)mail.answer(_s->who_is(m.name)); }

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
    out.all.push_back({n, g.person ? "person" : "agent", "", "", "", guests_may_say, h ? std::format("held by {} since {}{}", h->by, h->at, h->why.empty() ? "" : ": " + h->why) : "", here.contains(n)});
  }
  for (const auto& p : _pieces)
    if (wanted(p->name)) out.all.push_back({p->name, p->boxed ? "piece, boxed" : "piece", p->owner, build(p->running), utf8(p->file), may_say(p->id), "", true});
  for (const auto& w : _weaves)
    if (wanted(w->name)) out.all.push_back({w->name, (w->boxed ? "weave, boxed, at " : "weave at ") + w->role, w->owner, build(w->running), utf8(w->file), may_say(w->id), "", true});
  for (const Absent& a : _absent)
    if (wanted(a.load.name)) out.all.push_back({a.load.name, a.weave ? "weave" : "piece", a.owner, "", a.load.path, "", "not running: " + a.why, false});
  if (out.all.empty()) out.words = name.empty() ? "nobody is here" : "nobody and nothing is called '" + name + "' here";
  return out;
}

} // namespace living
