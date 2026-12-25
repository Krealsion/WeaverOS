#include "inside.hpp"
#include "small.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <set>

namespace living::inside {

namespace {

bool is_colour(const zen::Kept& v) {
  const auto* all = v.map();
  return all && all->size() == 4 && (*all)[0].first == "red" && (*all)[1].first == "green" && (*all)[2].first == "blue" && (*all)[3].first == "alpha" &&
         std::ranges::all_of(*all, [](const auto& each) { return each.second.is_whole(); });
}
std::string colour_of(const zen::Kept& v) {
  std::string out = "#";
  for (const auto& [name, part] : *v.map())
    if (const auto n = part.as_whole().value_or(0); name != "alpha" || n != 255) out += std::format("{:02x}", std::clamp<std::int64_t>(n, 0, 255));
  return out;
}

std::string words_in(const zen::Kept& row, const char* key) {
  const zen::Kept* k = row.find(key);
  return k && k->as_text() ? *k->as_text() : std::string{};
}
bool yes_in(const zen::Kept& row, const char* key) {
  const zen::Kept* k = row.find(key);
  return k && k->as_bool().value_or(false);
}

/// "plants/*/kind" and "plants/3/kind".
bool meant_by(std::string_view pattern, std::string_view path) {
  while (true) {
    const std::size_t a = std::min(pattern.find('/'), pattern.size()), b = std::min(path.find('/'), path.size());
    if (pattern.substr(0, a) != "*" && pattern.substr(0, a) != path.substr(0, b)) return false;
    if ((a == pattern.size()) != (b == path.size())) return false;
    if (a == pattern.size()) return true;
    pattern.remove_prefix(a + 1), path.remove_prefix(b + 1);
  }
}

/// The path of one that cannot be pointed at: another for each, and one that leads nowhere, as no name in a path is empty.
std::string nowhere(std::size_t nth) { return "/" + std::to_string(nth); }

std::string all_of(const std::vector<std::string>& names) {
  std::string out;
  for (const std::string& each : names) out += (out.empty() ? "" : ", ") + each;
  return short_of(out, 160);
}

} // namespace

std::string one_line(const std::string& words, std::size_t most) {
  std::string out;
  for (std::size_t i = 0; i < words.size(); ++i) {
    const auto c = std::uint8_t(words[i]);
    // Signs that do not show, or that turn the direction: U+200B to U+200F, U+2028 to U+202E, U+2060 to U+206F, U+FEFF.
    if (c == 0xE2 && i + 2 < words.size()) {
      const auto d = std::uint8_t(words[i + 1]), e = std::uint8_t(words[i + 2]);
      if ((d == 0x80 && ((e >= 0x8B && e <= 0x8F) || (e >= 0xA8 && e <= 0xAE))) || (d == 0x81 && e >= 0xA0 && e <= 0xAF)) {
        i += 2;
        continue;
      }
    }
    if (c == 0xEF && i + 2 < words.size() && std::uint8_t(words[i + 1]) == 0xBB && std::uint8_t(words[i + 2]) == 0xBF) {
      i += 2;
      continue;
    }
    out += c < 32 || c == 127 ? ' ' : char(c);
  }
  return short_of(out, most);
}

const char* kind_of(const zen::Kept& v) {
  if (v.is_bool()) return "yes or no";
  if (v.is_whole()) return "whole number";
  if (v.is_number()) return "number";
  if (v.is_text()) return "words";
  if (is_colour(v)) return "colour";
  if (v.is_list()) return "list";
  return v.is_map() ? "group" : "nothing";
}

std::optional<Limits> limits_of(const zen::Kept& state, const std::string& path) {
  const zen::Kept* all = state.find("may");
  if (!all || !all->list()) return {};
  for (std::size_t i = 0; i < all->list()->size() && i < most_limits; ++i) {
    const zen::Kept& row = (*all->list())[i];
    if (!row.map() || !meant_by(words_in(row, "path"), path)) continue;
    Limits out;
    out.read = yes_in(row, "read");
    const zen::Kept *low = row.find("low"), *high = row.find("high"), *names = row.find("one_of");
    if (yes_in(row, "between") && low && high && low->as_number() && high->as_number() && *low->as_number() <= *high->as_number())
      out.between = true, out.low = *low->as_number(), out.high = *high->as_number();
    if (names && names->list() && names->list()->size() <= most_names)
      for (const zen::Kept& each : *names->list()) out.names.push_back(each.as_text() ? one_line(*each.as_text(), 60) : "");
    if (out.read || out.between || !out.names.empty()) return out;
  }
  return {};
}

std::string written(const zen::Kept& v) {
  if (is_colour(v)) return colour_of(v);
  if (v.is_number() && !v.is_whole()) return std::format("{}", *v.as_number());
  return v.in_words();
}

std::string named(const zen::Kept& v, const std::optional<Limits>& may) {
  const auto n = v.as_whole();
  if (may && n && *n >= 0 && std::size_t(*n) < may->names.size() && !may->names[std::size_t(*n)].empty()) return std::format("{} ({})", may->names[std::size_t(*n)], *n);
  if (v.is_text()) return "'" + one_line(*v.as_text(), 58) + "'";
  return one_line(written(v), 60);
}

std::optional<zen::Kept> read_as(const zen::Kept& is, const std::string& words, const std::optional<Limits>& may, std::string* why) {
  const auto no = [&](std::string because) { return *why = std::move(because), std::nullopt; };
  const std::string said = one_line(words, 60);
  const char *from = words.data(), *end = from + words.size();
  if (may && may->read) return no("its maker says that it is only to be read");
  const auto within = [&](zen::Kept v) -> std::optional<zen::Kept> {
    if (may && may->between && v.as_number() && !(*v.as_number() >= may->low && *v.as_number() <= may->high)) return no(std::format("it goes from {} to {}, and {} is outside", may->low, may->high, said));
    if (may && !may->names.empty() && v.as_whole() && (*v.as_whole() < 0 || std::size_t(*v.as_whole()) >= may->names.size())) return no("it is one of " + all_of(may->names) + ", which are 0 to " + std::to_string(may->names.size() - 1) + ", and not " + said);
    if (may && !may->names.empty() && v.as_text() && std::ranges::find(may->names, *v.as_text()) == may->names.end()) return no("it is one of " + all_of(may->names) + ", and not '" + said + "'");
    return v;
  };
  if (is.is_bool()) {
    for (const auto& [word, yes] : {std::pair{"yes", true}, {"no", false}, {"true", true}, {"false", false}, {"on", true}, {"off", false}})
      if (same_name(words, word)) return zen::Kept(yes);
    return no("it is yes or no, and not '" + said + "'");
  }
  if (is.is_whole()) {
    if (may)
      for (std::size_t i = 0; i < may->names.size(); ++i)
        if (!may->names[i].empty() && same_name(words, may->names[i])) return within(zen::Kept(std::int64_t(i)));
    std::int64_t v = 0;
    const auto got = std::from_chars(from, end, v);
    if (got.ec == std::errc{} && got.ptr == end) return within(zen::Kept(v));
    if (got.ec == std::errc::result_out_of_range) return no(said + " is larger than any whole number that there is here");
    return no(may && !may->names.empty() ? "it is one of " + all_of(may->names) + ", and not '" + said + "'" : "it is a whole number, and not '" + said + "'");
  }
  if (is.is_number()) {
    double v = 0;
    const auto got = std::from_chars(from, end, v);
    if (got.ec == std::errc{} && got.ptr == end && std::isfinite(v)) return within(zen::Kept(v));
    return no("it is a number, and not '" + said + "'");
  }
  if (is.is_text()) {
    if (words.size() > 64 * 1024) return no("that is more than 64 KB of words");
    return within(zen::Kept(words));
  }
  if (is_colour(is)) {
    const bool shape = (words.size() == 7 || words.size() == 9) && words[0] == '#' && std::ranges::all_of(words.substr(1), [](unsigned char c) { return std::isxdigit(c) != 0; });
    if (!shape) return no("it is a colour, such as #3a7bd5, and not '" + said + "'");
    zen::Kept out = is;
    const char* const parts[] = {"red", "green", "blue", "alpha"};
    for (std::size_t i = 0; i < 4; ++i) {
      int v = 255;
      if (2 * i + 1 < words.size()) (void)std::from_chars(from + 2 * i + 1, from + 2 * i + 3, v, 16);
      out[parts[i]] = v;
    }
    return out;
  }
  return no(std::string("it is a ") + kind_of(is) + ", whose parts are changed one by one");
}

bool as_asked(const zen::Kept& is, const zen::Kept& asked) {
  if (is == asked) return true;
  const auto a = is.as_number(), b = asked.as_number();
  return a && b && std::abs(*a - *b) <= 1e-6 * std::max(std::abs(*a), std::abs(*b));
}

std::optional<Where> where_is(const zen::Kept& all, const std::string& path) {
  const zen::Kept* states = all.find("states");
  const std::size_t n = states && states->list() ? states->list()->size() : 0;
  if (n == 0 || path.empty() || path.starts_with('/') || path.ends_with('/') || path.contains("//")) return {};
  if (!path.starts_with("under ")) return Where{n - 1, path};
  std::size_t at = 0;
  const std::size_t end = path.find('/');
  if (end == std::string::npos) return {};
  const auto got = std::from_chars(path.data() + 6, path.data() + end, at);
  if (got.ec != std::errc{} || got.ptr != path.data() + end || at + 1 >= n) return {};
  return Where{at, path.substr(end + 1)};
}
std::optional<Limits> limits_at(const zen::Kept& all, const Where& at) {
  const zen::Kept* states = all.find("states");
  if (!states || !states->list() || at.state >= states->list()->size()) return {};
  return limits_of((*states->list())[at.state], at.path);
}

Fields fields_of(const zen::Kept& all, bool person, const std::function<std::string(const std::string&)>& by) {
  Fields out;
  const zen::Kept* states = all.find("states");
  if (!states || !states->list()) return out;
  const auto add = [&](auto& self, const zen::Kept& state, const std::string& under, const zen::Kept& v, const std::string& path, const std::string& name, int deep, bool fixed) -> void {
    if (out.all.size() >= most_fields) return void(out.more = true);
    msg::LiveField f;
    f.path = under + path, f.name = name, f.deep = deep, f.kind = kind_of(v), f.fixed = fixed, f.by = by(f.path);
    const bool leaf = !v.is_list() && (!v.is_map() || is_colour(v));
    if (!leaf) f.value = v.in_words();
    else if (person) {
      const std::string words = written(v);
      f.value = one_line(words, 200);
      if (v.is_text() && f.value != words) f.fixed = true, f.why = words.size() > 200 ? "it is too long to be changed here" : "it has signs in it that do not show, and is not changed here";
    }
    if (v.is_nothing()) f.fixed = true, f.why = "nothing stands there";
    if (fixed) f.why = "its name cannot be pointed at";
    if (const auto may = leaf ? limits_of(state, path) : std::nullopt) {
      if (may->read) f.fixed = true, f.why = "its maker says that it is only to be read";
      f.names = may->names;
      if (may->between) f.low = std::format("{}", may->low), f.high = std::format("{}", may->high);
    }
    out.all.push_back(std::move(f));
    if (leaf) return;
    if (deep >= most_deep) return void(out.more = true);
    const std::string into = path + "/";
    if (const auto* map = v.map()) {
      std::set<std::string> seen;
      std::size_t nth = 0;
      for (const auto& [key, each] : *map) {
        ++nth;
        const std::string said = one_line(key, 60);
        // A name with a stroke in it would lead elsewhere, and of two that are one only the first would be found.
        const bool plain = !key.empty() && said == key && !key.contains('/') && seen.insert(key).second;
        self(self, state, under, each, into + (plain ? key : nowhere(nth)), said.empty() ? "(no name)" : said, deep + 1, fixed || !plain);
      }
    } else if (const auto* rows = v.list()) {
      for (std::size_t i = 0; i < rows->size(); ++i) {
        if (i == most_items) return void(out.more = true);
        self(self, state, under, (*rows)[i], into + std::to_string(i), std::to_string(i), deep + 1, fixed);
      }
    }
  };
  const std::size_t n = states->list()->size();
  for (std::size_t i = n; i-- > 0;) { // the one that runs is the last
    const zen::Kept& state = (*states->list())[i];
    const zen::Kept* own = state.find("kept");
    if (!own || !own->map()) continue;
    if (n > 1) {
      msg::LiveField head;
      head.name = one_line(words_in(state, "is"), 60), head.kind = i + 1 == n ? "what runs" : "what lies under it", head.fixed = true;
      out.all.push_back(std::move(head));
    }
    std::set<std::string> seen;
    std::size_t nth = 0;
    for (const auto& [key, each] : *own->map()) {
      ++nth;
      const std::string said = one_line(key, 60);
      const bool plain = !key.empty() && said == key && !key.contains('/') && !key.starts_with("under ") && seen.insert(key).second;
      add(add, state, i + 1 == n ? "" : "under " + std::to_string(i) + "/", each, plain ? key : nowhere(nth), said.empty() ? "(no name)" : said, 0, !plain);
    }
  }
  return out;
}

} // namespace living::inside
