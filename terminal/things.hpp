#pragma once

// What in somebody's words is a thing, and not only letters: a command, a line for a shell, a file that is there. It is found in
// the words as they are shown, so that what is done with it is what was seen. No window and no session is in here, and nothing
// is looked at: whoever asks says what a line means and what is there.
//
// The words are somebody else's. Whatever an eye would miss in a line makes it no thing at all: signs that do not show or that
// turn the direction, letters that look like others, a gap that pushes the rest out of sight, a line that is only half of one.

#include "line.hpp"

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace terminal {

struct Thing {
  enum class Kind {
    Command, ///< a line of WeaverOS's
    Shell,   ///< a line for PowerShell, or the person's shell
    File     ///< a file or a folder that is there
  };
  Kind kind = Kind::Command;
  std::size_t at = 0, size = 0; ///< in the words
  std::string line;             ///< what would be done, or the whole path
  int block = 0;                ///< of rows that belong together: the same number, in their order; 0: it stands alone
  bool operator==(const Thing&) const = default;
};

struct Eyes {
  std::function<bool(const std::string& line)> command; ///< whether the terminal can do something with this line, on any day
  /// Whether something is there, by a whole path; nothing: it is not known yet, and is asked for.
  std::function<std::optional<bool>(const std::string& path)> there;
  std::function<bool(const std::string& words)> elsewhere; ///< it names another PC, which a look alone would tell of this person
};

/// In their order. `whole`: the words are one line that somebody typed at the prompt, and it counts as if it stood in `backticks`.
std::vector<Thing> things_in(const std::string& words, const Eyes& eyes, bool whole = false);

/// Whether a line is just what it looks like.
bool as_it_looks(const std::string& line);
/// The rows that come after this one in its block and are of its kind.
std::vector<std::string> after(const std::vector<Thing>& all, const Thing& one);

/// What can be done with it, by the names that actions.hpp has, the first of them by a click. `more`: others come after it.
std::vector<const char*> deeds_of(const Thing& one, bool more = false);

/// Whether a line is sound on any day: with a session there, and every program. A sentence is none, and nor is `root`, which is
/// opened by one's own hand alone.
bool sound(const std::string& line, const Around& around);

} // namespace terminal
