#pragma once

// What others have a hand in: paths that lead to another PC, and folders that other accounts can write in.

#include <filesystem>
#include <string>

namespace terminal {

/// The word of a line that names a path of another PC, or nothing. Only to look at such a path tells that PC who asks, so
/// that is not done for a line that somebody else wrote.
std::string of_another_pc(const std::string& line);
/// Who else can write this file or in the folder it is in, by name, or nothing. The system and its administrators are nobody else.
std::string who_else_writes(const std::filesystem::path& file);
/// The rights of the folder it is in, as a word that is another as soon as they are. Not to be read.
std::string rights_around(const std::filesystem::path& file);

} // namespace terminal
