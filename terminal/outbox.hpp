#pragma once

// What an agent of the person's says of itself in two files of a folder: what it and those who work for it do
// (status.json), and what it asks and has not heard an answer to (questions.json). It is read and never written. Both are
// somebody else's: whatever stands in them is taken as words, and what has not the shape it should have is left out.

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace terminal {

/// One thing that was said about a question, by the person or by who asks.
struct Remark {
  enum class Kind { Asks, Answers, Says, Did, Shows } kind = Kind::Says; ///< one that nobody knows here is taken as `Says`
  bool mine = false; ///< the person's
  std::string words, at;
  std::string with;  ///< what there is to look at
};
enum class Turn { Yours, Theirs, Nobodys };
struct Question {
  std::string id;
  std::int64_t n = 0; ///< its number, or 0
  std::string ask, why, since, blocks; ///< `blocks`: what waits for the answer
  std::string about; ///< its subject, in a word or two, or nothing
  std::string bare;  ///< what is asked, without the subject before it
  std::vector<std::string> choices;
  std::string would; ///< the one that the asker would take
  bool alert = false, answered = false, done = false;
  std::string answer, over; ///< `over`: when it was done
  std::int64_t after = 0;   ///< the number of the one whose answer raised it, or 0
  std::vector<Remark> talk; ///< the oldest first; made of the rest where the file has none
  int mine = 0;             ///< how many of all that was said the person said, also of what is too old to be shown
  bool told = false;        ///< the file has one
  /// Whose turn it is, by what was said last. What was asked and never answered stays the person's, also once something was
  /// explained about it.
  Turn turn() const;
  /// It was asked, and nothing came of it yet: no answer, and nothing that was done. Who asks back leaves it so.
  bool open() const;
  /// The person took their answer back, and gave no other since: `answered` is empty again, and they said something after the answer.
  bool taken_back() const;
  bool says_answered = false; ///< the file has that field
};
struct Worker {
  std::string name, job, state, since, words;
  bool goes() const { return state == "going"; }
};
struct Outbox {
  bool there = false; ///< one of the two files
  std::string who;    ///< by which name the agent is let in
  std::string now, now_since;
  std::vector<std::string> next;
  std::vector<Worker> workers;
  std::vector<Question> questions;
  std::string wrong;
};
Outbox outbox_of(const std::string& status, const std::string& questions);
Outbox read_outbox(const std::filesystem::path& folder);

/// "2026-12-24T17:33:43-07:00" or "2026-12-24 17:33", which is this PC's own time, in seconds since 1970; 0 for what is no time.
std::int64_t moment_of(const std::string& words);
/// "now", "12 min", "3 h", "2 d"; or "17:33", and "23 Dec" for another day.
std::string ago(std::int64_t moment, std::int64_t now);
std::string clock(std::int64_t moment, std::int64_t now);

/// Those that belong together, each by its place in the list: one, and what its answer raised, and what that raised. In the order in
/// which they were asked; a question that names one which is not there stands by itself.
std::vector<std::vector<std::size_t>> talks_of(const std::vector<Question>& all);

/// What the person said here, kept until who asked has heard it: then it stands in the talk.
struct Sent {
  std::string question, words; ///< the words as they go: `q7: b) Yes`, `q7 says: ...`, `q7 instead: a) No`
  bool says = false;           ///< it decides nothing
  std::string at, asked, since;
  bool back = false;           ///< it takes the answer back: the question is open again
  bool letter = false;         ///< it went as a letter as well, and does not wait for the session
  std::string to = {};
  /// How the question stood as it was said: how much of the person's was in its talk, and when it had been closed. By these it is
  /// told whether it was heard, and never by the time: two clocks need not agree, and a letter may be written down much later.
  int had = 0; ///< less than 0: nobody counted
  std::string over = {};
};
/// Which of these, all to this question and in their order, were heard.
std::vector<bool> heard_of(const Question& q, const std::vector<const Sent*>& sent);
/// Without the `q7: ` and the `b) ` before them. One that takes an answer back needs no words, and gets some.
std::string bare_words(const std::string& words);
inline constexpr const char* not_answered = "not answered after all";

/// What an answer is called in a letter: `q7`, and with its letter `q7: a) Yes`.
std::string about_of(const Question& q);
std::string answer_of(const Question& q, std::size_t choice);
/// Any words to it: `q7: ...`, or with how they are meant, `q7 says: ...` for what decides nothing `q7 instead: ...` for an
/// answer in the place of the last, and `q7 back: ` when there is to be none after all.
std::string words_to(const Question& q, const std::string& words, const std::string& how = {});
/// The choice that is always there besides: to compare them first.
inline constexpr const char* compare = "Compare them first: try or look into each, and show me";

} // namespace terminal
