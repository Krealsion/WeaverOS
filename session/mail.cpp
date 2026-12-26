// The session's mail, at `living.mail`: letters between its guests, pieces and weaves. Who wrote a
// letter, and who is reading, is told by who sent the ask, as this session knows it (space_of),
// never by the ask; a sender it does not know is refused in words. That a letter was kept is
// published without its words; a weave is handed the letter only to bring it to someone who is no
// reader here, and its writer is told what came of it. core/mail says the shapes and keeps the
// letters on disk.

#include "participants.hpp"
#include "session.hpp"
#include "small.hpp"

#include <algorithm>
#include <ctime>
#include <format>

namespace living {

namespace {
/// A guest asks and waits for the answer to its ask; a piece or weave hears a reply.
template <class T>
void respond(loom::Mail& mail, const std::string& kind, const T& t) {
  if (kind == "guests") (void)mail.answer(t);
  else (void)mail.reply(t);
}

std::string now_text() {
  const std::time_t t = std::time(nullptr);
  std::tm tm{};
#if defined(_WIN32)
  localtime_s(&tm, &t);
#else
  localtime_r(&t, &tm);
#endif
  char out[32];
  std::strftime(out, sizeof out, "%Y-%m-%d %H:%M:%S", &tm);
  return out;
}

constexpr const char* unknown =
    "the mail is for this session's guests, pieces and weaves, and does not know who you are";
} // namespace

bool Session::here(const std::string& name) const {
  for (const auto& p : _pieces)
    if (same_name(p->name, name)) return true;
  for (const auto& w : _weaves)
    if (same_name(w->name, name)) return true;
  return std::ranges::any_of(connected(), [&](const auto& c) { return same_name(c.second, name); });
}

std::vector<std::pair<loom::WeaveId, std::string>> Session::connected() const {
  std::vector<std::pair<loom::WeaveId, std::string>> out;
  if (_door)
    for (const loom::Connection& c : _door->connections())
      if (!c.established_name.empty()) out.emplace_back(c.session, c.established_name);
  return out;
}

std::string Session::called(const std::string& name) const {
  if (same_name(name, "all")) return "all";
  if (const auto g = guest_named(name); g != _guests.end()) return g->first;
  for (const auto& p : _pieces)
    if (same_name(p->name, name)) return p->name;
  for (const auto& w : _weaves)
    if (same_name(w->name, name)) return w->name;
  for (const auto& [id, guest] : connected())
    if (same_name(guest, name)) return guest;
  return {};
}

std::string Session::addressed(const std::string& to, std::vector<std::string>* nobody) {
  read_guests(true);
  return mail::with_names(to, [&](const std::string& name) {
    const std::string here = called(name);
    if (here.empty() && std::ranges::find(*nobody, name) == nobody->end()) nobody->push_back(name);
    return here.empty() ? name : here;
  });
}

void Mail::on(const mail::Post& m, loom::Mail& mail) { keep(m, false, mail); }
void Mail::on(const mail::PostAlert& m, loom::Mail& mail) { keep({m.to, m.about, m.text, m.tag}, true, mail); }

void Mail::on(const mail::LookAlerts& m, loom::Mail& mail) {
  std::string kind, name, writer;
  if (!_s->space_of(mail.sender(), &kind, &name, &writer)) return (void)mail.reply(mail::Alerts{m.tag, {}, unknown});
  if (m.hears && kind == "guests") {
    const auto here = _s->connected();
    std::erase_if(_hears_alerts, [&](std::uint64_t id) { return std::ranges::none_of(here, [&](const auto& c) { return c.first.value == id; }); });
    _hears_alerts.insert(mail.sender().value);
  }
  respond(mail, kind, _s->post_office().alerts(name, m.tag));
}

template <class M> void Mail::tell_of_alert(const std::vector<std::string>& names, const M& m, loom::Mail& mail) {
  for (const auto& [id, who] : _s->connected())
    if (_hears_alerts.contains(id.value) && std::ranges::any_of(names, [&](const std::string& each) { return same_name(each, who); })) (void)mail.as_role(mail::role).send(id, m);
}

void Mail::on(const mail::SeeAlert& m, loom::Mail& mail) {
  std::string kind, name, writer, words;
  if (!_s->space_of(mail.sender(), &kind, &name, &writer)) return (void)mail.reply(mail::Posted{m.tag, 0, false, unknown});
  const std::string at = now_text();
  bool first = false;
  const std::string from = _s->post_office().see(name, m.n, at, &words, &first);
  respond(mail, kind, mail::Posted{m.tag, from.empty() ? 0 : m.n, !from.empty(), from.empty() ? words : std::format("{} hears that you have seen it", from)});
  if (first) tell_of_alert({from, name}, mail::AlertSeen{m.n, name, at}, mail);
}

void Mail::keep(const mail::Post& m, bool alert, loom::Mail& mail) {
  std::string kind, name, writer, words;
  if (!_s->space_of(mail.sender(), &kind, &name, &writer))
    return (void)mail.reply(mail::Posted{m.tag, 0, false, unknown});
  Telling t{.tag = m.tag, .alert = alert, .from = name};
  t.to = m.to.size() > mail::PostOffice::kAround ? m.to : _s->addressed(m.to, &t.nobody); // more is refused, and not read first
  const std::int64_t n = _s->post_office().post(name, {t.to, m.about, m.text, m.tag}, now_text(), &words, alert);
  if (n == 0) return respond(mail, kind, mail::Posted{m.tag, 0, false, words});
  // Those who listen hear of it now.
  for (const auto& [id, reader] : _s->connected()) {
    const auto names = mail::names_in(t.to);
    const bool theirs = std::ranges::any_of(names, [&](const std::string& who) { return who == reader || who == "all"; });
    if (theirs && reader != name && _listening.contains(id.value))
      (void)mail.as_role(mail::role).send(id, mail::Arrived{n, name, m.about, m.text, kind == "guests" && _s->is_person(name)});
  }
  if (alert) tell_of_alert(mail::names_in(t.to), mail::AlertCame{n, name, m.text}, mail);
  const mail::Kept kept{n, name, t.to, m.about};
  if (mail.as_role(mail::role).publish(kept).recipients == 0)
    return respond(mail, kind, told(n, t));
  if (kind == "guests") t.answer = mail.defer_answer();
  t.reply_to = mail.reply_to().valid() ? mail.reply_to() : mail.sender();
  t.correlation = mail.correlation();
  _telling[n] = std::move(t);
  (void)mail.send(self_, Settle{n});
}

void Mail::on(const mail::Hand& m, loom::Mail& mail) {
  std::string kind, name, writer;
  const bool known = _s->space_of(mail.sender(), &kind, &name, &writer);
  const auto say = [&](const mail::Handed& h) {
    if (kind == "guests") (void)mail.answer(h);
    else (void)mail.as_role(mail::role).send(mail.sender(), h);
  };
  const auto refuse = [&](std::string words) { say({false, {.n = m.n}, std::move(words)}); };
  if (!known || kind != "weaves")
    return refuse("a letter is handed to a weave of this session alone");
  const mail::Letter* l = _s->post_office().letter(m.n);
  if (!l) return refuse(std::format("there is no letter {}", m.n));
  const auto names = mail::names_in(l->to);
  if (std::ranges::all_of(names, [&](const std::string& who) { return _s->reads(who); }))
    return refuse(std::format("letter {} is for its readers: everyone it names reads mail here",
                              m.n));
  say({true, *l, ""});
}

void Mail::on(const mail::Taken& m, loom::Mail& mail) {
  std::string kind, name, writer;
  if (!_s->space_of(mail.sender(), &kind, &name, &writer) || kind != "weaves") return;
  const auto t = _telling.find(m.n);
  if (t == _telling.end() || _s->reads(m.who)) return;
  const auto names = mail::names_in(t->second.to);
  if (std::ranges::any_of(names, [&](const std::string& who) { return same_name(who, m.who); })) t->second.taken.push_back(m);
}

void Mail::on(const mail::Listen& m, loom::Mail& mail) {
  std::string kind, name, writer;
  if (!_s->space_of(mail.sender(), &kind, &name, &writer) || kind != "guests")
    return (void)mail.reply(mail::Listening{m.tag, 0, false, "letters are told of as they come to guests alone"});
  const auto here = _s->connected();
  std::erase_if(_listening, [&](const auto& l) { return std::ranges::none_of(here, [&](const auto& c) { return c.first.value == l.first; }); });
  _listening[mail.sender().value] = m.wakes;
  (void)mail.answer(mail::Listening{m.tag, std::int64_t(_s->post_office().unread(name, 0).letters.size()), true, "you hear of each letter for you as it comes"});
}

void Mail::on(const Settle& m, loom::Mail& mail) {
  if (mail.sender() != self_) return;
  if (m.rounds > 0) return (void)mail.send(self_, Settle{m.n, m.rounds - 1});
  const auto found = _telling.find(m.n);
  if (found == _telling.end()) return;
  const Telling t = std::move(found->second);
  _telling.erase(found);
  const mail::Posted posted = told(m.n, t);
  if (t.answer.valid()) (void)loom::answer_deferred(t.answer, mail, posted);
  else (void)mail.send(t.reply_to, posted, t.correlation);
}

mail::Posted Mail::told(std::int64_t n, const Telling& t) const {
  std::string words = std::format("letter {} kept{}", n, t.alert ? ", as an alert; `alerts` says when it was seen" : "");
  // Who it names that is not here now, and was not brought it, finds it when they look.
  std::string nobody, away, asleep, woken;
  const auto connected = _s->connected();
  for (const std::string& who : mail::names_in(t.to)) {
    const bool brought = std::ranges::any_of(
        t.taken, [&](const mail::Taken& each) { return same_name(each.who, who); });
    if (std::ranges::find(t.nobody, who) != t.nobody.end()) {
      if (!brought) nobody += (nobody.empty() ? "'" : ", '") + who + "'";
    } else if (who != "all" && who != t.from && !brought && !_s->here(who))
      away += (away.empty() ? "" : ", ") + who;
    else if (!brought && std::ranges::any_of(connected, [&](const auto& c) { return c.second == who; }) && who != t.from) {
      const bool wakes = std::ranges::any_of(connected, [&](const auto& c) { return c.second == who && _listening.contains(c.first.value) && _listening.at(c.first.value); });
      std::string& among = wakes ? woken : asleep;
      among += (among.empty() ? "" : ", ") + who;
    }
  }
  if (!nobody.empty()) words += ", but nobody here is called " + nobody + ", so nobody reads that until somebody is (the guests: " + _s->guest_names() + ")";
  if (!woken.empty()) words += "; it wakes " + woken;
  if (!asleep.empty()) words += "; connected, and reads it when they next look: " + asleep;
  if (!away.empty()) words += "; not here now, it waits for them: " + away;
  for (const mail::Taken& each : t.taken) words += ", and " + each.words;
  return {t.tag, n, true, words};
}

void Mail::on(const mail::Unread& m, loom::Mail& mail) {
  std::string kind, name, writer;
  if (!_s->space_of(mail.sender(), &kind, &name, &writer))
    return (void)mail.reply(mail::Letters{m.tag, 0, {}, unknown});
  respond(mail, kind, _s->post_office().unread(name, m.tag));
}

void Mail::on(const mail::Take& m, loom::Mail& mail) {
  std::string kind, name, writer;
  if (!_s->space_of(mail.sender(), &kind, &name, &writer))
    return (void)mail.reply(mail::Letters{m.tag, m.since, {}, unknown});
  respond(mail, kind, _s->post_office().take(name, m));
}

} // namespace living
