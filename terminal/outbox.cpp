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
#include <optional>

namespace terminal {

using zen::Kept;

namespace {
constexpr std::size_t most_rows = 500, most_words = 4000, most_choices = 8;
constexpr std::uintmax_t most_file = 8u << 20;

std::string text(const Kept& in, const char* name) {
  const Kept* v = in.find(name);
  if (!v || !v->as_text()) return {};
  return harmless(zen::detail::whole_text(v->as_text()->substr(0, most_words)));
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
            if (const std::string words = c.map() ? text(c, "words") : ""; !words.empty() && q.choices.size() < most_choices + 1) {
              q.choices.push_back(words);
              if (const Kept* would = c.find("would"); would && would->as_bool().value_or(false)) q.would = words;
            }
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
        q.id = "q" + std::to_string(q.n), q.answer = text(a, "answer"), q.answered = !text(a, "answered").empty(), q.done = !text(a, "done").empty();
        for (const Kept& c : list(a, "choices"))
          if (c.as_text() && !c.as_text()->empty() && q.choices.size() < most_choices) q.choices.push_back(harmless(zen::detail::whole_text(c.as_text()->substr(0, most_words))));
        if (!q.choices.empty()) q.choices.emplace_back(compare);
        const auto& asked = list(a, "asked");
        if (!asked.empty() && asked.back().as_text()) q.since = harmless(*asked.back().as_text());
        if (q.n > 0 && !q.ask.empty()) out.questions.push_back(std::move(q));
      });
    }
  }
  return out;
}

Outbox read_outbox(const std::filesystem::path& folder) {
  return outbox_of(whole(folder / "status.json").value_or(""), whole(folder / "questions.json").value_or(""));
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
std::string answer_of(const Question& q, std::size_t choice) {
  if (q.alert || choice >= q.choices.size()) return (q.n > 0 ? about_of(q) + ": " : "") + "seen";
  return q.n > 0 ? std::format("{}: {}) {}", about_of(q), char('a' + choice), q.choices[choice]) : q.choices[choice];
}

} // namespace terminal
