#include "looks.hpp"
#include "line_words.hpp"
#include "outside.hpp"

#include <zengine/assets.hpp>
#include <zengine/words.hpp>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <thread>
#include <utility>

namespace terminal {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

struct Looks::Shared {
  std::mutex m;
  std::condition_variable cv;
  bool over = false;
  std::function<void()> wake;
  struct One {
    Is is;
    Clock::time_point at{};
    bool asked = false;
  };
  std::map<std::string, One> all;
  std::deque<std::pair<std::string, bool>> wanted; ///< and whether it is to be read
  std::vector<Page> pages;
  std::uint64_t changes = 1;
};

namespace {
constexpr std::size_t most_known = 4000;

/// A name that is a device on Windows in whatever folder it stands: `C:\\x\\com1.txt` is the port.
bool device(const fs::path& path) {
  if constexpr (fs::path::preferred_separator != '\\') return false;
  for (const fs::path& part : path) {
    std::string name = small(zen::detail::utf8(part));
    name = name.substr(0, name.find('.'));
    while (name.ends_with(' ')) name.pop_back();
    if (name == "con" || name == "prn" || name == "aux" || name == "nul" || name == "conin$" || name == "conout$" || (name.size() == 4 && (name.starts_with("com") || name.starts_with("lpt")) && name[3] >= '0' && name[3] <= '9')) return true;
  }
  return false;
}

Looks::Is look(const std::string& named) {
  Looks::Is out{.known = true};
  const fs::path path = zen::detail::path_of(named);
  if (device(path) || !stays_here(path)) return out;
  std::error_code bad;
  const fs::file_status is = fs::status(path, bad);
  if (bad || !(fs::is_directory(is) || fs::is_regular_file(is))) return out;
  out.there = true, out.folder = fs::is_directory(is);
  if (!out.folder) out.size = fs::file_size(path, bad);
  else
    for (fs::directory_iterator at(path, bad), end; !bad && at != end && out.size < 1000; at.increment(bad)) ++out.size;
  out.when = fs::last_write_time(path, bad);
  return out;
}

Looks::Page page_of(const std::string& named) {
  Looks::Page out{named, {}, {}};
  const Looks::Is is = look(named);
  if (!is.there || is.folder) return out.wrong = "it is not there any more", out;
  if (is.size > Looks::most) return out.wrong = "it is too long to be read here", out;
  std::ifstream in(zen::detail::path_of(named), std::ios::binary);
  out.words.assign(std::istreambuf_iterator<char>(in), {});
  if (!in.good() && !in.eof()) return out.words.clear(), out.wrong = "it cannot be read just now", out;
  if (out.words.starts_with("\xef\xbb\xbf")) out.words.erase(0, 3);
  if (out.words.contains('\0') || zen::detail::whole_text(out.words) != out.words) return out.words.clear(), out.wrong = "it is no text", out;
  std::erase(out.words, '\r');
  return out;
}

} // namespace

bool stays_here(const fs::path& path) {
  std::error_code none;
  fs::path so_far;
  int links = 0;
  for (const fs::path& part : path) {
    so_far /= part;
    fs::path at = so_far;
    while (fs::is_symlink(fs::symlink_status(at, none))) {
      const fs::path to = fs::read_symlink(at, none);
      if (none || ++links > 20 || !of_another_pc("\"" + zen::detail::utf8(to) + "\"").empty()) return false;
      at = to.is_absolute() ? to : at.parent_path() / to;
    }
  }
  return of_another_pc("\"" + zen::detail::utf8(path) + "\"").empty();
}

Looks::Looks(std::function<void()> wake) : _(std::make_shared<Shared>()) {
  _->wake = std::move(wake);
  std::thread([shared = _] {
    std::unique_lock lock(shared->m);
    for (;;) {
      shared->cv.wait(lock, [&] { return shared->over || !shared->wanted.empty(); });
      if (shared->over) return;
      const auto [path, reads] = shared->wanted.front();
      shared->wanted.pop_front();
      lock.unlock();
      Page page;
      Is is;
      if (reads) page = page_of(path);
      else is = look(path);
      lock.lock();
      if (shared->over) return;
      if (reads) shared->pages.push_back(std::move(page)), ++shared->changes;
      else {
        Shared::One& one = shared->all[path];
        if (!one.is.known || one.is.there != is.there || one.is.folder != is.folder || one.is.size != is.size || one.is.when != is.when) ++shared->changes;
        one = {is, Clock::now(), false};
      }
      if (shared->wake) shared->wake(); // with the lock held: whoever takes this object down waits for it
    }
  }).detach();
}
Looks::~Looks() {
  std::lock_guard lock(_->m);
  _->over = true, _->wake = nullptr;
  _->cv.notify_all();
}

Looks::Is Looks::at(const std::string& path) {
  std::lock_guard lock(_->m);
  if (_->all.size() > most_known) _->all.clear();
  Shared::One& one = _->all[path];
  if (!one.asked && (!one.is.known || Clock::now() - one.at > std::chrono::seconds(5))) one.asked = true, _->wanted.emplace_back(path, false), _->cv.notify_all();
  return one.is;
}
std::uint64_t Looks::changes() const {
  std::lock_guard lock(_->m);
  return _->changes;
}
void Looks::read(const std::string& path) {
  std::lock_guard lock(_->m);
  _->wanted.emplace_back(path, true), _->cv.notify_all();
}
std::vector<Looks::Page> Looks::take() {
  std::lock_guard lock(_->m);
  return std::exchange(_->pages, {});
}

} // namespace terminal
