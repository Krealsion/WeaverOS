#pragma once

// The broker's spaces on disk, with no Loom in them: `<root>/<kind>/<name>/`, one file a key.
// Every name on the disk is made here (a key's bytes outside small letters, digits, - and _
// written as %XX, and a capital as ^ and its small letter), never joined from an asker's text. A file is its record, then the value:
//
//     living.store 1
//     shape: garden.Setups v1
//     writer: piece shop
//     at: 2026-12-17 21:30:00
//     bytes: 1234
//
//     <the value's 1234 bytes>
//
// written beside the one it replaces, flushed to the disk, and put in its place in one step, so
// a put answered is kept, and a write cut short leaves the last good value.

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace living::store {

/// What a space may hold. A put past one is refused; what is kept stays readable and droppable.
struct Bounds {
  std::size_t key_bytes = 200, value_bytes = 1 << 20, keys = 1000;
  std::uintmax_t space_bytes = 64ull << 20;
};

struct Found {
  std::string state; ///< found, absent, unreadable
  std::string value, shape, writer, at, words;
};

class Spaces {
public:
  explicit Spaces(std::filesystem::path root, Bounds bounds = {})
      : _root(std::move(root)), _bounds(bounds) {}

  /// `kind` is the session's word for who it is (pieces, guests, weaves) and `name` which one; both
  /// are checked to be plain names here too. True when kept; else false, and why in `words`.
  bool put(const std::string& kind, const std::string& name, const std::string& key,
           const std::string& value, const std::string& shape, const std::string& writer,
           std::string* words) const;
  Found get(const std::string& kind, const std::string& name, const std::string& key) const;
  bool drop(const std::string& kind, const std::string& name, const std::string& key,
            std::string* words) const;
  /// In order; `words` says why, when it could not tell.
  std::vector<std::string> keys(const std::string& kind, const std::string& name,
                                const std::string& prefix, std::string* words) const;

  /// The file a key is kept in: for a test, and for a person looking.
  std::filesystem::path file_of(const std::string& kind, const std::string& name,
                                const std::string& key) const;
  static std::string encode(const std::string& key);
  static std::string decode(const std::string& file_name);

private:
  bool good_key(const std::string& key, std::string* words) const;
  std::filesystem::path _root;
  Bounds _bounds;
};

} // namespace living::store
