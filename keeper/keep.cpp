#include "keep.hpp"
#include "home.hpp"
#include "names.hpp"

#include <small.hpp>
#include <zengine/kept.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <fstream>
#include <thread>

namespace keeper {

using living::local_time;
using living::read_file;
using living::session_program;
using living::utf8;
using zen::Kept;

Course::Next Course::ended(unsigned long code, double up) {
  if (code == living::no_display) return ++_quick, Next{std::min(most_wait, std::pow(2.0, _quick)), false, _quick}; // it says nothing of a piece, nor of the program
  _down = code != 0 && up < soon ? _down + 1 : 0;
  if (code == 0 || up >= quick) return _quick = 0, _fresh = false, Next{}; // asked to end is no failure, however soon
  ++_quick;
  return {std::min(most_wait, std::pow(2.0, _quick)), _fresh && _quick >= 3, _quick};
}

std::string lasting(double seconds) {
  const long long s = (long long)seconds;
  std::string out;
  for (const auto& [n, unit] : {std::pair{s / 86400, "d"}, {s / 3600 % 24, "h"}, {s / 60 % 60, "m"}, {s % 60, "s"}})
    if (n) out += (out.empty() ? "" : " ") + std::to_string(n) + unit;
  return out.empty() ? "0s" : out;
}

namespace {

/// A line of a log without its date and time.
std::string words_of(const std::string& line) {
  const std::size_t a = line.find(' '), b = a == std::string::npos ? a : line.find(' ', a + 1);
  return b == std::string::npos ? line : line.substr(b + 1);
}

std::string pieces_of(const fs::path& home) {
  const auto text = read_file(home / "pieces.json");
  const auto all = text ? Kept::from_text(*text) : std::nullopt;
  const Kept* rows = all ? all->find("pieces") : nullptr;
  std::string out;
  if (rows && rows->list())
    for (const Kept& r : *rows->list()) {
      const Kept *n = r.find("name"), *o = r.find("owner");
      out += std::format("{}{} ({})", out.empty() ? "" : ", ", n && n->as_text() ? *n->as_text() : "?", o && o->as_text() ? *o->as_text() : "?");
    }
  return out.empty() ? "no pieces" : out;
}

std::vector<std::string> log_since(const fs::path& home, std::uintmax_t from) {
  std::vector<std::string> out;
  std::ifstream in(home / "session.log", std::ios::binary);
  in.seekg(std::streamoff(from));
  for (std::string line; std::getline(in, line);) out.push_back(std::move(line));
  return out;
}
std::uintmax_t log_size(const fs::path& home) {
  std::error_code none;
  const auto n = fs::file_size(home / "session.log", none);
  return none ? 0 : n;
}

bool to_stop(const fs::path& home) {
  std::error_code none;
  return fs::exists(home / "keeper.stop", none);
}
/// No longer once somebody asked the keeper to end.
void pause(const fs::path& home, double seconds) {
  const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
  while (std::chrono::steady_clock::now() < end && !to_stop(home)) std::this_thread::sleep_for(std::chrono::milliseconds(250));
}

} // namespace

std::string brought_down(unsigned long code, const std::vector<std::string>& log) {
  std::string asked, trouble;
  for (const std::string& l : log) {
    if (l.find("asked to end by") != std::string::npos) asked = words_of(l);
    if (l.find(" TROUBLE ") != std::string::npos) trouble = words_of(l);
  }
  if (code == 0) return asked.empty() ? "it ended by itself, asked by nobody" : asked;
  if (code == living::no_display) return "there is no display for the windows of its pieces; `--headless` in session.args does without them";
  const std::string last = log.empty() ? "" : "; its last words: " + words_of(log.back());
  return named(code, trouble.empty()) + (trouble.empty() ? last : "; its last trouble: " + trouble);
}

std::vector<std::string> session_args(const fs::path& home) {
  std::vector<std::string> out;
  std::ifstream in(home / "session.args", std::ios::binary);
  for (std::string line; std::getline(in, line);) {
    const std::size_t from = line.find_first_not_of(" \t\r"), to = line.find_last_not_of(" \t\r");
    if (from != std::string::npos && line[from] != '#') out.push_back(line.substr(from, to - from + 1));
  }
  return out;
}

int keep(const fs::path& home) {
  std::error_code bad;
  fs::create_directories(home, bad);
  // One keeper a home: the one that holds keeper.lock.
  if (!hold(home / "keeper.lock")) return std::fprintf(stderr, "keeper: another keeper is keeping %s\n", utf8(home).c_str()), 1;
  Kept card(Kept::Map{});
  card["pid"] = std::int64_t(own_number()), card["began"] = Process(own_number()).began(), card["started"] = local_time(), card["keeper"] = utf8(own_program());
  (void)living::write_file(home / "keeper.json", card.to_text());
  say(home, std::format("the keeper starts (pid {}), keeping {}", own_number(), utf8(home)));

  Course course;
  while (true) {
    if (to_stop(home)) return say(home, "keeper.stop is there, so the session is not started again; the keeper ends"), 0;
    const std::uintmax_t from = log_size(home);
    std::optional<Process> session = running_session(home);
    if (session) say(home, std::format("the session is already up (pid {}); waiting on it", session->id()));
    else {
      if (put_new_program_in_place(home)) course.new_program();
      if (const fs::path program = home / "program" / session_program; !fs::is_regular_file(program, bad)) {
        say(home, "there is no " + utf8(program) + "; `weaveros-keeper install` puts one there. Looking again in a minute");
        pause(home, 60);
        continue;
      }
      std::vector<std::string> more{"--home", utf8(home)};
      for (std::string& each : session_args(home)) more.push_back(std::move(each));
      if (course.alone()) {
        say(home, std::format("the session went down {} times running, each time within a minute or so: it is started with nothing in it. What was loaded is remembered: `reload` brings each back", course.down_in_a_row()));
        more.emplace_back("--alone");
      }
      std::string why;
      const unsigned long id = started(home / "program" / session_program, more, home, home / "session.out", &why);
      if (id == 0) {
        say(home, "the session could not be started: " + why + ". It is tried again in a minute");
        pause(home, 60);
        continue;
      }
      session.emplace(Process(id));
      say(home, std::format("the session is started (pid {})", id));
    }
    const auto began = std::chrono::steady_clock::now();
    const unsigned long code = session->wait();
    const double up = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    say(home, std::format("the session (pid {}) ended after {}, running {}: {}", session->id(), lasting(up), pieces_of(home), brought_down(code, log_since(home, from))));
    const Course::Next next = course.ended(code, up);
    if (next.put_back && put_previous_back(home)) course.was_put_back();
    else if (next.wait > 0) {
      say(home, std::format("it did not get going ({} in a row); starting it again in {:.0f} s", next.failed_in_a_row, next.wait));
      pause(home, next.wait);
    }
  }
}

} // namespace keeper
