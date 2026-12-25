#include "aliases.hpp"
#include "line_words.hpp"

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>

namespace terminal {

bool Aliases::takes_one(const std::string& w) { return w.size() > 2 && w.front() == '{' && w.back() == '}' && !w.ends_with("...}"); }
bool Aliases::takes_rest(const std::string& w) { return w.size() > 5 && w.front() == '{' && w.ends_with("...}"); }
bool Aliases::same_phrase(const Row& a, const Row& b) {
  return a.key == b.key && std::ranges::equal(a.words, b.words, [](const std::string& x, const std::string& y) {
    return x == y || (takes_one(x) && takes_one(y)) || (takes_rest(x) && takes_rest(y));
  });
}

void Aliases::add(const std::string& text, const std::string& from, bool tools) {
  std::size_t number = 0;
  for (std::size_t at = 0; at < text.size();) {
    const std::size_t end = std::min(text.find('\n', at), text.size());
    std::string row = trimmed(text.substr(at, end - at));
    std::size_t begin = text.find(row, at);
    at = end + 1, ++number;
    const auto complain = [&](const std::string& why) { _complaints.push_back(std::format("{}, row {}: {}", from, number, why)); };
    if (row.starts_with("\xef\xbb\xbf")) row = trimmed(row.erase(0, 3)), begin = text.find(row, begin + 3); // a mark some editors begin a file with
    if (row.empty() || row.front() == '#') continue;
    const std::size_t eq = row.find(" = ");
    if (eq == std::string::npos) {
      complain("it is not `phrase = line`");
      continue;
    }
    Row r{trimmed(row.substr(0, eq)), trimmed(row.substr(eq + 3)), from, false, {}, begin, begin + row.size(), !tools};
    if (r.phrase.empty() || r.line.empty()) {
      complain("one side of it is empty");
      continue;
    }
    if (r.phrase.starts_with("key ")) r.key = true, r.phrase = trimmed(r.phrase.substr(4));
    for (const Word& w : words_of(small(r.phrase))) r.words.push_back(w.text);
    const auto rest = std::ranges::find_if(r.words, takes_rest);
    if (rest != r.words.end() && rest + 1 != r.words.end()) {
      complain("{rest...} takes all that is left, so it comes last");
      continue;
    }
    if (tools && !r.key && is_reserved(r.words.front())) {
      complain("'" + r.words.front() + "' is a command's own word, which a tool's row cannot take");
      continue;
    }
    _rows.push_back(std::move(r));
  }
}

Aliases Aliases::read(const std::filesystem::path& own, const std::filesystem::path& tools) {
  Aliases out;
  const auto take = [&](const std::filesystem::path& file, bool of_tools) {
    std::ifstream in(file, std::ios::binary);
    const std::u8string name = file.filename().u8string();
    if (in) out.add(std::string(std::istreambuf_iterator<char>(in), {}), std::string(name.begin(), name.end()), of_tools);
  };
  take(own, false);
  std::vector<std::filesystem::path> files;
  std::error_code none;
  for (const auto& each : std::filesystem::directory_iterator(tools, none))
    if (each.path().extension() == ".txt") files.push_back(each.path());
  std::ranges::sort(files);
  for (const auto& file : files) take(file, true);
  return out;
}

std::optional<Aliases::Fit> Aliases::fit(const std::string& typed) const {
  if (typed.find('\n') != std::string::npos) return std::nullopt;
  const std::vector<Word> words = words_of(typed);
  if (words.empty()) return std::nullopt;
  for (const Row& r : _rows) {
    if (r.key) continue;
    std::vector<std::pair<std::string, std::string>> took;
    bool fits = true;
    std::size_t at = 0;
    for (std::size_t i = 0; i < r.words.size() && fits; ++i) {
      const std::string& want = r.words[i];
      const bool last = i + 1 == r.words.size();
      if (takes_rest(want)) {
        // It may be nothing at all: `kt {rest...}` is also `kt`.
        took.emplace_back(want, at < words.size() ? trimmed(typed.substr(words[at].begin)) : "");
        at = words.size();
      } else if (at >= words.size()) {
        fits = false;
      } else if (takes_one(want)) {
        took.emplace_back(want, words[at++].text);
      } else {
        std::string said = small(words[at++].text);
        if (last)
          while (said.size() > want.size() && std::string_view("?!.").contains(said.back())) said.pop_back();
        fits = said == want;
      }
    }
    if (!fits || at != words.size()) continue;
    Fit f{&r, r.line, {}, {}};
    for (const Row& other : _rows)
      if (&other != &r && same_phrase(other, r)) f.others.push_back(&other);
    const bool prose = r.line.starts_with(">");
    // The names in the line may be written large: they are looked for as the phrase has them.
    for (const auto& [place, words_taken] : took) {
      if (!prose && words_taken.contains('"') && !(takes_rest(place) && small(r.line).ends_with(place) && !small(r.line).ends_with("\"" + place)))
        f.wrong = "a quote cannot go through '" + r.phrase + "'";
      std::string out;
      const std::string line = small(f.line);
      for (std::size_t from = 0;;) {
        const std::size_t found = line.find(place, from);
        out += f.line.substr(from, found == std::string::npos ? found : found - from);
        if (found == std::string::npos) break;
        out += words_taken;
        from = found + place.size();
      }
      f.line = prose ? out : trimmed(out);
    }
    return f;
  }
  return std::nullopt;
}

const Aliases::Row* Aliases::for_key(const std::string& key) const {
  const auto at = std::ranges::find_if(_rows, [&](const Row& r) { return r.key && small(r.phrase) == small(key); });
  return at == _rows.end() ? nullptr : &*at;
}

Aliases Aliases::with(Row row) const {
  Aliases out = *this;
  const auto at = std::ranges::find_if(out._rows, [&](const Row& r) { return r.own && same_phrase(r, row); });
  if (at != out._rows.end()) *at = std::move(row);
  else out._rows.insert(std::ranges::find_if(out._rows, [](const Row& r) { return !r.own; }), std::move(row));
  return out;
}

bool Aliases::operator==(const Aliases& o) const {
  return std::ranges::equal(_rows, o._rows, [](const Row& a, const Row& b) { return a.phrase == b.phrase && a.line == b.line && a.key == b.key && a.from == b.from; });
}

} // namespace terminal
