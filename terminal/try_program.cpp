// For kit/checks/programs.py: a program run as the terminal runs it, with keys sent to it at times, and
// what stands on its screen then written down as cells.
//
//   try-program <columns>x<rows> <file to write> <steps> <command...>
//
// Steps, one after the other, with commas between: `600` waits so many milliseconds, `~q` until q stands on the
// screen and nothing more comes, `=q` types q (with \r, \e and \xHH), `@100x30` makes the screen another size, `!`
// writes down the cells as they are.

#include "cells.hpp"
#include "program.hpp"

#include <zengine/assets.hpp>
#include <zengine/kept.hpp>

#include <chrono>
#include <cstdio>
#include <fstream>
#include <thread>

using namespace terminal;

namespace {
void size_of(const char* said, int& columns, int& rows) { // 80x24
  char* x = nullptr;
  columns = int(std::strtol(said, &x, 10));
  if (*x == 'x') rows = int(std::strtol(x + 1, nullptr, 10));
}
std::string paint(const Paint& p) {
  if (p.kind == Paint::Kind::Own) return "";
  if (p.kind == Paint::Kind::Number) return std::to_string(p.r);
  char out[8];
  std::snprintf(out, sizeof out, "#%02x%02x%02x", p.r, p.g, p.b);
  return out;
}
zen::Kept cells(const Screen& s) {
  zen::Kept all(zen::Kept::Map{}), rows(zen::Kept::List{});
  for (int y = 0; y < s.rows(); ++y) {
    zen::Kept row(zen::Kept::List{});
    for (const Cell& c : s.row(y)) {
      std::string how;
      for (const auto& [is, letter] : {std::pair{c.style.bold, 'b'}, {c.style.faint, 'f'}, {c.style.underlined, 'u'}, {c.style.swapped, 's'}, {c.style.italic, 'i'}})
        if (is) how += letter;
      zen::Kept one(zen::Kept::List{});
      one.push(c.wide == 2 ? "" : c.letter.empty() ? " " : c.letter), one.push(paint(c.style.ink)), one.push(paint(c.style.paper)), one.push(how);
      row.push(std::move(one));
    }
    rows.push(std::move(row));
  }
  all["rows"] = std::move(rows), all["x"] = s.cursor().x, all["y"] = s.cursor().y, all["cursor"] = s.cursor().shown, all["title"] = s.title();
  all["whole_screen"] = s.whole_screen(), all["mouse"] = int(s.mouse());
  return all;
}
std::string letters(const Screen& s) {
  std::string out;
  for (int y = 0; y < s.rows(); ++y, out += '\n')
    for (const Cell& c : s.row(y))
      if (c.wide != 2) out += c.letter.empty() ? " " : c.letter;
  return out;
}
} // namespace

int main(int argc, char** argv) {
  if (argc < 5) return 2;
  int columns = 80, rows = 24;
  size_of(argv[1], columns, rows);
  std::string command;
  for (int i = 4; i < argc; ++i) command += (i > 4 ? " " : "") + std::string(argv[i]);
  const auto folder = std::filesystem::current_path();
  const Found found = find_program(command, folder);
  if (found.line.empty()) return std::fprintf(stderr, "%s\n", found.wrong.c_str()), 1;
  Screen screen(columns, rows);
  zen::Kept out(zen::Kept::Map{}), shots(zen::Kept::List{});
  std::uint64_t bytes = 0;
  {
    Program program(found.line, columns, rows, folder, {});
    if (!program.trouble().empty()) return std::fprintf(stderr, "%s\n", program.trouble().c_str()), 1;
    const auto turn = [&] {
      const std::string now = program.take();
      bytes += now.size();
      screen.write(now);
      program.type(screen.take_answers());
      return !now.empty();
    };
    const auto until = [&](int ms) {
      const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
      while (std::chrono::steady_clock::now() < end && !program.ended())
        if (!turn()) std::this_thread::sleep_for(std::chrono::milliseconds(3));
      while (turn()) {}
    };
    const auto until_there = [&](const std::string& words) {
      using clock = std::chrono::steady_clock;
      auto last = clock::now();
      const auto end = last + std::chrono::seconds(60);
      while (clock::now() < end && !program.ended() && (clock::now() < last + std::chrono::milliseconds(400) || !letters(screen).contains(words)))
        if (turn()) last = clock::now();
        else std::this_thread::sleep_for(std::chrono::milliseconds(3));
    };
    const std::string steps = argv[3];
    for (std::size_t at = 0; at < steps.size();) {
      const std::size_t end = std::min(steps.find(',', at), steps.size());
      const std::string step = steps.substr(at, end - at);
      at = end + 1;
      if (step.empty()) continue;
      if (step == "!") shots.push(cells(screen));
      else if (step[0] == '~') until_there(step.substr(1));
      else if (step[0] == '@') {
        size_of(step.c_str() + 1, columns, rows);
        program.resize(columns, rows), screen.resize(columns, rows);
      } else if (step[0] == '=') {
        std::string keys;
        for (std::size_t i = 1; i < step.size(); ++i) {
          if (step[i] != '\\' || i + 1 == step.size()) keys += step[i];
          else if (step[++i] == 'r') keys += '\r';
          else if (step[i] == 'e') keys += '\x1b';
          else if (step[i] == 'x') keys += char(std::stoi(step.substr(i + 1, 2), nullptr, 16)), i += 2;
        }
        program.type(keys);
      } else until(std::atoi(step.c_str()));
    }
    if (const auto code = program.ended()) out["code"] = std::int64_t(*code);
    out["process"] = std::int64_t(program.process());
  }
  out["shots"] = std::move(shots), out["past"] = std::int64_t(screen.past().size()), out["bytes"] = std::int64_t(bytes);
  std::ofstream(zen::detail::path_of(argv[2]), std::ios::binary) << out.to_text();
  return 0;
}
