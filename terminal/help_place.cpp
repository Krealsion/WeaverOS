// Help as a place of the terminal's window (help_place.hpp): what its pages say, and what a key does in them.

#include "help_place.hpp"
#include "actions.hpp"
#include "line_words.hpp"
#include "room.hpp"
#include "room_same.hpp"
#include "terminal.hpp"

#include <small.hpp>

#include <zengine/assets.hpp>

#include <algorithm>
#include <cstdlib>
#include <format>

namespace terminal {

using namespace zen;
using zen::detail::utf8;
using Clock = std::chrono::steady_clock;
using Tone = PageRow::Tone;
using Shape = PageRow::Shape;
using At = HelpState::At;
using Writes = HelpState::Writes;

namespace {
std::string check_room() {
  char* value = nullptr;
#if defined(_WIN32)
  std::size_t size = 0;
  std::string out = _dupenv_s(&value, &size, "WEAVEROS_CHECK_ROOM") == 0 && value ? value : "";
  std::free(value);
  return out;
#else
  return (value = std::getenv("WEAVEROS_CHECK_ROOM")) ? value : "";
#endif
}
/// The room's own folder, as one sees it.
std::string as_seen(std::string s) {
  for (const auto& [is, says] : {std::pair<std::string, std::string>{"{room}", "(room)"}, {"{home}", "(room's WeaverOS)"}})
    for (std::size_t at; (at = s.find(is)) != std::string::npos;) s.replace(at, is.size(), says);
  return s;
}
std::string joined(const std::vector<std::string>& rows) {
  std::string out;
  for (const std::string& r : rows) out += (out.empty() ? "" : "\n") + r;
  return out;
}
/// Words, or rows of words, as the practice room says both.
std::string text(const Kept& in, const char* name) {
  const Kept* v = in.find(name);
  if (!v || !v->list()) return v && v->as_text() ? harmless(*v->as_text(), true) : std::string{};
  std::string all;
  for (const Kept& each : *v->list())
    if (each.as_text()) all += (all.empty() ? "" : "\n") + *each.as_text();
  return harmless(all, true);
}
std::vector<std::string> rows_of(const std::string& all) {
  std::vector<std::string> out;
  for (std::size_t at = 0; at <= all.size();) {
    const std::size_t end = std::min(all.find('\n', at), all.size());
    out.push_back(all.substr(at, end - at)), at = end + 1;
  }
  return out;
}
PageRow title(std::string words) { return {.words = std::move(words), .shape = Shape::Title}; }
PageRow heading(std::string words, Tone tone = Tone::Faint) { return {.words = std::move(words), .tone = tone, .shape = Shape::Heading}; }
PageRow sentence(std::string words, Tone tone = Tone::Plain, int least = 0) { return {.words = std::move(words), .tone = tone, .shape = Shape::Sentence, .least = least}; }
bool wants_a_hint(const std::string& line) { return line == "hint" || line == "help" || line == "?"; }
std::string about_minutes(int n) { return n ? std::format("{} min", n) : ""; }
} // namespace

// ---- there and back ----

/// Over the whole window, about the word that the caret is on; and the same key goes back to where one was.
void Terminal::toggle_help() {
  if (_shown.open) close_shown();
  else if (_in.contains(over_all)) return close_help();
  leave_edit();
  const int from = at_place();
  if (!_help) _help = std::make_unique<HelpState>();
  HelpState& h = *_help;
  const Place& place = Place::here();
  h.book = HelpBook::read(place.source / "help"), h.known = Known::read(place.own() / "quests.json"), h.from = from;
  InPlace& in = _in[over_all];
  in.view = &_places->add<PlaceView>();
  in.view->hands = &_hands;
  in.view->on_choose = [this](const std::string& id) { help_chosen(id, true); };
  in.view->on_clicked_in = [this] { _pages_old = true; };
  in.view->on_menu = [this](const std::string& id, Vector2 at) { row_menu(over_all, id, at); };
  in.view->on_part = [this](const std::string& id) { _help->on = _help->on == id ? "" : id, _help->writes = Writes::None, _pages_old = true; };
  in.view->not_mine = [this](const Stroke& s) { return _keys.wants(s); };
  go_to(over_all);
  if (from != arrangement().you() || _front >= 0 || trimmed(_text).empty()) return;
  // Something stands on the line: that is what one wants to know about, and most of all the part the caret is at.
  if (const Command* c = command_of(_text)) {
    h.before.clear(), help_to(At::Word, c->word);
    for (const Told& t : parts_of(_text, nullptr, h.book))
      if (_line->caret() >= t.from && _line->caret() <= t.to)
        for (const Wants& w : c->wants)
          if (says_of(w, h.book.entry(c->word)) == t.is) h.on = "part/" + w.field;
  }
}
void Terminal::close_help() {
  const auto at = _in.find(over_all);
  if (at == _in.end()) return;
  at->second.view->remove(), _in.erase(at);
  const int to = _help->from;
  go_to(_in.contains(to) ? to : arrangement().you());
}
void Terminal::help_to(At at, const std::string& id) {
  HelpState& h = *_help;
  if (h.at != at || h.id != id) h.before.emplace_back(h.at, h.id);
  if (h.before.size() > 50) h.before.erase(h.before.begin());
  h.at = at, h.id = id, h.on.clear(), h.pointed.clear();
  h.writes = at == At::Board ? Writes::Finder : at == At::Quest ? Writes::Room : Writes::None;
  if (const auto in = _in.find(over_all); in != _in.end()) in->second.chosen.clear(), in->second.view->body().scroll_to({});
  _pages_old = true;
}
void Terminal::help_back() {
  HelpState& h = *_help;
  if (h.before.empty()) return h.at == At::Board ? close_help() : help_to(At::Board, "");
  const auto [at, id] = h.before.back();
  help_to(at, id), h.before.pop_back(), h.before.pop_back();
}

// ---- the room ----

void Terminal::open_quest(const std::string& id) {
  HelpState& h = *_help;
  const Quest* q = h.book.quest(id);
  if (!q) return;
  h.finder.set("");
  help_to(At::Quest, id);
  if (h.room.quest == id && (h.room.talk || !h.room.why_not.empty())) return;
  h.hints = q->goals.empty() ? 3 : 0, h.step = 0, h.put.clear(), h.put_in = false, h.closed.erase(id), h.typed.clear(), h.line.set("");
  h.name.set(q->tool ? q->tool->name : ""), h.folder.set("");
  h.room = {}, h.room.quest = id;
  if (!h.known.told_of_rooms) return h.tell_first = true, h.writes = Writes::None, void();
  make_room();
}
void Terminal::make_room() {
  HelpState& h = *_help;
  const Quest* q = h.book.quest(h.room.quest);
  if (!q) return;
  h.room = {}, h.room.quest = q->id, h.step = 0;
  const Place& place = Place::here();
  // A check may have another program in the room's place, that speaks as it does.
  const std::string other = place.told.empty() ? "" : check_room();
  h.room.talk = std::make_unique<Errand>("room", !other.empty() ? start_of(python(), {"-B", other}) : start_of(place.file, {"--chore", "room"}), place.source, true);
  h.room.talk->on_news([w = waker()] { w.wake(); });
  Kept make(Kept::Map{});
  make["make"] = utf8(q->file);
  h.room.talk->tell(practice::one_row(make));
  h.writes = Writes::Room, _pages_old = true;
}
void Terminal::room_does(const std::string& line, int step) {
  HelpState& h = *_help;
  Practice& r = h.room;
  if (!r.talk || trimmed(line).empty()) return;
  if (!r.made || r.runs()) return r.waits.emplace_back(line, step), void(_pages_old = true);
  if (const Quest* q = h.book.quest(r.quest); q && step < 0)
    for (std::size_t i = 0; i < q->steps.size(); ++i)
      if (trimmed(q->steps[i].type) == trimmed(line)) { // one line may stand in two steps: it is the first that was not done
        step = int(i);
        if (std::ranges::none_of(r.did, [&](const Practice::Did& d) { return d.step == int(i); })) break;
      }
  for (auto& [_, is] : r.files)
    if (is != "gone") is = "there";
  std::erase_if(r.files, [](const auto& f) { return f.second == "gone"; });
  r.did.push_back({line, "", true, false, ++r.n, step, {}, Clock::now()});
  if (r.did.size() > 60) r.did.pop_front();
  Kept run(Kept::Map{});
  // `drag <what> <where>` is what somebody would do in their folders, where nobody of WeaverOS's is told of it.
  if (const std::vector<Word> dragged = words_of(line); dragged.size() == 3 && dragged[0].text == "drag") run["drag"] = dragged[1].text, run["to"] = dragged[2].text;
  else {
    run["run"] = line;
    // For a shell: as the book says of its step, and as somebody types it by hand where a quest is about Git.
    const Quest* q = h.book.quest(r.quest);
    const std::vector<Word> typed = words_of(line);
    if (q && step >= 0 ? q->steps[std::size_t(step)].at == "shell" : !typed.empty() && typed[0].text == "git") run["at"] = "shell";
  }
  run["n"] = std::int64_t(r.n);
  r.talk->tell(practice::one_row(run)), _pages_old = true;
}
void Terminal::room_answer(bool yes) {
  Practice& r = _help->room;
  if (!r.asks || !r.talk) return;
  Kept row(Kept::Map{});
  row["answer"] = yes ? "yes" : "no";
  r.did.empty() ? void() : void(r.did.back().came += (r.did.back().came.empty() ? "" : "\n") + ("You answered: " + (yes ? r.asks->yes : r.asks->no)));
  r.asks.reset(), r.talk->tell(practice::one_row(row)), _help->writes = _help->before_asked, _pages_old = true;
}
/// What it said, row by row.
void Terminal::look_at_room() {
  if (!_help || !_help->room.talk) return;
  HelpState& h = *_help;
  Practice& r = h.room;
  const Quest* q = h.book.quest(r.quest);
  for (const std::string& row : r.talk->said()) {
    _pages_old = true;
    const auto all = Kept::from_text(row);
    if (!all || !all->map()) {
      if (!r.made) r.why_not = harmless(row);
      continue;
    }
    if (const std::string no = text(*all, "not"); !no.empty()) {
      if (!r.made) r.why_not = no;
      else if (r.runs()) r.did.back().came = no, r.did.back().ok = false, r.did.back().ended = true;
    }
    if (const Kept* made = all->find("made"); made && made->as_bool().value_or(false)) r.made = true;
    if (const Kept* files = all->find("files"); files && files->list())
      for (const Kept& f : *files->list())
        if (f.list() && f.list()->size() == 2 && (*f.list())[0].as_text() && (*f.list())[1].as_text()) {
          const std::string name = harmless(*(*f.list())[0].as_text()), is = harmless(*(*f.list())[1].as_text());
          const auto at = std::ranges::find(r.files, name, [](const auto& each) { return each.first; });
          if (at != r.files.end()) at->second = is;
          else r.files.emplace_back(name, is);
        }
    if (const Kept* asks = all->find("asks"); asks && asks->map()) {
      r.asks = Practice::Asks{text(*asks, "about"), text(*asks, "says"), "Yes", "No"};
      if (const Kept* buttons = asks->find("buttons"); buttons && buttons->list()) {
        const auto name = [&](std::size_t i, const std::string& usual) {
          const auto& all_of = *buttons->list();
          return i < all_of.size() && all_of[i].list() && all_of[i].list()->size() > 1 && (*all_of[i].list())[1].as_text() ? harmless(*(*all_of[i].list())[1].as_text(), true) : usual;
        };
        r.asks->yes = name(0, "Yes"), r.asks->no = name(buttons->list()->size() - 1, "No");
        // A button's first row is its name, and what comes after that says what it means.
        for (const auto& [named, is] : {std::pair{&r.asks->yes, &r.asks->yes_is}, std::pair{&r.asks->no, &r.asks->no_is}})
          if (const std::size_t end = named->find('\n'); end != std::string::npos) {
            *is = named->substr(end + 1), named->resize(end);
            std::ranges::replace(*is, '\n', ' ');
          }
      }
      if (h.writes == Writes::None || h.writes == Writes::Room) h.before_asked = h.writes; // one is there again after the answer
      h.writes = Writes::None, h.quiet = Clock::now() + std::chrono::milliseconds(500);
    }
    if (const Kept* came = all->find("came"); came && (came->as_text() || came->list()) && r.runs()) {
      Practice::Did& d = r.did.back();
      const Kept* ok = all->find("ok");
      std::string words = came->as_text() ? *came->as_text() : "";
      if (came->list())
        for (const Kept& each : *came->list())
          if (each.as_text()) words += (words.empty() ? "" : "\n") + *each.as_text();
      words = harmless(words, true);
      while (!words.empty() && (words.back() == '\n' || words.back() == ' ')) words.pop_back();
      if (d.step >= 0 && q && !q->steps[std::size_t(d.step)].shows.empty()) {
        // Both without what is another each time, by the one function that the book's check has as well.
        const auto differs = what_differs(living::read_file(Place::here().source / "help" / "book.json").value_or(""));
        const auto same = [&](const std::string& all_of) { return joined(same_of(rows_of(all_of), differs)); };
        d.other = other_rows(same(joined(q->steps[std::size_t(d.step)].shows)), same(words));
      }
      const std::size_t before = d.came.empty() ? 0 : std::size_t(std::ranges::count(d.came, '\n')) + 1;
      for (std::size_t& n : d.other) n += before;
      d.came += (d.came.empty() ? "" : "\n") + as_seen(words), d.ok = !ok || ok->as_bool().value_or(true), d.ended = true;
    }
    if (r.means.of == text(*all, "means") && !r.means.of.empty()) r.means.does = as_seen(harmless(text(*all, "does"))), r.means.faint = as_seen(harmless(text(*all, "faint"))), r.means.known = true;
    if (const Kept* goal = all->find("goal"); goal && goal->map()) {
      r.goal.clear();
      if (const Kept* of = goal->find("of"); of && of->list())
        for (const Kept& each : *of->list()) r.goal.push_back(each.as_bool().value_or(false));
      const Kept* done = goal->find("done");
      if (done && done->as_bool().value_or(false) && !std::exchange(r.done, true)) quest_is_done();
    }
  }
  // One that says that it cannot be made waits for another row all the same: here there is none.
  if (r.talk->ended() || (!r.made && !r.why_not.empty())) {
    if (r.why_not.empty()) r.why_not = r.made ? "The room has ended." : "The room could not be made.";
    if (r.runs()) r.did.back().ended = true, r.did.back().ok = false;
    r.talk.reset(), r.waits.clear(), r.asks.reset(), _pages_old = true;
  }
  if (r.talk && r.made && !r.runs() && !r.waits.empty()) {
    const auto [line, step] = r.waits.front();
    r.waits.pop_front(), room_does(line, step);
  }
  if (r.runs()) _pages_old = _pages_old || Clock::now() - r.did.back().since > std::chrono::seconds(1);
  if (const std::string now = trimmed(h.line.text); now != r.means.of && r.talk && r.made && !r.runs() && !r.asks) {
    r.means = {now, {}, {}, false}, _pages_old = true;
    const std::vector<Word> typed = words_of(now);
    if (typed.empty()) return;
    if (wants_a_hint(now)) return void((r.means.does = "has a hint for you", r.means.known = true));
    if (typed.size() == 3 && typed[0].text == "drag") return void((r.means.does = "moves it as one does in Explorer, and nobody is told", r.means.known = true));
    Kept ask(Kept::Map{});
    ask["means"] = now;
    if (typed[0].text == "git") ask["at"] = "shell";
    r.talk->tell(practice::one_row(ask));
  }
}
/// The moment that one remembers. What was on its way to the line does nothing here.
void Terminal::quest_is_done() {
  HelpState& h = *_help;
  const Quest* q = h.book.quest(h.room.quest);
  if (!q) return;
  h.closed.erase(q->id), h.on.clear(), h.writes = Writes::None, h.quiet = Clock::now() + std::chrono::milliseconds(1500);
  if (const auto in = _in.find(over_all); in != _in.end()) in->second.view->body().scroll_to({});
  std::string tool; // that was taken with it before
  for (const Known::Did& d : h.known.did)
    if (d.quest == q->id) tool = d.tool;
  std::erase_if(h.known.did, [&](const Known::Did& d) { return d.quest == q->id; });
  h.known.did.push_back({q->id, q->title, q->know, living::local_time(), tool});
  keep_known();
}
void Terminal::keep_known() {
  const auto file = Place::here().own() / "quests.json";
  if (!write_whole(file, _help->known.to_text())) say(Said::By::Trouble, "", utf8(file) + " could not be written: what you know is not kept.");
}

// ---- its pages ----

Page Terminal::help_page() {
  HelpState& h = *_help;
  h.parts.clear();
  Page page;
  switch (h.at) {
  case At::Quest: page = quest_page(); break;
  case At::Word: page = word_page(); break;
  case At::Words: page = words_page(); break;
  case At::Keys: page = keys_page(); break;
  case At::Known: page = known_page(); break;
  default: page = board();
    // The first of what was found, also when that is there a moment later than the others.
    if (std::string& chosen = _in[over_all].chosen; !h.moved && !trimmed(h.finder.text).empty())
      if (const auto first = std::ranges::find_if(page.rows, [](const PageRow& r) { return !r.id.empty(); }); first != page.rows.end() && first->id != chosen) chosen = first->id, page = board();
  }
  page.widest = 118, page.down = h.down;
  if (const auto in = _in.find(over_all); h.at == At::Board && !h.known.did.empty() && in != _in.end() && in->second.view->letters_wide() > 150) page.beside = known_rows(), page.share = 58;
  if (h.at != At::Board) page.deeds.push_back({mark('b'), "Back", [this] { help_back(); }});
  page.deeds.push_back({_keys.of("help"), "To your line", [this] { close_help(); }});
  return page;
}
/// A letter by itself is a mark only where nobody writes.
std::string Terminal::mark(char letter) const { return _help->writes == Writes::None ? std::string(1, letter) : std::string("Ctrl+") + char(letter - 'a' + 'A'); }

Page Terminal::board() {
  HelpState& h = *_help;
  Page page;
  page.title = "Help";
  page.rows.push_back(title("What do you want to be able to do?"));
  page.rows.push_back({.words = h.finder.text, .tone = Tone::Strong, .sign_tone = Tone::Good, .shape = Shape::Sheet, .prompt = "find > ", .caret = h.writes == Writes::Finder ? std::ptrdiff_t(h.finder.caret) : -1});
  const bool looks = !trimmed(h.finder.text).empty();
  if (!looks) page.rows.push_back(sentence("Type a few letters of it. Or take one below, by its number, or with Up, Down and Enter.", Tone::Faint));
  const std::string& chosen = _in[over_all].chosen;
  int n = 0;
  const auto put = [&](const Quest& q) {
    const bool done = h.known.has(q.id), on = "quest:" + q.id == chosen, goes = h.room.quest == q.id && h.room.talk;
    PageRow r{.id = "quest:" + q.id, .mark = !looks && ++n < 10 ? std::to_string(n) : "", .sign = done ? "\xe2\x9c\x93" : goes ? "\xe2\x97\x90" : "\xe2\x97\x8b", .words = q.title, .tone = on ? Tone::Strong : Tone::Plain,
              .right = about_minutes(q.minutes), .sign_tone = done ? Tone::Good : goes ? Tone::Ask : Tone::Faint, .unmarked = !looks && n > 9};
    if (on) {
      r.more = (q.wish.empty() ? q.use : q.wish) + (q.goal.empty() ? "" : "\nWhat is wanted: " + q.goal);
      if (done) r.more += "\nYou know: " + q.know;
      r.deeds.push_back({"Enter", goes ? "Go on" : done ? "Once more" : q.goals.empty() ? "Read it" : "Begin", [this, id = q.id] { open_quest(id); }, true});
    }
    page.rows.push_back(std::move(r));
  };
  if (looks) {
    const auto all = find_in(h.book, h.finder.text);
    // Somebody who has just read a word types it here as well. What only looks is done by the first Enter; anything else has
    // its row under what was found, as `close` may be only a word that one looks for.
    const Resolved line = resolved(trimmed(h.finder.text));
    const Command* word = line.prose || !line.acts() ? nullptr : command_of(line.typed);
    const HelpEntry* entry = word ? h.book.entry(word->word) : nullptr;
    const auto put_line_row = [&] {
      page.rows.push_back(heading("On your line"));
      page.rows.push_back({.id = "line", .words = "Enter does it on your line.", .tone = chosen == "line" ? Tone::Strong : Tone::Plain, .more = chosen == "line" ? one_line_of(row_of(line).does) : "", .name = line.typed, .column = 20});
    };
    const bool first = word && (word->word == "help" || (entry && entry->changes == "looks"));
    if (first) put_line_row();
    for (const auto& [is, over] : {std::pair{FoundInHelp::Is::Quest, "To do"}, {FoundInHelp::Is::Word, "Words"}, {FoundInHelp::Is::Key, "Keys"}}) {
      int many = 0;
      for (const FoundInHelp& f : all) {
        if (f.is != is || many == 5) continue;
        if (many++ == 0) page.rows.push_back(heading(over));
        if (is == FoundInHelp::Is::Quest) put(*h.book.quest(f.id));
        else if (is == FoundInHelp::Is::Word) page.rows.push_back({.id = "word:" + f.id, .words = f.says, .tone = "word:" + f.id == chosen ? Tone::Strong : Tone::Plain, .rows = 1, .name = f.title, .column = 20});
        else page.rows.push_back({.id = "key:" + f.id, .words = f.says, .right = _keys.of(f.id), .rows = 1, .name = f.title, .column = 20});
      }
    }
    if (word && !first) put_line_row();
    if (all.empty() && !word) page.rows.push_back(sentence("Nothing here is called so. Other words for it may find it; and " + _keys.of("otherwise") + " tells us what you were looking for.", Tone::Faint));
    return page;
  }
  std::string shelves; // on which nothing can be done yet
  for (const HelpDoor& d : h.book.doors) {
    bool first = true;
    std::vector<std::string> later;
    for (const std::string& id : d.quests)
      if (const Quest* q = h.book.quest(id); q && !q->waits.empty()) later.push_back(q->title);
      else if (q) {
        if (std::exchange(first, false)) page.rows.push_back(heading(d.title));
        put(*q);
      }
    later.insert(later.end(), d.later.begin(), d.later.end());
    if (first && !later.empty()) shelves += (shelves.empty() ? "" : " \xc2\xb7 ") + d.title;
    if (first || later.empty()) continue;
    std::string names = "later: ";
    for (std::size_t i = 0; i < std::min<std::size_t>(2, later.size()); ++i) names += (i ? " \xc2\xb7 " : "") + later[i];
    page.rows.push_back({.sign = " ", .words = names + (later.size() > 2 ? std::format(" \xc2\xb7 and {} more", later.size() - 2) : ""), .tone = Tone::Faint, .rows = 1, .unmarked = true});
  }
  if (h.book.quests.empty()) page.rows.push_back(sentence("No quests came with this WeaverOS. Its words and keys are here all the same.", Tone::Faint));
  if (!shelves.empty()) page.rows.push_back(heading("Later")), page.rows.push_back({.sign = " ", .words = shelves, .tone = Tone::Faint, .unmarked = true});
  if (const Tour is = Tour::read(tour_file()); is.wrong.empty() && !as_on_linux) {
    page.rows.push_back(heading("To be shown around"));
    page.rows.push_back({.id = "tour", .words = is.says + " `tour` on your line begins it too.", .tone = chosen == "tour" ? Tone::Strong : Tone::Plain, .name = is.title, .column = 26});
  }
  page.rows.push_back(heading("To look up"));
  const auto more = [&](const char* id, const char* name, std::string says) { page.rows.push_back({.id = id, .words = std::move(says), .name = name, .column = 20}); };
  if (!h.known.did.empty()) more("known", "What you know", std::format("{} {} worth keeping", h.known.did.size(), h.known.did.size() == 1 ? "sentence" : "sentences"));
  more("words", "Every word", "what each does, how it is written, and an example");
  more("keys", "Every key", "and which you can change");
  more("options", "What you can set", "puts `config` onto your line");
  for (const std::string& wrong : h.book.troubles) page.rows.push_back({.sign = "!", .words = wrong, .tone = Tone::Faint, .sign_tone = Tone::Ask});
  PageRow version = sentence("This is WeaverOS " WEAVEROS_VERSION ".", Tone::Faint);
  version.apart = true;
  page.rows.push_back(std::move(version));
  return page;
}

/// A line of the book's with its parts, and room under it for what one of them is.
void Terminal::put_line(std::vector<PageRow>& rows, const std::string& name, const std::string& line, const std::vector<Told>& told, const std::string& prompt, Tone tone) {
  HelpState& h = *_help;
  PageRow r{.words = line, .tone = tone, .sign_tone = Tone::Ask, .shape = Shape::Sheet, .on = h.pointed.empty() ? h.on : h.pointed, .prompt = prompt};
  for (std::size_t i = 0; i < told.size(); ++i) {
    r.parts.push_back({told[i].from, told[i].to, name + "/" + std::to_string(i)}), h.parts.push_back(r.parts.back().id);
    if (r.on == r.parts.back().id) _detail = told[i];
  }
  rows.push_back(std::move(r));
}

Page Terminal::quest_page() {
  HelpState& h = *_help;
  Practice& r = h.room;
  Page page;
  const Quest* q = h.book.quest(h.id);
  if (!q) return page.title = "Help", page.calm = "This one is not in the book any more.", page;
  page.title = "Help", page.count = q->title, page.share = h.hints > 2 ? 50 : 42, page.to_end = true;
  auto& rows = page.rows;
  _detail = {};
  if (h.tell_first) {
    rows.push_back(title(q->title)), rows.push_back(sentence(q->wish));
    rows.push_back(heading("First, once: what a practice room is", Tone::Ask));
    rows.push_back(sentence("You do this in a room of its own: a folder that is made for it, with real programs and a session that knows nothing of yours. Windows itself keeps it apart: from your files, your session and the network."));
    rows.push_back(sentence("It is made now, in a second or so, and a name for it is entered with Windows while it stands. When you leave it, all of that is gone. So you can do nothing wrong in there."));
    rows.push_back({.deeds = {{"Enter", "Make the room, and begin", [this] { _help->tell_first = false, _help->known.told_of_rooms = true, keep_known(), make_room(); }, true}}, .shape = Shape::Sentence});
    return page;
  }
  const bool reward = r.done && !h.closed.contains(q->id);
  if (reward) {
    rows.push_back(heading("\xe2\x9c\xa6  Done", Tone::Good));
    rows.push_back(sentence(q->goal.empty() ? q->title : q->goal, Tone::Faint));
    rows.push_back({.words = q->know, .shape = Shape::Kept});
    rows.push_back(sentence("It stands in \"What you know\" from now on.", Tone::Faint));
    if (q->tool) {
      rows.push_back(heading("A tool for you, if you want it"));
      rows.push_back({.words = h.name.text, .tone = Tone::Strong, .sign_tone = Tone::Good, .shape = Shape::Sheet, .prompt = "alias ", .caret = h.writes == Writes::Name ? std::ptrdiff_t(h.name.caret) : -1});
      const Filled line = filled_in(q->tool->line, h.folder.text);
      const bool asks = q->tool->line.contains(blank);
      rows.push_back({.words = asks && !line.wrong.empty() ? q->tool->line : line.line, .tone = Tone::Plain, .sign_tone = Tone::Faint, .shape = Shape::Sheet, .prompt = "    = "});
      rows.push_back(sentence(q->tool->is, Tone::Faint));
      if (asks && !h.put_in) {
        // It comes to nothing before the person has said which, and what they say is looked at as they say it.
        rows.push_back({.words = h.folder.text, .tone = Tone::Strong, .sign_tone = Tone::Ask, .shape = Shape::Sheet, .prompt = std::string(blank) + " ", .caret = h.writes == Writes::Blank ? std::ptrdiff_t(h.folder.caret) : -1});
        rows.push_back(h.folder.text.empty() ? sentence(q->tool->blank.empty() ? line.wrong : q->tool->blank, Tone::Ask) : line.wrong.empty() ? sentence("That folder is there.", Tone::Good) : sentence(line.wrong, Tone::Ask));
      }
      if (!h.put.empty()) rows.push_back(sentence(h.put, h.put_in ? Tone::Good : Tone::Bad));
      else if (line.wrong.empty()) {
        const AliasPlan plan = alias_plan({AliasWish::What::Put, trimmed(h.name.text), line.line});
        if (!plan.can()) rows.push_back(sentence(plan.wrong + (plan.right.empty() ? "" : ". " + plan.right), Tone::Ask));
        else if (!plan.has.empty()) rows.push_back(sentence("You have one called so by now, which goes then: " + plan.has, Tone::Ask));
      }
      if (!h.put_in) {
        PageRow deeds{.shape = Shape::Sentence};
        const bool writes = h.writes == Writes::Name || h.writes == Writes::Blank;
        deeds.deeds.push_back({writes ? "Enter" : mark('a'), "Put it among my words", [this] { take_tool(); }, true});
        if (!writes && asks) deeds.deeds.push_back({mark('f'), "Which folder", [this] { _help->writes = Writes::Blank; }});
        if (!writes) deeds.deeds.push_back({mark('e'), "Another name", [this] { _help->writes = Writes::Name; }});
        rows.push_back(std::move(deeds));
      }
    }
    bool first = true;
    for (const std::string& id : q->then)
      if (const Quest* next = h.book.quest(id)) {
        if (std::exchange(first, false)) rows.push_back(heading("What you could do next"));
        rows.push_back({.id = "quest:" + id, .sign = h.known.has(id) ? "\xe2\x9c\x93" : "\xe2\x97\x8b", .words = next->title, .right = about_minutes(next->minutes), .sign_tone = Tone::Good});
      }
    page.deeds.push_back({mark('s'), "How it is usually done", [this, id = q->id] { _help->closed.insert(id), _help->hints = 3; }});
  } else {
    rows.push_back(title(q->title));
    if (!q->wish.empty()) rows.push_back(sentence(q->wish));
    else if (!q->use.empty()) rows.push_back(sentence(q->use));
    if (!q->goal.empty()) rows.push_back(heading("What is wanted")), rows.push_back(sentence(q->goal));
    for (std::size_t i = 0; i < q->goals.size(); ++i) {
      const bool so = i < r.goal.size() && r.goal[i];
      rows.push_back({.sign = so ? "\xe2\x97\x8f" : "\xe2\x97\x8b", .words = q->goals[i], .tone = so ? Tone::Plain : Tone::Faint, .sign_tone = so ? Tone::Good : Tone::Faint});
    }
    for (int i = 0; i < std::min(h.hints, int(q->hints.size())); ++i) rows.push_back(heading(i ? "And which word" : "A hint")), rows.push_back(sentence(q->hints[std::size_t(i)]));
    if (h.hints > 2) steps_of(*q, rows);
    else if (!q->goals.empty()) {
      const char* next = h.hints < int(q->hints.size()) ? (h.hints ? "Which word" : "A hint") : "How it is usually done";
      rows.push_back({.deeds = {{mark('h'), next, [this, n = int(q->hints.size())] { _help->hints = _help->hints < n ? _help->hints + 1 : 3, _help->step = 0, _help->down = _help->hints < 3; }}}, .shape = Shape::Sentence});
    }
    if (r.done) page.deeds.push_back({mark('s'), "What you know by it", [this, id = q->id] { _help->closed.erase(id); }});
  }
  room_half(*q, page.beside);
  if (h.writes == Writes::None && r.talk && !r.asks) page.deeds.push_back({"/", "Into the room", [this] { _help->writes = Writes::Room; }});
  if (!r.asks) page.deeds.push_back({mark('n'), "The room anew", [this] { make_room(); }}); // while it asks, `y` and `n` are its question's
  return page;
}

void Terminal::steps_of(const Quest& q, std::vector<PageRow>& rows) {
  HelpState& h = *_help;
  const Practice& r = h.room;
  rows.push_back(heading(q.goals.empty() ? "Step by step" : "How it is usually done"));
  h.step = std::min(h.step, q.steps.empty() ? 0 : q.steps.size() - 1);
  for (std::size_t i = 0; i < q.steps.size(); ++i) {
    const HelpStep& s = q.steps[i];
    const auto did = std::ranges::find_if(r.did.rbegin(), r.did.rend(), [&](const Practice::Did& d) { return d.step == int(i) && d.ended; });
    const bool on = i == h.step, ran = did != r.did.rend();
    rows.push_back({.id = "step:" + std::to_string(i), .mark = std::to_string(i + 1), .sign = ran ? "\xe2\x9c\x93" : "", .words = s.say, .tone = on ? Tone::Strong : Tone::Faint, .rows = on ? 0 : 1, .sign_tone = Tone::Good});
    if (!on) continue;
    const std::size_t begins = rows.size();
    if (!s.type.empty()) put_line(rows, "line", s.type, parts_of(s.type, &s, h.book), "  " + std::string(s.at == "shell" ? "shell > " : "> "), Tone::Strong);
    if (!s.press.empty())
      if (const Action* a = action_named(s.press)) rows.push_back(sentence("Press " + _keys.of(s.press) + ": " + a->says + ". This window hears it, and not the room."));
    if (!s.look.empty()) rows.push_back(sentence("Look at " + s.look + ", in the room's files on the right."));
    // What a part is stands under the line, whichever part it is of: always there, where the eye is, and nothing moves for it.
    const std::size_t detail = rows.size();
    if (!s.asks.empty()) rows.push_back(sentence("WeaverOS asks you:", Tone::Ask)), put_line(rows, "asks", as_seen(joined(s.asks)), parts_of_shown(as_seen(joined(s.asks)), s, "asks"), "", Tone::Faint);
    const std::string came = joined(s.shows);
    const bool alike = ran && !came.empty() && did->other.empty();
    if (!came.empty() && (!alike || h.shows)) put_line(rows, "came", as_seen(came), parts_of_shown(as_seen(came), s), "", Tone::Faint);
    if (!s.type.empty()) rows.insert(rows.begin() + std::ptrdiff_t(detail), _detail.is.empty() ? sentence("Left and Right, or the mouse: what each part is.", Tone::Faint, 2) : sentence(_detail.of + ":  " + _detail.is, Tone::Plain, 2));
    if (alike) {
      PageRow row = sentence("What came out in the room is as it stands here.", Tone::Good);
      row.deeds.push_back({mark('o'), h.shows ? "Fold it" : "Show it here", [this] { _help->shows = !_help->shows; }});
      rows.push_back(std::move(row));
    } else if (ran && !came.empty()) rows.push_back(sentence(std::format("{} of what came out {} marked on the right.", did->other.size() == 1 ? "One row" : std::to_string(did->other.size()) + " rows", did->other.size() == 1 ? "is another: it is" : "are others: they are"), Tone::Ask));
    if (ran && !s.so.empty()) rows.push_back(sentence(s.so));
    if (!s.type.empty() && r.talk) {
      PageRow deeds{.shape = Shape::Sentence};
      deeds.deeds.push_back({mark('t'), "Try it in the room", [this, i] { try_step(i); }, true});
      deeds.deeds.push_back({mark('c'), "Change it first", [this, line = s.type] { _help->line.set(line), _help->writes = Writes::Room; }});
      if (!s.real.empty() && !r.asks) deeds.deeds.push_back({mark('y'), "To your own line", [this, line = s.real] { close_help(), begin_line(line); }});
      rows.push_back(std::move(deeds));
    }
    for (std::size_t n = begins; n < rows.size(); ++n) rows[n].with_it = true;
  }
  if (q.ways.empty()) return;
  rows.push_back(heading("Other ways, and what comes of them"));
  for (const Quest::Way& w : q.ways) {
    rows.push_back(sentence(w.say, Tone::Faint));
    for (const HelpStep& each : w.steps) {
      const std::string line = !each.drag.empty() ? "drag " + each.drag + " " + each.to : each.type;
      if (!line.empty()) rows.push_back({.words = line, .tone = Tone::Faint, .sign_tone = Tone::Faint, .shape = Shape::Sheet, .prompt = "  > "});
      if (!each.so.empty()) rows.push_back(sentence(each.so, Tone::Faint));
    }
  }
}
/// With those before it that were not done yet, as each begins where the one before ended.
void Terminal::try_step(std::size_t step) {
  HelpState& h = *_help;
  const Quest* q = h.book.quest(h.room.quest);
  if (!q || step >= q->steps.size()) return;
  for (std::size_t i = 0; i < step; ++i)
    if (!q->steps[i].type.empty() && std::ranges::none_of(h.room.did, [&](const Practice::Did& d) { return d.step == int(i); })) room_does(q->steps[i].type, int(i));
  room_does(q->steps[step].type, int(step));
}

void Terminal::room_half(const Quest& q, std::vector<PageRow>& rows) {
  HelpState& h = *_help;
  const Practice& r = h.room;
  rows.push_back(heading("The practice room", Tone::Ask));
  if (!r.talk) {
    rows.push_back(sentence(r.why_not.empty() ? "There is no room here now." : r.why_not, r.made ? Tone::Faint : Tone::Bad));
    if (!r.made) rows.push_back(sentence("The page can be read without it.", Tone::Faint));
  }
  for (const std::string& each : q.plays) rows.push_back(sentence("Only played in here: " + each + ".", Tone::Faint));
  // A folder has a row only where nothing in it has one.
  auto files = r.files;
  std::ranges::sort(files);
  const auto has_more = [&](const auto& f) { return f.first.ends_with('/') && std::ranges::any_of(files, [&](const auto& o) { return o.first != f.first && o.first.starts_with(f.first) && (f.second == "gone" || o.second != "gone"); }); };
  for (const auto& [name, is] : files)
    if (!has_more(std::pair{name, is})) rows.push_back({.sign = is == "new" ? "+" : is == "gone" ? "\xe2\x88\x92" : is == "changed" ? "~" : "\xc2\xb7", .words = name, .tone = is == "new" || is == "changed" ? Tone::Plain : Tone::Faint, .right = is == "there" ? "" : is, .sign_tone = is == "new" || is == "changed" ? Tone::Good : is == "gone" ? Tone::Bad : Tone::Faint});
  if (r.talk && !r.made) rows.push_back(sentence("It is being made ...", Tone::Faint));
  for (const Practice::Did& d : r.did) {
    rows.push_back({.words = d.typed, .tone = Tone::Strong, .sign_tone = Tone::Faint, .shape = Shape::Sheet, .prompt = "> ", .apart = true});
    if (!d.came.empty()) rows.push_back({.words = d.came, .tone = d.ok ? Tone::Plain : Tone::Bad, .shape = Shape::Sheet, .other = d.other});
    else if (d.ended) rows.push_back(sentence("(It said nothing.)", Tone::Faint));
    if (!d.ended && !r.asks) rows.push_back(sentence(std::format("It runs, {} s ...", std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - d.since).count()), Tone::Faint));
  }
  if (r.asks) {
    rows.push_back(heading("The practice room asks. This decides nothing outside it.", Tone::Ask));
    if (!r.asks->says.empty()) rows.push_back({.words = r.asks->says, .shape = Shape::Sheet});
    rows.push_back({.deeds = {{"y", r.asks->yes, [this] { room_answer(true); }, false, r.asks->yes_is}, {"n", r.asks->no, [this] { room_answer(false); }, false, r.asks->no_is}}, .shape = Shape::Sentence});
  } else if (r.talk) {
    rows.push_back({.words = h.line.text, .tone = Tone::Strong, .sign_tone = Tone::Ask, .shape = Shape::Sheet, .prompt = "room > ", .caret = h.writes == Writes::Room ? std::ptrdiff_t(h.line.caret) : -1, .apart = true});
    // What it comes to, before Enter, as under one's own line. Its room is always kept: nothing moves with a letter.
    rows.push_back(sentence(r.means.does.empty() ? " " : r.means.does)), rows.push_back(sentence(r.means.faint.empty() ? " " : r.means.faint, Tone::Faint, 2));
    for (const auto& [line, _] : r.waits) rows.push_back(sentence("then: " + line, Tone::Faint));
  }
}

void Terminal::take_tool() {
  HelpState& h = *_help;
  const Quest* q = h.book.quest(h.room.quest);
  if (!q || !q->tool || h.put_in) return;
  _pages_old = true;
  const Filled line = filled_in(q->tool->line, h.folder.text);
  if (!line.wrong.empty()) return void(h.writes = Writes::Blank); // the caret goes to what is wanted yet, and why stands under it
  const AliasDone done = put_or_drop_alias({AliasWish::What::Put, trimmed(h.name.text), line.line});
  h.put_in = done.ok, h.put = done.words;
  if (!h.put_in) return;
  h.writes = Writes::None;
  for (Known::Did& d : h.known.did)
    if (d.quest == q->id) d.tool = trimmed(h.name.text) + " = " + line.line;
  keep_known();
}

Page Terminal::word_page() {
  HelpState& h = *_help;
  Page page;
  page.title = "Help", page.count = "a word";
  const Command* c = command_named(h.id);
  if (!c) return page.calm = "There is no word called that.", page;
  const HelpEntry* e = h.book.entry(h.id);
  auto& rows = page.rows;
  _detail = {};
  rows.push_back(title(c->word));
  std::string does = e && !e->use.empty() ? e->use : c->help + "."; // the entry says it whole, and nothing is said twice
  if (!does.empty() && does[0] >= 'a' && does[0] <= 'z') does[0] = char(does[0] - 'a' + 'A');
  rows.push_back(sentence(does));
  if (e && !e->changes.empty()) rows.push_back(sentence(e->changes == "looks" ? "It only looks, and changes nothing." : e->changes == "asks" ? "WeaverOS asks you before it does it." : "It changes something.", Tone::Faint));
  rows.push_back(heading("How it is written"));
  const std::string all = usage(*c);
  std::vector<Told> told;
  std::vector<std::string> names;
  for (const Wants& w : c->wants) {
    const std::string piece = !w.option.empty() ? w.option : "<" + w.field + ">";
    if (const std::size_t at = all.find(piece); at != std::string::npos && w.option != "--tag") told.push_back({at, at + piece.size(), piece, says_of(w, e)}), names.push_back(w.field);
  }
  PageRow line{.words = all, .tone = Tone::Strong, .sign_tone = Tone::Good, .shape = Shape::Sheet, .on = h.pointed.empty() ? h.on : h.pointed, .prompt = "  "};
  for (std::size_t i = 0; i < told.size(); ++i) line.parts.push_back({told[i].from, told[i].to, "part/" + names[i]}), h.parts.push_back(line.parts.back().id);
  rows.push_back(line);
  if (told.empty()) rows.push_back(sentence("It wants nothing after it.", Tone::Faint));
  std::size_t widest = 0;
  for (const Told& t : told) widest = std::max(widest, t.of.size());
  for (std::size_t i = 0; i < told.size(); ++i) {
    const auto w = std::ranges::find(c->wants, names[i], &Wants::field);
    rows.push_back({.sign = line.on == "part/" + names[i] ? "\xe2\x96\xb8" : " ", .words = told[i].is + (e && e->without.contains(names[i]) ? " Without it: " + e->without.at(names[i]) : ""), .tone = line.on == "part/" + names[i] ? Tone::Strong : Tone::Plain, .right = w->must ? "" : "can be left out", .sign_tone = Tone::Good,
                    .name = told[i].of, .column = int(widest) + 3});
  }
  const auto step = [&](const HelpStep& s, const std::string& name) {
    if (!s.say.empty()) rows.push_back(sentence(s.say));
    if (!s.type.empty()) put_line(rows, name, s.type, parts_of(s.type, &s, h.book), "  > ", Tone::Strong), rows.back().example = true;
    if (!s.shows.empty()) put_line(rows, name + "-came", as_seen(joined(s.shows)), parts_of_shown(as_seen(joined(s.shows)), s), "", Tone::Faint);
    if (_detail.is.size() && (h.pointed.empty() ? h.on : h.pointed).starts_with(name)) rows.push_back(sentence(_detail.of + ":  " + _detail.is));
    if (!s.so.empty()) rows.push_back(sentence(s.so));
  };
  if (e && !e->comes.empty()) {
    rows.push_back(heading("What comes of it"));
    for (std::size_t i = 0; i < e->comes.size(); ++i) step(e->comes[i], "comes" + std::to_string(i));
  }
  if (e && !e->wrong.empty()) {
    rows.push_back(heading("When it goes wrong"));
    for (std::size_t i = 0; i < e->wrong.size(); ++i) step(e->wrong[i], "wrong" + std::to_string(i));
  }
  if (const auto with = h.book.with(c->word); !with.empty()) {
    rows.push_back(heading("Learn it by doing"));
    for (const Quest* q : with) rows.push_back({.id = "quest:" + q->id, .sign = h.known.has(q->id) ? "\xe2\x9c\x93" : "\xe2\x97\x8b", .words = q->title, .right = about_minutes(q->minutes), .sign_tone = Tone::Good});
  }
  if (e && !e->beside.empty()) {
    rows.push_back(heading("Beside it"));
    for (const auto& [word, says] : e->beside) rows.push_back({.id = "word:" + word, .words = says, .name = word, .column = 16});
  }
  page.deeds.push_back({"y", "To your own line", [this, word = c->word] { close_help(), begin_line(word + " "); }});
  return page;
}

Page Terminal::words_page() {
  HelpState& h = *_help;
  Page page;
  page.title = "Help", page.count = "every word";
  page.rows.push_back(title("Every word"));
  std::set<std::string> had;
  const auto put = [&](const Command& c) {
    if (had.insert(c.word).second) page.rows.push_back({.id = "word:" + c.word, .words = c.help, .rows = 1, .name = c.word, .column = 26});
  };
  for (const HelpDoor& d : h.book.doors) {
    bool first = true;
    for (const std::string& w : d.words)
      if (const Command* c = command_named(w)) {
        if (std::exchange(first, false)) page.rows.push_back(heading(d.title));
        put(*c);
      }
  }
  bool first = true;
  for (const Command& c : commands()) {
    if (had.contains(c.word)) continue;
    if (std::exchange(first, false) && !had.empty()) page.rows.push_back(heading("The others"));
    put(c);
  }
  return page;
}
Page Terminal::keys_page() {
  Page page;
  page.title = "Help", page.count = "every key";
  page.rows.push_back(title("Every key"));
  page.rows.push_back(sentence("`keys open` opens the file in which you give any of them another one.", Tone::Faint));
  constexpr const char* where[] = {"Everywhere, also in a program's tab", "At your line", "In a program's tab", "In a place beside it", "The line's own"};
  int last = -1;
  for (const Action& a : actions()) {
    if (int(a.where) != last) page.rows.push_back(heading(where[last = int(a.where)]));
    page.rows.push_back({.id = std::string("key:") + a.id, .words = a.says, .right = _keys.of(a.id), .name = a.name, .column = 18});
  }
  return page;
}
/// The sentences that were earned, the newest first, with the tools that were taken.
std::vector<PageRow> Terminal::known_rows() {
  const HelpState& h = *_help;
  std::vector<PageRow> rows{title("What you know")};
  for (auto d = h.known.did.rbegin(); d != h.known.did.rend(); ++d) {
    PageRow know = sentence(d->know);
    know.apart = true;
    rows.push_back(std::move(know));
    rows.push_back({.sign = "\xe2\x9c\x93", .words = d->title, .tone = Tone::Faint, .right = d->at.substr(0, 10), .sign_tone = Tone::Good});
    if (!d->tool.empty()) rows.push_back({.words = d->tool, .tone = Tone::Faint, .sign_tone = Tone::Good, .shape = Shape::Sheet, .prompt = "  alias "});
  }
  return rows;
}
Page Terminal::known_page() {
  Page page;
  page.title = "Help", page.count = "what you know";
  page.rows = known_rows();
  std::size_t n = _help->known.did.size();
  for (PageRow& r : page.rows)
    if (r.shape == Shape::Usual) r.id = "quest:" + _help->known.did[--n].quest; // and the way back into it
  return page;
}

// ---- its keys ----

/// `by_mouse`: one click chooses what can be read more of, and what is only a way elsewhere is gone at once.
void Terminal::help_chosen(const std::string& id, bool by_mouse) {
  HelpState& h = *_help;
  InPlace& in = _in[over_all];
  const std::string rest = id.substr(std::min(id.size(), id.find(':') + 1));
  _pages_old = true;
  if (id.starts_with("quest:")) return open_quest(rest);
  if (id.starts_with("step:")) return void((h.step = std::size_t(std::atoi(rest.c_str())), h.on.clear(), h.writes = Writes::None, in.chosen = id));
  if (id.starts_with("word:")) return help_to(At::Word, rest);
  if (id == "line") {
    // Just as the row under it said: what it comes to is looked at once more by `enter`.
    const std::string line = trimmed(h.finder.text);
    h.finder.set(""), close_help();
    if (by_mouse) return put_by_hand(line, "", {}); // a click runs nothing: it stands on the line, and the row under it says what it does
    if (_front >= 0) to_front(-1);
    put(line, {"", "", line}), _put = {}, _row = resolved(), _changed = false;
    return enter();
  }
  if (id == "words") return help_to(At::Words, "");
  if (id == "tour") return tour("");
  if (id == "keys" || id.starts_with("key:")) return h.at == At::Keys ? void(in.chosen = id) : help_to(At::Keys, "");
  if (id == "known") return help_to(At::Known, "");
  if (id == "options") return close_help(), begin_line("config");
}

void Terminal::help_hears(const std::vector<Stroke>& strokes) {
  HelpState& h = *_help;
  for (const Stroke& s : strokes) {
    const auto here = _in.find(over_all);
    if (here == _in.end()) return;
    InPlace& in = here->second;
    const Page page = in.view->page();
    _pages_old = true;
    const bool enter = s.key == Key::Enter || s.key == Key::PadEnter;
    const auto among = [&](const std::string& mark) {
      for (const auto* half : {&page.rows, &page.beside})
        for (const PageRow& r : *half)
          for (const Deed& d : r.deeds)
            if (d.mark == mark && d.act) return d.act(), true;
      for (const Deed& d : page.deeds)
        if (d.mark == mark && d.act) return d.act(), true;
      return false;
    };
    const auto step_through = [&](int by) {
      std::vector<std::string> ids;
      for (const PageRow& r : page.rows)
        if (!r.id.empty()) ids.push_back(r.id);
      if (ids.empty()) return;
      const auto at = std::ranges::find(ids, in.chosen);
      h.moved = true;
      in.chosen = ids[std::size_t(std::clamp<std::ptrdiff_t>((at == ids.end() ? (by > 0 ? -1 : 0) : at - ids.begin()) + by, 0, std::ptrdiff_t(ids.size()) - 1))];
      if (in.chosen.starts_with("step:")) h.step = std::size_t(std::atoi(in.chosen.c_str() + 5)), h.on.clear();
    };
    if ((h.writes == Writes::None || (s.key != Key::Home && s.key != Key::End)) && in.view->leaf(s)) continue; // where one writes, those two are the line's
    if (s.ctrl && !s.alt && s.key >= Key::A && s.key <= Key::Z) {
      if (!s.again) (void)among(std::string("Ctrl+") + char('A' + int(s.key) - int(Key::A)));
      continue;
    }
    if (h.writes != Writes::None) {
      Typing& t = h.writes == Writes::Finder ? h.finder : h.writes == Writes::Name ? h.name : h.writes == Writes::Blank ? h.folder : h.line;
      if (s.key == Key::Escape && !s.again) {
        if (h.writes == Writes::Finder && !t.text.empty()) t.set("");
        else if (h.writes == Writes::Finder) return close_help();
        else h.writes = Writes::None;
        continue;
      }
      if (h.writes == Writes::Finder && t.text.empty() && s.typed.size() == 1 && s.typed[0] >= '1' && s.typed[0] <= '9' && !s.ctrl && !s.alt) {
        for (const PageRow& r : page.rows)
          if (r.mark == s.typed) in.chosen = r.id;
        continue;
      }
      if (h.writes == Writes::Finder && (s.key == Key::Up || s.key == Key::Down)) {
        step_through(s.key == Key::Up ? -1 : 1);
        continue;
      }
      if (h.writes == Writes::Room && (s.key == Key::Up || s.key == Key::Down)) {
        if (h.typed.empty()) continue;
        h.in_typed = s.key == Key::Up ? (h.in_typed ? h.in_typed - 1 : 0) : std::min(h.typed.size(), h.in_typed + 1);
        t.set(h.in_typed < h.typed.size() ? h.typed[h.in_typed] : "");
        continue;
      }
      if (enter) {
        if (s.again) continue;
        if (h.writes == Writes::Name || h.writes == Writes::Blank) take_tool();
        else if (h.writes == Writes::Finder) {
          if (!in.chosen.empty()) help_chosen(in.chosen, false);
        } else if (const std::string line = trimmed(t.text); !line.empty()) {
          if (wants_a_hint(line)) among(mark('h'));
          else room_does(line, -1);
          h.typed.push_back(line), h.in_typed = h.typed.size(), t.set("");
        }
        continue;
      }
      if (t.takes(s)) {
        if (h.writes == Writes::Finder) in.chosen.clear(), h.moved = false;
        if (h.writes == Writes::Name || h.writes == Writes::Blank) h.put.clear();
      }
      continue;
    }
    if (s.key == Key::Escape && !s.again) {
      if (!h.on.empty()) h.on.clear();
      else help_back();
      continue;
    }
    if (Clock::now() < h.quiet) continue; // what was on its way to the line
    if (s.key == Key::Up || s.key == Key::Down) {
      step_through(s.key == Key::Up ? -1 : 1);
      continue;
    }
    if ((s.key == Key::Left || s.key == Key::Right) && !h.parts.empty()) {
      const auto at = std::ranges::find(h.parts, h.on);
      const std::ptrdiff_t now = at == h.parts.end() ? (s.key == Key::Right ? -1 : std::ptrdiff_t(h.parts.size())) : at - h.parts.begin();
      h.on = h.parts[std::size_t(std::clamp<std::ptrdiff_t>(now + (s.key == Key::Right ? 1 : -1), 0, std::ptrdiff_t(h.parts.size()) - 1))];
      continue;
    }
    if (s.again) continue;
    if (s.key == Key::Backspace) {
      if (h.at != At::Board || !h.before.empty()) help_back(); // one step back, and it never leaves
      continue;
    }
    if (enter) {
      if (!among("Enter") && !in.chosen.empty()) help_chosen(in.chosen, false);
      continue;
    }
    const std::string typed = small(s.typed);
    if (typed.empty()) continue;
    if (typed == "/") {
      h.writes = h.at == At::Quest && h.room.talk && !h.room.asks ? Writes::Room : h.writes;
      if (h.at != At::Quest) help_to(At::Board, "");
      continue;
    }
    if (among(typed)) continue;
    for (const PageRow& r : page.rows)
      if (!r.mark.empty() && r.mark == typed) {
        in.chosen = r.id;
        if (r.id.starts_with("step:")) help_chosen(r.id, false);
        break;
      }
  }
}

} // namespace terminal
