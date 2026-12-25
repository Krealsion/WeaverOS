#include "chore.hpp"
#include "place.hpp"
#include "room.hpp"
#include "room_fence.hpp"
#include "room_git.hpp"
#include "room_same.hpp"

#include <door.hpp>
#include <living.hpp>
#include <names.hpp>
#include <small.hpp>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <deque>
#include <functional>
#include <format>
#include <iostream>
#include <mutex>
#include <random>
#include <thread>

namespace terminal {

namespace {
namespace fs = std::filesystem;
using living::path_of;
using living::utf8;
using zen::Kept;
using Clock = std::chrono::steady_clock;

const Kept* map_at(const Kept& in, const char* name) { return in.find(name); }
std::string text_at(const Kept& in, const char* name) {
  const Kept* v = in.find(name);
  return v && v->as_text() ? *v->as_text() : std::string{};
}
void say(const Kept& row) { std::printf("%s\n", practice::one_row(row).c_str()), std::fflush(stdout); }
Kept no(std::string why) { return Kept::Map{{"not", std::move(why)}}; }

/// A path in the room, as a task names it, and nothing that leads elsewhere: no "..", no disk, no stream of a file.
std::optional<fs::path> inside(const fs::path& files, const std::string& named) {
  const fs::path way = path_of(named);
  if (named.empty() || named.find(':') != std::string::npos || !way.root_path().empty()) return std::nullopt;
  for (const fs::path& each : way)
    if (each == "..") return std::nullopt;
  return files / way;
}

fs::path help_folder() { return Place::here().source / "help"; }

/// What WeaverOS brings for its rooms, by its name: a file under help/rooms, or with no ending an application there.
fs::path thing(std::string name) {
  std::error_code none;
  const std::string may = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.";
  if (name.empty() || name.front() == '.' || name.find_first_not_of(may) != std::string::npos) return {};
  if (!name.contains('.')) name += ".wasm";
  for (fs::recursive_directory_iterator at(help_folder() / "rooms", none), end; !none && at != end; at.increment(none))
    if (at->path().filename() == path_of(name) && at->is_regular_file(none)) return at->path();
  if (const fs::path built = Place::here().beside.parent_path() / "pieces" / path_of(name); fs::is_regular_file(built, none)) return built; // of a build
  return {};
}

/// What a room is made from: that of the one it is like, and then its own.
struct Plan {
  std::vector<std::pair<std::string, std::string>> files;
  Kept::List before, done;
  std::string wrong, repo;
  bool session = true;
};
void add(Plan* plan, const Kept& room, int deep) {
  if (deep > 5) return void(plan->wrong = "its rooms are like one another in a ring");
  if (const std::string name = room.as_text() ? *room.as_text() : text_at(room, "like"); !name.empty()) {
    const fs::path file = help_folder() / "rooms" / path_of(name + ".json");
    const auto said = inside(help_folder(), name) ? living::read_file(file) : std::nullopt;
    const auto like = said ? Kept::from_text(*said) : std::nullopt;
    if (!like) return void(plan->wrong = "there is no room called '" + name + "' in " + utf8(help_folder() / "rooms"));
    add(plan, *like, deep + 1);
  }
  if (const Kept* files = map_at(room, "files"); files && files->map())
    for (const auto& [name, from] : *files->map()) plan->files.emplace_back(name, from.as_text() ? *from.as_text() : "");
  if (const std::string repo = text_at(room, "repo"); !repo.empty()) plan->repo = repo;
  if (const Kept* before = map_at(room, "before"); before && before->list()) plan->before.insert(plan->before.end(), before->list()->begin(), before->list()->end());
  if (const Kept* session = map_at(room, "session"); session && session->as_bool()) plan->session = *session->as_bool();
  if (const Kept* plays = map_at(room, "plays"); plays && plays->list() && !plays->list()->empty()) plan->wrong = "what is only played in a room (GitHub, another agent) is not there yet";
}

std::string letters(int many) {
  std::random_device any;
  std::string out;
  for (int i = 0; i < many; ++i) out += "abcdefghijkmnpqrstuvwxyz23456789"[any() % 32];
  return out;
}

fs::path rooms(const fs::path& data) { return data / "rooms"; }
std::string fence_name(const fs::path& folder) { return "WeaverOS.Room." + utf8(folder.filename()); }

/// The folder and all in it. A link in it is taken away as a link: where it leads is not looked at.
bool take_away(const fs::path& folder) {
  std::error_code bad;
  for (int tries = 0; tries < 40; ++tries, std::this_thread::sleep_for(std::chrono::milliseconds(50))) {
    fs::remove_all(folder, bad);
    if (std::error_code none; !fs::exists(fs::symlink_status(folder, none))) return true;
  }
  return false;
}

class Room {
public:
  /// The rows of what is in it come to `heard`, on a thread of this object's; an empty one is its end.
  Room(const Plan& plan, std::function<void(std::string)> heard) : _trouble(make(plan, std::move(heard))) {}
  ~Room() {
    // What reads from the fence is let go by the end of what is in it.
    if (_fence) _fence->end();
    if (_ears.joinable()) _ears.join();
    _fence.reset();
    if (!_folder.empty()) (void)take_away(_folder);
  }
  const std::string& trouble() const { return _trouble; }
  bool type(const std::string& row) { return _fence->type(row); }

private:
  /// What went wrong, or nothing.
  std::string make(const Plan& plan, std::function<void(std::string)> heard) {
    const Place& place = Place::here();
    std::error_code bad;
    const std::string id = std::format("{}-{}", own_process(), letters(6));
    _folder = rooms(place.data) / id;
    const fs::path in = _folder / "in", programs = _folder / "programs", files = in / "files", home = in / "home";
    fs::create_directories(_folder, bad);
    // First whose it is, so that it is found again however far this comes.
    if (bad || !write_whole(_folder / "room.json", Kept(Kept::Map{{"process", std::to_string(own_process())}, {"began", living::began(own_process())}, {"fence", fence_name(_folder)}}).to_text()))
      return "no room could be made in " + utf8(rooms(place.data));
    fs::create_directory(in, bad), fs::create_directory(programs, bad);
    _fence = std::make_unique<Fence>(fence_name(_folder), in, programs);
    if (!_fence->trouble().empty()) return _fence->trouble();
    for (const char* each : {"files", "home", "data", "tmp"}) fs::create_directory(in / each, bad);

    fs::path program;
    if (!plan.repo.empty()) {
      const fs::path bundle = thing(plan.repo + ".bundle");
      if (bundle.empty()) return "no repository that is brought for rooms is called '" + plan.repo + "'";
      std::string why;
      if (program = practice::git_of_this_pc(&why); program.empty()) return why;
      if (why = practice::laid_out(program, bundle, files); !why.empty()) return why;
      if (!write_whole(in / "git.txt", std::string("[user]\n\tname = ") + practice::person + "\n\temail = robin@practice.room\n[init]\n\tdefaultBranch = main\n[core]\n\tautocrlf = false\n[advice]\n\tdetachedHead = false\n")) return "the room got no settings for Git";
    }
    for (const auto& [name, from] : plan.files) {
      const auto to = inside(files, name);
      if (!to) return "'" + name + "' is no path inside a room";
      fs::create_directories(name.ends_with('/') ? *to : to->parent_path(), bad);
      if (name.ends_with('/') && from.empty()) continue;
      if (from.starts_with("text:")) {
        if (!write_whole(*to, from.substr(5))) return "'" + name + "' could not be written";
      } else if (const fs::path what = from.starts_with("piece:") || from.starts_with("thing:") ? thing(from.substr(6)) : fs::path(); what.empty())
        return "nothing that is brought for rooms is called '" + from + "'";
      else if (!fs::copy_file(what, name.ends_with('/') ? *to / what.filename() : *to, bad)) return "'" + name + "' could not be put there";
    }

    // A copy of the programs: the person's own would have to be opened to the fence otherwise.
    const auto bring = [&](const fs::path& what) {
      std::error_code none;
      if (!fs::exists(programs / what.filename(), none)) fs::copy_file(what, programs / what.filename(), bad);
    };
    if (plan.session)
      for (const auto& each : fs::directory_iterator(place.session, bad))
        if (each.path().extension() == ".dll" || each.path().filename() == path_of(living::session_program)) bring(each.path());
    for (const auto& each : fs::directory_iterator(place.beside, bad))
      if (each.path().extension() == ".dll") bring(each.path());
    bring(place.file);
    if (bad) return "the programs could not be copied into the room: " + bad.message();

    Fence::Start start;
    start.folder = files;
    const std::string windows = Fence::system_folder();
    start.surroundings = {{"SystemRoot", windows}, {"windir", windows}, {"SystemDrive", windows.substr(0, 2)}, {"ComSpec", windows + "\\System32\\cmd.exe"}, {"PATH", windows + "\\System32;" + windows},
                          {"PATHEXT", ".COM;.EXE;.BAT;.CMD"}, {"TEMP", utf8(in / "tmp")}, {"TMP", utf8(in / "tmp")}, {"USERPROFILE", utf8(files)}, {"HOME", utf8(files)}, {"LOCALAPPDATA", utf8(in / "tmp")}, {"APPDATA", utf8(in / "tmp")},
                          {"WEAVEROS_DATA", utf8(in / "data")}, {"WEAVEROS_HOME", utf8(home)}, {"WEAVEROS_SET_SOUND", "no"}, {"SDL_AUDIO_DRIVER", "dummy"}};
    if (!program.empty())
      for (const auto& each : practice::surroundings_of_git(in)) start.surroundings.push_back(each);
    if (plan.session) {
      // The port is one that is free now. Whoever takes it in between is outside, and nobody in here can reach them.
      const int port = 40000 + int(std::random_device{}() % 9000);
      Kept::Map guest{{"name", practice::person}, {"credential", letters(40)}, {"person", true}};
      if (!write_whole(home / "guests.json", Kept(Kept::Map{{"listen", std::to_string(port)}, {"guests", Kept::List{Kept(std::move(guest))}}}).to_text())) return "the room's session got no guests.json";
      start.program = programs / path_of(living::session_program), start.says = in / "session.out";
      start.words = {"--home", utf8(home), "--headless", "--approvals-answer-file", utf8(in / "answers")};
      if (const std::string why = _fence->start(start); !why.empty()) return why;
    }
    start.program = programs / place.file.filename(), start.says.clear();
    start.words = {"--chore", "room-within"};
    if (const std::string why = _fence->start(start); !why.empty()) return why;
    std::string book;
    if (const auto said = living::read_file(help_folder() / "book.json")) book = *said;
    (void)_fence->type(practice::one_row(Kept::Map{{"begin", Kept::Map{{"session", plan.session}, {"before", plan.before}, {"done", plan.done}, {"book", book}, {"git", utf8(program)}}}}));
    _ears = std::thread([this, heard = std::move(heard)] {
      for (std::string row; !(row = _fence->read()).empty();) heard(row);
      heard({});
    });
    return {};
  }

  fs::path _folder;
  std::unique_ptr<Fence> _fence;
  std::thread _ears;
  std::string _trouble; ///< last, as making it fills the others
};

/// The rows of both sides, in the order in which they came.
class Rows {
public:
  struct Row {
    int from = 0; ///< 0: whoever started this; otherwise the room, by its number
    std::optional<std::string> row; ///< nothing: that one has ended
  };
  void put(Row r) {
    {
      std::lock_guard lock(_m);
      _all.push_back(std::move(r));
    }
    _cv.notify_all();
  }
  Row next() {
    std::unique_lock lock(_m);
    _cv.wait(lock, [&] { return !_all.empty(); });
    Row out = std::move(_all.front());
    return _all.pop_front(), out;
  }

private:
  std::mutex _m;
  std::condition_variable _cv;
  std::deque<Row> _all;
};

/// One that is spoken with: the room that stands, and what it is made from.
class Practice {
public:
  explicit Practice(Rows* rows) : _rows(rows) {}
  /// The answer that is known at once, or nothing when the room will say it.
  std::optional<Kept> make(const Plan& plan) {
    leave();
    _plan = plan;
    if (!plan.wrong.empty()) return no(plan.wrong);
    if (const std::string why = Fence::missing(); !why.empty()) return no(why);
    (void)sweep_rooms(Place::here().data);
    _began = Clock::now();
    _room = std::make_unique<Room>(plan, [rows = _rows, n = ++_number](std::string row) { rows->put({n, row.empty() ? std::nullopt : std::optional(std::move(row))}); });
    if (_room->trouble().empty()) return std::nullopt;
    const Kept why = no(_room->trouble());
    return _room.reset(), why;
  }
  std::optional<Kept> anew() { return _plan ? make(Plan(*_plan)) : no("there is no room yet to begin anew: `make` one"); }
  void leave() { _room.reset(); }
  bool there() const { return _room != nullptr; }
  bool type(const std::string& row) { return _room && _room->type(row); }
  int number() const { return _number; }
  double seconds() const { return std::round(std::chrono::duration<double>(Clock::now() - _began).count() * 100) / 100; }

private:
  Rows* _rows;
  std::unique_ptr<Room> _room;
  std::optional<Plan> _plan;
  int _number = 0;
  Clock::time_point _began;
};

std::optional<Kept> read_task(const std::string& named) {
  std::error_code none;
  fs::path file = path_of(named);
  if (!fs::is_regular_file(file, none)) file = Place::here().source / path_of(named);
  const auto said = living::read_file(file);
  return said ? Kept::from_text(*said) : std::nullopt;
}

Plan plan_of(const Kept& task) {
  Plan plan;
  if (const Kept* room = task.find("room")) add(&plan, *room, 0);
  if (const Kept* done = task.find("done"); done && done->list()) plan.done = *done->list();
  return plan;
}

std::vector<std::string> texts(const Kept* list) {
  std::vector<std::string> out;
  if (list && list->as_text()) return {*list->as_text()};
  if (list && list->list())
    for (const Kept& each : *list->list())
      if (each.as_text()) out.push_back(*each.as_text());
  return out;
}

/// All steps of a task once, for a check. 0 when each was run, nothing was asked that no step answers, and the goal was
/// not reached at the beginning and is at the end.
int run_task(const std::string& file) {
  static Rows rows;
  Practice practice(&rows);
  const auto task = read_task(file);
  if (!task) return say(no("there is no task that can be read at '" + file + "'")), 1;
  if (const auto known = practice.make(plan_of(*task))) return say(*known), 1;
  int ran = 0, not_run = 0, unanswered = 0;
  bool goal = false, was = false;
  const auto done = [](const Kept& row) {
    const Kept* is = row.at("goal/done");
    return is && is->as_bool().value_or(false);
  };
  /// The row that has this in it. What else comes until then is said as well, and a question that waits is answered with no.
  const auto until = [&](std::initializer_list<const char*> any) -> std::optional<Kept> {
    for (;;) {
      const Rows::Row r = rows.next();
      auto row = r.row ? Kept::from_text(*r.row) : std::nullopt;
      if (!row) return say(no("the room came to an end by itself")), std::nullopt;
      if (row->find("made")) (*row)["seconds"] = practice.seconds();
      if (row->find("goal")) goal = done(*row);
      say(*row);
      if (row->find("asks") && !row->find("answered")) ++unanswered, (void)practice.type(R"({"answer": "no"})");
      if (std::ranges::any_of(any, [&](const char* name) { return row->find(name) != nullptr; })) return row;
    }
  };
  const auto made = until({"made", "not"});
  if (!made || !made->find("made")) return 1;
  was = goal;
  int n = 0;
  if (const Kept* steps = task->find("steps"); steps && steps->list())
    for (const Kept& step : *steps->list()) {
      Kept row = Kept::Map{};
      ++n;
      if (const std::string line = text_at(step, "type"); !line.empty()) {
        row = Kept::Map{{"run", line}, {"n", n}, {"seconds", 60}};
        for (const char* each : {"answer", "at"})
          if (const Kept* v = step.find(each)) row[each] = *v;
      } else if (const std::string path = text_at(step, "look"); !path.empty()) row = Kept::Map{{"look", path}, {"n", n}};
      else if (const std::string what = text_at(step, "drag"); !what.empty()) row = Kept::Map{{"drag", what}, {"to", text_at(step, "to")}, {"n", n}};
      else {
        say(Kept::Map{{"n", n}, {"not", "a key is the window's own, and a practice room has none"}}), ++not_run;
        continue;
      }
      (void)practice.type(practice::one_row(row));
      const auto came = until({"came", "not"});
      if (!came) return 1;
      ++(came->find("not") ? not_run : ran);
    }
  const bool has_goal = task->find("done") != nullptr;
  say(Kept::Map{{"task", Kept::Map{{"ran", ran}, {"not_run", not_run}, {"unanswered", unanswered}, {"goal_at_start", was}, {"goal", goal}}}});
  return not_run || unanswered || (has_goal && (was || !goal)) ? 1 : 0;
}

int spoken_with() {
  static Rows rows; // the thread that reads our input may outlive this
  std::thread([] {
    for (std::string row; std::getline(std::cin, row);) rows.put({0, row});
    rows.put({0, std::nullopt});
  }).detach();
  Practice practice(&rows);
  for (;;) {
    const Rows::Row r = rows.next();
    if (r.from == 0) {
      if (!r.row) return 0; // whoever wanted the room is gone, and so it goes
      const auto row = Kept::from_text(*r.row);
      if (!row || !row->map()) say(no("that is no row of JSON"));
      else if (const Kept* made_from = row->find("make")) {
        const auto task = made_from->as_text() ? read_task(*made_from->as_text()) : std::optional(*made_from);
        if (const auto known = task ? practice.make(plan_of(*task)) : no("there is no task that can be read at '" + (made_from->as_text() ? *made_from->as_text() : "") + "'")) say(*known);
      } else if (row->find("room")) {
        if (const auto known = practice.make(plan_of(*row))) say(*known);
      } else if (row->find("anew")) {
        if (const auto known = practice.anew()) say(*known);
      } else if (row->find("leave")) practice.leave(), say(Kept::Map{{"left", true}});
      else if (const Kept* of = row->find("same_of")) {
        Kept::List out;
        const auto book = living::read_file(help_folder() / "book.json");
        for (std::string& each : same_of(texts(of), what_differs(book ? *book : ""))) out.push_back(std::move(each));
        say(Kept::Map{{"same", std::move(out)}});
      } else if (row->find("keep")) say(no("a room cannot be kept yet"));
      else if (!practice.type(practice::one_row(*row))) say(no("there is no room yet: `make` one first"));
    } else if (r.from == practice.number() && practice.there()) {
      if (!r.row) {
        practice.leave(), say(no("the room came to an end by itself, and is gone: `anew` makes it again"));
        continue;
      }
      auto row = Kept::from_text(*r.row);
      if (!row) continue;
      if (row->find("made")) (*row)["seconds"] = practice.seconds();
      say(*row);
    }
  }
}
} // namespace

std::string practice::one_row(const Kept& row) {
  // What a person can read has each value in a row of its own; in a text there is no end of a row, but as \n.
  std::string out;
  const std::string all = row.to_text();
  for (std::size_t i = 0; i < all.size(); ++i) {
    if (all[i] != '\n') {
      out += all[i];
      continue;
    }
    while (i + 1 < all.size() && all[i + 1] == ' ') ++i;
    if (!out.empty() && out.back() == ',') out += ' ';
  }
  return out;
}

int sweep_rooms(const fs::path& data) {
  int out = 0;
  std::error_code bad;
  std::vector<fs::path> all;
  for (fs::directory_iterator at(rooms(data), bad), end; !bad && at != end; at.increment(bad)) all.push_back(at->path());
  for (const fs::path& folder : all) {
    std::error_code none;
    const auto said = living::read_file(folder / "room.json");
    const auto whose = said ? Kept::from_text(*said) : std::nullopt;
    if (whose) {
      const unsigned long process = std::strtoul(text_at(*whose, "process").c_str(), nullptr, 10);
      if (const std::string began = living::began(process); !began.empty() && began == text_at(*whose, "began")) continue; // it stands
    } else if (fs::file_time_type::clock::now() - fs::last_write_time(folder, none) < std::chrono::minutes(5)) continue; // it is being made
    Fence::forget(fence_name(folder));
    out += take_away(folder);
  }
  if (out > 0) fs::remove(rooms(data), bad); // only when it is empty
  return out;
}

int room(const std::vector<std::string>& args) {
  const int code = args.empty() ? spoken_with() : args.size() == 2 && args[0] == "--task" ? run_task(args[1]) : 2;
  if (code == 2) std::fprintf(stderr, "weaveros --chore room is spoken with in rows of JSON; or --task <file> runs one\n");
  std::fflush(stdout);
  std::_Exit(code); // a thread of it may still wait for a row
}

} // namespace terminal
