#pragma once

// Small things more than one part of the session does.

#include <replace.hpp>

#include <algorithm>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>

namespace living {

namespace fs = std::filesystem;

inline std::string utf8(const fs::path& p) {
  const std::u8string s = p.u8string();
  return {s.begin(), s.end()};
}
inline fs::path path_of(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }

inline std::string local_time() {
  const std::time_t t = std::time(nullptr);
  std::tm tm{};
#if defined(_WIN32)
  localtime_s(&tm, &t);
#else
  localtime_r(&t, &tm);
#endif
  char out[32];
  std::strftime(out, sizeof out, "%Y-%m-%d %H:%M:%S", &tm);
  return out;
}

inline std::optional<std::string> read_file(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  if (!in) return std::nullopt;
  return std::string(std::istreambuf_iterator<char>(in), {});
}

/// The one name of a session's home, however it was said: with a slash at its end, as a shell completes it, by a link, or
/// from the folder one is in. What a person decided is kept beside the home by its name (holds.cpp), and is not to be
/// lost with another.
inline fs::path home_named(const fs::path& said) {
  std::error_code bad;
  fs::path at = fs::absolute(said);
#if defined(_WIN32)
  at = at.lexically_normal(); // a link stays one there: there are homes that are known by it
#else
  if (const fs::path real = fs::weakly_canonical(at, bad); !bad) at = real;
#endif
  return at.has_filename() ? at : at.parent_path();
}

/// Whether this file is a WebAssembly module, which runs in Loom's box: it reaches its window and what it is let
/// say, and no file, no network and no program. All else is native code, and can do what its person can. Told by
/// its first bytes, as Loom tells it, and never by its name.
inline bool is_boxed(const fs::path& file) {
  char first[4] = {};
  std::ifstream in(file, std::ios::binary);
  return in.read(first, 4) && first[0] == '\0' && first[1] == 'a' && first[2] == 's' && first[3] == 'm';
}

/// Whether this file is a library at all, by its first bytes: of Windows, of Linux, or a WebAssembly module. What is no plain
/// file, such as a pipe, is not opened to find that out, as nobody knows when it answers.
inline bool is_library(const fs::path& file) {
  std::error_code bad;
  if (!fs::is_regular_file(file, bad)) return false;
  char first[4] = {};
  std::ifstream in(file, std::ios::binary);
  if (!in.read(first, 4)) return false;
  const std::string_view begins(first, 4);
  return begins.starts_with("MZ") || begins == "\x7f" "ELF" || is_boxed(file);
}

/// No more than this many bytes of it, cut where a letter ends.
inline std::string short_of(const std::string& words, std::size_t most) {
  if (words.size() <= most) return words;
  while (most > 0 && (std::uint8_t(words[most]) & 0xC0) == 0x80) --most;
  return words.substr(0, most) + "...";
}

/// Written beside and moved into place, so that a reader never finds half of it. False when the disk would not take all
/// of it: then what was there before is there still.
inline bool write_file(const fs::path& p, const std::string& bytes) {
  const fs::path tmp = p.string() + ".tmp";
  std::error_code e;
  bool whole = false;
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    out.write(bytes.data(), std::streamsize(bytes.size()));
    whole = bool(out.flush()); // until then a full disk has said nothing
  }
  if (!whole) return fs::remove(tmp, e), false;
  return replaced([&] { return fs::rename(tmp, p, e), !e; });
}

/// Whether two names are one: Windows makes no difference between large and small letters in them.
inline bool same_name(const std::string& a, const std::string& b) {
  const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; };
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [&](char x, char y) { return low(x) == low(y); });
}

/// What a piece, a weave or an application may be called.
inline bool good_name(const std::string& name) {
  if (name.empty() || name.size() > 64) return false;
  return std::all_of(name.begin(), name.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
  });
}

/// Held's words begin with the piece's or weave's name, which a note already carries.
inline std::string without_name(const std::string& words, const std::string& name) {
  return words.starts_with(name + ": ") ? words.substr(name.size() + 2) : words;
}

} // namespace living
