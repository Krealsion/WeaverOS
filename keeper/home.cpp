#include "home.hpp"
#include "names.hpp"

#include <small.hpp>
#include <zengine/kept.hpp>

#include <door.hpp>
#include <secret.hpp>

#include <algorithm>
#include <chrono>
#include <ctime>
#include <format>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>
#include <thread>

namespace keeper {

using living::keeper_program;
using living::library_end;
using living::local_time;
using living::path_of;
using living::read_file;
using living::same_name;
using living::session_core;
using living::session_parts;
using living::session_program;
using living::utf8;
using living::write_file;
using zen::Kept;

namespace {

constexpr const char* python_keeper = "keeper.py"; ///< the one before this: a home may still be kept by it

std::string text_at(const Kept& row, const char* name) {
  const Kept* v = row.find(name);
  return v && v->as_text() ? *v->as_text() : v && v->as_whole() ? std::to_string(*v->as_whole()) : std::string{};
}
Kept read_kept(const fs::path& file) {
  const auto text = read_file(file);
  return text ? Kept::from_text(*text).value_or(Kept{}) : Kept{};
}
unsigned long number(const std::string& s) { return std::strtoul(s.c_str(), nullptr, 10); }

bool good_name(const std::string& s) {
  return !s.empty() && s.size() <= 60 && !same_name(s, "all") && !same_name(s, "root") && std::ranges::all_of(s, [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; });
}
constexpr const char* name_rule = "a guest's name is letters, digits, - and _ (and not `all` or `root`)";

/// Tried for a while: what has just run may be held a moment longer.
bool moved(const fs::path& from, const fs::path& to, std::string* why) {
  std::error_code bad;
  for (int tries = 0; tries < 20; ++tries) {
    fs::rename(from, to, bad);
    if (!bad) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(250));
  }
  *why = bad.message();
  return false;
}

/// Whether this process began at about the time that is written there by the clock on the wall. A process is known by more
/// than its number, which any other may have been given since, after a restart of the machine above all. `anywhere`: the
/// clock may have been put to another country's time since, or to summer's.
bool began_about(const Process& p, const std::string& written, bool anywhere) {
  std::tm tm{};
  std::istringstream in(written);
  in >> std::get_time(&tm, "%Y-%m-%d %H:%M:%S");
  const std::int64_t began = p.began_at();
  if (in.fail() || began == 0) return false;
  tm.tm_isdst = -1;
  std::int64_t late = std::int64_t(std::mktime(&tm)) - began; // it writes that as soon as it runs, on a busy machine too
  if (anywhere) late = ((late + 5) % 900 + 900) % 900 - 5;     // each country's clock differs by quarters of an hour
  return late >= -5 && late <= 120;
}

/// A keeper that is keeping this home now: its number and since when.
struct Keeping {
  unsigned long id = 0;
  std::string since;
};
std::optional<Keeping> keeping(const fs::path& home) {
  const Kept k = read_kept(home / "keeper.json");
  const unsigned long id = number(text_at(k, "pid"));
  if (id == 0) return {};
  const Process p(id);
  const std::string program = p.alive() ? p.program() : "";
  // One that runs while a newer keeper is put into the home has another name since (`install`), and is the keeper still.
  // One from before this wrote no more than the time on the wall, and may be the script it once was.
  const std::string began = text_at(k, "began"), started = text_at(k, "started");
  const bool ours = program.starts_with("weaveros-keeper"), script = began.empty() && program.starts_with("python");
  if ((!ours && !script) || (began.empty() ? !began_about(p, started, false) : p.began() != began)) return {};
  return Keeping{id, started};
}

/// The keeper's program: among the parts of the terminal that asks, or it is itself that.
fs::path keeper_here() {
  const fs::path here = own_program();
  return same_name(utf8(here.filename()), keeper_program) ? here : here.parent_path() / "parts" / keeper_program;
}

} // namespace

std::optional<Process> running_session(const fs::path& home) {
  const Kept door = read_kept(home / "door.json");
  const unsigned long id = number(text_at(door, "pid"));
  if (id == 0) return {};
  Process p(id);
  // Another home's session may have been given that number since. This one's holds the home, which no other does; and it
  // began when it says, for one that has only just taken the home has not written its own number yet.
  if (!p.alive() || p.program() != session_program || !held(home / "session.lock") || !began_about(p, text_at(door, "started"), true)) return {};
  return p;
}

void say(const fs::path& home, const std::string& words) {
  const std::string line = local_time() + " " + words + "\n";
  std::ofstream(home / "keeper.log", std::ios::binary | std::ios::app) << line;
  std::fputs(line.c_str(), stdout), std::fflush(stdout);
}

// ---- the program ----

bool may_be_home(const fs::path& home) {
  std::error_code bad;
  return !fs::exists(home, bad) || fs::is_empty(home, bad) || fs::exists(home / "guests.json", bad) || fs::exists(home / python_keeper, bad) || fs::exists(home / keeper_program, bad);
}

Done install(const fs::path& home, const fs::path& from) {
  if (!may_be_home(home)) return {1, "keeper: " + utf8(home) + " holds something, and is no session's home: name another folder"};
  std::error_code bad;
  if (!fs::is_regular_file(from / session_program, bad)) return {2, "keeper: there is no " + std::string(session_program) + " in " + utf8(from)};
  fs::create_directories(home, bad);
  const bool first = !fs::is_regular_file(home / "program" / session_program, bad);
  // Whole, or not there: a keeper that starts the session meanwhile, or after a disk was full, takes what is in `next`.
  const fs::path into = home / (first ? "program" : "next"), making = home / "program.new";
  fs::remove_all(making, bad);
  fs::create_directories(making, bad);
  for (const char* part : session_parts) {
    if (!fs::is_regular_file(from / part, bad)) continue;
    fs::copy_file(from / part, making / part, fs::copy_options::overwrite_existing, bad);
    if (bad) {
      const std::string why = bad.message();
      fs::remove_all(making, bad);
      return {1, "keeper: " + utf8(from / part) + " could not be copied into " + utf8(home) + ": " + why + ". What was there is there still"};
    }
  }
  fs::remove_all(into, bad);
  if (std::string why; !moved(making, into, &why)) return {1, "keeper: " + utf8(making) + " could not take the place of " + utf8(into) + ": " + why};
  // What the program that runs never had is put beside it at once: the new core may want it before the next start.
  for (const char* part : session_parts)
    if (std::error_code kept; !first && fs::is_regular_file(into / part, kept) && !fs::exists(home / "program" / part, kept)) {
      fs::copy_file(into / part, home / "program" / part, kept);
      if (kept) fs::remove(home / "program" / part, bad);
    }
  // The keeper as well, so that it runs from the home. One that runs there now may be renamed, and goes on.
  if (const fs::path mine = keeper_here(), its = home / keeper_program; !fs::equivalent(mine, its, bad)) {
    if (!fs::is_regular_file(mine, bad)) return {1, "keeper: there is no " + utf8(mine)};
    for (const auto& old : fs::directory_iterator(home, bad))
      if (utf8(old.path().filename()).starts_with("weaveros-keeper.before-")) fs::remove(old.path(), bad);
    fs::remove(its, bad);
    if (fs::exists(its, bad)) fs::rename(its, home / std::format("weaveros-keeper.before-{}" LIVING_PROGRAM, std::chrono::steady_clock::now().time_since_epoch().count()), bad);
    fs::copy_file(mine, its, fs::copy_options::overwrite_existing, bad);
    if (bad) return {1, "keeper: the keeper could not be copied into " + utf8(home) + ": " + bad.message()};
  }
  return {0, "installed into " + utf8(into) + (first ? "" : "; it is put in place the next time the session starts")};
}

Done core(const fs::path& home, const fs::path& from) {
  std::error_code bad;
  const fs::path built = from / session_core, cores = home / "cores";
  if (!fs::is_regular_file(built, bad)) return {2, "keeper: there is no " + std::string(session_core) + " in " + utf8(from)};
  fs::create_directories(cores, bad);
  std::set<fs::path> old;
  for (const auto& each : fs::directory_iterator(cores, bad))
    if (utf8(each.path().filename()).starts_with("asked-")) old.insert(each.path());
  while (old.size() > 2) fs::remove(*old.begin(), bad), old.erase(old.begin());
  std::string at = local_time();
  std::erase_if(at, [](char c) { return c == '-' || c == ':'; });
  std::ranges::replace(at, ' ', '-');
  const fs::path kept = cores / ("asked-" + at + library_end);
  fs::copy_file(built, kept, fs::copy_options::overwrite_existing, bad);
  return bad ? Done{1, "keeper: the core could not be kept: " + bad.message()} : Done{0, utf8(kept)};
}

bool put_new_program_in_place(const fs::path& home) {
  const fs::path next = home / "next", program = home / "program", before = home / "program.previous";
  std::error_code bad;
  if (!fs::is_regular_file(next / session_program, bad)) return false;
  std::string why;
  bool ok = true;
  if (fs::is_directory(program, bad)) fs::remove_all(before, bad), ok = moved(program, before, &why);
  if (ok && !(ok = moved(next, program, &why))) {
    std::string ignored;
    (void)moved(before, program, &ignored); // the one before goes on
  }
  if (!ok) {
    say(home, "the new program could not be put in place, so the one before runs on; it is tried again at the next start: " + why + " (is something open in " + utf8(program) + "?)");
    return false;
  }
  say(home, "a new session program is in place; the one before it is in program.previous");
  return true;
}

bool put_previous_back(const fs::path& home) {
  const fs::path program = home / "program", before = home / "program.previous", refused = home / "program.refused";
  std::error_code bad;
  if (!fs::is_regular_file(before / session_program, bad)) return false;
  fs::remove_all(refused, bad);
  std::string why;
  if (!moved(program, refused, &why) || !moved(before, program, &why)) return say(home, "the program before could not be put back: " + why), false;
  say(home, "the new program could not stay up three times running; it is set aside in program.refused, and the one before it is back");
  return true;
}

// ---- the keeper ----

Done start(const fs::path& home) {
  std::error_code bad;
  std::string words;
  if (fs::remove(home / "keeper.stop", bad)) words = "keeper.stop is taken back\n";
  if (const auto k = keeping(home)) return {0, std::format("{}a keeper is already keeping {} (pid {}, since {})", words, utf8(home), k->id, k->since)};
  const fs::path program = home / keeper_program;
  if (!fs::is_regular_file(program, bad)) return {2, "keeper: install first, so the keeper runs from the home's own copy"};
  std::string why;
  const unsigned long id = started_apart(program, {"run", "--home", utf8(home)}, home, &why);
  if (id == 0) return {1, "keeper: it could not be started apart: " + why};
  return {0, std::format("{}the keeper is started apart (pid {}); it writes to {}", words, id, utf8(home / "keeper.log"))};
}

bool is_kept(const fs::path& home) { return keeping(home).has_value(); }

Done status(const fs::path& home) {
  const auto k = keeping(home);
  std::string out = k ? std::format("keeper: pid {}, since {}", k->id, k->since) : "keeper: not running";
  const auto s = running_session(home);
  out += s ? std::format("\nsession: pid {}", s->id()) : "\nsession: not running";
  std::error_code bad;
  if (fs::exists(home / "keeper.stop", bad)) out += "\nkeeper.stop is there: the session is not started again when it ends";
  std::vector<std::string> lines;
  std::ifstream log(home / "keeper.log", std::ios::binary);
  for (std::string line; std::getline(log, line);) {
    lines.push_back(line);
    if (lines.size() > 5) lines.erase(lines.begin());
  }
  for (const std::string& line : lines) out += "\n  " + line;
  return {0, out};
}

Done stop(const fs::path& home) {
  std::error_code bad;
  if (!fs::is_directory(home, bad)) return {0, "there is no session's home at " + utf8(home) + ", so nothing runs there"};
  if (!write_file(home / "keeper.stop", "asked " + local_time() + "\n")) return {1, "keeper: keeper.stop could not be written into " + utf8(home)};
  return {0, "the keeper will not start the session again, and ends when the session ends"};
}

// ---- who may come in ----

namespace {
/// The guests file as it is; false, and why, when it is there and is none.
bool read_guests(const fs::path& file, Kept* guests, std::string* why) {
  const auto text = read_file(file);
  auto all = text ? Kept::from_text(*text) : std::nullopt;
  const Kept* rows = all ? all->find("guests") : nullptr;
  if (!rows || !rows->list() || !std::ranges::all_of(*rows->list(), [](const Kept& g) { return g.map() != nullptr; }))
    return *why = utf8(file) + " could not be read: " + (text ? "it is no guests file" : "it is not there"), false;
  *guests = std::move(*all);
  return true;
}
Kept* guest_called(Kept& guests, const std::string& name) {
  for (Kept& g : *guests.find("guests")->list())
    if (same_name(text_at(g, "name"), name)) return &g;
  return nullptr;
}
void take_out(Kept& row, const char* name) {
  std::erase_if(*row.map(), [&](const auto& each) { return each.first == name; });
}
} // namespace

Done add(const fs::path& home, const Guest& guest) {
  if (!good_name(guest.name)) return {1, std::string("weaveros: ") + name_rule};
  const fs::path file = home / "guests.json";
  std::error_code bad;
  Kept all;
  std::string why, words;
  if (!fs::exists(file, bad)) {
    all["listen"] = std::to_string(guest.listen ? guest.listen : free_port(7766));
    all["guests"] = Kept(Kept::List{});
    fs::create_directories(home, bad);
  } else if (!read_guests(file, &all, &why)) return {1, "weaveros: " + why};
  const auto wrote = [&](std::string said) { return write_file(file, all.to_text() + "\n") ? Done{0, words + said} : Done{1, "weaveros: " + utf8(file) + " could not be written"}; };

  if (!guest.was.empty() && guest.was != guest.name && !guest_called(all, guest.name))
    if (Kept* before = guest_called(all, guest.was); before && text_at(*before, "name") == guest.was) (*before)["name"] = guest.name, words = guest.was + " is called " + guest.name + " from now on\n";

  if (Kept* row = guest_called(all, guest.name)) {
    if (const std::string there = text_at(*row, "name"); there != guest.name) return {1, "weaveros: " + there + " is a guest already, and names that differ in case alone are one"};
    const Kept before = *row;
    if (guest.person) (*row)["person"] = true;
    std::set<std::string> readers(guest.readers.begin(), guest.readers.end());
    if (!guest.readers.empty()) {
      if (const Kept* had = row->find("readers"); had && had->list())
        for (const Kept& r : *had->list())
          if (r.as_text()) readers.insert(*r.as_text());
      Kept list(Kept::List{});
      for (const std::string& r : readers) list.push(r);
      (*row)["readers"] = std::move(list);
    }
    if (*row == before && words.empty()) return {0, guest.name + " is a guest already"};
    std::string by;
    for (const std::string& r : readers) by += (by.empty() ? "" : ", ") + r;
    return wrote(std::format("{} is {}a guest already{}", guest.name, guest.person ? "now a person here, and was " : "", by.empty() ? "" : "; their log is read by " + by + " too"));
  }
  Kept row(Kept::Map{});
  const std::string secret = living::secret::hex(living::secret::random_bytes(16));
  if (secret.empty()) return {1, "weaveros: " + std::string(system_name) + " gave no random letters for a secret"};
  row["name"] = guest.name, row["credential"] = secret;
  if (guest.person) {
    Kept list(Kept::List{});
    for (const std::string& r : std::set<std::string>(guest.readers.begin(), guest.readers.end())) list.push(r);
    row["person"] = true, row["readers"] = std::move(list);
  }
  all["guests"].push(std::move(row));
  return wrote(guest.name + " may come in, by the credential in " + utf8(file) + ", at once if the session is up");
}

Done pass(const fs::path& home, const std::string& name, std::string account, const std::string& tool) {
  if (!good_name(name)) return {1, std::string("weaveros: ") + name_rule};
  if (account.empty()) account = name;
  const fs::path file = home / "guests.json";
  Kept all;
  std::string why;
  if (!read_guests(file, &all, &why)) return {1, "weaveros: " + why + "; `add <your name>` makes it"};

  const std::string secret = living::secret::hex(living::secret::random_bytes(24)), print = living::secret::sha256(secret);
  if (secret.empty() || print.empty()) return {1, "weaveros: no pass was made: " + std::string(system_name) + " gave no random letters"};
  Kept* row = guest_called(all, name);
  if (!row) {
    Kept fresh(Kept::Map{});
    fresh["name"] = name;
    all["guests"].push(std::move(fresh));
    row = guest_called(all, name);
  }
  take_out(*row, "credential");
  (*row)["credential_sha256"] = print;
  const std::string called = text_at(*row, "name");
  Kept card(Kept::Map{});
  card["name"] = called, card["listen"] = "127.0.0.1:" + text_at(all, "listen"), card["credential"] = secret;
  // It cannot read this home, and has to know the session's door from another program's all the same (core/door).
  if (const auto shown = shown_to(account, home / "passes" / called, &why)) {
    card["door"] = utf8(*shown / "door.json");
    Kept door = read_kept(home / "door.json");
    if (const auto up = running_session(home); up && door.map()) { // the session does this at each of its starts
      if (const std::string began = living::began(up->id()); !began.empty()) door["began"] = began;
      if (!write_file(*shown / "door.json", door.to_text())) return {1, "weaveros: no pass was made: " + utf8(*shown / "door.json") + " could not be written"};
    }
  } else if (!why.empty()) return {1, "weaveros: no pass was made: " + why};
  const auto to = hand_to(account, home / "passes", name + ".json", card.to_text(), &why);
  if (!to) return {1, "weaveros: no pass was made: " + why};
  std::error_code bad;
  if (!write_file(file, all.to_text() + "\n")) return fs::remove(*to, bad), Done{1, "weaveros: " + utf8(file) + " could not be written"};
  return {0, called + " has a pass, for the " + system_name + " account '" + account + "' alone; what let it in before does no more\nIn that account, once:\n  " + tool + " take-pass \"" + utf8(*to) + "\""};
}

} // namespace keeper
