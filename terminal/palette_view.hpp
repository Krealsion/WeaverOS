#pragma once

// The list beside a part of the window that is chosen while its places are arranged: what that is made of, a row for each colour
// that is seen in it. What a row does, and what lights up with it, is Terminal's (recolour.cpp).

#include <zengine/ui/components.hpp>
#include <zengine/ui/layout.hpp>

#include <cmath>
#include <functional>
#include <string>

namespace terminal {

class Palette : public zen::Layout {
public:
  static constexpr double side = 10, edge = 9; ///< between its rim and what stands in it
  /// How tall it is when it is so wide, by what stands in it now. Asked while the window is laid out.
  double tall(double width, double larger) { return std::ceil(fit_height(width - 2 * side * larger) + 2 * edge * larger); }

protected:
  void draw_over(zen::Graphics& g) override;
  bool covers() const override { return true; }
  bool takes_focus() const override { return false; }
};

/// One colour of it: how it looks, what it is there, and behind that whether it is this place's own.
class ColourRow : public zen::Component {
public:
  ColourRow(zen::Color color, std::string says, std::string behind, bool chosen, std::function<void()> take);
  std::string words() const override { return _says + (_behind.empty() ? "" : " (" + _behind + ")"); }
  bool lit = false; ///< the mouse, or the keys, are at it, or the mouse is on such a thing in the place
  bool at() const { return hovered(); }

protected:
  bool covers() const override { return true; }
  bool takes_focus() const override { return false; }
  zen::Cursor cursor(zen::Vector2) const override { return zen::Cursor::Hand; }
  double fit_width(double) override;
  double fit_height(double) override;
  void draw(zen::Graphics& g) override;

private:
  zen::Color _color;
  std::string _says, _behind;
  bool _chosen;
};

/// Words that a click does something by, and that no Tab goes to. `on`: it is so now.
class Choice : public zen::Text {
public:
  Choice(std::string says, std::function<bool()> on, std::function<void()> take);
  bool is_on() const { return _on(); }

protected:
  bool takes_focus() const override { return false; }
  zen::Cursor cursor(zen::Vector2) const override { return zen::Cursor::Hand; }

private:
  std::function<bool()> _on;
};

} // namespace terminal
