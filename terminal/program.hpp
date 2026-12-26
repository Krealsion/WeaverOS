#pragma once

// A text program run in a terminal of the system's, a pseudo console on Windows and a pseudo terminal on Linux: what it
// writes is gathered here, and what is typed goes to it. It is a process apart, and no participant of the session. It and
// all it starts end with this object: on Windows they are one job, on Linux a process of ours keeps them (hold_linux.cpp).
// Each system has a half of its own: program_windows.cpp, program_linux.cpp.
//
// What it writes is held up to a limit. Past that the program waits, as it would for a slow screen, so
// that one that floods takes no memory and no time from the window.

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace terminal {

/// What is started, as the system takes it: on Windows a whole command line, which the program takes apart itself; on
/// Linux the program's file and its words, with a NUL between each two.
using Start = std::filesystem::path::string_type;
Start start_of(const std::filesystem::path& program, const std::vector<std::string>& words);
/// The same to be read by a person.
std::string shown(const Start& start);

/// Has what was installed since this was started found too, by this and by what it starts: Windows puts its folder on the
/// PATH of what is opened anew from the desk alone. On Linux it is found where it always was.
void renew_path();

class Program {
public:
  /// `wake` is called on a thread of this object's when there is something to take, or the program has ended. `door`: it is
  /// given that one's far ends, and is the only program that ever is.
  Program(const Start& line, int columns, int rows, const std::filesystem::path& folder, std::function<void()> wake, class Door* door = nullptr);
  ~Program();
  Program(const Program&) = delete;
  Program& operator=(const Program&) = delete;

  /// Why it could not be started; empty when it was.
  const std::string& trouble() const;
  /// What it wrote since the last time, at most this many bytes of it.
  std::string take(std::size_t most = 256 * 1024);
  /// For it to read: keys, pasted words, answers.
  void type(std::string_view bytes);
  void resize(int columns, int rows);
  /// Its exit code, once it has ended and all it wrote was taken.
  std::optional<unsigned long> ended() const;
  unsigned long process() const;
  /// Nothing that it started runs, in front of it or behind: of a shell, that it waits for a line, or does something by itself.
  bool alone() const;
  /// The folder it is in now, where the system says it: Linux. Empty elsewhere.
  std::filesystem::path in() const;

private:
  struct Impl;
  std::unique_ptr<Impl> _;
};

/// The program a command's first word names, found as the system's own shell finds it: beside, or on the
/// PATH; on Windows with .exe and the like put on. What is to be started then, whole, or nothing and why not.
struct Found {
  Start line;
  std::string wrong, right;
};
Found find_program(const std::string& command, const std::filesystem::path& folder);
/// The shell for a line that was handed in: the system's own PowerShell, by its place and not by its name; on Linux the person's.
/// With a word it says of itself where it stands (shell_says.hpp), as far as it is one that can be asked.
Start shell_of(const std::string& word = {});

} // namespace terminal
