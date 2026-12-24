#pragma once

// Whose program listens where a session's door is said to be. A guest says its secret in its first message, before the
// door has said anything, and any account of the machine may listen on a port that is free: a stranger's program that
// took a session's port while the session was down would be told every secret there is. So the system is asked first who
// listens there. kit/where.py asks the same for the kit's programs.
//
// Each system tells another thing to one account of another's programs. Windows tells which process listens, and when it
// began: the session writes both into its door.json, which nobody else writes. Linux tells whose the program is.

#include <cstdint>
#include <filesystem>
#include <string>

namespace living {

/// The process that listens on this port of this machine already; 0 when none does, or it cannot be told.
unsigned long who_listens(std::uint16_t port);
/// The account whose program that is, when it is another one than this; empty when it is not, or nobody can tell.
std::string stranger_listens(std::uint16_t port);

/// When this process began, as Windows has it: to a part of a second that no later one with its number shares. Empty when
/// there is none, and on Linux, where nothing is held against it.
std::string began(unsigned long process);

/// A session's door, as the door.json in its home says it.
struct Door {
  std::filesystem::path file; ///< that says so
  std::uint16_t port = 0;
  std::string pid, began;     ///< whose door it is; `began` is empty in the file of a session from before it was written
};
/// Why nothing is to be said at this door, in words; empty when it is that session who listens there.
std::string not_its_door(const Door& door);

} // namespace living
