// What is meant by the words behind `show`, and what is a sentence all the same; and which letters are one talk.

#include "outbox.hpp"
#include "shows.hpp"
#include "written.hpp"

#include <zengine/rehearsal.hpp>

using namespace terminal;
using What = ToShow::What;

namespace {
/// "letter 174", "last letter from ada", ..., or "" where the line is somebody's sentence.
std::string is(const std::string& words) {
  const ToShow t = to_show(words);
  if (!t.wrong.empty()) return (t.near ? "near: " : "wrong: ") + t.right;
  return line_of(t);
}
Written letter(std::int64_t n, const char* from, const char* to, const char* about, const char* at = "2026-12-25 08:12:09") { return {n, from, to, about, "words of " + std::to_string(n), at}; }
std::string numbers(const std::vector<const Written*>& all) {
  std::string out;
  for (const Written* w : all) out += (out.empty() ? "" : " ") + std::to_string(w->n);
  return out;
}
} // namespace

ZEN_TEST("a letter is meant by its number, however one says it") {
  for (const char* words : {"letter 174", "letter #174", "#174", "the letter 174", "me letter 174", "me the letter 174", "letter no 174", "letter number 174", "Letter 174", "letter 174?", " letter  174 ", "letter 174."}) ZEN_CHECK_SAME(is(words), std::string("show letter 174"));
  ZEN_CHECK_SAME(is("last letter"), std::string("show last letter"));
  ZEN_CHECK_SAME(is("me the newest letter from Ada"), std::string("show last letter from Ada"));
  ZEN_CHECK_SAME(is("letters"), std::string("show letters"));
  ZEN_CHECK_SAME(is("my letters"), std::string("show letters"));
  ZEN_CHECK_SAME(is("letters from ada"), std::string("show letters from ada"));
  ZEN_CHECK_SAME(is("letters with ada"), std::string("show letters from ada"));
  ZEN_CHECK_SAME(is("letters about the realm"), std::string("show letters about the realm"));
  ZEN_CHECK_SAME(is(""), std::string("show"));
}

ZEN_TEST("a sentence stays a sentence") {
  for (const char* words : {"me what you did", "me", "me the way", "the door to ada", "it to vision", "me how letter 174 looks", "letter 174 to vision", "letter 174 and 175", "me letters that nobody answered", "the last letter you wrote to ada", "letters from ada to grace",
                            "last night's work", "your work", "up", "off", "me more", "the letters", "a letter to ada", "174", "letter to grace before it goes"})
    ZEN_CHECK_SAME(std::string(words) + " -> " + is(words), std::string(words) + " -> " + (std::string(words) == "the letters" ? "show letters" : ""));
}

ZEN_TEST("what is nearly one says so, and what would do") {
  ZEN_CHECK_SAME(is("letter"), std::string("wrong: show last letter"));
  ZEN_CHECK_SAME(is("letter 17a"), std::string("wrong: show letter 174"));
  ZEN_CHECK_SAME(is("letter 0"), std::string("wrong: show letter 174"));
  ZEN_CHECK_SAME(is("letter -3"), std::string("wrong: show letter 174"));
  ZEN_CHECK_SAME(is("letter 99999999999999999999999"), std::string("wrong: show letter 174"));
  ZEN_CHECK_SAME(is("leter 174"), std::string("near: show letter 174"));
  ZEN_CHECK_SAME(is("letters 174"), std::string("near: show letter 174"));
  ZEN_CHECK_SAME(is("mail 174"), std::string("near: show letter 174"));
  ZEN_CHECK_SAME(is("letter from ada"), std::string("near: show last letter from ada"));
}

ZEN_TEST("each that is known says what Enter does, and its line means the same thing again") {
  for (const char* words : {"", "letter 174", "last letter", "last letter from ada", "letters", "letters from ada", "letters about the realm"}) {
    const ToShow t = to_show(words);
    ZEN_CHECK(!said_of(t).empty());
    ZEN_CHECK(to_show(line_of(t).substr(4)) == t);
  }
}

ZEN_TEST("a talk is what has one name, or what went between two without any") {
  AllWritten all;
  for (const Written& w : {letter(1, "vision", "joshua", ""), letter(2, "joshua", "vision", ""), letter(3, "vision", "joshua", "realm"), letter(4, "ada", "joshua", ""), letter(5, "ada", "vision", "Realm"), letter(6, "Vision", "joshua", ""), letter(7, "vision", "joshua, ada", ""), letter(8, "joshua", "all", "")}) all[w.n] = w;
  ZEN_CHECK_SAME(numbers(talk_of(all, 2, "Joshua")), std::string("1 2 6 7"));
  ZEN_CHECK_SAME(numbers(talk_of(all, 3, "joshua")), std::string("3 5"));
  ZEN_CHECK_SAME(numbers(talk_of(all, 4, "joshua")), std::string("4"));
  ZEN_CHECK_SAME(numbers(talk_of(all, 99, "joshua")), std::string(""));
  ZEN_CHECK_SAME(numbers(letters_with(all, "vision", "", "joshua")), std::string("7 6 3 2 1"));
  ZEN_CHECK_SAME(numbers(letters_with(all, "", "realm", "joshua")), std::string("5 3"));
  ZEN_CHECK(last_to(all, "", "joshua")->n == 7 && last_to(all, "ADA", "joshua")->n == 4 && !last_to(all, "grace", "joshua"));
  ZEN_CHECK_SAME(whom_and_what(all[7], "joshua"), std::string("to you and ada"));
  ZEN_CHECK_SAME(whom_and_what(all[3], "joshua"), std::string("to you, about realm"));
  ZEN_CHECK_SAME(whom_and_what(all[8], "joshua"), std::string("to all"));
}

ZEN_TEST("a letter is found by any words that it has, whoever wrote it, and is shown from where they stand") {
  Written w{12, "ada", "joshua", "the realm", "A river goes\nthrough it now.\n" + std::string(30, '-') + " and after many words more that nobody looks for, and some more of them, the MILL turns", ""};
  for (const char* words : {"", "  ", "river", "RIV", "river ada", "realm mill", "goes through", "12", "#12", "joshua now"}) ZEN_CHECK_SAME(std::string(words) + (has_words(w, words) ? " yes" : " no"), std::string(words) + " yes");
  for (const char* words : {"lake", "river lake", "#1", "13", "grace"}) ZEN_CHECK_SAME(std::string(words) + (has_words(w, words) ? " yes" : " no"), std::string(words) + " no");
  ZEN_CHECK(around_words(w, "river").starts_with("A river goes through it now."));
  ZEN_CHECK(around_words(w, "").starts_with("A river"));
  const std::string far = around_words(w, "mill");
  ZEN_CHECK(far.starts_with("\xe2\x80\xa6") && far.contains("the MILL turns") && !far.contains("river") && far.size() < 80);
  // Never half of a letter at its beginning.
  w.text = "";
  for (int i = 0; i < 90; ++i) w.text += "\xc3\xa9";
  ZEN_CHECK(around_words(w = {1, "a", "b", "", w.text + "mill", ""}, "mill").starts_with("\xe2\x80\xa6" "\xc3\xa9"));
}

ZEN_TEST("when it was is said as one says it") {
  const std::int64_t now = moment_of("2026-12-25 08:30:00");
  ZEN_CHECK_SAME(told_when("2026-12-25 08:12:09", now), std::string("today, 08:12"));
  ZEN_CHECK_SAME(told_when("2026-12-24 23:59:59", now), std::string("yesterday, 23:59"));
  ZEN_CHECK_SAME(told_when("2026-12-23 23:59:59", now), std::string("23 December, 23:59"));
  ZEN_CHECK_SAME(told_when("2025-12-25 08:12:09", now), std::string("25 December 2025, 08:12"));
  ZEN_CHECK_SAME(told_when("some day", now), std::string("some day"));
  ZEN_CHECK_SAME(told_when("2027-01-01 00:10:00", moment_of("2027-01-02 00:05:00")), std::string("yesterday, 00:10"));
}
