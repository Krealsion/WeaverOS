#pragma once

// Reads the outbox (outbox.hpp) on a thread of its own whenever one of its two files is another. Read by the window's own
// thread it held up what somebody typed, by some twelve milliseconds each time and by far more on a busy PC, and an agent at
// work writes them many times an hour.

#include "outbox.hpp"

#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace terminal {

class OutboxWatch {
public:
  /// `news`: called on that thread when there is something to take.
  explicit OutboxWatch(std::function<void()> news) : _news(std::move(news)) {}
  /// The folder to look in from now on; none: nothing is looked at, and what was read is empty. To be said again costs nothing.
  void look_in(const std::string& folder);
  /// What was read last, once: nothing while it is as it was.
  std::optional<Outbox> take();

private:
  void go_on(std::stop_token over);

  std::function<void()> _news;
  std::mutex _m; // the three below
  std::string _folder;
  std::optional<Outbox> _read;
  bool _other = false; ///< the folder is another
  std::condition_variable_any _said;
  std::jthread _thread; ///< the last, so that it is over before what it uses goes
};

} // namespace terminal
