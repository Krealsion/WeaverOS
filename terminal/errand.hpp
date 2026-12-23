#pragma once

// A program run in the background for the person, what it says shown line by line: weaveros.py, for
// what is not the session's to do. It gets no window and no keyboard.

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace terminal {

class Errand {
public:
  /// `line`: a whole command line. What went wrong with starting it is its only line.
  Errand(std::string what, const std::wstring& line, const std::filesystem::path& folder);
  ~Errand(); ///< the program goes on, unheard
  const std::string& what() const { return _what; }
  std::vector<std::string> said();
  /// Its exit code, once it has ended and all it said was taken.
  std::optional<unsigned long> ended();

private:
  struct Impl;
  std::string _what;
  std::shared_ptr<Impl> _;
};

} // namespace terminal
