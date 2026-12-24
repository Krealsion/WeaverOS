// The dialog on Linux without a window: what is taken as an answer, and what is not. That a real window does so too is
// tried in kit/checks/asking.py.
#include "sheet.hpp"

#include <zengine/rehearsal.hpp>

#include <string>

using ask::Key;
using ask::Sheet;

namespace {
constexpr int allow = 101, rebuilds = 102, deny = 103;
ask::Question question(std::string content = "What: a piece, with a window of its own\nBuild: 00\n") {
  return {"The living session asks you", "ada asks to run the piece 'counter', which is NATIVE", std::move(content),
          {{allow, "Allow this build\nThis build only: a rebuild asks again", true}, {rebuilds, "Allow its rebuilds until tomorrow\nAny build", true}, {deny, "Deny\nRefused"}},
          "Nothing is decided"};
}
Sheet up(ask::Question q = question(), zen::Vector2 size = {}) {
  Sheet s(std::move(q));
  s.arrange(size.x > 0 ? size : zen::Vector2(Sheet::wide, s.wants(Sheet::wide)));
  s.appeared(0);
  s.shown(1);
  return s;
}
zen::Vector2 middle(const Sheet& s, int id) {
  for (const Sheet::Box& b : s.boxes())
    if (b.id == id) return b.where.center();
  return {-1, -1};
}
void click(Sheet& s, zen::Vector2 at, double now) { s.button(true, at, now), s.button(false, at, now + 0.05); }
} // namespace

ZEN_TEST("no one key allows anything, whichever it is") {
  for (const Key k : {Key::Next, Key::Before, Key::Press, Key::Escape, Key::Down, Key::Up, Key::PageDown, Key::PageUp, Key::Other}) {
    Sheet s = up();
    s.key(k, false, 5);
    ZEN_CHECK(!s.chosen() || *s.chosen() == ask::cancel);
  }
  Sheet s = up();
  ZEN_CHECK_SAME(s.focus(), ask::cancel);
  s.key(Key::Press, false, 5);
  ZEN_CHECK(s.chosen() == ask::cancel); // Enter puts it off, as on Windows
}

ZEN_TEST("what is typed as it comes up is not for it, however long that goes on") {
  Sheet s = up();
  for (double t = 0.1; t < 6; t += 0.3) s.key(t > 3 ? Key::Press : Key::Next, false, t); // a tab and an enter, in an editor
  ZEN_CHECK(!s.chosen() && s.focus() == ask::cancel);
  ZEN_CHECK(!s.hears_keys(6) && s.hears_keys(6.5));
  s.key(Key::Next, false, 7), s.key(Key::Press, false, 7.2);
  ZEN_CHECK(s.chosen() == allow);
  Sheet m = up();
  click(m, middle(m, allow), 0.3); // it came up under the pointer
  ZEN_CHECK(!m.chosen());
  m.button(true, middle(m, allow), 0.7), m.button(false, middle(m, allow), 1.5); // pressed before, let go after
  ZEN_CHECK(!m.chosen());
  click(m, middle(m, allow), 2);
  ZEN_CHECK(m.chosen() == allow);
}

ZEN_TEST("the keyboard comes to it while somebody types, and their next keys are not for it; a click is") {
  Sheet s = up();
  s.focused(10);
  s.key(Key::Next, false, 10.1), s.key(Key::Press, false, 10.2);
  ZEN_CHECK(!s.chosen() && s.focus() == ask::cancel);
  click(s, middle(s, deny), 10.3); // which may be what gave it the keyboard
  ZEN_CHECK(s.chosen() == deny);
}

ZEN_TEST("each button is what it says, by the keyboard and by the mouse") {
  int n = 0;
  for (const int id : {allow, rebuilds, deny, ask::cancel}) {
    Sheet k = up();
    for (int i = 0; i <= n; ++i) k.key(i % 2 ? Key::Down : Key::Next, false, 5);
    ZEN_CHECK_SAME(k.focus(), id);
    k.key(Key::Press, true, 5); // held down: no press of its own
    ZEN_CHECK(!k.chosen());
    k.key(Key::Press, false, 5);
    ZEN_CHECK(k.chosen() == id);
    Sheet m = up();
    click(m, middle(m, id), 5);
    ZEN_CHECK(m.chosen() == id);
    ++n;
  }
  Sheet s = up();
  s.button(true, middle(s, allow), 5), s.button(false, middle(s, deny), 5.1); // pulled off it
  ZEN_CHECK(!s.chosen());
  s.key(Key::Before, false, 6), s.key(Key::Before, false, 6), s.key(Key::Press, false, 6); // from where the mouse left it, round the end
  ZEN_CHECK(s.chosen() == deny);
}

ZEN_TEST("what does not fit is seen before anything is allowed, and the buttons are always there") {
  std::string longer;
  for (int i = 0; i < 80; ++i) longer += "a line of what a path can be made to say\n";
  for (const zen::Vector2 size : {zen::Vector2(Sheet::wide, 480), zen::Vector2(400, 300), zen::Vector2(320, 280)}) {
    Sheet s = up(question(longer + "If allowed, its code runs inside the session's process"), size);
    for (const Sheet::Box& b : s.boxes()) ZEN_CHECK(b.where.y >= 0 && b.where.y + b.where.height <= size.y && b.where.width > 100);
    click(s, middle(s, allow), 5);
    ZEN_CHECK(!s.chosen() && !s.may(allow) && !s.may(rebuilds) && s.may(deny) && s.may(ask::cancel));
    for (int i = 0; i < 100 && !s.seen_whole(); ++i) s.key(Key::PageDown, true, 6), s.shown(6);
    ZEN_CHECK(s.may(allow));
    click(s, middle(s, allow), 7);
    ZEN_CHECK(s.chosen() == allow);
  }
}

ZEN_TEST("words that had room before it was on the screen, and have none there, were not seen") {
  Sheet s(question());
  s.arrange({Sheet::wide, s.wants(Sheet::wide)}); // the room it asks for, while nobody sees it
  s.shown(-1);
  s.appeared(0);
  s.arrange({Sheet::wide, 280}); // and what a desktop gives it that lays windows side by side
  s.shown(1);
  click(s, middle(s, allow), 5);
  ZEN_CHECK(!s.chosen() && !s.may(allow) && s.may(deny));
  s.arrange({Sheet::wide, s.wants(Sheet::wide)});
  ZEN_CHECK(!s.may(allow)); // not drawn yet
  s.shown(6);
  click(s, middle(s, allow), 7);
  ZEN_CHECK(s.chosen() == allow);
}

ZEN_TEST("a warning takes its room from the words, and moves no button out of the window") {
  Sheet s = up(question(), {Sheet::wide, 480});
  s.remark("A program pressed that, and neither a keyboard nor a mouse of this machine: it was not taken.");
  for (const Sheet::Box& b : s.boxes()) ZEN_CHECK(b.where.y + b.where.height <= 480);
  zen::Graphics g({Sheet::wide, 480}, nullptr);
  s.draw(g, 1);
  std::string all;
  for (const zen::Mark& m : zen::read_ink(g.take_ink())) all += m.text + " ";
  for (const char* words : {"The living session asks you", "NATIVE", "Allow this build", "a rebuild asks again", "Deny", "Cancel", "A program pressed that"}) ZEN_CHECK(all.find(words) != std::string::npos);
}

ZEN_TEST("one that comes up again hears nothing at first, and has forgotten what was pressed in it") {
  Sheet s = up();
  s.button(true, middle(s, allow), 5);
  ZEN_CHECK_SAME(s.focus(), allow);
  s.appeared(6); // something else was in front of it
  s.button(false, middle(s, allow), 6.1), s.key(Key::Press, false, 6.2);
  ZEN_CHECK(!s.chosen() && s.focus() == ask::cancel);
  s.key(Key::Next, false, 8), s.key(Key::Press, false, 8.1);
  ZEN_CHECK(s.chosen() == allow);
}

ZEN_TEST("a warning says what its own Cancel is, and allows nothing before it was read") {
  ask::Question q = question("What it means.\n" + std::string(3000, 'w'));
  q.loud = true, q.cancel = "Back to the question";
  Sheet s = up(q, {Sheet::wide, 480});
  ZEN_CHECK_SAME(s.boxes().back().big, std::string("Back to the question"));
  s.shown(1), click(s, middle(s, allow), 5);
  ZEN_CHECK(!s.chosen() && !s.seen_whole());
}
