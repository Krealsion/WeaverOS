// A line's Ctrl+Z, by itself (undo.hpp).
#include "undo.hpp"

#include <zengine/rehearsal.hpp>

using terminal::Undo;

namespace {
/// A line as the terminal's own does it, with no window.
struct Line {
  Undo undo;
  Undo::State is;
  void type(std::string_view words) {
    undo.before(is, words.size() > 1 ? Undo::By::Whole : Undo::By::Typing, words);
    const auto [from, to] = std::minmax(is.caret, is.anchor);
    is.text.replace(from, to - from, words);
    undo.after(is.caret = is.anchor = from + words.size());
  }
  void letters(std::string_view all) {
    for (std::size_t i = 0; i < all.size(); ++i) type(all.substr(i, 1));
  }
  void erase() {
    undo.before(is, Undo::By::Erasing);
    is.text.erase(is.caret - 1, 1), undo.after(is.anchor = --is.caret);
  }
  void set(std::string words) { undo.before(is, Undo::By::Whole), is.text = std::move(words), undo.after(is.caret = is.anchor = is.text.size()); }
  std::string back() { return undo.go(false, is) ? is.text : "(no more)"; }
  std::string forth() { return undo.go(true, is) ? is.text : "(no more)"; }
};
} // namespace

ZEN_TEST("a paragraph that one letter was typed over is there again") {
  Line l;
  l.letters("a good paragraph");
  l.is.anchor = 0; // Ctrl+A
  l.letters("sd");
  ZEN_CHECK_SAME(l.is.text, std::string("sd"));
  ZEN_CHECK_SAME(l.back(), std::string("a good paragraph"));
  ZEN_CHECK(l.is.anchor == 0 && l.is.caret == 16); // chosen as it was
  ZEN_CHECK_SAME(l.forth(), std::string("sd"));
}
ZEN_TEST("what is typed goes back word by word, and what is erased in one go") {
  Line l;
  l.letters("one two  three");
  ZEN_CHECK_SAME(l.back(), std::string("one two  "));
  ZEN_CHECK_SAME(l.back(), std::string("one "));
  ZEN_CHECK_SAME(l.back(), std::string());
  ZEN_CHECK_SAME(l.back(), std::string("(no more)"));
  l.forth(), l.forth(), l.forth();
  ZEN_CHECK_SAME(l.is.text, std::string("one two  three"));
  for (int i = 0; i < 5; ++i) l.erase();
  ZEN_CHECK_SAME(l.back(), std::string("one two  three"));
  l.letters("!");
  ZEN_CHECK_SAME(l.forth(), std::string("(no more)")); // something else was written since
}
ZEN_TEST("an older line that came in its place, and a line that was entered, are changes too") {
  Line l;
  l.letters("half written");
  l.set("status");
  l.letters("x");
  l.set("");
  ZEN_CHECK_SAME(l.back(), std::string("statusx"));
  ZEN_CHECK_SAME(l.back(), std::string("status"));
  ZEN_CHECK_SAME(l.back(), std::string("half written"));
}
ZEN_TEST("a caret that was moved begins anew, and what was pasted goes by itself") {
  Line l;
  l.letters("ab");
  l.is.caret = l.is.anchor = 0;
  l.letters("cd");
  l.type("pasted words");
  ZEN_CHECK_SAME(l.back(), std::string("cdab"));
  ZEN_CHECK_SAME(l.back(), std::string("ab"));
  ZEN_CHECK_SAME(l.back(), std::string());
}
ZEN_TEST("nothing comes back once it is forgotten, and it does not grow without end") {
  Line l;
  l.letters("take it");
  l.undo.forget();
  ZEN_CHECK_SAME(l.back(), std::string("(no more)"));
  for (int i = 0; i < 3000; ++i) l.set(std::string(std::size_t(i % 7), 'x') + std::to_string(i));
  int steps = 0;
  while (l.back() != "(no more)") ++steps;
  ZEN_CHECK_SAME(steps, 1000);
}
