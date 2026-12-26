#include "block.hpp"
#include "keys.hpp"
#include "line_words.hpp"
#include "things.hpp"

#include <algorithm>
#include <string_view>

namespace terminal {

namespace {
constexpr std::size_t most_steps = 40, most_rows = 20; ///< of one step

bool blank(const std::string& s) { return s.find_first_not_of(" \t\r") == std::string::npos; }
std::size_t set_in(const std::string& s) { return std::min(s.find_first_not_of(' '), s.size()); }
/// It is only the rest of a line, by how it begins.
bool begins_as_a_rest(const std::string& row) {
  const std::string_view s = std::string_view(row).substr(set_in(row));
  return s.starts_with('-') || s.starts_with('|') || s.starts_with("&&") || s.starts_with("||");
}
} // namespace

bool asks_for_more(const std::string& s, bool powershell, bool* odd) {
  if (odd) *odd = false;
  const char escape = powershell ? '`' : '\\';
  int depth = 0;
  char quote = 0, last = 0;
  bool begins = true, command = true; // a word does here; and one that says what is done
  for (std::size_t i = 0; i < s.size(); ++i) {
    const char c = s[i], next = i + 1 < s.size() ? s[i + 1] : '\0';
    if (quote) {
      if (c == escape && quote != '\'') ++i;
      else if (c == quote && powershell && next == quote) ++i; // twice is one of them
      else if (c == quote) quote = 0;
      last = c;
      continue;
    }
    if (powershell && c == '@' && (next == '\'' || next == '"') && (i + 2 == s.size() || s[i + 2] == '\n')) { // its end stands at the beginning of a row
      const std::size_t end = s.find("\n" + std::string(1, next) + "@", i);
      if (end == std::string::npos) return true;
      i = end + 2, last = '@', begins = false;
      continue;
    }
    if (powershell && c == '<' && next == '#') { // what is no part of it could be long, and look like one
      if (odd) *odd = true;
      return false;
    }
    if (c == '#' && begins) {
      i = std::min(s.find('\n', i), s.size()) - 1;
      continue;
    }
    if (c == escape) {
      if (i + 1 == s.size()) return true;
      last = next == '\n' ? last : next, ++i, begins = false;
      continue;
    }
    if (!powershell && c == '<' && next == '<') { // what follows is no line of the shell's, and may look like one
      if (odd) *odd = true;
      return false;
    }
    if (!powershell && begins && command && c == '!') {
      last = c, begins = false;
      continue;
    }
    if (!powershell && begins && command && c >= 'a' && c <= 'z') { // `if` has its `fi` some rows further down
      const std::string word = s.substr(i, s.find_first_of(" \t\n;&|()", i) - i);
      const auto is = [&](std::initializer_list<const char*> all) { return std::ranges::contains(all, word, [](const char* w) { return std::string(w); }); };
      depth += is({"if", "while", "until", "for", "select"}) - is({"fi", "done"});
      command = is({"if", "while", "until", "do", "then", "else", "elif"});
      if (word.size() > 1 && depth >= 0) {
        i += word.size() - 1, last = s[i], begins = false;
        continue;
      }
    }
    if (c == '"' || c == '\'' || (!powershell && c == '`')) quote = c;
    else if (c == '(' || c == '{' || (powershell && c == '[')) ++depth;
    else if (c == ')' || c == '}' || (powershell && c == ']')) --depth;
    if (depth < 0) {
      if (odd) *odd = true;
      return false;
    }
    begins = c == ' ' || c == '\n' || c == '\t' || c == ';' || c == '(' || c == '{';
    if (c == '\n' || c == ';' || c == '&' || c == '|' || c == '(' || c == '{') command = true;
    else if (c != ' ' && c != '\t') command = false;
    if (c != ' ' && c != '\n' && c != '\t') last = c;
  }
  return quote || depth > 0 || last == '|' || (powershell && (last == ',' || last == '=')) || s.ends_with("&&");
}

Block block_of(const std::vector<BlockRow>& rows, bool for_shell, const BlockEyes& eyes) {
  Block out;
  const auto none = [&] { return Block{Block::Is::None, {}}; };
  // First what no eye would miss: in any of its rows, a remark too, as what stands there is read with the rest.
  for (const BlockRow& r : rows)
    if (const std::string words = trimmed(r.words); !words.empty() && (!as_it_looks(words) || eyes.elsewhere(words))) return none();
  const std::size_t common = [&] {
    std::size_t least = std::string::npos;
    for (const BlockRow& r : rows)
      if (!blank(r.words)) least = std::min(least, set_in(r.words));
    return least == std::string::npos ? 0 : least;
  }();
  bool words = false;
  for (std::size_t i = 0; i < rows.size();) {
    const std::string first = trimmed(rows[i].words);
    if (first.empty() || first.front() == '#') { // nothing, or a remark
      ++i;
      continue;
    }
    Step step;
    step.at = rows[i].at + set_in(rows[i].words);
    const bool powershell = !as_on_linux;
    std::size_t many = 0;
    bool odd = false, more = false;
    const std::size_t in = set_in(rows[i].words);
    do {
      const BlockRow& r = rows[i];
      const std::size_t begins = std::min(many ? common : in, set_in(r.words));
      std::string row = r.words.substr(begins);
      while (!row.empty() && (row.back() == ' ' || row.back() == '\r')) row.pop_back();
      step.line += (many ? "\n" : "") + row, step.size = r.at + begins + row.size() - step.at;
      ++many, ++i;
      more = asks_for_more(step.line, powershell, &odd);
    } while (more && !odd && i < rows.size() && many < most_rows);
    // What is only the beginning of something, or whose rest comes after it by how that is set, is not the line that it looks like.
    if (more || odd) return for_shell ? none() : Block{};
    const bool follows = i < rows.size() && !blank(rows[i].words) && trimmed(rows[i].words).front() != '#';
    if (follows && (begins_as_a_rest(rows[i].words) || set_in(rows[i].words) > in + 1)) return for_shell ? none() : Block{};
    // As other shells have it, the next row would be the rest of this one. After a folder it is only how that is written.
    if (follows && powershell && step.line.ends_with('\\') && (!for_shell || step.line.ends_with(" \\"))) return for_shell ? none() : Block{};
    if (small(words_of(step.line).empty() ? "" : words_of(step.line).front().text) == "root") return none();
    const bool ours = !for_shell && many == 1 && eyes.command(step.line);
    step.shell = !ours;
    if (step.shell && !for_shell && !eyes.shell(step.line)) words = true;
    out.steps.push_back(std::move(step));
    if (out.steps.size() > most_steps) return Block{};
  }
  if (words) return Block{};
  return out.is = out.steps.empty() ? Block::Is::Words : Block::Is::Whole, out;
}

} // namespace terminal
