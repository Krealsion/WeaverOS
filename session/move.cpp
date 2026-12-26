// `move`: the folder of an application that is worked on goes elsewhere while it runs, and whoever has to know where it is is
// told. What runs is a copy in the session's home, so its window stays open all the while.
//
// Who asks for a thing by its name needs to be told nothing. Who keeps its path all the same is a holder, and stands in
// `holders` below: what it has of a folder, how it is told, and the file in which it is seen afterwards whether it was. That is
// looked at, and not asked of the holder. kit/checks/moves.py moves one of everything and looks for the old folder in every file
// there is, so whoever keeps a path somewhere new finds that out there, and joins the list.
//
// It is one rename, so the folder is at the one place or at the other. What was meant is written down before it, and a start of
// the session finishes what the power cut short (finish_move). Taking it back is the same move the other way.

#include "session.hpp"
#include "small.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <format>

namespace living {

using apps::size_words;

namespace {

constexpr double shown_for = 5 * 60 * 1000; ///< how long a plan counts as seen
constexpr std::size_t most_searched = 3000, most_rows = 5;

bool same_part(const fs::path& a, const fs::path& b) {
#if defined(_WIN32)
  return same_name(utf8(a), utf8(b));
#else
  return a == b;
#endif
}

/// Where `path` is once `from` is at `to`; nothing when it does not lie in it.
std::optional<fs::path> went(const fs::path& path, const fs::path& from, const fs::path& to) {
  if (path.empty() || from.empty()) return {};
  const fs::path whole = path.lexically_normal(), was = from.lexically_normal();
  auto at = whole.begin();
  for (auto each = was.begin(); each != was.end(); ++each, ++at) {
    if (each->empty()) break; // it ended with a stroke
    if (at == whole.end() || !same_part(*at, *each)) return {};
  }
  fs::path out = to;
  for (; at != whole.end(); ++at)
    if (!at->empty()) out /= *at;
  return out;
}

bool made_by_a_build(const fs::path& name) {
  const std::string n = utf8(name);
  return n.starts_with("build") || n.starts_with("cmake-build") || n == "pieces" || n == "Release" || n == "Debug" || n == "RelWithDebInfo" || n == "MinSizeRel";
}

/// The letters by which a path may stand in a text: with either stroke, and as JSON has it.
std::vector<std::string> as_texts(const fs::path& folder) {
  std::string back = utf8(folder), forth = back, twice;
  std::ranges::replace(back, '/', '\\'), std::ranges::replace(forth, '\\', '/');
  for (const char c : back) twice += c == '\\' ? "\\\\" : std::string(1, c);
#if defined(_WIN32)
  return {back, forth, twice};
#else
  return {forth};
#endif
}

/// The first row of a text that names the folder, from 1; 0 when none does. A longer name that begins alike is another.
int row_with(const std::string& text, const std::vector<std::string>& folder) {
  [[maybe_unused]] const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; };
  const auto same = [&](char x, char y) {
#if defined(_WIN32)
    return low(x) == low(y);
#else
    return x == y;
#endif
  };
  int row = 0;
  for (const std::string& f : folder)
    for (auto at = text.begin(); (at = std::search(at, text.end(), f.begin(), f.end(), same)) != text.end(); ++at) {
      const auto after = at + std::ptrdiff_t(f.size());
      if (after != text.end() && (std::isalnum(static_cast<unsigned char>(*after)) || *after == '-' || *after == '_' || static_cast<unsigned char>(*after) >= 0x80)) continue;
      const int here = 1 + int(std::count(text.begin(), at, '\n'));
      row = row == 0 ? here : std::min(row, here);
      break;
    }
  return row;
}

/// WeaverOS's folder for this person, as far as this session knows it: never the usual one for a session that is not there.
fs::path data_of(const fs::path& home) {
  if (const char* said = std::getenv("WEAVEROS_DATA"); said && *said) return path_of(said);
  return home.filename() == "session" ? home.parent_path() : fs::path();
}

/// What `push` finds repositories by (kit/git/repos.py): `folders`, which are looked through, and `repositories`. How many
/// rows of it lie in the folder; with `to` they are told, and -1 says that it could not be written.
int repositories(const fs::path& home, const fs::path& from, const fs::path& to = {}) {
  const fs::path data = data_of(home), file = data / "git" / "repositories.json";
  const auto text = data.empty() ? std::nullopt : read_file(file);
  auto all = text ? zen::Kept::from_text(*text) : std::nullopt;
  int n = 0;
  if (!all || !all->map()) return 0;
  for (const char* key : {"folders", "repositories"}) {
    const zen::Kept* rows = all->find(key);
    if (!rows || !rows->list()) continue;
    zen::Kept::List now;
    for (const zen::Kept& row : *rows->list()) {
      const auto there = row.as_text() ? went(path_of(*row.as_text()), from, to.empty() ? from : to) : std::nullopt;
      n += there ? 1 : 0;
      now.push_back(there ? zen::Kept(utf8(*there)) : row);
    }
    (*all)[key] = zen::Kept(std::move(now));
  }
  return n == 0 || to.empty() || write_file(file, all->to_text() + "\n") ? n : -1;
}

// ---- what Claude Code keeps by a folder's place ----
//
// Those files are not ours: they are read, for the person, and what to type is said, whole. Nothing here writes into them.

/// As it is typed after a program's name, in PowerShell or in a shell of Linux's.
std::string typed(const std::string& word) {
  const bool plain = !word.empty() && std::ranges::all_of(word, [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || std::string_view("_-+=:,./\\@%").contains(c); });
#if !defined(_WIN32)
  if (plain && !word.contains('\\')) return word;
#else
  if (plain) return word;
#endif
  std::string out = "'";
  for (const char c : word) {
#if defined(_WIN32)
    out += c == '\'' ? "''" : std::string(1, c);
#else
    out += c == '\'' ? "'\\''" : std::string(1, c);
#endif
  }
  return out + "'";
}

struct Claude {
  fs::path folder, file; ///< `.claude` and `.claude.json`
  static Claude here() {
#if defined(_WIN32)
    const char* own = std::getenv("USERPROFILE");
#else
    const char* own = std::getenv("HOME");
#endif
    if (const char* said = std::getenv("CLAUDE_CONFIG_DIR"); said && *said) return {path_of(said), path_of(said) / ".claude.json"};
    return own && *own ? Claude{path_of(own) / ".claude", path_of(own) / ".claude.json"} : Claude{};
  }
  /// Where it puts what it remembers of a folder.
  fs::path of(const fs::path& place) const {
    std::string name = utf8(place);
    for (char& c : name)
      if (!std::isalnum(static_cast<unsigned char>(c))) c = '-';
    return folder / "projects" / name;
  }
};

/// The line that adds a server of Claude's again, with the old folder's new place in it; nothing for one that is written in a
/// way that is not known here. What stands in its surroundings may be a secret, and is named without its value.
std::string added_again(const std::string& name, const zen::Kept& server, const std::string& scope, const fs::path& from, const fs::path& to, bool* names_it) {
  const auto word = [&](const zen::Kept* k) { return k && k->as_text() ? *k->as_text() : std::string{}; };
  const std::vector<std::string> old = as_texts(from);
  const auto now = [&](const std::string& each) {
    if (row_with(each, old) == 0) return each;
    *names_it = true;
    if (const auto there = went(path_of(each), from, to)) return utf8(*there);
    return each;
  };
  std::string line = "claude mcp add --scope " + scope;
  for (const char* key : {"env", "headers"})
    if (const zen::Kept* all = server.find(key); all && all->map())
      for (const auto& [each, value] : *all->map()) {
        if (value.as_text()) (void)now(*value.as_text());
        line += (key == std::string("env") ? " -e " : " --header ") + typed(each + (key == std::string("env") ? "=..." : ": ..."));
      }
  if (const std::string url = word(server.find("url")); !url.empty()) return line + " --transport " + typed(word(server.find("type"))) + " " + typed(name) + " " + typed(url);
  const std::string command = word(server.find("command"));
  if (command.empty()) return {};
  line += " " + typed(name) + " -- " + typed(now(command));
  if (const zen::Kept* args = server.find("args"); args && args->list())
    for (const zen::Kept& each : *args->list()) line += " " + typed(now(word(&each)));
  return line;
}

/// Each thing that Claude Code keeps by that folder's place, as a row that says what to type.
std::vector<std::string> claudes(const fs::path& from, const fs::path& to) {
  const Claude its = Claude::here();
  std::vector<std::string> out;
  if (its.folder.empty()) return out;
  std::error_code none;
#if defined(_WIN32)
  constexpr const char *shell = "In PowerShell", *moves = "Move-Item -LiteralPath ";
#else
  constexpr const char *shell = "In a shell", *moves = "mv ";
#endif
  const auto remembered = [&](const fs::path& was, const fs::path& is) {
    if (!fs::is_directory(its.of(was), none)) return;
    out.push_back(std::format("  yours      what Claude Code remembers of {}. {}, before you start it in the new one: {}{} {}", was == from ? "this folder" : utf8(was), shell, moves, typed(utf8(its.of(was))), typed(utf8(its.of(is)))));
  };
  const auto text = read_file(its.file);
  const auto all = text ? zen::Kept::from_text(*text) : std::nullopt;
  if (text && !all && row_with(*text, as_texts(from))) out.push_back("  yours      " + utf8(its.file) + " names the old folder, and could not be read here");
  bool said = false;
  const auto servers = [&](const zen::Kept* of, const std::string& scope, const fs::path& place, bool moved) {
    if (!of || !of->map()) return;
    for (const auto& [name, server] : *of->map()) {
      bool names_it = false;
      const std::string line = added_again(name, server, scope, from, to, &names_it);
      if (line.empty() || (!moved && !names_it)) continue;
      const std::string with = line.contains("=...") || line.contains(": ...") ? ", with what is left out here, which may be secret and stands in " + utf8(its.file) : "";
      out.push_back(std::format("  yours      Claude Code's server '{}'{}. In {}{}: {}{}", name, moved ? "" : ", which runs from the old folder", scope == "user" ? "any folder" : utf8(place), with, moved ? "" : "claude mcp remove --scope " + scope + " " + typed(name) + "; ", line));
    }
  };
  if (all)
    if (const zen::Kept* folders = all->find("projects"); folders && folders->map())
      for (const auto& [folder, entry] : *folders->map()) {
        const fs::path was = path_of(folder).lexically_normal();
        const auto is = went(was, from, to);
        if (is) said = said || went(from, was, was).has_value(), remembered(went(from, was, was) ? from : was, *is);
        servers(entry.find("mcpServers"), "local", is ? *is : was, is.has_value());
      }
  if (!said) remembered(from, to);
  if (all) servers(all->find("mcpServers"), "user", {}, false);
  for (const char* each : {"settings.json", "settings.local.json", "CLAUDE.md"})
    if (const auto own = read_file(its.folder / each))
      if (const int row = row_with(*own, as_texts(from))) out.push_back(std::format("  yours      {}, row {}: {} is {} now", utf8(its.folder / each), row, utf8(from), utf8(to)));
  return out;
}

} // namespace

/// What would be done, and what is found of it on a thread, as a folder may hold a great deal.
struct Session::Moving {
  std::string name; ///< as it is written
  fs::path from, real, to; ///< `real`: from, with no link on the way
  bool there = false;      ///< somebody moved it already, and nobody was told
  std::string stays;       ///< what becomes of what runs, in a sentence
  std::vector<std::string> also; ///< who else lies in the folder
  std::vector<std::string> rows; ///< whom it concerns
  // found on the thread
  std::uintmax_t files = 0, bytes = 0;
  bool built = false;
  std::vector<std::string> theirs;
  bool person = false; ///< whoever asks may read what stands in the person's own files
  bool native = false; ///< it may have files open that nobody here knows of

  void look(std::stop_token stop);
  std::string first() const {
    if (there) return std::format("{} is at {} already, and nobody was told. It was at {}. {}", name, utf8(to), utf8(from), stays);
    return std::format("{} goes from {} to {}: {} file{}, {}. {}", name, utf8(from), utf8(to), files, files == 1 ? "" : "s", size_words(bytes), stays);
  }
  std::vector<std::string> all() const {
    std::vector<std::string> out = rows;
    if (built) out.push_back("  by itself  make, which builds it anew the next time");
    out.insert(out.end(), theirs.begin(), theirs.end());
    out.push_back(std::string("  not known  scripts and shortcuts of your own elsewhere that name the old folder") + (native ? "; and what it opened by itself, as it is native" : ""));
    return out;
  }
  /// By which a plan is known as the one that was shown. Not how many files it has: those come and go while one works.
  std::string mark() const {
    std::string out = name + "\n" + utf8(from) + "\n" + utf8(to) + "\n";
    for (const std::string& row : all()) out += row + "\n";
    return out;
  }
};

void Session::Moving::look(std::stop_token stop) {
  std::error_code bad;
  const fs::path at = there ? to : from;
  const std::vector<std::string> old = as_texts(from);
  std::size_t searched = 0;
  for (fs::recursive_directory_iterator each(at, fs::directory_options::skip_permission_denied, bad), end; !bad && each != end && !stop.stop_requested(); each.increment(bad)) {
    std::error_code none;
    if (each->is_directory(none)) continue;
    const std::uintmax_t size = each->file_size(none);
    ++files, bytes += none ? 0 : size;
    const fs::path inside = each->path().lexically_relative(at);
    if (each.depth() == 1 && inside.filename() == "CMakeCache.txt") built = true;
    const std::string top = utf8(*inside.begin());
    if (made_by_a_build(top) || top == ".git" || top == "stands-on" || top == "node_modules" || none || size > 256 * 1024 || ++searched > most_searched || theirs.size() >= most_rows) continue;
    if (const auto text = read_file(each->path()); text && text->find('\0') == std::string::npos)
      if (const int row = row_with(*text, old)) theirs.push_back(std::format("  yours      {} in it names the old folder, in row {}", utf8(inside), row));
  }
  // Another working folder of git's knows this one by its place, and the other way round.
  if (fs::is_regular_file(at / ".git", bad) || (fs::is_directory(at / ".git" / "worktrees", bad) && !fs::is_empty(at / ".git" / "worktrees", bad)))
    theirs.push_back("  yours      git, which has another working folder of it: `git worktree repair <that folder>` in this one, once");
  // What a server of Claude's is started with is the person's to read, and no agent's.
  if (std::vector<std::string> found = claudes(from, to); person) theirs.insert(theirs.end(), found.begin(), found.end());
  else if (!found.empty()) theirs.push_back("  yours      Claude Code, which keeps something by this folder's place: a person who asks is shown what to type");
}

// ---- the holders ----

/// One that keeps the path of what lies in a folder. A move is told to those that `finds` has a row for.
struct Session::Holder {
  const char* called;
  bool needed; ///< without it the application does not run on and come back, so the whole move is taken back when it cannot be told
  /// Its row in the plan; empty when it has something of it that no person needs to read about; nothing when it has none.
  std::optional<std::string> (*finds)(Session& s, const Moving& m);
  bool (*tells)(Session& s, const Moving& m);
  fs::path (*file)(const Session& s, const Moving& m); ///< where it is looked for the old folder afterwards
};

const std::vector<Session::Holder>& Session::holders() {
  static const std::vector<Holder> all{
      {"the session", true,
       [](Session&, const Moving& m) -> std::optional<std::string> {
         std::string others;
         for (const std::string& each : m.also) others += (others.empty() ? ", also of " : ", ") + each;
         return "the session: where its library and its files are, and what comes back after a restart" + others;
       },
       [](Session& s, const Moving& m) {
         s.files_went(m.from, m.real, m.to);
         s.before_change();
         return s._brought_back ? s.remember_pieces() : s.rows_went(m.from, m.to); // as the session begins nothing runs yet
       },
       [](const Session& s, const Moving&) { return s._options.home / "pieces.json"; }},
      {"the yes for its files", true,
       [](Session& s, const Moving& m) -> std::optional<std::string> {
         const bool any = std::ranges::any_of(s._folders, [&](const auto& f) { return went(path_of(f.second), m.from, m.to) || went(path_of(f.second), m.real, m.to); });
         return any ? std::optional<std::string>("the yes that you gave for its files") : std::nullopt;
       },
       [](Session& s, const Moving&) { return s.write_rebuilds(); }, // told with the session, which hands the files by it
       [](const Session& s, const Moving&) { return s._options.home / "approvals.json"; }},
      {"push", false, [](Session& s, const Moving& m) { return repositories(s._options.home, m.from) ? std::optional<std::string>("push, which finds it there") : std::nullopt; },
       [](Session& s, const Moving& m) { return repositories(s._options.home, m.from, m.to) >= 0; },
       [](const Session& s, const Moving&) { return data_of(s._options.home) / "git" / "repositories.json"; }},
      // A native one keeps the folder of its files with the rest of its state, which is put down four times a minute.
      {"what it keeps", false, [](Session& s, const Moving& m) { return s.piece_named(m.name) ? std::optional<std::string>("") : std::nullopt; },
       [](Session& s, const Moving& m) {
         s.drain(); // it hears where its files are
         for (auto& p : s._pieces)
           if (went(p->file, m.to, m.to) || went(p->assets_folder, m.to, m.to)) (void)s.put_down(*p);
         return true;
       },
       [](const Session& s, const Moving& m) { return s._held.file_of(m.name); }},
  };
  return all;
}

/// Each that has something of it, told and looked at. The first that is needed and cannot be told ends it, and is said.
std::string Session::tell_holders(const Moving& m, std::string* told, std::string* untold) {
  const std::vector<std::string> old = as_texts(m.from);
  // Who has something of it is asked before anybody is told, as one may be told with another.
  std::vector<std::pair<const Holder*, bool>> have;
  for (const Holder& h : holders())
    if (const auto row = h.finds(*this, m)) have.emplace_back(&h, !row->empty());
  for (const auto& [h, said] : have) {
    before_change();
    const bool ok = h->tells(*this, m);
    const auto now = read_file(h->file(*this, m));
    const bool knows = ok && !(now && row_with(*now, old) && !went(m.to, m.from, m.from));
    if (!knows && h->needed) return std::string(h->called) + " could not write down where it is, as when the disk is full";
    if (knows && !said) continue;
    std::string& list = knows ? *told : *untold;
    list += (list.empty() ? "" : ", ") + std::string(h->called);
  }
  return {};
}

// ---- the plan ----

std::unique_ptr<Session::Moving> Session::plan_move(const std::string& asked, const std::string& where, std::string* words) {
  const auto no = [&](std::string why) { return *words = std::move(why), nullptr; };
  auto m = std::make_unique<Moving>();
  m->name = as_written(asked);
  const Piece* p = piece_named(m->name);
  const Service* w = weave_named(m->name);
  const Absent* a = absent_named(m->name);
  if (!p && !w && !a) return no("there is nothing called '" + asked + "' here");
  const fs::path library = p ? p->file : w ? w->file : path_of(a->load.path);
  if (is_installed(m->name, library)) return no("'" + m->name + "' is installed, and lies in the session's own folder: whoever needs it asks for it by its name, so there is nothing to move");
  if (!on_a_disk_here(utf8(library))) return no("'" + m->name + "' runs from another PC, and `move` keeps to this one");
  std::error_code bad;

  // Where it goes: back to where it was, into a folder that is there, or by a new name.
  fs::path goal = path_of(where);
  bool exactly = false;
  if (where == "back") {
    const auto text = read_file(_options.home / "moves.json");
    const auto all = text ? zen::Kept::from_text(*text) : std::nullopt;
    const zen::Kept* row = all ? all->find(m->name) : nullptr;
    const zen::Kept *was = row ? row->find("was") : nullptr, *is = row ? row->find("is") : nullptr;
    if (!was || !was->as_text() || !is || !is->as_text()) return no("'" + m->name + "' was not moved yet, so there is no way back");
    if (!went(library, path_of(*is->as_text()), goal)) return no("'" + m->name + "' is no longer where `move` had put it, so `back` does not know the way. It was at " + *was->as_text());
    goal = path_of(*was->as_text()), exactly = true;
  }
  if (where.empty() || !goal.is_absolute()) return no("where to? `move " + m->name + " <folder>`");
  if (!on_a_disk_here(utf8(goal))) return no(utf8(goal) + " is on another PC, and `move` keeps to this one");
  goal = goal.lexically_normal();
  if (!goal.has_filename()) goal = goal.parent_path();

  if (!fs::exists(library.parent_path(), bad) && !fs::exists(library, bad)) {
    // Its folder is gone. Is it there? By as much of its library's path as is found again below that folder.
    fs::path rest, up = library;
    bool found = false;
    for (int i = 0; i < 8 && up.has_relative_path() && !found; ++i) {
      rest = rest.empty() ? up.filename() : up.filename() / rest;
      up = up.parent_path();
      found = fs::is_regular_file(goal / rest, bad);
    }
    if (!found) return no(std::format("the folder of '{}' is gone from {}, and it is not at {}: no {} is found there", m->name, utf8(library.parent_path()), utf8(goal), utf8(library.filename())));
    if (const fs::path top = *rest.begin(); top != rest && !made_by_a_build(top)) up /= top, goal /= top; // the folder that it lies in was named
    m->from = m->real = up, m->to = goal, m->there = true;
  } else {
    // Its folder is the one whose CMakeLists.txt makes it; else the one that is called by its name, with nothing between but
    // what a build makes. Any other holds what is not its own, as Downloads does.
    fs::path folder = library.parent_path();
    bool its = false;
    for (int i = 0; i < 6 && !its && folder.has_relative_path(); ++i) {
      if (const auto text = read_file(folder / "CMakeLists.txt"); text && text->find("living_add_piece") != std::string::npos) its = true;
      else folder = folder.parent_path();
    }
    if (!its) {
      folder = library.parent_path();
      while (made_by_a_build(folder.filename()) && !same_name(utf8(folder.filename()), m->name) && folder.has_relative_path()) folder = folder.parent_path();
      if (!same_name(utf8(folder.filename()), m->name) && !same_name(utf8(folder.filename()), utf8(library.stem())))
        return no("its library lies among other things, in " + utf8(library.parent_path()) + ": give it a folder of its own first, called " + m->name);
    }
    if (fs::exists(folder / "weaveros.json", bad)) return no(utf8(folder) + " is WeaverOS's own source, which `move` cannot take elsewhere yet");
    if (went(folder, _options.home, folder)) return no(utf8(folder) + " is in the session's own folder, which it keeps for itself");
    if (went(_options.home, folder, folder)) return no("the session's own folder is in " + utf8(folder) + ", and stays where it is");
    m->from = folder, m->real = fs::canonical(folder, bad);
    if (bad) m->real = folder;
    if (fs::is_directory(goal, bad) && !exactly && !fs::equivalent(goal, folder, bad)) goal /= folder.filename();
    if (goal == folder) return no("'" + m->name + "' is there already");
    if (went(goal, folder, folder) && !fs::equivalent(goal, folder, bad)) return no(utf8(goal) + " lies in the folder that is to go there");
    if (fs::exists(goal, bad) && !fs::equivalent(goal, folder, bad)) return no(utf8(goal) + " is there already" + (fs::is_directory(goal, bad) ? "" : ", and is no folder"));
    if (!fs::is_directory(goal.parent_path(), bad)) return no("there is no folder " + utf8(goal.parent_path()));
    if (!same_disk(folder, goal.parent_path())) return no(utf8(goal) + " is on another disk, which `move` cannot do yet");
    m->to = goal;
  }
  if (went(m->to, _options.home, m->to)) return no(utf8(m->to) + " is in the session's own folder, which it keeps for itself");

  // Who lies in it, and whether anybody is being asked about one of them: what they read would be true no more.
  const auto in_it = [&](const fs::path& path) { return went(path, m->from, m->to).has_value(); };
  const auto also = [&](const std::string& name) {
    if (name != m->name) m->also.push_back(name);
  };
  for (const auto& each : _pieces)
    if (in_it(each->file) || in_it(each->assets_folder)) also(each->name);
  for (const auto& each : _weaves)
    if (in_it(each->file)) also(each->name);
  for (const Absent& each : _absent)
    if (in_it(path_of(each.load.path)) || in_it(path_of(each.load.assets))) also(each.load.name);
  for (const Request& r : _requests)
    if (in_it(path_of(r.file)) || in_it(path_of(r.folder))) return no("the person is being asked about '" + r.name + "', and what they read says where it is: move it once they have answered");
  m->native = p && !p->boxed;
  m->stays = p ? "Its window stays open." : w ? "It runs on." : "It does not run now, and is opened again once this is done.";

  for (const Holder& h : holders())
    if (const auto row = h.finds(*this, *m); row && !row->empty()) m->rows.push_back("  told       " + *row);
  return m;
}

std::string Session::ask_move(const msg::Move& asked, const std::string& who, const who::Standing& as, std::string* words) {
  std::shared_ptr<Moving> m = plan_move(asked.name, asked.to, words);
  if (!m) return {};
  m->person = who::may(who::Rule::move_theirs, as);
  return look_apart([m](std::stop_token stop) { m->look(stop); }, [this, m, asked, who, may = who::may(who::Rule::move_now, as)](std::string* said) {
    std::string rows = m->first() + "\n";
    for (const std::string& row : m->all()) rows += row + "\n";
    Shown& shown = _moves_shown[who];
    const bool seen = shown.mark == m->mark() && now_ms() - shown.at < shown_for;
    if (asked.now && !may) return *said = rows + who::no(who::Rule::move_now), false;
    if (asked.now && seen) {
      shown = {};
      std::string why;
      // What was looked at a moment ago may be another by now.
      const auto again = plan_move(asked.name, asked.to, &why);
      if (!again || again->from != m->from || again->to != m->to || again->there != m->there) return *said = "it is not as it was a moment ago" + (why.empty() ? "" : ": " + why) + ". Nothing is done", false;
      return do_move(*m, who, said);
    }
    shown = {m->mark(), now_ms()};
    *said = rows + (asked.now ? "Nothing is done yet, as you had not seen this just now: the same line once more does it." : "Nothing is done yet: the same line with `now` at its end does it.");
    return true;
  });
}

// ---- the doing ----

/// Everything here that says where something in `from` is, says it of `to`.
void Session::files_went(const fs::path& from, const fs::path& real, const fs::path& to) {
  const auto path = [&](fs::path& p) {
    const auto there = went(p, from, to);
    if (there) p = *there;
    return there.has_value();
  };
  const auto text = [&](std::string& p) {
    if (p.empty()) return;
    if (const auto there = went(path_of(p), from, to)) p = utf8(*there);
    else if (const auto by_real = went(path_of(p), real, to)) p = utf8(*by_real);
  };
  // The yes for a boxed one's files is about that folder, wherever it is, and its files are handed by it below.
  for (auto& [artifact, folder] : _folders) text(folder);
  for (Absent& a : _absent) text(a.load.path), text(a.load.assets);
  for (Request& r : _requests) text(r.file), text(r.folder), text(r.reload_path), text(r.load.path), text(r.load.assets), text(r.weave.path);
  for (auto& w : _weaves) (void)path(w->file);
  for (auto& p : _pieces) {
    (void)path(p->file);
    if (!path(p->assets_folder)) continue;
    *p->assets = zen::Assets(p->assets_folder);
    p->assets->stay_inside(p->boxed);
    if (p->watch) p->files = std::make_unique<zen::Watch>(p->assets_folder);
    begin(*p, nullptr); // it hears where its files are, and goes on: it has begun
  }
}

bool Session::do_move(const Moving& m, const std::string& who, std::string* words) {
  const fs::path journal = _options.home / "moving.json";
  std::error_code bad;
  const auto no = [&](std::string why) {
    fs::remove(journal, bad);
    return *words = "'" + m.name + "' stays where it is: " + std::move(why), false;
  };
  zen::Kept meant(zen::Kept::Map{});
  meant["name"] = m.name, meant["from"] = utf8(m.from), meant["real"] = utf8(m.real), meant["to"] = utf8(m.to), meant["there"] = m.there;
  before_change();
  if (!write_file(journal, meant.to_text())) return no("what is meant could not be written down first, as when the disk is full");
  if (!m.there) {
    for (auto& p : _pieces)
      if (went(p->assets_folder, m.from, m.to)) p->files.reset(); // it looks into the folder now and then
    before_change();
    if (!replaced([&] { return fs::rename(m.from, m.to, bad), !bad; })) {
      const std::string why = bad.message();
      files_went(m.from, m.from, m.from); // they are watched again
      return no(bad == std::errc::permission_denied ? "a file in it is open in another program, so the system lets the folder go nowhere. Close that, and say it again" : why);
    }
  }
  std::string told, untold;
  if (const std::string why = tell_holders(m, &told, &untold); !why.empty()) {
    // It would not come back after a restart, so it goes back now: the same the other way round.
    Moving back = m;
    back.from = back.real = m.to, back.to = m.from;
    if (!m.there) (void)replaced([&] { return fs::rename(m.to, m.from, bad), !bad; });
    std::string ignored;
    (void)tell_holders(back, &ignored, &ignored);
    return no(why);
  }
  went_there(m);
  before_change();
  fs::remove(journal, bad);
  const bool ran = piece_named(m.name) != nullptr;
  std::string opened;
  if (absent_named(m.name)) (void)load_absent(m.name, nullptr, &opened);
  note(m.name, std::format("its folder went from {} to {}, by {}{}", utf8(m.from), utf8(m.to), who, untold.empty() ? "" : ". NOT TOLD: " + untold), !untold.empty());
  *words = std::format("{} is at {} now{}. Told, and looked at afterwards: {}.{}", m.name, utf8(m.to), ran ? ", and its window stayed open" : "", told, untold.empty() ? "" : " NOT TOLD: " + untold + ".");
  if (!opened.empty()) *words += "\n" + opened;
  if (!m.there) *words += "\n`move " + m.name + " back` shows the way back.";
  // The plan has gone up the window by now, and this is what is left to do.
  if (!m.theirs.empty()) *words += "\nYours to do now:";
  for (const std::string& row : m.theirs) *words += "\n" + row;
  return true;
}

/// For `back`.
void Session::went_there(const Moving& m) {
  before_change();
  const fs::path file = _options.home / "moves.json";
  const auto text = read_file(file);
  auto all = text ? zen::Kept::from_text(*text) : std::nullopt;
  if (!all || !all->map()) all = zen::Kept(zen::Kept::Map{});
  zen::Kept row(zen::Kept::Map{});
  row["was"] = utf8(m.from), row["is"] = utf8(m.to), row["at"] = local_time();
  (*all)[m.name] = std::move(row);
  (void)write_file(file, all->to_text());
}

/// What comes back is told in the file that it is read from.
bool Session::rows_went(const fs::path& from, const fs::path& to) {
  const fs::path file = _options.home / "pieces.json";
  const auto was = read_file(file);
  auto rows = was ? zen::Kept::from_text(*was) : std::nullopt;
  if (!rows || !rows->map()) return true;
  for (const char* key : {"pieces", "weaves"}) {
    const zen::Kept* list = rows->find(key);
    if (!list || !list->list()) continue;
    zen::Kept::List now = *list->list();
    for (zen::Kept& row : now)
      for (const char* each : {"path", "assets"})
        if (const zen::Kept* p = row.find(each); p && p->as_text())
          if (const auto at = went(path_of(*p->as_text()), from, to)) row[each] = utf8(*at);
    (*rows)[key] = zen::Kept(std::move(now));
  }
  return write_file(file, rows->to_text());
}

/// What the power cut short. The folder is at the one place or at the other, and that says which of the two it is.
void Session::finish_move() {
  const fs::path journal = _options.home / "moving.json";
  const auto text = read_file(journal);
  if (!text) return;
  const auto all = zen::Kept::from_text(*text);
  const auto said = [&](const char* key) {
    const zen::Kept* k = all ? all->find(key) : nullptr;
    return k && k->as_text() ? *k->as_text() : std::string{};
  };
  const zen::Kept* k = all ? all->find("there") : nullptr;
  const bool there = k && k->as_bool().value_or(false);
  Moving m;
  m.name = said("name"), m.from = path_of(said("from")), m.real = path_of(said("real")), m.to = path_of(said("to")), m.there = there;
  std::error_code bad;
  if (m.from.empty() || m.to.empty() || (!there && (fs::exists(m.from, bad) || !fs::exists(m.to, bad)))) {
    const bool lost = !m.from.empty() && !fs::exists(m.from, bad);
    note(m.name, lost ? "it was being moved as the session ended, and is neither at " + utf8(m.from) + " nor at " + utf8(m.to) : "it was about to be moved as the session ended, and is where it was", lost);
    fs::remove(journal, bad);
    return;
  }
  std::string told, untold;
  if (const std::string why = tell_holders(m, &told, &untold); !why.empty()) return note(m.name, "it was moved as the session ended: " + why + ". That is tried again at the next start", true);
  went_there(m);
  fs::remove(journal, bad);
  note(m.name, "it was being moved as the session ended: it is at " + utf8(m.to) + " now, and whoever has to know it does" + (untold.empty() ? "" : ", but for " + untold), !untold.empty());
}

} // namespace living
