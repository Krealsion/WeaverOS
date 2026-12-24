#pragma once

// What the keeper asks of the system it runs on. Each system has a half of its own: system_windows.cpp,
// system_linux.cpp. Nothing here knows of a session but by the folder and the program it is told.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace keeper {

namespace fs = std::filesystem;

/// Another process, held open so that its number is not given to another meanwhile.
class Process {
public:
  explicit Process(unsigned long id);
  ~Process();
  Process(Process&& o) noexcept : _id(o._id), _h(std::exchange(o._h, none)) {}
  Process(const Process&) = delete;
  Process& operator=(const Process&) = delete;
  unsigned long id() const { return _id; }
  std::string program() const; ///< its file's name, in small letters
  bool alive() const;
  /// When it began, as the system writes that down for itself: the same however often it is asked, and another for each
  /// other process that is given this number, before the machine was started again or after. Empty when it cannot be told.
  std::string began() const;
  std::int64_t began_at() const; ///< that, in seconds since 1970, to a few; 0 when it cannot be told
  unsigned long wait() const;  ///< until it ends: how, as `named` says it
  void end() const;            ///< at once, whatever it is doing, and without a word to it

private:
  static constexpr std::intptr_t none = -1;
  unsigned long _id = 0;
  std::intptr_t _h = none;
};

fs::path own_program(); ///< the file this process runs
unsigned long own_number();
void speak_utf8(); ///< what this prints is read as that

/// Keep this file for this process alone, until it ends, however it ends. False: another has it.
bool hold(const fs::path& file);
/// Whether some program keeps it so, as a session keeps `session.lock` in its home for as long as it runs.
bool held(const fs::path& file);

/// Start a program that ends when it wants to, with no window of its own, in `folder`, what it says going onto the
/// end of `out`. Its number, or 0 and why.
unsigned long started(const fs::path& program, const std::vector<std::string>& words, const fs::path& folder, const fs::path& out, std::string* why);
/// Start one that goes on when whoever asked has ended, and has their person's environment, not theirs. Its number, or 0
/// and why: what holds on to all that is started in it, as an agent's shell does, would end it with itself.
unsigned long started_apart(const fs::path& program, const std::vector<std::string>& words, const fs::path& folder, std::string* why);

/// How a process ended that ended with this, in words and with the system's own number for it. `silent`: it wrote
/// down no trouble before.
std::string named(unsigned long code, bool silent);

int free_port(int first); ///< the first from there on that nobody listens on here

/// Put `words` into a file that one other account of this machine may read and take away, and nobody else but this
/// one: called `name`, in `folder` where the system can open one file alone to somebody. Where it is; or nothing, and
/// why.
std::optional<fs::path> hand_to(const std::string& account, const fs::path& folder, const std::string& name, const std::string& words, std::string* why);
/// A folder, made anew, in which that account may read whatever is laid, and only this one and the system may lay it.
/// Where it is; or nothing, and why. Linux has no need of one, and gives nothing with no word of why: whose a program is
/// it tells every account.
std::optional<fs::path> shown_to(const std::string& account, const fs::path& folder, std::string* why);
extern const char* const system_name; ///< "Windows", say

} // namespace keeper
