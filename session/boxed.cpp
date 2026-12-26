#include "session.hpp"

// What the session does for a boxed piece. The box ends what the piece does itself; what it asks for is done out here,
// by code that may do anything. So what it asks for is held to what a window needs: its own folder's files, a
// picture that others can wait for, and so much room and no more. A native piece is held to none of it, as it could do
// all of that itself.

#include "small.hpp"

#include <handed.hpp>
#include <zengine/graphics.hpp>

namespace living {

namespace {
constexpr std::uintmax_t most_of_a_module = 16 * 1024 * 1024; // the engine and a game are 1 MB

constexpr int most_asked = 300;                              // between two steps: pictures, sounds, saves, words
// It is given all its files and saves as it begins, and holds each several times while it reads them, in the 64 MB
// that are its own.
constexpr std::uintmax_t most_kept = 4 * 1024 * 1024;
constexpr std::size_t most_handed = 8 * 1024 * 1024;
// A turn's steps or a picture may take 25 ms of the processor's time, and a fifth of all the time beyond that. A game that
// is heavy and means well stays within it at thirty steps a second; one that leaves the others nothing is stopped within a
// quarter of a minute. What the clock says counts only far above that: on a PC that is busy with other things each step
// takes many times as long, by no fault of the game's. But what waits for a graphics card, say, works little and holds up all.
constexpr double free_ms = 25, most_late = 5000, most_waited = 20'000;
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
  p.said = 0, p.late = p.waited = 0, p.faults = 0;
}

std::vector<zen::Mark> Session::mark_of(const Piece& p) const {
  // Its title says that it is boxed (Windows::on). On Wayland some desktops leave the title to the program, and a
  // window without one could pass for something else. So there it stands over the picture, where the piece draws nothing.
  const char* driver = SDL_GetCurrentVideoDriver();
  if (!p.boxed || !p.screen->wished() || !driver || std::string_view(driver) != "wayland") return {};
  zen::Graphics g(p.screen->size() / p.screen->density(), p.assets.get());
  const std::string words = "BOXED  " + p.name; // cut at its end, where the window is narrower
  const zen::Vector2 size = zen::Font::basic()->measure(words, 12);
  g.fill_rectangle({0, 0, size.x + 14, size.y + 4}, zen::Color(20, 22, 28, 235));
  g.draw_text(words, {7, 2}, 12, zen::Color(255, 214, 102));
  return zen::read_ink(g.take_ink());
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

void Session::steps_boxed(loom::WeaveId id, int times) {
  drain(); // what waited until now is not its doing
  const Worked work;
  // Each by itself: the box counts what a piece may do over one message. One that has fallen behind catches up while the turn
  // lasts, and goes on slower then: the others wait for no more than that, and it is not blamed for what others did.
  for (int done = 0; done < times && (done == 0 || work.by_clock() * (done + 1) / done <= free_ms); ++done) {
    if (Piece* p = piece_of(id)) step(*p, 1);
    drain();
  }
  if (Piece* p = piece_of(id)) held_up(*p, work, 500);
}

void Session::held_up(Piece& p, const Worked& by, double most_by_clock) {
  if (p.stopped) return;
  const double did = by.ms(), took = by.by_clock();
  if (took > 0) p.share += (std::min(1.0, did / took) - p.share) / 10;
  p.late += std::max(0.0, did - free_ms);                    // and Session::run takes a fifth off both: of the time, and of what the processor has for it
  p.waited += std::max(0.0, std::min(took, 4000.0) - most_by_clock); // in one turn no more than that: the PC may have been asleep
  if (p.late > most_late || p.waited > most_waited)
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
  _asking_owner = owner, _asking_library = library, _undecided.reset(), _unasked.reset(), _asking_folder.clear(), _asking_role.clear();
  if (folder.empty() || !is_boxed(copy)) return; // a native one reads what it likes
  _asking_folder = real_folder(folder);
}

std::string Session::folder_for(Piece& p) {
  const std::string real = real_folder(p.assets_folder);
  if (real.empty() || _options.developer || folder_allowed(p.name, real, p.file)) return real;
  complain(p, "its files are to come from " + real + " now, which nobody allowed: it is handed none. Load it again to be asked");
  return {};
}

void Session::hand_files(Piece& p) {
  if (!p.boxed || !_kernel->accepts(p.id, zen::msg::Files::zen_name, zen::msg::Files::zen_version)) return;
  std::string left_out;
  zen::msg::Files files; // told also when there is none: the last one may have been taken away
  if (const std::string real = folder_for(p); !real.empty()) files = zen::files_of(path_of(real), most_handed, &left_out);
  if (!left_out.empty()) note(p.name, "its files are more than the 8 MB a boxed piece is handed; it has to do without " + left_out, true);
  tell(p.id, files);
}

} // namespace living
