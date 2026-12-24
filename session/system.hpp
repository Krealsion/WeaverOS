#pragma once

// What the session asks of the system it runs on, but for the dialog (approvals.hpp), root's door
// (root_pipe.hpp) and secrets (core/secret). Each system has a half of its own: system_windows.cpp,
// system_linux.cpp.

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace living {

/// Ends the session's wait from another thread.
class Wake {
public:
  Wake();
  ~Wake();
  Wake(const Wake&) = delete;
  Wake& operator=(const Wake&) = delete;
  void raise();
  void lower();
  std::int64_t handle() const { return _h; } ///< as Loom's wait takes it: an event on Windows, a descriptor on Linux

private:
  std::int64_t _h = 0;
};

unsigned long own_number(); ///< this process's

/// The process that listens on this port of this machine already; 0 when none does, or it cannot be told.
unsigned long who_listens(std::uint16_t port);
/// The account whose program that is, when it is another one than this; empty when it is not, or nobody can tell.
std::string stranger_listens(std::uint16_t port);

/// Whether some program has this file open to write into it: what is in it now may be half of what it is to be. False
/// where that cannot be told, as on a disk of another machine.
bool written_to(const std::filesystem::path& file);

/// Hears the system ask this process to end, for as long as it is there. Linux asks before it ends a program, as
/// the machine goes down say, and what is kept is put down first. Windows asks nothing of one like this.
class ToldToEnd {
public:
  ToldToEnd();
  ~ToldToEnd();
  ToldToEnd(const ToldToEnd&) = delete;
  ToldToEnd& operator=(const ToldToEnd&) = delete;
  std::string how() const; ///< how it was said; empty until then
};

/// Has this done before the process ends because the display that its windows are on has gone: under X11, Xlib ends
/// whoever was on it, there and then. On Wayland it goes on without, and Windows takes no display away.
class DisplayGone {
public:
  explicit DisplayGone(std::function<void()> first);
  ~DisplayGone();
  DisplayGone(const DisplayGone&) = delete;
  DisplayGone& operator=(const DisplayGone&) = delete;
};

/// Whether what runs a boxed piece is with this session.
bool box_is_here();

/// Whether what is done in a window ends the session's wait: on Windows it comes as this thread's messages. On Linux it
/// comes to SDL alone, and to nothing that can be waited on.
inline constexpr bool waits_for_messages =
#if defined(_WIN32)
    true;
#else
    false;
#endif

} // namespace living
