#include "session.hpp"

// What the session does for a boxed piece. The box ends what the piece does itself; what it asks for is done out here,
// by code that may do anything. So what it asks for is held to what a window needs: its own folder's files, a
// picture that others can wait for, and so much room and no more. A native piece is held to none of it, as it could do
// all of that itself.

#include "small.hpp"

#include <handed.hpp>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace living {

namespace {
constexpr std::uintmax_t most_of_a_module = 16 * 1024 * 1024; // the engine and a game are 1 MB

/// Whether what runs a module is with this session. Its program may be from before there was a box, with a newer core
/// in it; and to look for it only as the first module is opened would end the session.
bool box_is_here() {
#if defined(_WIN32)
  static HMODULE there = nullptr;
  if (!there) there = ::LoadLibraryExW(L"wasmtime.dll", nullptr, LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
  return there != nullptr;
#else
  return true;
#endif
}

constexpr int most_asked = 300;                              // between two steps: pictures, sounds, saves, words
// It is given all its files and saves as it begins, and holds each several times while it reads them, in the 64 MB
// that are its own.
constexpr std::uintmax_t most_kept = 4 * 1024 * 1024;
constexpr std::size_t most_handed = 8 * 1024 * 1024;
// A step or a picture may take 25 ms, and a fifth of all the time beyond that. A game that is heavy and means well
// stays within it at thirty steps a second; one that leaves the others nothing is stopped within a quarter of a minute.
constexpr double free_ms = 25, most_late = 5000;
} // namespace

std::string Session::no_boxed_one(const fs::path& file) {
  if (!is_boxed(file)) return {};
  std::error_code bad;
  // Loom compiles it whole as it opens it, and nothing ends that.
  if (const auto size = fs::file_size(file, bad); !bad && size > most_of_a_module) return std::format("it is boxed, and such a one is at most {} MB", most_of_a_module >> 20);
  if (!box_is_here()) return "it is boxed, and the box is not with this session yet, whose program is from before it: `stop` and `start` the session, and then load it again";
  return {};
}

void Session::hold_to_box(Piece& p, const fs::path& running) {
  if (std::exchange(p.boxed, is_boxed(running)) != p.boxed) p.assets->forget(); // what the other kind was shown
  p.assets->stay_inside(p.boxed);
  p.screen->strict(p.boxed);
  p.shelf->hold_to(p.boxed ? most_kept : 0);
  p.said = 0, p.late = 0, p.faults = 0;
}

Piece* Session::heard(loom::WeaveId id) {
  Piece* p = piece_of(id);
  if (!p || !p->boxed) return p;
  if (p->stopped) return nullptr;
  if (++p->said <= most_asked) return p;
  refused(*p, "it asked for more than " + std::to_string(most_asked) + " things in one step, and the rest was not done");
  return nullptr;
}

bool Session::may_note(Piece& p) {
  const double now = now_ms();
  if (now - p.notes_from > 10'000) p.notes_from = now, p.notes = 0;
  if (++p.notes == 21) note(p.name, "it writes more than 20 notes in 10 seconds, and the rest is left out", true);
  return p.notes <= 20;
}

void Session::refused(Piece& p, const std::string& what) {
  if (!what.empty() && may_note(p)) note(p.name, what, true);
}

void Session::held_up(Piece& p, double ms) {
  if (p.stopped) return;
  p.late += std::max(0.0, ms - free_ms);                     // and Session::run takes a fifth of the time off it
  if (p.late > most_late)
    stop(p, "it held up all the others", "it held up all the others, by 5 seconds and more, and is stopped now. `reload " + p.name + "` begins it anew, with what it kept");
}

void Session::stop(Piece& p, const std::string& why, const std::string& said) {
  if (!p.stopped && !said.empty()) note(p.name, said, true);
  p.trouble = why, p.stopped = p.paused = true;
  tell(_desk_id, Stepped{p.name, p.step + 1'000'000'000}); // whoever waits for a step of it waits no more
}

std::string Session::real_folder(const fs::path& folder) {
  std::error_code none;
  const fs::path real = fs::canonical(folder, none);
  return none || !fs::is_directory(real, none) ? std::string() : utf8(real);
}

bool Session::folder_allowed(const std::string& artifact, const std::string& folder, const fs::path& library) const {
  if (folder.empty()) return true;
  if (const std::string beside = real_folder(library.parent_path()); !beside.empty() && same_name(folder, utf8(path_of(beside) / "assets"))) return true;
  const auto at = _folders.find(artifact);
  return at != _folders.end() && same_name(folder, at->second);
}

void Session::asking_for(const std::string& owner, const fs::path& copy, const fs::path& library, const fs::path& folder) {
  _asking_owner = owner, _undecided.reset(), _asking_folder.clear();
  if (folder.empty() || !is_boxed(copy)) return; // a native one reads what it likes
  _asking_folder = real_folder(folder);
  _asking_library = library;
}

namespace {
/// A folder, held so that nothing else takes its place, nor makes it lead elsewhere, while what is in it is read.
struct Still {
  HANDLE h;
  explicit Still(const fs::path& folder) : h(::CreateFileW(folder.c_str(), FILE_LIST_DIRECTORY, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr)) {}
  ~Still() {
    if (h != INVALID_HANDLE_VALUE) ::CloseHandle(h);
  }
  Still(const Still&) = delete;
  Still& operator=(const Still&) = delete;
};
} // namespace

void Session::hand_files(Piece& p) {
  if (!p.boxed || !_kernel->accepts(p.id, zen::msg::Files::zen_name, zen::msg::Files::zen_version)) return;
  const Still held(p.assets_folder);
  const std::string real = real_folder(p.assets_folder);
  if (real.empty()) return;
  if (held.h == INVALID_HANDLE_VALUE) return note(p.name, "its files could not be read now, and it is handed none", true);
  if (!_options.developer && !folder_allowed(p.name, real, p.file)) return note(p.name, "its files are to come from " + real + " now, which nobody allowed: it is handed none. Load it again to be asked", true);
  std::string left_out;
  const zen::msg::Files files = zen::files_of(p.assets_folder, most_handed, &left_out);
  if (!left_out.empty()) note(p.name, "its files are more than the 8 MB a boxed piece is handed; it has to do without " + left_out, true);
  tell(p.id, files); // also when there is none: the last one may have been taken away
}

} // namespace living
