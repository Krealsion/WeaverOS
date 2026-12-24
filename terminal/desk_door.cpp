#include "desk_door.hpp"
#include "line_words.hpp"

#include <zengine/kept.hpp>
#include <zengine/words.hpp>

#include <algorithm>
#include <format>

namespace terminal {

namespace {
constexpr std::size_t most_letters = 2000, most_lines = 50;

/// The letter at `at`, which goes on behind it. What is no letter is given byte by byte.
char32_t next(const std::string& s, std::size_t& at) {
  const auto b = [&](std::size_t i) { return i < s.size() ? std::uint8_t(s[i]) : std::uint8_t(0); };
  const std::uint8_t first = b(at);
  const std::size_t more = first >= 0xf0 ? 3 : first >= 0xe0 ? 2 : first >= 0xc0 ? 1 : 0;
  char32_t c = more == 3 ? first & 7 : more == 2 ? first & 15 : more == 1 ? first & 31 : first;
  for (std::size_t i = 1; i <= more; ++i) {
    if ((b(at + i) & 0xc0) != 0x80) return ++at, first;
    c = c << 6 | (b(at + i) & 63);
  }
  return at += more + 1, c;
}
/// What steers, and is no letter at all.
bool steers(char32_t c) { return c < 0x20 || (c >= 0x7f && c < 0xa0) || c == 0x2028 || c == 0x2029; }
/// What shows nothing, or a space that parts no two words.
bool unseen(char32_t c) {
  return steers(c) || c == 0xa0 || c == 0xad || c == 0x34f || c == 0x61c || c == 0x115f || c == 0x1160 || c == 0x1680 || c == 0x17b4 || c == 0x17b5 || (c >= 0x180b && c <= 0x180f) ||
         (c >= 0x2000 && c <= 0x200f) || (c >= 0x202a && c <= 0x202f) || (c >= 0x205f && c <= 0x206f) || c == 0x2800 || c == 0x3000 || c == 0x3164 || (c >= 0xfe00 && c <= 0xfe0f) ||
         c == 0xfeff || c == 0xffa0 || (c >= 0xfff0 && c <= 0xfffb) || (c >= 0xe0000 && c <= 0xe0fff);
}
/// Greek, Cyrillic, Armenian, Cherokee, and letters made for formulas or for East Asia's rows: some of them look as ours do.
bool alike(char32_t c) {
  return (c >= 0x370 && c <= 0x58f) || (c >= 0x13a0 && c <= 0x13ff) || (c >= 0x1d00 && c <= 0x1dbf) || (c >= 0x1f00 && c <= 0x1fff) || (c >= 0x2100 && c <= 0x214f) || (c >= 0x2c60 && c <= 0x2c7f) ||
         (c >= 0xa640 && c <= 0xa69f) || (c >= 0xab30 && c <= 0xabbf) || (c >= 0xff01 && c <= 0xff5e) || (c >= 0x1d400 && c <= 0x1d7ff) || c == 0x2044 || c == 0x2215 || c == 0x29f8;
}

std::string wrong_in(const std::string& line, bool shell) {
  if (trimmed(line).empty()) return "there is nothing in it";
  if (zen::detail::whole_text(line) != line) return "some of it is no text";
  std::size_t letters = 0;
  for (std::size_t at = 0; at < line.size(); ++letters) {
    const char32_t c = next(line, at);
    if (c == '\n' || c == '\r') return "it has more than one line in it";
    if (steers(c)) return std::format("it has a letter in it that steers: <{:02X}>", std::uint32_t(c));
    if (shell && unseen(c)) return std::format("it has a letter in it that does not show, and a shell would be given it: <{:04X}>", std::uint32_t(c));
  }
  if (letters > most_letters) return std::format("it has {} letters, and {} go", letters, most_letters);
  if (shell) return {};
  const std::string first = small(words_of(line).front().text);
  if (first == "root" || first == "desk-is") return "`" + first + "` is typed by the person, and handed in by nobody";
  return {};
}
} // namespace

Handed handed_of(const std::string& row) {
  Handed out;
  const auto all = zen::Kept::from_text(row);
  if (!all || !all->map()) return out;
  const auto text = [&](const char* name) { const zen::Kept* v = all->find(name); return v && v->as_text() ? *v->as_text() : std::string{}; };
  out.id = text("id");
  if (out.id.size() > 256) out.id.clear();
  out.from = text("from"), out.named = !out.from.empty();
  if (!good_name(out.from)) out.from.clear();
  if (const zen::Kept* put = all->find("put")) {
    out.what = Handed::What::Put;
    if (!put->as_text()) return out.wrong = "it is no line", out;
    out.lines = {*put->as_text()};
  } else if (const zen::Kept* shell = all->find("shell")) {
    out.what = Handed::What::Shell, out.in = text("in");
    if (shell->as_text()) out.lines = {*shell->as_text()};
    if (shell->list())
      for (const zen::Kept& each : *shell->list()) out.lines.push_back(each.as_text() ? *each.as_text() : std::string{});
    if (out.lines.empty() || out.lines.size() > most_lines) return out.wrong = std::format("it wants a line, and at most {} of them", most_lines), out;
  } else return out;
  for (const std::string& line : out.lines)
    if (out.wrong = wrong_in(line, out.what == Handed::What::Shell); !out.wrong.empty()) break;
  return out;
}

std::string row_of_words(const std::vector<std::pair<std::string, std::string>>& all) {
  std::string out = "{";
  for (const auto& [name, words] : all) {
    out += (out.size() > 1 ? ", \"" : "\"") + name + "\": ";
    if (name == "door" || name == "line" || name == "takes" || name == "close") { // a number, or a list, written already
      out += words;
      continue;
    }
    out += '"';
    for (const char c : words) {
      if (c == '"' || c == '\\') out += '\\', out += c;
      else if (std::uint8_t(c) < 0x20) out += std::format("\\u{:04x}", std::uint32_t(std::uint8_t(c)));
      else out += c;
    }
    out += '"';
  }
  return out + "}";
}

std::string plain_view(const std::string& s) {
  std::string out;
  for (std::size_t at = 0; at < s.size();) {
    const std::size_t from = at;
    const char32_t c = next(s, at);
    if (unseen(c)) out += std::format("<{:04X}>", std::uint32_t(c));
    else out += s.substr(from, at - from);
  }
  return out;
}

std::string odd_in(const std::string& s) {
  std::string hidden, looks, in_word;
  bool ours = false;
  const auto word_ends = [&] {
    if (ours && !in_word.empty() && looks.find(in_word) == std::string::npos) looks += (looks.empty() ? "" : ", ") + in_word;
    ours = false, in_word.clear();
  };
  for (std::size_t at = 0; at < s.size();) {
    const std::size_t from = at;
    const char32_t c = next(s, at);
    if (unseen(c)) {
      const std::string is = std::format("<{:04X}>", std::uint32_t(c));
      if (hidden.find(is) == std::string::npos) hidden += (hidden.empty() ? "" : " ") + is;
    } else if (alike(c)) in_word += (in_word.empty() ? "" : " ") + s.substr(from, at - from) + std::format(" (U+{:04X})", std::uint32_t(c));
    else if (c == ' ' || c == '"' || c == '=') word_ends();
    else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) ours = true;
  }
  word_ends();
  std::string out;
  if (!hidden.empty()) out = "it holds letters that do not show: " + hidden;
  if (!looks.empty()) out += (out.empty() ? "" : "; and ") + std::string("letters of another alphabet that look like ours: ") + looks;
  return out;
}

} // namespace terminal
