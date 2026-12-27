#include "opened.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <fstream>
#include <iterator>

namespace terminal {

namespace fs = std::filesystem;

namespace {
constexpr auto each = std::chrono::milliseconds(150);
constexpr std::size_t most = 1 << 20; ///< of a file that is read: a text is far smaller, and the session says so of one that is not

std::optional<std::string> read(const fs::path& file) {
  std::error_code none;
  if (fs::file_size(file, none) > most || none) return {};
  std::ifstream in(file, std::ios::binary);
  if (!in) return {};
  std::string out(std::istreambuf_iterator<char>(in), {});
  // What some editors begin a file with, and how they end a row, is no part of a text.
  if (out.starts_with("\xef\xbb\xbf")) out.erase(0, 3);
  std::erase(out, '\r');
  return in.bad() ? std::nullopt : std::optional(std::move(out));
}
/// Whole or not at all: beside, and then in its place.
bool write(const fs::path& file, const std::string& text) {
  std::error_code bad;
  fs::path beside = file;
  beside += ".new";
  {
    std::ofstream out(beside, std::ios::binary);
    out << text;
    if (!out.flush()) return false;
  }
  fs::rename(beside, file, bad);
  return !bad;
}
std::string plain(std::string s) { // more rows with nothing in them at its end are no other text
  std::erase(s, '\r');
  while (s.ends_with('\n')) s.pop_back();
  return s;
}
} // namespace

std::string Opened::signs_of(const fs::path& file) {
  std::error_code none;
  const auto t = fs::last_write_time(file, none);
  const auto n = none ? 0 : fs::file_size(file, none);
  return none ? std::string() : std::format("{} {}", t.time_since_epoch().count(), n);
}

Opened::Opened(fs::path folder, std::function<void()> news) : _folder(std::move(folder)), _news(std::move(news)) {
  std::error_code none;
  for (const auto& e : fs::directory_iterator(_folder, none)) {
    const std::u8string is = e.path().filename().u8string();
    const std::string name(is.begin(), is.end());
    if (!fs::exists(folder_of(name) / (name + ".before"), none)) continue;
    if (const auto text = read(file_of(name))) _files[name] = {*text, signs_of(file_of(name)), {}};
  }
  _thread = std::jthread([this](std::stop_token over) {
    std::unique_lock lock(_m);
    // With nothing laid out it sleeps until something is.
    while (!over.stop_requested()) {
      if (_files.empty()) _over.wait(lock, over, [this] { return !_files.empty(); });
      else (void)_over.wait_for(lock, over, each, [] { return false; });
      if (over.stop_requested()) return;
      const std::size_t had = _written.size();
      look();
      if (_written.empty() || _written.size() == had) continue;
      lock.unlock(), _news(), lock.lock();
    }
  });
}
Opened::~Opened() { _thread.request_stop(), _over.notify_all(); }

/// Read once it stood still from one look to the next: an editor empties a file first, and then writes into it.
void Opened::look() {
  for (auto& [name, f] : _files) {
    const std::string now = signs_of(file_of(name));
    if (now.empty() || now == f.signs) continue;
    if (std::exchange(f.seen, now) != now) continue;
    const auto text = read(file_of(name));
    if (!text) continue;
    f.signs = now;
    if (plain(*text) == plain(f.text)) continue;
    f.text = *text, _written[name] = *text;
  }
}

fs::path Opened::lay(const Text& what, std::string* why) {
  std::lock_guard lock(_m);
  const fs::path in = folder_of(what.name), file = file_of(what.name);
  std::error_code bad;
  fs::create_directories(in, bad);
  const auto beside = [&](const char* kind) { return in / (what.name + kind); };
  const bool again = what.changed && fs::exists(beside(".before"), bad);
  if (bad || (!again && !write(beside(".before"), what.text)) || !write(file, what.text)) return *why = "it could not be written into " + in.string() + ": is the disk full?", fs::path();
  if (what.made_out_of.empty()) fs::remove(beside(".from"), bad);
  else (void)write(beside(".from"), what.made_out_of);
  if (!what.version.empty()) (void)write(beside(".handed"), what.name + "\n" + what.version + "\n" + (what.own ? "" : "theirs\n"));
  _files[what.name] = {what.text, signs_of(file), {}}, _written.erase(what.name);
  _over.notify_all();
  return file;
}

bool Opened::put(const std::string& name, const std::string& text) {
  std::lock_guard lock(_m);
  if (!_files.contains(name) || !write(file_of(name), text)) return false;
  _files[name] = {text, signs_of(file_of(name)), {}}, _written.erase(name);
  return true;
}

std::vector<std::pair<std::string, std::string>> Opened::written() {
  std::lock_guard lock(_m);
  std::vector<std::pair<std::string, std::string>> out(_written.begin(), _written.end());
  _written.clear();
  return out;
}

std::optional<std::string> Opened::before(const std::string& name) const { return read(folder_of(name) / (name + ".before")); }

void Opened::settled(const std::string& name) {
  std::lock_guard lock(_m);
  if (const auto at = _files.find(name); at != _files.end()) (void)write(folder_of(name) / (name + ".before"), at->second.text);
}

} // namespace terminal
