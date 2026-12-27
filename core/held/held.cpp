#include "held.hpp"
#include "upgrade.hpp"

#include <replace.hpp>

#include <chrono>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <thread>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace living {

namespace fs = std::filesystem;

std::uint64_t fingerprint(std::string_view bytes) { // FNV-1a
  std::uint64_t h = 0xcbf29ce484222325ull;
  for (const char c : bytes) h = (h ^ std::uint8_t(c)) * 0x100000001b3ull;
  return h;
}

namespace {

std::string stamp() {
  return std::format("{:%Y%m%d-%H%M%SZ}", std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()));
}

/// A name beside `file` that nothing has yet: its own, `kind`, and when.
fs::path beside(const fs::path& file, const char* kind) {
  std::error_code bad;
  fs::path to = fs::path(file) += kind + stamp();
  for (int n = 2; fs::exists(to, bad); ++n) to = fs::path(file) += std::format("{}{}-{}", kind, stamp(), n);
  return to;
}

/// Write the bytes whole or not at all: beside, then over the old in one step. Empty on success.
std::string write_whole(const fs::path& file, std::string_view bytes) {
  const fs::path writing = fs::path(file) += ".writing";
  {
    std::ofstream o(writing, std::ios::binary | std::ios::trunc);
    o.write(bytes.data(), std::streamsize(bytes.size()));
    o.flush();
    if (!o) return std::format("{} could not be written", writing.string());
  }
  // On the disk before it takes the old one's place, though the power go.
#if defined(_WIN32)
  if (const HANDLE h = CreateFileW(writing.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr); h != INVALID_HANDLE_VALUE)
    (void)FlushFileBuffers(h), (void)CloseHandle(h);
#else
  if (const int f = ::open(writing.c_str(), O_WRONLY | O_CLOEXEC); f >= 0) (void)::fsync(f), (void)::close(f);
#endif
  std::error_code bad;
  if (!replaced([&] { return fs::rename(writing, file, bad), !bad; }))
    return std::format("{} could not take the place of {}: {}", writing.string(), file.string(), bad.message());
  return {};
}

/// The upgrade a library exports, held open while the function is kept; none when it has none.
/// The library is the one the weave runs from, already loaded, so opening it again only counts it.
Held::Upgrade upgrade_in(const fs::path& library) {
  if (library.empty()) return {};
#if defined(_WIN32)
  HMODULE m = LoadLibraryW(library.c_str());
  if (!m) return {};
  std::shared_ptr<void> kept(m, [](void* h) { FreeLibrary(static_cast<HMODULE>(h)); });
  const auto f = reinterpret_cast<UpgradeAbi>(reinterpret_cast<void*>(GetProcAddress(m, upgrade_symbol)));
#else
  void* m = dlopen(library.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (!m) return {};
  std::shared_ptr<void> kept(m, [](void* h) { dlclose(h); });
  const auto f = reinterpret_cast<UpgradeAbi>(dlsym(m, upgrade_symbol));
#endif
  if (!f) return {};
  return [f, kept](std::string_view old) -> std::optional<std::string> {
    std::string made;
    const auto put = [](void* to, const char* bytes, std::size_t size) { static_cast<std::string*>(to)->assign(bytes, size); };
    if (f(old.data(), old.size(), put, &made) != 1) return std::nullopt;
    return made;
  };
}

} // namespace

Held::Held(fs::path folder) : _folder(std::move(folder)) {}

bool Held::good_name(std::string_view name) {
  if (name.empty() || name.size() > 120 || name.front() == '.') return false;
  for (const char c : name) {
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' ||
                    c == '-' || c == '_';
    if (!ok) return false;
  }
  return true;
}

std::string Held::file_name(std::string_view name) {
  std::string out;
  for (const char c : name) {
    if (c >= 'A' && c <= 'Z') out += '^', out += char(c + 32);
    else out += c;
  }
  return out;
}

fs::path Held::file_of(std::string_view name) const { return _folder / (file_name(name) + ".held"); }

void Held::forget(std::string_view name) {
  if (const auto last = _last.find(name); last != _last.end()) _last.erase(last);
  if (const auto unread = _unread.find(name); unread != _unread.end()) _unread.erase(unread);
}

Held::PutDown Held::put_down(loom::Switchboard& bus, loom::WeaveId id, std::string_view name) {
  PutDown out;
  if (!good_name(name)) {
    out.words = std::format("'{}' cannot name a held file", name);
    return out;
  }
  std::string bytes;
  try {
    bytes = bus.snapshot_bytes(id);
  } catch (const std::exception& e) {
    out.words = std::format("{}: its state could not be read: {}", name, e.what());
    return out;
  }
  out.bytes = bytes.size();
  const std::uint64_t print = fingerprint(bytes);
  if (const auto last = _last.find(name); last != _last.end() && last->second == print) {
    out.was = PutDown::Was::Unchanged;
    out.words = std::format("{}: unchanged, {} bytes", name, bytes.size());
    return out;
  }
  std::error_code bad;
  fs::create_directories(_folder, bad);
  if (const auto unread = _unread.find(name); unread != _unread.end()) {
    const fs::path aside = beside(file_of(name), ".unread-");
    fs::rename(file_of(name), aside, bad);
    if (bad && fs::exists(file_of(name))) {
      out.words = std::format("{}: what was kept could not be read, and cannot be moved aside ({}), so nothing is put down over it",
                              name, bad.message());
      return out;
    }
    _unread.erase(unread);
  }
  if (const std::string trouble = write_whole(file_of(name), bytes); !trouble.empty()) {
    out.words = std::format("{}: {}", name, trouble);
    return out;
  }
  _last.insert_or_assign(std::string(name), print);
  out.was = PutDown::Was::Written;
  out.words = std::format("{}: put down, {} bytes", name, bytes.size());
  return out;
}

fs::path Held::set_aside(std::string_view name, std::string_view bytes) {
  std::error_code bad;
  fs::create_directories(_folder, bad);
  const fs::path to = beside(file_of(name), ".refused-"); // never over an earlier one
  if (!write_whole(to, bytes).empty()) return {};
  fs::remove(file_of(name), bad);
  forget(name);
  return to;
}

Held::PickUp Held::pick_up(loom::Switchboard& bus, loom::WeaveId id, std::string_view name) {
  return pick_up(bus, id, name, Upgrade());
}

Held::PickUp Held::pick_up(loom::Switchboard& bus, loom::WeaveId id, std::string_view name, const Upgrade& upgrade) {
  PickUp out;
  if (!good_name(name)) {
    out.words = std::format("'{}' cannot name a held file", name);
    return out;
  }
  const fs::path file = file_of(name);
  std::error_code bad;
  if (!fs::exists(file, bad)) {
    out.was = PickUp::Was::NothingKept;
    out.words = std::format("{}: nothing kept, it starts as it was loaded", name);
    return out;
  }
  std::string bytes;
  { // closed again before anything else is done with the file, which Windows would refuse
    // Another program may hold it for a moment, one that looks for viruses say.
    bool read = false;
    for (int tries = 0; !read && tries < 20; ++tries) {
      if (tries) std::this_thread::sleep_for(std::chrono::milliseconds(50));
      std::ifstream in(file, std::ios::binary);
      bytes.assign(std::istreambuf_iterator<char>(in), {});
      read = in.is_open() && !in.bad();
    }
    if (!read) {
      _unread.emplace(name);
      out.words = std::format("{}: {} could not be read, so it starts as it was loaded; the file is not written over",
                              name, file.string());
      return out;
    }
  }
  out.bytes = bytes.size();
  loom::ReviveOutcome r;
  try {
    r = bus.swap_state(id, bytes);
  } catch (const std::exception&) { // what it threw is about a library's bytes, and says nothing to whoever reads this
    out.was = PickUp::Was::Fell;
    out.aside = set_aside(name, bytes);
    out.words = std::format("{}: it fell as it was given back what it kept, and starts as it was loaded{}", name,
                            out.aside.empty() ? std::string() : ". What it kept is now " + out.aside.filename().string());
    return out;
  }
  if (r.revived) {
    _last.insert_or_assign(std::string(name), fingerprint(bytes));
    out.was = PickUp::Was::PickedUp;
    out.words = std::format("{}: picked up, {} bytes", name, bytes.size());
    return out;
  }
  // Another shape: the weave's library may know how the old becomes the new.
  std::string upgrade_words;
  if (upgrade) {
    std::optional<std::string> made;
    try {
      made = upgrade(bytes);
    } catch (const std::exception& e) {
      upgrade_words = std::string("; its upgrade failed: ") + e.what();
    }
    if (made) {
      loom::ReviveOutcome u;
      try {
        u = bus.swap_state(id, *made);
      } catch (const std::exception& e) {
        u.revived = false, upgrade_words = std::string("; what its upgrade made could not be given: ") + e.what();
      }
      if (u.revived) {
        out.aside = beside(file, ".before-upgrade-");
        fs::copy_file(file, out.aside, bad);
        if (bad) out.aside.clear();
        const std::string trouble = write_whole(file, *made);
        if (trouble.empty()) _last.insert_or_assign(std::string(name), fingerprint(*made));
        out.was = PickUp::Was::PickedUp;
        out.upgraded = true;
        out.bytes = made->size();
        out.words = std::format("{}: picked up after its upgrade from an older shape, {} bytes from {}{}{}", name,
                                made->size(), bytes.size(),
                                out.aside.empty() ? std::string() : ", the old kept as " + out.aside.filename().string(),
                                trouble.empty() ? std::string() : "; " + trouble);
        return out;
      }
      if (upgrade_words.empty()) upgrade_words = "; the gate refused what its upgrade made too (" + u.refusal.message() + ")";
    } else if (upgrade_words.empty()) {
      upgrade_words = "; its upgrade did not know the old shape";
    }
  }
  out.was = PickUp::Was::Refused;
  out.aside = beside(file, ".refused-"); // never over an earlier refusal
  fs::rename(file, out.aside, bad);
  if (bad) out.aside.clear();
  out.words = std::format("{}: the gate refused what was kept ({}){}; it starts as it was loaded{}", name,
                          r.refusal.message(), upgrade_words,
                          out.aside.empty() ? std::string(", and the kept file stays where it was")
                                            : ", and the kept file is now " + out.aside.filename().string());
  return out;
}

Held::PickUp Held::pick_up(loom::Switchboard& bus, loom::WeaveId id, std::string_view name,
                           const fs::path& library) {
  return pick_up(bus, id, name, upgrade_in(library));
}

} // namespace living
