#pragma once

// A text program run in a pseudo console of Windows': what it writes is gathered here, and what is typed
// goes to it. It is a process apart, and no participant of the session. It and all it starts end with
// this object: they are one job.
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

namespace terminal {

class Program {
public:
  /// `line`: a whole command line, as Windows takes it apart. `wake` is called on a thread of this
  /// object's when there is something to take, or the program has ended.
  Program(const std::wstring& line, int columns, int rows, const std::filesystem::path& folder, std::function<void()> wake);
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

private:
  struct Impl;
  std::unique_ptr<Impl> _;
};

/// The program a command's first word names, found as Windows' own shell finds it: beside, or on the
/// PATH, with .exe and the like put on. What is to be started then, whole, or nothing and why not.
struct Found {
  std::wstring line;
  std::string wrong, right;
};
Found find_program(const std::string& command, const std::filesystem::path& folder);

} // namespace terminal
