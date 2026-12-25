#pragma once

// What an agent of the person's says of itself in two files of a folder: what it and those who work for it do
// (status.json), and what it asks and has not heard an answer to (questions.json). It is read and never written. Both are
// somebody else's: whatever stands in them is taken as words, and what has not the shape it should have is left out.

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace terminal {

struct Question {
  std::string id;
  std::int64_t n = 0; ///< its number, or 0
  std::string ask, why, since, blocks; ///< `blocks`: what waits for the answer
  std::vector<std::string> choices;
  std::string would; ///< the one that the asker would take
  bool alert = false, answered = false, done = false;
  std::string answer;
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

/// What an answer is called in a letter: `q7`, and with its letter `q7: a) Yes`.
std::string about_of(const Question& q);
std::string answer_of(const Question& q, std::size_t choice);
/// The choice that is always there besides: to compare them first.
inline constexpr const char* compare = "Compare them first: try or look into each, and show me";

} // namespace terminal
