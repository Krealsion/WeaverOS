#pragma once

// What stands between two fences belongs together: it is one thing, with its steps in their order, or it is none. No window and no
// shell is in here.
//
// The words are somebody else's, and what is run is what was seen. So a block in which an eye would miss anything is no thing at all,
// and nor are its rows; one in which some row is neither a word of WeaverOS's nor a line for a shell is words with rows in them.

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace terminal {

/// One step. It may have several rows, where the shell would ask for more of it.
struct Step {
  bool shell = false; ///< for PowerShell, or the person's own; else a word of WeaverOS's
  std::string line;
  std::size_t at = 0, size = 0; ///< in the words
  bool operator==(const Step&) const = default;
};
struct BlockRow {
  std::size_t at = 0; ///< in the words
  std::string words;  ///< without its end
};
struct Block {
  enum class Is {
    Whole, ///< all of it is steps
    Words, ///< its rows are what they are, each by itself
    None   ///< somebody would have it read as something else than it is
  };
  Is is = Is::Words;
  std::vector<Step> steps;
};
struct BlockEyes {
  std::function<bool(const std::string& line)> command; ///< a word of WeaverOS's
  std::function<bool(const std::string& line)> shell;   ///< it looks like one for a shell
  std::function<bool(const std::string& words)> elsewhere; ///< it names another PC
};
/// `for_shell`: its fence says that it is for one. Then all of it is, whatever words WeaverOS has besides.
Block block_of(const std::vector<BlockRow>& rows, bool for_shell, const BlockEyes& eyes);

/// Whether a shell would wait for more of this after an Enter: a quote, a bracket or a pipe is open. `odd`: in a way that is not
/// followed here.
bool asks_for_more(const std::string& rows, bool powershell, bool* odd = nullptr);

} // namespace terminal
