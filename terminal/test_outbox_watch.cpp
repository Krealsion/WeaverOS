// The outbox read beside the window: what is there comes by itself, whole, and nobody waits for it.

#include "outbox_watch.hpp"

#include <zengine/assets.hpp>
#include <zengine/rehearsal.hpp>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

using namespace terminal;
namespace fs = std::filesystem;

namespace {
using Clock = std::chrono::steady_clock;

struct Folder {
  fs::path at = fs::temp_directory_path() / ("outbox-watch-" + std::to_string(Clock::now().time_since_epoch().count()));
  Folder() { fs::create_directories(at); }
  ~Folder() {
    std::error_code none;
    fs::remove_all(at, none);
  }
  std::string name() const { return zen::detail::utf8(at); }
  /// As who writes them does it: whole beside it, and then in its place.
  void put(const char* file, const std::string& words) const {
    const fs::path part = at / (std::string(file) + ".part");
    std::ofstream(part, std::ios::binary) << words;
    for (std::error_code busy; fs::rename(part, at / file, busy), busy;) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
};
std::string asks(int n, const std::string& why = "") {
  return R"({"all": [{"n": )" + std::to_string(n) + R"(, "ask": "Which?", "why": ")" + why + R"(", "asked": ["2026-12-25 00:21"]}]})";
}

/// What comes within so long, and nothing when nothing does.
std::optional<Outbox> wait_for(OutboxWatch& w, double seconds = 20) {
  for (const auto end = Clock::now() + std::chrono::duration<double>(seconds); Clock::now() < end; std::this_thread::sleep_for(std::chrono::milliseconds(2)))
    if (auto read = w.take()) return read;
  return std::nullopt;
}
bool asks_only(const std::optional<Outbox>& read, int n) { return read && read->questions.size() == 1 && read->questions[0].n == n; }
} // namespace

ZEN_TEST("what stands in the two files comes by itself, once, and again when one is another") {
  const Folder f;
  f.put("status.json", R"({"who": "vision", "agents": [{"name": "ada", "state": "going"}]})");
  std::atomic<int> news = 0;
  OutboxWatch w([&] { ++news; });
  w.look_in(f.name());
  const auto first = wait_for(w);
  ZEN_CHECK(first && first->who == "vision" && first->workers.size() == 1 && first->questions.empty());
  ZEN_CHECK_SAME(news.load(), 1);
  ZEN_CHECK(!wait_for(w, 1.3)); // as it was: no news
  f.put("questions.json", asks(7));
  const auto then = wait_for(w);
  ZEN_CHECK(asks_only(then, 7) && then->who == "vision");
}

ZEN_TEST("another folder counts at once, and none is an empty one") {
  const Folder one, two;
  one.put("questions.json", asks(1)), two.put("questions.json", asks(2));
  OutboxWatch w([] {});
  w.look_in(one.name());
  ZEN_CHECK(asks_only(wait_for(w), 1));
  w.look_in(two.name());
  ZEN_CHECK(asks_only(wait_for(w), 2));
  w.look_in("");
  const auto none = wait_for(w);
  ZEN_CHECK(none && !none->there && none->questions.empty());
}

ZEN_TEST("who takes it is not held up by the reading, however long that is") {
  const Folder f;
  f.put("questions.json", asks(7, std::string(7u << 20, 'x')));
  OutboxWatch w([] {});
  w.look_in(f.name());
  // Whoever shared the reading's lock would stand in the very call that gets it, for all the time that it takes.
  std::optional<Outbox> read;
  Clock::duration last{};
  for (const auto end = Clock::now() + std::chrono::seconds(20); !read && Clock::now() < end;) {
    const auto from = Clock::now();
    read = w.take(), last = Clock::now() - from;
  }
  ZEN_CHECK(asks_only(read, 7));
  ZEN_CHECK(last < std::chrono::milliseconds(8));
}
