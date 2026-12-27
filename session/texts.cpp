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

#include <missing.hpp>

#include <algorithm>
#include <format>

namespace living {

using namespace inside;

namespace {
constexpr const char* its_text = "the text";
constexpr const char* its_file = "assets/application.txt";
constexpr const char* where_from = "assets/made-from.json";
constexpr const char* its_options = "assets/options.json";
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

/// Whether that is the text among its files.
bool Session::is_its_file(const Piece& p, const std::string& text) const { return same_text(read_file(p.assets_folder / "application.txt").value_or(""), text); }

/// What it counts goes by the names in its text, so each text is a build of its own to whatever is set aside.
apps::Build Session::build_with(const Piece& p, const std::string& text) const {
  return is_its_file(p, text) ? kept_by(p.name) : with_a_changed_text(kept_by(p.name), text);
}

apps::Build Session::with_a_changed_text(const apps::Build& out, const std::string& text) {
  if (out.id.empty()) return out;
  std::string as_one = text;
  std::erase(as_one, '\r');
  while (as_one.ends_with('\n')) as_one.pop_back();
  return {std::format("{}+{:016x}", out.id.substr(0, out.id.find('+')), fingerprint(as_one)), out.called + " with a changed text"};
}

/// Which build what is kept by this name is of, as it is now: of one that is a text and was changed, that text's. It runs, or lies in the home.
apps::Build Session::kept_now(const std::string& name) {
  if (const Piece* const p = piece_named(name))
    if (const auto runs = text_that_runs(*p)) return build_with(*p, runs->text);
  const apps::App* const a = _apps.named(name);
  const auto file = a && a->now ? read_file(_apps.folder_of(*a, a->now) / "assets" / "application.txt") : std::nullopt;
  const auto held = file ? read_file(_options.home / "held" / (Held::file_name(name) + ".held")) : std::nullopt;
  const auto tree = held ? apps::tree_in(*held) : std::nullopt;
  const auto where = tree ? where_is(*tree, its_text) : std::nullopt;
  const zen::Kept* const at = where ? tree->at(where->whole()) : nullptr;
  return at && at->as_text() && !same_text(*at->as_text(), *file) ? with_a_changed_text(kept_by(name), *at->as_text()) : kept_by(name);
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
  // that goes (aside.cpp), and what is kept is put down before each change. It is set aside as somebody begins, once a minute while they go on,
  // and whenever something went with the text. And a text that comes again, as `open garden back` brings one, has what was missing meanwhile.
  const apps::Copies copies = copies_of(name);
  const apps::Build was = build_with(*p, runs->text), is = build_with(*p, m.text);
  const auto had = kept_of(*p);
  const auto set_aside_now = [&](std::string* why) {
    std::optional<apps::Copy> made;
    bool is_new = false;
    if (!copies.make(was, "its text was changed", &made, &is_new, why)) return false;
    if (is_new) thin_copies(name, kept_by(name).id);
    return true;
  };
  const auto stays_as_it_is = [&](const std::string& why) { no("what '" + name + "' keeps could not be set aside, and its text stays as it is until it can be: " + why); };
  std::optional<zen::Kept> own;
  std::string again;
  if (const auto copy = is.id.empty() || !had ? std::nullopt : copies.newest_of(is.id))
    if (const auto then = apps::tree_in(copies.state_in(*copy)))
      if (const auto lacks = apps::missing(*then, *had, apps::Between::use); !lacks.empty())
        for (const apps::Copy& each : copies.all()) { // the newest that has all of it: with a text in between it was counted further
          auto tree = apps::tree_in(copies.state_in(each));
          if (!tree || (each.name != copy->name && !apps::missing(*then, *tree, apps::Between::use).empty())) continue;
          if (zen::Kept* const text = tree->at(runs->whole)) *text = zen::Kept(m.text), own = std::move(tree);
          again = std::format("It has {} again, as at {}. What it kept until now is set aside", apps::in_a_row(lacks), each.at.substr(0, 16));
          break;
        }
  if (std::string why; !is_down(*p, &why)) return stays_as_it_is(why);
  if (own || now_ms() - p->text_aside > aside_again) {
    if (std::string why; !set_aside_now(&why)) return stays_as_it_is(why);
    p->text_aside = now_ms();
  }

  // What was seen to bear stands until the next one has borne some steps: somebody types faster than one can tell.
  if (!p->text_before || (well(*p) && p->steps_taken > p->text_before->steps + 2)) p->text_before = Piece::TextBefore{runs->text, asker};
  p->text_before->since = now_ms(), p->text_before->steps = p->steps_taken, p->text_before->asker = asker;
  const loom::WeaveId id = p->id;
  const std::string before = p->text_before->text;
  const bool paused = p->paused, bears = told_and_well(id, runs->whole, zen::Kept(m.text)) && (!own || has_again(id, *own));
  if (!(p = piece_of(id))) return no("'" + name + "' closed by it, and is not open any more");
  if (!bears) {
    back_to(id, runs->whole, zen::Kept(before));
    if ((p = piece_of(id))) p->paused = paused, p->text_before.reset();
    return no("'" + name + "' fell over that text, and has the one from before again");
  }
  if (const auto now = text_that_runs(*p); !now || now->text == runs->text) return no("'" + name + "' did not take that text");
  if (now_ms() - p->text_noted > said_again) note(name, by + " changes its text while it runs", false);
  p->text_noted = now_ms();
  // What the text of before named and this one does not: whoever typed a row away hears of it, and that it is not lost.
  std::string counted = own ? again : "What it has counted stays";
  if (const auto now = own || !had ? std::nullopt : kept_of(*p))
    if (const auto gone = apps::missing(*had, *now, apps::Between::nothing); !gone.empty()) {
      if (std::string why; !set_aside_now(&why)) { // what lies there is from before this change
        const bool as_before = told_and_well(id, runs->whole, zen::Kept(runs->text)) && has_again(id, *had);
        return stays_as_it_is(why + (as_before ? "" : ". It does not run well with that any more"));
      }
      counted = "It has nothing of " + apps::in_a_row(gone) + " any more. That is set aside, and the text of before has it again";
      if (now_ms() - p->text_missed > aside_again) p->text_missed = now_ms(), tell(asker, msg::OnItsWay{name, name + " has that text now. " + counted});
    }
  // What is its person's counts with that text too, and with what came again; all else is as the text means it.
  if (p->set.list) p->set.lay = !lay_settings(*p), p->set.lay_next = p->set.lay_after = 0;
  const apps::App* const a = _apps.named(name);
  const bool as_it_came = is_its_file(*p, m.text);
  *said = as_it_came ? name + " has the text of " + (a && a->now ? a->now.called() : "its files") + " again. " + counted : name + " has that text now. " + counted + ". Its files are as they were: `open " + name + " keep` makes its next version of it";
  *ok = true;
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
  t->thread = std::jthread([this, app = *a, now = *runs, options = settings_as_meant(*p), to = t.get()] {
    try {
      std::vector<apps::Folder::Another> others{{its_file, now.text}, {where_from, now.made_out_of}};
      if (options) others.push_back({its_options, options});
      to->got = _apps.once_more(app, others);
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
