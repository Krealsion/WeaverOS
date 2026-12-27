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
#include <random>
#include <set>
#include <cstdlib>
#include <stdexcept>

namespace living {

namespace {
// Held's words begin with the piece's or weave's name, which a note already carries.
std::string without_name(const std::string& words, const std::string& name) {
  return words.starts_with(name + ": ") ? words.substr(name.size() + 2) : words;
}

constexpr const char* another_zengine = "it was built with another Zengine than this session's, so it cannot begin";
constexpr double dt = 1.0 / 60;
constexpr std::size_t most_notes = 2000, most_pictures = 200, most_later = 10'000;


bool good_name(const std::string& name) {
  if (name.empty() || name.size() > 64) return false;
  return std::all_of(name.begin(), name.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
  });
}

/// A role a guest may name for a weave. It is shown to the person, so it is words that cannot pass for
/// anything else.
bool good_role(const std::string& role) {
  return !role.empty() && role.size() <= 100 && std::all_of(role.begin(), role.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_';
  });
}

using log::as_said;

constexpr std::int64_t lately = 60 * 60; ///< seconds within which a second crash of the same code counts
std::int64_t seconds_now() { return std::int64_t(std::time(nullptr)); }

template <class W>
W* mount(loom::Switchboard& bus, const char* role, loom::WeaveId* id, Session* s) {
  auto weave = std::make_unique<W>(s);
  W* raw = weave.get();
  // The session's own wiring: trusted native composition, so it may say anything to anyone.
  *id = bus.register_weave(std::move(weave), loom::Grant{}.allow_any(), std::string(role));
  raw->zen_set_self(*id);
  return raw;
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

zen::msg::InputEvent event(zen::Event::Kind kind, std::int64_t which = 0, zen::Vector2 at = {}, std::string text = {}) {
  return {std::int64_t(kind), which, at.x, at.y, std::move(text)};
}

} // namespace

// ---- the session's own participants ----

void Conductor::on(const zen::msg::Note& m, loom::Mail& mail) {
  Piece* p = _s->piece_of(mail.sender());
  if (p && p->boxed && (_s->heard(p->id) == nullptr || !_s->may_note(*p))) return;
  std::string kind, name, writer;
  const bool known = _s->space_of(mail.sender(), &kind, &name, &writer);
  const std::string own = p && p->boxed ? short_of(m.words, 500) : m.words, words = p && m.trouble ? _s->with_its_folder(*p, own) : own;
  _s->note(known ? name : "", words, m.trouble);
  if (p && m.trouble) p->trouble = words, p->complained.insert(words);
}

void Conductor::on(const zen::msg::Quit&, loom::Mail& mail) {
  // A piece cannot end the session that others are working in. One that is installed is closed, as by `close`, and
  // `launch` opens it with what it kept. Any other is somebody's work: it is paused, and says so.
  if (Piece* p = _s->piece_of(mail.sender())) {
    p->paused = p->quits = true;
    if (p->ended = _s->may_close_itself(p->name); p->ended) return;
    _s->note(p->name, "asked to quit, and is paused instead: the session goes on for the others", false);
  }
}

void Conductor::on(const zen::msg::Drive& m, loom::Mail& mail) {
  if (Piece* p = _s->piece_of(mail.sender())) _s->drive(*p, m.what);
}

void Windows::on(const zen::msg::Picture& m, loom::Mail& mail) {
  if (Piece* p = _s->heard(mail.sender())) p->screen->on(m, mail), _s->refused(*p, p->screen->refused());
}
void Windows::on(const zen::msg::WindowWish& m, loom::Mail& mail) {
  Piece* p = _s->heard(mail.sender());
  if (!p) return;
  zen::msg::WindowWish wish = m;
  // Whose window it is stands before what it calls itself, where nothing it says can hide it.
  if (p->boxed) wish.title = same_name(m.title, p->name) ? m.title + ", boxed" : p->name + ", boxed: " + short_of(as_said(m.title), 120);
  try {
    if (!p->screen->wished() && _s->was_put_away(p->name)) p->screen->on(zen::msg::WindowWays{.hide = true}, mail); // it is made, and not shown
    p->screen->on(wish, mail), p->title = wish.title;
  } catch (const std::exception& e) {
    _s->note(p->name, std::string("its window could not be made: ") + e.what(), true);
  }
}
void Windows::on(const zen::msg::WindowWays& m, loom::Mail& mail) {
  Piece* p = _s->heard(mail.sender());
  if (!p) return;
  zen::msg::WindowWays ways = m;
  ways.hide = ways.hide || (!p->screen->wished() && _s->was_put_away(p->name));
  p->screen->on(ways, mail);
}
void Windows::on(const zen::msg::Copy& m, loom::Mail& mail) {
  if (Piece* p = _s->heard(mail.sender())) p->screen->on(m, mail), _s->refused(*p, p->screen->refused());
}

void Shelves::on(const zen::msg::Save& m, loom::Mail& mail) {
  if (Piece* p = _s->heard(mail.sender())) _s->complain(*p, p->shelf->keep(m)), _s->refused(*p, p->shelf->refused());
}
void Shelves::on(const zen::msg::Remember& m, loom::Mail& mail) {
  if (Piece* p = _s->heard(mail.sender())) _s->complain(*p, p->shelf->keep(m)), _s->refused(*p, p->shelf->refused());
}
void Shelves::on(const zen::msg::DropSave& m, loom::Mail& mail) {
  if (Piece* p = _s->heard(mail.sender())) p->shelf->on(m, mail);
}

void Sounds::on(const zen::msg::PlaySound& m, loom::Mail& mail) {
  if (Piece* p = _s->heard(mail.sender())) _s->complain(*p, p->sounder->play(m));
}
void Sounds::on(const zen::msg::StopSound& m, loom::Mail& mail) {
  if (Piece* p = _s->heard(mail.sender())) p->sounder->on(m, mail);
}

// ---- the desk ----

void Desk::does(const msg::Load& m, loom::Mail& mail) {
  std::string words;
  const who::Standing by = _s->standing(mail.sender());
  const bool own = m.assets.empty() || path_of(m.assets).lexically_normal() == (path_of(m.path).parent_path() / "assets").lexically_normal();
  if (!on_a_disk_here(m.path) || !on_a_disk_here(m.assets)) {
    const auto then = [s = _s, m, by = _s->who(mail.sender())](std::string* said) { return s->load(m, by, nullptr, said); };
    return (void)_awaiting.emplace_back(_s->look_first(m.path, own ? "" : m.assets, then), mail.defer_answer());
  }
  // Said here, where it was typed: one that is brought back does without a folder that has gone. `assets` beside the
  // library is where they are when nobody says, and `take` names it: a piece without pictures has none.
  if (std::error_code bad; !own && who::may(who::Rule::load_no_library, by) && !fs::is_directory(path_of(m.assets), bad))
    return (void)mail.answer(loom::Refused{"there is no folder at " + m.assets + ", for its pictures and sounds"});
  if (!who::may(who::Rule::load_other_files, by) && _s->has_other_files(m)) return (void)mail.answer(loom::Refused{who::no(who::Rule::load_other_files, m.name)});
  if (_s->load(m, _s->who(mail.sender()), &mail, &words)) (void)mail.answer(loom::Result{words});
  else (void)mail.answer(loom::Refused{words});
}

void Desk::does(const msg::Reload& m, loom::Mail& mail) {
  std::string words;
  if (!on_a_disk_here(m.path)) {
    const auto then = [s = _s, m, by = _s->who(mail.sender())](std::string* said) { return s->reload(m.name, m.path, nullptr, said, by); };
    return (void)_awaiting.emplace_back(_s->look_first(m.path, "", then), mail.defer_answer());
  }
  if (_s->reload(m.name, m.path, &mail, &words, _s->who(mail.sender())))
    (void)mail.answer(loom::Result{words});
  else (void)mail.answer(loom::Refused{words});
}

void Desk::does(const msg::Unload& m, loom::Mail& mail) {
  std::string words;
  if (_s->unload(_s->as_written(m.name), &words)) (void)mail.answer(loom::Result{words});
  else (void)mail.answer(loom::Refused{words});
}

void Desk::does(const msg::LoadWeave& m, loom::Mail& mail) {
  std::string words;
  if (!on_a_disk_here(m.path)) {
    const auto then = [s = _s, m, by = _s->who(mail.sender())](std::string* said) { return s->load_weave(m, by, said); };
    return (void)_awaiting.emplace_back(_s->look_first(m.path, "", then), mail.defer_answer());
  }
  if (_s->load_weave(m, _s->who(mail.sender()), &words)) (void)mail.answer(loom::Result{words});
  else (void)mail.answer(loom::Refused{words});
}

void Desk::does(const msg::UnloadWeave& m, loom::Mail& mail) {
  std::string words;
  if (_s->unload_weave(m.name, &words)) (void)mail.answer(loom::Result{words});
  else (void)mail.answer(loom::Refused{words});
}

void Desk::does(const msg::Do& m, loom::Mail& mail) {
  Piece* p = _s->piece_named(m.piece);
  if (!p) return (void)mail.answer(loom::Refused{_s->no_piece(m.piece)});
  std::string trouble;
  const std::int64_t at = _s->give(*p, m.doing, &trouble);
  if (!trouble.empty()) return (void)mail.answer(loom::Refused{trouble});
  if (p->paused || p->out_of_sight()) {
    // Nothing moves it now; the answer says when it will have seen them, counted from here.
    return (void)mail.answer(msg::Done{p->name, p->step + 1});
  }
  _waiting.push_back({p->name, at, mail.defer_answer()});
}

void Desk::does(const Stepped& m, loom::Mail& mail) {
  Piece* p = _s->piece_named(m.piece);
  for (auto it = _waiting.begin(); it != _waiting.end();) {
    if (it->piece == m.piece && it->step <= m.step) {
      if (p && p->stopped) (void)loom::answer_deferred(it->answer, mail, loom::Refused{"'" + m.piece + "' is stopped: " + p->trouble + ". `reload " + m.piece + "` begins it anew"});
      else (void)loom::answer_deferred(it->answer, mail, msg::Done{m.piece, p ? p->step : 0});
      it = _waiting.erase(it);
    } else {
      ++it;
    }
  }
}

void Desk::does(const msg::Drive& m, loom::Mail& mail) {
  Piece* p = _s->piece_named(m.piece);
  if (!p) return (void)mail.answer(loom::Refused{_s->no_piece(m.piece)});
  static const std::set<std::string> known{"pause", "play", "again", "show", "put-away", "step"};
  if (!known.contains(m.what))
    return (void)mail.answer(loom::Refused{"'" + m.what + "' is not pause, play, again, show, put-away or step"});
  if (p->stopped && m.what != "show" && m.what != "put-away")
    return (void)mail.answer(loom::Refused{"'" + m.piece + "' is stopped: " + p->trouble + ". `reload " + m.piece + "` begins it anew"});
  _s->drive(*p, m.what);
  (void)mail.answer(loom::Result{m.piece + ": " + m.what});
}

void Desk::does(const msg::TakePicture& m, loom::Mail& mail) {
  Piece* p = _s->piece_named(m.piece);
  if (!p) return (void)mail.answer(loom::Refused{_s->no_piece(m.piece)});
  msg::Pictured out;
  std::string trouble;
  if (_s->picture(*p, &out, &trouble)) (void)mail.answer(out);
  else (void)mail.answer(loom::Refused{trouble});
}

void Desk::does(const msg::Read& m, loom::Mail& mail) {
  Piece* p = _s->piece_named(m.piece);
  if (!p) return (void)mail.answer(loom::Refused{_s->no_piece(m.piece)});
  msg::Words out;
  out.piece = p->name;
  out.step = p->step;
  for (const zen::Mark& mark : p->screen->game.marks) {
    if (mark.kind != zen::Mark::Kind::Text) continue;
    const zen::Rectangle r = mark.covers();
    out.words.push_back({mark.text, r.x, r.y, r.width, r.height});
  }
  (void)mail.answer(out);
}

void Desk::does(const msg::ReadNotes& m, loom::Mail& mail) { (void)mail.answer(_s->notes_since(m.piece, m.since)); }

void Desk::does(const msg::AskStatus&, loom::Mail& mail) { (void)mail.answer(_s->status()); }

void Desk::does(const msg::Keep&, loom::Mail& mail) {
  const int n = _s->keep_all();
  (void)mail.answer(loom::Result{std::format("{} piece(s) put down", n)});
}

void Desk::does(const msg::HandOver& m, loom::Mail& mail) {
  std::string words;
  const auto give_way = [s = _s, m, by = _s->who(mail.sender()), may = who::may(who::Rule::hand_over_to_itself, _s->standing(mail.sender()))](std::string* said) {
    const auto no = [&](std::string why) { return *said = std::move(why), false; };
    const fs::path core = path_of(m.core);
    std::error_code bad;
    if (!fs::is_regular_file(core, bad)) return no("there is no session core at " + m.core);
    // To hand over to anything else takes every piece down, and brings it back in the core there was.
    if (!is_library(core) || read_file(core).value_or("").find("living_core_run") == std::string::npos)
      return no(m.core + " is no session core: that is the " + session_core + " of a build");
    s->note("", "asked by " + by + " to give way to the core at " + m.core + (m.why.empty() ? std::string() : ": " + m.why), false);
    // The one that runs already is no new one: that would be the session ended and begun anew, over and over if need be.
    if (!may && s->runs_core(fs::absolute(core))) return no(who::no(who::Rule::hand_over_to_itself));
    // A new core runs the session itself, so the person decides on its build.
    fs::path kept;
    if (!s->may_hand_over(fs::absolute(core), by, &kept, said)) return false;
    s->hand_over_to(kept);
    *said = "after this turn the new core takes the session over, and every piece and weave comes back in it with what it kept";
    return true;
  };
  if (!on_a_disk_here(m.core)) return (void)_awaiting.emplace_back(_s->look_first(m.core, "", give_way), mail.defer_answer());
  if (give_way(&words)) (void)mail.answer(loom::Result{words});
  else (void)mail.answer(loom::Refused{words});
}

void Desk::does(const msg::Shutdown& m, loom::Mail& mail) {
  const std::string by = _s->who(mail.sender());
  _s->note("", "asked to end by " + by + (m.why.empty() ? std::string(", saying nothing of why") : ": " + m.why), false);
  _s->quit();
  (void)mail.answer(loom::Result{"the session ends after this turn; what each piece keeps is put down first"});
}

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

  loom::WeaveId id;
  mount<Conductor>(_bus, zen::role::conductor, &_conductor_id, this);
  mount<Windows>(_bus, zen::role::screen, &id, this);
  mount<Shelves>(_bus, zen::role::shelf, &id, this);
  mount<Sounds>(_bus, zen::role::sound, &id, this);
  mount<Desk>(_bus, desk_role, &_desk_id, this);
  mount<Store>(_bus, store::role, &id, this);
  mount<Mail>(_bus, mail::role, &id, this);
  mount<Turns>(_bus, turns::role, &id, this);
  mount<Logs>(_bus, log::role, &id, this);
  mount<Weaves>(_bus, weaves::role, &_weaves_id, this);
  mount<Warden>(_bus, "", &_warden_id, this);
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
  if (coming) keep_for_back(m.name); // it is let in, and has not begun
  drop_request(m.name, Request::Kind::Piece);
  drop_absent(m.name);
  p->id = r.id;
  p->screen->game.from = r.id;
  hold_to_box(*p, p->running);
  // What it kept when it was last put down (core/held) comes back once its Begin is heard.
  p->to_pick_up = fs::exists(_held.file_of(m.name), bad);
  if (p->watch) p->files = std::make_unique<zen::Watch>(p->assets_folder); // before it reads the first of them
  Piece& piece = *p;
  _pieces.push_back(std::move(p));
  regrant(piece.id), regrant_guests();
  begin(piece, mail);
  const std::string picked = piece.to_pick_up ? "; what it kept is given back as it begins" : "";
  piece.since = local_time();
  const std::string came = coming ? came_in(piece.name) : "";
  was_opened(piece.name);
  if (!_bringing_back) remember_pieces();
  *words = came.empty() ? std::format("'{}' is loaded from {}{}", piece.name, utf8(piece.file), picked) : came;
  note(piece.name, std::format("loaded for {} from {}{}", owner, utf8(piece.file), picked) + (came.empty() ? "" : ": " + came), false);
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
  if (coming) (void)put_down(*p);
  const auto taken = [&] { // it is let in, and has not begun
    if (other) p->file = file; // beside which a boxed one's own files are, and it is handed them as it begins
    if (!coming) return;
    keep_for_back(name);
    p->assets_folder = file.parent_path() / "assets";
    *p->assets = zen::Assets(p->assets_folder); // read anew as it begins, and drawn
    if (p->files) p->files = std::make_unique<zen::Watch>(p->assets_folder); // as it was loaded, by whoever makes it
  };
  const double from = now_ms();
  asking_for(owner, fresh, file, coming ? file.parent_path() / "assets" : p->assets_folder);
  const bool another = loom::file_content_id_or_empty(utf8(fresh)) != loom::file_content_id_or_empty(utf8(before));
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
    return hold(std::move(held), words);
  }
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
  const std::string came = coming ? came_in(name) : "";
  if (told) remember_pieces(); // from now on it is loaded from there, after a restart too
  if (before != fresh) fs::remove(before, bad);
  if (!without.empty()) return *words = without, note(name, without, true), true;
  *words = !came.empty() ? came : std::format("new code is running in '{}' ({:.0f} ms{})", name, now_ms() - from,
                       r.reloaded ? ", in place" : ", as a new weave with what it kept");
  note(name, *words, false);
  return true;
}

void Session::unmount(Piece& p) {
  if (p.id.valid()) {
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
    return hold(std::move(held), words);
  }
  if (r.reloaded) drop_request(w.name, Request::Kind::Reload);
  if (r.reloaded) {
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

// ---- what is kept across a restart ----

namespace {
using Held = living::Held;
} // namespace

bool Session::put_down(Piece& p) {
  // Not before it has picked up what it kept: its fresh start would be written over that.
  if (!p.id.valid() || p.to_pick_up) return false;
  const Held::PutDown done = _held.put_down(_bus, p.id, p.name);
  if (done.was == Held::PutDown::Was::Failed) note(p.name, without_name(done.words, p.name), true);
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
  }
}

int Session::keep_all(bool by_the_clock) {
  int n = 0;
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
    p.fresh = true;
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
                        p->screen->game.picture.rests, p->watch, !p->screen->hidden(), p->trouble.empty() ? folder_gone(p->name, p->file) : p->trouble});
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
    std::error_code bad;
    const auto stamp = fs::last_write_time(p.file, bad);
    const auto size = bad ? 0 : fs::file_size(p.file, bad);
    if (bad || size == 0 || (stamp == p.stamp && size == p.size)) {
      p.newer = {};
      continue;
    }
    if (p.newer.stands(p.file, stamp, size)) {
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
  double last = now_ms(), last_look = 0, last_keep = now_ms(), played = 0;
  std::set<std::string> guests_seen;
  // Connections not yet admitted, by number: since when, and whether it has been said.
  std::map<std::uint64_t, std::pair<double, bool>> unadmitted;
  const auto hears = [this](const SDL_Event& e) {
    for (auto& p : _pieces)
      if (p->screen->take(e)) break;
  };
  bool moving = false, drew = false;
  const auto turn = [&] { // false once all is over
    _door->service();
    drain();

    const double now = now_ms(), gone = now - std::exchange(last, now);
    played += gone / 1000;
    if (now - last_look > 250) look_for_new_code(), look_for_new_files(), look_at_windows(), last_look = now;
    beat(gone / 1000);
    lock_turn(gone / 1000);
    if (const double t = now_ms(); t - _guests_looked > 1000) _guests_looked = t, read_guests(true);
    approvals_turn();
    close_ended();
    apps_turn();
    looked_turn();
    live_turn();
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
    (void)_wait.after_turn(moving ? 1 : rest);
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
