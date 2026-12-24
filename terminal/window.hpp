#pragma once

// What the terminal asks of Windows beyond Zengine: to come up over the screen the person is on by
// a key pressed anywhere, to go away again, and to be one program however often it is started. A
// small window that is never shown hears all three, so it works while the real one is put away.

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

namespace terminal {

/// Tell the terminal of this data folder that is up already to show itself. False when none is.
bool show_the_other(const std::filesystem::path& data);

/// The words after `--run` on this program's own command line, as they were given.
std::string after_run();
/// F1, F11 and F12 are Zengine's player's own; from now on they reach the window's state, under other
/// numbers (keys.hpp). `panel`: closing the window, by Alt+F4 say, only puts it away.
void take_all_keys(bool panel);

class Panel {
public:
  /// `title`: of the window Zengine makes, on this same thread. `tried`: a check drives it, on a
  /// desktop where no window ever has the keyboard, so keys are taken from the check instead
  /// (kit/checks/apart.py). A terminal at which a person works is never started so.
  Panel(const std::filesystem::path& data, std::wstring title, bool tried);
  ~Panel();
  Panel(const Panel&) = delete;
  Panel& operator=(const Panel&) = delete;

  /// "Ctrl+Alt+Space". What is wrong with it, or nothing.
  std::string hotkey(const std::string& keys);
  /// Over the screen the mouse is on, across its top.
  bool show(); ///< false: there is no window yet
  /// Over the screen with this point on it: where the terminal was whose place it takes.
  bool show_at(std::int64_t x, std::int64_t y);
  void where(std::int64_t* x, std::int64_t* y); ///< the middle of its window
  void put_away();
  /// The hotkey was pressed while it was in front: it is to be put away, which is Zengine's to do.
  bool to_hide();
  /// Whether Enter is a key pressed for what is on the window: not one that was down already when
  /// the window came up, nor one pressed before a person could have read it.
  bool enter_counts();
  /// Have Windows start root's window (parts/weaveros-root.exe, in `beside`) with higher rights, over this one.
  /// Its prompt waits for the person, and nothing here waits for it.
  void open_root(const std::filesystem::path& beside, const std::string& pipe, std::int64_t session);
  /// Why root's window did not come, said once.
  std::string root_trouble();
  /// How often it has come up.
  int times_up() const;

private:
  struct Impl;
  std::unique_ptr<Impl> _;
};

} // namespace terminal
