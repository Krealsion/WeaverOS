#pragma once

// The one way into root (root.cpp). What follows is so on Windows; on Linux there is no such way yet, and whoever asks
// for root is told that (root_pipe_linux.cpp).
//
// It is a named pipe to the helper that Windows' own prompt started with
// higher rights. It is made when a person asks for root and is gone when root closes; nothing else in the
// session reaches root's console.
//
// Whoever is at the other end is let in only after the session has seen, through the pipe, that it runs at
// High integrity, which nobody gets without that prompt. The helper connects allowing identification only:
// the session takes its identity for the moment of looking and can do nothing with it.
//
// A pipe of this name that somebody made before is an error here and not a trap; its access list has this
// user and administrators and nobody else; and no other machine reaches it.

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace living {

/// Who was at the other end.
struct Knock {
  unsigned long process = 0;
  std::string file;       ///< its program
  std::string user;       ///< "this user", or which
  std::string level;      ///< "High", "Medium" and so on
  std::string refused;    ///< why; empty when it was let in
};

class RootPipe {
public:
  /// `most`: bytes of one message, and what may wait to be written is sixty-four times that.
  static constexpr std::size_t most = 64 * 1024;
  static constexpr unsigned high = 0x3000, medium = 0x2000;
  /// Whether this system has a way into root at all.
  static constexpr bool there =
#if defined(_WIN32)
      true;
#else
      false;
#endif

  /// `least`: the level asked of the other end. `wake` is called on a thread of this object's.
  /// `name`: for a test; a session's has letters nobody can guess in it.
  RootPipe(unsigned least, std::function<void()> wake, std::string name = {});
  ~RootPipe(); ///< the other end finds it closed
  RootPipe(const RootPipe&) = delete;
  RootPipe& operator=(const RootPipe&) = delete;

  /// Its name, or empty when it could not be made: then `trouble` says why.
  const std::string& name() const;
  const std::string& trouble() const;
  /// Those who came since the last time, let in or not. At most one is ever let in.
  std::vector<Knock> knocks();
  bool open() const; ///< one is let in, and still there
  bool gone() const; ///< one was let in, and is there no more
  std::vector<std::string> take();
  void say(std::string message);

private:
  struct Impl;
  std::unique_ptr<Impl> _;
};

} // namespace living
