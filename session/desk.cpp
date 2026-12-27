// The session's own participants on the bus, and the desk, where each ask of a guest lands: load, reload, take out, play, look.
// What the session then does stands in session.cpp, and what else the desk hears in the file that is about it.
#include "desk.hpp"
#include "participants.hpp"
#include "session.hpp"
#include "names.hpp"
#include "small.hpp"

#include <algorithm>
#include <format>
#include <set>

namespace living {

using log::as_said;

namespace {
template <class W>
W* mount(loom::Switchboard& bus, const char* role, loom::WeaveId* id, Session* s) {
  auto weave = std::make_unique<W>(s);
  W* raw = weave.get();
  // The session's own wiring: trusted native composition, so it may say anything to anyone.
  *id = bus.register_weave(std::move(weave), loom::Grant{}.allow_any(), std::string(role));
  raw->zen_set_self(*id);
  return raw;
}
} // namespace

void Session::mount_participants() {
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
}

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
  else if (_s->is_out_of_its_box(p->name)) wish.title = short_of(as_said(m.title), 120) + ", out of its box";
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
  if (const std::string name = _s->as_written(m.name); _s->may_close(name, &words) && _s->unload(name, &words)) (void)mail.answer(loom::Result{words});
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

} // namespace living
