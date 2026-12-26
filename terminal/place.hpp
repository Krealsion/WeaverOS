#pragma once

// Where everything is, found once as the program starts, and what its windows share. What asks the system for it is in
// window_windows.cpp and window_linux.cpp.

#include <zengine/input.hpp>
#include <zengine/types.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace terminal {

struct Place {
  std::filesystem::path data;     ///< WeaverOS's folder for this person
  std::filesystem::path home;     ///< the session's
  std::filesystem::path source;   ///< WeaverOS's own, where kit/ is: a clone, or the folder that was handed out built
  std::filesystem::path session;  ///< the folder with the session's program, as it was built
  std::filesystem::path programs; ///< where a program that is run begins: the person's own folder
  std::filesystem::path file;     ///< this program, as it was started: a newer one may be there by now
  std::filesystem::path beside;   ///< the folder this program is in
  std::filesystem::path told;     ///< for a check: what the window shows is written here too
  static inline unsigned long again = 0; ///< the terminal whose place this one takes, by its process
  static inline bool unseen = false; ///< `--headless`: it has no window, and takes no hotkey
  static inline bool out_of_sight = false; ///< `--out-of-sight`: at the start of the day, up and put away
  static inline std::vector<std::string> set; ///< `--set letters=20`: what goes before the person's config.txt
  static const Place& here();
  std::filesystem::path own() const { return data / "terminal"; }
  std::filesystem::path options() const { return data / "config.txt"; } ///< the person's (core/options)
};

/// What this person is called on this PC, as a name may be here: "Joshua" of "Joshua DeMoss". Or nothing.
std::string called_here();
/// How a terminal that went away is had back, as a sentence for somebody who is new here.
const char* had_back();
/// Python, which the agents' tools take and nothing of the person's does: its file, or empty. The one that Windows
/// has in its place, which only offers the Store, is none.
std::filesystem::path python();
/// In a clone, where a newer terminal is built beside one that is open: those before this one, which are put aside by
/// aside.cmake, are deleted once they run no more, so that there is one program to open.
void delete_those_before();
/// Whole or not at all, whatever happens meanwhile.
bool write_whole(const std::filesystem::path& file, const std::string& text);
/// The same for a file that the person opens, with the ends of lines that the system's editors make.
bool write_text(const std::filesystem::path& file, std::string text);
/// The key on which this letter stands on the keyboard as it is set now: `+` is on another in Germany than in America.
/// `usual`: where it is on most, when that cannot be told.
zen::Key key_with(char letter, zen::Key usual);
/// Onto the clipboard.
void copy_words(const std::string& words);
/// What a pane wants of the clipboard, and on Linux of the other one, done for it.
void clip(class Pane& pane);
/// Where the next letter goes, in the window that has the keyboard: an input method puts what it has to say beside it.
void caret_is_at(const zen::Rectangle& where);
unsigned long own_process();
/// Have the system open this text in whatever the person opens texts with. What went wrong, or nothing.
std::string open_text(const std::filesystem::path& file);
/// Have it show the folder that this is in, with it chosen there where that can be. What went wrong, or nothing.
std::string show_in_folder(const std::filesystem::path& file);
/// How large the terminal's window is at first: across the top of the screen on Windows, and as windows are on Linux.
void first_size(int* wide, int* tall);
/// This program once more, for itself: it is there when this one is not. What went wrong, or nothing.
std::string begin_apart(const std::vector<std::string>& words);
/// Another program, with these in its surroundings besides: its number, or 0 and why it could not be begun. And whether that one runs still.
unsigned long begin_program(const std::filesystem::path& program, const std::vector<std::pair<std::string, std::string>>& with, std::string* why);
bool still_runs(unsigned long program);

} // namespace terminal
