// The list of actions, and the keys that a person gives them.
#include "actions.hpp"

#include <zengine/rehearsal.hpp>

#include <set>

using namespace terminal;
using zen::Key;

namespace {
Stroke stroke(Key k, bool ctrl = false, bool shift = false, bool alt = false, bool again = false) { return {.key = k, .again = again, .shift = shift, .ctrl = ctrl, .alt = alt, .typed = {}, .pasted = {}}; }
} // namespace

ZEN_TEST("each action has a name of its own, a sentence, and keys that are some") {
  std::set<std::string> ids;
  for (const Action& a : actions()) {
    ZEN_CHECK(ids.insert(a.id).second);
    ZEN_CHECK(*a.name && *a.says);
    const char* wants = a.where == Action::Where::Thing ? " has none" : " has one"; // those are in a menu
    ZEN_CHECK_SAME(std::string(a.id) + (Keys().chords(a.id).empty() ? " has none" : " has one"), a.id + std::string(wants));
  }
}

ZEN_TEST("no two do something else by one key in one place") {
  const Keys keys;
  for (const Action& a : actions())
    for (const Action& b : actions())
      if (&a < &b && (a.where == b.where || a.where == Action::Where::Anywhere || b.where == Action::Where::Anywhere || (a.where == Action::Where::You && b.where == Action::Where::Line)))
        for (const Chord& c : keys.chords(a.id))
          for (const Chord& d : keys.chords(b.id)) ZEN_CHECK_SAME(c == d ? std::string(a.id) + " and " + b.id : "", "");
}

ZEN_TEST("a key that writes says nothing yet: its letter comes right behind it") {
  for (const int k : {int(Key::A), int(Key::Z), int(Key::Num1), int(Key::Num0), int(Key::Space), int(Key::Slash), int(Key::Pad1), int(Key::PadPlus), 100}) ZEN_CHECK(will_write(stroke(Key(k))) && !will_write(stroke(Key(k), true)));
  for (const Key k : {Key::None, Key::Enter, Key::PadEnter, Key::Escape, Key::Backspace, Key::Tab, Key::CapsLock, Key::Up, Key::Home, Key::LeftShift, Key::LeftCtrl, Key(int(Key::F1) + 3)}) ZEN_CHECK(!will_write(stroke(k)));
  Stroke said = stroke(Key::None);
  said.typed = "a";
  ZEN_CHECK(!will_write(said));
}

ZEN_TEST("a key counts with just what is held, and once") {
  const Keys keys;
  ZEN_CHECK(keys.pressed("desk", {stroke(Key::D, true, true)}));
  ZEN_CHECK(!keys.pressed("desk", {stroke(Key::D, true)}));
  ZEN_CHECK(!keys.pressed("desk", {stroke(Key::D, true, true, true)}));
  ZEN_CHECK(!keys.pressed("desk", {stroke(Key::D, true, true, false, true)}));
  ZEN_CHECK_SAME(keys.of("desk"), "Ctrl+Shift+D");
}

ZEN_TEST("in a program's tab a key without Ctrl or Alt is the program's, and with Ctrl+Shift it is the terminal's") {
  const Keys keys;
  const Key f11 = Key(f11_as);
  ZEN_CHECK(keys.pressed("full", {stroke(f11)}) && !keys.pressed("full", {stroke(f11)}, true) && keys.pressed("full", {stroke(f11, true, true)}, true));
  ZEN_CHECK(!keys.pressed("next-screen", {stroke(f11, true, true)}, true));
  ZEN_CHECK_SAME(keys.of("full") + " " + keys.of("full", true) + " " + keys.of("desk", true), "F11 Ctrl+Shift+F11 Ctrl+Shift+D");
}

ZEN_TEST("the person's file gives an action another key, two or none, and what is wrong in it is said by its row") {
  const Keys keys = Keys::from("# mine\r\ndesk = Ctrl+Shift+Q, F9\r\nwhole-row = none\n\nfly = F5\ncopy = Ctrl+Moon\nlarger\nenter = F3\nsmaller = Ctrl+Tab\n");
  ZEN_CHECK(keys.pressed("desk", {stroke(Key::Q, true, true)}) && keys.pressed("desk", {stroke(Key(int(Key::F1) + 8))}) && !keys.pressed("desk", {stroke(Key::D, true, true)}));
  ZEN_CHECK_SAME(keys.of("desk"), "Ctrl+Shift+Q");
  ZEN_CHECK(keys.of("whole-row").empty() && !keys.pressed("whole-row", {stroke(Key::E, true)}));
  ZEN_CHECK(keys.pressed("copy", {stroke(Key::C, true)}) && keys.pressed("smaller", {stroke(Key::Minus, true)}));
  ZEN_CHECK_SAME(std::int64_t(keys.troubles().size()), 5);
  for (const auto& [i, says] : {std::pair{0, "row 5"}, {1, "is no key"}, {2, "row 7"}, {3, "stays"}, {4, "`next-tab` already"}}) ZEN_CHECK(keys.troubles()[std::size_t(i)].find(says) != std::string::npos);
}

ZEN_TEST("the file as it is made changes nothing, and names every action that has a key to give") {
  const Keys made = Keys::from(Keys::made());
  ZEN_CHECK(made.troubles().empty());
  std::string bare = Keys::made();
  for (std::size_t at = 0; (at = bare.find("\n#", at)) != std::string::npos; ++at)
    if (bare[at + 2] != ' ') bare.erase(at + 1, 1);
  const Keys all = Keys::from(bare);
  ZEN_CHECK_SAME(all.troubles().empty() ? std::string{} : all.troubles().front(), "");
  for (const Action& a : actions()) ZEN_CHECK_SAME(all.of(a.id), Keys().of(a.id));
}

ZEN_TEST("a person's own line stands on a key with Ctrl, and on none that everybody knows") {
  const Keys keys;
  ZEN_CHECK_SAME(keys.for_line("ctrl + shift+l").name, std::string("Ctrl+Shift+L"));
  ZEN_CHECK_SAME(keys.for_line("Ctrl+0").now, std::string("at the line that key is `Usual size` until then"));
  for (const char* no : {"F5", "Alt+L", "L", "Ctrl+Z", "Ctrl+C", "Ctrl+", "Strg+L", "Ctrl+Alt+L"}) ZEN_CHECK(!keys.for_line(no).wrong.empty() && keys.for_line(no).name.empty());
}
