// What is loaded into the session, a piece with its window or a weave without one: taken in, replaced while it runs, and taken out.
#include "session.hpp"
#include "names.hpp"
#include "small.hpp"

#include <algorithm>
#include <format>
#include <fstream>
#include <random>

namespace living {

namespace {
using log::as_said;

constexpr const char* another_zengine = "it was built with another Zengine than this session's, so it cannot begin";

/// A role a guest may name for a weave. It is shown to the person, so it is words that cannot pass for
/// anything else.
bool good_role(const std::string& role) {
  return !role.empty() && role.size() <= 100 && std::all_of(role.begin(), role.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_';
  });
}

/// Why there is no library at this path, in words, or nothing.
std::string no_library(const std::string& path) {
  std::error_code bad;
  if (fs::is_directory(path_of(path), bad)) return path + " is a folder: name the library in it, a " + library_end + ", or a .wasm for a boxed one";
  return fs::is_regular_file(path_of(path), bad) ? std::string() : "there is no library at " + path;
}
/// And why what is there is none.
std::string not_a_library(const std::string& path) {
  if (std::string none = no_library(path); !none.empty() || is_library(path_of(path))) return none;
  return path + " is no library, which is a " + library_end + ", or a .wasm when it is boxed" + (path.ends_with(".zip") ? ": `take`, in the terminal, puts a .zip in" : "");
}
} // namespace

// ---- pieces ----

namespace {
/// The copy that runs. Not of a file that is written to meanwhile, which would be half of each.
void copy_whole(const fs::path& file, const fs::path& to) {
  const auto stamp = fs::last_write_time(file);
  fs::copy_file(file, to, fs::copy_options::overwrite_existing);
  if (fs::last_write_time(file) == stamp) return;
  std::error_code ignored;
  fs::remove(to, ignored);
  throw fs::filesystem_error("it is still being written", file, std::make_error_code(std::errc::text_file_busy));
}
} // namespace

fs::path Session::copy_of(const std::string& name, const fs::path& file) {
  fs::path to;
  do to = _options.home / "running" / std::format("piece-{}-{}{}", name, ++_copies, utf8(file.extension()));
  while (fs::exists(to));
  copy_whole(file, to);
  return to;
}

std::string Session::name_taken(const std::string& name) const {
  // Said of the session itself, of every agent, of root and of everything that runs: what is decided about one of these
  // would be written down for the other.
  for (const char* word : {"core", "all", "root", "seed"})
    if (same_name(word, name)) return "'" + name + "' means something else to whoever decides about it: call it another name";
  for (const auto& p : _pieces)
    if (same_name(p->name, name)) return "there is already a piece called '" + p->name + "'; reload it, or unload it first";
  for (const auto& w : _weaves)
    if (same_name(w->name, name)) return "there is already a weave called '" + w->name + "'; reload it, or unload it first";
  // What is kept is kept by the name alone, also of what does not run now.
  if (const apps::App* a = _apps.named(name); a && a->name != name) return "'" + a->name + "' is an application here, and names that differ in case alone are one";
  // The mail and the lock know who asks by the name alone, so nothing loaded goes by a guest's.
  for (const auto& [guest, row] : _guests)
    if (same_name(guest, name)) return "'" + guest + "' is a guest's name, so nothing else is called that";
  return {};
}

Absent* Session::absent_named(const std::string& name) {
  for (Absent& a : _absent)
    if (a.load.name == name) return &a;
  return nullptr;
}

bool Session::drop_absent(const std::string& name) {
  return std::erase_if(_absent, [&](const Absent& a) { return same_name(a.load.name, name); }) > 0;
}

bool Session::load_absent(const std::string& name, loom::Mail* mail, std::string* words) {
  const Absent a = *absent_named(name); // copied: it goes when it is loaded
  const bool ok = a.weave ? load_weave({a.load.name, a.load.path, a.role, a.load.watch}, a.owner, words)
                          : load(a.load, a.owner, mail, words);
  if (!ok && request_named(name)) drop_absent(name); // it waits for the person now, and is remembered so
  return ok;
}

void Session::allow_again(const std::string& artifact, const fs::path& running, bool boxed) {
  const loom::host::AuthorityRule* now = _store.find(artifact);
  const std::string build = loom::file_content_id_or_empty(utf8(running));
  if (now == nullptr || !now->may_run || build.empty() || now->content_id == build) return;
  loom::host::AuthorityRule before = *now;
  before.content_id = build;
  // What it could say, and not what the one that came to nothing would have: that may have been of the other kind.
  before.send = speech_for(artifact, boxed);
  if (const auto was = _stood.find(artifact); was != _stood.end() && was->second.content_id == build && !_speech.contains(artifact)) before.send = was->second.send;
  before.note = "the build before one that was allowed and could not be loaded; it had been allowed itself";
  std::string why;
  if (!_store.put(before, &why)) note("", artifact + ": the build before could not be allowed again: " + why, true);
}

bool Session::begins(loom::WeaveId id) const { return _kernel->accepts(id, zen::msg::Begin::zen_name, zen::msg::Begin::zen_version); }

void Session::begin(Piece& p, loom::Mail* mail) {
  // A piece hears the Begin of the Zengine it was built with, and nothing at all of another.
  if (!begins(p.id)) return note(p.name, std::string(another_zengine) + "; build it again", true);
  read_settings(p);
  zen::msg::Begin b;
  if (!p.boxed) b.assets = utf8(p.assets_folder); // in the box there is no folder, and a path says who its person is
  b.seed = std::int64_t(std::random_device{}());
  b.saves = p.shelf->all();
  b.remembered = p.shelf->remembered();
  b.being_made = true;
  forget_files(p); // new code, or a `reload` of the same: it has its files as they are now
  hand_files(p);
  // The time before the Begin, so that the piece has it as it starts. It may not ask for it itself (zengine/wall_clock.hpp).
  zen::msg::Step first;
  first.number = p.step, first.dt = dt, first.times = 0;
  first.width = p.screen->game.size.x, first.height = p.screen->game.size.y;
  p.clock.again(), p.clock.tell(first.events, running_for());
  if (mail) (void)mail->send(p.id, first), (void)mail->send(p.id, b);
  else tell(p.id, first), tell(p.id, b);
  p.fresh = true;
}

void Session::forget_files(Piece& p) {
  p.assets->forget();
  p.screen->forget_pictures();
  p.sounder->forget_files();
  // What it or the session missed may be there now, and what still is not is missed again as it is asked for. Code that
  // could not be loaded is no better for it, and nobody complained of that in its name.
  if (p.complained.contains(p.trouble)) p.trouble.clear();
  p.complained.clear();
  // What is drawn and played for a boxed one is read out here, where any file could be: from the folder that it is
  // handed, as that is now, and not from what may stand in its place when a picture is first asked for.
  if (p.boxed) p.assets->hold_to(path_of(folder_for(p)));
}

void Session::tell_files(Piece& p) {
  if (p.boxed) hand_files(p);
  else tell(p.id, zen::msg::AssetsChanged{});
}

bool Session::load(const msg::Load& m, const std::string& owner, loom::Mail* mail, std::string* words) {
  if (!good_name(m.name)) return *words = "a piece's name is letters, digits, - and _, not '" + m.name + "'", false;
  if (*words = name_taken(m.name); !words->empty()) return false;
  const fs::path file = path_of(m.path);
  std::error_code bad;
  if (*words = not_a_library(m.path); !words->empty()) return false;
  if (*words = no_boxed_one(file); !words->empty()) return false;
  if (is_without_its_box(m.name, file)) return *words = "that is what '" + m.name + "' would be without its box: a person lets it out of that, with `trust " + m.name + "`", false;

  auto p = std::make_unique<Piece>();
  p->name = m.name;
  p->owner = owner;
  p->file = fs::absolute(file);
  p->assets_folder = m.assets.empty() ? p->file.parent_path() / "assets" : fs::absolute(path_of(m.assets));
  p->watch = m.watch;
  p->stamp = fs::last_write_time(p->file, bad);
  p->size = fs::file_size(p->file, bad);
  p->assets = std::make_unique<zen::Assets>(p->assets_folder);
  p->clock = zen::ClockTeller(_options.clock);
  p->screen = std::make_unique<zen::Screen>(zen::Screen::Options{_options.headless, 0, 0, true}, p->assets.get());
  p->shelf = std::make_unique<zen::Shelf>(_options.home / "saves" / Held::file_name(m.name));
  p->sounder = std::make_unique<zen::Sounder>(p->assets.get(), !_options.sound || _options.headless);
  try {
    p->running = copy_of(p->name, p->file);
  } catch (const fs::filesystem_error& e) {
    return *words = std::string("its library could not be copied to be loaded: ") + e.what(), false;
  }
  const bool coming = is_next(m.name, p->file); // a version of what is installed that never ran here
  asking_for(owner, p->running, p->file, p->assets_folder);
  const loom::LoadResult r = _kernel->load(m.name, utf8(p->running), piece_role_prefix + m.name);
  say_policy_notes();
  if (r.ok && coming && !begins(r.id)) { // and it takes nobody's place then
    _kernel->unload(m.name);
    fs::remove(p->running, bad);
    note(m.name, std::string("not put in: ") + another_zengine, true);
    return *words = another_zengine, false;
  }
  if (r.ok && !_kernel->accepts(r.id, zen::msg::Step::zen_name, zen::msg::Step::zen_version)) {
    // It never shows anything, and nobody would hear why.
    _kernel->unload(m.name);
    fs::remove(p->running, bad);
    return *words = m.path + " is no piece, as it has no window: a weave is loaded by `load-weave " + m.name + " <path> <role>`", false;
  }
  if (!r.ok) {
    fs::remove(p->running, bad);
    if (_undecided && _undecided->artifact == m.name) {
      Request held;
      held.kind = Request::Kind::Piece;
      held.name = held.artifact = m.name;
      held.owner = owner;
      held.file = utf8(p->file);
      held.load = m;
      held.load.path = utf8(p->file);
      held.load.assets = utf8(p->assets_folder);
      return hold(std::move(held), words);
    }
    note(m.name, "could not be loaded: " + r.error, true);
    return *words = "it could not be loaded: " + r.error, false;
  }
  // It is let in, and has not begun. Another build than the one before is given nothing that was not set aside (aside.cpp).
  Aside aside;
  if (!sets_aside(m.name, build_of(m.name, p->file, p->running, p->assets_folder), p->assets_folder, &aside, words)) {
    _kernel->unload(m.name);
    fs::remove(p->running, bad);
    note(m.name, "not opened: " + *words, true);
    return false;
  }
  if (std::string why; aside.own && !copies_of(m.name).put_back(aside.own->name, &why, aside.own_set)) note(m.name, why, true), aside.own.reset();
  if (aside.own) _held.forget(m.name);
  if (aside.own && aside.own_set) forget_set_changes(m.name);
  has_taken_over(m.name, aside);
  drop_request(m.name, Request::Kind::Piece);
  drop_absent(m.name);
  p->id = r.id;
  p->screen->game.from = r.id;
  hold_to_box(*p, p->running);
  // What it kept when it was last put down (core/held) comes back once its Begin is heard.
  p->to_pick_up = fs::exists(_held.file_of(m.name), bad);
  if (aside.copy && !aside.own && !is_as_it_was(m.name)) p->aside = aside, p->aside_until = now_ms() + 5000;
  if (!aside.another) p->lacks = lacks_words(m.name);
  if (p->watch) p->files = std::make_unique<zen::Watch>(p->assets_folder); // before it reads the first of them
  Piece& piece = *p;
  _pieces.push_back(std::move(p));
  regrant(piece.id), regrant_guests();
  begin(piece, mail);
  const std::string picked = piece.to_pick_up ? "; what it kept is given back as it begins" : "";
  piece.since = local_time();
  const std::string came = coming ? came_in(piece.name, aside.own ? with_its_own(aside) : "") : "";
  was_opened(piece.name);
  if (!_bringing_back) remember_pieces();
  const std::string own = aside.own && came.empty() ? ", " + with_its_own(aside) : "";
  *words = came.empty() ? std::format("'{}' is loaded from {}{}{}", piece.name, utf8(piece.file), picked, own) : came;
  note(piece.name, std::format("loaded for {} from {}{}{}", owner, utf8(piece.file), picked, own) + (came.empty() ? "" : ": " + came), false);
  return true;
}

bool Session::reload(const std::string& name, const std::string& path, loom::Mail* mail,
                     std::string* words, const std::string& asker) {
  Piece* p = piece_named(name);
  if (!p) {
    if (Service* w = weave_named(name)) return reload_weave(*w, path, words, asker);
    if (path.empty() && absent_named(name)) return load_absent(name, mail, words);
    return *words = no_piece(name), false;
  }
  std::error_code bad;
  if (*words = path.empty() ? "" : no_library(path); !words->empty()) return false;
  // From another file it is another's library: whoever asks for it, not whoever loaded the piece, is
  // who the person's "rebuilds" is about, and whose the piece is from then on.
  const fs::path file = path.empty() ? p->file : fs::absolute(path_of(path));
  const bool other = file != p->file;
  if (!_trusting && is_without_its_box(name, file)) return *words = "that is what '" + name + "' would be without its box: a person lets it out of that, with `trust " + name + "`", false;
  const std::string owner = other && !asker.empty() ? asker : p->owner;
  if (*words = no_boxed_one(file); !words->empty()) {
    if (!other) p->stamp = fs::last_write_time(file, bad), p->size = fs::file_size(file, bad); // looked at, once
    note(name, "its new code is not taken: " + *words, true);
    return false;
  }
  const fs::path before = p->running;
  fs::path fresh;
  try {
    fresh = copy_of(name, file);
  } catch (const fs::filesystem_error& e) {
    return *words = std::string("the new library could not be copied: ") + e.what(), false;
  }
  if (!other) {
    p->stamp = fs::last_write_time(file, bad);
    p->size = fs::file_size(file, bad);
  }
  const bool coming = is_next(name, file); // of what is installed, and with files of its own beside it
  const bool another = loom::file_content_id_or_empty(utf8(fresh)) != loom::file_content_id_or_empty(utf8(before));
  Aside aside; // before it runs: what the one before kept is handed to it as it comes
  if (((coming || another) && !is_down(*p, words)) || !sets_aside(name, build_of(name, file, fresh, coming ? file.parent_path() / "assets" : p->assets_folder), coming ? file.parent_path() / "assets" : p->assets_folder, &aside, words)) {
    fs::remove(fresh, bad);
    note(name, "its new code is not taken: " + *words, true);
    return false;
  }
  const auto taken = [&] { // it is let in, and has not begun
    if (other) p->file = file; // beside which a boxed one's own files are, and it is handed them as it begins
    if (!coming) return;
    p->assets_folder = file.parent_path() / "assets";
    *p->assets = zen::Assets(p->assets_folder); // read anew as it begins, and drawn
    if (p->files) p->files = std::make_unique<zen::Watch>(p->assets_folder); // as it was loaded, by whoever makes it
  };
  const double from = now_ms();
  asking_for(owner, fresh, file, coming ? file.parent_path() / "assets" : p->assets_folder);
  Renewed made = renew(name, fresh);
  loom::ReloadResult& r = made.is;
  // Newer code that falls over what the one before kept does not take its place. The same code can do no better a second time: it
  // begins without that.
  std::string without;
  if (made.fell && !another) r.reloaded = true, without = set_aside(name, *made.fell);
  if (!r.reloaded && _undecided && _undecided->artifact == name) {
    // The new code waits for the person; the old goes on meanwhile, as it was.
    fs::remove(fresh, bad);
    Request held;
    held.kind = Request::Kind::Reload;
    held.name = held.artifact = name;
    held.owner = owner;
    held.asker = asker;
    held.file = utf8(file);
    held.reload_path = other ? utf8(file) : std::string();
    held.trusts = _trusting;
    not_after_all(name, aside);
    return hold(std::move(held), words);
  }
  const bool in_place = r.reloaded;
  if (!r.reloaded) {
    // Loom puts new code behind a weave in place only when both hear the same messages. A piece
    // that now hears others comes back as another weave, and what it keeps goes over by hand.
    zen::msg::Held held;
    try {
      if (!made.fell) held = zen::held_by(_bus, p->id);
      else if (const auto was = loom::admit(loom::parse(*made.fell), loom::schema_of<zen::msg::Held>()); was.ok()) held = loom::from_value<zen::msg::Held>(was.value());
    } catch (const std::exception&) { // it says no more what it kept
    }
    _kernel->unload(name);
    const std::string role = piece_role_prefix + name;
    loom::LoadResult l;
    l.ok = false, l.error = r.error;
    if (!made.fell) l = _kernel->load(name, utf8(fresh), role);
    say_policy_notes();
    if (l.ok && !begins(l.id)) _kernel->unload(name), l.ok = false, l.error = another_zengine;
    std::string failed;
    if (!l.ok) {
      failed = l.error.empty() ? r.error : l.error;
      not_after_all(name, aside);
      allow_again(name, before, p->boxed);
      asking_for(p->owner, before, p->file, p->assets_folder);
      l = _kernel->load(name, utf8(before), role);
      say_policy_notes();
      if (!l.ok) {
        note(name, "neither the new code nor the old could be loaded: " + l.error + "; the piece is gone", true);
        fs::remove(fresh, bad);
        _absent.push_back({false, p->owner, "neither its new code nor the old could be loaded",
                           {name, utf8(p->file), utf8(p->assets_folder), p->watch}, {}, p->stamp, p->size});
        unmount(*p);
        std::erase_if(_pieces, [&](const auto& each) { return each.get() == p; });
        remember_pieces();
        return *words = "neither the new code nor the old could be loaded: " + failed, false;
      }
      fs::remove(fresh, bad);
      fresh = before;
    } else taken();
    _granted.erase(p->id.value);
    p->id = l.id;
    p->screen->game.from = l.id;
    hold_to_box(*p, fresh);
    regrant(p->id), regrant_guests();
    begin(*p, mail);
    const zen::msg::Recall recall{held.kept};
    if (mail) (void)mail->send(p->id, recall);
    else tell(p->id, recall);
    if (!failed.empty()) {
      p->running = fresh;
      p->trouble = "the new code could not be loaded: " + failed;
      note(name, p->trouble + "; the old code goes on", true);
      return *words = p->trouble + "; the old code goes on", false;
    }
  } else {
    taken();
    hold_to_box(*p, fresh);
    regrant(p->id); // its decision may be another than the build before had
    begin(*p, mail); // it keeps its place, and is told again what it does not carry with it
  }
  p->running = fresh;
  p->trouble.clear();
  if (std::exchange(p->stopped, false)) p->paused = false;
  p->quits = false;
  const bool told = std::exchange(p->crashes, {}).n != 0 || other;
  if (other) {
    p->owner = owner;
    p->stamp = fs::last_write_time(file, bad), p->size = fs::file_size(file, bad);
  }
  drop_request(name, Request::Kind::Reload);
  const std::string own = aside.own ? with_its_own(aside) : "";
  const std::string came = coming ? came_in(name, own) : _trusting ? is_the_other(name) : "";
  if (told) remember_pieces(); // from now on it is loaded from there, after a restart too
  if (before != fresh) fs::remove(before, bad);
  if (!aside.own) has_taken_over(name, aside);
  if (aside.another) p->lacks.clear(), p->lacks_until = 0;
  if (!without.empty()) return *words = without, note(name, without, true), true;
  *words = !came.empty() ? came : std::format("new code is running in '{}' ({:.0f} ms{})", name, now_ms() - from,
                       r.reloaded ? ", in place" : ", as a new weave with what it kept") + (own.empty() ? "" : ", " + own);
  note(name, *words, false);
  if (aside.own) return opens_with(name, aside.own->name, aside.own_set, words);
  if (aside.copy && !is_as_it_was(name)) {
    p->aside = aside, p->aside_until = now_ms() + 5000;
    if (in_place) // it has it already, and whoever asked hears of it in the answer
      if (const std::string lacks = look_what_is_missing(*p); !lacks.empty()) *words += ". " + lacks;
  }
  return true;
}

void Session::unmount(Piece& p) {
  if (p.id.valid()) {
    own_settings(p, true), write_settings(p);
    put_down(p);
    _kernel->unload(p.name);
    _granted.erase(p.id.value);
    p.id = {};
    regrant_guests();
  }
  p.sounder.reset();
  p.screen.reset(); // its window closes with it
  std::error_code bad;
  fs::remove(p.running, bad);
}

bool Session::may_close_itself(const std::string& name) const {
  const apps::App* const a = _apps.named(name);
  return a && a->now;
}

void Session::close_ended() {
  std::vector<std::string> names;
  for (const auto& p : _pieces)
    if (p->ended) names.push_back(p->name);
  for (const std::string& name : names)
    if (const Piece* p = piece_named(name)) ends_by_a_change(*p);
  std::string words;
  for (const std::string& name : names) unload(name, &words), note(name, "it closed itself: " + words, false);
}

bool Session::unload(const std::string& name, std::string* words) {
  Piece* p = piece_named(name);
  if (!p && drop_request(name, Request::Kind::Piece)) {
    const std::string closed = was_closed(name);
    remember_pieces();
    return *words = closed.empty() ? "'" + name + "' was waiting for the person's decision, and waits no more" : closed, true;
  }
  if (Absent* a = absent_named(name); !p && a && !a->weave) {
    drop_absent(name);
    const std::string closed = was_closed(name);
    remember_pieces();
    return *words = closed.empty() ? "'" + name + "' did not run, and is not brought back any more; what it kept stays" : closed, true;
  }
  if (!p && _apps.named(name)) return *words = "'" + name + "' is closed already. `launch " + name + "` opens it", true;
  if (!p) return *words = no_piece(name) + (weave_named(name) ? ": `unload-weave " + name + "` takes it out" : ""), false;
  drop_request(name, Request::Kind::Reload);
  unmount(*p);
  std::erase_if(_pieces, [&](const auto& each) { return each.get() == p; });
  if (_windows_away.erase(name)) _windows_anew = true; // whoever opens it again wants to see it
  const std::string closed = was_closed(name);
  remember_pieces();
  *words = closed.empty() ? "'" + name + "' is unloaded; what it kept is put down, and comes back when a piece of that name is loaded" : closed;
  note(name, "unloaded; what it kept is put down", false);
  return true;
}

// ---- weaves with no window ----

Service* Session::weave_named(const std::string& name) {
  for (auto& w : _weaves)
    if (w->name == name) return w.get();
  return nullptr;
}

// The session's own roles are held from its start, so what is held says which a weave may not take.
bool Session::role_free(const std::string& role) const {
  return !role.empty() && !role.starts_with(piece_role_prefix) && !_bus.role_holder(role).valid();
}

bool Session::load_weave(const msg::LoadWeave& m, const std::string& owner, std::string* words) {
  if (!good_name(m.name)) return *words = "a weave's name is letters, digits, - and _, not '" + m.name + "'", false;
  if (*words = name_taken(m.name); !words->empty()) return false;
  if (_apps.named(m.name)) return *words = "'" + m.name + "' is an application here, and what it keeps goes by its name: call the weave something else", false;
  if (!good_role(m.role)) return *words = "a role is at most 100 letters, digits, `.`, - and _", false;
  for (const auto& w : _weaves)
    if (w->role == m.role) return *words = "the weave '" + w->name + "' holds the role '" + m.role + "' already", false;
  if (!role_free(m.role))
    return *words = "the role '" + m.role + "' is the session's own, a piece's or held", false;
  const fs::path file = path_of(m.path);
  std::error_code bad;
  if (*words = not_a_library(m.path); !words->empty()) return false;
  if (*words = no_boxed_one(file); !words->empty()) return false;

  auto w = std::make_unique<Service>();
  w->name = m.name, w->role = m.role, w->owner = owner, w->watch = m.watch;
  w->file = fs::absolute(file);
  w->stamp = fs::last_write_time(w->file, bad);
  w->size = fs::file_size(w->file, bad);
  asking_for(owner, {}, {}, {});
  _asking_role = m.role;
  do w->running = _options.home / "running" / std::format("weave-{}-{}{}", m.name, ++_copies, utf8(w->file.extension()));
  while (fs::exists(w->running));
  try {
    copy_whole(w->file, w->running);
  } catch (const fs::filesystem_error& e) {
    return *words = std::string("its library could not be copied to be loaded: ") + e.what(), false;
  }
  const loom::LoadResult r = _kernel->load("weave." + m.name, utf8(w->running), m.role);
  say_policy_notes();
  if (!r.ok) {
    fs::remove(w->running, bad);
    if (_undecided && _undecided->artifact == "weave." + m.name) {
      Request held;
      held.kind = Request::Kind::Weave;
      held.name = m.name;
      held.artifact = "weave." + m.name;
      held.owner = owner;
      held.file = utf8(w->file);
      held.weave = m;
      held.weave.path = utf8(w->file);
      return hold(std::move(held), words);
    }
    note(m.name, "could not be loaded: " + r.error, true);
    return *words = "it could not be loaded: " + r.error, false;
  }
  if (_kernel->accepts(r.id, zen::msg::Step::zen_name, zen::msg::Step::zen_version) && _kernel->accepts(r.id, zen::msg::Begin::zen_name, zen::msg::Begin::zen_version)) {
    _kernel->unload("weave." + m.name);
    fs::remove(w->running, bad);
    return *words = m.path + " is a piece, with a window of its own: `load " + m.name + " <path>` loads it", false;
  }
  drop_request(m.name, Request::Kind::Weave);
  drop_absent(m.name);
  Aside aside;
  if (!sets_aside(m.name, build_of(m.name, w->file, w->running, {}), {}, &aside, words)) {
    _kernel->unload("weave." + m.name);
    fs::remove(w->running, bad);
    note(m.name, "not loaded: " + *words, true);
    return false;
  }
  has_taken_over(m.name, aside);
  w->id = r.id, w->boxed = is_boxed(w->running);
  const Held::PickUp up = _held.pick_up(_bus, w->id, w->name, w->running); // its library may upgrade an older shape
  note(m.name, without_name(up.words, m.name), up.was != Held::PickUp::Was::PickedUp && up.was != Held::PickUp::Was::NothingKept);
  _weaves.push_back(std::move(w));
  regrant(_weaves.back()->id), regrant_guests();
  weave_begins(*_weaves.back());
  if (!_bringing_back) remember_pieces();
  *words = std::format("the weave '{}' is loaded at '{}' from {}; {}", m.name, m.role, m.path, without_name(up.words, m.name));
  note(m.name, std::format("a weave, loaded for {} at '{}' from {}", owner, m.role, m.path), false);
  return true;
}

bool Session::reload_weave(Service& w, const std::string& path, std::string* words,
                           const std::string& asker) {
  std::error_code bad;
  if (*words = path.empty() ? "" : no_library(path); !words->empty()) return false;
  const fs::path file = path.empty() ? w.file : fs::absolute(path_of(path)); // as for a piece, in `reload`
  const bool other = file != w.file;
  const std::string owner = other && !asker.empty() ? asker : w.owner;
  if (*words = no_boxed_one(file); !words->empty()) {
    if (!other) w.stamp = fs::last_write_time(file, bad), w.size = fs::file_size(file, bad);
    note(w.name, "its new code is not taken: " + *words, true);
    return false;
  }
  const auto taken = [&] {
    const bool told = std::exchange(w.crashes, {}).n != 0 || other;
    if (other) {
      w.file = file, w.owner = owner;
      w.stamp = fs::last_write_time(file, bad), w.size = fs::file_size(file, bad);
    }
    if (told) remember_pieces(); // from now on it is loaded from there, after a restart too
  };
  const fs::path before = w.running;
  fs::path fresh;
  do fresh = _options.home / "running" / std::format("weave-{}-{}{}", w.name, ++_copies, utf8(file.extension()));
  while (fs::exists(fresh));
  try {
    copy_whole(file, fresh);
  } catch (const fs::filesystem_error& e) {
    return *words = std::string("the new library could not be copied: ") + e.what(), false;
  }
  if (!other) {
    w.stamp = fs::last_write_time(file, bad);
    w.size = fs::file_size(file, bad);
  }
  const std::string kernel_name = "weave." + w.name;
  Aside aside;
  if (!is_down(w.id, w.name, words) || !sets_aside(w.name, build_of(w.name, file, fresh, {}), {}, &aside, words)) {
    fs::remove(fresh, bad);
    note(w.name, "its new code is not taken: " + *words, true);
    return false;
  }
  asking_for(owner, {}, {}, {});
  Renewed made = renew(kernel_name, fresh);
  loom::ReloadResult& r = made.is;
  if (made.fell) r.reloaded = true; // it is in place, and has only not what the one before kept
  if (!r.reloaded && _undecided && _undecided->artifact == kernel_name) {
    fs::remove(fresh, bad);
    Request held;
    held.kind = Request::Kind::Reload;
    held.name = w.name;
    held.artifact = kernel_name;
    held.owner = owner;
    held.asker = asker;
    held.file = utf8(file);
    held.reload_path = other ? utf8(file) : std::string();
    not_after_all(w.name, aside);
    return hold(std::move(held), words);
  }
  if (r.reloaded) drop_request(w.name, Request::Kind::Reload);
  if (r.reloaded) {
    has_taken_over(w.name, aside);
    w.running = fresh;
    fs::remove(before, bad);
    w.boxed = is_boxed(w.running);
    regrant(w.id);
    weave_begins(w);
    taken();
    *words = std::format("new code is running in the weave '{}', in place", w.name);
    if (made.fell) *words += "; " + set_aside(w.name, *made.fell);
    note(w.name, *words, made.fell.has_value());
    return true;
  }
  // Its state or what it hears changed: it comes back as a new weave, given what it kept through
  // the gate, which refuses a state of another shape and sets it aside.
  leave(w.id, "");
  (void)_held.put_down(_bus, w.id, w.name);
  _kernel->unload(kernel_name);
  loom::LoadResult l = _kernel->load(kernel_name, utf8(fresh), w.role);
  say_policy_notes();
  if (!l.ok) {
    const std::string failed = l.error.empty() ? r.error : l.error;
    fs::remove(fresh, bad);
    not_after_all(w.name, aside);
    allow_again(kernel_name, before, w.boxed);
    asking_for(w.owner, {}, {}, {});
    l = _kernel->load(kernel_name, utf8(before), w.role);
    say_policy_notes();
    if (l.ok) {
      w.id = l.id;
      regrant(w.id), regrant_guests();
      (void)_held.pick_up(_bus, w.id, w.name, before);
      weave_begins(w);
      note(w.name, "the new code could not be loaded: " + failed + "; the old code goes on", true);
      return *words = "the new code could not be loaded: " + failed + "; the old code goes on", false;
    }
    note(w.name, "neither the new code nor the old could be loaded; the weave is gone: " + l.error, true);
    _absent.push_back({true, w.owner, "neither its new code nor the old could be loaded",
                       {w.name, utf8(w.file), {}, w.watch}, w.role, w.stamp, w.size});
    std::erase_if(_weaves, [&](const auto& each) { return each.get() == &w; });
    remember_pieces();
    return *words = "neither the new code nor the old could be loaded: " + failed, false;
  }
  w.id = l.id, w.boxed = is_boxed(fresh);
  has_taken_over(w.name, aside);
  regrant(w.id), regrant_guests();
  drop_request(w.name, Request::Kind::Reload);
  const Held::PickUp up = _held.pick_up(_bus, w.id, w.name, fresh); // the new library may upgrade the old shape
  weave_begins(w);
  w.running = fresh;
  fs::remove(before, bad);
  taken();
  *words = std::format("new code is running in the weave '{}', as a new weave; {}", w.name, up.words);
  note(w.name, *words, up.was == Held::PickUp::Was::Refused || up.was == Held::PickUp::Was::Fell);
  return true;
}

bool Session::unload_weave(const std::string& name, std::string* words) {
  Service* w = weave_named(name);
  if (!w && drop_request(name, Request::Kind::Weave)) {
    remember_pieces();
    return *words = "the weave '" + name + "' was waiting for the person's decision; no more",
           true;
  }
  if (Absent* a = absent_named(name); !w && a && a->weave) {
    drop_absent(name);
    remember_pieces();
    return *words = "the weave '" + name + "' did not run, and is not brought back any more; what it kept stays", true;
  }
  if (!w) return *words = piece_named(name) ? "'" + name + "' is a piece: `unload " + name + "` takes it out" : "there is no weave called '" + name + "': `who` says who is here", false;
  drop_request(name, Request::Kind::Reload);
  leave(w->id, "");
  const Held::PutDown down = _held.put_down(_bus, w->id, w->name);
  _kernel->unload("weave." + w->name);
  std::error_code bad;
  fs::remove(w->running, bad);
  _granted.erase(w->id.value);
  std::erase_if(_weaves, [&](const auto& each) { return each.get() == w; });
  regrant_guests();
  remember_pieces();
  *words = "the weave '" + name + "' is unloaded; " + without_name(down.words, name);
  note(name, *words, down.was == Held::PutDown::Was::Failed);
  return true;
}

} // namespace living
