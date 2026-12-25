// A program in its pane: what is typed, pasted and chosen with the mouse, with a real program: the
// system's own shell, by its own words.

#include "editor.hpp"
#include "keys.hpp"
#include "pane.hpp"

#include <zengine/rehearsal.hpp>

#include <algorithm>
#include <thread>

using namespace terminal;
using namespace zen;
using Kind = Event::Kind;

namespace {
#if defined(_WIN32)
constexpr const char *place = "C:\\", *shell = "cmd /d /q /k prompt $G", *says = "cmd /d /c \"echo said and done & exit 7\"", *no_program = "C:\\Windows";
#else
constexpr const char *place = "/", *shell = "env PS1='>' sh -i", *says = "sh -c 'echo said and done; exit 7'", *no_program = "/usr";
#endif
struct Tried {
  Pane pane;
  Input input;
  explicit Tried(const std::string& command) : pane(command, find_program(command, place).line, place, {}) { pane.place({10, 20, 720, 400}, 16); }
  void does(std::vector<Event> events) { input.step(1.0 / 60, events), pane.hears(input), pane.update(1.0 / 60); }
  bool until(const std::string& words, int tries = 600) {
    for (int i = 0; i < tries && pane.said().find(words) == std::string::npos; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10)), does({});
    return pane.said().find(words) != std::string::npos;
  }
  void key(Key k) { does({{Kind::KeyDown, std::int64_t(k), {}, {}}}), does({{Kind::KeyUp, std::int64_t(k), {}, {}}}); }
};
} // namespace

ZEN_TEST("a program hears what is typed and pasted, and what is chosen is copied") {
  Tried t(shell);
  ZEN_CHECK(t.until(">"));
  t.does({{Kind::Typed, 0, {}, "echo one caf\xc3\xa9"}});
  t.key(Key::Enter);
  ZEN_CHECK(t.until("one caf\xc3\xa9\n"));
  const std::vector<Event> held{{Kind::KeyDown, std::int64_t(Key::LeftCtrl), {}, {}}, {Kind::KeyDown, std::int64_t(Key::LeftShift), {}, {}}};
  if (as_on_linux) t.does(held); // where Ctrl+V alone is the program's
  t.does({{Kind::KeyDown, std::int64_t(Key::V), {}, {}}, {Kind::Pasted, 0, {}, "echo pas\x1b[2Jted\r\n"}});
  t.does({{Kind::KeyUp, std::int64_t(Key::V), {}, {}}, {Kind::KeyUp, std::int64_t(Key::LeftCtrl), {}, {}}, {Kind::KeyUp, std::int64_t(Key::LeftShift), {}, {}}});
  ZEN_CHECK(t.until("pas[2Jted\n")); // what was pasted is words, its Escape is none
  // The row that says "one café", from its first letter to its last, with the mouse.
  int row = -1;
  for (int y = 0; y < t.pane.screen().rows(); ++y)
    if (Screen::words(t.pane.screen().row(y)) == "one caf\xc3\xa9") row = y;
  ZEN_CHECK(row >= 0);
  const double wide = Font::on_machine("monospace")->advance(U'0', 16), tall = std::ceil(Font::on_machine("monospace")->line_height(16));
  const auto at = [&](int x) { return Vector2{10 + (x + 0.5) * wide, 20 + (row + 0.5) * tall}; };
  t.does({{Kind::MouseMove, 0, at(0), {}}, {Kind::MouseDown, 0, at(0), {}}});
  t.does({{Kind::MouseMove, 0, at(7), {}}});
  t.does({{Kind::MouseUp, 0, at(7), {}}});
  ZEN_CHECK_SAME(t.pane.picked(), as_on_linux ? "one caf\xc3\xa9" : "");
  t.does(held);
  t.does({{Kind::KeyDown, std::int64_t(Key::C), {}, {}}});
  ZEN_CHECK_SAME(t.pane.copied(), std::string("one caf\xc3\xa9"));
  ZEN_CHECK(!t.pane.ended()); // and the program was not told of a Ctrl+C
}

ZEN_TEST("what comes in one step is taken in its order, and each key with what was held then") {
  const auto say = [](std::vector<Event> all, std::vector<Event> before = {}) {
    Input input;
    input.step(1.0 / 60, before), input.step(1.0 / 60, all);
    std::string out;
    for (const Stroke& s : strokes_of(input))
      out += (s.ctrl ? "C-" : "") + std::string(s.alt ? "M-" : "") + (s.shift ? "S-" : "") + (s.key == Key::None ? "'" + s.typed + s.pasted + "'" : name_of(s.key)) + (s.again ? "+" : "") + " ";
    return out;
  };
  const auto down = [](Key k) { return Event{Kind::KeyDown, std::int64_t(k), {}, {}}; };
  const auto up = [](Key k) { return Event{Kind::KeyUp, std::int64_t(k), {}, {}}; };
  const auto typed = [](const char* w) { return Event{Kind::Typed, 0, {}, w}; };
  ZEN_CHECK_SAME(say({typed("ls"), down(Key::Enter), up(Key::Enter), typed("cd"), down(Key::Enter)}), std::string("'ls' Enter 'cd' Enter "));
  ZEN_CHECK_SAME(say({down(Key::LeftCtrl), down(Key::C), up(Key::C), up(Key::LeftCtrl), down(Key::Up)}), std::string("C-Left Ctrl C-C Up "));
  ZEN_CHECK_SAME(say({down(Key::Tab), up(Key::LeftCtrl), down(Key::Up), down(Key::LeftShift)}, {down(Key::LeftCtrl)}), std::string("C-Tab Up S-Left Shift "));
}

ZEN_TEST("a program that ends says how, and one that is not there says so") {
  Tried t(says);
  for (int i = 0; i < 500 && !t.pane.ended(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10)), t.does({});
  ZEN_CHECK(t.pane.ended() && *t.pane.ended() == 7 && t.pane.said() == "said and done" && !t.pane.was_used());
  const Found none = find_program("no-such-program-anywhere -x", place);
  ZEN_CHECK(none.line.empty() && none.wrong.find("no-such-program-anywhere") != std::string::npos);
  ZEN_CHECK(find_program(no_program, place).line.empty() && find_program("", place).line.empty());
  ZEN_CHECK_SAME(Pane("wsl -e htop -d 5", {}, place, {}).name() + " " + Pane("python C:\\a\\tool.py x", {}, place, {}).name(), std::string("htop tool.py"));
}

ZEN_TEST("a list that is too wide goes on under its own column, and no word of it is lost") {
  const std::string all = "status        what runs, how it is, and who is here\n  may say: whatever the desk hears\nshort";
  const auto rows = hung(all, 30);
  std::string back;
  for (const Hung& r : rows) {
    ZEN_CHECK(r.to - r.from + r.in <= 30);
    back += all.substr(r.from, r.to - r.from);
  }
  ZEN_CHECK_SAME(back, "status        what runs, how it is, and who is here  may say: whatever the desk hearsshort");
  ZEN_CHECK(rows[0].in == 0 && rows[1].in == 14); // under "what"
  ZEN_CHECK(std::ranges::any_of(rows, [&](const Hung& r) { return r.in == 4 && all.substr(r.from, r.to - r.from) == "hears"; }));
  ZEN_CHECK(rows.back().in == 0);
  // One whose second column begins too far to the right has the room itself.
  ZEN_CHECK(hung("load <name> <path> [--watch]  open it from a file", 32)[1].in == 0);
}
