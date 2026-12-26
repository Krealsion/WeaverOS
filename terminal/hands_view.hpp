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

/// Something that can be put in, to be dragged to where it is to stand.
class Chip : public Hold {
public:
  explicit Chip(std::string what) : _what(std::move(what)) {}
  std::string words() const override { return _what; }

protected:
  double fit_width(double) override;
  double fit_height(double) override;
  void draw(zen::Graphics& g) override;

private:
  std::string _what;
};

/// A colour that can be taken by a click.
class Swatch : public zen::Component {
public:
  Swatch(zen::Color color, bool now, std::function<void()> take) : _color(color), _now(now) { take ? void(on_click(std::move(take))) : void(); }
  std::string words() const override { return "[colour]"; }
  bool at() const { return hovered(); }
  const zen::Color& color() const { return _color; }

protected:
  double fit_width(double) override { return std::ceil(theme().text_size * 1.55); }
  double fit_height(double) override { return std::round(font("machine:monospace")->line_height(theme().text_size) * 1.45); }
  bool covers() const override { return true; }
  bool takes_focus() const override { return false; }
  zen::Cursor cursor(zen::Vector2) const override { return zen::Cursor::Hand; }
  void draw(zen::Graphics& g) override;

private:
  zen::Color _color;
  bool _now; ///< it is that already
};

/// Over all places, and drawn after them.
class Grasp : public Places {
public:
  /// What draws it and all else in the window; it opens a menu, too.
  zen::Interface* in() const { return ui(); }
  /// What is seen of it now.
  struct Seen {
    zen::Rectangle line;       ///< the one that is held, or that the mouse is on
    bool held = false;
    zen::Rectangle rest;       ///< what it came to rest at, through the whole window
    std::string says;          ///< and what that is, or what comes of it when one lets go
    std::vector<zen::Rectangle> along; ///< the lines that go along with it, and itself
    struct Joint { ///< two lines that are one: from the end of the one to the beginning of the other
      zen::Vector2 a, b;
      bool operator==(const Joint&) const = default;
    };
    std::vector<Joint> joints;
    std::vector<zen::Rectangle> goes; ///< where what is held would stand, and what it would push away
    zen::Rectangle from;       ///< where it is taken from
    // ---- while the places are arranged ----
    struct Spot {
      zen::Rectangle box;
      std::string name;        ///< said there where it has no title of its own
      double title = 0;        ///< so much of it stays plain to see
      bool chosen = false;
    };
    bool editing = false;
    bool plain = false; ///< and nothing is dimmed: a colour is being chosen, and wants to be seen as it is
    std::vector<Spot> spots;
    std::vector<zen::Rectangle> knobs; ///< on the lines
    zen::Rectangle frame, chosen_line;
    /// What a row of the list is about, or the thing in the place that the mouse is on: these light up, and all else in that
    /// place steps back. `goes`: how far the light has gone around them.
    std::vector<zen::Rectangle> lit;
    zen::Rectangle lit_in;
    double goes_round = 0;
  };
  Seen seen;
  zen::Cursor pointer() const; ///< as the window shows it now, for a check
  double letter() const { return font(mono_letters)->advance(U'0', theme().text_size); }
  double row() const { return font(mono_letters)->line_height(theme().text_size); }

  /// While it has the keys nobody else has any: no Tab goes to a row of a place, and no letter onto the line.
  std::vector<Stroke> heard() { return std::exchange(_heard, {}); }
  static constexpr zen::Rectangle begins{-7001, -7002, 3, 5}, ends{-7001, -7002, 5, 3}; ///< marks that nobody sees: what is drawn between them is of the edits, and no part of the window

protected:
  void draw(zen::Graphics& g) override;
  bool on_keys(const zen::Input& raw) override { return _heard = strokes_of(raw), true; }

private:
  std::vector<Stroke> _heard;
  static constexpr const char* mono_letters = "machine:monospace";
};

} // namespace terminal
