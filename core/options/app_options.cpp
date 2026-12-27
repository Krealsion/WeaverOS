#include "app_options.hpp"

#include <zengine/kept.hpp>
#include <zengine/words.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <set>

namespace living {

namespace {
using std::string;

constexpr std::size_t most_bytes = 256 * 1024, most_letters = 600, most_name = 40, most_choices = 50;

/// Short, whole, and with nothing in it that steers a screen or turns it around.
string plain(const string& s) {
  string out;
  std::size_t letters = 0;
  const string whole = zen::detail::whole_text(s);
  for (std::size_t i = 0; i < whole.size();) {
    std::size_t to = i + 1;
    while (to < whole.size() && (std::uint8_t(whole[to]) & 0xC0) == 0x80) ++to;
    const string one = whole.substr(i, to - i);
    i = to;
    if (++letters > most_letters) break;
    const bool steers = std::uint8_t(one[0]) < 0x20 || one[0] == 0x7f || (one.size() == 2 && one[0] == '\xc2' && std::uint8_t(one[1]) < 0xa0);
    const bool turns = one.size() == 3 && one[0] == '\xe2' && ((one[1] == '\x80' && (std::uint8_t(one[2]) >= 0xa8 || (std::uint8_t(one[2]) >= 0x8b && std::uint8_t(one[2]) <= 0x8f))) || (one[1] == '\x81' && std::uint8_t(one[2]) >= 0xa0 && std::uint8_t(one[2]) <= 0xaf));
    out += steers || turns ? " " : one;
  }
  return out;
}
bool good_name(const string& s) {
  return !s.empty() && s.size() <= most_name && s[0] >= 'a' && s[0] <= 'z' && std::ranges::all_of(s, [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}
/// An option's may have a blank inside, as somebody calls it: "a lot". In C++ it has none (cmake/piece_settings.cmake).
bool good_option(const string& s) {
  string without = s;
  std::ranges::replace(without, ' ', '_');
  return good_name(without) && s.back() != ' ' && !s.contains("  ");
}
string text(const zen::Kept& row, const char* field) {
  const zen::Kept* k = row.find(field);
  return k && k->as_text() ? *k->as_text() : string{};
}
std::optional<double> number(const zen::Kept& row, const char* field) {
  const zen::Kept* k = row.find(field);
  if (!k || !k->is_number()) return {};
  const auto n = k->as_number();
  return n && std::isfinite(*n) && std::abs(*n) <= 1e12 ? n : std::nullopt;
}
} // namespace

std::shared_ptr<const OptionList> options_of_app(const string& of, std::string_view json, std::vector<string>* wrong) {
  const auto out = std::make_shared<OptionList>();
  out->of = of;
  const auto keep = [&](const string& s) { return out->words.emplace_back(s).c_str(); };
  const auto says = [&](string words) { wrong ? wrong->push_back(std::move(words)) : void(); };
  const auto all = json.size() > most_bytes ? std::nullopt : zen::Kept::from_text(json);
  const zen::Kept* rows = all && all->map() ? all->find("options") : nullptr;
  if (!rows || !rows->list()) return says(json.size() > most_bytes ? "its options.json is larger than 256 KB, and is not read" : "its options.json has no list `options` that can be read"), out;
  if (const zen::Kept* groups = all->find("groups"); groups && groups->list())
    for (const zen::Kept& g : *groups->list())
      if (const string id = g.map() ? text(g, "id") : ""; good_name(id) && out->groups.size() < 20) out->groups.push_back({keep(id), keep(plain(text(g, "title").empty() ? id : text(g, "title")))});
  bool others = false;
  std::set<string> had;
  for (const zen::Kept& row : *rows->list()) {
    if (out->options.size() == most_app_options) {
      says(std::format("it has more than {} options, and those after are left out", most_app_options));
      break;
    }
    const string name = row.map() ? text(row, "name") : "", kind = row.map() ? text(row, "kind") : "";
    const auto no = [&](const string& why) { says("the option `" + plain(name).substr(0, 60) + "` is left out: " + why); };
    if (!good_option(name)) {
      no("a name is a small letter, and then small letters, digits and _, with a blank between two words");
      continue;
    }
    if (!had.insert(name).second) {
      no("there is one of that name before it");
      continue;
    }
    if (kind != "yes-no" && kind != "whole" && kind != "number" && kind != "choice" && kind != "words" && kind != "colour") {
      no("its kind is none of yes-no, whole, number, choice, words and colour");
      continue;
    }
    Option o{keep(name), "", keep(kind), "", "at once", keep(plain(text(row, "says"))), "", 0, 0, ""};
    if (kind == "whole" || kind == "number") {
      const auto least = number(row, "least"), most = number(row, "most");
      if (!least || !most || *least > *most) {
        no("it wants `least` and `most`, which say from where to where it goes");
        continue;
      }
      o.least = *least, o.most = *most;
    }
    if (kind == "choice") {
      string choices;
      std::size_t many = 0;
      const zen::Kept* these = row.find("one_of");
      if (these && these->list())
        for (const zen::Kept& each : *these->list())
          if (const string* is = each.as_text(); is && !is->empty() && plain(*is) == *is && !is->contains('|') && ++many <= most_choices) choices += (choices.empty() ? "" : "|") + *is;
      if (choices.empty()) {
        no("it wants `one_of`, the words that one can choose from");
        continue;
      }
      o.one_of = keep(choices);
    }
    // In the form that WeaverOS's own list has a value is words; `true`, 14 and 0.5 are taken as well, as a maker writes them.
    const zen::Kept* is = row.find("value");
    string value = text(row, "value"), taken;
    if (is && is->is_number()) value = is->as_whole() ? std::to_string(*is->as_whole()) : std::format("{:.6f}", is->as_number().value_or(0));
    else if (is && is->as_bool()) value = *is->as_bool() ? "yes" : "no";
    if (!is || plain(value) != value) {
      no("it wants `value`, what it is by itself");
      continue;
    }
    if (const string why = misfit(o, value, &taken); !why.empty()) {
      no("its own value does not fit: " + why);
      continue;
    }
    o.value = keep(taken);
    const string group = text(row, "group");
    const auto in = std::ranges::find_if(out->groups, [&](const Group& g) { return group == g.id; });
    others = others || in == out->groups.end();
    o.group = in == out->groups.end() ? "others" : in->id;
    if (const string counts = plain(text(row, "counts")); !counts.empty()) o.counts = keep(counts);
    out->options.push_back(o);
  }
  if (others) out->groups.push_back({"others", out->groups.empty() ? "How it is meant to be" : "And besides"});
  return out;
}

} // namespace living
