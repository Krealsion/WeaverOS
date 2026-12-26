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
  n.words = text(*k, "words"), n.why_not = text(*k, "why_not"), n.at = whole(*k, "at"), n.commits = int(whole(*k, "commits"));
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

std::string place_meant(const std::string& words, const std::string& agent) {
  const std::string s = small(trimmed(words));
  if (s == "agent" || s == "my agent" || (!agent.empty() && s == small(agent))) return "agent";
  if (s == "github" || s == "web" || s == "the web") return "web";
  return {};
}

} // namespace terminal
