#include "alerts.hpp"
#include "line_words.hpp"

#include <algorithm>
#include <cmath>
#include <format>

namespace terminal {

std::vector<std::string> who_may_call(const std::string& option, const std::string& prose_to) {
  std::vector<std::string> out;
  std::string name;
  for (const char c : option + ",")
    if (c != ',' && c != ' ' && c != '\t') name += c;
    else if (!name.empty()) out.push_back(small(std::exchange(name, {})));
  if (out.empty() && !prose_to.empty()) out.push_back(small(prose_to));
  if (std::ranges::find(out, "nobody") != out.end()) out.clear();
  return out;
}

std::string calls(const std::vector<Alert>& all) {
  if (all.empty()) return {};
  std::vector<std::string> names;
  for (const Alert& a : all)
    if (std::ranges::none_of(names, [&](const std::string& n) { return small(n) == small(a.from); })) names.push_back(a.from);
  std::string who;
  for (std::size_t i = 0; i < names.size() && i < 2; ++i) who += (i ? ", " : "") + harmless(names[i]);
  if (names.size() > 2) who += std::format(" and {} more", names.size() - 2);
  return std::format("{} {} \xc2\xb7 {}", all.size(), all.size() == 1 ? "alert" : "alerts", who);
}

std::string call_in_a_row(const std::string& text, std::size_t most) {
  std::string row;
  for (const char c : text)
    if (c != '\n' && c != '\r' && c != '\t' && c != ' ') row += c;
    else if (!row.empty() && row.back() != ' ') row += ' ';
  if (row.ends_with(' ')) row.pop_back();
  std::size_t at = 0, letters = 0;
  for (; at < row.size(); ++at)
    if ((std::uint8_t(row[at]) & 0xC0) != 0x80 && ++letters > most) break;
  return harmless(row.substr(0, at)) + (at < row.size() ? "\xe2\x80\xa6" : "");
}

double Pulse::at(Clock::time_point now) {
  if (now - _from >= each) _from = now, _up = !_up;
  const double gone = std::clamp(std::chrono::duration<double>(now - _from) / std::chrono::duration<double>(glides), 0.0, 1.0);
  const double way = std::floor(gone * pictures) / pictures;
  return _up ? way : 1 - way;
}

} // namespace terminal
