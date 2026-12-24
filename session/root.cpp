#include "root.hpp"
#include "session.hpp"
#include "small.hpp"

#include <line_words.hpp>
#include <secret.hpp>
#include <zen/weaver/weaver.hpp>

#include <algorithm>
#include <chrono>
#include <format>

namespace living {

namespace {

using What = RootLine::What;

constexpr const char* letters_from = "ABCDEFGHJKLMNPQRSTUVWXYZ"; // no I and no O, which look like others
constexpr std::size_t most_watched = 60; ///< events shown in one turn; what is more is counted
constexpr std::size_t most_said = 200;

constexpr const char* help =
    "who [<name>]             who is here; what one of them may say, by which rule and since when\n"
    "approvals                what waits for you, and what you decided\n"
    "allow <name>             let what waits run: that build and no other\n"
    "deny <name>              it may not run, now and after restarts; what runs of it is taken out\n"
    "lift <name>              lift a hold, or take back a denial\n"
    "allow <name> <rule>      it may say this too, from now on and at each load\n"
    "revoke <name> [<rule>]   it may not say this any more, or nothing at all; it goes on running\n"
    "   a rule is `<Shape> v1 -> role <role>`, `<Shape> v1 -> any target`, or `any shape -> any target`\n"
    "watch [<name>], watch off   what is said on the bus, and by whom to whom; never its words\n"
    "send @<role> <Shape> field=value ...    as the host, who may say anything; ask waits for the answer\n"
    "why <n>                  what became of message n\n"
    "quit                     close root, as Escape does; the terminal stays. `exit` and `close` are the same word";

double now_s() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

RootLine wrong(std::string why, std::string right = {}) {
  RootLine l;
  l.what = What::Wrong, l.does = std::move(why);
  if (!right.empty()) l.faint = "Did you mean: " + right;
  return l;
}
RootLine plain(What what, std::string does, std::string name = {}) {
  RootLine l;
  l.what = what, l.does = std::move(does), l.name = std::move(name);
  return l;
}

} // namespace

Root::Root(Session* s, Setup setup)
    : _s(s), _setup(std::move(setup)), _letters(secret::unguessed(4, letters_from)), _pipe(_setup.least, _setup.wake), _began(now_s()) {
  if (!_pipe.trouble().empty()) log("could not be opened for " + by() + ": " + _pipe.trouble(), true);
  else log(std::format("{} asked for root; the letters are {}; waiting for its window", by(), _letters));
}

Root::~Root() {
  if (!_over) log("closed: the session ended or gave way");
}

void Root::log(const std::string& facts, bool trouble) { _s->root_log().write(local_time(), "root", living::log::as_said(facts), trouble); }
void Root::say(const char* kind, const std::string& words) {
  _pipe.say(std::string("say ") + kind + "\n" + words.substr(0, words.find_last_not_of('\n') + 1));
}

void Root::close(const std::string& why) {
  if (_closing) return;
  log("closed: " + why);
  _pipe.say("bye\n" + why);
  _console.reset(), _row.reset(), _closing = now_s();
}

void Root::turn() {
  for (const Knock& k : _pipe.knocks()) {
    const std::string who = std::format("process {} ({}), {} integrity, {}", k.process, k.file.empty() ? "its program could not be read" : k.file, k.level.empty() ? "unknown" : k.level,
                                        k.user.empty() ? "unknown user" : k.user);
    if (!k.refused.empty()) {
      log("TURNED AWAY at root's door: " + who + ": " + k.refused, true);
      _s->note("", "somebody was turned away at root's door; root.log says who", true);
      continue;
    }
    log("open for " + by() + ": " + who);
    _s->note("", "root is open, for " + by(), false);
    _console = std::make_unique<loom::ConsoleEngine>(_s->bus());
    _line_at = now_s();
    _pipe.say("letters " + _letters + "\n" + _s->where());
    say("said", "This is root, for " + by() + ". What a line does stands under it before you press Enter, and Enter does it once. `help` says what there is.");
  }
  if (_over) return;
  if (_closing) {
    if (_pipe.gone() || !_pipe.open() || now_s() - _closing > 1) _over = true;
    return;
  }
  if (_pipe.gone()) return close("its window went"), void(_over = true);
  if (!_console) {
    if (now_s() - _began > _setup.wait) close("its window did not come"), _over = true;
    return;
  }
  for (const std::string& m : _pipe.take()) {
    heard(m);
    if (_closing) return;
  }
  follow();
  watch();
  if (now_s() - _line_at > _setup.idle) return close(std::format("nothing was entered for {:.0f} minutes", std::ceil(_setup.idle / 60)));
  // What the row says may have changed by itself: then it is shown anew, under another number.
  if (_row && !_row->same(meant(_typed))) heard("line again\n" + _typed);
}

void Root::heard(const std::string& message) {
  const std::size_t end = std::min(message.find('\n'), message.size());
  const std::string head = message.substr(0, end), body = end < message.size() ? message.substr(end + 1) : "";
  if (head.starts_with("closed")) return close(body.empty() ? "its window was closed" : body);
  if (head.starts_with("line ")) {
    _typed = zen::detail::whole_text(body);
    _row = meant(_typed), _row_id = std::to_string(_next_row++);
    return _pipe.say(std::format("row {} {} {}\n{}\x1e{}", head.substr(5), _row_id, _row->acts() ? 1 : 0, _row->does, _row->faint));
  }
  if (head.starts_with("enter ")) return enter(head.substr(6));
}

void Root::enter(const std::string& id) {
  if (!_row || id != _row_id) {
    log("an Enter that belongs to no row that is shown: nothing was done", true);
    return say("trouble", "That row is not the one that is shown any more: nothing was done.");
  }
  const RootLine l = *std::exchange(_row, std::nullopt); // spent, whatever comes of it
  _line_at = now_s();
  if (!l.acts()) return;
  if (!l.same(meant(_typed))) {
    log("not done, as what it comes to had changed: " + l.does, true);
    return say("trouble", "What this comes to has changed since it was shown: nothing was done.");
  }
  act(l, _typed);
}

// ---- what a line comes to ----

RootLine Root::meant(const std::string& typed) const {
  using terminal::trimmed;
  const std::string line = trimmed(terminal::usual(typed)); // `exit` and `close` are `quit` here too
  if (line.empty()) return {};
  if (line.find('\n') != std::string::npos) return wrong("root takes one line at a time");
  const std::vector<terminal::Word> words = terminal::words_of(line);
  const std::string first = words.front().text, name = words.size() > 1 ? words[1].text : "";
  const std::string rest = words.size() > 2 ? trimmed(line.substr(words[2].begin)) : "";
  const auto alone = [&] { return words.size() == 1; };
  if (first == "help" && alone()) return plain(What::Help, "says what root understands");
  if (first == "quit" && alone()) return plain(What::Close, "closes root; the terminal stays");
  if (first == "approvals" && alone()) return plain(What::Approvals, "says what waits for you, and what you decided");
  if (first == "who" && words.size() < 3) return plain(What::Who, name.empty() ? "says who is here" : "says what '" + name + "' is and may say", name);
  if (first == "why") {
    const auto at = std::ranges::find_if(_said, [&](const Said& s) { return std::to_string(s.n) == name; });
    if (words.size() != 2 || at == _said.end()) return wrong("'why' wants the number of a message root sent", "why 1");
    return plain(What::Why, "says what became of " + name + ": " + at->words, name);
  }
  if (first == "watch" && words.size() < 3) {
    if (name == "off") return plain(What::Watch, "shows the bus no more");
    if (!name.empty() && !_s->named(name).valid()) return wrong("nobody and nothing on the bus is called '" + name + "' now");
    return plain(What::Watch, "shows what is said on the bus" + (name.empty() ? "" : " by '" + name + "' or to it") + ": who, whom and which shape, and never the words", name.empty() ? "*" : name);
  }
  if (first == "send" || first == "ask") return spoken(line);
  if (first == "allow" || first == "deny" || first == "revoke" || first == "lift") {
    if (name.empty()) return wrong("'" + first + "' wants a name", first + " <name>");
    if (!rest.empty() && first != "allow" && first != "revoke") return wrong("'" + first + "' wants a name and nothing after it", first + " " + name);
    std::string right;
    RootLine l;
    l.name = name, l.rule = rest;
    l.what = first == "deny" ? What::Deny : first == "lift" ? What::Lift : first == "revoke" ? What::MayNotSay : rest.empty() ? What::Allow : What::MaySay;
    if (!_s->root_would(l.what, name, rest, &l.does, &right)) return wrong(l.does, right);
    return l;
  }
  return wrong("root knows no '" + first + "'", "help");
}

RootLine Root::spoken(const std::string& line) const {
  terminal::Around a;
  a.standing = {.connected = true, .name = by(), .words = "", .session = 1};
  a.shape = [&](const std::string& n, std::uint32_t v) {
    if (v == 0)
      for (const loom::WeaveInfo& w : _console->weaves())
        for (const loom::ShapeRef& r : w.accepts)
          if (r.name == n) v = std::max(v, r.version);
    return v == 0 ? nullptr : _console->resolve_schema(n, v);
  };
  a.no_such_shape = [&](const std::string& n, std::uint32_t v) { return !a.shape(n, v); };
  a.answer = [&](const std::string& label) -> const loom::Value* { // "$m3.name": of message 3's answer
    for (const Said& s : _said)
      if ("m" + std::to_string(s.n) == label && s.answer) return &*s.answer;
    return nullptr;
  };
  const terminal::Resolved r = terminal::resolve(line, a);
  if (!r.message) return wrong(r.wrong, r.right);
  RootLine l;
  if (r.to.all) return wrong("root says a thing to one at a time: @a.role, or #a-number");
  l.target = r.to.weave ? loom::WeaveId{r.to.weave} : _s->bus().role_holder(r.to.role);
  if (!l.target.valid() || !_s->bus().weave(l.target)) return wrong(r.to.weave ? "nobody on the bus has the number " + std::to_string(r.to.weave) : "nobody stands at '" + r.to.role + "' now");
  const terminal::Row row = terminal::row_of(r);
  l.what = r.kind == terminal::Resolved::Kind::Ask ? What::Ask : What::Send;
  l.message = r.message, l.does = "AS THE HOST: " + row.does, l.faint = row.faint;
  return l;
}

// ---- doing it ----

/// A message by its fields: a number or yes and no as it is, and words by how many letters they are, as
/// they may be somebody's letter or a secret.
std::string Root::facts_of(const loom::Value& v) const {
  std::string out = v.schema().name() + " v" + std::to_string(v.schema().version());
  for (std::size_t i = 0; i < v.field_count(); ++i) {
    const loom::Cell* c = v.at(i);
    if (!c) continue;
    out += " " + v.schema().fields()[i].name + "=";
    out += c->is(loom::Kind::Int) || c->is(loom::Kind::Bool) || c->is(loom::Kind::Float) ? terminal::as_typed(*c)
           : c->is(loom::Kind::Text)                                                     ? std::format("({} letters)", c->as_text().size())
                                                                                         : std::string("(not written down)");
  }
  return out;
}

void Root::act(const RootLine& l, const std::string& typed) {
  say("did", terminal::trimmed(typed));
  switch (l.what) {
  case What::Nothing:
  case What::Wrong: return;
  case What::Help: return say("said", help);
  case What::Close: return close(by() + " closed it");
  case What::Approvals: return say("said", _s->approvals_list());
  case What::Who: {
    std::string out;
    const msg::Someones all = _s->who_is(l.name);
    for (const msg::Someone& p : all.all) {
      out += std::format("{}{:<14} {}{}{}{}", out.empty() ? "" : "\n", p.name, p.kind, p.owner.empty() ? "" : ", " + p.owner + "'s", p.here ? "" : ", not here now", p.held.empty() ? "" : "  HELD: " + p.held);
      if (!l.name.empty()) out += "\n  may say: " + p.says + (p.build.empty() ? "" : "\n  build: " + p.build) + (p.file.empty() ? "" : "\n  from: " + p.file);
    }
    return say("said", out.empty() ? all.words : out);
  }
  case What::Watch:
    _watching = l.name;
    _tapped = _console->evicted().tap + _console->tap().size(); // from here on
    log(l.name.empty() ? "stopped watching the bus" : "watches the bus: " + l.name);
    return say("said", l.name.empty() ? "The bus is watched no more." : "Watching. `watch off` ends it.");
  case What::Why: {
    for (const Said& s : _said)
      if (std::to_string(s.n) == l.name) say("said", s.words + "\n" + (s.came.empty() ? s.ask ? "it was delivered, and its answer has not come yet: whether it was done is not known" : "it is on its way" : s.came));
    return;
  }
  case What::Send:
  case What::Ask: {
    std::string error;
    const loom::Submitted sent = _console->submit(l.target, *l.message, l.what == What::Ask ? loom::ConsoleTracking::Asked : loom::ConsoleTracking::Untracked, &error);
    const std::string facts = std::format("{} {} to {}", l.what == What::Ask ? "asked" : "sent", facts_of(*l.message), _s->who_at(l.target));
    if (!sent.sent()) {
      log("not sent: " + facts + ": " + error, true);
      return say("trouble", "it could not be sent: " + error);
    }
    _said.push_back({_next_said++, l.does, sent.ticket, sent.ask, false, "", {}});
    if (_said.size() > most_said) _said.pop_front();
    return log(std::format("message {}: {}", _said.back().n, facts));
  }
  case What::Allow:
  case What::Deny:
  case What::Lift:
  case What::MaySay:
  case What::MayNotSay: {
    std::string words;
    const bool ok = _s->root_does(l.what, l.name, l.rule, by(), &words);
    log((ok ? "done: " : "NOT done: ") + l.does + (ok ? "" : "; " + words), !ok);
    return say(ok ? "said" : "trouble", words);
  }
  }
}

void Root::follow() {
  for (Said& s : _said) {
    if (!s.came.empty()) continue;
    const std::string n = std::to_string(s.n);
    if (!s.told) {
      const loom::SendOutcome o = _console->outcome(s.ticket);
      if (o.refused) {
        s.came = "it was refused: " + o.reason;
        if (s.ask) (void)_console->forget_ask(s.ask);
        log("message " + n + " was refused: " + o.reason, true);
        say("trouble", n + ": " + s.came);
        continue;
      }
      if (!o.delivered) continue;
      s.told = true;
      if (!s.ask) {
        s.came = "it was delivered";
        log("message " + n + " was delivered");
        say("said", n + ": delivered");
        continue;
      }
    }
    if (const auto came = _console->take_settled(s.ask)) {
      s.answer = came->value;
      s.came = came->ask_ended ? "no answer will come" : "it was answered with " + came->name;
      std::string words;
      for (const std::string& line : terminal::shown(came->value)) words += "\n" + line;
      log("message " + n + ": " + s.came + (came->name == "zen.Refused" ? ", which is a no" : ""));
      say("answer", n + ": " + s.came + words);
    }
  }
}

void Root::watch() {
  if (_watching.empty()) return;
  const std::vector<loom::TapEvent> all = _console->tap();
  const std::uint64_t before = _console->evicted().tap, end = before + all.size();
  const std::uint64_t from = std::max(_tapped, before);
  {
    std::uint64_t past = from - _tapped;
    const loom::WeaveId one = _watching == "*" ? loom::WeaveId{} : _s->named(_watching);
    std::string out;
    std::size_t shown = 0;
    for (std::uint64_t i = from; i < end; ++i) {
      const loom::TapEvent& e = all[std::size_t(i - before)];
      if (one.valid() && e.sender != one && e.target != one) continue;
      if (e.schema == "zengine.Picture" && _watching == "*" && e.kind == "Delivered") continue; // sixty a second from each piece
      if (++shown > most_watched) {
        ++past;
        continue;
      }
      out += std::format("{}{} -> {}  {}{}", out.empty() ? "" : "\n", e.sender.valid() ? _s->who_at(e.sender) : "the host", e.target.valid() ? _s->who_at(e.target) : "nobody", e.schema,
                         e.kind == "Delivered" ? "" : "  " + e.kind + (e.refusal.empty() ? "" : ": " + e.refusal));
    }
    if (past > 0) out += std::format("{}({} more were passed over)", out.empty() ? "" : "\n", past);
    if (!out.empty()) say("tap", out);
  }
  _tapped = end;
}

} // namespace living
