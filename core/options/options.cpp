#include "options.hpp"

#include <algorithm>
#include <cctype>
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

constexpr std::size_t most_bytes = 1024 * 1024, most_words = 1000;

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
std::vector<string> names(const OptionList& list) {
  std::vector<string> out;
  for (const Option& o : list.options) out.push_back(o.name);
  return out;
}
/// "0.5", "10", and never "1e-07" or "10.0".
string plain(double n) {
  string out = std::format("{:.6f}", n);
  out.erase(out.find_last_not_of('0') + 1);
  if (out.ends_with('.')) out.pop_back();
  return out == "-0" ? "0" : out;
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
    if (digits.empty() || digits.find_first_not_of("0123456789") != string::npos) return {{}, "it wants a whole number from " + plain(o.least) + " to " + plain(o.most)};
    const std::int64_t n = digits.size() > 15 ? std::int64_t(o.most) + 1 : std::stoll(digits) * (said[0] == '-' ? -1 : 1);
    if (double(n) < o.least || double(n) > o.most) return {{}, "it goes from " + plain(o.least) + " to " + plain(o.most)};
    return {std::to_string(n), {}};
  }
  if (kind == "number") {
    const string wants = "it wants a number from " + plain(o.least) + " to " + plain(o.most);
    const string digits = said[0] == '+' || said[0] == '-' ? said.substr(1) : said;
    const std::size_t dot = digits.find('.');
    if (dot == string::npos && digits.find(',') != string::npos) return {{}, wants + ", with a point in it and no comma"};
    if (digits.empty() || digits.size() > 15 || digits == "." || digits.find_first_not_of("0123456789.") != string::npos || (dot != string::npos && digits.find('.', dot + 1) != string::npos)) return {{}, wants};
    const double n = std::stod(digits) * (said[0] == '-' ? -1 : 1);
    if (n < o.least || n > o.most) return {{}, "it goes from " + plain(o.least) + " to " + plain(o.most)};
    return {plain(n), {}};
  }
  if (kind == "colour") {
    string s = small(said);
    if (s.starts_with('#')) s.erase(0, 1);
    if (s.size() == 3) s = {s[0], s[0], s[1], s[1], s[2], s[2]};
    if (s.size() != 6 || s.find_first_not_of("0123456789abcdef") != string::npos) return {{}, "it wants a colour, as #f2b84b: two digits each for red, green and blue"};
    return {"#" + s, {}};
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
  // "#f2b84b" is a colour; "# as before" is a remark.
  std::size_t end = 0;
  if (s.starts_with('#') && s.size() > 1 && std::isxdigit(std::uint8_t(s[1])))
    if (const std::size_t to = std::min(s.find_first_of(" \t"), s.size()); (to == 4 || to == 7) && std::all_of(s.begin() + 1, s.begin() + std::ptrdiff_t(to), [](char c) { return std::isxdigit(std::uint8_t(c)) != 0; })) end = to;
  while (end < s.size() && !(s[end] == '#' && (end == 0 || s[end - 1] == ' ' || s[end - 1] == '\t'))) ++end;
  return *out = trimmed(s.substr(0, end)), true;
}
/// A value as it is written into the file.
string written(const string& value) {
  const bool colour = value.size() == 7 && value[0] == '#' && value.find_first_not_of("0123456789abcdef", 1) == string::npos;
  const bool plain = value == trimmed(value) && (colour || value.find('#') == string::npos) && !value.starts_with('"') && !value.starts_with('\'');
  return value.empty() || plain ? value : value.find('"') == string::npos ? "\"" + value + "\"" : "'" + value + "'";
}
string row_of(const string& name, const string& value) { return trimmed(name + " = " + written(value)); }

/// What may stand there, and when it counts: "From 10 to 40. Counts at once."
string about(const Option& o) {
  const string kind = o.kind, on = o.on;
  string out = kind == "whole" || kind == "number" ? "From " + plain(o.least) + " to " + plain(o.most) + ". " : kind == "colour" ? "A colour, as #f2b84b. " : kind == "yes-no" ? "yes or no. " : kind == "folder" ? "The whole path of a folder. " : "";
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

const std::shared_ptr<const OptionList>& OptionList::ours() {
  static const std::shared_ptr<const OptionList> one = std::make_shared<const OptionList>(OptionList{{}, {std::begin(list::groups), std::end(list::groups)}, {std::begin(list::options), std::end(list::options)}, {}});
  return one;
}
std::size_t OptionList::place_of(const string& name) const {
  return std::size_t(std::ranges::find_if(options, [&](const Option& o) { return name == o.name; }) - options.begin());
}
string misfit(const Option& o, const string& value, string* taken) {
  const Taken t = fits(o, trimmed(value), {});
  if (t.value && taken) *taken = *t.value;
  return t.value ? string{} : t.wrong;
}

const Options::Value* Options::value(const string& name) const {
  const std::size_t at = _list->place_of(name_in(name));
  return at < _values.size() ? &_values[at] : nullptr;
}
std::int64_t Options::whole(Named<'n'> o) const { return std::stoll(_values[o.at].words); }

void Options::take_file() {
  for (const Option& o : _list->options) _values.push_back({o.value, From::Itself, 0, {}});
  _in_file.assign(_list->options.size(), false);
  std::error_code none;
  if (!_file.empty() && fs::exists(_file, none)) {
    _there = true;
    std::ifstream in(_file, std::ios::binary);
    if (!fs::is_regular_file(_file, none) || !in) _troubles.push_back({0, "it cannot be read, so nothing in it counts"});
    else if (fs::file_size(_file, none) > most_bytes) _troubles.push_back({0, "it is larger than 1 MB, which no file of options is, so nothing in it counts"});
    else take(string(std::istreambuf_iterator<char>(in), {}));
  }
  _in = _values;
}

Options Options::read(std::shared_ptr<const OptionList> list, const fs::path& file) {
  Options out;
  out._list = std::move(list), out._file = file, out.take_file();
  return out;
}
Options Options::read(const fs::path& file, const std::vector<string>& switches) {
  Options out;
  out._file = file, out.take_file();
  const std::vector<Option>& all = out._list->options;
  const auto set = [&](std::size_t at, const string& said, From from, const string& by) {
    const Option& o = all[at];
    const Taken t = fits(o, trimmed(said), out._file.parent_path() / "themes");
    if (t.value) out._values[at] = {*t.value, from, 0, {}};
    else out._troubles.push_back({0, by + ": " + wrong_value(o.name, said, t.wrong, out._values[at].words)});
  };
  for (std::size_t at = 0; at < all.size(); ++at) {
    const string word = "WEAVEROS_SET_" + upper(all[at].name);
    if (const char* said = std::getenv(word.c_str()); said && *said) set(at, said, From::Environment, word + " in the environment");
  }
  for (const string& each : switches) {
    const std::size_t eq = each.find('=');
    const string name = name_in(each.substr(0, eq));
    const std::size_t at = out._list->place_of(name);
    if (eq == string::npos) out._troubles.push_back({0, "--set " + each + ": it wants `--set name=value`"});
    else if (at == all.size()) {
      const string near = nearest(name, names(*out._list));
      out._troubles.push_back({0, "--set " + each + ": there is no option `" + name + "`" + (near.empty() ? ". `config` lists them" : ". `" + near + "` perhaps?")});
    } else set(at, each.substr(eq + 1), From::Switch, "--set " + each);
  }
  return out;
}

void Options::take(const string& bytes) {
  const std::size_t count = _list->options.size();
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
    if (const string on = _list->options[i].on; _values[i].from == From::File && !on.empty() && on != here)
      _hints.push_back({_values[i].row, string("`") + _list->options[i].name + "` does nothing on this system: it is " + (on == "windows" ? "Windows'" : "Linux'") + " alone"});
  }
  std::ranges::stable_sort(_hints, {}, &Said::row);
}

void Options::take_row(int row, const string& words) {
  if (words.empty() || words[0] == '[') return; // a heading, as other such files have them
  const std::vector<Option>& all = _list->options;
  const std::size_t count = all.size();
  const auto wrong = [&](const string& why) { _troubles.push_back({row, why}), _not_understood.push_back(words), _strange.push_back(row); };
  const bool off = words[0] == '#';
  if (!whole_text(words)) return off ? void() : wrong("there are letters in it that cannot be read. Save the file as UTF-8");
  const string s = off ? trimmed(words.substr(std::min(words.find_first_not_of("# \t"), words.size()))) : words;
  const std::size_t eq = s.find('=');
  const string name = name_in(s.substr(0, eq == string::npos ? s.find_first_of(" \t:") : eq));
  const std::size_t at = _list->place_of(name);
  if (off) { // most of these are sentences
    if (at == count || eq == string::npos) return;
    _in_file[at] = _shows_all = true;
    string value;
    const Option& o = all[at];
    if (value_in(s.substr(eq + 1), &value) && fits(o, value, _file.parent_path() / "themes").value.value_or(value) != o.value)
      _behind[at] = {row, quoted(name + " = " + value) + " stands behind a #, so it does nothing. Take the # away if you mean it"};
    return;
  }
  if (eq == string::npos) {
    if (at == count) return wrong(quoted(s) + " is no option: one is written as `name = value`, and a row of words begins with a #");
    const std::size_t after = s.find_first_of(" \t:");
    string value = after == string::npos ? "" : trimmed(s.substr(after));
    while (value.starts_with(':')) value = trimmed(value.substr(1));
    return _in_file[at] = true, wrong("there is no = in it: " + quoted(name + " = " + (value.empty() ? all[at].value : value)) + " perhaps? " + _values[at].words + " counts meanwhile");
  }
  if (at == count) {
    const string near = nearest(name, names(*_list));
    return wrong("there is no option " + quoted(name) + (near.empty() ? ". `" + _list->word() + "` lists them" : ". `" + near + "` perhaps?"));
  }
  _in_file[at] = true;
  const Option& o = all[at];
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
  if (!_list->of.empty() && !_shows_all) return out; // an application's may have what was set alone
  for (std::size_t i = 0; i < _in_file.size() && _there; ++i)
    if (!_in_file[i]) out.push_back(_list->options[i].name);
  return out;
}

bool Options::knows(const string& what) const {
  const string wanted = name_in(what);
  return _list->place_of(wanted) < _list->options.size() || std::ranges::any_of(_list->groups, [&](const Group& g) { return wanted == g.id || wanted == name_in(g.title); });
}

string Options::shown(const string& what, bool wrong) const {
  const std::vector<Option>& all = _list->options;
  const std::size_t count = all.size();
  const string word = _list->word();
  const auto source = [&](std::size_t i) -> string {
    const Value& v = _values[i];
    if (v.from == From::File) return std::format("your file, row {}", v.row);
    if (v.from == From::Environment) return "the environment";
    return v.from == From::Switch ? v.where.empty() ? "a switch" : v.where : "";
  };
  const string wanted = name_in(what);
  string group;
  if (!wanted.empty()) {
    if (const std::size_t eq = what.find('='); eq != string::npos && !_list->of.empty())
      return "`live " + _list->of + "` changes it while it runs. Or `" + word + " open` opens your file: write " + quoted(trimmed(what)) + " there, with no # in front of it, and save.";
    else if (eq != string::npos)
      return "No program writes into your file. `" + word + " open` opens it: write " + quoted(trimmed(what)) + " there, with no # in front of it, and save.";
    if (const std::size_t i = _list->place_of(wanted); i < count) {
      const Option& o = all[i];
      const string from = source(i), at_first = *o.value ? o.value : "nothing";
      return row_of(o.name, _values[i].words) + (from.empty() ? ", as it is by itself.\n" : ", by " + from + ". By itself it is " + at_first + ".\n") + broken(o.says, "  ") + "  " + about(o) +
             "\n  It is set in your file, " + text(_file) + ", by a row such as `" + row_of(o.name, *o.value ? o.value : "...") + "`." +
             (_list->of.empty() ? "\n  WEAVEROS_SET_" + upper(o.name) + " in the environment goes before the file, and `weaveros --set " + o.name + "=...` before both." : "");
    }
    for (const Group& g : _list->groups)
      if (wanted == g.id || wanted == name_in(g.title)) group = g.id;
    if (group.empty()) {
      std::vector<string> words = names(*_list);
      words.push_back("open");
      if (_list->of.empty()) words.push_back("renew"); // an application's is made anew by itself
      string near = nearest(wanted, words);
      if (near == "open" || near == "renew") near = word + " " + near;
      return "There is no option " + quoted(trimmed(what)) + "." + (near.empty() ? " `" + word + "` lists them." : " `" + near + "` perhaps?");
    }
  }
  string out = "What you can set in " + _list->title() + ". Your file is " + text(_file) + (_there ? "; `" + word + " open` opens it, and `" + word + " " + (count ? all[0].name : "...") + "` says more of one." : ", which is not there yet: `" + word + " open` makes it.") + "\n";
  for (const Group& g : _list->groups) {
    if (!group.empty() && group != g.id) continue;
    out += string("\n") + g.title + "\n";
    for (std::size_t i = 0; i < count; ++i) {
      const Option& o = all[i];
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
    out += ". `" + word + " renew` makes it anew with everything that you set in it, and keeps the old one beside it.\n";
  }
  out.pop_back();
  return out;
}

std::vector<string> Options::since(const Options& before) const {
  std::vector<string> out;
  for (std::size_t i = 0; i < _values.size() && i < before._values.size(); ++i) {
    const Option& o = _list->options[i];
    if (_values[i].words == before._values[i].words) continue;
    const string counts = o.counts;
    out.push_back(row_of(o.name, _values[i].words) + (counts == "at once" ? "" : ". It counts " + counts));
  }
  return out;
}

string Options::made(const std::map<string, string>& set, const std::vector<string>& not_understood) { return made(*OptionList::ours(), set, not_understood); }
string Options::made(const OptionList& list, const std::map<string, string>& set, const std::vector<string>& not_understood) {
  string out = "# What you can set in " + list.title() + ".\n"
               "#\n"
               "# A row with a # in front of it does nothing: it shows what counts as long as you say nothing else.\n"
               "# To set something, take the # in front of its row away, write your own value after the =, and save.\n"
               "# When a row is wrong, WeaverOS tells you which, and goes on as if it were not there.\n"
               "#\n"
               "# `" + list.word() + "` in the terminal says what counts now, and `" + list.word() + " open` opens this file.\n";
  for (const Group& g : list.groups) {
    out += string("\n\n# ======== ") + g.title + " ========\n";
    for (const Option& o : list.options) {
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
  for (std::size_t i = 0; i < _in.size(); ++i)
    if (_in[i].row > 0) set[_list->options[i].name] = _in[i].words;
  return made(*_list, set, _not_understood);
}

// ---- one row of an application's file ----

namespace {
/// Its rows, each with the end that it has.
std::vector<string> rows_of(const string& text) {
  std::vector<string> out;
  for (std::size_t at = 0; at < text.size();) {
    const std::size_t end = std::min(text.find('\n', at), text.size() - 1);
    out.push_back(text.substr(at, end - at + 1)), at = end + 1;
  }
  return out;
}
string as_utf8(const string& bytes) { return bytes.starts_with("\xff\xfe") || bytes.starts_with("\xfe\xff") ? from_utf16(bytes, bytes[0] == '\xfe') : bytes; }
string end_of(const string& row) { return row.ends_with("\r\n") ? "\r\n" : row.ends_with('\n') ? "\n" : ""; }
/// Whether this row sets that option; `off`: whether it stands there behind a #.
bool is_of(const string& row, const string& name, bool off) {
  string s = trimmed(row.substr(0, row.find_last_not_of("\r\n") + 1));
  if (s.starts_with("\xef\xbb\xbf")) s = trimmed(s.substr(3));
  if (s.starts_with('#') != off || s.empty()) return false;
  if (off) s = trimmed(s.substr(std::min(s.find_first_not_of("# \t"), s.size())));
  const std::size_t eq = s.find('=');
  return eq != string::npos && name_in(s.substr(0, eq)) == name;
}
/// What stands behind the value of such a row, from the # on.
string remark_of(const string& row) {
  const string s = trimmed(row.substr(0, row.find_last_not_of("\r\n") + 1)), after = trimmed(s.substr(std::min(s.find('=') + 1, s.size())));
  string value;
  if (!value_in(after, &value)) return {};
  std::size_t at = after.find(value);
  at = at == string::npos ? 0 : at + value.size();
  at = after.find('#', at);
  return at == string::npos ? string{} : after.substr(at);
}
constexpr const char *of_ours = "# tried, not kept yet", *aside = "# set aside, ";
} // namespace

string Options::given(const string& as, const std::vector<string>& these) const {
  string out = "# " + _list->title() + ", as somebody set it: " + as + ".\n"
               "# Drop this file on the window of " + _list->title() + ", or type `live " + _list->of + " lay` and its path. It is no program: each row sets one thing,\n"
               "# within what its maker allows, and each can be taken back.\n[" + _list->of + "]\n";
  for (std::size_t i = 0; i < _values.size(); ++i)
    if (const Option& o = _list->options[i]; _values[i].words != o.value && (these.empty() || std::ranges::find(these, o.name) != these.end())) out += row_of(o.name, _values[i].words) + "\n";
  return out;
}

Options::Given Options::read_given(const string& text) {
  Given out;
  for (const string& each : rows_of(as_utf8(text))) {
    string row = trimmed(each.substr(0, each.size() - end_of(each).size()));
    if (row.starts_with("\xef\xbb\xbf")) row = trimmed(row.substr(3));
    if (row.empty() || row.starts_with('#')) continue;
    if (out.of.empty()) {
      if (!row.starts_with('[') || !row.ends_with(']') || row.size() < 3) return {}; // any other text
      out.of = trimmed(row.substr(1, row.size() - 2));
      continue;
    }
    const std::size_t eq = row.find('=');
    string value;
    if (eq == string::npos || !value_in(trimmed(row.substr(eq + 1)), &value) || out.rows.size() == 200) continue;
    out.rows.emplace_back(name_in(row.substr(0, eq)), value);
  }
  return out;
}

string Options::begun(const OptionList& list) {
  return "# What is yours of " + list.title() + ": a row for each thing that you want otherwise than its maker meant it.\n"
         "# Take a row out, and what its maker meant counts again. `" + list.word() + "` says what there is.\n";
}

string Options::with_row(const OptionList& list, const string& text, const string& name, const std::optional<string>& value, const string& remark) {
  std::vector<string> rows = rows_of(as_utf8(text));
  const std::size_t at = list.place_of(name);
  const auto said = [&](const string& of, bool off, const string& remark, const string& end) { return string(off ? "#" : "") + row_of(name, of) + (remark.empty() ? "" : "   " + remark) + end; };
  std::ptrdiff_t set = -1, off = -1; // the last that sets it, which is the one that counts; and one that shows it
  for (std::size_t i = 0; i < rows.size(); ++i) {
    if (is_of(rows[i], name, false)) set = std::ptrdiff_t(i);
    if (is_of(rows[i], name, true)) off = std::ptrdiff_t(i);
  }
  const auto drop = [&](std::ptrdiff_t but) {
    for (std::size_t i = rows.size(); i-- > 0;)
      if (std::ptrdiff_t(i) != but && is_of(rows[i], name, false)) rows.erase(rows.begin() + std::ptrdiff_t(i));
  };
  if (!value) {
    if (set < 0) return as_utf8(text);
    const string end = end_of(rows[std::size_t(set)]);
    const bool all = std::ranges::any_of(rows, [&](const string& row) { return std::ranges::any_of(list.options, [&](const Option& o) { return is_of(row, o.name, true); }); });
    if (off < 0 && all && at < list.options.size()) rows[std::size_t(set)] = said(list.options[at].value, true, "", end.empty() ? "\n" : end);
    drop(-1);
  } else if (set >= 0) {
    const string own = remark_of(rows[std::size_t(set)]), end = end_of(rows[std::size_t(set)]);
    rows[std::size_t(set)] = said(*value, false, !remark.empty() ? remark : own == of_ours ? "" : own, end);
    drop(set);
  } else if (off >= 0) rows[std::size_t(off)] = said(*value, false, remark, end_of(rows[std::size_t(off)]));
  else {
    if (!rows.empty() && end_of(rows.back()).empty()) rows.back() += "\n";
    rows.push_back(said(*value, false, remark, rows.empty() || end_of(rows.back()).empty() ? "\n" : end_of(rows.back())));
  }
  string out;
  for (const string& row : rows) out += row;
  return out;
}

string Options::taken_back_in(const OptionList& list, const string& text, std::vector<string>* again) {
  string out = as_utf8(text);
  for (const string& row : rows_of(out)) {
    const std::size_t at = row.starts_with(aside) ? row.find(": ") : string::npos;
    if (at == string::npos) continue;
    const string was = row.substr(at + 2, row.size() - end_of(row).size() - at - 2), name = name_in(was.substr(0, was.find('=')));
    const std::size_t place = list.place_of(name);
    string value, taken;
    if (place == list.options.size() || !was.contains('=') || !value_in(trimmed(was.substr(was.find('=') + 1)), &value) || !misfit(list.options[place], value, &taken).empty()) continue;
    std::vector<string> all = rows_of(out);
    if (std::ranges::any_of(all, [&](const string& each) { return is_of(each, name, false); })) continue;
    *std::ranges::find(all, row) = row_of(name, taken) + end_of(row);
    out.clear();
    for (const string& each : all) out += each;
    again->push_back(name);
  }
  return out;
}

string Options::set_aside(const string& text, const std::vector<std::pair<int, string>>& these) {
  std::vector<string> rows = rows_of(as_utf8(text));
  for (const auto& [n, why] : these)
    if (n > 0 && std::size_t(n) <= rows.size()) {
      string& row = rows[std::size_t(n) - 1];
      const string end = end_of(row);
      row = aside + why + ": " + trimmed(row.substr(0, row.size() - end.size())) + end;
    }
  string out;
  for (const string& row : rows) out += row;
  return out;
}

fs::path options_of_home(const fs::path& home) { return home.filename() == "session" ? home.parent_path() / "config.txt" : fs::path{}; }

} // namespace living
