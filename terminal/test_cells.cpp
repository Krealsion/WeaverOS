// The screen of cells: what programs write to it stands where they mean it to, and nothing they can
// write, whole or broken, takes it apart.

#include "cells.hpp"

#include <zengine/rehearsal.hpp>

#include <random>

using namespace terminal;

namespace {
std::string shown(Screen& s, std::string_view bytes) {
  s.write(bytes);
  std::string out;
  for (int y = 0; y < s.rows(); ++y) out += (y ? "|" : "") + Screen::words(s.row(y));
  while (out.ends_with('|')) out.pop_back();
  return out;
}
std::string at(const Screen& s) { return std::format("{},{}", s.cursor().x, s.cursor().y); }
/// What has to hold of any screen, whatever was written to it.
bool whole(const Screen& s) {
  if (s.cursor().x < 0 || s.cursor().x >= s.columns() || s.cursor().y < 0 || s.cursor().y >= s.rows()) return false;
  for (int y = 0; y < s.rows(); ++y) {
    const CellRow& r = s.row(y);
    if (int(r.size()) != s.columns()) return false;
    for (std::size_t x = 0; x < r.size(); ++x) {
      if (r[x].wide == 1 && (x + 1 == r.size() || r[x + 1].wide != 2)) return false;
      if (r[x].wide == 2 && (x == 0 || r[x - 1].wide != 1)) return false;
      if (r[x].letter.size() > 40) return false;
    }
  }
  return s.past().size() <= Screen::kPast;
}
} // namespace

ZEN_TEST("letters, lines and the edge of the screen") {
  Screen s(10, 4);
  ZEN_CHECK_SAME(shown(s, "one\r\ntwo\ttab\r\n0123456789ab"), "two     ta|b|0123456789|ab"); // five rows of it, and four to stand in
  // One that has filled the last cell waits there: a new line then is one line, and not two.
  Screen t(5, 4);
  ZEN_CHECK_SAME(shown(t, "12345\r\nx"), "12345|x");
  Screen u(5, 3);
  ZEN_CHECK_SAME(shown(u, "a\r\nb\r\nc\r\nd"), "b|c|d");
  ZEN_CHECK_SAME(u.past().size(), std::size_t(1));
  ZEN_CHECK_SAME(Screen::words(u.past()[0]), std::string("a"));
  ZEN_CHECK_SAME(shown(u, "\rD\b\bE"), "b|c|E");
}

ZEN_TEST("letters of other scripts, wide ones and marks set on top") {
  Screen s(8, 3);
  ZEN_CHECK_SAME(shown(s, "caf\xc3\xa9 \xe6\x97\xa5\xe6\x9c\xac"), "caf\xc3\xa9 \xe6\x97\xa5|\xe6\x9c\xac"); // the second takes two, and one is left
  ZEN_CHECK_SAME(at(s), "2,1");
  ZEN_CHECK_SAME(shown(s, "\x1b[1;7HX"), "caf\xc3\xa9  X|\xe6\x9c\xac"); // half of a wide one written over: none of it is left
  ZEN_CHECK_SAME(shown(s, "\x1b[2J\x1b[He\xcc\x81z"), "e\xcc\x81z");
  ZEN_CHECK_SAME(at(s), "2,0");
  ZEN_CHECK_SAME(shown(s, "\x1b[2J\x1b[H\xf0\x9f\x98\x80!"), "\xf0\x9f\x98\x80!");
  ZEN_CHECK(s.row(0)[0].wide == 1 && s.row(0)[1].wide == 2);
  for (const char* broken : {"\xe6\x97", "\xff", "\xc0\x80", "\xed\xa0\x80", "\xf4\x90\x80\x80"}) { // never made up into something else
    Screen t(8, 1);
    t.write(broken), t.write("ok");
    ZEN_CHECK(Screen::words(t.row(0)).ends_with("ok") && Screen::words(t.row(0)).starts_with("\xef\xbf\xbd"));
  }
}

ZEN_TEST("moving about, erasing, and lines and letters put in and taken out") {
  Screen s(6, 4);
  s.write("abcdef\r\nghijkl\r\nmnopqr\r\nstuvwx");
  ZEN_CHECK_SAME(shown(s, "\x1b[2;3H\x1b[K"), "abcdef|gh|mnopqr|stuvwx");
  ZEN_CHECK_SAME(shown(s, "\x1b[3;3H\x1b[1K"), "abcdef|gh|   pqr|stuvwx");
  ZEN_CHECK_SAME(shown(s, "\x1b[1;2H\x1b[2P"), "adef|gh|   pqr|stuvwx");
  ZEN_CHECK_SAME(shown(s, "\x1b[1;2H\x1b[2@"), "a  def|gh|   pqr|stuvwx");
  ZEN_CHECK_SAME(shown(s, "\x1b[2;1H\x1b[L"), "a  def||gh|   pqr");
  ZEN_CHECK_SAME(shown(s, "\x1b[2;1H\x1b[2M"), "a  def|   pqr");
  ZEN_CHECK_SAME(s.past().size(), std::size_t(0)); // what is taken out in the middle went off no top
  ZEN_CHECK_SAME(shown(s, "\x1b[H\x1b[J" "1\r\n2\r\n3\r\n4\x1b[2;3r\x1b[3;1H\nx"), "1|3|x|4"); // only two of the lines scroll
  ZEN_CHECK_SAME(shown(s, "\x1b[r\x1b[2;2H\x1b[3X"), "1|3|x|4");
  ZEN_CHECK_SAME(shown(s, "\x1b[99;99H!"), "1|3|x|4    !");
  ZEN_CHECK_SAME(shown(s, "\x1b[H\x1b[99Z\x1b[4h_\x1b[4l"), "_1|3|x|4    !");
}

ZEN_TEST("colours and the ways of letters") {
  Screen s(20, 2);
  s.write("\x1b[1;31mR\x1b[0;4;38;5;208mO\x1b[38;2;1;2;3;48:2::4:5:6mM\x1b[7;22;24mS\x1b[mN\x1b[97;104mB");
  const auto look = [&](std::size_t x) { return s.row(0)[x].style; };
  ZEN_CHECK(look(0).bold && look(0).ink == (Paint{Paint::Kind::Number, 1}));
  ZEN_CHECK(!look(1).bold && look(1).underlined && look(1).ink == (Paint{Paint::Kind::Number, 208}));
  ZEN_CHECK(look(2).ink == (Paint{Paint::Kind::Mixed, 1, 2, 3}) && look(2).paper == (Paint{Paint::Kind::Mixed, 4, 5, 6}));
  ZEN_CHECK(look(3).swapped && !look(3).underlined);
  ZEN_CHECK(look(4) == Style{});
  ZEN_CHECK(look(5).ink == (Paint{Paint::Kind::Number, 15}) && look(5).paper == (Paint{Paint::Kind::Number, 12}));
  s.write("\x1b[2;1H\x1b[44m\x1b[K"); // erased in the paper of now
  ZEN_CHECK(s.row(1)[19].style.paper == (Paint{Paint::Kind::Number, 4}) && s.row(1)[19].letter.empty());
}

ZEN_TEST("the other screen is left as it was found, and keeps no past") {
  Screen s(8, 2);
  s.write("before\x1b[1;31m\x1b[?1049h\x1b[Hinside\r\nmore\r\nand more");
  ZEN_CHECK(s.whole_screen() && s.past().empty());
  ZEN_CHECK_SAME(shown(s, "\x1b[?1049l"), "before");
  ZEN_CHECK_SAME(at(s), "6,0");
  ZEN_CHECK(!s.whole_screen());
}

ZEN_TEST("what a program asks for, what it is answered, and what it does not get") {
  Screen s(10, 5);
  s.write("\x1b[?1h\x1b[?2004h\x1b[?1002h\x1b[?1004h\x1b[?25l\x1b[5 q\x1b]0;a title\x07\a");
  ZEN_CHECK(s.arrows_as_application() && s.marks_pasted() && s.mouse() == Screen::Mouse::Drags && s.wants_focus() && !s.cursor().shown);
  ZEN_CHECK(s.cursor().shape == Screen::Cursor::Shape::Line && s.title() == "a title" && s.bells() == 1);
  s.write("\x1b[3;4H\x1b[6n\x1b[c\x1b[5n");
  ZEN_CHECK_SAME(s.take_answers(), std::string("\x1b[3;4R\x1b[?62;22c\x1b[0n"));
  ZEN_CHECK(s.take_answers().empty());
  // A clipboard, a link, colours asked for, and words of kinds that nobody reads: nothing is shown or said.
  ZEN_CHECK_SAME(shown(s, "\x1b]52;c;aGVsbG8=\x07\x1b]8;;http://x\x1b\\\x1bPq#0\x1b\\\x1b_x\x1b\\\x1b]10;?\x07ok"), "||   ok");
  ZEN_CHECK(s.take_answers().empty() && s.title() == "a title");
  for (int i = 0; i < 5000; ++i) s.write("\x1b[6n"); // asked and never read
  ZEN_CHECK(s.take_answers().size() < 5000);
  s.write("\x1b]0;" + std::string(100'000, 'x') + "\x07");
  ZEN_CHECK(s.title().size() <= 200);
}

ZEN_TEST("a sequence cut in two by the pipe is one all the same") {
  const std::string all = "\x1b[2J\x1b[1;3H\x1b[38;5;10mcaf\xc3\xa9\x1b]2;t\x1b\\\x1b(0qx\x1b(B\x1b[2;1Hend";
  Screen once(12, 3);
  once.write(all);
  for (std::size_t cut = 1; cut < all.size(); ++cut) {
    Screen s(12, 3);
    s.write(std::string_view(all).substr(0, cut)), s.write(std::string_view(all).substr(cut));
    ZEN_CHECK_SAME(s.words(), once.words());
  }
  ZEN_CHECK_SAME(Screen::words(once.row(0)), std::string("  caf\xc3\xa9\xe2\x94\x80\xe2\x94\x82"));
}

ZEN_TEST("another size keeps what there is, as far as it fits") {
  Screen s(10, 4);
  s.write("one\r\ntwo\r\nthree\r\nfour");
  s.resize(4, 2);
  ZEN_CHECK_SAME(s.words(), std::string("thre\nfour\n"));
  ZEN_CHECK_SAME(s.past().size(), std::size_t(2));
  s.resize(10, 4);
  ZEN_CHECK(whole(s) && at(s) == "3,1");
  s.write("\x1b[?1049h\x1b[Hx");
  s.resize(3, 3);
  s.write("\x1b[?1049l");
  ZEN_CHECK(whole(s) && s.columns() == 3);
  s.resize(0, 100000);
  ZEN_CHECK(whole(s) && s.columns() == 1 && s.rows() == Screen::kMost);
}

ZEN_TEST("no bytes take it apart: made up, broken, and of every size") {
  std::mt19937 luck(1);
  const auto any = [&](int n) { return int(luck() % unsigned(n)); };
  constexpr const char* bits[] = {"\x1b[", "\x1b]", "\x1b", ";", "?", ":", "\xe6\x97\xa5", "\xf0\x9f\x98\x80", "\xcc\x81", "\x1b[?1049h", "\x1b[?1049l", "\x1b[?6h",
                                  "\x1b[2;4r", "\x1b[4h", "\x1b(0", "\r\n", "\t", "\b", "\x07", "\x1b\\", "99999", "\x1b[99999", "\x1b[38;5", "\x1b[38:2", "abc", "\x1b[@", "\x1b[P"};
  constexpr char lasts[] = "@ABCDEFGHIJKLMPSTXZ`abcdefghlmnqrsu";
  for (int round = 0; round < 400; ++round) {
    Screen s(1 + any(round % 2 ? 6 : 90), 1 + any(round % 3 ? 5 : 40));
    std::string all;
    for (int i = 0; i < 400; ++i) {
      const int how = any(10);
      if (how < 4) all += bits[any(int(std::size(bits)))];
      else if (how < 7) all += std::format("\x1b[{}{}{}", any(4) ? "" : "?", any(3) ? std::to_string(any(12)) : std::format("{};{}", any(60), any(200)), lasts[any(int(sizeof lasts) - 1)]);
      else if (how < 8) all += char(any(256));
      else all += char(' ' + any(95));
    }
    for (std::size_t i = 0; i < all.size();) {
      const auto n = std::size_t(1 + any(64));
      s.write(std::string_view(all).substr(i, n)), i += n;
      if (any(40) == 0) s.resize(1 + any(100), 1 + any(50));
      if (!whole(s)) {
        zen::testing::failed(__FILE__, __LINE__, std::format("round {}, near byte {}", round, i));
        return;
      }
    }
  }
}
