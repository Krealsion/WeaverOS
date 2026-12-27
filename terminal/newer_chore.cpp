#include "newer_chore.hpp"
#include "line_words.hpp"
#include "newer.hpp"
#include "place.hpp"

#include <places.hpp>

#include <zen/content_id.hpp>
#include <zengine/kept.hpp>
#include <zengine/assets.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <format>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace terminal {

namespace {
namespace fs = std::filesystem;
namespace places = living::places;
using zen::detail::path_of;
using zen::detail::utf8;
using zen::Kept;

void say(const std::string& words) { std::printf("%s\n", words.c_str()), std::fflush(stdout); }
void say_row(const Kept& row) {
  std::string all = row.to_text();
  std::ranges::replace(all, '\n', ' '); // none stands inside of its words
  say(all);
}

std::string around(const char* name) {
#if defined(_WIN32)
  char out[1024];
  const DWORD n = ::GetEnvironmentVariableA(name, out, sizeof out);
  return n > 0 && n < sizeof out ? std::string(out, n) : std::string{};
#else
  const char* value = std::getenv(name);
  return value ? value : "";
#endif
}
/// A check has a server on this PC in GitHub's place (places::GitHub), and it is asked of nobody else.
places::GitHub github() {
  return places::GitHub(Place::here().told.empty() ? std::string{} : around("WEAVEROS_CHECK_GITHUB"));
}

/// The installer that this one came by, or none: from the .zip, or on Linux.
enum class Kind { Setup, Builder, None };
Kind kind() {
#if defined(_WIN32)
  const fs::path& here = Place::here().source;
  std::error_code none;
  const bool installed = std::ranges::any_of(fs::directory_iterator(here, none), [](const fs::directory_entry& e) {
    const std::string name = small(utf8(e.path().filename()));
    return name.starts_with("unins") && name.ends_with(".exe");
  });
  return !installed ? Kind::None : fs::exists(here / "source" / "WeaverOS", none) ? Kind::Builder : Kind::Setup;
#else
  return Kind::None;
#endif
}
/// What its file is called there, at its end. One that is not put in from here is looked at for its version alone.
const char* ends(Kind k) {
#if defined(_WIN32)
  return k == Kind::Setup ? "windows-x64-setup.exe" : k == Kind::Builder ? "windows-x64-builder-setup.exe" : "windows-x64.zip";
#else
  return (void)k, "linux-x64.tar.gz";
#endif
}

const std::string not_known = "WeaverOS could not find out whose page that is now. ";
std::string by_hand() {
  const std::string page = places::shown(places::weaveros_repo) + "/releases";
#if defined(_WIN32)
  return "this WeaverOS came out of a .zip, and is not put in from here. The newer one is at " + page;
#else
  return "on Linux it is put in as this one was. The newer one is at " + page;
#endif
}
} // namespace

int newer_look(bool only_whether) {
  if (!only_whether) {
    Kept here(Kept::Map{});
    here["place"] = "here", here["commit"] = WEAVEROS_VERSION;
    say_row(here);
  }
  const Kind k = kind();
  std::string why, unsaid, notes;
  const auto r = github().newest_weaveros(ends(k), WEAVEROS_VERSION, {}, &why, &unsaid, only_whether ? nullptr : &notes);
  Kept row(Kept::Map{});
  row["place"] = "web", row["name"] = "GitHub";
  if (!r) {
    if (only_whether) return 0;
    row["state"] = "trouble", row["words"] = why;
    return say_row(row), 0;
  }
  row["commit"] = r->sha256, row["version"] = r->version;
  if (!places::later(r->version, WEAVEROS_VERSION)) {
    if (only_whether) return 0;
    row["state"] = "same", row["words"] = "you have the newest there is";
    return say_row(row), 0;
  }
  Kept all(Kept::List{});
  for (const Newer::Said& each : changes_since(notes, [](const std::string& version) { return places::later(version, WEAVEROS_VERSION); })) all.push(Kept::List{Kept(each.head ? "head" : ""), Kept(each.words), Kept(each.whole)});
  row["state"] = "newer", row["new"] = std::move(all), row["words"] = "WeaverOS " + r->version, row["why_not"] = k == Kind::None ? by_hand() : std::string{};
  row["whose"] = unsaid.empty() ? unsaid : not_known + unsaid + ". So it cannot say whether this is from the account that WeaverOS is from.";
  return say_row(row), 0;
}

int newer_take(const std::string& version, const std::string& sum) {
  const auto no = [](const std::string& words) { return say("Nothing was changed: " + words + (words.ends_with('.') ? "" : ".")), 1; };
  const Kind k = kind();
  if (k == Kind::None) return no(by_hand());
  const places::GitHub there = github();
  std::string why, unsaid;
  say("::now asking GitHub for the newest WeaverOS");
  const auto r = there.newest_weaveros(ends(k), WEAVEROS_VERSION, {}, &why, &unsaid);
  if (!r) return no(why);
  // One that was shown is known by its sum. Whose page that was stood there with it, or that this is not known, and then the yes was to that.
  if (!unsaid.empty() && version.empty()) return no(not_known + unsaid + ". `update` shows what lies there, and asks you");
  if (!version.empty() && (r->version != version || r->sha256 != sum)) return no("what lies there is another than you saw. `update` looks again");
  if (!places::later(r->version, WEAVEROS_VERSION)) return no("you have the newest there is, " WEAVEROS_VERSION);
  const fs::path folder = Place::here().data / "newer", file = folder / path_of(r->file);
  std::error_code none;
  fs::remove_all(folder, none), fs::create_directories(folder, none); // what an earlier one left, that did not come to its end
  auto said = std::chrono::steady_clock::time_point{};
  const bool came = there.fetch(*r, file, {}, [&](std::uint64_t bytes) {
    if (const auto now = std::chrono::steady_clock::now(); now - said > std::chrono::milliseconds(500)) said = now, say(std::format("::now fetching WeaverOS {}: {} MB so far", r->version, bytes / 1000000));
  }, &why);
  if (!came) return fs::remove_all(folder, none), no(why);
#if defined(_WIN32)
  // Held, so that nobody writes into it from here on: what is run are the bytes whose sum is right.
  const HANDLE held = ::CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
  const std::string is = held == INVALID_HANDLE_VALUE ? "" : loom::file_content_id_or_empty(utf8(file));
  if (is.empty() || !r->sha256.starts_with(is)) {
    if (held != INVALID_HANDLE_VALUE) ::CloseHandle(held);
    return fs::remove_all(folder, none), no("what was fetched is gone, or is another by now. A virus scanner may have taken it");
  }
  say(std::format("::now putting WeaverOS {} into its place", r->version));
  const fs::path log = Place::here().own() / "installer.txt";
  std::wstring line = L"\"" + file.wstring() + L"\" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP- /LOG=\"" + log.wstring() + L"\"";
  STARTUPINFOW how{};
  how.cb = sizeof how;
  PROCESS_INFORMATION made{};
  const BOOL ok = ::CreateProcessW(file.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(), &how, &made);
  const DWORD error = ok ? 0 : ::GetLastError();
  DWORD code = 1;
  if (ok) ::WaitForSingleObject(made.hProcess, INFINITE), ::GetExitCodeProcess(made.hProcess, &code), ::CloseHandle(made.hThread), ::CloseHandle(made.hProcess);
  ::CloseHandle(held);
  fs::remove_all(folder, none);
  if (!ok) return no(std::format("the installer could not be started: Windows' error {}", error));
  if (code != 0) return say(std::format("The installer did not come to its end (it says {}). What you have goes on, and {} says what it did.", code, utf8(log))), 1;
#endif
  return say("WeaverOS " + r->version + " is in its place."), 0;
}

} // namespace terminal
