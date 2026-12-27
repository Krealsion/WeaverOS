#include "session.hpp"
#include "names.hpp"
#include "small.hpp"

#include <zengine/bitmap.hpp>
#include <zengine/input.hpp>
#include <zengine/kept.hpp>

#include <zen/bridge/channel.hpp>

#include <zen/content_id.hpp>

#include <handed.hpp>
#include <secret.hpp>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <format>
#include <fstream>
#include <iterator>
#include <set>
#include <cstdlib>
#include <stdexcept>

namespace living {

namespace {
constexpr std::size_t most_notes = 2000, most_pictures = 200, most_later = 10'000;

using log::as_said;

constexpr std::int64_t lately = 60 * 60; ///< seconds within which a second crash of the same code counts
std::int64_t seconds_now() { return std::int64_t(std::time(nullptr)); }

zen::msg::InputEvent event(zen::Event::Kind kind, std::int64_t which = 0, zen::Vector2 at = {}, std::string text = {}) {
  return {std::int64_t(kind), which, at.x, at.y, std::move(text)};
}

} // namespace

// ---- the session ----

Session::Session(Options options)
    : _options(std::move(options)), _wait(_bus), _held(_options.home / "held"),
      _apps(_options.home / "apps", _options.cut_at ? std::function<void()>([this] {
        before_change();
      }) : nullptr),
      _spaces(_options.home / "store"), _post(_options.home / "mail") {
  if (const char* core = std::getenv("LIVING_SESSION_CORE")) _core_build = loom::file_content_id_or_empty(core);
  // The process's start, which the launcher keeps for every core it runs; this core's own start.
  const char* since = std::getenv("LIVING_SESSION_SINCE");
  _core_started = local_time();
  _started = since != nullptr && *since != 0 ? since : _core_started;
  for (const char* sub : {"running", "held", "saves", "pictures"}) fs::create_directories(_options.home / sub);
  look_for_windows();
  // What earlier runs left loaded: nothing holds those copies now.
  std::error_code ignored;
  for (const auto& old : fs::directory_iterator(_options.home / "running", ignored))
    if (const std::string name = utf8(old.path().filename()); name.starts_with("piece-") || name.starts_with("weave-"))
      fs::remove(old.path(), ignored);

  note("", std::format("the session starts (pid {}), at home in {}{}", own_number(), utf8(_options.home), _options.sound ? ", with the pieces' sounds" : ""), false);
  if (const std::string open = secret::close_folder(_options.home); !open.empty()) note("", open, true);

  std::string error;
  if (!_store.open(utf8(_options.home / "loom-authority.json"), &error)) throw std::runtime_error(error);
  if (_options.developer) {
    note("", "DEVELOPER MODE IS ON: a piece with no decision, or rebuilt since one, is let in without "
             "asking and may say anything; each is noted as it comes in", false);
  } else {
    note("", "developer mode is off: a piece, weave or core with no decision, or rebuilt since "
             "one, waits for the person, who is asked in a dialog of the session's own", false);
  }
  // The test seam answers in place of the person, so it is for a test session alone: one with no
  // windows anyone sees, in a home no keeper keeps.
  if (!_options.approvals_answers.empty() || _options.root_least || _options.root_idle > 0 || _options.clock || _options.cut_at || _options.screen > 0 || !_options.stand_in.empty()) {
    if (!_options.headless || fs::exists(_options.home / "keeper.json"))
      throw std::runtime_error("--approvals-answer-file, --root-level, --root-seconds, --clock, --cut-at, --screen and --stand-in are for a headless test session in "
                               "a home of its own; this start is not one");
  }
  if (_options.root_least && _options.root_least < RootPipe::high) note("", "TEST SESSION: root's door lets in what runs at Medium integrity too", true);
  if (!_options.approvals_answers.empty()) {
    note("", "TEST SESSION: the person's answers are read from " +
                 utf8(_options.approvals_answers) + ", not asked in a dialog", true);
  }
  _asker = std::make_unique<Asker>(_options.approvals_answers);
  read_rebuilds();
  for (const apps::App& a : _apps.all()) // of one that was allowed before this was written down
    if (const loom::host::AuthorityRule* rule = _store.find(a.name); rule && rule->may_run && !_options.developer) had_a_yes(a.name, rule->content_id);
  read_decisions();
  _asker->take_programs(_presses.has_value());

  _display_gone = std::make_unique<DisplayGone>([this] {
    note("", "the display that its windows are on has gone, and the session ends by it; what is kept is put down first", true);
    keep_all();
  });

  _wait.watch_own([this] {
    loom::host::WaitSet set = _door ? _door->wait_set() : loom::host::WaitSet{};
    set.messages = waits_for_messages;
    if (_root_wake) set.handles.push_back(_root_wake->handle());
    return set;
  });

  mount_participants();
  watch_refusals();
  _kernel = std::make_unique<loom::Kernel>(_bus, approvals_policy());

  if (!_post.trouble().empty()) note("", _post.trouble(), true);
  open_door();
  finish_move();
  read_live();
  begin_apps();
  bring_back_pieces();
  _brought_back = true;
  if (_dropped) _apps.done_beside("dropping.json"); // pieces.json is without it by now
  _dropping.clear();
}

Session::~Session() {
  look_no_more();
  _root.reset();
  _asker.reset(); // a question still open is closed unanswered
  for (auto& p : _pieces) unmount(*p);
  _pieces.clear();
  for (auto& w : _weaves) {
    (void)_held.put_down(_bus, w->id, w->name);
    _kernel->unload("weave." + w->name);
  }
  _weaves.clear();
  _door.reset();
}

void Session::note(const std::string& piece, std::string words, bool trouble, bool heard) {
  words = short_of(as_said(words), 8000); // others' words are in it, and there is no end to those
  const std::string at = local_time();
  if (!_log) _log = std::make_unique<log::Book>(_options.home / "session.log");
  (void)_log->write(at, piece, words, trouble);
  const std::string line = std::format("{} {}{}{}\n", at, trouble ? "TROUBLE " : "",
                                       piece.empty() ? "" : "[" + piece + "] ", words);
  std::fputs(line.c_str(), trouble ? stderr : stdout);
  std::fflush(trouble ? stderr : stdout);
  if (!heard) return; // the log's alone
  _notes.push_back(msg::Note{_next_note++, piece, std::move(words), at, trouble});
  while (_notes.size() > most_notes) _notes.pop_front();
}

std::string Session::with_its_folder(const Piece& p, const std::string& words) const {
  std::error_code bad;
  if (!words.starts_with("There is no ") || fs::exists(p.assets_folder, bad) || is_installed(p.name, p.file)) return words;
  return words + std::format(" It was looked for in {}, and there is no such folder: `unload {}`, and load it again with `--assets <the folder it is in>`.", utf8(p.assets_folder), p.name);
}

void Session::complain(Piece& p, const std::string& said) {
  const std::string words = with_its_folder(p, said);
  if (words.empty() || p.complained.contains(words) || (p.boxed && !may_note(p))) return;
  p.complained.insert(words);
  note(p.name, words, true);
  p.trouble = words;
}

void Session::complain_as_drawn(Piece& p) {
  if (!p.screen->wished()) return;
  for (const std::string& words : p.screen->painter().complaints()) complain(p, words);
  for (const std::string& words : p.assets->complaints()) complain(p, words);
}

void Session::say_policy_notes() {
  const auto& all = _store.notes();
  for (; _policy_notes_said < all.size(); ++_policy_notes_said) note("", all[_policy_notes_said], false);
}

std::string Session::who(loom::WeaveId sender) const {
  for (const auto& p : _pieces)
    if (p->id == sender) return "the piece " + p->name;
  for (const auto& w : _weaves)
    if (w->id == sender) return "the weave " + w->name;
  if (_door) {
    for (const loom::Connection& c : _door->connections())
      if (c.session == sender) return c.established_name;
  }
  if (_root && _root->speaks(sender)) return _root->by() + ", as root";
  return "the session";
}

Piece* Session::piece_of(loom::WeaveId id) {
  for (auto& p : _pieces)
    if (p->id == id) return p.get();
  return nullptr;
}

Piece* Session::piece_named(const std::string& name) {
  for (auto& p : _pieces)
    if (p->name == name) return p.get();
  return nullptr;
}

std::string Session::no_piece(const std::string& name) const {
  std::string here;
  for (const auto& p : _pieces) here += (here.empty() ? "" : ", ") + p->name;
  for (const auto& w : _weaves)
    if (w->name == name) return "'" + name + "' is a weave, which has no window";
  for (const Request& r : _requests)
    if (r.name == name) return "'" + name + "' waits for the person's decision, and does not run yet";
  for (const Absent& a : _absent)
    if (a.load.name == name) return "'" + name + "' does not run: " + a.why;
  if (_apps.named(name)) return "'" + name + "' is closed: `launch " + name + "` opens it";
  return "there is no piece called '" + name + "'" + (here.empty() ? ", and none runs here" : "; those that run here are " + here);
}

// ---- the door ----

void Session::read_guests(bool again) {
  const fs::path file = _options.home / "guests.json";
  const std::string text = read_file(file).value_or("");
  if (again && text == _guests_text) return;
  const auto all = zen::Kept::from_text(text);
  const zen::Kept* rows = all ? all->find("guests") : nullptr;
  if (!rows || !rows->list()) {
    const std::string why = utf8(file) + " is not a guests file: it wants {\"listen\": \"7766\", \"guests\": [{\"name\": ..., \"credential\": ...}]}";
    if (!again) throw std::runtime_error(why);
    _guests_text = text; // said once; whoever was a guest is one still
    return note("", why + "; the guests are who they were", true);
  }
  std::map<std::string, Guest> guests;
  for (const zen::Kept& row : *rows->list()) {
    const zen::Kept *n = row.find("name"), *c = row.find("credential"), *print = row.find("credential_sha256"), *p = row.find("person"), *who = row.find("readers");
    const auto said = [](const zen::Kept* k) { return k && k->as_text() ? *k->as_text() : std::string{}; };
    // A row with both is no pass: whoever can read the file has its secret.
    if (!n || !n->as_text() || (said(c).empty() && said(print).size() != 64)) continue;
    const std::string& name = *n->as_text();
    const auto twin = std::ranges::find_if(guests, [&](const auto& g) { return same_name(g.first, name); });
    // The mail and the lock know who asks by the name alone, so a guest is called nothing that is loaded.
    const bool loaded = std::ranges::any_of(_pieces, [&](const auto& x) { return same_name(x->name, name); }) ||
                        std::ranges::any_of(_weaves, [&](const auto& x) { return same_name(x->name, name); });
    if (!good_name(name) || same_name(name, "all") || same_name(name, "root") || twin != guests.end() || loaded) {
      note("", "guest '" + name + "' in guests.json is passed over: " +
                   (twin != guests.end() ? "'" + twin->first + "' is a guest already, and names that differ in case alone are one"
                    : loaded             ? std::string("something that is loaded here is called so")
                                         : std::string("a name is letters, digits, - and _, and not `all` or `root`")), true);
      continue;
    }
    Guest g{said(c), said(c).empty() ? said(print) : "", p && p->as_bool().value_or(false), {}};
    if (who && who->list())
      for (const zen::Kept& each : *who->list())
        if (each.as_text()) g.readers.insert(*each.as_text());
    if (again && !_guests.contains(name)) note("", "'" + name + "' may come in from now on, as guests.json says", false);
    guests[name] = std::move(g);
  }
  // Whoever is no guest any more, or came in by a secret that is none now, goes at once.
  const auto same = [](const Guest& a, const Guest& b) { return a.credential == b.credential && a.fingerprint == b.fingerprint; };
  if (_door)
    for (const loom::Connection& c : _door->connections()) {
      const auto was = _guests.find(c.established_name), is = guests.find(c.established_name);
      if (was == _guests.end() || (is != guests.end() && same(was->second, is->second)) || !_door->disconnect(c.connection)) continue;
      note("", "'" + c.established_name + "' is let go: guests.json " + (is == guests.end() ? "names it no more" : "has another secret for it"), false);
    }
  _guests = std::move(guests), _guests_text = text;
}

void Session::open_door() {
  const fs::path file = _options.home / "guests.json";
  if (!fs::exists(file)) {
    // Who may come is for the person to say: the file names no one, and says how to add one.
    const std::string how = "a guest is one row of `guests`: {\"name\": \"<its name>\", "
                            "\"credential\": \"<a secret only it knows>\"}, and for a person also \"person\": true "
                            "and \"readers\": [\"<who else may read their log>\"]; the session reads "
                            "this file again when a name it does not know knocks";
    zen::Kept guests(zen::Kept::Map{});
    guests["listen"] = std::to_string(_options.listen);
    guests["how"] = how;
    guests["guests"] = zen::Kept(zen::Kept::List{});
    if (!write_file(file, guests.to_text())) throw std::runtime_error("could not write " + utf8(file));
    note("", "wrote " + utf8(file) + ", which names no guest yet, so no one can come in; " + how,
         false);
  }
  read_guests(false);
  const zen::Kept guests = zen::Kept::from_text(_guests_text).value_or(zen::Kept{});
  const zen::Kept* listen = guests.find("listen");
  std::int64_t port = 7766;
  if (listen) {
    port = 0;
    if (const auto whole = listen->as_whole()) port = *whole;
    else if (const std::string* text = listen->as_text())
      (void)std::from_chars(text->data(), text->data() + text->size(), port);
  }
  if (port < 1 || port > 65535) throw std::runtime_error(utf8(file) + ": \"listen\" is a port, a number from 1 to 65535");
  _port = std::uint16_t(port);

  std::string error;
  if (!loom::bridge_net_init(&error)) throw std::runtime_error(error);
  if (const unsigned long other = who_listens(_port))
    throw std::runtime_error(std::format("the door could not open on 127.0.0.1:{}: the process {} listens there already. Is "
                                         "another session up? \"listen\" in {} names the port",
                                         _port, other, utf8(file)));
  if (const std::string stranger = stranger_listens(_port); !stranger.empty())
    throw std::runtime_error(std::format("the door could not open on 127.0.0.1:{}: a program of the account '{}' listens there. It may be there to be "
                                         "told what is meant for this session. \"listen\" in {} names the port", _port, stranger, utf8(file)));
  const loom::socket_t listener = loom::bridge_listen_tcp(_port, &error);
  if (listener == loom::kInvalidSocket)
    throw std::runtime_error(std::format("the door could not open on 127.0.0.1:{} ({}): is another session up?", _port, error));
  _door = std::make_unique<loom::BridgeServer>(_bus, listener, [this](const loom::ConnectionRequest& asked) {
    // A guest's Loom host speaks Loom's own encoding. A program that is not written in C++, a
    // Python script say, adds "+compat" to the name it gives and speaks Zen's JSON envelope.
    loom::ConnectionRequest r = asked;
    const bool compat = r.claimed_name.ends_with("+compat");
    if (compat) r.claimed_name.resize(r.claimed_name.size() - 7);
    // Somebody may have been let in, or given another secret, since the file was read.
    read_guests(true);
    const auto row = _guests.find(r.claimed_name);
    const auto knows = [&](const Guest& g) { return !g.credential.empty() ? g.credential == r.credential : !r.credential.empty() && g.fingerprint == secret::sha256(r.credential); };
    if (row == _guests.end()) {
      note("", "refused a guest who said it was '" + r.claimed_name + "': the guests file names no one so", true);
      return loom::ConnectionVerdict::refuse("this session knows no guest called '" + r.claimed_name + "'");
    }
    if (!knows(row->second)) {
      note("", "refused '" + r.claimed_name + "': its credential is not the one in the guests file", true);
      return loom::ConnectionVerdict::refuse("that is not '" + r.claimed_name + "''s credential");
    }
    if (const HeldBack* h = held_back(r.claimed_name)) {
      note("", "turned '" + r.claimed_name + "' away: it is held by " + h->by, false, false);
      return loom::ConnectionVerdict::refuse("you are held by " + h->by + " since " + h->at + (h->why.empty() ? "" : ": " + h->why) + ". Only they lift it; trying again changes nothing");
    }
    loom::ConnectionAdmitted a;
    a.grant = guests_grant(); // and, once it is in, what the loaded ones hear (speech.cpp)
    a.established_name = r.claimed_name;
    if (compat) a.encoding = loom::PayloadEncoding::Compat;
    note("", "admitted guest '" + r.claimed_name + (compat ? "' (speaking JSON)" : "'") + " as a guest", false, false);
    return loom::ConnectionVerdict::admit(std::move(a));
  });
  _door->on_connection([this](const loom::Connection& c) {
    if (c.state == loom::ConnectionState::Admitted) regrant(c.session); // before anything it says is heard
    else if (c.state == loom::ConnectionState::Closed) _granted.erase(c.session.value);
  });
  note("", std::format("the door is open on 127.0.0.1:{} for {} guest(s) named in guests.json", _port, _guests.size()), false);
  // Whose door it is, by which a guest knows it from another program's that has the port one day (core/door).
  const std::string began = living::began(own_number());
  const std::string door = std::format("{{\n  \"listen\": \"127.0.0.1:{}\",\n  \"pid\": \"{}\",{}\n  \"started\": \"{}\"\n}}\n", _port, own_number(),
                                       began.empty() ? "" : "\n  \"began\": \"" + began + "\",", _started);
  write_file(_options.home / "door.json", door);
  // Once more for each account that has a pass, where it may read it (keeper/home.cpp): it sees nothing else in here.
  std::error_code none;
  for (const auto& each : fs::directory_iterator(_options.home / "passes", none)) {
    bool told = !each.is_directory(none);
    for (int tries = 0; !told && tries < 20; ++tries) { // it may be reading it now
      if (tries) SDL_Delay(50);
      told = write_file(each.path() / "door.json", door);
    }
    if (!told) note("", utf8(each.path() / "door.json") + " could not be written, so the guest it is for cannot tell this door, and says nothing at it", true);
  }
}

// ---- what is kept across a restart ----

namespace {
using Held = living::Held;
} // namespace

bool Session::put_down(Piece& p) {
  // Not before it has picked up what it kept: its fresh start would be written over that.
  if (!p.id.valid() || p.to_pick_up) return false;
  const Held::PutDown done = _held.put_down(_bus, p.id, p.name);
  see_unkept(p, done);
  return done.was == Held::PutDown::Was::Written;
}

void Session::pick_up_waiting() {
  for (auto& p : _pieces) {
    if (!std::exchange(p->to_pick_up, false)) continue;
    const Held::PickUp got = _held.pick_up(_bus, p->id, p->name);
    // What it kept has the folder in it that its files were in then, which is another after an upgrade. Said again, as
    // after new code, it looks where they are.
    if (got.was == Held::PickUp::Was::PickedUp ? !p->boxed : got.was == Held::PickUp::Was::Fell) begin(*p, nullptr); // one that fell was made anew
    note(p->name, without_name(got.words, p->name), got.was != Held::PickUp::Was::PickedUp && got.was != Held::PickUp::Was::NothingKept);
    p->fresh = true;
    if (got.was != Held::PickUp::Was::PickedUp) p->aside.reset(); // that was said by itself, and what it kept lies beside
    p->lacks_said = look_what_is_missing(*p);
    if (got.was == Held::PickUp::Was::Fell) could_not_take_up(*p, got);
    else say_what_was_not_kept(*p);
  }
  // And what is meant, or set, counts before what it remembers of that: before its first picture, where it says so soon.
  for (auto& p : _pieces)
    if (p->set.lay && p->id.valid() && p->steps_taken < 3) p->set.lay = !lay_settings(*p);
}

int Session::keep_all(bool by_the_clock) {
  int n = 0;
  if (!by_the_clock)
    for (auto& p : _pieces) own_settings(*p, true), write_settings(*p);
  for (auto& p : _pieces) // what one kept before it was changed live stands until it has borne that, or ends in good order
    if (!by_the_clock || now_ms() >= p->tried_until) n += put_down(*p) ? 1 : 0;
  for (auto& w : _weaves) {
    const Held::PutDown down = _held.put_down(_bus, w->id, w->name);
    if (down.was == Held::PutDown::Was::Written) ++n;
    if (down.was == Held::PutDown::Was::Failed) note(w->name, without_name(down.words, w->name), true);
  }
  return n;
}

bool Session::remember_pieces() {
  zen::Kept::List pieces, weaves;
  const auto add = [&](bool weave, const std::string& name, const std::string& path, const std::string& assets,
                       const std::string& role, const std::string& owner, bool watch, const Crashes& crashes, const std::string& since = {}) {
    zen::Kept row(zen::Kept::Map{});
    row["name"] = name, row["path"] = path, row["owner"] = owner, row["watch"] = watch;
    if (weave) row["role"] = role;
    else row["assets"] = assets;
    if (!since.empty()) row["since"] = since;
    if (!weave && is_installed(name, path_of(path))) row["installed"] = true; // and which of its versions is its folder's to say
    if (crashes.n) row["crashes"] = crashes.n, row["crashed_at"] = crashes.at, row["crashed_build"] = crashes.build;
    (weave ? weaves : pieces).push_back(std::move(row));
  };
  for (const auto& p : _pieces)
    add(false, p->name, utf8(p->file), utf8(p->assets_folder), {}, p->owner, p->watch, p->crashes, p->since);
  for (const auto& w : _weaves) add(true, w->name, utf8(w->file), {}, w->role, w->owner, w->watch, w->crashes);
  // What waits for the person is remembered as loaded, so that it is asked about again after a
  // restart and not forgotten; and what did not run this time is tried again the next.
  for (const Request& r : _requests) {
    if (r.kind == Request::Kind::Piece) add(false, r.load.name, r.load.path, r.load.assets, {}, r.owner, r.load.watch, {});
    if (r.kind == Request::Kind::Weave) add(true, r.weave.name, r.weave.path, {}, r.weave.role, r.owner, r.weave.watch, {});
  }
  for (const Absent& a : _absent)
    if (!request_named(a.load.name)) add(a.weave, a.load.name, a.load.path, a.load.assets, a.role, a.owner, a.load.watch, a.crashes);
  zen::Kept all(zen::Kept::Map{});
  all["pieces"] = zen::Kept(std::move(pieces));
  all["weaves"] = zen::Kept(std::move(weaves));
  const bool ok = write_file(_options.home / "pieces.json", all.to_text());
  if (!ok) note("", "pieces.json could not be written", true);
  return ok;
}

std::string Session::brought_down(bool* weave) {
  const fs::path file = _options.home / "crashed";
  const auto said = read_file(file); // the copy that ran: `piece-<name>-<n>.dll` or `weave-<name>-<n>.dll`
  std::error_code bad;
  fs::remove(file, bad);
  if (!said) return {};
  std::string stem = utf8(path_of(*said).stem());
  *weave = stem.starts_with("weave-");
  if (!*weave && !stem.starts_with("piece-")) return {};
  stem = stem.substr(6);
  const auto dash = stem.rfind('-');
  return dash == std::string::npos ? std::string() : stem.substr(0, dash);
}

void Session::bring_back_pieces() {
  bool weave_did = false;
  const std::string culprit = brought_down(&weave_did);
  const auto bytes = read_file(_options.home / "pieces.json");
  if (!bytes) return go_on_with_apps();
  auto all = zen::Kept::from_text(*bytes);
  zen::Kept* rows = all ? all->find("pieces") : nullptr;
  if (!rows || !rows->list()) return note("", "pieces.json is not a list of pieces, so none was brought back", true), go_on_with_apps();
  _bringing_back = true;
  int back = 0, lost = 0;
  const auto bring = [&](zen::Kept& row, bool weave) {
    const auto text = [&](const char* key) {
      const zen::Kept* k = row.find(key);
      return k && k->as_text() ? *k->as_text() : std::string{};
    };
    const auto whole = [&](const char* key) {
      const zen::Kept* k = row.find(key);
      return k ? k->as_whole().value_or(0) : std::int64_t(0);
    };
    const zen::Kept* watch = row.find("watch");
    Absent a{weave, text("owner"), {}, {text("name"), text("path"), text("assets"), watch && watch->as_bool().value_or(false)}, text("role")};
    if (!weave && a.load.name == _dropping) return;
    if (const zen::Kept* ours = row.find("installed"); !weave && ours && ours->as_bool().value_or(false)) {
      const fs::path library = installed_library(a.load.name, path_of(a.load.path));
      a.load.path = utf8(library), a.load.assets = utf8(library.parent_path() / "assets");
    }
    // Twice within an hour with the same code, and it is not brought back until its code is another.
    Crashes crashes{int(whole("crashes")), whole("crashed_at"), text("crashed_build")};
    const std::string build = loom::file_content_id_or_empty(a.load.path);
    if (crashes.build != build || (crashes.n < 2 && seconds_now() - crashes.at > lately)) crashes = {};
    if (a.load.name == culprit && weave == weave_did && !(!weave && fell_by_a_change(culprit))) {
      crashes = {crashes.n + 1, seconds_now(), build};
      note(culprit, "it brought the session down", true);
      // Written down before it begins, as it may do it again while it does, and this would count it as the first each time.
      row["crashes"] = crashes.n, row["crashed_at"] = crashes.at, row["crashed_build"] = crashes.build;
      if (!write_file(_options.home / "pieces.json", all->to_text())) note("", "pieces.json could not be written", true);
    }
    std::string words;
    if (_options.alone) words = "the session went down again and again, so it was started with nothing in it";
    else if (crashes.n >= 2) words = "it brought the session down twice within an hour, and waits for other code";
    else if (weave ? load_weave({a.load.name, a.load.path, a.role, a.load.watch}, a.owner, &words)
                   : load(a.load, a.owner, nullptr, &words)) {
      if (Piece* p = weave ? nullptr : piece_named(a.load.name)) {
        p->crashes = crashes;
        if (const std::string since = text("since"); !since.empty()) p->since = since;
      }
      if (Service* w = weave ? weave_named(a.load.name) : nullptr) w->crashes = crashes;
      ++back;
      return;
    }
    if (request_named(a.load.name)) return; // it waits for the person
    ++lost;
    note(a.load.name, "was not brought back: " + words + ". It is remembered: `reload` tries it again, `unload` forgets it", true);
    std::error_code bad;
    a.why = words, a.crashes = crashes;
    a.stamp = fs::last_write_time(path_of(a.load.path), bad);
    a.size = bad ? 0 : fs::file_size(path_of(a.load.path), bad);
    _absent.push_back(std::move(a));
  };
  // The weaves first: the pieces may ask them for something as soon as they begin.
  if (zen::Kept* weaves = all->find("weaves"); weaves && weaves->list())
    for (zen::Kept& row : *weaves->list()) bring(row, true);
  for (zen::Kept& row : *rows->list()) bring(row, false);
  go_on_with_apps();
  _bringing_back = false;
  drain();
  pick_up_waiting();
  drain();
  note("", std::format("brought back {} weave(s) and piece(s){}", back, lost ? std::format(", and {} could not be", lost) : ""), lost > 0);
  remember_pieces();
}

// ---- what a guest does ----

std::int64_t Session::give(Piece& p, const std::vector<std::string>& doing, std::string* trouble) {
  using Kind = zen::Event::Kind;
  std::vector<std::vector<zen::msg::InputEvent>> batches;
  for (const std::string& each : doing) {
    const std::size_t colon = each.find(':');
    const std::string what = each.substr(0, colon), with = colon == std::string::npos ? "" : each.substr(colon + 1);
    const auto key = [&]() -> std::int64_t {
      const zen::Key k = zen::key_named(with);
      if (with.empty()) *trouble = what + " wants a key, as in " + what + ":Space";
      else if (k == zen::Key::None)
        *trouble = "there is no key called '" + with + "': they are called Space, Enter, Escape, Left, A, F5 and the like" +
                   (with.find(' ') != std::string::npos ? ", and each thing to do is said by itself" : "");
      return std::int64_t(k);
    };
    const auto point = [&]() -> std::optional<zen::Vector2> {
      const std::size_t comma = with.find(',');
      if (comma == std::string::npos || with.find_first_not_of("0123456789.,-") != std::string::npos) return std::nullopt;
      try {
        return zen::Vector2{std::stod(with.substr(0, comma)), std::stod(with.substr(comma + 1))};
      } catch (const std::exception&) {
        return std::nullopt;
      }
    };
    static const std::set<std::string> at_a_place{"move", "down", "up", "right-down", "right-up", "right-click"};
    if (at_a_place.contains(what) && !point()) {
      *trouble = what + " wants a place in the window, as in " + what + ":120,80, and not '" + with + "'";
    } else if ((what == "click" || what == "down" || what == "right-click" || what == "right-down") && point() && !zen::Rectangle(0, 0, p.screen->game.size.x, p.screen->game.size.y).contains(*point())) {
      *trouble = std::format("{} is outside of {}'s window, which is {:.0f} wide and {:.0f} high", with, p.name, p.screen->game.size.x, p.screen->game.size.y);
    } else if (what == "press") {
      const std::int64_t k = key();
      batches.push_back({event(Kind::KeyDown, k)});
      batches.push_back({event(Kind::KeyUp, k)});
    } else if (what == "hold") {
      batches.push_back({event(Kind::KeyDown, key())});
    } else if (what == "release") {
      batches.push_back({event(Kind::KeyUp, key())});
    } else if (what == "type" && with.empty()) {
      *trouble = "type wants words, as in \"type:some words\"";
    } else if (what == "type") {
      batches.push_back({event(Kind::Typed, 0, {}, with)});
    } else if (what == "wheel") {
      double by = 0;
      try {
        by = std::stod(with);
      } catch (const std::exception&) {
        *trouble = "wheel wants a number, as in wheel:-3, and not '" + with + "'";
      }
      batches.push_back({event(Kind::Wheel, 0, {0, by})});
    } else if (what == "move" && point()) {
      batches.push_back({event(Kind::MouseMove, 0, *point())});
    } else if (what == "down" && point()) { // with `move:` and `up:`, a drag
      batches.push_back({event(Kind::MouseMove, 0, *point()), event(Kind::MouseDown, 0, *point())});
    } else if (what == "up" && point()) {
      batches.push_back({event(Kind::MouseMove, 0, *point()), event(Kind::MouseUp, 0, *point())});
    } else if ((what == "right-down" || what == "right-up" || what == "right-click") && point()) {
      const std::int64_t right = std::int64_t(zen::Mouse::Right);
      if (what != "right-up")
        batches.push_back({event(Kind::MouseMove, 0, *point()), event(Kind::MouseDown, right, *point())});
      if (what != "right-down")
        batches.push_back({event(Kind::MouseMove, 0, *point()), event(Kind::MouseUp, right, *point())});
    } else if (what == "click" && with.empty()) {
      *trouble = "click wants words that stand in the window, or a place in it, as in \"click:Count one more\" or click:120,80";
    } else if (what == "click") {
      std::optional<zen::Vector2> at = point();
      if (!at) {
        for (const zen::Mark& m : p.screen->game.marks) {
          if (m.kind == zen::Mark::Kind::Text && m.text.find(with) != std::string::npos) {
            at = m.covers().center();
            break;
          }
        }
        if (!at) *trouble = "nothing on " + p.name + "'s screen says '" + with + "' to click on: `read " + p.name + "` has the words that are on it";
      }
      if (at) {
        batches.push_back({event(Kind::MouseMove, 0, *at), event(Kind::MouseDown, 0, *at)});
        batches.push_back({event(Kind::MouseUp, 0, *at)});
      }
    } else {
      *trouble = "'" + each + "' is not press:, hold:, release:, type:, click:, move:, down:, up:, right-down:, "
                 "right-up:, right-click: or wheel:";
      if (zen::key_named(each) != zen::Key::None) *trouble = "what is to be done with the key " + each + " is not said, as in press:" + each;
    }
    if (!trouble->empty()) return 0;
  }
  if (p.later.size() + batches.size() > most_later) return *trouble = std::format("'{}' has {} things to do before this, one a step, and {} is the most", p.name, p.later.size(), most_later), 0;
  for (auto& b : batches) p.later.push_back(std::move(b));
  return p.steps_taken + std::int64_t(p.later.size());
}

void Session::step(Piece& p, int times) {
  zen::msg::Step s;
  s.dt = dt;
  s.times = times;
  p.told_size = p.screen->game.size;
  s.width = p.told_size.x;
  s.height = p.told_size.y;
  if (p.fresh && times > 0) {
    // After new code, what is held down is no longer what the piece thinks; nor may the time be, which it took up with what it kept.
    s.events.push_back(event(zen::Event::Kind::Unfocused));
    p.clock.again();
    p.fresh = false;
  }
  if (times > 0) { // only to be looked at, it is told nothing, and what somebody did waits for the next
    s.events.insert(s.events.end(), p.screen->game.events.begin(), p.screen->game.events.end());
    p.screen->game.events.clear();
    if (!p.later.empty()) {
      s.events.insert(s.events.end(), p.later.front().begin(), p.later.front().end());
      p.later.pop_front();
    }
    p.clock.tell(s.events, running_for());
    p.step += times;
    ++p.steps_taken;
  }
  s.number = p.step;
  p.said = 0;
  tell(p.id, s);
  if (times > 0) tell(_desk_id, Stepped{p.name, p.steps_taken});
}

/// What is in a window is laid out for its size at once: also when no time went by since the last step, and in one that rests or is
/// paused. That is no step, and it is told of nothing else.
void Session::fits_anew(loom::WeaveId id) {
  Piece* p = piece_of(id);
  if (!p || p->stopped || p->told_size == zen::Vector2{} || p->told_size == p->screen->game.size || p->out_of_sight()) return;
  const Worked work;
  step(*p, 0);
  drain();
  if ((p = piece_of(id)) && p->boxed) held_up(*p, work, 500);
}

void Session::drive(Piece& p, const std::string& what) {
  if (what == "pause") p.paused = true;
  else if (what == "play") p.paused = p.quits = false;
  else if (what == "show") {
    p.screen->reveal();
#if !defined(_WIN32)
    if (SDL_Window* const w = p.window ? SDL_GetWindowFromID(p.window) : nullptr) SDL_RaiseWindow(w); // on Windows whoever asked for it gives it the front
#endif
  }
  else if (what == "put-away") {
    SDL_Event closes{};
    closes.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED, closes.window.windowID = p.window;
    (void)p.screen->take(closes);
  }
  else if (what == "step") p.paused = true, step(p, 1);
  else if (what == "again") {
    forget_files(p); // it begins with them as they are now, and in no trouble for what was before
    tell_files(p);
    tell(p.id, zen::msg::Recall{zen::as_bytes(zen::Kept(zen::Kept::Map{}).to_bytes())});
    p.paused = p.quits = false;
    p.fresh = p.set.lay = true;
  }
}

bool Session::picture(Piece& p, msg::Pictured* out, std::string* trouble) {
  if (p.screen->game.picture.ink.empty()) return *trouble = "'" + p.name + "' has drawn nothing yet", false;
  zen::Bitmap bm;
  try {
    p.screen->show(signs_over(p), &bm);
    complain_as_drawn(p);
  } catch (const std::exception& e) {
    return *trouble = std::string("it could not be drawn: ") + e.what(), false;
  }
  if (bm.width <= 0) return *trouble = "'" + p.name + "' has no window to take a picture of", false;
  const fs::path folder = _options.home / "pictures";
  const fs::path file = folder / std::format("{}-{}-{}.png", p.name, p.step, ++_pictures);
  if (!write_file(file, zen::write_png(bm))) return *trouble = "the picture could not be written to " + utf8(file), false;
  // The oldest go, so that a day of pictures does not fill the disk.
  std::vector<fs::directory_entry> all;
  std::error_code bad;
  for (const auto& e : fs::directory_iterator(folder, bad)) {
    // Only what it wrote itself: `<piece>-<step>-<n>.png`.
    const std::string stem = utf8(e.path().stem());
    const auto n = stem.rfind('-'), of = n == std::string::npos || n == 0 ? n : stem.rfind('-', n - 1);
    if (of != std::string::npos && of > 0 && e.path().extension() == ".png" &&
        stem.find_first_not_of("0123456789-", of) == std::string::npos)
      all.push_back(e);
  }
  if (all.size() > most_pictures) {
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.last_write_time() < b.last_write_time(); });
    for (std::size_t i = 0; i + most_pictures < all.size(); ++i) fs::remove(all[i].path(), bad);
  }
  *out = {p.name, utf8(file), p.step, bm.width, bm.height};
  return true;
}

namespace {
/// Said of one that runs, while the folder that its library came from is not there: it runs a copy, so nothing else shows it.
/// Nothing for one on another PC, which may take its time to answer.
std::string folder_gone(const std::string& name, const fs::path& library) {
  std::error_code none;
  const fs::path folder = library.parent_path();
  if (!on_a_disk_here(utf8(library)) || fs::exists(folder, none) || none) return {};
  return "its folder is not there any more: " + utf8(folder) + ". It runs on, and does not come back after a restart. `move " + name + " <where it is now>` tells whoever has to know";
}
} // namespace

msg::Status Session::status() const {
  msg::Status s;
  s.home = utf8(_options.home);
  s.started = _started;
  const char* core = std::getenv("LIVING_SESSION_CORE");
  s.loom = std::format("in the core {}, running since {}", core != nullptr ? core : "of its own", _core_started);
  s.pid = own_number();
  s.developer = _options.developer;
  for (const auto& w : _weaves)
    s.weaves.push_back(std::format("{} at {}, {}'s{}{}", w->name, w->role, w->owner, w->watch ? ", watched" : "", [&] { const std::string gone = folder_gone(w->name, w->file); return gone.empty() ? "" : "; " + gone; }()));
  for (const auto& p : _pieces) {
    s.pieces.push_back({p->name, p->owner, utf8(p->file), utf8(p->assets_folder), p->step, p->paused,
                        p->screen->game.picture.rests, p->watch, !p->screen->hidden(), !p->making.wrong.empty() ? "what was saved last does not build, and what runs is from before: " + p->making.wrong : !p->trouble.empty() ? p->trouble : folder_gone(p->name, p->file)});
  }
  for (const Absent& a : _absent) {
    if (a.weave) s.weaves.push_back(std::format("{} at {}, {}'s, NOT RUNNING: {}", a.load.name, a.role, a.owner, a.why));
    else s.pieces.push_back({a.load.name, a.owner, a.load.path, a.load.assets, 0, false, false, a.load.watch, false, "not running: " + a.why});
  }
  if (_door) {
    for (const loom::Connection& c : _door->connections())
      if (c.state == loom::ConnectionState::Admitted) s.guests.push_back(c.established_name);
  }
  return s;
}

msg::Notes Session::notes_since(const std::string& piece, std::int64_t since) const {
  msg::Notes out;
  out.next = _next_note;
  for (const msg::Note& n : _notes) {
    if (n.n < since) continue;
    if (!piece.empty() && n.piece != piece) continue;
    out.notes.push_back(n);
    if (out.notes.size() >= 200) {
      out.next = n.n + 1;
      break;
    }
  }
  return out;
}

// ---- running ----

void Session::drain() {
  const std::size_t before = _trapped.size();
  const Worked work;
  try {
    _bus.drain_until_idle();
  } catch (const std::exception& e) {
    note("", std::string("a participant threw, and the session goes on: ") + e.what(), true);
  } catch (...) {
    note("", "a participant threw something that is no exception, and the session goes on", true);
  }
  // The box ends a step two seconds after it began, by the clock. Where the processor was at it for much less, the PC was
  // asleep in the middle, or busy with others.
  if (_trapped.size() > before && work.by_clock() >= 2000 && work.ms() < 1000)
    for (std::size_t i = before; i < _trapped.size(); ++i) _overtaken.insert(_trapped[i].value);
}

void Session::look_for_new_code() {
  for (std::size_t i = 0; i < _weaves.size(); ++i) {
    Service& w = *_weaves[i];
    if (!w.watch || held_back(w.owner)) continue;
    std::error_code bad;
    const auto stamp = fs::last_write_time(w.file, bad);
    const auto size = bad ? 0 : fs::file_size(w.file, bad);
    if (bad || size == 0 || (stamp == w.stamp && size == w.size)) {
      w.newer = {};
      continue;
    }
    if (w.newer.stands(w.file, stamp, size)) {
      std::string words;
      (void)reload_weave(w, "", &words); // may take the weave out, so nothing after it uses `w`
      drain();
      break;
    }
  }
  for (std::size_t i = 0; i < _pieces.size(); ++i) {
    Piece& p = *_pieces[i];
    if (!p.watch || held_back(p.owner)) continue;
    look_at_making(p);
    std::error_code bad;
    const auto stamp = fs::last_write_time(p.file, bad);
    const auto size = bad ? 0 : fs::file_size(p.file, bad);
    if (bad || size == 0 || (stamp == p.stamp && size == p.size)) {
      p.newer = {};
      continue;
    }
    if (p.making.quick ? !written_to(p.file) : p.newer.stands(p.file, stamp, size)) {
      std::string words;
      (void)reload(std::string(p.name), "", nullptr, &words); // may take the piece out, so nothing after it uses `p`
      drain();
      break;
    }
  }
  // What did not come back, and is watched, is tried once its library is there again or is another.
  for (std::size_t i = 0; i < _absent.size(); ++i) {
    Absent& a = _absent[i];
    if (!a.load.watch) continue;
    std::error_code bad;
    const auto stamp = fs::last_write_time(path_of(a.load.path), bad);
    const auto size = bad ? 0 : fs::file_size(path_of(a.load.path), bad);
    if (bad || size == 0 || (stamp == a.stamp && size == a.size)) {
      a.newer = {};
      continue;
    }
    if (a.newer.stands(path_of(a.load.path), stamp, size)) {
      a.stamp = stamp, a.size = size;
      const std::string name = a.load.name;
      std::string words;
      if (!load_absent(name, nullptr, &words)) note(name, words, true);
      drain();
      break;
    }
  }
}

bool Session::broke_down(const Piece& p) {
  try {
    const auto kept = zen::Kept::from_bytes(zen::as_text(zen::held_by(_bus, p.id).kept));
    const zen::Kept* why = kept ? kept->find("trouble") : nullptr;
    return why && why->as_text() && !why->as_text()->empty();
  } catch (const std::exception&) {
    return true; // it does not say
  }
}

void Session::look_for_new_files() {
  for (auto& p : _pieces) {
    if (!p->files || p->stopped || held_back(p->owner) || !p->files->changed()) continue;
    const std::string stands = broke_down(*p) ? p->trouble : std::string();
    forget_files(*p);
    if (!stands.empty()) p->trouble = stands, p->complained.insert(stands);
    tell_files(*p);
    step(*p, 0); // seen at once, also in one that rests or is paused
  }
}

int Session::run() {
  double last = now_ms(), last_look = 0, last_code = 0, last_keep = now_ms(), played = 0;
  std::set<std::string> guests_seen;
  // Connections not yet admitted, by number: since when, and whether it has been said.
  std::map<std::uint64_t, std::pair<double, bool>> unadmitted;
  const auto hears = [this](const SDL_Event& e) {
    if (e.type == SDL_EVENT_DROP_FILE && e.drop.data)
      for (auto& p : _pieces)
        if (p->window == e.drop.windowID) return dropped_on(*p, e.drop.data);
    for (auto& p : _pieces)
      if (p->screen->take(e)) break;
  };
  // Whoever writes on one waits for it: for some minutes after they saved something it is looked at more often.
  const auto waited_for = [this] { return now_ms() - _made_lately < 600'000; };
  bool moving = false, drew = false;
  const auto turn = [&] { // false once all is over
    _door->service();
    drain();

    const double now = now_ms(), gone = now - std::exchange(last, now);
    played += gone / 1000;
    if (now - last_code > (waited_for() ? 40 : 250)) look_for_new_code(), last_code = now;
    if (now - last_look > 250) look_for_new_files(), look_at_windows(), last_look = now;
    beat(gone / 1000);
    lock_turn(gone / 1000);
    if (const double t = now_ms(); t - _guests_looked > 1000) _guests_looked = t, read_guests(true);
    approvals_turn();
    close_ended();
    apps_turn();
    looked_turn();
    live_turn();
    settings_turn();
    texts_turn();
    aside_turn();
    unkept_turn();
    root_turn();
    say_refusals();
    tell_traps();

    moving = false;
    std::vector<loom::WeaveId> all; // by who they are: what comes of a step may take a piece out
    for (const auto& each : _pieces) all.push_back(each->id);
    for (const loom::WeaveId id : all) {
      Piece* const at = piece_of(id);
      if (!at) continue;
      Piece& p = *at;
      p.late = std::max(0.0, p.late - gone * p.share / 5), p.waited = std::max(0.0, p.waited - gone / 5);
      const double step_ms = dt * 1000;
      int times = p.pace.steps(gone, step_ms);
      const bool still = p.screen->game.picture.rests && p.screen->game.events.empty() && p.later.empty() && !p.fresh;
      const bool minute = still && p.clock.news(running_for()); // one at rest is told the time, and rests on
      if (minute) times = 1;
      if (p.paused || p.out_of_sight()) {
        p.screen->game.events.clear();
        p.pace.rest();
      } else if (!still || minute) {
        moving = true;
        if (times > 0 && p.boxed) {
          steps_boxed(id, times);
        } else if (times > 0) {
          step(p, times);
        }
      } else {
        p.pace.rest();
      }
      fits_anew(id);
    }
    drain();
    // A piece loaded in this turn has heard its Begin by now: it is given what it kept.
    pick_up_waiting();
    say_policy_notes();

    drew = false;
    for (auto& p : _pieces) {
      if (p->screen->changed() && !p->out_of_sight()) {
        drew = true;
        const Worked work;
        try {
          p->screen->show(signs_over(*p));
          complain_as_drawn(*p);
        } catch (const std::exception& ex) {
          note(p->name, std::string("its window could not be drawn: ") + ex.what(), true);
          if (p->boxed) stop(*p, "its window could not be drawn", "");
        }
        if (p->boxed) held_up(*p, work, 100);
      }
    }

    // Who came and who went.
    std::set<std::string> guests_now;
    for (const loom::Connection& c : _door->connections())
      if (c.state == loom::ConnectionState::Admitted) guests_now.insert(c.established_name);
    for (const std::string& g : guests_seen)
      if (!guests_now.contains(g)) note("", "guest '" + g + "' left", false, false);
    guests_seen = std::move(guests_now);
    // A connection that is neither let in nor refused within two seconds is said, once: a guest
    // waits on it, and this says which end it waits on.
    std::map<std::uint64_t, std::pair<double, bool>> still;
    for (const loom::Connection& c : _door->connections()) {
      if (c.state != loom::ConnectionState::AwaitingHello &&
          c.state != loom::ConnectionState::AwaitingDecision)
        continue;
      auto [since, said] = unadmitted.contains(c.connection) ? unadmitted[c.connection]
                                                              : std::pair{now, false};
      if (!said && now - since > 2000) {
        said = true;
        const char* where = c.state == loom::ConnectionState::AwaitingHello
                                ? "still without its Hello"
                                : "still undecided";
        const std::string who = c.claimed_name.empty() ? "no name" : c.claimed_name;
        note("", std::format("door: connection {} from {} is {} after {:.1f} s ({}); a guest "
                             "waits on it",
                             c.connection, c.peer, where, (now - since) / 1000, who),
             true);
      }
      still[c.connection] = {since, said};
    }
    unadmitted = std::move(still);

    if (now - last_keep > 15000) {
      keep_all(true);
      last_keep = now;
    }
    if (_options.after > 0 && played >= _options.after) return false;
    if (const std::string how = _told.how(); !how.empty()) note("", "asked to end by the system: " + how, false), quit();

    return !_quit;
  };

  _by_hand = std::make_unique<HeldByHand>([&] {
    SDL_Event e;
    while (SDL_PeepEvents(&e, 1, SDL_GETEVENT, SDL_EVENT_FIRST, SDL_EVENT_LAST) > 0) hears(e);
    return turn();
  });
  while (!_quit) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) hears(e); // which takes as long as somebody moves a window, and turns are taken in there
    _by_hand->let_go();
    if (_quit) break;
    const HeldByHand::NotNow one_at_a_time(*_by_hand);
    if (!turn()) break;

    // What is done in a window ends the wait where the system lets it; else the windows are looked at in between.
    const int rest = waits_for_messages || _options.headless || _pieces.empty() ? 100 : 15;
    if (drew && _options.screen > 0) // as a real one has it: until its next picture, whenever that is
      SDL_DelayPrecise(Uint64((1000 - std::fmod(now_ms() * _options.screen, 1000)) / _options.screen * 1e6));
    (void)_wait.after_turn(moving ? 1 : waited_for() ? std::min(rest, 40) : rest);
    drain();
  }
  _by_hand.reset();

  for (const auto& l : _looking) // whoever waits for another PC waits no more, and neither does the end of the session
    while (!l->done) l->thread.request_stop(), wait_no_more(l->thread), SDL_Delay(10);
  for (const auto& t : _taking) t->thread.request_stop(); // each is waited for as the session goes
  for (auto& p : _pieces) tell(p->id, zen::msg::Closing{});
  drain();
  const int kept = keep_all();
  const bool handing = !_next_core.empty();
  note("", std::format("{}; {} piece(s) put down",
                       handing ? "this core gives way to " + utf8(_next_core) : std::string("the session ends"), kept),
       false);
  // What was last answered goes out before the door closes: a shutdown's own answer among it.
  for (int i = 0; i < 10; ++i) {
    _door->service();
    SDL_Delay(20);
  }
  return handing ? handing_over : 0;
}

} // namespace living
