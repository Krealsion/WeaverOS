#pragma once

// One more window of this program, beside the one that Zengine's player has: what stands in it is of the same state, so the
// session is heard once and an answer given in one window stands in all. Zengine's own parts draw it and hear what is done in it
// (Interface, Graphics, Painter); only that there is a second of them is made here.
//
// SDL gives every event to the player's window, whichever it was meant for. Those of these windows are taken out before, by
// `takes`, which window.cpp asks as each comes.

#include "windows.hpp"

#include <zengine/input.hpp>
#include <zengine/ui/interface.hpp>

#include <functional>
#include <memory>
#include <string>
#include <vector>

union SDL_Event;

namespace terminal {

class Beside {
public:
  /// `unseen`: a check looks at it on a desktop where nobody does; it is made all the same.
  Beside(const std::string& title, const zen::Rectangle& at, bool full, zen::Assets* assets);
  ~Beside();
  Beside(const Beside&) = delete;
  Beside& operator=(const Beside&) = delete;
  /// Why there is none, where the system would not make one.
  const std::string& wrong() const;

  zen::Theme theme; ///< its own, as its letters go by the screen that it stands on
  zen::Interface& ui();

  /// What was done in it since the last step, given to its parts.
  void begin(double dt);
  /// Its parts are laid out and drawn; it is shown anew only when that is another picture than before.
  void end(double dt);
  /// Something in it may look different for a moment: it is laid out and drawn until then, and not in each step for nothing.
  void stirs();
  const zen::Input& input() const; ///< all that was done in it, in this step
  bool stirred() const;            ///< something was
  bool hovered() const;            ///< the mouse is in it

  void title(const std::string& words);
  void dress(); ///< its frame, as `theme` is
  /// Where it comes to rest as a hand moves it, by what is to be seen of it.
  void rests_at(std::function<zen::Rectangle(const zen::Rectangle& hand, std::optional<Moves> x, std::optional<Moves> y)> where);
  void to(const zen::Rectangle& at, bool full);
  void raise();                 ///< to the front, with the keyboard
  zen::Rectangle box() const;   ///< on the desktop, without its frame
  bool moved();                 ///< by a hand, and it has come to rest since
  bool asked_to_close();        ///< once each time
  std::int64_t shown() const;   ///< how often its picture was another
  std::string picture() const;  ///< a PNG's bytes
  unsigned id() const;          ///< SDL's
  std::uintptr_t number() const; ///< the system's, on Windows; 0 elsewhere

  /// Which of them has the keyboard: null for the first window, and for another program's.
  static Beside* with_keys();
  static void with_keys(Beside* b); ///< for a check, where no window ever has it
  static void keys_to(unsigned id);        ///< the same by SDL's number; 0: the first
  static unsigned id_with_keys();
  static bool is(unsigned id);
  static inline bool tried = false;        ///< by a check: a window that is raised has the keyboard from then on
  static bool takes(const SDL_Event& e);
  static bool any_up();   ///< one of them is there, also minimised, and not put away with the desk
  bool in_sight() const;  ///< this one is up, and not minimised
  static void on_news(std::function<void()> what); ///< something was done in one of them: the program may be at rest

private:
  struct Impl;
  std::unique_ptr<Impl> _;
};

} // namespace terminal
