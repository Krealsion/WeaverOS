#pragma once

// Git in a practice room (room.hpp). `"repo": "garden"` in a room makes its folder a repository, out of help/rooms/repos/garden.bundle,
// which is a whole one in a small file. The outer half lays it out, as git cannot from within: it walks down from the disk's root,
// which the fence does not show. All that comes after it, each line and each look for the goal, runs inside: what a person writes
// into a repository's settings can name programs to run, and they run in there too.

#include <zengine/kept.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace terminal::practice {

struct Said {
  bool ok = false;
  std::string words;
};
/// Git with these words, in this folder. Not after so many seconds: then it is said that it was too long.
Said git(const std::filesystem::path& program, const std::vector<std::string>& words, const std::filesystem::path& folder, double seconds = 20);

/// The git of this PC, where a room can use it, or why not.
std::filesystem::path git_of_this_pc(std::string* why);
/// The outer half's: the folder, which is empty, is that repository. What went wrong, or nothing.
std::string laid_out(const std::filesystem::path& program, const std::filesystem::path& bundle, const std::filesystem::path& folder);
/// What git is given in there: a name and settings of the room's own, and one time for all commits, so that each has the same number on every PC.
std::vector<std::pair<std::string, std::string>> surroundings_of_git(const std::filesystem::path& in);

/// "git commit -m 'New seeds'" as its words, as PowerShell and bash both take it apart; nothing, and why, when it is more than a line of git.
std::vector<std::string> words_of_shell(const std::string& line, std::string* why);
bool begins_with_git(const std::string& line);

/// One thing that a goal looks at in the repository, `began` being the commit that it began with. Nothing: it is none of these.
///   {"file": "lamp.txt", "as": "tuesday"}     it is as in that commit, by a tag's name
///   {"changed": ["path.txt", "seeds.txt"]}    these, and no others, are other than in the last commit
///   {"commits": 1, "has": [...], "not": [...], "why": true}   so many are new, with these files in them and without those, each with a title and a reason
std::optional<bool> is_so(const zen::Kept& one, const std::filesystem::path& program, const std::filesystem::path& folder, const std::string& began);

} // namespace terminal::practice
