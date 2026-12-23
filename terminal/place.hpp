#pragma once

// Where everything is, found once as the program starts, and two small things its windows share.

#include <filesystem>
#include <string>

namespace terminal {

struct Place {
  std::filesystem::path data;     ///< WeaverOS's folder for this person
  std::filesystem::path home;     ///< the session's
  std::filesystem::path source;   ///< WeaverOS's own, where weaveros.py is
  std::filesystem::path programs; ///< where a program that is run begins: the person's own folder
  std::filesystem::path beside;   ///< the folder this program is in
  std::filesystem::path told;     ///< for a check: what the window shows is written here too
  static inline bool unseen = false; ///< `--headless`: it has no window, and takes no hotkey
  static const Place& here();
  std::filesystem::path own() const { return data / "terminal"; }
};

/// Whole or not at all, whatever happens meanwhile.
bool write_whole(const std::filesystem::path& file, const std::string& text);
/// Onto the clipboard.
void copy_words(const std::string& words);

} // namespace terminal
