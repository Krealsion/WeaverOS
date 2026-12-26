#pragma once

// While a person moves a window or makes it another size, or has the menu of its title open, Windows does not come back from
// handing out a message until they let go: it has a loop of its own in there. All of the session would stand still for as long,
// every game and whoever asks it for something. So its turns are taken inside that loop: at each step of the window, that what is
// in it fits it at once, and by a timer while the hand rests. Windows moves the window itself, with all that people know of it: the
// edges of the screens, the layouts at the button. On Linux the desktop moves windows, and no program waits for it.

#include <exception>
#include <functional>

struct SDL_Window;
union SDL_Event;

namespace living {

class HeldByHand {
public:
  /// One turn, without a wait and without asking the system for messages, which are for Windows' loop now. False when all is
  /// to end. It holds for every window of this thread that SDL knows, also for those that are opened later.
  explicit HeldByHand(std::function<bool()> turn);
  ~HeldByHand();
  HeldByHand(const HeldByHand&) = delete;
  HeldByHand& operator=(const HeldByHand&) = delete;

  /// For as long as there is one of these no turn is taken in there: one is under way already.
  struct NotNow {
    explicit NotNow(HeldByHand& h) : of(h) { ++of._not_now; }
    ~NotNow() { --of._not_now; }
    NotNow(const NotNow&) = delete;
    NotNow& operator=(const NotNow&) = delete;
    HeldByHand& of;
  };
  /// All messages are handed out, and nobody holds a window. What went wrong in a turn in there goes on from here: it must not
  /// go through Windows' own code.
  void let_go();

private:
  struct Ear; ///< what hears the messages of the windows
  static bool comes_up(void* me, SDL_Event* e);
  void take_a_turn(void* window);
  std::function<bool()> _turn;
  std::exception_ptr _wrong;
  int _not_now = 0;
};

} // namespace living
