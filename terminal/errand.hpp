#pragma once

// A program run in the background for the person, what it says shown line by line: weaveros.py, for
// what is not the session's to do. It gets no window and no keyboard.

#include "program.hpp"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace terminal {

class Errand {
public:
  /// What went wrong with starting it is its only line.
  /// `hears`: it is spoken with, row by row, and is told that it is over by its input's end.
  Errand(std::string what, const Start& line, const std::filesystem::path& folder, bool hears = false);
  ~Errand(); ///< the program goes on, unheard; one that is spoken with hears its end
  void tell(const std::string& row);
  /// Done on another thread when it said something, so that a window which rests looks.
  void on_news(std::function<void()> what);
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
