#include "outbox_watch.hpp"

#include <zengine/assets.hpp>

#include <array>
#include <chrono>
#include <utility>

namespace terminal {

namespace fs = std::filesystem;

namespace {
using Stamps = std::array<fs::file_time_type, 2>;
Stamps stamps_of(const fs::path& folder) {
  Stamps out{};
  for (std::size_t i = 0; i < 2; ++i) {
    std::error_code none;
    if (const auto t = fs::last_write_time(folder / (i ? "questions.json" : "status.json"), none); !none) out[i] = t;
  }
  return out;
}
} // namespace

void OutboxWatch::look_in(const std::string& folder) {
  {
    const std::lock_guard lock(_m);
    if (folder == _folder) return;
    _folder = folder, _other = true;
    if (folder.empty()) _read = Outbox{};
  }
  _said.notify_all();
  if (!_thread.joinable()) _thread = std::jthread([this](std::stop_token over) { go_on(over); });
}

std::optional<Outbox> OutboxWatch::take() {
  const std::lock_guard lock(_m);
  return std::exchange(_read, std::nullopt);
}

void OutboxWatch::go_on(std::stop_token over) {
  std::optional<Stamps> known;
  std::unique_lock lock(_m);
  while (!over.stop_requested()) {
    if (std::exchange(_other, false)) known.reset();
    if (const std::string folder = _folder; !folder.empty()) {
      lock.unlock();
      const fs::path at = zen::detail::path_of(folder);
      const Stamps now = stamps_of(at);
      std::optional<Outbox> read;
      if (now != known) {
        read = read_outbox(at);
        // Written while it was read, or not to be opened just then as another was put in its place: the next look tells.
        const bool there = now[0] != fs::file_time_type{} || now[1] != fs::file_time_type{};
        if (stamps_of(at) != now || (there && !read->there && read->wrong.empty())) read.reset();
        else known = now;
      }
      lock.lock();
      if (read && !_other) {
        _read = std::move(read);
        lock.unlock(), _news(), lock.lock();
      }
    }
    _said.wait_for(lock, over, std::chrono::milliseconds(500), [&] { return _other; });
  }
}

} // namespace terminal
