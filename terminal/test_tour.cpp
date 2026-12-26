// The house tour as it is read, when a step of it is done, where the game stands meanwhile, and what is kept of it.

#include "tour.hpp"

#include <zengine/rehearsal.hpp>

#include <chrono>
#include <fstream>

using namespace terminal;
using zen::Rectangle;
namespace fs = std::filesystem;

namespace {
struct File {
  fs::path at = fs::temp_directory_path() / ("tour-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".json");
  explicit File(const std::string& text) { std::ofstream(at, std::ios::binary) << text; }
  ~File() { std::error_code none; fs::remove(at, none); }
};
} // namespace

ZEN_TEST("the tour that comes with WeaverOS is whole: each step says what to do, and in the end it says where one goes on") {
  const Tour t = Tour::read(fs::path(TOUR_FILE));
  ZEN_CHECK_SAME(t.wrong, "");
  ZEN_CHECK(!t.title.empty() && !t.says.empty() && !t.game.empty() && !t.absent.empty() && !t.closed.empty() && !t.no_net.empty());
  for (const TourRoom& r : t.rooms) {
    ZEN_CHECK(!r.id.empty() && !r.title.empty() && (&r == &t.rooms.back() ? r.steps.empty() && !r.rows.empty() : !r.steps.empty()));
    if (!r.steps.empty()) ZEN_CHECK(!r.steps.back().so.empty()); // what it was is said as one leaves it
    // It is read at a glance, beside a game: two rows of a small screen at most.
    for (const TourStep& s : r.steps) ZEN_CHECK(!s.say.empty() && s.say.size() <= 170 && s.so.size() <= 130);
  }
  ZEN_CHECK(t.room("1") == 0 && t.room("restart") >= 0 && t.room("Restart") == t.room("restart") && t.room("99") == -1 && t.room("0") == -1 && t.room("1.5") == -1 && t.room("cellar") == -1);
}

ZEN_TEST("a file that cannot be read is no tour, and one with a step that nothing ends is said to be so") {
  ZEN_CHECK(!Tour::read(fs::path("nowhere") / "tour.json").wrong.empty());
  const File f(R"({"rooms": [{"id": "a", "title": "A", "steps": [{"say": "Do."}]}]})");
  const Tour t = Tour::read(f.at);
  ZEN_CHECK(t.rooms.empty() && t.wrong.contains("room a"));
}

ZEN_TEST("a step is done by what is so, and not by what was so before it") {
  using Done = TourStep::Done;
  TourSees then{.open = true, .ups = 3, .session = 7, .stands = "a", .looks = "dark", .live = {{"kind", "0"}, {"money", "150"}}}, now = then;
  const auto step = [](Done d) { TourStep s; return s.done = d, s; };
  for (const Done d : {Done::Away, Done::Anew, Done::Moved, Done::Looks}) ZEN_CHECK(!step(d).is_done(then, now));
  now.ups = 4, now.session = 8, now.stands = "b", now.looks = "ember";
  for (const Done d : {Done::Away, Done::Anew, Done::Moved, Done::Looks}) ZEN_CHECK(step(d).is_done(then, now));
  now.session = 0; // it is on its way: nothing is there yet
  ZEN_CHECK(!step(Done::Anew).is_done(then, now));
  now.session = 8, now.open = false; // and the game not either
  ZEN_CHECK(!step(Done::Anew).is_done(then, now) && !step(Done::Away).is_done(then, now) && !step(Done::Open).is_done(then, now));
  now.open = true;
  TourStep rich, kind, runs;
  rich.done = kind.done = runs.done = Done::Live, rich.live = "money", rich.least = 5000, kind.live = "kind", kind.other = true, runs.live = "wave_running", runs.is = "yes";
  ZEN_CHECK(!rich.is_done(then, now) && !kind.is_done(then, now) && !runs.is_done(then, now));
  now.live = {{"kind", "4"}, {"money", "10004"}, {"wave_running", "yes"}};
  ZEN_CHECK(rich.is_done(then, now) && kind.is_done(then, now) && runs.is_done(then, now));
  now.live["money"] = "a lot";
  ZEN_CHECK(!rich.is_done(then, now));
  then.live.erase("kind"); // nobody knows what it was
  ZEN_CHECK(!kind.is_done(then, now));
}

ZEN_TEST("what is kept of it comes back as it was") {
  TourKept k{.on = true, .room = "restart", .step = 1, .done = true, .said = "So it is.", .then = {.open = true, .ups = 2, .session = 4711, .stands = "split\n  you\n", .looks = "#101010", .live = {{"towers/0/kind", "0"}}}, .stood = "you\n", .game = {-10, 20, 1246, 719}, .before = {true, true, false, "you\n  \"q\"", "slate", "you\n", "ember"}};
  const File f(k.to_text());
  const TourKept is = TourKept::read(f.at);
  ZEN_CHECK_SAME(is.to_text(), k.to_text());
  ZEN_CHECK(is.on && is.room == "restart" && is.then.session == 4711 && is.then.stands == "split\n  you\n" && is.game.width == 1246 && is.game.x == -10 && is.before.is && is.before.had && !is.before.full && is.before.theme == "slate");
  ZEN_CHECK(!TourKept::read(fs::path("nowhere")).on && !TourKept::read(fs::path("nowhere")).before.is);
}

ZEN_TEST("the game stands clear of the line and of the place beside it, and is never larger than it was") {
  const Rectangle room{14, 40, 1892, 900}, line{533, 860, 899, 80}, live{988, 458, 444, 482};
  const zen::Vector2 game(1246, 719);
  const auto covers = [](const Rectangle& a, const Rectangle& b) { return a.x < b.right() && a.right() > b.x && a.y < b.bottom() && a.bottom() > b.y; };
  const Rectangle free = clear_of(room, {line}, game);
  ZEN_CHECK(free.width == 1246 && free.height == 719 && !covers(free, line));
  const Rectangle beside = clear_of(room, {line, live}, game);
  ZEN_CHECK(!covers(beside, line) && !covers(beside, live) && beside.width > 900 && beside.width <= 974 && std::abs(beside.width / beside.height - 1246.0 / 719) < 0.01);
  // A laptop's screen at 150 %: the game would have all of it.
  const Rectangle small_room{21, 60, 1878, 780}, small_line{390, 740, 1100, 100};
  const Rectangle there = clear_of(small_room, {small_line}, {1869, 1020});
  ZEN_CHECK(!covers(there, small_line) && there.height > 600 && there.x >= small_room.x && there.bottom() <= small_line.y);
  // Where all of it is taken it is there all the same.
  ZEN_CHECK(clear_of({0, 0, 500, 300}, {{0, 0, 500, 300}}, game).width > 300);
}

ZEN_TEST("a sentence has its lines and keys in it, and a stop stays with the word before it") {
  using Is = TourWord::Is;
  const auto w = in_words("Type `get field`, then *Ctrl+Alt+W*. Go");
  ZEN_CHECK(w.size() == 7);
  ZEN_CHECK((w[0] == TourWord{Is::Plain, "Type", false}) && (w[1] == TourWord{Is::Line, "get field", false}) && (w[2] == TourWord{Is::Plain, ",", true}) && (w[4] == TourWord{Is::Key, "Ctrl+Alt+W", false}) && (w[5] == TourWord{Is::Plain, ".", true}) && (w[6] == TourWord{Is::Plain, "Go", false}));
  ZEN_CHECK(in_words("").empty() && in_words("5 * 3")[1].text == "*");
}
