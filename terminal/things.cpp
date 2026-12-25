#include "things.hpp"
#include "desk_door.hpp"
#include "keys.hpp"
#include "line_words.hpp"

#include <algorithm>
#include <cstdint>
#include <set>
#include <string_view>

namespace terminal {

namespace {
using Kind = Thing::Kind;
constexpr std::size_t most_letters = 500, most_things = 400, most_words = 256 * 1024;

bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool digit(char c) { return c >= '0' && c <= '9'; }
bool slash(char c) { return c == '/' || c == '\\'; }
/// What a file's name can go on with in the middle of a sentence: any letter beyond ours is one too.
bool of_a_path(char c) { return std::uint8_t(c) >= 0x80 || (std::uint8_t(c) > 0x20 && !std::string_view("<>\"'|?*`:").contains(c)); }

/// Its first word, small, without a folder before it and an ending behind it: "C:\\x\\Git.exe" is "git".
std::string program_in(const std::string& line) {
  const std::vector<Word> words = words_of(line);
  if (words.empty()) return {};
  std::string first = small(words.front().text);
  first = first.substr(first.find_last_of("/\\") + 1);
  for (const char* end : {".exe", ".cmd", ".bat", ".ps1"})
    if (first.ends_with(end)) return first.substr(0, first.size() - 4);
  return first;
}
/// "Get-ChildItem": what PowerShell's own begin with, and then a thing. "Well-Known" is none.
bool cmdlet(const std::string& word) {
  static const std::set<std::string> verbs{"add", "clear", "compare", "compress", "convert", "convertfrom", "convertto", "copy", "disable", "enable", "enter", "expand", "export", "find", "foreach", "format", "get", "import", "install", "invoke",
                                           "join", "measure", "move", "new", "out", "read", "register", "remove", "rename", "resolve", "restart", "select", "set", "show", "sort", "split", "start", "stop", "test", "unblock", "uninstall",
                                           "unregister", "update", "wait", "where", "write"};
  const std::size_t dash = word.find('-');
  return dash != std::string::npos && dash + 1 < word.size() && verbs.contains(small(word.substr(0, dash))) && word[0] >= 'A' && word[0] <= 'Z' && word[dash + 1] >= 'A' && word[dash + 1] <= 'Z' &&
         std::ranges::all_of(word.substr(dash + 1), [](char c) { return letter(c) || digit(c); });
}
bool for_a_shell(const std::string& line) {
  static const std::set<std::string> known{"git", "gh", "python", "python3", "py", "pip", "cmake", "ctest", "ninja", "node", "npm", "npx", "dotnet", "cargo", "wsl", "winget", "powershell", "pwsh", "cmd", "cd", "mkdir", "copy", "code", "gvim", "vim", "explorer", "ssh", "scp", "curl", "tar"};
  const std::vector<Word> words = words_of(line);
  if (words.empty()) return false;
  const std::string& first = words.front().text;
  if (cmdlet(first)) return true;
  if (words.size() < 2) return false; // a program's name, or a file's
  if (const std::string low = small(first); low.ends_with(".ps1") || low.ends_with(".cmd") || low.ends_with(".bat") || low.ends_with(".exe")) return true;
  return known.contains(program_in(line));
}

/// A blank that somebody is to fill in, or something left out: no line can be done with it.
bool has_a_blank(const std::string& line) {
  for (std::size_t open = line.find('<'); open != std::string::npos; open = line.find('<', open + 1)) {
    const std::size_t close = line.find('>', open);
    if (close != std::string::npos && close > open + 1 && !std::string_view(line).substr(open, close - open).contains(" \"") && line[open + 1] != ' ' && line[open + 1] != '=') return true;
  }
  const std::vector<Word> words = words_of(line);
  return std::ranges::any_of(words, [](const Word& w) { return w.text.ends_with("...") || w.text.contains("\xe2\x80\xa6"); });
}

/// A quote is opened in it and not closed, or the other way where one was open before it.
bool leaves_a_quote(const std::string& line, bool open = false) { return (std::ranges::count(line, '"') % 2 != 0) != open; }
/// It is only the beginning of a line: the rest stands in the next row.
bool goes_on(const std::string& line) { return !line.empty() && (std::string_view("\\`^|,({&").contains(line.back()) || leaves_a_quote(line)); }

/// What stands before a line where somebody copied it from a prompt: "PS C:\\a> ", "> ", "$ ".
std::size_t prompt_before(std::string_view row) {
  std::size_t at = std::min(row.find_first_not_of(' '), row.size());
  if (row.substr(at).starts_with("PS "))
    if (const std::size_t end = row.find('>', at); end != std::string_view::npos) at = end + 1;
  if (at < row.size() && (row[at] == '>' || row[at] == '$') && at + 1 < row.size() && row[at + 1] == ' ') ++at;
  return std::min(row.find_first_not_of(' ', at), row.size());
}

struct Fence {
  bool open = false, lines = false, shell = false; ///< `lines`: its rows may be commands; `shell`: and are a shell's where they are none of ours
};
/// "```powershell", and what its rows are.
bool turns(Fence& f, const std::string& row) {
  const std::string bare = trimmed(row);
  if (!bare.starts_with("```") && !bare.starts_with("~~~")) return false;
  if (f.open) return f.open = false, true;
  std::string of = small(trimmed(bare.substr(bare.find_first_not_of(bare[0]) == std::string::npos ? bare.size() : bare.find_first_not_of(bare[0]))));
  f.open = true;
  static const std::set<std::string> plain{"", "text", "weaveros", "terminal", "console", "powershell", "ps1", "pwsh", "cmd", "bat", "bash", "sh", "shell"};
  static const std::set<std::string> here = as_on_linux ? std::set<std::string>{"bash", "sh", "shell"} : std::set<std::string>{"powershell", "ps1", "pwsh", "shell"};
  f.lines = plain.contains(of), f.shell = here.contains(of);
  return true;
}

class Finder {
public:
  Finder(const std::string& words, const Eyes& eyes) : _words(words), _eyes(eyes) {}

  std::vector<Thing> all(bool whole) {
    if (_words.size() > most_words) return {};
    if (whole) {
      if (const std::string line = trimmed(_words); !line.empty() && _words.find('\n') == std::string::npos) (void)line_at(_words.find_first_not_of(" \t"), line, 0, false);
      return std::move(_out);
    }
    Fence fence;
    bool half = false; // the row before was only the beginning of a line
    for (std::size_t at = 0; at <= _words.size() && _out.size() < most_things;) {
      const std::size_t end = std::min(_words.find('\n', at), _words.size());
      const std::string row = _words.substr(at, end - at);
      if (turns(fence, row)) half = false, ++_runs;
      else if (fence.open && fence.lines) half = block_row(at, row, half, fence);
      else sentence(at, row);
      at = end + 1;
    }
    std::ranges::stable_sort(_out, {}, &Thing::at);
    alone();
    return std::move(_out);
  }

private:
  /// One row of a block. Whether it goes on in the next.
  bool block_row(std::size_t at, const std::string& row, bool half, const Fence& fence) {
    const std::size_t from = prompt_before(row);
    std::string line = row.substr(from);
    while (!line.empty() && (line.back() == ' ' || line.back() == '\t' || line.back() == '\r')) line.pop_back();
    if (line.empty() || line.front() == '#') return false;
    _quote = leaves_a_quote(line, half && _quote);
    const bool on = _quote || std::string_view("\\`^|,({&").contains(line.back());
    // What is no whole line, or none at all, stands between: what comes after it is not what follows on what was before.
    if (half || on || next_goes_on(at + row.size() + 1, row)) return ++_runs, on;
    if (!line_at(at + from, line, _runs, fence.shell)) ++_runs, sentence(at, row);
    return false;
  }
  /// The next row is the rest of this one: it is set in further, or begins as only the rest of a line can.
  bool next_goes_on(std::size_t next, const std::string& row) const {
    if (next >= _words.size()) return false;
    const std::string after = _words.substr(next, _words.find('\n', next) - next);
    const std::size_t mine = row.find_first_not_of(' '), its = after.find_first_not_of(' ');
    if (its == std::string::npos || after[its] == '#') return false;
    return its > mine + 1 || after[its] == '-' || after[its] == '|' || std::string_view(after).substr(its).starts_with("&&");
  }

  /// A line of ours or a shell's, where it is just what it looks like. Whether it was one.
  bool line_at(std::size_t at, const std::string& line, int block, bool shell) {
    if (!as_it_looks(line) || has_a_blank(line) || goes_on(line) || _eyes.elsewhere(line)) return false;
    const std::string first = program_in(line);
    if (first == "root") return false;
    if (_eyes.command(line)) return _out.push_back({Kind::Command, at, line.size(), line, block}), true;
    if (!for_a_shell(line) && !shell) return false;
    return _out.push_back({Kind::Shell, at, line.size(), line, block}), true;
  }

  void sentence(std::size_t at, const std::string& row) {
    std::string rest = row;
    for (std::size_t open = row.find('`'); open != std::string::npos;) {
      const std::size_t many = std::min(row.find_first_not_of('`', open), row.size()) - open; // `` a ` b `` is one too
      const std::size_t close = row.find(std::string(many, '`'), open + many);
      if (close == std::string::npos) break;
      const std::string inside = row.substr(open + many, close - open - many), line = trimmed(inside);
      const std::size_t from = open + many + (line.empty() ? 0 : inside.find(line));
      if (many == 1 && !line.empty() && !line_at(at + from, line, 0, false)) path_at(at + from, line);
      std::fill(rest.begin() + std::ptrdiff_t(open), rest.begin() + std::ptrdiff_t(close + many), '`');
      open = row.find('`', close + many);
    }
    for (std::size_t i = 0; i < rest.size(); ++i) {
      if (i > 0 && (letter(rest[i - 1]) || digit(rest[i - 1]) || std::string_view("/\\.:_-").contains(rest[i - 1]) || std::uint8_t(rest[i - 1]) >= 0x80)) continue;
      const bool ours = i + 2 < rest.size() && letter(rest[i]) && rest[i + 1] == ':' && slash(rest[i + 2]);
      const bool theirs = as_on_linux && rest[i] == '/' && i + 1 < rest.size() && letter(rest[i + 1]);
      if (!ours && !theirs) continue;
      const char before = i > 0 ? rest[i - 1] : ' ';
      std::size_t end = i + (ours ? 2 : 1);
      if (before == '"' || before == '\'') { // in quotes it may have a space in it
        if (const std::size_t close = rest.find(before, i); close != std::string::npos) {
          path_at(at + i, rest.substr(i, close - i)), i = close;
          continue;
        }
      }
      while (end < rest.size() && of_a_path(rest[end])) ++end;
      // What stands right behind it may make it another one: `C:\x.txt:hidden`, `C:\x\*.zip`. A row's number may: `C:\x.cpp:120`.
      const char behind = end < rest.size() ? rest[end] : ' ', then = end + 1 < rest.size() ? rest[end + 1] : ' ';
      if (behind == ':' ? then != ' ' && !digit(then) : std::string_view("<|?*").contains(behind)) {
        i = end;
        continue;
      }
      std::string path = rest.substr(i, end - i);
      // Without the points and brackets of the sentence that it stands in.
      while (!path.empty() && (std::string_view(".,;!").contains(path.back()) || (path.back() == ')' && std::ranges::count(path, '(') < std::ranges::count(path, ')')))) path.pop_back();
      path_at(at + i, path), i = end;
    }
  }

  void path_at(std::size_t at, const std::string& path) {
    const bool ours = path.size() > 3 && letter(path[0]) && path[1] == ':' && slash(path[2]) && !slash(path[3]);
    const bool theirs = as_on_linux && path.size() > 1 && path[0] == '/' && path[1] != '/';
    if (as_on_linux ? !theirs : !ours) return;
    if (!as_it_looks(path) || path.find_first_of("<>\"|?*`", 0) != std::string::npos || path.find(':', 2) != std::string::npos || _eyes.elsewhere("\"" + path + "\"")) return;
    if (_eyes.there(path).value_or(false)) _out.push_back({Kind::File, at, path.size(), path, 0});
  }

  /// A block with one line in it is no block.
  void alone() {
    for (Thing& t : _out)
      if (t.block && std::ranges::count_if(_out, [&](const Thing& o) { return o.block == t.block && o.kind == t.kind; }) == 1) t.block = 0;
  }

  const std::string& _words;
  const Eyes& _eyes;
  std::vector<Thing> _out;
  bool _quote = false; ///< one is open from a row before
  int _runs = 0; ///< of rows that belong together, by their number
};
} // namespace

bool as_it_looks(const std::string& line) {
  if (line.empty() || line.size() > most_letters || !odd_in(line).empty()) return false; // it says too what does not show
  if (line.find('\t') != std::string::npos || line.find("    ") != std::string::npos) return false; // the rest would stand far to the right, or nowhere
  for (std::size_t i = 0; i < line.size(); ++i) {
    const auto b = [&](std::size_t n) { return i + n < line.size() ? std::uint8_t(line[i + n]) : std::uint8_t(0); };
    // A picture of a letter that steers, as they are shown here: it stood in what was sent.
    if (b(0) == 0xe2 && ((b(1) == 0x90 && b(2) <= 0xa1) || (b(1) == 0x8f && b(2) == 0x8e))) return false;
    // Letters that go from right to left turn what stands beside them.
    if (b(0) >= 0xd6 && b(0) <= 0xdf) return false;
    if (b(0) == 0xe0 && b(1) >= 0xa0 && b(1) <= 0xa3) return false;
    if (b(0) == 0xef && ((b(1) >= 0xac && b(1) <= 0xb7) || (b(1) == 0xb9 && b(2) >= 0xb0) || b(1) == 0xba || (b(1) == 0xbb && b(2) <= 0xbc))) return false;
    // Quotes and dashes that are not ours: PowerShell takes them for ours, and an eye does not see which it was.
    if (b(0) == 0xe2 && b(1) == 0x80 && ((b(2) >= 0x90 && b(2) <= 0x9f) || b(2) == 0xb2 || b(2) == 0xb3)) return false;
    if (b(0) == 0xe2 && b(1) == 0x88 && (b(2) == 0x92 || b(2) == 0x95)) return false;
    // "<202E>": so is written here what does not show.
    if (line[i] == '<') {
      std::size_t end = i + 1;
      while (end < line.size() && (digit(line[end]) || (line[end] >= 'A' && line[end] <= 'F'))) ++end;
      if (end < line.size() && line[end] == '>' && end - i > 2) return false;
    }
  }
  return true;
}

std::vector<Thing> things_in(const std::string& words, const Eyes& eyes, bool whole) { return Finder(words, eyes).all(whole); }

std::vector<std::string> after(const std::vector<Thing>& all, const Thing& one) {
  std::vector<std::string> out;
  if (one.block)
    for (const Thing& t : all)
      if (t.block == one.block && t.kind == one.kind && t.at > one.at) out.push_back(t.line);
  return out;
}

std::vector<const char*> deeds_of(const Thing& one, bool more) {
  switch (one.kind) {
  case Kind::Command:
    if (more) return {"put-it", "run-it", "run-all", "what-is-it", "name-it", "key-it", "copy-it"};
    return {"put-it", "run-it", "what-is-it", "name-it", "key-it", "copy-it"};
  case Kind::Shell: return {"put-it", "run-in-tab", "what-is-it", "name-it", "copy-it"};
  default: return {"show-it", "in-folder", "copy-it"};
  }
}

bool sound(const std::string& line, const Around& around) {
  const Around then = any_day(around);
  const Resolved r = resolve(line, then);
  if (r.prose || !(r.acts() || r.kind == Resolved::Kind::Waiting)) return false;
  return !r.command || r.command->word != "root";
}

} // namespace terminal
