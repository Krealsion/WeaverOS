#pragma once

// What the dialog on Linux shows and what is done in it, with no window in it, so that a test reaches all of it
// (test_sheet.cpp). The question is what the session said it is (session/dialog_linux.cpp) and is never changed: an
// answer is about what stands here.
//
// Three rules hold it to the person:
// - Nothing that is pressed in the first moment is taken, nor while a key is still going: they were busy with
//   something else as it came up.
// - The keyboard begins at Cancel, so that no one key allows anything.
// - What allows is not to be had before the end of what is said was on the screen.

#include <zengine/graphics.hpp>
#include <zengine/types.hpp>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace ask {

inline constexpr int cancel = 0; ///< decides nothing: the question is put off

struct Choice {
  int id = cancel;
  std::string words;    ///< its first line is what it does; the rest says it smaller
  bool allows = false;
};
struct Question {
  std::string title, instruction, content;
  std::vector<Choice> choices; ///< without Cancel, which is always there
  std::string later;           ///< what Cancel comes to
  std::string cancel = "Cancel"; ///< what it is called
  bool loud = false;           ///< a warning, which is not to be taken for a question like the others
};

enum class Key { Next, Before, Press, Escape, Down, Up, PageDown, PageUp, Other };

class Sheet {
public:
  static constexpr double wide = 580;                    ///< as wide as it likes to be, in points
  static constexpr double first_moment = 0.8, still = 0.5; ///< seconds

  explicit Sheet(Question q);

  /// How high it would be at this width with nothing left out.
  double wants(double width) const;
  /// The room it has now, in points.
  void arrange(zen::Vector2 size);
  void draw(zen::Graphics& g, double now) const;
  /// It is on the screen as it was drawn last, in the room it was given. Only so are its words seen: the window may be
  /// made smaller as it comes up than it asked to be, as a desktop that lays windows side by side does.
  void shown(double now);

  /// It came up; or it came up again, from behind another: with the keyboard at Cancel, and hearing nothing at first.
  void appeared(double now) { _from = _keys_from = now + first_moment, _held = none, _focus = _boxes.size() - 1, _chosen.reset(); }
  /// It was given the keyboard, which somebody may be typing on: the window they typed in closed, say.
  void focused(double now) { _keys_from = std::max(_keys_from, now + first_moment); }
  bool ready(double now) const { return now >= _from; }          ///< for the mouse
  bool hears_keys(double now) const { return now >= _keys_from; }
  bool seen_whole() const { return _seen_whole; }
  bool may(int id) const; ///< whether it can be chosen, once it is ready
  /// `again`: the keyboard repeats it.
  void key(Key k, bool again, double now);
  void mouse(zen::Vector2 at) { _mouse = at; }
  void button(bool down, zen::Vector2 at, double now);
  void wheel(double by, double now);
  /// Said between the words and the buttons from then on.
  void remark(std::string words) { _remark = std::move(words), arrange(_size); }

  std::optional<int> chosen() const { return _chosen; }
  int focus() const { return _boxes[_focus].id; }

  struct Box {
    int id = cancel;
    zen::Rectangle where;
    std::string big, small;
    bool allows = false;
  };
  const std::vector<Box>& boxes() const { return _boxes; }

private:
  double below(double width) const; ///< what the buttons take, and what is around them
  double said(double width) const;  ///< what the words take
  void choose(std::size_t i);
  void scroll(double by);

  Question _q;
  std::string _remark;
  std::vector<Box> _boxes; ///< Cancel last
  std::size_t _focus = 0, _held = none;
  static constexpr std::size_t none = std::size_t(-1);
  zen::Vector2 _size, _mouse{-1, -1};
  zen::Rectangle _words;   ///< where the words are seen
  double _all = 0, _at = 0; ///< how high they are, and how far they were moved
  double _from = 1e18, _keys_from = 1e18;
  bool _small_too = true, _seen_whole = false;
  std::optional<int> _chosen;
};

} // namespace ask
