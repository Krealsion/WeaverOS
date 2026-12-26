#pragma once

// A program on the screen: what it writes drawn as cells in a box, and the keys, the mouse and pasted
// words handed to it. Used by a tab of the terminal and by a window of its own alike. The box is all a
// program can draw in: what stands around it is the terminal's.

#include "cells.hpp"
#include "program.hpp"
#include "shell_says.hpp"

#include <zengine/font.hpp>
#include <zengine/graphics.hpp>
#include <zengine/input.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace terminal {

class Pane {
public:
  /// `command`: as it was typed. `line`: what is started for it.
  /// `door`: what it is given of one (desk_door.hpp); it lives at least until the program was started.
  Pane(std::string command, const Start& line, const std::filesystem::path& folder, std::function<void()> wake, class Door* door = nullptr);

  const std::string& command() const { return _command; }
  /// The program's own name, for a tab: "htop".
  std::string name() const;
  /// Where it stands and how large its letters are: the program starts once this is known, and is told
  /// when it is another.
  void place(const zen::Rectangle& box, double size);
  /// Take what it wrote. Whether anything did change.
  bool update(double dt);
  /// What the person does, while it is in front. Shift with the mouse chooses words, also where the
  /// program wants the mouse; Ctrl+Shift+C copies them, which `copied` then has.
  /// `no_enter`: an Enter is not handed on.
  void hears(const zen::Input& input, bool no_enter = false);
  std::string copied() { return std::exchange(_copied, {}); }
  /// Linux' other clipboard: words that have just been chosen, and that the middle button asks for what is there.
  std::string picked() { return std::exchange(_picked, {}); }
  bool wants_picked() { return std::exchange(_wants_picked, false); }
  void paste(const std::string& words);
  /// Words typed for the person, as a line that they did not enter; it does not count as used by them for that.
  void types(const std::string& words);
  void enters(); ///< Enter, for the person who said so
  /// It is a shell that says where it stands, by this word (shell_says.hpp).
  void listen(std::string word) { _word = std::move(word); }
  const ShellSays& shell() const { return _shell; }
  /// Known, and not guessed: it waits for a line, and nothing is typed there.
  bool waits() const;
  /// What stands before its cursor in the line that it is in, however many rows that takes; and whether anything stands behind it.
  std::string before_cursor(bool* behind = nullptr) const;
  const Program* program() const { return _program.get(); }
  void draw(zen::Graphics& g, bool in_front) const;
  /// Told when the window comes to the front and leaves it.
  void focus(bool on);

  std::optional<unsigned long> ended() const { return _ended; }
  double ran() const { return _ran; } ///< seconds
  bool was_used() const { return _used || _screen.whole_screen() || _took_whole; }
  /// All it wrote, as lines, for one that has only said something and ended.
  std::string said() const;
  const Screen& screen() const { return _screen; }
  std::size_t up() const { return _up; }
  zen::Rectangle caret() const; ///< where its cursor stands
  zen::Vector2 letter() const { return _cell; } ///< how large one is

private:
  void send(std::string_view bytes); ///< what somebody typed, or was typed for them
  const Cell* cell(int row, int x) const; ///< `row` counts from the first of the past
  std::string chosen() const;

  std::string _command;
  Screen _screen{80, 24};
  std::shared_ptr<const zen::Font> _font;
  std::unique_ptr<Program> _program;
  std::optional<unsigned long> _ended;
  zen::Rectangle _box;
  double _ran = 0, _size = 16;
  zen::Vector2 _cell{8, 16};
  bool _used = false, _took_whole = false;
  Start _line;
  std::filesystem::path _folder;
  std::function<void()> _wake;
  Door* _door = nullptr;
  std::size_t _up = 0;   ///< rows up from the end, into the past
  double _wheel = 0;
  struct Place {
    int row = 0, x = 0;
    auto operator<=>(const Place&) const = default;
  };
  Place _from, _to;
  bool _choosing = false;
  int _held = -1, _was_x = -1, _was_y = -1;
  std::string _copied, _picked;
  bool _wants_picked = false;
  std::string _word;
  ShellSays _shell;
  bool _touched = false; ///< something was sent since the last Enter, or since it came to its prompt
};

} // namespace terminal
