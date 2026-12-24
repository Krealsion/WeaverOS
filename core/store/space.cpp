#include "space.hpp"

#include <replace.hpp>

#include <algorithm>
#include <chrono>
#include <ctime>
#include <format>
#include <fstream>
#include <sstream>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace living::store {

namespace {

constexpr const char* suffix = ".kept";
constexpr const char* first_line = "living.store 1";

bool plain_name(const std::string& n) {
  return !n.empty() && n.size() <= 64 &&
         n.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") ==
             std::string::npos;
}

std::string now_words() {
  const std::time_t t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
  std::tm tm{};
#if defined(_WIN32)
  localtime_s(&tm, &t);
#else
  localtime_r(&t, &tm);
#endif
  char out[32];
  std::strftime(out, sizeof out, "%Y-%m-%d %H:%M:%S", &tm);
  return out;
}

/// One line of the record: no line breaks in it.
std::string one_line(std::string s) {
  std::ranges::replace(s, '\n', ' ');
  std::ranges::replace(s, '\r', ' ');
  return s;
}

/// `bytes` at `to`, on the disk before this returns: written beside it, flushed, and put in its
/// place in one step.
bool write_durably(const fs::path& to, const std::string& bytes, std::string* words) {
  fs::path beside = to;
  beside += ".new";
#if defined(_WIN32)
  HANDLE h = ::CreateFileW(beside.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) return *words = "it could not be written beside the last", false;
  DWORD wrote = 0;
  const bool ok = ::WriteFile(h, bytes.data(), DWORD(bytes.size()), &wrote, nullptr) &&
                  wrote == bytes.size() && ::FlushFileBuffers(h);
  ::CloseHandle(h);
  const DWORD how = MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH;
  if (!ok || !replaced([&] { return ::MoveFileExW(beside.c_str(), to.c_str(), how) != 0; })) {
    std::error_code bad;
    fs::remove(beside, bad);
    return *words = "it could not be written; what was kept before is kept", false;
  }
  return true;
#else
  const int fd = ::open(beside.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
  if (fd < 0) return *words = "it could not be written beside the last", false;
  const bool ok =
      ::write(fd, bytes.data(), bytes.size()) == ssize_t(bytes.size()) && ::fsync(fd) == 0;
  ::close(fd);
  if (!ok || std::rename(beside.c_str(), to.c_str()) != 0) {
    std::error_code bad;
    fs::remove(beside, bad);
    return *words = "it could not be written; what was kept before is kept", false;
  }
  return true;
#endif
}

} // namespace

std::string Spaces::encode(const std::string& key) {
  static const char* hex = "0123456789ABCDEF";
  std::string out;
  for (const unsigned char c : key) {
    // A capital is `^` and its small letter: Windows makes no difference between names that differ in case.
    if (c >= 'A' && c <= 'Z') out += '^', out += char(c + 32);
    else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_') out += char(c);
    else out += '%', out += hex[c >> 4], out += hex[c & 15];
  }
  return out;
}

std::string Spaces::decode(const std::string& file_name) {
  std::string out;
  for (std::size_t i = 0; i < file_name.size(); ++i) {
    if (file_name[i] == '%' && i + 2 < file_name.size()) {
      out += char(std::stoi(file_name.substr(i + 1, 2), nullptr, 16));
      i += 2;
    } else if (file_name[i] == '^' && i + 1 < file_name.size()) {
      out += char(file_name[++i] - 32);
    } else {
      out += file_name[i];
    }
  }
  return out;
}

fs::path Spaces::file_of(const std::string& kind, const std::string& name,
                         const std::string& key) const {
  return _root / kind / encode(name) / (encode(key) + suffix);
}

bool Spaces::good_key(const std::string& key, std::string* words) const {
  if (key.empty()) return *words = "a key is not empty", false;
  if (key.size() > _bounds.key_bytes)
    return *words = std::format("a key is at most {} bytes", _bounds.key_bytes), false;
  for (const unsigned char c : key)
    if (c < 32 || c == 127)
      return *words = "a key has no line breaks or other control characters", false;
  if (encode(key).size() > 230)
    return *words = "that key is too long for a file's name: capitals and letters outside a to z take more of it", false;
  return true;
}

bool Spaces::put(const std::string& kind, const std::string& name, const std::string& key,
                 const std::string& value, const std::string& shape, const std::string& writer,
                 std::string* words) const {
  if (!plain_name(kind) || !plain_name(name)) return *words = "no space is kept for that", false;
  if (!good_key(key, words)) return false;
  if (value.size() > _bounds.value_bytes)
    return *words = std::format("a value is at most {} bytes; this is {}", _bounds.value_bytes,
                                value.size()),
           false;
  const fs::path file = file_of(kind, name, key);
  std::error_code bad;
  fs::create_directories(file.parent_path(), bad);
  if (bad) return *words = "the space could not be made", false;
  std::size_t count = 0;
  std::uintmax_t bytes = 0;
  bool there = false;
  for (const auto& e : fs::directory_iterator(file.parent_path(), bad)) {
    if (e.path().extension() != suffix) continue;
    if (e.path() == file) {
      there = true;
      continue;
    }
    ++count;
    bytes += e.file_size(bad);
  }
  if (!there && count + 1 > _bounds.keys)
    return *words = std::format("the space holds {} keys at most; drop one first", _bounds.keys),
           false;
  if (bytes + value.size() > _bounds.space_bytes)
    return *words = std::format("the space holds {} bytes at most; drop something first",
                                _bounds.space_bytes),
           false;
  const std::string record =
      std::format("{}\nshape: {}\nwriter: {}\nat: {}\nbytes: {}\n\n", first_line, one_line(shape),
                  one_line(writer), now_words(), value.size());
  return write_durably(file, record + value, words);
}

Found Spaces::get(const std::string& kind, const std::string& name, const std::string& key) const {
  Found f;
  std::string why;
  if (!plain_name(kind) || !plain_name(name) || !good_key(key, &why)) {
    f.state = "absent", f.words = why.empty() ? "no space is kept for that" : why;
    return f;
  }
  const fs::path file = file_of(kind, name, key);
  std::error_code bad;
  if (!fs::exists(file, bad)) return f.state = "absent", f;
  std::ifstream in(file, std::ios::binary);
  std::stringstream all;
  all << in.rdbuf();
  const std::string text = all.str();
  f.state = "unreadable";
  const auto end = text.find("\n\n");
  if (!in && !in.eof()) return f.words = "the file could not be read", f;
  if (!text.starts_with(first_line) || end == std::string::npos)
    return f.words = "it is not a kept value: its record is not there", f;
  std::stringstream lines(text.substr(0, end));
  std::string line;
  long long said = -1;
  while (std::getline(lines, line)) {
    const auto colon = line.find(": ");
    if (colon == std::string::npos) continue;
    const std::string k = line.substr(0, colon), v = line.substr(colon + 2);
    if (k == "shape") f.shape = v;
    else if (k == "writer") f.writer = v;
    else if (k == "at") f.at = v;
    else if (k == "bytes") said = std::atoll(v.c_str());
  }
  f.value = text.substr(end + 2);
  if (said < 0 || std::size_t(said) != f.value.size()) {
    f.words = std::format("its record says {} bytes and {} are there", said, f.value.size());
    f.value.clear();
    return f;
  }
  f.state = "found";
  return f;
}

bool Spaces::drop(const std::string& kind, const std::string& name, const std::string& key,
                  std::string* words) const {
  if (!plain_name(kind) || !plain_name(name)) return *words = "no space is kept for that", false;
  if (!good_key(key, words)) return false;
  std::error_code bad;
  fs::remove(file_of(kind, name, key), bad);
  if (bad) return *words = "it could not be taken out", false;
  return true;
}

std::vector<std::string> Spaces::keys(const std::string& kind, const std::string& name,
                                      const std::string& prefix, std::string* words) const {
  std::vector<std::string> out;
  if (!plain_name(kind) || !plain_name(name)) return *words = "no space is kept for that", out;
  std::error_code bad;
  const fs::path dir = _root / kind / encode(name);
  if (!fs::exists(dir, bad)) return out;
  for (const auto& e : fs::directory_iterator(dir, bad)) {
    if (e.path().extension() != suffix) continue;
    std::string key = decode(e.path().stem().string());
    if (key.starts_with(prefix)) out.push_back(std::move(key));
  }
  std::ranges::sort(out);
  return out;
}

} // namespace living::store
