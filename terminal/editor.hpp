#pragma once

// The two parts of the terminal's window that Zengine has none of: the line, which holds what is
// typed or pasted as it is, several lines too, and the scrollback, whose words can be chosen and
// copied across lines. Both are in a font whose letters are all as wide.

#include "undo.hpp"
#include "keys.hpp"
#include "pointing.hpp"

#include <zengine/ui/components.hpp>
#include <zengine/ui/interface.hpp>

#include <deque>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace terminal {

inline constexpr const char* mono = "machine:monospace";

/// Have a font for the letters of East Asia, once any of these words has one: Zengine falls back on the
/// machine's signs and pictures, and not on these, and they are large to keep for who never sees one.
void ready_letters(std::string_view words);

/// Text broken into lines that fit so many letters, each a piece of it: [from, to).
std::vector<std::pair<std::size_t, std::size_t>> broken(const std::string& text, std::size_t across);
/// The same for a list: a row `word   what it does` that is too long goes on under what it does, and one that is set in under
/// its own beginning. `in`: so many letters are left free before it.
struct Hung {
  std::size_t from = 0, to = 0, in = 0;
};
std::vector<Hung> hung(const std::string& text, std::size_t across);

class LineEditor : public zen::Component {
public:
  explicit LineEditor(std::string* text) : _text(text) { width(zen::fill()); }
  const zen::Rectangle& drawn_caret() const { return _drawn; }
  /// Other words in the place of these, which Ctrl+Z has back.
  void set(std::string words);
  /// A line that somebody else handed in. Ctrl+Z goes no further back than to it, and never has it back once it is gone: it would
  /// stand there as the person's own then.
  void hand(std::string words);
  /// It is about another text from here on, whose changes are its own: Ctrl+Z never brings one into the other.
  void turn_to(std::string* text);
  /// Strokes that came in the same step as the key that brought the keyboard here: they are its next ones.
  void take(std::vector<Stroke> next) { _waits.insert(_waits.end(), next.begin(), next.end()); }
  zen::Key back_key = zen::Key::Z, forth_key = zen::Key::Y; ///< with Ctrl; which they are goes by the keyboard's letters
  std::size_t caret() const { return _caret; }
  void caret_to(std::size_t at) { _caret = _anchor = std::min(at, _text->size()), _blink = 0, _undo.after(_caret); }
  /// Enter went down, and was not already down when the window came up.
  std::function<void()> on_enter;
  /// The text was changed by the person.
  std::function<void()> on_change;
  std::function<void()> on_tab;
  std::function<bool(const Stroke&)> not_mine; ///< a key that does something for the whole window
  bool deaf = false;                           ///< what is typed is for something else just now: it hears it, and takes nothing
  bool elsewhere = false; ///< the keys are in another window of ours: there is no caret here
  bool asleep = false; ///< nobody types: the window rests, and has asked for words itself, so that none is lost
  /// All that came of the keyboard in this step while the line had it, with what was held just then: a Shift that went down
  /// with nothing else is used up by whoever has the keyboard, and the window would not know that it is held.
  std::vector<Stroke> heard() { return std::exchange(_heard, {}); }
  std::function<void(int by)> on_older; ///< the line before or after, of those that were entered
  std::string words() const override { return *_text; }

protected:
  double fit_width(double widest) override { return widest; }
  double fit_height(double width) override;
  void update(double dt) override { _blink += dt; }
  void draw(zen::Graphics& g) override;
  void on_press(zen::Vector2 at) override;
  void on_drag(zen::Vector2 at) override;
  bool on_keys(const zen::Input& input) override;
  bool covers() const override { return true; }
  bool takes_focus() const override { return true; }
  bool focus_on_click() const override { return true; }
  bool takes_words() const override { return !asleep; }
  zen::Cursor cursor(zen::Vector2) const override { return zen::Cursor::Words; }

private:
  bool does(const Stroke& s);
  zen::Rectangle _drawn; ///< the caret, where it was last
  std::vector<Stroke> _waits; ///< for the next step
  std::vector<Stroke> _heard;
  double size_now() const { return theme().text_size; }
  double letter() const { return font(mono)->advance(U'0', size_now()); }
  double tall() const { return font(mono)->line_height(size_now()); }
  std::size_t across(double width) const { return std::size_t(std::max(8.0, width / letter())); }
  std::size_t at(zen::Vector2 where) const;
  void type(std::string_view words);
  void erase_chosen();
  void move(std::size_t to, bool choosing);
  void changed();

  Undo::State state() const { return {*_text, _caret, _anchor}; }

  std::string* _text;
  std::size_t _caret = 0, _anchor = 0;
  Undo _undo;
  bool _handed = false;
  double _blink = 0;
};

/// One thing said: by the terminal, or by somebody else, whose words are shown as theirs.
struct Said {
  enum class By { Terminal, Person, Session, Other, Trouble };
  By by = By::Terminal;
  std::string who;   ///< in the margin
  std::string words; ///< may be many lines; no letter in it steers anything
  std::vector<Thing> things = {}; ///< what in it can be clicked, as it was looked at last
  std::uint64_t looked = 0;       ///< and when that was, by the number that Hands has
};

class Scrollback : public zen::Component {
public:
  Scrollback();
  void say(Said said);
  void clear();
  const std::deque<Said>& all() const { return _all; }
  void page(int by); ///< up is less than 0
  std::string chosen() const;
  void copy_chosen() { ui()->copy(chosen()); }
  std::size_t most = 5000; ///< things said, the oldest let go of first
  bool ctrl = false; ///< it is held: the wheel then makes the letters larger
  std::function<void(int)> on_larger; ///< by so many; less than 0: smaller
  Hands* hands = nullptr; ///< for what is named in the words
  /// Where each thing stands that is seen now: its line, and the middle of its first row. For a check.
  std::vector<std::pair<Thing, zen::Vector2>> spots() const;
  std::vector<Takeable> takeable() const; ///< each with the box of its first row, the last said first
  const zen::Layout* menu() const { return ui() ? ui()->open_menu_now() : nullptr; } ///< the one that is open in this window, whoever opened it
  std::string words() const override;

protected:
  double fit_width(double widest) override { return widest; }
  double fit_height(double) override { return 100; }
  void draw(zen::Graphics& g) override;
  void on_press(zen::Vector2 at) override;
  void on_drag(zen::Vector2 at) override;
  bool on_wheel(zen::Vector2 by) override;
  bool on_keys(const zen::Input& input) override;
  bool covers() const override { return true; }
  bool takes_focus() const override { return true; }
  bool focus_on_click() const override { return false; } // the line keeps the keyboard
  zen::Cursor cursor(zen::Vector2 at) const override { return thing_at(at) ? zen::Cursor::Hand : zen::Cursor::Words; }
  void update(double dt) override;

private:
  /// The things in the rows that are seen, row by row: `what(said, thing, box)`, until it says false.
  template <class F> void each_thing(F what) const;
  const Thing* thing_at(zen::Vector2 where, const Said** in = nullptr, zen::Rectangle* box = nullptr) const;
  void look_for_things();
  bool clicked_only() const;
  struct Row {
    std::size_t said, from, to, in;
    bool first;
  };
  struct Place { ///< a row, and a byte in it
    std::size_t row = 0, at = 0;
    auto operator<=>(const Place&) const = default;
  };
  void lay_rows();
  Place at(zen::Vector2 where) const;
  double letter() const { return font(mono)->advance(U'0', theme().text_size); }
  double tall() const { return font(mono)->line_height(theme().text_size); }
  /// The last of the window's rows is not theirs while there is more under them: that is said there.
  std::size_t in_view() const { return std::size_t(std::max(1.0, box().height / tall() - (_up > 0 ? 1 : 0))); }
  double first_y() const { return box().bottom() - double(std::min(_rows.size() - std::min(_rows.size(), top()), in_view()) + (_up > 0 ? 1 : 0)) * tall(); }
  std::size_t top() const { return _rows.size() > in_view() + _up ? _rows.size() - in_view() - _up : 0; }

  std::deque<Said> _all;
  std::vector<Row> _rows;
  std::size_t _laid = 0, _across = 0;
  std::size_t _who = 10; ///< letters kept for who said it: as many as the longest name wants, within reason
  std::size_t _up = 0; ///< rows up from the end
  Place _from, _to;
  zen::Vector2 _pressed; ///< where the button went down: who hardly moved before it came up clicked, and chose nothing
};

} // namespace terminal
