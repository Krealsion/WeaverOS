#include "outbox.hpp"
#include "line_words.hpp"

#include <zengine/kept.hpp>
#include <zengine/words.hpp>

#include <algorithm>
#include <chrono>
#include <ctime>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <string_view>

namespace terminal {

using zen::Kept;

namespace {
constexpr std::size_t most_rows = 500, most_words = 4000, most_choices = 8, most_said = 200, most_about = 40;
constexpr std::uintmax_t most_file = 8u << 20;

std::string text(const Kept& in, const char* name, bool lines = false) {
  const Kept* v = in.find(name);
  if (!v || !v->as_text()) return {};
  return harmless(zen::detail::whole_text(v->as_text()->substr(0, most_words)), lines);
}
const Kept::List& list(const Kept& in, const char* name) {
  static const Kept::List none;
  const Kept* v = in.find(name);
  return v && v->list() ? *v->list() : none;
}
/// The last so many of them.
template <class F>
void each(const Kept::List& all, F what) {
  for (std::size_t i = all.size() > most_rows ? all.size() - most_rows : 0; i < all.size(); ++i)
    if (all[i].map()) what(all[i]);
}
/// "The realm: should it have an end?" is about the realm. A beginning that is long, or has a sign in it, is part of what is asked.
std::string subject_of(const std::string& ask) {
  const std::size_t at = ask.find_first_of(":?.,");
  if (at == std::string::npos || at < 2 || at > 24 || ask[at] != ':' || ask[0] == ' ' || at + 2 >= ask.size() || ask[at + 1] != ' ' || ask[at + 2] == ' ') return {};
  return trimmed(ask.substr(0, at));
}
std::string without(const std::string& about, const std::string& ask) {
  if (about.empty() || ask.size() < about.size() + 2 || ask[about.size()] != ':' || small(ask.substr(0, about.size())) != small(about)) return ask;
  std::string out = trimmed(ask.substr(about.size() + 1));
  if (out.empty()) return ask;
  if (out[0] >= 'a' && out[0] <= 'z') out[0] = char(out[0] - 'a' + 'A');
  return out;
}
/// Its subject and its talk, from the fields for them, or from the others where the file has none of these.
void tell(const Kept& in, Question& q, const std::string& who) {
  q.about = in.find("about") ? trimmed(text(in, "about")) : subject_of(q.ask);
  q.bare = without(q.about, q.ask);
  if (q.about.size() > most_about) q.about = zen::detail::whole_text(q.about.substr(0, most_about)) + "\xe2\x80\xa6";
  const Kept* after = in.find("after");
  q.after = after ? after->as_whole().value_or(0) : 0;
  if (q.after < 0 || q.after >= q.n) q.after = 0; // what raised it was there before it: so no talk goes round in a ring
  const auto& said = list(in, "talk");
  for (std::size_t i = 0; i < said.size(); ++i) {
    if (!said[i].map()) continue;
    Remark r;
    const std::string kind = text(said[i], "kind"), by = text(said[i], "who");
    using Kind = Remark::Kind;
    r.kind = kind == "asks" ? Kind::Asks : kind == "answers" ? Kind::Answers : kind == "did" ? Kind::Did : kind == "shows" ? Kind::Shows : Kind::Says;
    r.mine = by.empty() ? r.kind == Kind::Answers : small(by) != small(who.empty() ? "vision" : who);
    r.words = text(said[i], "words", true), r.at = text(said[i], "at"), r.with = text(said[i], "with");
    if (r.kind == Kind::Asks && !r.mine) r.words = without(q.about, r.words);
    if (trimmed(r.words).empty() && r.with.empty()) continue;
    q.mine += r.mine, q.talk.push_back(std::move(r));
  }
  if (q.talk.size() > most_said) q.talk.erase(q.talk.begin(), q.talk.end() - most_said);
  q.told = !q.talk.empty();
  if (q.told) return;
  q.mine = !q.answer.empty();
  q.talk.push_back({Remark::Kind::Asks, false, q.bare, q.since, {}});
  if (!q.answer.empty()) q.talk.push_back({Remark::Kind::Answers, true, q.answer, text(in, "answered"), {}});
  if (const std::string came = text(in, "came", true); q.done && !came.empty()) q.talk.push_back({Remark::Kind::Did, false, came, q.over, {}});
}
std::optional<std::string> whole(const std::filesystem::path& file) {
  std::error_code none;
  if (const auto size = std::filesystem::file_size(file, none); none || size > most_file) return std::nullopt;
  std::ifstream in(file, std::ios::binary);
  if (!in) return std::nullopt;
  std::string all(std::istreambuf_iterator<char>(in), {});
  return all.starts_with("\xef\xbb\xbf") ? all.substr(3) : all;
}
} // namespace

Outbox outbox_of(const std::string& status, const std::string& questions) {
  Outbox out;
  if (!status.empty()) {
    const auto all = Kept::from_text(status);
    if (!all || !all->map()) out.wrong = "status.json cannot be read";
    else {
      out.there = true, out.who = text(*all, "who");
      if (!good_name(out.who)) out.who.clear();
      if (const Kept* now = all->find("now"); now && now->map()) out.now = text(*now, "words"), out.now_since = text(*now, "since");
      for (const Kept& each_next : list(*all, "next"))
        if (each_next.as_text() && out.next.size() < 10) out.next.push_back(harmless(zen::detail::whole_text(each_next.as_text()->substr(0, most_words))));
      each(list(*all, "agents"), [&](const Kept& a) {
        Worker w{text(a, "name"), text(a, "job"), text(a, "state"), text(a, "since"), text(a, "words")};
        if (!w.name.empty()) out.workers.push_back(std::move(w));
      });
      if (questions.empty())
        each(list(*all, "asks"), [&](const Kept& a) {
          Question q;
          q.id = text(a, "id"), q.ask = text(a, "words"), q.why = text(a, "why"), q.since = text(a, "since"), q.blocks = text(a, "blocks");
          for (const Kept& c : list(a, "choices"))
            if (const std::string words = c.map() ? text(c, "words") : ""; !words.empty() && q.choices.size() < most_choices) {
              q.choices.push_back(words);
              if (const Kept* would = c.find("would"); would && would->as_bool().value_or(false)) q.would = words;
            }
          tell(a, q, out.who);
          if (!q.id.empty() && !q.ask.empty()) out.questions.push_back(std::move(q));
        });
    }
  }
  if (!questions.empty()) {
    const auto all = Kept::from_text(questions);
    if (!all || !all->map()) out.wrong += (out.wrong.empty() ? "" : "; ") + std::string("questions.json cannot be read");
    else {
      out.there = true;
      each(list(*all, "all"), [&](const Kept& a) {
        Question q;
        const Kept* n = a.find("n");
        q.n = n ? n->as_whole().value_or(0) : 0;
        q.ask = text(a, "ask"), q.why = text(a, "why"), q.alert = text(a, "kind") == "alert", q.blocks = text(a, "blocks"), q.would = text(a, "would");
        q.id = "q" + std::to_string(q.n), q.answer = text(a, "answer", true), q.answered = !text(a, "answered").empty(), q.says_answered = a.find("answered") != nullptr, q.over = text(a, "done"), q.done = !q.over.empty();
        for (const Kept& c : list(a, "choices"))
          if (c.as_text() && !c.as_text()->empty() && q.choices.size() < most_choices) q.choices.push_back(harmless(zen::detail::whole_text(c.as_text()->substr(0, most_words))));
        if (!q.choices.empty() && q.choices.size() < most_choices) q.choices.emplace_back(compare); // `i` is for one's own words
        const auto& asked = list(a, "asked");
        if (!asked.empty() && asked.back().as_text()) q.since = harmless(*asked.back().as_text());
        tell(a, q, out.who);
        if (q.n > 0 && !q.ask.empty()) out.questions.push_back(std::move(q));
      });
    }
  }
  return out;
}

Outbox read_outbox(const std::filesystem::path& folder) {
  return outbox_of(whole(folder / "status.json").value_or(""), whole(folder / "questions.json").value_or(""));
}

Turn Question::turn() const {
  if (talk.empty()) return done ? Turn::Nobodys : answered ? Turn::Theirs : Turn::Yours;
  const Remark& last = talk.back();
  if (done) return last.mine && moment_of(last.at) > moment_of(over) ? Turn::Theirs : Turn::Nobodys;
  if (taken_back()) return last.mine && trimmed(last.words).ends_with('?') ? Turn::Theirs : Turn::Yours;
  if (last.mine) return Turn::Theirs;
  if (!told) return answered ? Turn::Theirs : Turn::Yours;
  if (last.kind == Remark::Kind::Did) return Turn::Nobodys;
  for (auto r = talk.rbegin(); r != talk.rend(); ++r) {
    if (r->mine && r->kind == Remark::Kind::Answers) return Turn::Nobodys;
    if (!r->mine && r->kind == Remark::Kind::Asks) return Turn::Yours;
  }
  return Turn::Nobodys;
}

bool Question::taken_back() const {
  if (done || answered || !told || !says_answered) return false;
  bool said = false;
  for (auto r = talk.rbegin(); r != talk.rend(); ++r) {
    if (r->mine && r->kind == Remark::Kind::Answers) return said;
    if (!r->mine && r->kind == Remark::Kind::Asks) return false;
    said |= r->mine;
  }
  return false;
}
bool Question::open() const {
  if (done || (!told && answered)) return false;
  if (taken_back()) return true;
  for (auto r = talk.rbegin(); r != talk.rend(); ++r) {
    if (r->mine ? r->kind == Remark::Kind::Answers : r->kind == Remark::Kind::Did) return false;
    if (!r->mine && r->kind == Remark::Kind::Asks) return true;
  }
  return talk.empty();
}

std::vector<std::vector<std::size_t>> talks_of(const std::vector<Question>& all) {
  std::vector<std::vector<std::size_t>> out;
  std::vector<std::size_t> by_time(all.size());
  for (std::size_t i = 0; i < all.size(); ++i) by_time[i] = i;
  std::ranges::stable_sort(by_time, {}, [&](std::size_t i) { return all[i].n; });
  std::map<std::int64_t, std::size_t> where; // in which of them a number stands
  for (const std::size_t i : by_time) {
    const Question& q = all[i];
    const auto up = q.after > 0 ? where.find(q.after) : where.end();
    const std::size_t to = up == where.end() ? out.size() : up->second;
    if (to == out.size()) out.emplace_back();
    out[to].push_back(i);
    if (q.n > 0) where.emplace(q.n, to);
  }
  return out;
}

std::string bare_words(const std::string& words) {
  std::size_t at = 0;
  if (words.size() > 1 && words[0] == 'q' && words[1] >= '0' && words[1] <= '9') {
    std::size_t end = 1;
    while (end < words.size() && words[end] >= '0' && words[end] <= '9') ++end;
    for (const std::string_view how : {": ", " says: ", " instead: ", " back: "})
      if (words.compare(end, how.size(), how) == 0) at = end + how.size();
  }
  if (words.size() > at + 2 && words[at] >= 'a' && words[at] <= 'i' && words[at + 1] == ')' && words[at + 2] == ' ') at += 3;
  const std::string out = trimmed(words.substr(at));
  return out.empty() && at > 0 ? not_answered : out;
}

std::vector<bool> heard_of(const Question& q, const std::vector<const Sent*>& sent) {
  std::vector<bool> out(sent.size(), false);
  const auto plain = [](const std::string& s) {
    std::string t;
    for (const char c : harmless(s, true))
      if (c != ' ' && c != '\n') t += c;
    return small(t.substr(0, most_words / 2));
  };
  struct Mine {
    int at = 0; ///< the how manieth it is of all that the person said to it
    std::string words;
    bool used = false;
  };
  std::vector<Mine> mine;
  int at = q.mine - int(std::ranges::count(q.talk, true, &Remark::mine));
  for (const Remark& r : q.talk)
    if (r.mine) mine.push_back({at++, plain(r.words)});
  for (std::size_t i = 0; i < sent.size(); ++i) {
    const std::string words = plain(bare_words(sent[i]->words));
    if (q.done && q.over != sent[i]->over) out[i] = true; // closed since then
    if (sent[i]->had < 0 && q.mine > 0) out[i] = true;    // of a terminal that did not count yet
    if (!q.told && q.answered && q.mine == 0) out[i] = true; // and answered, though it does not say how
    const bool next = std::ranges::all_of(out.begin(), out.begin() + std::ptrdiff_t(i), [](bool is) { return is; }); // nothing said before it is still to be heard
    if (next && !q.talk.empty() && q.talk.back().mine && plain(q.talk.back().words) == words) out[i] = true; // the same once more is written down once
    for (Mine& m : mine)
      if (m.at >= sent[i]->had && m.words == words) out[i] = m.used = true;
  }
  // Who hears it may write down the sense of it: one that came since then is it.
  for (std::size_t i = 0; i < sent.size(); ++i)
    for (Mine& m : mine)
      if (!out[i] && !m.used && m.at >= sent[i]->had) out[i] = m.used = true;
  return out;
}

std::int64_t moment_of(const std::string& words) {
  // Its numbers, one after the other, whatever parts them: the seventh and on are how far that clock is from UTC.
  int at[8] = {}, n = 0;
  char sign = 0;
  for (std::size_t i = 0; i < words.size() && n < 8;) {
    if (words[i] < '0' || words[i] > '9') {
      if (n >= 6 && (words[i] == '+' || words[i] == '-')) sign = words[i];
      ++i;
      continue;
    }
    int is = 0, digits = 0;
    for (; i < words.size() && words[i] >= '0' && words[i] <= '9' && digits < 4; ++i, ++digits) is = is * 10 + words[i] - '0';
    at[n++] = is;
  }
  const auto [y, mo, d, h, mi, s, oh, om] = at;
  if (n < 5 || y < 1971 || y > 9000 || mo < 1 || mo > 12 || d < 1 || d > 31 || h > 24 || mi > 59) return 0;
  if (n == 8 && sign) {
    using namespace std::chrono;
    const auto day = sys_days(year(y) / month(unsigned(mo)) / std::chrono::day(unsigned(d)));
    const std::int64_t utc = duration_cast<seconds>(day.time_since_epoch()).count() + h * 3600 + mi * 60 + s;
    return utc - (sign == '-' ? -1 : 1) * (oh * 3600 + om * 60);
  }
  std::tm t{};
  t.tm_year = y - 1900, t.tm_mon = mo - 1, t.tm_mday = d, t.tm_hour = h, t.tm_min = mi, t.tm_sec = n >= 6 ? s : 0, t.tm_isdst = -1;
  return std::max<std::int64_t>(0, std::int64_t(std::mktime(&t)));
}

std::string ago(std::int64_t moment, std::int64_t now) {
  if (moment <= 0) return {};
  const std::int64_t gone = std::max<std::int64_t>(0, now - moment);
  return gone < 60 ? "now" : gone < 3600 ? std::format("{} min", gone / 60) : gone < 48 * 3600 ? std::format("{} h", gone / 3600) : std::format("{} d", gone / 86400);
}
std::string clock(std::int64_t moment, std::int64_t now) {
  if (moment <= 0) return {};
  const auto parts = [](std::int64_t m) {
    const std::time_t t = std::time_t(m);
    std::tm out{};
#if defined(_WIN32)
    ::localtime_s(&out, &t);
#else
    ::localtime_r(&t, &out);
#endif
    return out;
  };
  const std::tm a = parts(moment), b = parts(now);
  static constexpr const char* months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  return a.tm_yday == b.tm_yday && a.tm_year == b.tm_year ? std::format("{:02}:{:02}", a.tm_hour, a.tm_min) : std::format("{} {}", a.tm_mday, months[a.tm_mon]);
}

std::string about_of(const Question& q) { return q.n > 0 ? "q" + std::to_string(q.n) : q.id; }
std::string words_to(const Question& q, const std::string& words, const std::string& how) { return q.n > 0 ? about_of(q) + (how.empty() ? "" : " " + how) + ": " + words : words; }
std::string answer_of(const Question& q, std::size_t choice) {
  if (q.alert || choice >= q.choices.size()) return (q.n > 0 ? about_of(q) + ": " : "") + "seen";
  return q.n > 0 ? std::format("{}: {}) {}", about_of(q), char('a' + choice), q.choices[choice]) : q.choices[choice];
}

} // namespace terminal
