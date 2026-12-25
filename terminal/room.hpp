#pragma once

// A practice room: a home, files and a session of their own, in which a line really runs and from which nothing of the
// person's can be reached. Help runs its examples in it, and so do the checks of help. `weaveros --chore room` is spoken with in
// rows of JSON, one in each line, and ends with its input (docs/room.md).
//
// It has two halves. The outer one (room.cpp) is an ordinary program of the person's: it makes the room, hands rows in and
// out, and takes the room away. The inner one (room_within.cpp) runs inside the fence, as the session does, and does all
// that touches what is in the room, so that whatever is laid there leads nobody out.

#include <zengine/kept.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace terminal {

int room(const std::vector<std::string>& args);
int room_within();

/// Takes away the rooms whose maker is gone, as after a PC that went off. How many.
int sweep_rooms(const std::filesystem::path& data);

namespace practice {
constexpr const char* person = "Robin"; ///< what the person is called in there, whoever they are: what comes out is the same for all
/// One row, as it is written and read.
std::string one_row(const zen::Kept& row);
} // namespace practice

} // namespace terminal
