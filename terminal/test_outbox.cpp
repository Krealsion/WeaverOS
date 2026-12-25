// What an agent keeps for the person: its questions, as they were from the beginning, and with the talk about each.
#include "outbox.hpp"

#include <zengine/rehearsal.hpp>

#include <random>

using namespace terminal;

namespace {
Outbox of(const std::string& rows, const std::string& who = "vision") { return outbox_of("{\"who\": \"" + who + "\"}", "{\"all\": [" + rows + "]}"); }
std::string row(int n, const std::string& more) { return "{\"n\": " + std::to_string(n) + ", " + more + "}"; }
std::string said(const char* who, const char* kind, const std::string& words, const char* at = "2026-12-25 00:15") {
  return std::string("{\"at\": \"") + at + "\", \"who\": \"" + who + "\", \"kind\": \"" + kind + "\", \"words\": \"" + words + "\"}";
}
std::string turn_of(const Question& q) { return q.turn() == Turn::Yours ? "yours" : q.turn() == Turn::Theirs ? "theirs" : "nobody's"; }
std::string turn_after(const std::string& talk, const std::string& more = "") {
  const Outbox o = of(row(1, "\"ask\": \"So?\"" + more + ", \"talk\": [" + talk + "]"));
  return o.questions.size() == 1 ? turn_of(o.questions[0]) : "it is not there";
}
std::string talk_of(const Question& q) {
  static constexpr const char* kinds[] = {"asks", "answers", "says", "did", "shows"};
  std::string out;
  for (const Remark& r : q.talk) out += std::string(r.mine ? "I" : "they") + " " + kinds[int(r.kind)] + " " + r.words + "|";
  return out;
}
} // namespace

ZEN_TEST("a file from before has a talk too, made of what it says") {
  const Outbox o = of(row(1, R"("ask": "The realm: should it end?", "asked": ["2026-12-24 17:50"], "choices": ["yes", "no"], "would": "yes", "answer": "", "answered": "", "done": "")") + "," +
                      row(2, R"("ask": "Open?", "asked": ["2026-12-24 17:50"], "answer": "yes", "answered": "2026-12-24 18:00", "done": "")") + "," +
                      row(3, R"("ask": "Over?", "asked": ["2026-12-24 17:50"], "answer": "yes", "answered": "2026-12-24 18:00", "came": "it is in", "done": "2026-12-24 19:00")") + "," +
                      row(4, R"("ask": "Taken back?", "asked": ["2026-12-24 17:50"], "answer": "", "answered": "2026-12-24 18:00", "came": "no question any more", "done": "2026-12-24 18:00")"));
  ZEN_CHECK_SAME(std::int64_t(o.questions.size()), 4);
  if (o.questions.size() != 4) return;
  ZEN_CHECK_SAME(o.questions[0].about, "The realm");
  ZEN_CHECK_SAME(o.questions[0].ask, "The realm: should it end?");
  ZEN_CHECK_SAME(o.questions[0].bare, "Should it end?");
  ZEN_CHECK_SAME(o.questions[0].choices.back(), std::string(compare));
  ZEN_CHECK_SAME(talk_of(o.questions[0]), "they asks Should it end?|");
  ZEN_CHECK_SAME(turn_of(o.questions[0]), "yours");
  ZEN_CHECK_SAME(talk_of(o.questions[1]), "they asks Open?|I answers yes|");
  ZEN_CHECK_SAME(turn_of(o.questions[1]), "theirs");
  ZEN_CHECK_SAME(talk_of(o.questions[2]), "they asks Over?|I answers yes|they did it is in|");
  ZEN_CHECK_SAME(turn_of(o.questions[2]), "nobody's");
  ZEN_CHECK_SAME(talk_of(o.questions[3]), "they asks Taken back?|they did no question any more|");
}

ZEN_TEST("what it is about is said once, and what only looks like a subject is part of the question") {
  const auto about = [](const std::string& ask, const std::string& more = "") {
    const Outbox o = of(row(1, "\"ask\": \"" + ask + "\"" + more));
    return o.questions.empty() ? "" : o.questions[0].about + " / " + o.questions[0].bare;
  };
  ZEN_CHECK_SAME(about("Loom's door: shall it prove itself?"), "Loom's door / Shall it prove itself?");
  ZEN_CHECK_SAME(about("Who has the keyboard after new code: keep the way?"), " / Who has the keyboard after new code: keep the way?");
  ZEN_CHECK_SAME(about("At 12:30?"), " / At 12:30?");
  ZEN_CHECK_SAME(about("So, then: is it?"), " / So, then: is it?");
  ZEN_CHECK_SAME(about("The realm: should it end?", ", \"about\": \"The realm\""), "The realm / Should it end?");
  ZEN_CHECK_SAME(about("Should it end?", ", \"about\": \"The realm\""), "The realm / Should it end?");
  ZEN_CHECK_SAME(about("The realm: should it end?", ", \"about\": \"\""), " / The realm: should it end?");
  ZEN_CHECK_SAME(about("The realm: ", ", \"about\": \"The realm\""), "The realm / The realm: ");
}

ZEN_TEST("whose turn it is follows from what was said last") {
  const std::string asks = said("vision", "asks", "So?"), yes = said("krealsion", "answers", "yes"), did = said("vision", "did", "it is in"), what = said("krealsion", "says", "what?"), so = said("vision", "says", "that");
  ZEN_CHECK_SAME(turn_after(asks), "yours");
  ZEN_CHECK_SAME(turn_after(asks + "," + yes), "theirs");
  ZEN_CHECK_SAME(turn_after(asks + "," + yes + "," + did), "nobody's");
  ZEN_CHECK_SAME(turn_after(asks + "," + yes + "," + so), "nobody's");
  ZEN_CHECK_SAME(turn_after(asks + "," + yes + "," + did + "," + what), "theirs");
  ZEN_CHECK_SAME(turn_after(asks + "," + yes + "," + asks), "yours");
  ZEN_CHECK_SAME(turn_after(asks + "," + what), "theirs");
  ZEN_CHECK_SAME(turn_after(asks + "," + what + "," + so), "yours"); // it was explained, and never answered
  ZEN_CHECK_SAME(turn_after(asks + "," + said("vision", "shrugs", "hm")), "yours"); // a kind that nobody knows is a word
  ZEN_CHECK_SAME(turn_after(asks + "," + yes + "," + did, ", \"done\": \"2026-12-25 00:15\""), "nobody's");
  ZEN_CHECK_SAME(turn_after(asks + "," + yes, ", \"done\": \"2026-12-25 00:15\""), "nobody's");
  ZEN_CHECK_SAME(turn_after(asks + "," + said("krealsion", "says", "once more", "2026-12-25 00:20"), ", \"done\": \"2026-12-25 00:15\""), "theirs"); // a word opens it again
}

ZEN_TEST("a question is open until it is answered, also when somebody asks back") {
  const auto open = [](const std::string& talk, const std::string& more = "") {
    const Outbox o = of(row(1, "\"ask\": \"So?\"" + more + (talk.empty() ? "" : ", \"talk\": [" + talk + "]")));
    return o.questions.size() == 1 && o.questions[0].open() ? "open" : "not open";
  };
  const std::string asks = said("vision", "asks", "So?"), yes = said("krealsion", "answers", "yes"), did = said("vision", "did", "it is in"), what = said("krealsion", "says", "what?"), so = said("vision", "says", "that");
  ZEN_CHECK_SAME(open(""), "open");
  ZEN_CHECK_SAME(open(asks), "open");
  ZEN_CHECK_SAME(open(asks + "," + what), "open");
  ZEN_CHECK_SAME(open(asks + "," + what + "," + so), "open");
  ZEN_CHECK_SAME(open(asks + "," + yes + "," + asks + "," + what), "open"); // asked anew
  ZEN_CHECK_SAME(open(asks + "," + yes), "not open");
  ZEN_CHECK_SAME(open(asks + "," + yes + "," + what), "not open");
  ZEN_CHECK_SAME(open(asks + "," + did + "," + what), "not open");
  ZEN_CHECK_SAME(open(asks + "," + what, ", \"done\": \"2026-12-25 00:15\""), "not open");
  ZEN_CHECK_SAME(open("", R"(, "answer": "yes", "answered": "2026-12-25 00:15")"), "not open");
}

ZEN_TEST("an answer that was taken back leaves the question open, and it is the person's turn") {
  const std::string asks = said("vision", "asks", "So?"), yes = said("krealsion", "answers", "yes"), did = said("vision", "did", "it is in"), back = said("krealsion", "says", "not answered after all"), what = said("krealsion", "says", "what?");
  const auto is = [](const std::string& talk, const std::string& more = R"(, "answered": "")") {
    const Outbox o = of(row(1, "\"ask\": \"So?\"" + more + ", \"talk\": [" + talk + "]"));
    return o.questions.empty() ? std::string{} : std::string(o.questions[0].taken_back() ? "taken back, " : "") + (o.questions[0].open() ? "open, " : "not open, ") + turn_of(o.questions[0]);
  };
  ZEN_CHECK_SAME(is(asks + "," + yes + "," + back), "taken back, open, yours");
  ZEN_CHECK_SAME(is(asks + "," + yes + "," + did + "," + back), "taken back, open, yours");
  ZEN_CHECK_SAME(is(asks + "," + yes + "," + back + "," + did), "taken back, open, yours"); // what became of it was seen to
  ZEN_CHECK_SAME(is(asks + "," + yes + "," + back + "," + what), "taken back, open, theirs"); // and now one asks
  ZEN_CHECK_SAME(is(asks + "," + yes + "," + back + "," + yes, R"(, "answered": "2026-12-25 00:20")"), "not open, theirs");
  ZEN_CHECK_SAME(is(asks + "," + yes + "," + back + "," + yes), "not open, theirs"); // also when the field is behind
  ZEN_CHECK_SAME(is(asks + "," + yes + "," + back, R"(, "answered": "2026-12-25 00:20")"), "not open, theirs"); // a word that decides nothing
  ZEN_CHECK_SAME(is(asks + "," + yes + "," + back, ""), "not open, theirs"); // nor where the file does not say
  ZEN_CHECK_SAME(is(asks + "," + yes), "not open, theirs");
  ZEN_CHECK_SAME(is(asks + "," + yes + "," + back + "," + asks), "open, yours");
}

ZEN_TEST("who is who goes by the name of who asks, in any letters") {
  const Outbox o = of(row(1, "\"ask\": \"So?\", \"talk\": [" + said("Ada", "asks", "So?") + "," + said("joshua", "says", "hm") + "," + said("ADA", "says", "well") + R"(, {"kind": "answers", "words": "yes"}, {"kind": "did", "words": "done"}])"), "ada");
  ZEN_CHECK_SAME(o.questions.empty() ? "" : talk_of(o.questions[0]), "they asks So?|I says hm|they says well|I answers yes|they did done|");
}

ZEN_TEST("what an answer raised stands with it, and nothing goes round in a ring") {
  const auto as_text = [](const Outbox& o) {
    std::string out;
    for (const auto& each : talks_of(o.questions)) {
      for (const std::size_t i : each) out += std::to_string(o.questions[i].n) + " ";
      out += "|";
    }
    return out;
  };
  const auto asks = [](int n, int after) { return row(n, "\"ask\": \"So?\", \"after\": " + std::to_string(after)); };
  ZEN_CHECK_SAME(as_text(of(asks(1, 0) + "," + asks(2, 1) + "," + asks(3, 0) + "," + asks(4, 2) + "," + asks(5, 1))), "1 2 4 5 |3 |");
  ZEN_CHECK_SAME(as_text(of(asks(5, 1) + "," + asks(1, 0))), "1 5 |"); // in whatever order the file has them
  ZEN_CHECK_SAME(as_text(of(asks(1, 2) + "," + asks(2, 1) + "," + asks(3, 3) + "," + asks(4, 99) + "," + asks(6, -1))), "1 2 |3 |4 |6 |");
}

ZEN_TEST("what was said here was heard once it stands in the talk, whatever the clocks say") {
  const auto heard = [](const std::string& row_is, std::vector<Sent> all) {
    const Outbox o = of(row_is);
    std::vector<const Sent*> to;
    for (const Sent& s : all) to.push_back(&s);
    std::string out;
    if (!o.questions.empty())
      for (const bool is : heard_of(o.questions[0], to)) out += is ? "x" : "-";
    return out;
  };
  const auto sent = [](const char* words, int had, const char* over = "") { return Sent{.question = "q1", .words = words, .at = "2026-12-25 00:20:41", .asked = {}, .since = {}, .had = had, .over = over}; };
  const auto talk = [](const std::string& more) { return row(1, "\"ask\": \"So?\", \"talk\": [" + said("vision", "asks", "So?") + "," + said("krealsion", "answers", "yes") + "," + said("vision", "asks", "Sure?", "2026-12-25 00:16") + more + "]"); };
  ZEN_CHECK_SAME(heard(talk(""), {sent("q1: a) yes", 1)}), "-"); // that one is from before
  for (const char* at : {"2026-12-25 00:10", "2026-12-25 00:20", "2026-12-25 00:30", "", "soon"}) { // ten minutes off, both ways, and no time at all
    ZEN_CHECK_SAME(heard(talk("," + said("krealsion", "answers", "yes", at)), {sent("q1: a) yes", 1)}), "x");
    ZEN_CHECK_SAME(heard(talk("," + said("krealsion", "answers", "no", at)), {sent("q1: a) yes", 1), sent("q1 instead: b) no", 1)}), "-x");
    ZEN_CHECK_SAME(heard(talk("," + said("krealsion", "answers", "yes", at)), {sent("q1: a) yes", 1), sent("q1 says: and the garden", 1)}), "x-");
    ZEN_CHECK_SAME(heard(talk("," + said("krealsion", "answers", "they want it", at)), {sent("q1: a) yes", 1)}), "x"); // written down in other words
  }
  ZEN_CHECK_SAME(heard(row(1, R"("ask": "So?", "answer": "", "answered": "", "done": "")"), {sent("q1: a) yes", 0)}), "-");
  ZEN_CHECK_SAME(heard(row(1, R"("ask": "So?", "answer": "yes", "answered": "2026-12-25 00:05", "done": "")"), {sent("q1: a) yes", 0)}), "x");
  ZEN_CHECK_SAME(heard(row(1, R"("ask": "So?", "answer": "", "answered": "x", "done": "")"), {sent("q1: a) yes", 0)}), "x");
  ZEN_CHECK_SAME(heard(row(1, R"("ask": "So?", "answer": "", "answered": "", "done": "2026-12-25 00:05")"), {sent("q1: a) yes", 0)}), "x"); // closed since
  ZEN_CHECK_SAME(heard(row(1, R"("ask": "So?", "answer": "yes", "answered": "2026-12-24 08:00", "done": "2026-12-24 09:00")"), {sent("q1 says: and now?", 1, "2026-12-24 09:00")}), "-"); // closed before it was said
  // Rows from before there was a count: whatever the person was heard to say is all of them, or a question would wait for good.
  ZEN_CHECK_SAME(heard(talk(""), {sent("q1: a) yes", -1), sent("q1: in other words", -1)}), "xx");
  ZEN_CHECK_SAME(heard(row(1, R"("ask": "So?", "answer": "", "answered": "", "done": "")"), {sent("q1: a) yes", -1)}), "-");
  // Taken back, and the same said once more: the first of these is not taken for the last.
  ZEN_CHECK_SAME(heard(talk("," + said("krealsion", "answers", "yes")), {sent("q1 back: ", 2), sent("q1: a) yes", 2)}), "--");
  ZEN_CHECK_SAME(heard(talk("," + said("krealsion", "answers", "yes") + "," + said("krealsion", "says", "not answered after all")), {sent("q1 back: ", 2), sent("q1: a) yes", 2)}), "x-");
  ZEN_CHECK_SAME(bare_words("q12 back: "), "not answered after all");
  ZEN_CHECK_SAME(bare_words("q12 back: too soon"), "too soon");
  std::string much;
  for (int i = 0; i < 300; ++i) much += "," + said("krealsion", "says", "word " + std::to_string(i));
  ZEN_CHECK_SAME(heard(talk(much), {sent("q1 says: word 299", 300), sent("q1 says: one more", 301)}), "x-"); // of a talk that is longer than what is shown
  ZEN_CHECK_SAME(bare_words("q12: b) no, never"), "no, never");
  ZEN_CHECK_SAME(bare_words("q12 instead: b) no"), "no");
  ZEN_CHECK_SAME(bare_words("q12 says: what?"), "what?");
  ZEN_CHECK_SAME(bare_words("quite: so"), "quite: so");
  ZEN_CHECK_SAME(bare_words("q: a"), "q: a");
}

ZEN_TEST("half a file, a very long one and nonsense are harmless, and stay within bounds") {
  for (const char* junk : {"", "[]", "7", "{\"all\": 7}", "{\"all\": [1, {}, {\"n\": \"x\"}, null]}", "{\"all\": [{\"n\": 1, \"ask\": \"So?\", \"talk\": 7, \"about\": [], \"after\": \"x\"}]}",
                           "{\"all\": [{\"n\": 1, \"ask\": \"So?\", \"talk\": [1, null, [], {}, {\"words\": 7}, {\"kind\": \"asks\"}]}]}", "{\"all\": [{\"n\": 1, \"ask\": \"So?\", \"talk\": [{\"who\": \"vision\", \"kind\": \"asks\", \"wor"}) {
    const Outbox o = outbox_of("", junk);
    for (const Question& q : o.questions) ZEN_CHECK_SAME(talk_of(q), "they asks So?|"), ZEN_CHECK_SAME(turn_of(q), "yours");
  }
  std::string talk;
  for (int i = 0; i < 5000; ++i) talk += (i ? "," : "") + said("vision", "says", std::to_string(i) + std::string(i % 700 ? 3 : 9000, 'x'));
  const Outbox much = of(row(1, "\"ask\": \"" + std::string(20'000, 'a') + "?\", \"about\": \"" + std::string(9000, 'b') + "\", \"talk\": [" + talk + "]"));
  ZEN_CHECK_SAME(std::int64_t(much.questions.size()), 1);
  if (much.questions.empty()) return;
  const Question& q = much.questions[0];
  ZEN_CHECK(q.talk.size() == 200 && q.talk.back().words.starts_with("4999") && q.ask.size() <= 4000 && q.about.size() < 50);
  for (const Remark& r : q.talk) ZEN_CHECK(r.words.size() <= 4000);
  const Outbox odd = of(row(1, R"("ask": "So\u001b[2J?", "about": "A\u202eb\nc", "talk": [{"who": "vision", "kind": "asks", "words": "So\u001b[2J\u202e?\nand"}])"));
  ZEN_CHECK(!odd.questions.empty() && odd.questions[0].about.find('\n') == std::string::npos && talk_of(odd.questions[0]).find('\x1b') == std::string::npos && talk_of(odd.questions[0]).find("<202E>") != std::string::npos);
  // Whatever is torn out of a good one, or put into it.
  const std::string good = "{\"all\": [" + row(1, "\"ask\": \"So?\", \"about\": \"The realm\", \"talk\": [" + said("vision", "asks", "So?") + "," + said("krealsion", "answers", "yes") + "]") + "," + row(2, "\"ask\": \"And?\", \"after\": 1") + "]}";
  std::mt19937 any(11);
  for (int i = 0; i < 20'000; ++i) {
    std::string bad = good;
    for (int k = int(any() % 4); k >= 0; --k) bad[any() % bad.size()] = "{}[]\",:0a\\\x01\xff"[any() % 13];
    if (any() % 3 == 0) bad.resize(any() % bad.size());
    const Outbox o = outbox_of("", bad);
    std::size_t all = 0;
    for (const auto& each : talks_of(o.questions)) all += each.size();
    if (all != o.questions.size()) return ZEN_CHECK(!"each stands in one talk");
    for (const Question& each : o.questions) (void)each.turn();
  }
}
