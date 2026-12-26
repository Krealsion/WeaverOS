#pragma once

// The first start's questions, on a card over the terminal: what one is called; where agents are let in already, which of them gets what
// one writes; and whether WeaverOS may say by itself that there is a newer one. Where an agent was named there is a last look at it. The card drops in and glows, and for a
// moment takes no key, since whoever opened the terminal may be typing already, and what they type is
// meant as a command. Nothing is kept before a last look at what was understood.

#include "editor.hpp"

#include <zengine.hpp>

#include <string>
#include <vector>

namespace terminal {

class Welcome : public zen::GameState {
public:
  Welcome();
  void update(double dt) override;
  void draw(zen::Graphics& g) override;

private:
  enum class Step { Name, ProseTo, Newer, Sure };
  void ask(Step step);
  void enter();
  bool ready() const { return _shown_for > 1.1; }
  std::string question() const;
  std::string about() const;
  /// What is wrong with the answer as it stands; empty when Enter takes it.
  std::string wrong() const;
  std::string what_enter_does() const;

  Step _step = Step::Name;
  double _shown_for = 0; ///< seconds this question has been in sight
  std::string _text, _name, _prose_to;
  zen::Layout* _card = nullptr;
  LineEditor* _line = nullptr;
  int _came_up = 0;
  bool _up = false; ///< a session runs already
  std::string _called; ///< what this PC calls them: Enter alone takes it
  bool _agents = false; ///< some are let in
  bool _tell = false;   ///< that there is a newer one
};

} // namespace terminal
