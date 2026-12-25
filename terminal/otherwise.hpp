#pragma once

// "What would you have otherwise?": a card that one key opens, wherever one is. What is typed there is kept in a file, with
// how the window was just then and a picture of it, which was taken before the card came up. Never of anything else on the
// screen: the window is asked to draw itself.

#include "editor.hpp"

#include <zengine.hpp>

#include <functional>
#include <string>

namespace terminal {

/// How it was as the key was pressed.
struct AsItWas {
  std::string look;   ///< "buttons" or "rows"
  std::string window; ///< "the whole screen, 1920 by 1080"
  std::string where;  ///< "Decisions"
  std::string picture; ///< the bytes of a PNG, or nothing
};

class Otherwise : public zen::GameState {
public:
  Otherwise();
  AsItWas was;
  std::function<void(const std::string& words)> done;
  void update(double dt) override;
  void draw(zen::Graphics& g) override;

private:
  std::string _text;
  zen::Layout* _card = nullptr;
  LineEditor* _line = nullptr;
};

} // namespace terminal
