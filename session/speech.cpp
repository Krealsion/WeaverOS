// What each may say on the session's bus. A piece or weave: what its standing decision says
// (`<home>/loom-authority.json`), or anything, when developer mode let it in with no decision. Its
// stand-ins: what it may. A guest: whatever the session's five desks hear, and whatever is loaded hears;
// the rest of the bus is root's (root.cpp).
//
// Nothing of it is fixed as something is mounted. It is installed right behind the mounting, before
// anything there has been told a thing, and again whenever it changes, so that root takes a word back from
// what is running. The bus decides by it at every delivery.

#include "participants.hpp"
#include "session.hpp"
#include "small.hpp"

#include <zen/host/grant_wiring.hpp>
#include <zen/weaver/weaver.hpp>

#include <algorithm>
#include <format>

namespace living {

namespace {
constexpr const char* guests_roles[] = {desk_role, mail::role, log::role, turns::role, store::role};
/// The session's word to itself, said at its own desks: no guest is let say one.
bool own_word(const loom::Schema& s) { return std::ranges::find(who::the_sessions, std::string_view(s.name())) != std::end(who::the_sessions); }

/// What Zengine's pieces hear of the session that shows them: when to begin and move, their files, and what they are to be
/// from now on. A guest has the desk for all of that, which says whose doing it was. To see where things are is for
/// anybody.
bool sessions_own(const loom::Schema& s) { return s.name().starts_with("zengine.") && s.name() != zen::msg::ShowBoxes::zen_name; }
/// Loom's own questions about what a weave keeps. What an application keeps is its person's, who sees it by `live`; a weave's
/// maker says by ZEN_EXPOSE what others may have of it.
bool about_its_state(const loom::Schema& s) { return s.name().starts_with("zen.Poke"); }

loom::LiveAuthority everything() {
  loom::LiveAuthority all;
  all.allow_any().allow_observe_any();
  return all;
}
} // namespace

void Warden::on(const Regrant& m, loom::Mail& mail) {
  if (mail.sender() != _s->conductor_id()) return;
  const loom::WeaveId id{std::uint64_t(m.id)};
  const loom::GrantChange change = mail.delegate_authority(_s->administers(id), _s->speech_of(id));
  _s->granted(id, change);
}

loom::GrantAuthority Session::administers(loom::WeaveId id) { return loom::host_grant_authority(_bus, id, everything()); }

std::string Session::artifact_of(loom::WeaveId id) const {
  for (const auto& p : _pieces)
    if (p->id == id) return p->name;
  for (const auto& w : _weaves)
    if (w->id == id) return "weave." + w->name;
  for (const StandInRow& r : _stand_ins)
    if (r.id == id) return artifact_of(r.weave);
  return {};
}

loom::LiveAuthority Session::speech_of(loom::WeaveId id) const {
  loom::LiveAuthority out;
  if (const std::string artifact = artifact_of(id); !artifact.empty()) {
    const loom::host::AuthorityRule* had = _store.find(artifact);
    if (had ? !had->may_run : !_options.developer) return loom::LiveAuthority::nothing();
    // By the kind that runs, and not by the decision's words alone: they may have been written for another build under
    // this name, and one in the box is held to as little in developer mode as anywhere.
    loom::host::AuthorityRule rule = had ? *had : loom::host::AuthorityRule{};
    std::string why;
    rule.may_run = true, rule.send = speech_for(artifact, runs_boxed(artifact));
    return loom::host::to_live_authority(rule, &out, &why) ? out : loom::LiveAuthority::nothing();
  }
  // A guest: what the loaded ones hear, at the roles they stand at.
  const auto hears = [&](loom::WeaveId who, const std::string& role, bool piece = false) {
    for (const auto& shape : _bus.accepted_schemas(who))
      if (!sessions_own(*shape) && !(piece && about_its_state(*shape))) out.allow_to_role(shape->name(), shape->version(), role);
  };
  for (const auto& p : _pieces) hears(p->id, piece_role_prefix + p->name, true);
  for (const auto& w : _weaves) hears(w->id, w->role);
  for (const StandInRow& r : _stand_ins) hears(r.id, r.as);
  return out;
}

loom::Grant Session::guests_grant() const {
  loom::Grant out;
  for (const char* role : guests_roles)
    for (const auto& shape : _bus.accepted_schemas(_bus.role_holder(role)))
      if (!own_word(*shape)) out.allow_to_role(shape->name(), shape->version(), role);
  return out;
}

void Session::regrant(loom::WeaveId id) {
  if (id.valid()) tell(_warden_id, Regrant{std::int64_t(id.value)});
}

void Session::regrant(const std::string& artifact) {
  for (const auto& p : _pieces)
    if (p->name == artifact) regrant(p->id);
  for (const auto& w : _weaves)
    if ("weave." + w->name == artifact) {
      regrant(w->id);
      for (const StandInRow& r : _stand_ins)
        if (r.weave == w->id) regrant(r.id);
    }
}

void Session::regrant_guests() {
  if (!_door) return;
  for (const loom::Connection& c : _door->connections())
    if (c.state == loom::ConnectionState::Admitted) regrant(c.session);
}

void Session::granted(loom::WeaveId id, const loom::GrantChange& change) {
  if (change.outcome == loom::GrantOutcome::NoSuchSubject) return void(_granted.erase(id.value)); // it went meanwhile
  if (change.outcome != loom::GrantOutcome::Installed)
    return note("", std::format("what {} may say could not be installed: {}; it may say nothing it could not before", who(id), loom::name_of(change.outcome)), true);
  // From what the bus took, and not from what was asked of it.
  std::vector<std::string> rules = loom::render_authority(change.installed);
  Granted& now = _granted[id.value];
  if (now.since.empty() || now.rules != rules) now = {std::move(rules), local_time()};
}

std::string Session::may_say(loom::WeaveId id) const {
  const auto at = _granted.find(id.value);
  if (at == _granted.end() || at->second.rules.empty()) return "nothing";
  std::string out;
  for (const std::string& r : at->second.rules) out += (out.empty() ? "" : "; ") + r;
  const std::string artifact = artifact_of(id);
  const loom::host::AuthorityRule* rule = artifact.empty() ? nullptr : _store.find(artifact);
  return std::format("{} (since {}{})", out, at->second.since, artifact.empty() ? "" : rule == nullptr ? ", by developer mode" : rule->note.empty() ? "" : ": " + rule->note);
}

bool Session::first_in_a_while(const std::string& what) {
  const double now = double(std::time(nullptr));
  if (const auto was = _refused.find(what); was != _refused.end() && now - was->second < 60) return false;
  if (_refused.size() > 500) _refused.clear();
  _refused[what] = now;
  return true;
}

void Session::watch_refusals() {
  (void)_bus.add_observer([this](const loom::BusEvent& e) {
    if (e.kind == loom::EventKind::HandlerFailed) return _trapped.push_back(e.target);
    if (e.kind != loom::EventKind::Refused || e.refusal.reason != loom::RefusalReason::CapabilityDenied) return;
    const std::string by = who(e.sender);
    if (by == "the session") return;
    const bool guest = artifact_of(e.sender).empty();
    const std::string to = !e.addressed_role.empty() ? "'" + e.addressed_role + "'" : e.target.valid() ? who(e.target) : "everyone";
    const std::string what = by + "\n" + e.schema_name + "\n" + to;
    if (!first_in_a_while(what)) return;
    // Not from here into the log at once: this is told inside the delivery that was refused.
    _to_note.push_back(guest ? std::format("refused {}'s {} v{} to {}: a guest speaks to the session's desk, mail, log, lock and store, and to what is loaded, each at its role; the rest is root's",
                                           by, e.schema_name, e.schema_version, to)
                             : std::format("refused {}'s {} v{} to {}: it may say {}", by, e.schema_name, e.schema_version, to, may_say(e.sender)));
  });
}

void Session::tell_traps() {
  std::set<std::uint64_t> all;
  for (const loom::WeaveId id : std::exchange(_trapped, {})) all.insert(id.value);
  const std::set<std::uint64_t> overtaken = std::exchange(_overtaken, {});
  for (const auto& p : _pieces) {
    if (!p->boxed || !all.contains(p->id.value)) continue;
    // The box counts this as a fault too, and gives no more after four. A game would be over after the fourth nap of a laptop.
    if (!p->stopped && overtaken.contains(p->id.value) && made_anew(*p)) {
      if (may_note(*p)) note(p->name, "a step of it took more than two seconds by the clock, as where the PC was asleep, or busy with others: it goes on from before that step", false);
      continue;
    }
    // The box said it where nobody looks; what it says of itself has how often, and whether it goes on.
    const std::string box = _kernel->containment(p->name);
    if (box.find("quarantine") != std::string::npos) {
      stop(*p, "it stopped on a fault too often", "it stopped on a fault too often, and is stopped now. What it kept is as it was before. `reload " + p->name + "` begins it anew, and session.out has the fault");
      continue;
    }
    const std::size_t at = box.find("reloads after a trap: ");
    const std::string times = at == std::string::npos ? "" : box.substr(at + 22, box.find(" spent", at) - at - 22);
    if (const int faults = std::atoi(times.c_str()); std::exchange(p->faults, faults) == faults) { // it said so itself, and is as it was
      if (may_note(*p)) note(p->name, "something it did failed, such as finding more memory; it goes on", true);
      continue;
    }
    note(p->name, "it stopped on a fault, and goes on from what it last kept (" + times + " times); session.out has the fault", true);
    hand_files(*p); // it was made anew, and has none
    p->clock.again(); // and if it was told the time in the step it fell in, it does not know it
  }
  for (const auto& w : _weaves)
    if (w->boxed && all.contains(w->id.value)) note(w->name, "a fault in it: " + _kernel->containment("weave." + w->name), true);
}

Session::Renewed Session::renew(const std::string& name, const fs::path& library) {
  std::string kept;
  try { // before anything is tried: after a fall nobody has it any more
    if (const Piece* p = piece_named(name)) kept = _bus.snapshot_bytes(p->id);
    else if (const Service* w = name.starts_with("weave.") ? weave_named(name.substr(6)) : nullptr) kept = _bus.snapshot_bytes(w->id);
  } catch (const std::exception&) {
  }
  Renewed out;
  try {
    out.is = _kernel->reload_from(name, utf8(library));
  } catch (const std::exception&) { // Loom says so when the code is in place, and could not be given what the one before kept
    out.is = {true, false, false, "it fell as it was given back what the one before kept"};
    out.fell = std::move(kept);
  }
  say_policy_notes();
  return out;
}

std::string Session::set_aside(const std::string& name, const std::string& kept) {
  const fs::path to = kept.empty() ? fs::path() : _held.set_aside(name, kept);
  return "it fell as it was given back what it kept, and begins anew without that" + (to.empty() ? std::string() : ". What it kept is now " + utf8(to.filename()) + ", in " + utf8(to.parent_path()));
}

bool Session::made_anew(Piece& p, const zen::Kept* instead) {
  allow_again(p.name, p.running, p.boxed);
  asking_for(p.owner, p.running, p.file, p.assets_folder);
  const Renewed r = renew(p.name, p.running);
  if (!r.is.reloaded && !r.fell) return false;
  hold_to_box(p, p.running);
  regrant(p.id);
  begin(p, nullptr); // it is handed its files and the time, as one that is new
  if (r.fell && instead) tell(p.id, zen::msg::Recall{zen::as_bytes(instead->to_bytes())});
  else if (r.fell) note(p.name, set_aside(p.name, *r.fell), true);
  return true;
}

void Session::say_refusals() {
  for (const std::string& words : std::exchange(_to_note, {})) note("", words, false);
}

} // namespace living
