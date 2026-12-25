#pragma once

// The windows that a place can have of its own, as they stand in the file of an arrangement, under its tree:
//
//     split across 27
//       decisions  window=2
//       you
//     window 2  screen=3  at=10,5  size=60,80  full=no  monitor=DEL40F4-2
//
// Where one is stands in hundredths of its screen, so that it means the same on a screen of another size. A screen is known by
// what the system calls that monitor, as its number changes when another is unplugged. No window is in here.

#include "snap.hpp"

#include <zengine/types.hpp>

#include <optional>
#include <string>
#include <vector>

namespace terminal {

struct ScreenIs {
  zen::Rectangle all, room; ///< all of it, and what no bar of the desktop's takes
  double scale = 1;         ///< 1.5 for one that is set to 150 %
  std::string monitor;      ///< what the system calls it, or nothing
  bool operator==(const ScreenIs&) const = default;
};

struct WindowRow {
  int number = 2;
  int screen = 1;      ///< as `screens` counts them, for a person who reads or writes it
  std::string monitor; ///< and which one that was
  double x = 15, y = 12, w = 60, h = 70; ///< hundredths
  bool full = false;
  int letters = 0;     ///< 0: as everywhere
  bool operator==(const WindowRow&) const = default;
};

/// Takes the rows of windows out of an arrangement's text, which has the rest. What cannot be understood is said by its row.
std::string take_windows(const std::string& text, const std::string& name, std::vector<WindowRow>* rows, std::vector<std::string>* troubles);
std::string windows_text(const std::vector<WindowRow>& rows);

/// Which of these screens it stands on, or -1: that one is not there. Then what is in it stands in the first window.
int screen_of(const WindowRow& row, const std::vector<ScreenIs>& screens);
/// Where that is, wholly on the screen, and no smaller than a window can be used at.
zen::Rectangle box_of(const WindowRow& row, const ScreenIs& screen);
/// The other way about: it was moved there.
void moved_to(WindowRow& row, const zen::Rectangle& box, const std::vector<ScreenIs>& screens);
/// The screen that has most of this, or the nearest.
int screen_with(const zen::Rectangle& box, const std::vector<ScreenIs>& screens);
/// Where a window that a hand moves or pulls comes to rest: at an edge of a screen, or of another window of ours, within so many
/// pixels. `moves_x`, `moves_y`: which of its two edges the hand has, each way; none where that way nothing moves.
zen::Rectangle at_rest(const zen::Rectangle& hand, std::optional<Moves> moves_x, std::optional<Moves> moves_y, const std::vector<ScreenIs>& screens, const std::vector<zen::Rectangle>& others, double reach);
/// The first number that none of them has.
int free_number(const std::vector<WindowRow>& rows);

} // namespace terminal
