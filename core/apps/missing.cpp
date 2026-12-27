#include "missing.hpp"
#include "folder.hpp"

#include <zen/serialize.hpp>
#include <zen/weave/shape.hpp>
#include <zengine/messages.hpp>

#include <algorithm>
#include <format>
#include <set>

namespace living::apps {

using zen::Kept;

namespace {

constexpr int most_deep = 24;
constexpr std::size_t most_named = 3;

/// Whether anybody could miss it.
bool says_something(const Kept& v, int deep = 0) {
  if (const Kept::Map* all = v.map()) return deep < most_deep && std::ranges::any_of(*all, [&](const auto& each) { return says_something(each.second, deep + 1); });
  if (const Kept::List* all = v.list()) return !all->empty();
  if (const std::string* words = v.as_text()) return !words->empty();
  if (v.is_bool()) return *v.as_bool();
  return v.is_number() && *v.as_number() != 0;
}

/// Whether the one can be read where the other was written: numbers are, with a point and without.
bool same_kind(const Kept& a, const Kept& b) {
  return (a.is_map() && b.is_map()) || (a.is_list() && b.is_list()) || (a.is_text() && b.is_text()) || (a.is_bool() && b.is_bool()) || (a.is_number() && b.is_number());
}

struct Search {
  Between between;
  std::vector<std::string> out;
  std::set<std::string> known;

  void add(const std::string& words) {
    if (known.insert(words).second) out.push_back(words);
  }
  /// `under`: " in `things`", for a name in what is called so.
  static std::string named(const std::string& name, const std::string& under) { return "`" + line_of(name, 40) + "`" + under; }

  /// Whether that stands beside it under a name that is new: its maker called it otherwise, and saw to what was kept.
  static bool taken_along(const Kept& value, const Kept& was, const Kept& is, int deep) {
    return std::ranges::any_of(*is.map(), [&](const auto& each) {
      const auto& [name, now] = each;
      if (was.find(name) || !same_kind(value, now)) return false;
      if (value.is_number()) return *value.as_number() == *now.as_number();
      if (!value.is_list() && !value.is_map()) return value == now;
      if (value.is_list() && value.list()->size() != now.list()->size()) return false;
      Search inside{Between::nothing, {}, {}}; // what is in it may have other names as well
      inside.look(value, now, name, "", deep + 1);
      return inside.out.empty();
    });
  }

  void look(const Kept& was, const Kept& is, const std::string& name, const std::string& under, int deep) {
    if (deep > most_deep || was.is_nothing()) return;
    if (!same_kind(was, is)) {
      if (says_something(was) && !name.empty()) add(named(name, under));
      return;
    }
    const std::string within = name.empty() ? under : " in " + named(name, under);
    if (const Kept::Map* all = was.map()) {
      for (const auto& [each, value] : *all) {
        if (const Kept* there = is.find(each)) look(value, *there, each, within, deep + 1);
        else if (says_something(value) && !taken_along(value, was, is, deep)) add(named(each, within));
      }
    } else if (const Kept::List *all = was.list(), *there = is.list(); all && !all->empty()) {
      if (there->empty()) {
        if (between == Between::nothing && !name.empty()) add(named(name, under));
        return;
      }
      // Where somebody used it since, the first of them may be another one now, and stands for all of its kind all the same.
      for (std::size_t i = 0; i < all->size(); ++i)
        if (between == Between::nothing ? i < there->size() : true) look((*all)[i], (*there)[std::min(i, there->size() - 1)], "", within, deep + 1);
    }
  }
};

/// The states of an application, from the lowest to the one that runs: what each is, and what it keeps.
std::vector<std::pair<std::string, const Kept*>> states_of(const Kept& all) {
  std::vector<std::pair<std::string, const Kept*>> out;
  const Kept* const states = all.find("states");
  if (!states || !states->list()) return out;
  for (const Kept& each : *states->list()) {
    const Kept* const is = each.find("is");
    if (const Kept* const kept = each.find("kept"); is && is->as_text() && kept) out.emplace_back(*is->as_text(), kept);
  }
  return out;
}

} // namespace

std::optional<Kept> tree_in(std::string_view held) {
  try {
    const auto value = loom::admit(loom::parse(held), loom::schema_of<zen::msg::Held>());
    if (!value.ok()) return {};
    auto all = Kept::from_bytes(zen::as_text(loom::from_value<zen::msg::Held>(value.value()).kept));
    return all && all->find("states") ? std::move(all) : std::nullopt;
  } catch (const std::exception&) {
    return {};
  }
}

std::vector<std::string> missing(const Kept& was, const Kept& is, Between between) {
  Search s{between, {}, {}};
  const auto before = states_of(was), now = states_of(is);
  if (now.empty()) return {}; // it has not begun, and says nothing yet
  // One that somebody left since is not missing, and which of them the other build knows cannot be told: only where not one is the same is it
  // another program.
  const bool another = std::ranges::none_of(before, [&](const auto& each) { return std::ranges::any_of(now, [&](const auto& n) { return n.first == each.first; }); });
  if (another) return std::ranges::any_of(before, [](const auto& each) { return says_something(*each.second); }) ? std::vector<std::string>{all_of_it} : std::vector<std::string>{};
  std::set<std::size_t> had;
  for (const auto& [name, kept] : before) {
    std::size_t at = 0;
    while (at < now.size() && (now[at].first != name || had.contains(at))) ++at;
    if (at < now.size()) had.insert(at), s.look(*kept, *now[at].second, "", "", 0);
    else if (says_something(*kept) && between == Between::nothing) s.add("the page `" + line_of(name, 40) + "`");
  }
  return std::move(s.out);
}

std::string in_a_row(const std::vector<std::string>& names) {
  std::string out;
  const std::size_t shown = names.size() > most_named + 1 ? most_named : names.size();
  for (std::size_t i = 0; i < shown; ++i) out += (i == 0 ? "" : i + 1 == names.size() ? " and " : ", ") + names[i];
  return shown < names.size() ? out + std::format(" and {} more", names.size() - shown) : out;
}

} // namespace living::apps
