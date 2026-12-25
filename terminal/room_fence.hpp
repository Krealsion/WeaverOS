#pragma once

// What holds a practice room in. On Windows it is an AppContainer, which is what holds programs from the Store: a program
// in one has rights to the folders that it was given and to nothing else of the person's, no network, and no way to a port of
// this PC outside. It takes no administrator. All that runs in a room is one job besides, which ends with this object,
// and so with the program that made it, however that ends.
//
// There is no room without a fence: where it cannot be made, `trouble` says why, and nothing is started.

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace terminal {

class Fence {
public:
  /// Why there is none on this system, or nothing.
  static std::string missing();
  /// `own` is the folder that the room may write in, and `programs` the one that it may read: both are there, and empty.
  Fence(const std::string& name, const std::filesystem::path& own, const std::filesystem::path& programs);
  ~Fence(); ///< all in it ended, and its name taken out of Windows again
  Fence(const Fence&) = delete;
  Fence& operator=(const Fence&) = delete;
  const std::string& trouble() const;

  struct Start {
    std::filesystem::path program;
    std::vector<std::string> words;
    std::filesystem::path folder;                   ///< where it stands
    std::vector<std::pair<std::string, std::string>> surroundings; ///< all that it is given: nothing of the person's
    std::filesystem::path says;                     ///< what it says goes into this file; empty: to `read`, and it hears `type`
  };
  /// What went wrong, or nothing.
  std::string start(const Start& what);
  /// For the one that is spoken with. `read` waits, and is empty once it has ended.
  bool type(const std::string& row);
  std::string read();
  /// All that runs in it is ended, and is gone when this comes back.
  void end();

  /// Where the system itself is: "C:\\Windows".
  static std::string system_folder();
  /// The name taken out of Windows, of a room whose maker is gone.
  static void forget(const std::string& name);
  /// Whether this program is in one itself, by what the system says.
  static bool around_us();

private:
  struct Impl;
  std::unique_ptr<Impl> _;
};

} // namespace terminal
