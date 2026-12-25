#include "options.hpp"

#include <algorithm>
#include <cstdlib>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <sstream>
#include <utility>

namespace living {

namespace {

namespace fs = std::filesystem;
using std::string;

constexpr std::size_t count = std::size(list::options), most_bytes = 1024 * 1024, most_words = 1000;

string text(const fs::path& p) {
  const std::u8string s = p.u8string();
  return {s.begin(), s.end()};
}
string trimmed(const string& s) {
  const std::size_t from = s.find_first_not_of(" \t\r"), to = s.find_last_not_of(" \t\r");
  return from == string::npos ? string{} : s.substr(from, to - from + 1);
}
string small(string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = char(c + 32);
  return s;
}
bool whole_text(const string& s) { // UTF-8, all of it
  for (std::size_t i = 0; i < s.size();) {
    const auto c = std::uint8_t(s[i]);
    const std::size_t n = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
    if (n == 0 || i + n > s.size()) return false;
    for (std::size_t k = 1; k < n; ++k)
      if ((std::uint8_t(s[i + k]) & 0xC0) != 0x80) return false;
    if (n > 2) {
      const auto d = std::uint8_t(s[i + 1]);
      if ((c == 0xE0 && d < 0xA0) || (c == 0xED && d > 0x9F) || (c == 0xF0 && d < 0x90) || (c == 0xF4 && d > 0x8F)) return false;
    }
    i += n;
  }
  return true;
}
std::size_t letters(const string& s) { return std::size_t(std::ranges::count_if(s, [](char c) { return (std::uint8_t(c) & 0xC0) != 0x80; })); }
/// As it is said back: short, and with nothing in it that steers a screen.
string quoted(const string& s) {
  string out;
  std::size_t n = 0;
  for (std::size_t i = 0; i < s.size();) {
    std::size_t to = i + 1;
    while (to < s.size() && (std::uint8_t(s[to]) & 0xC0) == 0x80) ++to;
    if (++n > 60) return "`" + out + "...`";
    out += std::uint8_t(s[i]) < 0x20 || s[i] == 0x7f ? "?" : s.substr(i, to - i), i = to;
  }
  return "`" + out + "`";
}
/// Saved as UTF-16, as Windows' editor once did when it said "Unicode".
string from_utf16(const string& s, bool big) {
  string out;
  const auto unit = [&](std::size_t i) { return std::uint32_t(std::uint8_t(s[i + (big ? 0 : 1)])) << 8 | std::uint8_t(s[i + (big ? 1 : 0)]); };
  for (std::size_t i = 2; i + 1 < s.size(); i += 2) {
    std::uint32_t c = unit(i);
    if (c >= 0xD800 && c < 0xDC00 && i + 3 < s.size() && unit(i + 2) >= 0xDC00 && unit(i + 2) < 0xE000) c = 0x10000 + ((c - 0xD800) << 10) + (unit(i + 2) - 0xDC00), i += 2;
    else if (c >= 0xD800 && c < 0xE000) c = 0xFFFD;
    if (c < 0x80) out += char(c);
    else if (c < 0x800) out += char(0xC0 | c >> 6), out += char(0x80 | (c & 63));
    else if (c < 0x10000) out += char(0xE0 | c >> 12), out += char(0x80 | (c >> 6 & 63)), out += char(0x80 | (c & 63));
    else out += char(0xF0 | c >> 18), out += char(0x80 | (c >> 12 & 63)), out += char(0x80 | (c >> 6 & 63)), out += char(0x80 | (c & 63));
  }
  return out;
}

std::vector<string> parts(const string& s, char between) {
  std::vector<string> out;
  std::stringstream all(s);
  for (string each; std::getline(all, each, between);) out.push_back(each);
  return out;
}
/// How many letters are other, added, left out or in each other's place between two words.
std::size_t apart(const string& a, const string& b) {
  if (a.size() > 40) return a.size(); // no name is so long
  std::vector<std::vector<std::size_t>> far(a.size() + 1, std::vector<std::size_t>(b.size() + 1));
  for (std::size_t i = 0; i <= a.size(); ++i)
    for (std::size_t j = 0; j <= b.size(); ++j) {
      far[i][j] = i == 0 ? j : j == 0 ? i : std::min({far[i - 1][j] + 1, far[i][j - 1] + 1, far[i - 1][j - 1] + (a[i - 1] != b[j - 1])});
      if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1]) far[i][j] = std::min(far[i][j], far[i - 2][j - 2] + 1);
    }
  return far[a.size()][b.size()];
}
/// The one that was perhaps meant, or nothing.
string nearest(const string& said, const std::vector<string>& among) {
  string best;
  std::size_t least = std::max<std::size_t>(1, said.size() / 3) + 1;
  for (const string& each : among) {
    const std::size_t far = said.size() >= 3 && each.starts_with(said) ? 1 : apart(said, each);
    if (far < least) least = far, best = each;
  }
  return best;
}
std::vector<string> names() {
  std::vector<string> out;
  for (const Option& o : list::options) out.push_back(o.name);
  return out;
}
std::size_t place_of(const string& name) {
  std::size_t at = 0;
  while (at < count && name != list::options[at].name) ++at;
  return at;
}
/// A name as it was typed: `Letters`, `stays-above`.
string name_in(const string& typed) {
  string out = small(trimmed(typed));
  std::ranges::replace(out, '-', '_');
  return out;
}

/// "Ctrl+Alt+T" however it was typed, or nothing when it is no hotkey.
string keys_in(const string& said) {
  bool ctrl = false, alt = false, shift = false, win = false;
  string key;
  if (said.ends_with('+')) return {};
  for (const string& each : parts(said, '+')) {
    const string part = small(trimmed(each));
    string now;
    if (part == "ctrl" || part == "control") ctrl = true;
    else if (part == "alt") alt = true;
    else if (part == "shift") shift = true;
    else if (part == "win" || part == "windows") win = true;
    else if (part == "space") now = "Space";
    else if (part == "backtick" || part == "`") now = "backtick";
    else if (part.size() == 1 && ((part[0] >= 'a' && part[0] <= 'z') || (part[0] >= '0' && part[0] <= '9'))) now = part[0] >= 'a' ? string(1, char(part[0] - 32)) : part;
    else if ((part.size() == 2 || part.size() == 3) && part[0] == 'f' && part[1] != '0' && part.find_first_not_of("0123456789", 1) == string::npos && std::atoi(part.c_str() + 1) <= 24) now = "F" + part.substr(1);
    else return {};
    if (!now.empty() && !std::exchange(key, now).empty()) return {}; // two keys
  }
  if (key.empty() || !(ctrl || alt || shift || win)) return {};
  return string(ctrl ? "Ctrl+" : "") + (alt ? "Alt+" : "") + (shift ? "Shift+" : "") + (win ? "Win+" : "") + key;
}

/// The themes that there are: those that come with WeaverOS, and the person's own, each a file in that folder (terminal/themes.hpp).
std::vector<string> themes(const Option& o, const fs::path& folder) {
  const std::vector<string> came = parts(o.one_of, '|');
  std::vector<string> own;
  std::error_code none, bad;
  for (const auto& e : fs::directory_iterator(folder, none)) {
    const string name = text(e.path().filename());
    if (e.symlink_status(bad).type() != fs::file_type::regular || !small(name).ends_with(".theme") || name.size() == 6 || !whole_text(name) || std::ranges::any_of(name, [](char c) { return std::uint8_t(c) < 0x20; })) continue;
    if (const string is = name.substr(0, name.size() - 6); std::ranges::find(came, small(is)) == came.end()) own.push_back(is);
  }
  std::ranges::sort(own);
  own.insert(own.begin(), came.begin(), came.end());
  return own;
}

struct Taken {
  std::optional<string> value;
  string wrong;
};
/// `folder`: where the person's themes are.
Taken fits(const Option& o, const string& said, const fs::path& folder) {
  const string kind = o.kind;
  if (kind == "words") return letters(said) > most_words ? Taken{{}, std::format("it is longer than {} letters", most_words)} : Taken{said, {}};
  if (said.empty() && kind != "folder") return {{}, "nothing stands after the ="};
  if (kind == "yes-no") {
    const string s = small(said);
    if (s == "yes" || s == "on" || s == "true" || s == "1") return {"yes", {}};
    if (s == "no" || s == "off" || s == "false" || s == "0") return {"no", {}};
    return {{}, "it wants yes or no"};
  }
  if (kind == "whole") {
    const string digits = said[0] == '+' || said[0] == '-' ? said.substr(1) : said;
    if (digits.empty() || digits.find_first_not_of("0123456789") != string::npos) return {{}, std::format("it wants a whole number from {} to {}", o.least, o.most)};
    const std::int64_t n = digits.size() > 15 ? o.most + 1 : std::stoll(digits) * (said[0] == '-' ? -1 : 1);
    if (n < o.least || n > o.most) return {{}, std::format("it goes from {} to {}", o.least, o.most)};
    return {std::to_string(n), {}};
  }
  if (kind == "choice" || kind == "theme") {
    const std::vector<string> all = kind == "theme" ? themes(o, folder) : parts(o.one_of, '|');
    const string name = kind == "theme" && small(said).ends_with(".theme") ? said.substr(0, said.size() - 6) : said;
    if (std::ranges::find(all, name) != all.end()) return {name, {}};
    if (const auto at = std::ranges::find(all, small(name), &small); at != all.end()) return {*at, {}};
    string out = "it is one of ";
    for (const string& each : all) out += (&each == &all.front() ? "" : ", ") + each;
    std::vector<string> plain;
    for (const string& each : all) plain.push_back(small(each));
    const string near = nearest(small(said), plain);
    return {{}, out + (near.empty() ? "" : ". `" + all[std::size_t(std::ranges::find(plain, near) - plain.begin())] + "` perhaps?")};
  }
  if (kind == "keys") {
    const string keys = keys_in(said);
    return keys.empty() ? Taken{{}, "it wants Ctrl, Alt, Shift or Win, and one key: a letter, a digit, F1 to F24, Space or backtick"} : Taken{keys, {}};
  }
  // A folder.
  if (said.empty()) return {said, {}};
  const fs::path at = fs::path(std::u8string(said.begin(), said.end()));
  std::error_code none;
  if (!at.is_absolute()) return {{}, "it wants the whole path of a folder"};
  if (!fs::is_directory(at, none)) return {{}, "there is no such folder"};
  return {said, {}};
}

/// "Wrong. 16 counts meanwhile." with one stop between them.
string meanwhile(const string& wrong, const string& counts) { return wrong + (wrong.ends_with('?') ? " " : ". ") + (counts.empty() ? "What it is by itself" : counts) + " counts meanwhile"; }
string wrong_value(const string& name, const string& said, const string& why, const string& counts) { return quoted(name + " = " + said) + ": " + meanwhile(why, counts); }

/// What stands after the =, without its quotes and without a remark behind it. False: a quote is not closed.
bool value_in(const string& after, string* out) {
  const string s = trimmed(after);
  if (!s.empty() && (s[0] == '"' || s[0] == '\'')) {
    const std::size_t end = s.find(s[0], 1);
    if (end == string::npos) return *out = s, false;
    const string rest = trimmed(s.substr(end + 1));
    *out = rest.empty() || rest[0] == '#' ? s.substr(1, end - 1) : s;
    return true;
  }
  std::size_t end = 0;
  while (end < s.size() && !(s[end] == '#' && (end == 0 || s[end - 1] == ' ' || s[end - 1] == '\t'))) ++end;
  return *out = trimmed(s.substr(0, end)), true;
}
/// A value as it is written into the file.
string written(const string& value) {
  const bool plain = value == trimmed(value) && value.find('#') == string::npos && !value.starts_with('"') && !value.starts_with('\'');
  return value.empty() || plain ? value : value.find('"') == string::npos ? "\"" + value + "\"" : "'" + value + "'";
}
string row_of(const string& name, const string& value) { return trimmed(name + " = " + written(value)); }

/// What may stand there, and when it counts: "From 10 to 40. Counts at once."
string about(const Option& o) {
  const string kind = o.kind, on = o.on;
  string out = kind == "whole" ? std::format("From {} to {}. ", o.least, o.most) : kind == "yes-no" ? "yes or no. " : kind == "folder" ? "The whole path of a folder. " : "";
  if (kind == "choice" || kind == "theme") {
    const std::vector<string> all = parts(o.one_of, '|');
    for (std::size_t i = 0; i < all.size(); ++i) out += (i == 0 ? "" : kind == "choice" && i + 1 == all.size() ? " or " : ", ") + all[i];
    out += kind == "theme" ? ", or one of yours. " : ". ";
  }
  return out + "Counts " + o.counts + "." + (on.empty() ? "" : on == "windows" ? " On Windows alone." : " On Linux alone.");
}
/// Broken where a word ends, each row behind `before`.
string broken(const string& words, const string& before, std::size_t wide = 96) {
  string out, row;
  for (const string& each : parts(words, ' ')) {
    if (!row.empty() && letters(row) + 1 + letters(each) > wide) out += before + row + "\n", row.clear();
    row += (row.empty() ? "" : " ") + each;
  }
  return out + before + row + "\n";
}
string padded(const string& s, std::size_t wide) { return s + string(letters(s) < wide ? wide - letters(s) : 0, ' '); }
string upper(string s) {
  for (char& c : s)
    if (c >= 'a' && c <= 'z') c = char(c - 32);
  return s;
}
string first_sentence(const string& s) {
  const std::size_t end = s.find(". ");
  return end == string::npos ? s : s.substr(0, end + 1);
}

constexpr const char* here =
#if defined(_WIN32)
    "windows";
#else
    "linux";
#endif

} // namespace

std::int64_t Options::whole(Named<'n'> o) const { return std::stoll(_values[o.at].words); }

Options Options::read(const fs::path& file, const std::vector<string>& switches) {
  Options out;
  out._file = file;
  for (const Option& o : list::options) out._values.push_back({o.value, From::Itself, 0, {}});
  out._in_file.assign(count, false);
  std::error_code none;
  if (!file.empty() && fs::exists(file, none)) {
    out._there = true;
    std::ifstream in(file, std::ios::binary);
    if (!fs::is_regular_file(file, none) || !in) out._troubles.push_back({0, "it cannot be read, so nothing in it counts"});
    else if (fs::file_size(file, none) > most_bytes) out._troubles.push_back({0, "it is larger than 1 MB, which no file of options is, so nothing in it counts"});
    else out.take(string(std::istreambuf_iterator<char>(in), {}));
  }
  out._in = out._values;
  const auto set = [&](std::size_t at, const string& said, From from, const string& by) {
    const Option& o = list::options[at];
    const Taken t = fits(o, trimmed(said), out._file.parent_path() / "themes");
    if (t.value) out._values[at] = {*t.value, from, 0, {}};
    else out._troubles.push_back({0, by + ": " + wrong_value(o.name, said, t.wrong, out._values[at].words)});
  };
  for (std::size_t at = 0; at < count; ++at) {
    const string word = "WEAVEROS_SET_" + upper(list::options[at].name);
    if (const char* said = std::getenv(word.c_str()); said && *said) set(at, said, From::Environment, word + " in the environment");
  }
  for (const string& each : switches) {
    const std::size_t eq = each.find('=');
    const string name = name_in(each.substr(0, eq));
    const std::size_t at = place_of(name);
    if (eq == string::npos) out._troubles.push_back({0, "--set " + each + ": it wants `--set name=value`"});
    else if (at == count) {
      const string near = nearest(name, names());
      out._troubles.push_back({0, "--set " + each + ": there is no option `" + name + "`" + (near.empty() ? ". `config` lists them" : ". `" + near + "` perhaps?")});
    } else set(at, each.substr(eq + 1), From::Switch, "--set " + each);
  }
  return out;
}

void Options::take(const string& bytes) {
  string all = bytes;
  if (all.starts_with("\xef\xbb\xbf")) all.erase(0, 3);
  else if (all.starts_with("\xff\xfe") || all.starts_with("\xfe\xff")) all = from_utf16(all, all[0] == '\xfe');
  _behind.assign(count, {});
  int row = 0;
  for (std::size_t at = 0; at < all.size();) {
    const std::size_t end = std::min(all.find('\n', at), all.size());
    take_row(++row, trimmed(all.substr(at, end - at)));
    at = end + 1;
  }
  for (std::size_t i = 0; i < count; ++i) {
    if (_behind[i].row != 0 && _values[i].from == From::Itself) _hints.push_back(_behind[i]);
    if (const string on = list::options[i].on; _values[i].from == From::File && !on.empty() && on != here)
      _hints.push_back({_values[i].row, string("`") + list::options[i].name + "` does nothing on this system: it is " + (on == "windows" ? "Windows'" : "Linux'") + " alone"});
  }
  std::ranges::stable_sort(_hints, {}, &Said::row);
}

void Options::take_row(int row, const string& words) {
  if (words.empty() || words[0] == '[') return; // a heading, as other such files have them
  const auto wrong = [&](const string& why) { _troubles.push_back({row, why}), _not_understood.push_back(words); };
  const bool off = words[0] == '#';
  if (!whole_text(words)) return off ? void() : wrong("there are letters in it that cannot be read. Save the file as UTF-8");
  const string s = off ? trimmed(words.substr(std::min(words.find_first_not_of("# \t"), words.size()))) : words;
  const std::size_t eq = s.find('=');
  const string name = name_in(s.substr(0, eq == string::npos ? s.find_first_of(" \t:") : eq));
  const std::size_t at = place_of(name);
  if (off) { // most of these are sentences
    if (at == count || eq == string::npos) return;
    _in_file[at] = true;
    string value;
    const Option& o = list::options[at];
    if (value_in(s.substr(eq + 1), &value) && fits(o, value, _file.parent_path() / "themes").value.value_or(value) != o.value)
      _behind[at] = {row, quoted(name + " = " + value) + " stands behind a #, so it does nothing. Take the # away if you mean it"};
    return;
  }
  if (eq == string::npos) {
    if (at == count) return wrong(quoted(s) + " is no option: one is written as `name = value`, and a row of words begins with a #");
    const std::size_t after = s.find_first_of(" \t:");
    string value = after == string::npos ? "" : trimmed(s.substr(after));
    while (value.starts_with(':')) value = trimmed(value.substr(1));
    return _in_file[at] = true, wrong("there is no = in it: " + quoted(name + " = " + (value.empty() ? list::options[at].value : value)) + " perhaps? " + _values[at].words + " counts meanwhile");
  }
  if (at == count) {
    const string near = nearest(name, names());
    return wrong("there is no option " + quoted(name) + (near.empty() ? ". `config` lists them" : ". `" + near + "` perhaps?"));
  }
  _in_file[at] = true;
  const Option& o = list::options[at];
  string value;
  if (!value_in(s.substr(eq + 1), &value)) return wrong(wrong_value(name, value, "the quote at its beginning has none at its end", _values[at].words));
  const Taken t = fits(o, value, _file.parent_path() / "themes");
  if (!t.value) return wrong(wrong_value(name, value, t.wrong, _values[at].words));
  if (_values[at].from == From::File) _hints.push_back({row, "`" + name + std::format("` stands in row {} too: this one counts, as it is the later", _values[at].row)});
  _values[at] = {*t.value, From::File, row, {}};
}

string Options::sentence(const Said& said) const {
  const char* end = said.words.ends_with('?') ? "" : ".";
  if (said.row > 0) return std::format("{}, row {}: {}{}", text(_file.filename()), said.row, said.words, end);
  return (said.words.starts_with("it ") ? text(_file) + ": " : "") + said.words + end;
}

std::vector<string> Options::newer() const {
  std::vector<string> out;
  for (std::size_t i = 0; i < count && _there; ++i)
    if (!_in_file[i]) out.push_back(list::options[i].name);
  return out;
}

string Options::shown(const string& what, bool wrong) const {
  const auto source = [&](std::size_t i) -> string {
    const Value& v = _values[i];
    if (v.from == From::File) return std::format("your file, row {}", v.row);
    if (v.from == From::Environment) return "the environment";
    return v.from == From::Switch ? v.where.empty() ? "a switch" : v.where : "";
  };
  const string wanted = name_in(what);
  string group;
  if (!wanted.empty()) {
    if (const std::size_t eq = what.find('='); eq != string::npos)
      return "No program writes into your file. `config open` opens it: write " + quoted(trimmed(what)) + " there, with no # in front of it, and save.";
    if (const std::size_t i = place_of(wanted); i < count) {
      const Option& o = list::options[i];
      const string from = source(i), at_first = *o.value ? o.value : "nothing", word = upper(o.name);
      return row_of(o.name, _values[i].words) + (from.empty() ? ", as it is by itself.\n" : ", by " + from + ". By itself it is " + at_first + ".\n") + broken(o.says, "  ") + "  " + about(o) +
             "\n  It is set in your file, " + text(_file) + ", by a row such as `" + row_of(o.name, *o.value ? o.value : "...") + "`.\n  WEAVEROS_SET_" + word +
             " in the environment goes before the file, and `weaveros --set " + o.name + "=...` before both.";
    }
    for (const Group& g : list::groups)
      if (wanted == g.id || wanted == name_in(g.title)) group = g.id;
    if (group.empty()) {
      std::vector<string> words = names();
      words.insert(words.end(), {"open", "renew"});
      string near = nearest(wanted, words);
      if (near == "open" || near == "renew") near = "config " + near;
      return "There is no option " + quoted(trimmed(what)) + "." + (near.empty() ? " `config` lists them." : " `" + near + "` perhaps?");
    }
  }
  string out = "What you can set in WeaverOS. Your file is " + text(_file) + (_there ? "; `config open` opens it, and `config letters` says more of one." : ", which is not there yet: `config open` makes it.") + "\n";
  for (const Group& g : list::groups) {
    if (!group.empty() && group != g.id) continue;
    out += string("\n") + g.title + "\n";
    for (std::size_t i = 0; i < count; ++i) {
      const Option& o = list::options[i];
      if (string(o.group) == g.id) out += "  " + padded(row_of(o.name, _values[i].words), 30) + " " + padded(source(i), 20) + " " + first_sentence(o.says) + "\n";
    }
  }
  if (wrong && !_troubles.empty()) out += "\nWrong:\n";
  for (const Said& each : wrong ? _troubles : std::vector<Said>{}) out += "  " + sentence(each) + "\n";
  if (!_hints.empty()) out += "\nPerhaps not meant so:\n";
  for (const Said& each : _hints) out += "  " + sentence(each) + "\n";
  if (const std::vector<string> fresh = newer(); !fresh.empty()) {
    out += "\nNot in your file yet, as they are newer than it: ";
    for (const string& each : fresh) out += (&each == &fresh.front() ? "" : ", ") + each;
    out += ". `config renew` makes it anew with everything that you set in it, and keeps the old one beside it.\n";
  }
  out.pop_back();
  return out;
}

std::vector<string> Options::since(const Options& before) const {
  std::vector<string> out;
  for (std::size_t i = 0; i < count; ++i) {
    const Option& o = list::options[i];
    if (_values[i].words == before._values[i].words) continue;
    const string counts = o.counts;
    out.push_back(row_of(o.name, _values[i].words) + (counts == "at once" ? "" : ". It counts " + counts));
  }
  return out;
}

string Options::made(const std::map<string, string>& set, const std::vector<string>& not_understood) {
  string out = "# What you can set in WeaverOS.\n"
               "#\n"
               "# A row with a # in front of it does nothing: it shows what counts as long as you say nothing else.\n"
               "# To set something, take the # in front of its row away, write your own value after the =, and save.\n"
               "# When a row is wrong, WeaverOS tells you which, and goes on as if it were not there.\n"
               "#\n"
               "# `config` in the terminal says what counts now, and `config open` opens this file.\n";
  for (const Group& g : list::groups) {
    out += string("\n\n# ======== ") + g.title + " ========\n";
    for (const Option& o : list::options) {
      if (string(o.group) != g.id) continue;
      const auto mine = set.find(o.name);
      out += "\n" + broken(o.says, "# ") + "# " + about(o) + "\n" + (mine == set.end() ? "#" + row_of(o.name, o.value) : row_of(o.name, mine->second)) + "\n";
    }
  }
  if (!not_understood.empty()) out += "\n\n# ======== From your file before, and not understood ========\n\n";
  for (const string& each : not_understood) out += "# " + each + "\n";
  return out;
}

string Options::made_anew() const {
  std::map<string, string> set;
  for (std::size_t i = 0; i < count; ++i)
    if (_in[i].row > 0) set[list::options[i].name] = _in[i].words;
  return made(set, _not_understood);
}

fs::path options_of_home(const fs::path& home) { return home.filename() == "session" ? home.parent_path() / "config.txt" : fs::path{}; }

} // namespace living
