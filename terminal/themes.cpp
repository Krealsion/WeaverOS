#include "themes.hpp"
#include "line_words.hpp"

#include <zengine/assets.hpp>

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>
#include <set>

namespace terminal {

namespace fs = std::filesystem;
using living::theme::Problem;
using living::theme::Theme;
using living::theme::Value;
using zen::detail::utf8;

namespace {

constexpr std::string_view ending = ".theme";
constexpr std::size_t most = 64 * 1024, most_said = 12;

/// "ember" of "Ember.theme", as names are compared.
std::string plain(const std::string& name) {
  const std::string s = small(trimmed(name));
  return s.ends_with(ending) ? s.substr(0, s.size() - ending.size()) : s;
}
/// A file of that kind in the folder itself, and no link to one elsewhere: its name without the ending. Or nothing.
std::string theme_in(const fs::directory_entry& e) {
  std::error_code none;
  if (e.symlink_status(none).type() != fs::file_type::regular || none) return {};
  const std::string name = utf8(e.path().filename());
  return small(name).ends_with(ending) && name.size() > ending.size() ? name.substr(0, name.size() - ending.size()) : std::string{};
}
std::optional<std::string> text_of(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  if (!in) return std::nullopt;
  std::string out(most + 1, '\0'); // as much as shows that it is too large
  in.read(out.data(), std::streamsize(out.size()));
  out.resize(std::size_t(in.gcount()));
  return out;
}
/// How many letters are other, added or left out between two names.
std::size_t apart(const std::string& a, const std::string& b) {
  std::vector<std::size_t> row(b.size() + 1);
  for (std::size_t j = 0; j <= b.size(); ++j) row[j] = j;
  for (std::size_t i = 1; i <= a.size(); ++i) {
    std::size_t before = std::exchange(row[0], i);
    for (std::size_t j = 1; j <= b.size(); ++j) before = std::exchange(row[j], std::min({row[j] + 1, row[j - 1] + 1, before + (a[i - 1] != b[j - 1])}));
  }
  return row[b.size()];
}

/// Words out of a theme, as they are shown in a sentence of ours: short, on one row, and never as something that could be clicked,
/// as whoever wrote the theme may be anybody.
std::string theirs(const std::string& words, std::size_t longest) {
  std::string out = harmless(words);
  std::ranges::replace(out, '`', '\'');
  if (out.size() <= longest) return out;
  while (longest > 0 && (std::uint8_t(out[longest]) & 0xc0) == 0x80) --longest;
  return out.substr(0, longest) + "...";
}
/// What may be names in a value: `readable(ink)` has `readable` and `ink`.
void names_in(const std::string& value, std::set<std::string>* out) {
  std::string now;
  for (const char c : value + " ")
    if (std::isalnum(std::uint8_t(c)) || c == '.' || c == '-' || c == '_') now += c;
    else if (!now.empty()) out->insert(Theme::key(std::exchange(now, {})));
}

} // namespace

std::vector<ThemeThere> Themes::all() const {
  std::vector<ThemeThere> out, own;
  std::error_code none;
  for (const auto& e : fs::directory_iterator(_folder, none))
    if (const std::string name = theme_in(e); !name.empty()) own.push_back({name, theirs(Theme::parse(text_of(e.path()).value_or("")).name(), 60), true});
  std::ranges::sort(own, {}, [](const ThemeThere& t) { return small(t.name); });
  for (const std::string& name : came_with())
    if (std::ranges::none_of(own, [&](const ThemeThere& t) { return small(t.name) == name; })) out.push_back({name, Theme::parse(came_with(name)).name(), false});
  out.insert(out.end(), own.begin(), own.end());
  return out;
}

fs::path Themes::file_of(const std::string& name) const {
  std::error_code none;
  fs::path near;
  const std::string wanted = plain(name);
  if (wanted.empty()) return {};
  for (const auto& e : fs::directory_iterator(_folder, none))
    if (const std::string is = theme_in(e); !is.empty() && small(is) == wanted) {
      if (is == name) return e.path(); // on Linux two may differ in this alone
      if (near.empty() || e.path() < near) near = e.path();
    }
  return near;
}

Themes::Read Themes::read(const std::string& name) const {
  Read out;
  std::vector<Problem> problems;
  const auto find = [&](const std::string& of) -> std::optional<std::string> {
    if (const fs::path file = file_of(of); !file.empty()) return out.from.push_back(file), text_of(file);
    const std::string_view ours = came_with(plain(of));
    return ours.empty() ? std::nullopt : std::optional<std::string>(ours);
  };
  const auto text = find(name);
  out.there = text.has_value();
  const std::string file = out.from.empty() ? plain(name) + std::string(ending) : utf8(out.from.front().filename());
  // One of ours may be `from` one of ours, whatever the person has by that name: then it is theirs, as they wanted it.
  const Theme t = Theme::parse(text.value_or(""), &problems, file, find, came_with("dark"));
  out.look = look_from(t);
  for (const Problem& p : problems) out.troubles.push_back(theirs(p.file, 60) + (p.line ? std::format(", row {}: {}. As in `dark` meanwhile", p.line, theirs(p.words, 200)) : ": " + theirs(p.words, 200)));
  if (text && text->size() > most) out.troubles.resize(1);
  // A name that nothing here goes by, and that is close to one that does: what the older kit's calendar has is no mistake.
  std::set<std::string> known, used;
  for (const LookName& n : look_names()) known.insert(n.name);
  for (const char* other : {"text-size", "font"}) known.insert(other);
  for (const std::string& n : t.names()) names_in(t.value(n)->written, &used);
  for (const std::string& n : t.names()) {
    if (known.contains(n) || used.contains(n) || n.find('.') != std::string::npos) continue;
    std::string near;
    std::size_t least = std::max<std::size_t>(1, n.size() / 3) + 1;
    for (const std::string& each : known)
      if (const std::size_t far = apart(n, each); far < least) least = far, near = each;
    if (!near.empty()) out.troubles.push_back(std::format("{}, row {}: nothing here is called '{}'. `{}` perhaps?", theirs(t.value(n)->file, 60), t.value(n)->line, theirs(n, 60), near));
  }
  if (const auto r = t.number("rounded"); r && (*r < 0 || *r > 16)) out.troubles.push_back(std::format("{}, row {}: `rounded` goes from 0 to 16", theirs(t.value("rounded")->file, 60), t.value("rounded")->line));
  for (const LookName& n : look_names()) // `accent: 12` is read, and is no colour
    if (const Value* v = t.value(n.name); v && (v->kind == Value::Kind::Number) != (std::string_view(n.name) == "rounded")) out.troubles.push_back(std::format("{}, row {}: `{}` wants {}", theirs(v->file, 60), v->line, n.name, std::string_view(n.name) == "rounded" ? "a number" : "a colour"));
  if (out.troubles.size() > most_said) {
    const std::size_t more = out.troubles.size() - most_said;
    out.troubles.resize(most_said), out.troubles.push_back(std::format("{}: and {} more of its rows", file, more));
  }
  return out;
}

Look Themes::with_own(const std::string& name, const std::vector<std::pair<std::string, std::string>>& colours) const {
  const auto find = [&](const std::string& of) -> std::optional<std::string> {
    if (const fs::path file = file_of(of); !file.empty()) return text_of(file);
    const std::string_view ours = came_with(plain(of));
    return ours.empty() ? std::nullopt : std::optional<std::string>(ours);
  };
  std::string text = "from " + name + ".theme\n";
  for (const auto& [of, is] : colours) text += of + ": " + is + "\n";
  return look_from(Theme::parse(text, nullptr, "a place", find, came_with("dark")));
}

std::string Themes::stamps_of(const std::vector<fs::path>& files) {
  std::string out;
  for (const fs::path& f : files) {
    std::error_code none, bad;
    const auto when = fs::last_write_time(f, none);
    const auto size = fs::is_directory(f, bad) ? 0 : fs::file_size(f, bad);
    out += none ? "gone " : std::format("{}/{} ", when.time_since_epoch().count(), bad ? 0 : size);
  }
  return out;
}

std::string Themes::fresh(const std::string& title, const std::string& like) const {
  const auto find = [&](const std::string& of) -> std::optional<std::string> {
    if (const fs::path file = file_of(of); !file.empty()) return text_of(file);
    const std::string_view ours = came_with(plain(of));
    return ours.empty() ? std::nullopt : std::optional<std::string>(ours);
  };
  const Theme was = Theme::parse(find(like).value_or(""), nullptr, like, find, came_with("dark"));
  std::set<std::string> exact; // those whose own words mean something else here, as they name what only that theme has
  for (int again = 0;; ++again) {
    std::string out = "# A theme of yours. What you save is seen at once, and a mistake is said with its row.\n"
                      "# Take a row out that you do not want to say: it is as in `dark` then.\n"
                      "# A colour is #rrggbb, or another name's, and changed as you like: `panel lighter 0.1`, `accent mixed panel 0.8`,\n"
                      "# `accent rotated 120`, `text faded 0.5`, `readable(accent)`. What could not be read is made so, and you are told.\n"
                      "theme " + title + "\n";
    for (const LookName& n : look_names()) {
      if (n.under) out += std::string("\n# ") + n.under + "\n";
      const Value* v = was.value(n.name);
      std::string is = !v ? "" : v->kind == Value::Kind::Number ? std::format("{}", v->number) : v->kind == Value::Kind::Words ? "" : exact.contains(n.name) ? living::theme::hex_of(v->screen) : v->written;
      if (is.empty()) continue;
      std::string row = std::string(n.name) + ": " + is;
      row.append(row.size() < 34 ? 34 - row.size() : 1, ' ');
      out += row + "# " + n.says + "\n";
    }
    const Theme now = Theme::parse(out, nullptr, "", {}, came_with("dark"));
    bool same = true;
    for (const LookName& n : look_names())
      if (was.colour(n.name) != now.colour(n.name)) same = false, exact.insert(n.name);
    if (same || again > 3) return out;
  }
}

namespace {
/// Where a row says something for a name: its value, from its first letter to the remark behind it.
struct Row {
  std::size_t at = std::string::npos, end = 0; ///< of the row
  std::size_t value = 0, value_end = 0, remark = std::string::npos;
};
Row last_row(const std::string& text, const std::string& name) {
  Row out;
  for (std::size_t at = 0; at < text.size();) {
    const std::size_t end = std::min(text.find('\n', at), text.size()), colon = text.find(':', at);
    if (colon < end && text[text.find_first_not_of(" \t", at)] != '#' && Theme::key(text.substr(at, colon - at)) == Theme::key(name)) {
      Row r{at, end, std::min(text.find_first_not_of(" \t", colon + 1), end), end, std::string::npos};
      for (std::size_t i = r.value; i < end; ++i)
        if (text[i] == '#' && (i + 1 == end || text[i + 1] == ' ' || text[i + 1] == '\t')) {
          r.remark = r.value_end = i;
          break;
        }
      while (r.value_end > r.value && (text[r.value_end - 1] == ' ' || text[r.value_end - 1] == '\t')) --r.value_end;
      out = r;
    }
    at = end + 1;
  }
  return out;
}
std::string plain_rows(std::string text) { return std::erase(text, '\r'), text; }
} // namespace

std::string Themes::text(const std::string& theme) const {
  const fs::path file = file_of(theme);
  return file.empty() ? std::string{} : plain_rows(text_of(file).value_or(""));
}
std::string Themes::said(const std::string& theme, const std::string& name) const {
  const std::string all = text(theme);
  const Row r = last_row(all, name);
  return r.at == std::string::npos ? std::string{} : all.substr(r.value, r.value_end - r.value);
}
std::string Themes::with(std::string text, const std::string& name, const std::string& value) {
  text = plain_rows(std::move(text));
  const Row r = last_row(text, name);
  if (r.at == std::string::npos) return value.empty() ? text : text + (text.empty() || text.ends_with('\n') ? "" : "\n") + name + ": " + value + "\n";
  if (value.empty()) return text.erase(r.at, std::min(r.end + 1, text.size()) - r.at);
  std::string row = text.substr(r.at, r.value - r.at) + value;
  if (r.remark != std::string::npos) { // the remarks stay one under the other
    const std::size_t column = r.remark - r.at;
    row += std::string(row.size() < column ? column - row.size() : 1, ' ') + text.substr(r.remark, r.end - r.remark);
  }
  return text.replace(r.at, r.end - r.at, row);
}
std::string Themes::free_name(const std::string& like) const {
  for (int n = 1;; ++n)
    if (const std::string name = like + (n > 1 ? "-" + std::to_string(n) : ""); !has(name)) return name;
}

std::string Themes::wrong_name(const std::string& name) {
  static const std::set<std::string> taken{"new", "open", "con", "prn", "aux", "nul"};
  const std::string s = small(name);
  if (name.empty() || name.size() > 40) return "a theme's name has 1 to 40 letters";
  if (name != trimmed(name) || std::ranges::any_of(name, [](char c) { const auto u = std::uint8_t(c); return u < 0x80 && !std::isalnum(u) && c != '-' && c != '_' && c != ' '; })) return "a theme's name is letters, digits, spaces, - and _: it is a file's name too";
  if (taken.contains(s) || (s.size() == 4 && (s.starts_with("com") || s.starts_with("lpt")) && std::isdigit(std::uint8_t(s[3])))) return "no theme can be called `" + name + "`";
  return {};
}

} // namespace terminal
