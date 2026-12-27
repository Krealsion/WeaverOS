#pragma once

// The bar at the foot, as it is drawn: a row of what is open or minimised, each with a sign, its name and its number. What is in
// it, and what a press does, is Terminal's (bar.cpp).

#include "open_things.hpp"

#include <zengine/ui/layout.hpp>

#include <string>
#include <vector>

namespace terminal {

class BarItem : public zen::Component {
public:
  /// `in_front`: asked as the mouse goes down on it, and what it does goes by that.
  BarItem(OpenThing thing, std::string mark, std::function<bool()> in_front);
  std::string words() const override; ///< "[Alt+2] Letters, minimised"
  const OpenThing& thing() const { return _t; }
  const std::string& mark() const { return _mark; }
  zen::Rectangle wheel() const; ///< where its settings are, at its end, once the mouse is over it; nothing where there are none

protected:
  void on_press(zen::Vector2 at) override { _was_front = _in_front && _in_front(), _on_wheel = wheel().contains(at); }
  bool covers() const override { return true; }
  bool takes_focus() const override { return false; }
  zen::Cursor cursor(zen::Vector2) const override { return zen::Cursor::Hand; }
  double fit_width(double widest) override;
  double fit_height(double) override;
  void update(double dt) override;
  void draw(zen::Graphics& g) override;

private:
  OpenThing _t;
  std::string _mark;
  std::function<bool()> _in_front;
  bool _was_front = false, _on_wheel = false;
  double _warm = 0;
};

/// The + at its end, for what is not there yet. By it the bar is always there, and nothing moves as the first thing comes into it.
class BarPlus : public zen::Component {
public:
  BarPlus(std::string key, std::function<bool()> on);
  std::string words() const override { return "[+]"; }

protected:
  bool covers() const override { return true; }
  bool takes_focus() const override { return false; }
  zen::Cursor cursor(zen::Vector2) const override { return zen::Cursor::Hand; }
  double fit_width(double) override;
  double fit_height(double) override;
  void update(double dt) override;
  void draw(zen::Graphics& g) override;

private:
  std::function<bool()> _on;
  double _warm = 0;
};

} // namespace terminal
