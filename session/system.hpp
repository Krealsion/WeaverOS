#pragma once

// What the session asks of the system it runs on, but for the dialog (approvals.hpp), root's door
// (root_pipe.hpp), secrets (core/secret) and who listens on a port (core/door). Each system has a half of its own: system_windows.cpp,
// system_linux.cpp.

#include <door.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>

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

/// What was done on this thread since this was made: how long the processor worked at it, and how long that took by the
/// clock, both in milliseconds. Where other programs want the processor too, the one is far less than the other.
class Worked {
public:
  Worked();
  double ms() const;
  double by_clock() const;

private:
  double _began = 0;
  std::uint64_t _had = 0;
};

/// Whether some program has this file open to write into it: what is in it now may be half of what it is to be. False
/// where that cannot be told, as on a disk of another machine.
bool written_to(const std::filesystem::path& file);

/// Whether two folders that are there lie on one disk, so that what is in the one can go into the other by its name alone.
bool same_disk(const std::filesystem::path& a, const std::filesystem::path& b);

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

/// Whether a path, as somebody spelled it, is on a disk of this machine, and so is each link on the way: they are read, and not
/// followed. Windows takes others for files as well: another machine's, to which it goes in this person's name, and pipes,
/// which may let one wait for good. A letter may stand for a folder of another machine's, too.
bool on_a_disk_here(const std::string& path);

/// Have a thread that waits for a file give up waiting, where the system can be told to; what it asked fails then.
void wait_no_more(std::jthread& thread);

/// Whether what runs a boxed piece is with this session.
bool box_is_here();

/// The middle of the window that the person is at, whichever program's it is. False where nobody says, as on Linux.
bool person_is_at(int* x, int* y);

/// Whether what is done in a window ends the session's wait: on Windows it comes as this thread's messages. On Linux it
/// comes to SDL alone, and to nothing that can be waited on.
inline constexpr bool waits_for_messages =
#if defined(_WIN32)
    true;
#else
    false;
#endif

} // namespace living
