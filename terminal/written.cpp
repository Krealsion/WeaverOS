#include "written.hpp"
#include "line_words.hpp"
#include "outbox.hpp"

#include <algorithm>
#include <ctime>
#include <format>

namespace terminal {

namespace {
bool same_name(const std::string& a, const std::string& b) { return small(a) == small(b); }
/// The names in a letter's `to`, which stand between commas and spaces.
std::vector<std::string> names_in(const std::string& to) {
  std::vector<std::string> out;
  for (std::size_t at = 0; at < to.size();) {
    const std::size_t from = to.find_first_not_of(", ", at);
    if (from == std::string::npos) break;
    const std::size_t end = std::min(to.find_first_of(", ", from), to.size());
    out.push_back(to.substr(from, end - from)), at = end;
  }
  return out;
}
std::tm parts_of(std::int64_t moment) {
  const std::time_t t = std::time_t(moment);
  std::tm out{};
#if defined(_WIN32)
  ::localtime_s(&out, &t);
#else
  ::localtime_r(&t, &out);
#endif
  return out;
}
} // namespace

std::string other_in(const Written& w, const std::string& me) { return same_name(w.from, me) ? w.to : w.from; }

std::vector<const Written*> talk_of(const AllWritten& all, std::int64_t n, const std::string& me) {
  std::vector<const Written*> out;
  const auto is = all.find(n);
  if (is == all.end()) return out;
  const std::string about = is->second.about, other = other_in(is->second, me);
  for (const auto& [_, w] : all)
    if (about.empty() ? w.about.empty() && same_name(other_in(w, me), other) : same_name(w.about, about)) out.push_back(&w);
  return out;
}

std::vector<const Written*> letters_with(const AllWritten& all, const std::string& name, const std::string& about, const std::string& me) {
  std::vector<const Written*> out;
  for (auto w = all.rbegin(); w != all.rend(); ++w) {
    const Written& l = w->second;
    const auto to = names_in(l.to);
    const bool with = name.empty() || same_name(l.from, name) || (same_name(l.from, me) && std::ranges::any_of(to, [&](const std::string& each) { return same_name(each, name); }));
    if (with && (about.empty() || same_name(l.about, about))) out.push_back(&l);
  }
  return out;
}

const Written* last_to(const AllWritten& all, const std::string& name, const std::string& me) {
  for (auto w = all.rbegin(); w != all.rend(); ++w) {
    const Written& l = w->second;
    const auto to = names_in(l.to);
    if (!same_name(l.from, me) && (name.empty() || same_name(l.from, name)) && std::ranges::any_of(to, [&](const std::string& each) { return same_name(each, me) || small(each) == "all"; })) return &l;
  }
  return nullptr;
}

std::string whom_and_what(const Written& w, const std::string& me) {
  std::string out;
  const auto to = names_in(w.to);
  for (std::size_t i = 0; i < to.size(); ++i) out += (i == 0 ? "to " : i + 1 == to.size() ? " and " : ", ") + (same_name(to[i], me) ? "you" : to[i]);
  return out + (w.about.empty() ? "" : ", about " + w.about);
}

std::string told_when(const std::string& at, std::int64_t now) {
  const std::int64_t moment = moment_of(at);
  return moment <= 0 ? at : told_when(moment, now);
}
std::string told_when(std::int64_t moment, std::int64_t now) {
  static constexpr const char* months[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
  const std::tm a = parts_of(moment), b = parts_of(now), before = parts_of(now - (b.tm_hour + 12) * 3600); // at noon of the day before, whatever the clocks did in the night
  const auto same_day = [&](const std::tm& x) { return a.tm_year == x.tm_year && a.tm_yday == x.tm_yday; };
  const std::string clock = std::format("{:02}:{:02}", a.tm_hour, a.tm_min);
  if (same_day(b)) return "today, " + clock;
  if (same_day(before)) return "yesterday, " + clock;
  return std::format("{} {}{}, {}", a.tm_mday, months[std::clamp(a.tm_mon, 0, 11)], a.tm_year == b.tm_year ? "" : " " + std::to_string(a.tm_year + 1900), clock);
}

} // namespace terminal
