#include "again.hpp"
#include "place.hpp"

#include <small.hpp>
#include <zengine/kept.hpp>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <format>

namespace terminal {

namespace {
using zen::Kept;
constexpr std::size_t most_said = 2000;

std::filesystem::path file() { return Place::here().own() / "again.json"; }
std::wstring sign_of(unsigned long process) { return L"weaveros-again-" + std::to_wstring(process); }

/// This program's own words on its command line, but for those that brought it here.
std::wstring own_words() {
  int n = 0;
  wchar_t** all = ::CommandLineToArgvW(::GetCommandLineW(), &n);
  std::wstring out;
  for (int i = 1; all && i < n; ++i) {
    if (std::wstring(all[i]) == L"--again") ++i;
    else out += L" \"" + std::wstring(all[i]) + L"\"";
  }
  ::LocalFree(all);
  return out;
}
} // namespace

bool Carried::write() const {
  Kept::List rows, mine;
  for (std::size_t i = said.size() > most_said ? said.size() - most_said : 0; i < said.size(); ++i) {
    Kept row(Kept::Map{});
    row["by"] = std::int64_t(said[i].by), row["who"] = said[i].who, row["words"] = said[i].words;
    rows.push_back(std::move(row));
  }
  for (const std::string& each : own) mine.emplace_back(each);
  Kept all(Kept::Map{});
  all["said"] = std::move(rows), all["own"] = std::move(mine), all["line"] = line, all["next_label"] = next_label;
  all["follows"] = follows, all["follows_from"] = follows_from, all["x"] = x, all["y"] = y;
  return write_whole(file(), all.to_text());
}

bool Carried::read(Carried* to) {
  const auto text = living::read_file(file());
  const auto all = text ? Kept::from_text(*text) : std::nullopt;
  const Kept* rows = all ? all->find("said") : nullptr;
  if (!rows || !rows->list()) return false;
  const auto words = [](const Kept& in, const char* name) {
    const Kept* v = in.find(name);
    return v && v->as_text() ? *v->as_text() : std::string{};
  };
  const auto number = [](const Kept& in, const char* name, std::int64_t otherwise) {
    const Kept* v = in.find(name);
    return v ? v->as_whole().value_or(otherwise) : otherwise;
  };
  Carried c;
  for (const Kept& row : *rows->list())
    c.said.push_back({Said::By(std::clamp<std::int64_t>(number(row, "by", 0), 0, std::int64_t(Said::By::Trouble))), words(row, "who"), words(row, "words")});
  if (const Kept* mine = all->find("own"); mine && mine->list())
    for (const Kept& each : *mine->list())
      if (each.as_text()) c.own.push_back(*each.as_text());
  c.line = words(*all, "line"), c.next_label = number(*all, "next_label", 0);
  c.follows = words(*all, "follows"), c.follows_from = number(*all, "follows_from", -1);
  c.x = number(*all, "x", 0), c.y = number(*all, "y", 0);
  *to = std::move(c);
  return true;
}

void Carried::forget() {
  std::error_code none;
  std::filesystem::remove(file(), none);
}

// ---- the one that is to come ----

Next::Next(double after) : _until(::GetTickCount64() + ULONGLONG(after * 1000)) {
  const unsigned long me = ::GetCurrentProcessId();
  _up = ::CreateEventW(nullptr, TRUE, FALSE, sign_of(me).c_str());
  wchar_t path[4096] = {};
  ::GetModuleFileNameW(nullptr, path, 4096); // where this one was started from, also when it was put aside since
  std::wstring line = L"\"" + std::wstring(path) + L"\"" + own_words() + L" --again " + std::to_wstring(me);
  STARTUPINFOW how{sizeof how};
  PROCESS_INFORMATION made{};
  if (!::CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &how, &made)) {
    _why = std::format("Windows would not start it: error {}", ::GetLastError());
    return;
  }
  ::AllowSetForegroundWindow(made.dwProcessId);
  ::CloseHandle(made.hThread);
  _process = made.hProcess;
}

Next::~Next() {
  if (_process && !_came) ::TerminateProcess(_process, 1);
  if (_process) ::CloseHandle(_process);
  if (_up) ::CloseHandle(_up);
}

Next::Is Next::look() {
  if (!_why.empty()) return Is::Failed;
  if (_came || ::WaitForSingleObject(_up, 0) == WAIT_OBJECT_0) return _came = true, Is::Up;
  if (::WaitForSingleObject(_process, 0) == WAIT_OBJECT_0) {
    DWORD code = 0;
    ::GetExitCodeProcess(_process, &code);
    return _why = std::format("it ended with {}", std::int64_t(std::int32_t(code))), Is::Failed;
  }
  if (::GetTickCount64() > _until) return _why = "it did not come up in time", Is::Failed;
  return Is::Opening;
}

// ---- the one before ----

Before::Before(unsigned long process) : _process(::OpenProcess(SYNCHRONIZE, FALSE, process)), _id(process) {}
Before::~Before() {
  if (_process) ::CloseHandle(_process);
}
void Before::i_am_up() {
  _until = ::GetTickCount64() + 5000;
  if (const HANDLE up = ::OpenEventW(EVENT_MODIFY_STATE, FALSE, sign_of(_id).c_str())) ::SetEvent(up), ::CloseHandle(up);
}
bool Before::gone() { return !_process || ::WaitForSingleObject(_process, 0) == WAIT_OBJECT_0 || (_until && ::GetTickCount64() > _until); }

} // namespace terminal
