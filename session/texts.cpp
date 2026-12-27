// Applications that are a text: `assets/application.txt`, and one player that plays each of them. Such a one can be opened, and is
// changed while it runs.
//
// The player keeps the text that it plays under the name `the text`, as any application keeps what has a name (live.cpp). A new one
// goes in by the same message as any other value, and the player goes on with what was counted. That is `ChangeText`, and it is no
// value for a hand: it has line breaks, it is long, and it stands in no list of what was changed live. Until it is kept, the files stay
// as they came, so the version is the same, and `KeepText` makes the next one of it.
//
// A text may be one that the player cannot bear. It is tried in the same turn, and looked after for some seconds more; when the
// player falls by it, it has the one from before.

#include "inside.hpp"
#include "desk.hpp"
#include "session.hpp"
#include "small.hpp"

#include <algorithm>
#include <format>

namespace living {

using namespace inside;

namespace {
constexpr const char* its_text = "the text";
constexpr const char* its_file = "assets/application.txt";
constexpr const char* where_from = "assets/made-from.json";
constexpr std::size_t most_of_a_text = 256 << 10;
constexpr double aside_again = 60'000;     ///< what it keeps is set aside again so long after the last time, while its text is changed
constexpr double tried_for = 3000;        ///< how long after a change a fall is taken for its doing, in milliseconds
constexpr double said_again = 10 * 60'000; ///< a text is changed at each letter, and it is written down once in so long

/// The same but for how its rows end: an editor may write each with a return, and a player ends the last one as it likes.
bool same_text(std::string a, std::string b) {
  for (std::string* const s : {&a, &b}) {
    std::erase(*s, '\r');
    while (s->ends_with('\n')) s->pop_back();
  }
  return a == b;
}
} // namespace

std::optional<Session::TextThatRuns> Session::text_that_runs(const Piece& p) const {
  const auto all = kept_of(p);
  const auto where = all ? where_is(*all, its_text) : std::nullopt;
  const std::string whole = where ? where->whole() : "";
  const zen::Kept* const at = where ? all->at(whole) : nullptr;
  if (!at || !at->as_text()) return {};
  TextThatRuns out{*at->as_text(), whole, {}};
  // Beside it, where its player says it: which text this one was made out of, so that nobody's next one passes over what was changed.
  const zen::Kept* const from = whole.ends_with(its_text) ? all->at(whole.substr(0, whole.size() - std::string_view(its_text).size()) + "where it is from") : nullptr;
  if (const zen::Kept* const said = from ? from->find("made out of") : nullptr; said && said->as_text()) out.made_out_of = *said->as_text();
  return out;
}

msg::Text Session::look_text(const std::string& asked) {
  msg::Text out;
  const std::string name = as_written(asked);
  const Piece* const p = piece_named(name);
  const apps::App* const a = _apps.named(name);
  const bool installed = a && a->now;
  if (!p && !installed) return out.why = "nothing called '" + one_line(name, 60) + "' is " + (a ? "here yet: it waits for your answer" : "installed. `apps` lists what is"), out;
  const fs::path folder = p ? p->assets_folder : _apps.folder_of(*a, a->now) / "assets";
  const auto file = read_file(folder / "application.txt");
  if (!file) {
    const std::string source = installed ? a->now.source : "";
    return out.why = "'" + name + "' is made in C++, and there is no text to open" + (source.empty() ? "" : ". Its source: " + source), out;
  }
  out.name = name, out.version = installed ? a->now.called() : "", out.own = installed && a->now.own, out.open = p != nullptr, out.text = *file;
  if (const auto runs = p ? text_that_runs(*p) : std::nullopt) {
    if (!same_text(runs->text, *file)) out.changed = true, out.text = runs->text;
    out.made_out_of = runs->made_out_of.value_or("");
  } else out.made_out_of = read_file(folder / "made-from.json").value_or("");
  return out;
}

void Session::change_text(const msg::ChangeText& m, const std::string& by, loom::WeaveId asker, std::string* said, bool* ok) {
  const auto no = [&](std::string why) { *said = std::move(why), *ok = false; };
  const std::string name = as_written(m.name);
  Piece* p = piece_named(name);
  if (!p) return no(_apps.named(name) ? "'" + name + "' is not open: `launch " + name + "` opens it" : "nothing called '" + one_line(name, 60) + "' is open");
  if (p->stopped) return no("'" + p->name + "' is stopped, and hears nothing until it is reloaded");
  if (p->quits) return no("'" + p->name + "' asked to end, and stands still until it plays again");
  if (m.text.empty()) return no("there is no text in that");
  if (m.text.size() > most_of_a_text) return no(std::format("a text is at most {} KB", most_of_a_text >> 10));
  std::error_code none;
  const auto runs = !p->to_pick_up && fs::is_regular_file(p->assets_folder / "application.txt", none) ? text_that_runs(*p) : std::nullopt;
  if (!runs) return no("'" + p->name + "' is no application that is a text, or has only just begun");
  if (!p->boxed) return no("'" + p->name + "' is native, and falls with the whole session when it falls: its text is changed in its file");
  if (same_text(runs->text, m.text)) return *said = "that is the text of " + p->name + " already", void(*ok = true);

  // What it has counted goes by names that stand in the text, and what the next one does not name is gone. So it is another build, as far as
  // that goes (aside.cpp). Not at each letter: what was there before somebody began, and then once a minute while they go on.
  if (now_ms() - p->text_aside > aside_again) {
    (void)put_down(*p);
    std::optional<apps::Copy> made;
    bool is_new = false;
    if (std::string why; !copies_of(name).make(kept_by(name), "its text was changed", &made, &is_new, &why)) return no("what '" + name + "' keeps could not be set aside, and its text stays as it is until it can be: " + why);
    if (is_new) thin_copies(name, kept_by(name).id);
    p->text_aside = now_ms();
  }

  // What was seen to bear stands until the next one has borne some steps: somebody types faster than one can tell.
  if (!p->text_before || (well(*p) && p->steps_taken > p->text_before->steps + 2)) p->text_before = Piece::TextBefore{runs->text, asker};
  p->text_before->since = now_ms(), p->text_before->steps = p->steps_taken, p->text_before->asker = asker;
  const loom::WeaveId id = p->id;
  const std::string before = p->text_before->text;
  const bool paused = p->paused, bears = told_and_well(id, runs->whole, zen::Kept(m.text));
  if (!(p = piece_of(id))) return no("'" + name + "' closed by it, and is not open any more");
  if (!bears) {
    back_to(id, runs->whole, zen::Kept(before));
    if ((p = piece_of(id))) p->paused = paused, p->text_before.reset();
    return no("'" + name + "' fell over that text, and has the one from before again");
  }
  if (const auto now = text_that_runs(*p); !now || now->text == runs->text) return no("'" + name + "' did not take that text");
  if (now_ms() - p->text_noted > said_again) note(name, by + " changes its text while it runs", false);
  p->text_noted = now_ms();
  *said = "that is the text of " + name + " now. Its files are as they were: `open " + name + " keep` makes its next version of it", *ok = true;
}

bool Session::keep_text(const std::string& asked, const std::string& by, const who::Standing& as, std::string* key, std::string* words) {
  const auto no = [&](std::string why) { return *words = std::move(why), false; };
  const std::string name = as_written(asked);
  const apps::App* const a = _apps.named(name);
  const Piece* const p = piece_named(name);
  if (!p) return no(a ? "'" + name + "' is not open, and its files have the text that it opens with" : "nothing called '" + one_line(name, 60) + "' is open");
  if (!a || !a->now || !is_installed(name, p->file)) return no("'" + name + "' runs from " + utf8(p->file) + ", and is not installed: its text is " + utf8(p->assets_folder / "application.txt") + ", for you to write");
  const auto runs = text_that_runs(*p);
  const auto file = read_file(p->assets_folder / "application.txt");
  if (!runs || !file) return no("'" + name + "' is no application that is a text, or has only just begun");
  if (!well(*p) || (p->text_before && p->steps_taken <= p->text_before->steps + 2)) return no("'" + name + "' has only just been given that text. Once more, when it has gone on with it");
  if (same_text(*file, runs->text)) return no("the text of '" + name + "' is as in " + a->now.called() + ": there is nothing to keep");
  if (_taking.size() >= most_taking) return no("others are being put in just now; ask again in a moment");
  auto t = std::make_unique<Taking>();
  t->key = *key = std::format("take-{}", _next_taking++), t->by = by, t->as = as, t->zip = name, t->own_text = true;
  // Copied beside the session's turn, as what comes in a .zip is.
  // Where its text is from is as the running one says it: the file beside the text knows of no change that was made since.
  t->thread = std::jthread([this, app = *a, now = *runs, to = t.get()] {
    try {
      to->got = _apps.once_more(app, {{its_file, now.text}, {where_from, now.made_out_of}});
    } catch (const std::exception& e) {
      to->got = {.why = std::string("its next version could not be written: ") + e.what()};
    }
    to->done = true;
  });
  _taking.push_back(std::move(t));
  return true;
}

/// Each turn: whether one whose text was changed a moment ago bears it.
void Session::texts_turn() {
  for (std::size_t i = 0; i < _pieces.size(); ++i) {
    Piece& p = *_pieces[i];
    if (!p.text_before) continue;
    if (well(p)) {
      if (now_ms() - p.text_before->since > tried_for) p.text_before.reset();
      continue;
    }
    const Piece::TextBefore was = *std::exchange(p.text_before, {});
    const std::string name = p.name;
    const auto runs = text_that_runs(p);
    if (!runs) continue;
    back_to(p.id, runs->whole, zen::Kept(was.text));
    note(name, "it fell right after its text was changed, so that is as it was before", true);
    if (was.asker.valid()) tell(was.asker, msg::OnItsWay{name, name + " fell a moment after its text was changed. It goes on, with the one from before"});
    return; // the list may be another now
  }
}

// ---- the desk ----

void Desk::does(const msg::LookText& m, loom::Mail& mail) { (void)mail.answer(_s->look_text(m.name)); }
void Desk::does(const msg::ChangeText& m, loom::Mail& mail) {
  _awaiting.emplace_back(_s->live_soon([s = _s, m, by = _s->who(mail.sender()), asker = mail.sender()](std::string* said, bool* ok) { s->change_text(m, by, asker, said, ok); }), mail.defer_answer());
}
void Desk::does(const msg::KeepText& m, loom::Mail& mail) {
  std::string key, words;
  if (!_s->keep_text(m.name, _s->who(mail.sender()), _s->standing(mail.sender()), &key, &words)) return (void)mail.answer(loom::Refused{words});
  _awaiting.emplace_back(key, mail.defer_answer());
}

} // namespace living
