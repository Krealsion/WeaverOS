#pragma once

// Letters as one reads them: which of them make one talk, when each was written, and who is who in it. The letters are the
// session's (core/mail); no window and no session is in here.

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace terminal {

struct Written {
  std::int64_t n = 0;
  std::string from, to, about, text, at;
};
using AllWritten = std::map<std::int64_t, Written>; ///< by their numbers

/// Whom it was exchanged with, seen from `me`: who wrote it, or whom it went to.
std::string other_in(const Written& w, const std::string& me);
/// The letters of the talk that `n` is in, the oldest first: with an `about` all of that name, whoever wrote them; without one,
/// what went between the same two and has none either.
std::vector<const Written*> talk_of(const AllWritten& all, std::int64_t n, const std::string& me);
/// Those with this name, in either direction, or about this; both empty: all. The newest first.
std::vector<const Written*> letters_with(const AllWritten& all, const std::string& name, const std::string& about, const std::string& me);
/// Whether all of these words are in it, in any order and as parts of words too: in what it says, who wrote it, to whom, about what,
/// or its number, as `#12` says it. No words: yes.
bool has_words(const Written& w, const std::string& words);
/// What it says in one row, beginning a little before the first of these words where that is far behind its beginning.
std::string around_words(const Written& w, const std::string& words);
/// The last that came to `me`, from `name` where one is given; null: there is none.
const Written* last_to(const AllWritten& all, const std::string& name, const std::string& me);
/// "to you, about realm".
std::string whom_and_what(const Written& w, const std::string& me);
/// "today, 08:12", "yesterday, 23:50", "23 December, 11:02", and with the year when it is another one.
std::string told_when(const std::string& at, std::int64_t now);
std::string told_when(std::int64_t moment, std::int64_t now); ///< the same of a moment as a clock counts it

} // namespace terminal
