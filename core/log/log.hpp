#pragma once

// The session's logs, `living.log`: what happened, found and read again by whoever may read it.
//
// The shared one (`of` empty) is what happened in the session, and what its agents wrote into it for
// each other: every guest, piece and weave may read all of it. A person has one of their own, `of`
// their name: only they, and the guests named as its readers in the guests file, may read it. Who
// asks is told by who sent the ask, never by the ask, and anybody else is told what is told about a
// name that is nobody's: that there is no such log. Each log is numbered by itself, so a number that
// is not there says nothing of another's.
//
// Look, Show and Write are answered by Entries.

#include <zengine/messages.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace living::log {

inline constexpr const char* role = "living.log";

/// One thing that happened. `n` counts from 1 in its own log; `at` is local time; `by` is the piece it
/// is about or the guest that wrote it, and empty for the session itself.
struct Entry {
  std::int64_t n = 0;
  std::string at, by, words;
  bool trouble = false;
  ZENGINE_SHAPE(Entry, "living.log.Entry", 1, ZEN_FIELDS(n, at, by, words, trouble));
};

/// The last `most` entries, or, with `since` 0 or more, the first `most` after that number. With
/// `words`, only those that hold them, whatever their case.
struct Look {
  std::string of, words;
  std::int64_t since = -1, most = 30, tag = 0;
  ZENGINE_SHAPE(Look, "living.log.Look", 1, ZEN_FIELDS(of, words, since, most, tag));
};
/// One entry, by its number.
struct Show {
  std::string of;
  std::int64_t n = 0, tag = 0;
  ZENGINE_SHAPE(Show, "living.log.Show", 1, ZEN_FIELDS(of, n, tag));
};
/// Put something in: signed with the asker's name. A person's own log takes only what they write.
struct Write {
  std::string of, words;
  std::int64_t tag = 0;
  ZENGINE_SHAPE(Write, "living.log.Write", 1, ZEN_FIELDS(of, words, tag));
};
struct Entries {
  std::string of;
  std::int64_t tag = 0;
  bool ok = false;
  std::int64_t next = 0; ///< look again with this as `since` for what is newer
  std::vector<Entry> entries;
  std::string words; ///< why there are none
  ZENGINE_SHAPE(Entries, "living.log.Entries", 1, ZEN_FIELDS(of, tag, ok, next, entries, words));
};

/// One log, a file of lines a person can read as they are:
///   2026-12-23 02:07:01 TROUBLE [counter] what happened
///       and the rest of it, when it has more lines
class Book {
public:
  static constexpr std::int64_t kMost = 400; ///< entries handed over at once
  static constexpr std::size_t kLongest = 64000; ///< the words of one that somebody writes, in bytes: no more of it is read again
  explicit Book(std::filesystem::path file);
  /// Its number; 0 when the file would not take it.
  std::int64_t write(const std::string& at, const std::string& by, const std::string& words, bool trouble);
  Entries look(const Look& m) const;
  std::optional<Entry> entry(std::int64_t n) const;
  std::int64_t count() const { return std::int64_t(_starts.size()); }

private:
  std::filesystem::path _file;
  std::vector<std::uint64_t> _starts; ///< where in the file each entry begins
  std::uint64_t _end = 0;
};

/// Words as a log keeps them: later lines set in, so that none can pass for an entry of its own, and
/// nothing in them that steers a screen.
std::string as_said(const std::string& words);

} // namespace living::log
