#pragma once

// A .zip as somebody hands one over, read by us and not by a program of the system's: Linux' own tar knows no .zip,
// and here all of it is looked at before anything is written. What names a place outside of its folder, is no plain
// file or folder, or is called what one of the systems cannot hold is refused, and the whole .zip with it.
//
//     std::ifstream in(file, std::ios::binary);
//     const auto all = living::zip::list(in, {}, &why);
//     for (const auto& each : *all) if (!each.folder) const auto bytes = living::zip::read(in, each, &why);
//
// It reads what is stored or deflated, which is what a .zip is nearly always; one with a password or larger than
// 4 GB is refused in words.

#include <cstdint>
#include <istream>
#include <optional>
#include <string>
#include <vector>

namespace living::zip {

struct Bounds {
  std::size_t entries = 2000, letters = 120; ///< how many files and folders; how long a path in it may be
  std::uint64_t each = 512ull << 20, all = 2ull << 30;
};

struct Entry {
  std::string name; ///< with `/` between its parts, and none at its end
  bool folder = false;
  std::uint64_t at = 0, packed = 0, size = 0; ///< where it stands in the .zip
  std::uint32_t crc = 0;
  int how = 0; ///< 0 stored, 8 deflated
};

/// Everything in it, or nothing and why.
std::optional<std::vector<Entry>> list(std::istream& in, const Bounds& bounds, std::string* why);
/// One file's bytes, just as many as were said and the ones that were packed; or nothing and why.
std::optional<std::string> read(std::istream& in, const Entry& entry, std::string* why);

/// Whether every system can hold a file by this path, and it stays in its folder.
bool good_path(const std::string& path, std::string* why);

} // namespace living::zip
