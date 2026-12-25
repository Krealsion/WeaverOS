#pragma once

// A letter as it was meant. Whoever writes one marks what is a heading, a list, a table, a block of commands or a bold word with a
// sign, as in Markdown; here these make how it looks, and the signs themselves are left out.
//
// The words are somebody else's, and nothing in them makes anything but a look. Two things hold whatever stands in them:
// - Nothing is left out but the signs that were understood. What is not known here, or not whole, stays just as it was typed: a link
//   shows where it leads, and a block that never ends has its fence.
// - Each piece says where it stands in the letter as it was written. So what can be clicked in it is found in that, and is shown as
//   such only where it reads here just as it is run (`shown_at`).

#include <cstddef>
#include <string>
#include <vector>

namespace terminal {

struct LookPiece {
  std::size_t at = 0, size = 0; ///< in the letter as it was written
  std::string instead = {};     ///< this is drawn there, and not what was written: the point before a row of a list
  int col = 0, cells = 0;       ///< where it stands in its row, in letters
  bool bold = false, code = false;
};
struct LookRow {
  enum class Is { Words, Heading, Code, Table } is = Is::Words;
  std::vector<LookPiece> pieces;
  bool first = false, last = false; ///< of a block of code, whose ground begins or ends with this one; or of a row in a list
  bool line = false;                ///< one is drawn under it: the head of a table, and its rows where they have several of these
};
/// For a page that is so many letters wide.
std::vector<LookRow> laid_out(const std::string& letter, int across);

struct LookBox {
  std::size_t row = 0;
  int col = 0, cells = 0;
};
/// Where these letters of what was written are seen; nothing, unless all of them are, one after the other and as they were written.
std::vector<LookBox> shown_at(const std::vector<LookRow>& rows, std::size_t at, std::size_t size);

/// Bold words and `words set apart` alone, for one that keeps its rows as they were typed: all that is seen of it, in order.
struct LookSpan {
  std::size_t at = 0, size = 0;
  bool bold = false, code = false;
};
std::vector<LookSpan> spans_of(const std::string& words);

} // namespace terminal
