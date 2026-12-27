#include "newer.hpp"
#include "line_words.hpp"

#include <zengine/kept.hpp>

#include <algorithm>
#include <tuple>

namespace terminal {

namespace {
constexpr std::size_t most_rows = 60;
std::string text(const zen::Kept& k, const char* name) {
  const zen::Kept* is = k.find(name);
  return is && is->as_text() ? harmless(*is->as_text()) : std::string{};
}
std::int64_t whole(const zen::Kept& k, const char* name) {
  const zen::Kept* is = k.find(name);
  return is ? std::int64_t(is->as_number().value_or(0)) : 0;
}
std::size_t letters(const std::string& s) {
  return std::size_t(std::ranges::count_if(s, [](char c) { return (std::uint8_t(c) & 0xC0) != 0x80; }));
}
} // namespace

std::optional<Newer> newer_of(const std::string& row) {
  const auto k = zen::Kept::from_text(row);
  if (!k || !k->map()) return std::nullopt;
  Newer n;
  n.place = text(*k, "place"), n.name = text(*k, "name"), n.commit = text(*k, "commit"), n.version = text(*k, "version"), n.branch = text(*k, "branch");
  n.words = text(*k, "words"), n.why_not = text(*k, "why_not"), n.whose = text(*k, "whose"), n.at = whole(*k, "at"), n.commits = int(whole(*k, "commits"));
  const std::string state = text(*k, "state");
  if (n.place == "here") n.state = Newer::State::Here;
  else if (state == "newer") n.state = Newer::State::Newer;
  else if (state == "same") n.state = Newer::State::Same;
  else if (state == "none") n.state = Newer::State::None;
  else if (state == "trouble") n.state = Newer::State::Trouble;
  else if (state == "back") n.state = Newer::State::Back;
  else return std::nullopt;
  if (n.place.empty()) return std::nullopt;
  if (const zen::Kept* all = k->find("new"); all && all->list())
    for (const zen::Kept& each : *all->list())
      if (const auto* its = each.list(); its && its->size() >= 2 && (*its)[0].as_text() && (*its)[1].as_text() && n.all.size() < most_rows)
        n.all.push_back({*(*its)[0].as_text() == "head", harmless(*(*its)[1].as_text()), its->size() > 2 && (*its)[2].as_text() ? harmless(*(*its)[2].as_text()) : std::string{}});
  return n;
}

void put_in_order(std::vector<Newer>& all) {
  std::ranges::stable_sort(all, {}, [](const Newer& n) {
    using enum Newer::State;
    return std::tuple(n.state == Newer ? 0 : n.state == Back ? 2 : 1, n.state == Newer ? -n.at : 0);
  });
}

std::string in_short(const Newer& n, std::size_t most) {
  std::string out;
  for (const Newer::Said& each : n.all) {
    if (each.head) continue;
    const std::string more = (out.empty() ? "" : "  \xc2\xb7  ") + each.words;
    if (!out.empty() && letters(out) + letters(more) > most) break;
    out += more;
  }
  return n.state == Newer::State::Newer && n.place != "folder" && !out.empty() ? out : n.words;
}

std::vector<Newer::Said> changes_since(const std::string& page, const std::function<bool(const std::string&)>& later) {
  static constexpr const char* kinds[] = {"New", "Better", "Mended"};
  std::vector<Newer::Said> of[std::size(kinds)];
  bool in = false; // a version that is later
  std::size_t kind = std::size(kinds);
  for (std::size_t at = 0; at < page.size();) {
    const std::size_t end = std::min(page.find('\n', at), page.size());
    const std::string row = harmless(trimmed(page.substr(at, end - at)));
    at = end + 1;
    if (row.starts_with("## ")) {
      const std::string version = trimmed(row.substr(3, row.find(',') - 3));
      in = !version.empty() && std::ranges::all_of(version, [](char c) { return c == '.' || (c >= '0' && c <= '9'); }) && later(version), kind = std::size(kinds);
    } else if (row.starts_with("### ")) kind = std::size_t(std::ranges::find(kinds, trimmed(row.substr(4))) - kinds);
    if (!in || kind == std::size(kinds) || !row.starts_with("- **")) continue;
    std::string said = row.substr(2);
    const std::size_t to = said.find("**", 2);
    if (to == std::string::npos) continue;
    std::string lead = trimmed(said.substr(2, to - 2));
    while (!lead.empty() && std::string_view(".:").find(lead.back()) != std::string_view::npos) lead.pop_back();
    if (lead.empty()) continue;
    for (std::size_t star = said.find("**"); star != std::string::npos; star = said.find("**")) said.erase(star, 2);
    of[kind].push_back({false, lead, said});
  }
  std::vector<Newer::Said> out;
  for (std::size_t k = 0; k < std::size(kinds); ++k) {
    if (of[k].empty() || out.size() + 1 >= most_rows) continue;
    out.push_back({true, kinds[k]});
    for (Newer::Said& each : of[k])
      if (out.size() < most_rows) out.push_back(std::move(each));
  }
  return out;
}

std::string place_meant(const std::string& words, const std::string& agent) {
  const std::string s = small(trimmed(words));
  if (s == "agent" || s == "my agent" || (!agent.empty() && s == small(agent))) return "agent";
  if (s == "github" || s == "web" || s == "the web") return "web";
  return {};
}

} // namespace terminal
