#pragma once

// What the link waits on besides its connection, and whether a process is still there: an event on Windows, a descriptor on
// Linux (signal_windows.cpp, signal_linux.cpp).

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace terminal {

class Signal {
public:
  Signal();
  ~Signal();
  Signal(const Signal&) = delete;
  Signal& operator=(const Signal&) = delete;
  void raise(); ///< on any thread: one wait ends, the one that is now or the next
  /// Until it is raised, one of these is ready as Loom means it (zen/host/wait_set.hpp), or so many milliseconds are over.
  void wait(const std::vector<std::int64_t>& handles, const std::vector<std::int64_t>& writable, int most);

private:
  std::int64_t _h = 0;
};

bool process_runs(unsigned long id);

/// The account, by its name, whose program has the other end of this connection to a port of this machine, when it is not
/// this one's. Who listens there tells less: one that does so for moments alone is not seen, and is connected to all the
/// same. Empty too where it cannot be told, as on Windows; and nothing when no program took it within two seconds.
std::optional<std::string> stranger_took(std::int64_t socket, std::uint16_t port);

} // namespace terminal
