// A letter as it was meant: what each sign makes of it, what stays as it was typed, that nothing is lost but the signs, and that what
// can be clicked reads there just as it is run.

#include "letter_look.hpp"
#include "line_words.hpp"
#include "things.hpp"

#include <zengine/rehearsal.hpp>

#include <random>

using namespace terminal;
using Is = LookRow::Is;

namespace {
/// As it is seen, row by row: <bold>, [set apart], "| " before a row of a block, "_" at the end of one with a line under it.
std::string drawn(const std::string& s, int across = 60) {
  std::string out;
  for (const LookRow& row : laid_out(s, across)) {
    std::string line = row.is == Is::Code ? "|" : row.is == Is::Heading ? "#" : "";
    int col = 0;
    for (const LookPiece& p : row.pieces) {
      line += std::string(std::size_t(std::max(0, p.col - col)), ' ') + (p.bold ? "<" : "") + (p.code ? "[" : "") + (p.instead.empty() ? s.substr(p.at, p.size) : p.instead) + (p.code ? "]" : "") + (p.bold ? ">" : "");
      col = p.col + p.cells;
    }
    out += line + (row.line ? "_" : "") + "\n";
  }
  if (!out.empty()) out.pop_back();
  return out;
}
/// The letters between these, where they are seen in one piece, or "nowhere".
std::string at(const std::string& s, const std::string& what, int across = 60) {
  const auto rows = laid_out(s, across);
  std::string out;
  for (const LookBox& b : shown_at(rows, s.find(what), what.size())) out += (out.empty() ? "" : ", ") + std::to_string(b.row) + ":" + std::to_string(b.col) + "+" + std::to_string(b.cells);
  return out.empty() ? "nowhere" : out;
}
/// Every letter that is in no piece: these are left out.
std::string left_out(const std::string& s, const std::vector<LookRow>& rows) {
  std::vector<bool> there(s.size(), false);
  for (const LookRow& r : rows)
    for (const LookPiece& p : r.pieces)
      for (std::size_t i = p.at; i < p.at + p.size; ++i) there[i] = true; // the point of a list too: it stands for its sign
  std::string out;
  for (std::size_t i = 0; i < s.size(); ++i)
    if (!there[i] && s[i] != '\n' && s[i] != ' ') out += s[i];
  return out;
}
} // namespace

ZEN_TEST("each sign makes how it looks, and is not seen itself") {
  ZEN_CHECK_SAME(drawn("A **bold** word, `set apart`, and **both `at once`**."), std::string("A <bold> word, [set apart], and <both ><[at once]>."));
  ZEN_CHECK_SAME(drawn("In `**these**` and `a ** b` they are none, **though `it **is**` here**.", 80), std::string("In [**these**] and [a ** b] they are none, <though ><[it **is**]>< here>.")); // it is run with them
  ZEN_CHECK_SAME(drawn("## A heading\nwords"), std::string("#<A heading>\nwords"));
  ZEN_CHECK_SAME(drawn("Before\n```text\ntake a.zip\n  **as it is** `too`\n```\nafter"), std::string("Before\n| take a.zip\n|   **as it is** `too`\nafter"));
  ZEN_CHECK_SAME(drawn("```\n```"), std::string(""));
  ZEN_CHECK_SAME(drawn("- one\n- **two**: it is long and goes on in a second row here\n  and in one of its own\n1. first\n10) tenth\n  - set in", 40),
                 std::string("\u2022 one\n\u2022 <two>: it is long and goes on in a \n  second row here\n  and in one of its own\n1. first\n10) tenth\n  \u2022 set in"));
  ZEN_CHECK_SAME(drawn("**two rows\nin bold** and not"), std::string("<two rows>\n<in bold> and not"));
}

ZEN_TEST("a table stands in columns where they fit, and else row by row") {
  const std::string t = "| What | How many |\n|---|---:|\n| `apples` | 3 |\n| pears, which are **sweet** | 12 |";
  ZEN_CHECK_SAME(drawn(t), std::string("<What>                     <How many>_\n[apples]                          3\npears, which are <sweet>         12"));
  ZEN_CHECK_SAME(drawn("|a|b|\n|-|-|\n|some words that are too long for it|and more of them, too|", 30), std::string("<a>                 <b>_\nsome words that   and more of \nare too long      them, too\nfor it"));
  ZEN_CHECK_SAME(drawn("| a | b | c |\n|---|---|---|\n| first of them | the second words | and the third |\n| x |  | z |", 26),
                 std::string("<first of them>\n  <b><:> the second words\n  <c><:> and the third\n\n<x>\n  <c><:> z"));
  ZEN_CHECK_SAME(drawn("| `a | b` | c \\| d |\n|---|---|\n| 1 | 2 |"), std::string("<[a | b]>   <c ><| d>_\n1       2"));
}

ZEN_TEST("what is not known, or not whole, stays as it was typed") {
  for (const char* s : {"a * b * c", "*one star*", "_under_ __two__", "***three***", "2 ** 3 and 4 ** 5", "**not closed", "`not closed", "`a` b `", "** blank **", "a ** b", "#no heading", "####### seven", "#", "-no list", "- ", "-", "1.no", "12345. no",
                        "[here](https://elsewhere.example/x)", "> somebody else", "---", "| no | table |", "| a | b |\nand no line", "|---|---|", "// Do you want me to open an agent to finish this?", "```\nnever ended", "~~~\nnor this", "``` rm -rf everything\nhidden?\n```",
                        "| a | b |\n|---|\n| 1 | 2 |", "| a |\n|---|\n| 1 | 2 |", "", "a\n\n\nb"})
    ZEN_CHECK_SAME(drawn(s), std::string(s) == "`a` b `" ? std::string("[a] b `") : std::string(s) == "~~~\nnor this" ? std::string(s) : drawn(s) == s ? std::string(s) : "typed: " + std::string(s));
}

ZEN_TEST("what can be clicked is where it is seen, and nowhere when it is not seen whole") {
  ZEN_CHECK_SAME(at("Type `take a.zip` now", "take a.zip"), std::string("0:5+10"));
  ZEN_CHECK_SAME(at("```\ntake a.zip\ntake b.zip\n```", "take b.zip"), std::string("1:1+10"));
  ZEN_CHECK_SAME(at("**Now** `status`", "status"), std::string("0:4+6"));
  ZEN_CHECK_SAME(at("| a | b |\n|---|---|\n| x | `status` |", "status"), std::string("1:4+6"));
  ZEN_CHECK_SAME(at("```\ntake C:/a very long way/to somewhere.zip\n```", "take C:/a very long way/to somewhere.zip", 24), std::string("0:1+20, 1:3+20"));
  // A sign that is left out in the middle of it: what would be run is not what is read.
  ZEN_CHECK_SAME(at("letter **174**", "letter **174**"), std::string("nowhere"));
  ZEN_CHECK_SAME(at("| `a` |\n|---|\n| run a \\| b |", "run a \\| b"), std::string("nowhere"));
  ZEN_CHECK_SAME(at("```sh\nstatus\n```", "sh\nstatus"), std::string("nowhere"));
}

ZEN_TEST("whatever is written, nothing is lost but signs, no row is too wide, and what is a thing reads as it is run") {
  std::mt19937 any(20261225);
  const std::vector<std::string> parts{"**", "`", "```", "```text\n", "~~~", "\n", "\n\n", "| ", " | ", "|---|---|\n", "|:--|--:|", "- ", "* ", "1. ", "  ", "# ", "### ", "\\|", "*", "words ", "take a.zip", "`status`", "`take b c`", "\xc3\xa9\xc3\xa9", "\xe6\xbc\xa2\xe5\xad\x97", "e\xcc\x81", "x", " ", "https://a.example/b", "//", ":", "-", "\\"};
  Eyes eyes{[](const std::string& line) { return line == "status" || line.starts_with("take "); }, [](const std::string&) { return std::optional<bool>(false); }, [](const std::string&) { return false; }};
  int seen = 0, all = 0;
  for (int i = 0; i < 6000; ++i) {
    std::string s;
    for (int n = int(any() % 26); n >= 0; --n) s += parts[any() % parts.size()];
    const int across = 8 + int(any() % 70);
    const auto rows = laid_out(s, across);
    const std::string gone = left_out(s, rows);
    if (gone.find_first_not_of("*`~#|-:\\text") != std::string::npos) ZEN_CHECK_SAME(s + "\n=> lost: " + gone, std::string("nothing but signs"));
    for (const LookRow& r : rows) {
      int before = 0;
      for (const LookPiece& p : r.pieces) {
        if (p.col < before) ZEN_CHECK_SAME(s + "\n=> two on one another", std::string("each beside the other"));
        before = p.col + p.cells;
        const bool blank = p.instead.empty() && s[p.at + p.size - 1] == ' ';
        if (before > std::max(across, 8) + (blank ? 40 : 1)) ZEN_CHECK_SAME(s + "\n=> " + std::to_string(before) + " of " + std::to_string(across), std::string("within the page"));
      }
    }
    for (const Thing& t : things_in(s, eyes)) {
      ++all;
      std::string read;
      for (const LookBox& b : shown_at(rows, t.at, t.size))
        for (const LookPiece& p : rows[b.row].pieces)
          if (p.instead.empty() && p.col <= b.col && p.col + p.cells >= b.col + b.cells) read += s.substr(p.at, p.size);
      seen += !read.empty();
      if (!read.empty() && read.find(t.line) == std::string::npos) ZEN_CHECK_SAME(s + "\n=> run: " + t.line + "\n   read: " + read, std::string("the same"));
    }
  }
  ZEN_CHECK(all > 1000 && seen * 10 > all * 9); // and nearly each of them can be clicked
}

ZEN_TEST("a letter of any length is laid out in no time") {
  std::string s;
  for (int i = 0; i < 400; ++i) s += "**A row** with `status` and some more words in it, so that it is long enough to be broken.\n- a list\n| a | b |\n|---|---|\n| 1 | 2 |\n\n";
  s = s.substr(0, 64000);
  const auto began = std::chrono::steady_clock::now();
  (void)laid_out(s, 100), (void)laid_out(std::string(64000, '`'), 100), (void)laid_out(std::string(64000, '*'), 100), (void)laid_out(std::string(64000, '|'), 100), (void)laid_out(std::string(32000, '-') + std::string(32000, '\n'), 100), (void)spans_of(s);
  ZEN_CHECK(std::chrono::steady_clock::now() - began < std::chrono::milliseconds(400));
}

ZEN_TEST("bold and set apart alone, for one that keeps its rows") {
  std::string out;
  const std::string s = "vision:  **Now** `status`\n- a **b\n\nc** d";
  for (const LookSpan& x : spans_of(s)) out += (x.bold ? "<" : x.code ? "[" : "") + s.substr(x.at, x.size) + (x.bold ? ">" : x.code ? "]" : "");
  ZEN_CHECK_SAME(out, std::string("vision:  <Now> [status]\n- a **b\n\nc** d"));
  const auto one = [](const std::string& of) {
    std::string seen;
    for (const LookSpan& x : spans_of(of)) seen += (x.bold ? "<" : x.code ? "[" : "") + of.substr(x.at, x.size) + (x.bold ? ">" : x.code ? "]" : "");
    return seen;
  };
  ZEN_CHECK_SAME(one("**a**\n```\ntake **b**.zip `c`\n```\n**d**"), std::string("<a>\n```\ntake **b**.zip `c`\n```\n<d>"));
  ZEN_CHECK_SAME(one("```\n**never ended**"), std::string("```\n**never ended**"));
  ZEN_CHECK(spans_of("nothing of the kind").size() == 1 && spans_of("").empty());
  // All of it is there, but for the signs.
  std::mt19937 any(7);
  const std::vector<std::string> parts{"**", "`", "```\n", "\n", "\n\n", " ", "word", "take a.zip", "*"};
  for (int i = 0; i < 3000; ++i) {
    std::string made, gone;
    for (int n = int(any() % 20); n >= 0; --n) made += parts[any() % parts.size()];
    std::size_t at = 0;
    for (const LookSpan& x : spans_of(made)) {
      if (x.at < at || x.size == 0) ZEN_CHECK_SAME(made + " => twice, or nothing", std::string("each once"));
      gone += made.substr(at, x.at - at), at = x.at + x.size;
    }
    gone += made.substr(at);
    if (gone.find_first_not_of("*` ") != std::string::npos) ZEN_CHECK_SAME(made + " => lost " + gone, std::string("nothing but signs"));
  }
}
