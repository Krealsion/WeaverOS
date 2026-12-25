#pragma once

// What hands take hold of in the window, and what is drawn over the places while they do. What a hand does is Terminal's
// (hands.cpp); what comes of it is the arrangement's.

#include "place_view.hpp"

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace terminal {

/// A spot that the mouse takes hold of: a line between two places, or a title. It draws nothing itself.
class Hold : public zen::Component {
public:
  std::function<void(zen::Vector2 at)> taken, moved, let_go;
  zen::Cursor shape = zen::Cursor::Hand;
  /// While it has the keys, as it has from the moment that it is taken: whether one holds what lets go of a stop, and whether
  /// Escape was pressed. Whoever else has the keys would keep them to itself.
  bool lets_go() const { return _lets_go; }
  bool escaped() { return std::exchange(_escaped, false); }

protected:
  void on_press(zen::Vector2 at) override { taken ? taken(at) : void(); }
  void on_drag(zen::Vector2 at) override { moved ? moved(at) : void(); }
  void on_release(zen::Vector2 at) override { let_go ? let_go(at) : void(); }
  bool covers() const override { return true; }
  bool takes_focus() const override { return false; }
  zen::Cursor cursor(zen::Vector2) const override { return shape; }
  bool on_keys(const zen::Input& raw) override { return _lets_go = raw.alt() || raw.ctrl(), _escaped = _escaped || raw.pressed(zen::Key::Escape), true; }

private:
  bool _lets_go = false, _escaped = false;
};

/// Over all places, and drawn after them.
class Hands : public Places {
public:
  /// What is seen of it now.
  struct Seen {
    zen::Rectangle line;       ///< the one that is held, or that the mouse is on
    bool held = false;
    zen::Rectangle rest;       ///< what it came to rest at, through the whole window
    std::string says;          ///< and what that is
  };
  Seen seen;
  zen::Cursor pointer() const; ///< as the window shows it now, for a check
  double letter() const { return font(mono_letters)->advance(U'0', theme().text_size); }
  double row() const { return font(mono_letters)->line_height(theme().text_size); }

protected:
  void draw(zen::Graphics& g) override;

private:
  static constexpr const char* mono_letters = "machine:monospace";
};

} // namespace terminal
