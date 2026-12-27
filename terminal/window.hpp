#pragma once

// What the terminal asks of the system beyond Zengine: to come up over the screen the person is on by
// a key pressed anywhere, to go away again, and to be one program however often it is started. On Windows a
// small window that is never shown hears all three, so it works while the real one is put away (window_windows.cpp). On
// Linux no program takes a key for itself: the desktop's own settings call `weaveros --show`, and that is heard on a
// socket (window_linux.cpp).

#include "windows.hpp"

#include <zengine/types.hpp>
#include <zengine/ui/component.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace terminal {

/// Tell the terminal of this data folder that is up already to show itself. False when none is. `as_hotkey`: what the
/// hotkey does, so one that is in sight is put away.
bool show_the_other(const std::filesystem::path& data, bool as_hotkey = false);
/// The program of the terminal of this data folder that is open now, or nothing: for an installer, which wants its place.
std::filesystem::path the_other(const std::filesystem::path& data);
/// Ask that one to `quit`, as if it were typed there: whether it is gone within these seconds. It stays while something
/// runs in one of its tabs.
bool quit_the_other(const std::filesystem::path& data, double seconds);

/// The words after `--run` on this program's own command line, as they were given.
std::string after_run();
/// F1, F11 and F12 are Zengine's player's own; from now on they reach the window's state, under other
/// numbers (keys.hpp). `panel`: closing the window, by Alt+F4 say, only puts it away.
void take_all_keys(bool panel);
/// A step of the terminal begins: what the mouse did after a button, and had to wait for that, comes now.
void mouse_goes_on();
/// So with the keys. What one of them does may give them to somebody else, and what comes behind it is for that one: `r` begins an answer
/// on the line, Ctrl+F opens a page to write on, a menu closes. So wherever keys are not only written, one of them goes on in a step.
enum class KeysAre {
  Written, ///< on a line or by a program, as many as come; but behind one with Ctrl or Alt, or F1 and on, the others wait
  Meant,   ///< each does something in a place
  AMenus   ///< and what they write is for nobody
};
void one_key_a_step(KeysAre now);
void keys_go_on(); ///< when a step is through: only then it is known whether the menu is still there
/// How far a hand may slip while it holds the button down, and it is a click all the same: in the window's own measure, where it
/// is drawn as large as usual. No hand stands still, and one that trembles does so least.
inline constexpr double may_slip = 10;
/// Whether the click that is worked at now is the second of two, quickly after one another, in one place, and with no drag in
/// either. By the clock of whoever clicked: how long a step takes, and how late it comes, has no part in it. Once for each pair.
bool clicked_twice();
/// Whether the mouse stayed where it was, as far as a hand can, from the moment that the button went down until it was let go.
bool clicked_still();
/// How long after one another two clicks may come and be one double click, in milliseconds: as the person set it in Windows.
double twice_within();
/// The one that closing puts away: none, or this.
void hear_closing(class Panel* panel);
/// What SDL is to be told before it makes any window, and whether its "quit" is the system's word and not a window's.
void before_windows(bool panel);
bool quit_is_the_systems();
/// How much larger than usual all that this program draws is to be, where the window's own sizes do not say it: on X11.
double larger();
/// The same with the size of the letters that the person set, of which 16 is the usual one.
inline double letters_larger = 1;
inline double drawn_larger() { return larger() * letters_larger; }

/// Where on the screen it comes up, as the person set it (docs/options.md).
struct Opening {
  std::string at = "top"; ///< or bottom, left, right, middle
  int height = 40, width = 100; ///< in hundredths of the screen
  std::string screen = "mouse"; ///< the one the mouse is on, the main one, or "2": by its number, as `screens` has them
  bool above = true;        ///< it stays in front of other windows
  bool full = false;        ///< over all of that screen, also over what bars it has; and it lies below all other windows then
  bool operator==(const Opening&) const = default;
};
/// That on a screen, of which `room` is what no bar of the desktop's takes.
zen::Rectangle place_on(const zen::Rectangle& room, const Opening& how);
/// The screens in the order in which they are counted: from the left, and those above one another from the top.
void in_order(std::vector<zen::Rectangle>& screens);
/// "2" of so many is 1; -1 for a word that names none by its number, or one that is not there.
int numbered(const std::string& screen, std::size_t many);

/// The screens as they are now. A check may say others: three that are not alike, one of them gone.
std::vector<ScreenIs> screens_now();
std::vector<ScreenIs> screens_said(bool* are); ///< by a check, when one does

/// A window's frame in these colours, and what is asked as a hand moves it: where it comes to rest. `sdl`: SDL's window.
void dress_frame(void* sdl, const zen::Color& ground, const zen::Color& text);
void dress_frame(std::uintptr_t window, const zen::Color& ground, const zen::Color& text); ///< by the system's number
void when_moved(void* sdl, std::function<zen::Rectangle(const zen::Rectangle& hand, std::optional<Moves> x, std::optional<Moves> y)> rests);
bool alt_is_held(); ///< now, whichever window has the keyboard
/// As much of its box as nobody sees: Windows' frame has some pixels around it that are only to be taken hold of.
zen::Sides unseen_of(void* sdl);

class Panel {
public:
  /// `title`: of the window Zengine makes, on this same thread. `tried`: a check drives it. On Windows that is on a
  /// desktop where no window ever has the keyboard, so keys are taken from the check instead
  /// (kit/checks/apart.py). A terminal at which a person works is never started so.
  Panel(const std::filesystem::path& data, std::string title, bool tried);
  ~Panel();
  Panel(const Panel&) = delete;
  Panel& operator=(const Panel&) = delete;

  /// "Ctrl+Alt+Space". What is wrong with it, or nothing. On Linux nothing is done with it.
  std::string hotkey(const std::string& keys);
  /// How it comes up from now on. One that is up goes there at once.
  void opens(const Opening& how);
  /// Over the screen the mouse is on, across its top, or as `opens` has it.
  bool show(); ///< false: there is no window yet
  /// Over the screen with this point on it: where the terminal was whose place it takes.
  bool show_at(std::int64_t x, std::int64_t y);
  void where(std::int64_t* x, std::int64_t* y); ///< the middle of its window
  /// All of them, whole, as `in_order` has it.
  std::vector<zen::Rectangle> screens() const;
  /// The terminal's own window as it is now, drawn by itself, as a PNG's bytes: nothing that lies over it or beside it is
  /// on it. Empty where that cannot be had.
  std::string picture() const;
  void put_away();
  bool is_up() const; ///< it is not put away, whatever lies over it
  void raise(); ///< to the front, with the keyboard, where it stands
  zen::Rectangle box() const; ///< its window's
  /// Somebody calls the person, in these words, or nobody does any more: from any thread. While the terminal is put away its sign
  /// stands in the taskbar for it (sign.hpp); one that is up has a button. On Linux there is no such sign.
  void calls(const std::string& words, bool anew);
  /// While it is put away these words stand at the foot of the screen, and a click on them has it back (way_back.hpp). Nothing: none do.
  /// On Linux there is no such strip.
  void way_back(const std::string& words, const zen::Color& ground = {}, const zen::Color& text = {}, const zen::Color& rim = {});
  /// Called when something of the system's is there to be looked at (to_hide, to_quit): the window may rest.
  void on_news(std::function<void()> what);
  void news(); ///< there is some
  void went(); ///< it is out of sight now
  /// The hotkey was pressed while it was in sight (on Linux: in front): it is to be put away, which is Zengine's to do. As the desk it takes along
  /// all windows that lie over it, unless `all` says that another terminal takes its place.
  bool to_hide(bool all = true);
  /// How it lies among the other windows.
  class Layers& layers();
  /// It was asked to quit (quit_the_other).
  bool to_quit();
  /// It was asked to while it was out of sight, and does not: whoever asked sees why.
  void come_up();
  /// At each update: whether an Enter that was down as the window came up has been let go since.
  void look();
  /// Whether Enter is a key pressed for what is on the window: not one that was down already when
  /// the window came up, nor one pressed before a person could have read it.
  bool enter_counts();
  /// Have Windows start root's window (parts/weaveros-root.exe, in `beside`) with higher rights, over this one.
  /// Its prompt waits for the person, and nothing here waits for it.
  void open_root(const std::filesystem::path& beside, const std::string& pipe, std::int64_t session);
  /// Why root's window did not come, said once.
  std::string root_trouble();
  /// Whether it is a panel over the screen with no frame. On Wayland no program puts itself anywhere: there it is a window
  /// like any other.
  static bool lies_over();
  /// How often it has come up.
  int times_up() const;

private:
  struct Impl;
  std::unique_ptr<Impl> _;
};

} // namespace terminal
