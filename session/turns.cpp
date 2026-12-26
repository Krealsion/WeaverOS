// The one lock over the shared session, at `living.lock`. Who holds it is told by who sent the ask,
// as this session knows its guests (space_of), never by the ask. It is kept in <home>/lock.json and
// written down in <home>/lock.log in kit/lock.py's own words ("took it", "gave it back", "took over
// the stale lock"), so what reads those files reads them as before, and lock.py works on the file
// alone while the session is down. The file is what holds: each ask reads it.

#include "participants.hpp"
#include "session.hpp"
#include "small.hpp"

#include <replace.hpp>
#include <zengine/kept.hpp>

#include <chrono>
#include <cmath>
#include <ctime>
#include <format>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace living {

namespace {
constexpr std::int64_t kMinutes = 20, kMostMinutes = 120, kStaleMinutes = 30;
constexpr double kUnseenSeconds = 15;

std::int64_t epoch() {
  return std::chrono::duration_cast<std::chrono::seconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

std::string local(std::int64_t at) {
  const std::time_t t = std::time_t(at);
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

/// lock.py's "since", read as a time; 0 when it does not read.
std::int64_t epoch_of(const std::string& text) {
  std::tm tm{};
  std::istringstream in(text);
  in >> std::get_time(&tm, "%Y-%m-%d %H:%M:%S");
  if (in.fail()) return 0;
  tm.tm_isdst = -1;
  return std::int64_t(std::mktime(&tm));
}

struct Holding {
  std::string who, since, why, until;
  std::int64_t since_at = 0, until_at = 0;
  bool while_connected = false;
  bool held() const { return !who.empty(); }
  double minutes(std::int64_t now) const { return double(now - since_at) / 60; }
};

std::string text_in(const zen::Kept& k, const char* name) {
  const zen::Kept* v = k.find(name);
  return v && v->as_text() ? *v->as_text() : std::string();
}

std::int64_t whole_in(const zen::Kept& k, const char* name) {
  const zen::Kept* v = k.find(name);
  if (!v) return 0;
  if (auto w = v->as_whole()) return *w;
  if (auto n = v->as_number()) return std::int64_t(*n);
  return 0;
}

Holding read_lock(const fs::path& home) {
  Holding h;
  std::ifstream in(home / "lock.json", std::ios::binary);
  if (!in) return h;
  std::stringstream bytes;
  bytes << in.rdbuf();
  const auto k = zen::Kept::from_text(bytes.str());
  if (!k) return Holding{"?", "?", "lock.json cannot be read"};
  h.who = text_in(*k, "who"), h.since = text_in(*k, "since"), h.why = text_in(*k, "why");
  h.until = text_in(*k, "until");
  h.since_at = whole_in(*k, "since_at");
  if (h.since_at == 0) h.since_at = epoch_of(h.since);
  h.until_at = whole_in(*k, "until_at");
  if (const zen::Kept* c = k->find("while_connected"))
    h.while_connected = c->as_bool().value_or(false);
  return h;
}

bool write_lock(const fs::path& home, const Holding& h, std::string* words) {
  zen::Kept k(zen::Kept::Map{});
  k["who"] = h.who, k["since"] = h.since, k["why"] = h.why, k["until"] = h.until;
  k["since_at"] = h.since_at, k["until_at"] = h.until_at;
  k["while_connected"] = h.while_connected, k["by"] = "living.lock";
  const fs::path next = home / "lock.json.next";
  {
    std::ofstream out(next, std::ios::binary | std::ios::trunc);
    out << k.to_text();
    if (!out.flush()) return *words = "the lock could not be written", false;
  }
  std::error_code e;
  if (!replaced([&] { return fs::rename(next, home / "lock.json", e), !e; }))
    return *words = "the lock could not be kept: " + e.message(), false;
  return true;
}

void write_down(const fs::path& home, const std::string& words) {
  std::ofstream log(home / "lock.log", std::ios::binary | std::ios::app);
  log << local(epoch()) << " " << words << "\n";
}

std::string describe(const Holding& h, std::int64_t now) {
  return std::format("{} since {} ({:.0f} min): {}", h.who, h.since, h.minutes(now),
                     h.why.empty() ? "no why given" : h.why);
}

turns::Lock said(const Holding& h, std::int64_t tag, bool ok, std::string words) {
  return turns::Lock{tag, ok, h.who, h.since, h.why, h.until, std::move(words)};
}

template <class T>
void respond(loom::Mail& mail, const std::string& kind, const T& t) {
  if (kind == "guests") (void)mail.answer(t);
  else (void)mail.reply(t);
}

constexpr const char* unknown =
    "the lock is held by this session's guests, pieces and weaves, and it does not know who "
    "you are";
} // namespace

turns::Lock Session::lock_take(const std::string& who, const turns::Take& m) {
  const fs::path& home = _options.home;
  const std::int64_t now = epoch();
  const std::int64_t minutes = std::clamp<std::int64_t>(m.minutes > 0 ? m.minutes : kMinutes, 1,
                                                        kMostMinutes);
  Holding h = read_lock(home);
  std::string words;
  if (h.held() && same_name(h.who, who)) {
    h.who = who, h.until_at = now + minutes * 60, h.until = local(h.until_at);
    h.while_connected = m.while_connected;
    if (!write_lock(home, h, &words)) return said(h, m.tag, false, words);
    return said(h, m.tag, true, "you hold it already: " + describe(h, now) + "; until " + h.until);
  }
  const bool stale = h.held() && h.until_at == 0 && h.minutes(now) >= kStaleMinutes;
  if (h.held() && !(m.take_over && stale)) {
    return said(h, m.tag, false,
                std::format("lock: held by {}.{}", describe(h, now),
                            stale ? " It is stale; --take-over takes it." : ""));
  }
  const Holding before = h;
  const std::string why = short_of(m.why, 1000);
  h = Holding{who, local(now), why, "", now, now + minutes * 60, m.while_connected};
  h.until = local(h.until_at);
  if (!write_lock(home, h, &words)) return said(before, m.tag, false, words);
  _holder_unseen = 0;
  if (before.held()) {
    write_down(home, std::format("{} took over the stale lock of {}; now: {}", who,
                                 describe(before, now), why));
    return said(h, m.tag, true, "taken over from " + before.who);
  }
  write_down(home, std::format("{} took it: {}", who, why));
  return said(h, m.tag, true, std::format("taken: {}, {} (until {}{})", who, why, h.until,
                                         m.while_connected ? ", or while you are connected" : ""));
}

turns::Lock Session::lock_give(const std::string& who, std::int64_t tag) {
  const fs::path& home = _options.home;
  const std::int64_t now = epoch();
  const Holding h = read_lock(home);
  if (!h.held()) return said(h, tag, false, "lock: nobody holds it");
  if (!same_name(h.who, who))
    return said(h, tag, false, "lock: it is not yours; it is held by " + describe(h, now));
  std::error_code e;
  fs::remove(home / "lock.json", e);
  if (e) return said(h, tag, false, "the lock could not be given back: " + e.message());
  write_down(home, std::format("{} gave it back after {:.0f} min", who, h.minutes(now)));
  return said(Holding{}, tag, true, "given back");
}

turns::Lock Session::lock_look(std::int64_t tag) {
  const Holding h = read_lock(_options.home);
  return said(h, tag, true, h.held() ? "held by " + describe(h, epoch()) : "free");
}

void Session::lock_turn(double seconds) {
  _lock_looked += seconds;
  if (_lock_looked < 1) return;
  const double gone = _lock_looked;
  _lock_looked = 0;
  const fs::path& home = _options.home;
  const Holding h = read_lock(home);
  if (!h.held() || h.who == "?") return (void)(_holder_unseen = 0);
  const std::int64_t now = epoch();
  std::string why;
  if (h.until_at > 0 && now >= h.until_at) {
    why = "its time ran out";
  } else if (h.while_connected) {
    bool seen = false;
    if (_door)
      for (const loom::Connection& c : _door->connections())
        if (same_name(c.established_name, h.who)) seen = true;
    _holder_unseen = seen ? 0 : _holder_unseen + gone;
    if (_holder_unseen >= kUnseenSeconds) why = "its holder's connection went";
  }
  if (why.empty()) return;
  std::error_code e;
  fs::remove(home / "lock.json", e);
  if (e) return;
  _holder_unseen = 0;
  // lock.py's words, so whatever follows lock.log reads a give.
  write_down(home, std::format("{} gave it back after {:.0f} min ({}; the session freed it)", h.who,
                               h.minutes(now), why));
  note("", std::format("the lock of {} is freed: {}", h.who, why), false);
}

void Turns::on(const turns::Take& m, loom::Mail& mail) {
  std::string kind, name, writer;
  if (!_s->space_of(mail.sender(), &kind, &name, &writer))
    return (void)mail.reply(turns::Lock{m.tag, false, "", "", "", "", unknown});
  respond(mail, kind, _s->lock_take(name, m));
}

void Turns::on(const turns::Give& m, loom::Mail& mail) {
  std::string kind, name, writer;
  if (!_s->space_of(mail.sender(), &kind, &name, &writer))
    return (void)mail.reply(turns::Lock{m.tag, false, "", "", "", "", unknown});
  respond(mail, kind, _s->lock_give(name, m.tag));
}

void Turns::on(const turns::Look& m, loom::Mail& mail) {
  std::string kind, name, writer;
  if (!_s->space_of(mail.sender(), &kind, &name, &writer))
    return (void)mail.reply(turns::Lock{m.tag, false, "", "", "", "", unknown});
  respond(mail, kind, _s->lock_look(m.tag));
}

} // namespace living
