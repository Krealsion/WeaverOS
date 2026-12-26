#pragma once

// A screen of cells, as a text program sees one: it is fed the bytes the program writes, and holds what
// stands where, in which colours, where the cursor is, and what the program asked for about keys and the
// mouse. It draws nothing and starts nothing, so a test feeds it anything.
//
// What it takes is what xterm does, as far as programs of today use it. What it does not know it passes
// over whole. Nothing a program writes reaches further than this screen: no clipboard, no window, no file.

#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace terminal {

/// A colour: the screen's own, one of 256 by number, or its red, green and blue.
struct Paint {
  enum class Kind : std::uint8_t { Own, Number, Mixed };
  Kind kind = Kind::Own;
  std::uint8_t r = 0, g = 0, b = 0; ///< `r` is the number, when it is one
  bool operator==(const Paint&) const = default;
};

struct Style {
  Paint ink, paper;
  bool bold = false, faint = false, italic = false, underlined = false, swapped = false, hidden = false, struck = false;
  bool operator==(const Style&) const = default;
};

struct Cell {
  std::string letter;     ///< UTF-8, with what is set on top of it; empty: a space
  Style style;
  std::uint8_t wide = 0;  ///< 1: this letter takes the next cell too; 2: it is that next cell
  bool operator==(const Cell&) const = default;
};
using CellRow = std::vector<Cell>;

/// How many cells a letter takes: 0 when it is set on the one before, 1, or 2.
int cells_of(char32_t c);

class Screen {
public:
  static constexpr int kMost = 1000;            ///< columns or rows
  static constexpr std::size_t kPast = 5000;    ///< rows kept that went off the top

  Screen(int columns, int rows);
  void write(std::string_view bytes);
  void resize(int columns, int rows);

  int columns() const { return _columns; }
  int rows() const { return _rows; }
  const CellRow& row(int y) const { return _shown[std::size_t(y)]; }
  /// The rows that went off the top, the oldest first. None while a program has the whole screen.
  const std::deque<CellRow>& past() const { return _past; }
  std::uint64_t went() const { return _went; } ///< how many rows ever scrolled off the top
  /// A row's letters, without the spaces at its end.
  static std::string words(const CellRow& row);
  std::string words() const; ///< of all that is shown

  struct Cursor {
    int x = 0, y = 0;
    bool shown = true;
    enum class Shape { Block, Line, Under } shape = Shape::Block;
  };
  const Cursor& cursor() const { return _cursor; }
  /// What the program calls its window. It is the program's own word.
  const std::string& title() const { return _title; }

  // ---- what the program asked for ----
  bool whole_screen() const { return _other; }   ///< it draws on the screen it goes back from
  bool arrows_as_application() const { return _app_arrows; }
  bool marks_pasted() const { return _mark_pasted; }
  enum class Mouse { None, Presses, Drags, Moves };
  Mouse mouse() const { return _mouse; }
  bool mouse_in_numbers() const { return _mouse_numbers; } ///< as programs of today want it told; else in single letters
  bool wants_focus() const { return _wants_focus; }

  /// What a shell of ours says by its prompt (shell_says.hpp), in its order. The words of any program are in here: who said them is
  /// for whoever knows the word that it has to begin with.
  struct Mark {
    std::string words;
    std::string before; ///< what stood in its row, up to where it was written: a prompt, where nothing in between puts it elsewhere
  };
  std::vector<Mark> take_marks() { return std::exchange(_marks, {}); }
  /// The words up to the cursor, with the rows before it that go on in this one. `behind`: whether something stands after it.
  std::string before_cursor(bool* behind = nullptr) const;
  /// What it is owed as an answer, such as where the cursor is; to be written to it.
  std::string take_answers() { return std::exchange(_answers, {}); }
  /// Goes up each time anything shown is another.
  std::uint64_t changes() const { return _changes; }
  /// How often it rang.
  int bells() const { return _bells; }

private:
  enum class In { Ground, Escape, Sequence, Words, WordsEnd, Charset };
  void letter(char32_t c);
  void control(char c);
  void escape(char c);
  void sequence(char last);
  void styles();
  void private_mode(int which, bool on);
  void said_words();
  int number(std::size_t i, int otherwise) const;
  void line_down();
  void line_up();
  void scroll(int top, int bottom, int by); ///< more than 0: up
  void erase(int y, int from, int to);
  void to(int x, int y);
  void mend_wide(int y, int x);
  void fresh();
  Cell blank() const;
  CellRow blank_row() const { return CellRow(std::size_t(_columns), blank()); }

  int _columns, _rows;
  std::vector<CellRow> _shown, _kept; ///< `_kept`: the usual screen, while the other one is shown
  std::deque<CellRow> _past;
  std::uint64_t _went = 0;
  Cursor _cursor, _saved, _saved_usual;
  Style _style, _saved_style, _saved_usual_style;
  int _top = 0, _bottom = 0;     ///< the rows that scroll, first and last
  bool _wrap_next = false, _wraps = true, _inserts = false, _origin = false, _other = false;
  bool _app_arrows = false, _mark_pasted = false, _wants_focus = false, _lines[2] = {false, false};
  int _charset = 0;
  Mouse _mouse = Mouse::None;
  bool _mouse_numbers = false;
  std::vector<bool> _tabs;
  std::string _title, _answers;
  std::vector<Mark> _marks;
  std::uint64_t _changes = 0;
  int _bells = 0;
  char32_t _last = U' ';

  In _in = In::Ground;
  std::string _held;              ///< a letter's first bytes, or what a sequence or its words hold so far
  char _mark = 0, _between = 0;   ///< '?' and the like before the numbers, ' ' and the like after them
  std::vector<int> _numbers;      ///< -1: not given
  std::uint32_t _parts = 0;       ///< by bit, which numbers are parts of the one before (38:2:...)
  char _words_kind = 0;
  std::string _utf8;
  std::size_t _utf8_wants = 0;
};

} // namespace terminal
