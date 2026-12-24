#pragma once

// What the launcher asks of the system it runs on (main.cpp), with no Loom in it. Each system has a half of
// its own: launch_windows.cpp, launch_linux.cpp.

#include <filesystem>
#include <string>

namespace living::launch {

namespace fs = std::filesystem;

/// What this system has to be told before anything else is done.
void begin();
fs::path own_program(); ///< the file this process runs
unsigned long own_number();
/// Said in the environment, where every core that is loaded from now on reads it.
void say(const char* name, const fs::path& words);

/// A library that is loaded.
class Library {
public:
  /// Why it could not be loaded; empty when it is.
  std::string open(const fs::path& file);
  void* find(const char* name) const; ///< what it exports by this name; nothing when it does not
  void close();

private:
  void* _h = nullptr;
};

/// Keep this file for this process alone, until it ends, however it ends. False: another has it.
bool hold(const fs::path& file);

/// What the process does as it goes down, from now on: the walk back through what was running finds the first
/// library of a piece or weave, whose copy runs from `running`, and writes its path to `crashed`, where the
/// next start reads it. It says nothing when it cannot tell.
void name_what_brings_it_down(const fs::path& running, const fs::path& crashed);

} // namespace living::launch
