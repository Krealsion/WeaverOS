#include "keep.hpp"
#include "home.hpp"

#include <small.hpp>
#include <zengine/kept.hpp>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <fstream>
#include <thread>

namespace keeper {

using living::local_time;
using living::path_of;
using living::read_file;
using living::utf8;
using zen::Kept;

Course::Next Course::ended(unsigned long code, double up) {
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

const char* named(unsigned long code) {
  switch (code) {
  case 0xC0000005: return "an access violation";
  case 0xC0000409: return "a fail-fast (a stack buffer overrun, or std::terminate)";
  case 0xC00000FD: return "a stack overflow";
  case 0xC0000374: return "a corrupted heap";
  case 0xC0000135: return "a missing DLL";
  case 0xC0000142: return "a DLL that failed to start";
  case 0x40010004: return "being killed (debugger or task manager)";
  case 0xC000013A: return "Ctrl+C";
  case 1: return "its own failure (its log says what)";
  default: return "a cause its code does not name";
  }
}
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

std::wstring quoted(const std::wstring& a) {
  std::wstring out = L"\"";
  std::size_t slashes = 0;
  for (const wchar_t c : a) {
    if (c == L'"') out.append(slashes + 1, L'\\');
    slashes = c == L'\\' ? slashes + 1 : 0;
    out += c;
  }
  return out.append(slashes, L'\\') + L"\"";
}

/// The session, with no window of its own, what it says going into session.out. Its number, or 0 and why.
unsigned long start_session(const fs::path& home, const std::vector<std::string>& more, std::string* why) {
  std::wstring line = quoted((home / "program" / session_program).wstring()) + L" --home " + quoted(home.wstring());
  for (const std::string& a : more) line += L" " + quoted(path_of(a).wstring());
  SECURITY_ATTRIBUTES handed{sizeof handed, nullptr, TRUE};
  const HANDLE out = ::CreateFileW((home / "session.out").c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, &handed, OPEN_ALWAYS, 0, nullptr);
  const HANDLE nothing = ::CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &handed, OPEN_EXISTING, 0, nullptr);
  STARTUPINFOW how{sizeof how};
  how.dwFlags = STARTF_USESTDHANDLES, how.hStdInput = nothing, how.hStdOutput = how.hStdError = out;
  PROCESS_INFORMATION made{};
  const BOOL ok = ::CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, home.c_str(), &how, &made);
  if (!ok) *why = std::format("Windows' error {}", ::GetLastError());
  ::CloseHandle(out), ::CloseHandle(nothing);
  if (ok) ::CloseHandle(made.hThread), ::CloseHandle(made.hProcess);
  return ok ? made.dwProcessId : 0;
}

} // namespace

std::string brought_down(unsigned long code, const std::vector<std::string>& log) {
  std::string asked, trouble;
  for (const std::string& l : log) {
    if (l.find("asked to end by") != std::string::npos) asked = words_of(l);
    if (l.find(" TROUBLE ") != std::string::npos) trouble = words_of(l);
  }
  if (code == 0) return asked.empty() ? "it ended by itself, asked by nobody" : asked;
  const std::string last = log.empty() ? "" : "; its last words: " + words_of(log.back());
  if (code == 1 && trouble.empty()) return "code 1: it was killed (taskkill /F ends a program with 1), or failed naming no trouble" + last;
  return (code > 255 ? std::format("code 0x{:x}: {}", code, named(code)) : std::format("code {}: {}", code, named(code))) + (trouble.empty() ? last : "; its last trouble: " + trouble);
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
  // One keeper a home: the one that holds the first byte of keeper.lock.
  const HANDLE lock = ::CreateFileW((home / "keeper.lock").c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr);
  if (lock == INVALID_HANDLE_VALUE || !::LockFile(lock, 0, 0, 1, 0)) return std::fprintf(stderr, "keeper: another keeper is keeping %s\n", utf8(home).c_str()), 1;
  wchar_t me[4096] = {};
  ::GetModuleFileNameW(nullptr, me, 4096);
  Kept card(Kept::Map{});
  card["pid"] = std::int64_t(::GetCurrentProcessId()), card["started"] = local_time(), card["keeper"] = utf8(fs::path(me));
  (void)living::write_file(home / "keeper.json", card.to_text());
  say(home, std::format("the keeper starts (pid {}), keeping {}", ::GetCurrentProcessId(), utf8(home)));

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
      std::vector<std::string> more = session_args(home);
      if (course.alone()) {
        say(home, std::format("the session went down {} times running, each time within a minute or so: it is started with nothing in it. What was loaded is remembered: `reload` brings each back", course.down_in_a_row()));
        more.emplace_back("--alone");
      }
      std::string why;
      const unsigned long id = start_session(home, more, &why);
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
