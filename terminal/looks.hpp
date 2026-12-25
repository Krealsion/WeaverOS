#pragma once

// What is on the disk, looked at beside the window's steps: a disk that sleeps, or a stick that was pulled out, may take seconds
// to say so, and the window goes on meanwhile. What another PC would hear of is never looked at.

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace terminal {

class Looks {
public:
  /// `wake` is called on a thread of this object's when there is something new.
  explicit Looks(std::function<void()> wake);
  ~Looks(); ///< one look that hangs holds up nobody
  Looks(const Looks&) = delete;
  Looks& operator=(const Looks&) = delete;

  struct Is {
    bool known = false, there = false, folder = false;
    std::uintmax_t size = 0; ///< of a folder: how many things are in it
    std::filesystem::file_time_type when{};
  };
  /// As it was at the last look; one that is some seconds old is made anew behind that.
  Is at(const std::string& path);
  std::uint64_t changes() const; ///< goes up when something is other than it was said to be

  static constexpr std::uintmax_t most = 200 * 1024; ///< bytes of a page that is read here
  struct Page {
    std::string path, words;
    std::string wrong; ///< why it cannot be read here
  };
  void read(const std::string& path);
  std::vector<Page> take(); ///< the pages that came

private:
  struct Shared;
  std::shared_ptr<Shared> _;
};

/// Whether what a name leads to is on this PC, link by link, without following one that leads away.
bool stays_here(const std::filesystem::path& path);

} // namespace terminal
