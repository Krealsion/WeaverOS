#include "shows.hpp"
#include "line_words.hpp"

#include <algorithm>
#include <charconv>
#include <format>
#include <initializer_list>
#include <vector>

namespace terminal {

namespace {
using What = ToShow::What;

bool any(const std::string& s, std::initializer_list<const char*> of) {
  return std::ranges::any_of(of, [&](const char* each) { return s == each; });
}
/// "174", or "#174"; 0 for all else.
std::int64_t number(std::string_view s) {
  if (s.starts_with('#')) s.remove_prefix(1);
  std::int64_t n = 0;
  const auto got = std::from_chars(s.data(), s.data() + s.size(), n);
  return got.ec == std::errc{} && got.ptr == s.data() + s.size() && n > 0 ? n : 0;
}
bool has_a_digit(const std::string& s) { return s.find_first_of("0123456789") != std::string::npos; }
std::string in_quotes(const std::string& s) { return s.find(' ') == std::string::npos ? s : "\"" + s + "\""; }
ToShow wrong(std::string why, std::string right, bool near = false) { return {.what = What::Letter, .wrong = std::move(why), .right = std::move(right), .near = near}; }
} // namespace

ToShow to_show(const std::string& words) {
  const std::vector<Word> all = words_of(words);
  std::vector<std::string> as, w; // as they were typed, and in small letters
  for (const Word& each : all) as.push_back(each.text);
  // What ends a sentence is no part of a name.
  while (!as.empty() && !as.back().empty() && std::string("?!.,").find(as.back().back()) != std::string::npos)
    if (as.back().pop_back(); as.back().empty()) as.pop_back();
  for (const std::string& each : as) w.push_back(small(each));
  if (w.empty()) return {.what = What::All};
  std::size_t i = 0;
  if (w[i] == "me" && w.size() > 1) ++i; // "show me letter 174": what follows has to be a thing all the same, and nothing more
  if (any(w[i], {"the", "my"}) && w.size() > i + 1) ++i;
  const std::size_t left = w.size() - i;
  const std::string& first = w[i];

  if (left == 1 && first.starts_with('#') && number(first)) return {.what = What::Letter, .n = number(first)};

  // ---- one letter ----
  const bool last = any(first, {"last", "latest", "newest"});
  if (last && left >= 2 && w[i + 1] == "letter") {
    if (left == 2) return {.what = What::LastLetter};
    if (left == 4 && any(w[i + 2], {"from", "by", "of"})) return {.what = What::LastLetter, .name = as[i + 3]};
    return {};
  }
  if (first == "letter") {
    const bool word = left == 3 && any(w[i + 1], {"no", "no.", "nr", "nr.", "number"});
    if (left == 1) return wrong("which letter? By its number, `show letter 174`, or", "show last letter");
    if (const std::int64_t n = left == 2 || word ? number(w.back()) : 0) return {.what = What::Letter, .n = n};
    if (left == 2 && has_a_digit(w.back())) return wrong("a letter goes by its number, and '" + as.back() + "' is none", "show letter 174");
    if (left == 3 && any(w[i + 1], {"from", "by"})) return wrong("which of them? This is the last one, and `show letters from " + in_quotes(as.back()) + "` has them all", "show last letter from " + in_quotes(as.back()), true);
    return {};
  }
  // By another word that people have for it, or by one with a slip in it.
  if (left == 2 && number(w.back()) && any(first, {"letters", "mail", "message", "leter", "lettre", "lettr", "lettter", "ltter", "lettet", "lettes"}))
    return wrong("a letter is shown by its number, so", "show letter " + std::to_string(number(w.back())), true);

  // ---- several ----
  if (first == "letters") {
    if (left == 1) return {.what = What::Letters};
    if (left == 3 && any(w[i + 1], {"from", "by", "to", "with"})) return {.what = What::Letters, .name = as.back()};
    if (left >= 3 && any(w[i + 1], {"about", "on"})) {
      std::string about = as[i + 2];
      for (std::size_t k = i + 3; k < as.size(); ++k) about += " " + as[k];
      return {.what = What::Letters, .about = about};
    }
  }
  return {};
}

std::string said_of(const ToShow& t) {
  switch (t.what) {
  case What::Nothing: case What::Newer: return {};
  case What::All: return "says what can be shown";
  case What::Letter: return std::format("shows letter {} whole, with the ones before and after it in its talk", t.n);
  case What::LastLetter: return "shows the last letter" + (t.name.empty() ? std::string(" that came") : " from " + t.name) + " whole";
  case What::Letters: return "lists the letters " + (!t.about.empty() ? "about " + t.about : !t.name.empty() ? "between you and " + t.name : std::string("that you may read")) + ", the newest first";
  }
  return {};
}

std::string line_of(const ToShow& t) {
  switch (t.what) {
  case What::Nothing: case What::Newer: return {};
  case What::All: return "show";
  case What::Letter: return "show letter " + std::to_string(t.n);
  case What::LastLetter: return "show last letter" + (t.name.empty() ? "" : " from " + in_quotes(t.name));
  case What::Letters: return "show letters" + (!t.about.empty() ? " about " + t.about : !t.name.empty() ? " from " + in_quotes(t.name) : "");
  }
  return {};
}

} // namespace terminal
