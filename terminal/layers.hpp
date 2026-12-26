#pragma once

// Which window lies over which. Over the whole screen the terminal is the desk: it lies below every other window, as a desktop
// does, and a click in it gives it the keys and moves nothing. What is opened comes up over it. Fetched by its key, it brings
// along all windows of WeaverOS, those of this program and those of the session's applications, over it and in the order they
// were in; and it puts them away together. No other program's window is moved by any of it.
//
// It is this program that does so, and not the session: whoever pressed the key has the front, and Windows lets nobody else
// give it away. Windows does it by itself on Linux, where no program says how windows lie (layers_linux.cpp).

#include <zengine/types.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace terminal {

class Layers {
public:
  using Window = std::uintptr_t; ///< a window's number, as the system has it, whichever program it is of
  /// `tried`: by a check, on a desktop where no window ever has the keys: who has them is what was last given them here.
  explicit Layers(bool tried, std::function<void()> news);
  ~Layers();
  Layers(const Layers&) = delete;
  Layers& operator=(const Layers&) = delete;

  /// This window is the desk from now on; with null there is none, and the terminal's window lies as any other does.
  void desk(void* window);
  bool is_desk() const;
  /// The process whose windows are WeaverOS's as this one's are; 0 for none.
  void session(unsigned long process);

  void fetch();    ///< the desk over all others' windows, and ours over the desk
  void put_away(); ///< all of it, out of sight until it is fetched again; Zengine has still to be told of the desk
  /// It is WeaverOS's: this program's, or over the desk one of the session's that does not cover all of it.
  bool belongs(std::uintptr_t window) const;
  /// Something was asked for that has a window: the first that comes gets the keys, if nothing is typed until then.
  void awaits();
  bool awaiting() const; ///< and nothing was typed or clicked here since
  /// The frames of the session's windows are in these from now on, as this program's own are.
  void colours(const zen::Color& ground, const zen::Color& text);
  /// Those of ours that Windows' taskbar steps back for while they have the keys, as it does for the desk itself: it would
  /// come up over the desk's foot else.
  std::vector<Window> without_taskbar() const;
  /// What other windows cover of the desk now, in its own pixels.
  std::vector<zen::Rectangle> covered() const;
  int news() const; ///< goes up when one of the session's windows came, went, or was shown or hidden

  /// The one with the keys. While a click in the desk is worked at, the one that had them until then.
  Window with_keys();
  void forward(Window w); ///< over all others, with the keys
  bool is_down(Window w) const; ///< it is minimised or put away by itself, and not with all the others
  void front_is(Window w); ///< a check says it
  /// Where one of them is seen to stand on the desktop, without the rim of its frame that nobody sees; and that it is to stand there
  /// from now on, which it does when it gets to it. Nothing of it on Linux, where that is for no other program to say.
  zen::Rectangle box_of(Window w) const;
  void stand(Window w, const zen::Rectangle& at);

  /// While there is one of these the terminal itself gives the keys from one window to another, or closes one: nobody asked
  /// for the desk.
  struct Quiet {
    Quiet() { ++now; }
    ~Quiet() { --now; }
    Quiet(const Quiet&) = delete;
    Quiet& operator=(const Quiet&) = delete;
    static inline int now = 0;
  };

private:
  struct Impl;
  std::unique_ptr<Impl> _;
};

} // namespace terminal
