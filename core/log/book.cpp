#include "log.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <utility>

namespace living::log {

namespace fs = std::filesystem;

namespace {
constexpr std::size_t at_long = 19; // 2026-12-23 02:07:01
constexpr std::size_t most_words = 64 * 1024;

/// Whether an entry begins here: later lines of one are set in.
bool begins(std::string_view line) {
  constexpr std::string_view like = "0000-00-00 00:00:00 ";
  return line.size() >= like.size() && std::ranges::equal(like, line.substr(0, like.size()), [](char l, char c) { return l == '0' ? c >= '0' && c <= '9' : c == l; });
}
std::string small(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
  return s;
}
Entry read(std::int64_t n, std::string text) {
  while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
  Entry e{.n = n, .at = text.substr(0, at_long)};
  std::string rest = text.size() > at_long ? text.substr(at_long + 1) : "";
  if (rest.starts_with("TROUBLE ")) e.trouble = true, rest.erase(0, 8);
  if (const std::size_t end = rest.find("] "); rest.starts_with('[') && end < rest.find('\n')) e.by = rest.substr(1, end - 1), rest.erase(0, end + 2);
  for (std::size_t i = 0; (i = rest.find("\n    ", i)) != std::string::npos; ++i) rest.erase(i + 1, 4);
  e.words = std::move(rest);
  return e;
}
} // namespace

std::string as_said(const std::string& words) {
  std::string out;
  for (const char c : words) {
    if (c == '\n') out += "\n    ";
    else if (c == '\t') out += ' ';
    else if (std::uint8_t(c) >= 32 && c != 127) out += c;
  }
  return out;
}

Book::Book(fs::path file) : _file(std::move(file)) {
  std::ifstream in(_file, std::ios::binary);
  std::string line;
  for (std::uint64_t at = 0; std::getline(in, line); at += line.size() + 1) {
    if (begins(line)) _starts.push_back(at);
    _end = at + line.size() + 1;
  }
}

std::int64_t Book::write(const std::string& at, const std::string& by, const std::string& words, bool trouble) {
  std::string text = at + (trouble ? " TROUBLE " : " ") + (by.empty() ? "" : "[" + by + "] ") + words + "\n";
  std::error_code none;
  // Somebody may have cut the file, or a line may lack its end: it is looked at, and not assumed.
  std::uint64_t size = fs::file_size(_file, none);
  if (none) size = 0, _starts.clear(), _end = 0; // there is none yet, or no more
  else if (size != _end) *this = Book(_file);
  const bool open_line = size > 0 && size < _end;
  if (open_line) text.insert(0, "\n");
  std::ofstream out(_file, std::ios::binary | std::ios::app);
  out << text;
  if (!out.flush()) return 0;
  _starts.push_back(size + open_line), _end = size + text.size();
  return count();
}

std::optional<Entry> Book::entry(std::int64_t n) const {
  if (n < 1 || n > count()) return std::nullopt;
  const std::uint64_t from = _starts[std::size_t(n - 1)], to = n == count() ? _end : _starts[std::size_t(n)];
  std::string text(std::size_t(std::min<std::uint64_t>(to - from, most_words)), '\0');
  std::ifstream in(_file, std::ios::binary);
  in.seekg(std::streamoff(from));
  in.read(text.data(), std::streamsize(text.size()));
  text.resize(std::size_t(in.gcount()));
  if (!begins(text)) return std::nullopt; // the file is not what it was
  return read(n, std::move(text));
}

Entries Book::look(const Look& m) const {
  Entries out{.of = m.of, .tag = m.tag, .ok = true};
  const auto most = std::size_t(std::clamp<std::int64_t>(m.most, 1, kMost));
  const std::string words = small(m.words);
  const auto fits = [&](const Entry& e) { return words.empty() || small(e.by + " " + e.words).find(words) != std::string::npos; };
  if (m.since >= 0) {
    out.next = m.since;
    for (std::int64_t n = m.since + 1; n <= count() && out.entries.size() < most; ++n) {
      out.next = n;
      if (auto e = entry(n); e && fits(*e)) out.entries.push_back(std::move(*e));
    }
  } else {
    out.next = count();
    for (std::int64_t n = count(); n > 0 && out.entries.size() < most; --n)
      if (auto e = entry(n); e && fits(*e)) out.entries.push_back(std::move(*e));
    std::ranges::reverse(out.entries);
  }
  return out;
}

} // namespace living::log
