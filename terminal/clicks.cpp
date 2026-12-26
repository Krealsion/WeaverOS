// What is named in a letter, an answer or the log, and is something that WeaverOS knows (things.hpp): what it says when the mouse
// is at it, what a click does, and what its menu has.
//
// A click runs nothing. What runs is run by Enter, or by "Run it" in a menu that shows the whole line as it will be run; and
// what was shown is held against what the line comes to in that moment.

#include "terminal.hpp"

#include "line_words.hpp"
#include "outside.hpp"
#include "place.hpp"
#include "program_window.hpp"

#include <zengine/assets.hpp>

#include <algorithm>
#include <format>
#include <set>

namespace terminal {

using namespace zen;
namespace fs = std::filesystem;
using zen::detail::path_of;
using zen::detail::utf8;
using Clock = std::chrono::steady_clock;
using Tone = ThingCard::Row::Tone;

namespace {
/// So long a menu stands before "Run it" in it counts: an Enter or a click that was on its way decides nothing that it has.
constexpr auto unread = std::chrono::milliseconds(400);
constexpr const char* shell_name = as_on_linux ? "your shell" : "PowerShell";

std::string sized(std::uintmax_t bytes) { return bytes < 1024 ? std::format("{} bytes", bytes) : bytes < 1024 * 1024 ? std::format("{:.1f} KB", double(bytes) / 1024) : std::format("{:.1f} MB", double(bytes) / 1024 / 1024); }
/// "24 Dec, 23:54".
std::string day_of(fs::file_time_type t) {
  static constexpr const char* months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  const std::time_t at = std::chrono::system_clock::to_time_t(std::chrono::clock_cast<std::chrono::system_clock>(std::chrono::time_point_cast<std::chrono::seconds>(t)));
  std::tm is{};
#if defined(_WIN32)
  if (::localtime_s(&is, &at) != 0) return {};
#else
  if (!::localtime_r(&at, &is)) return {};
#endif
  return std::format("{} {}, {:02}:{:02}", is.tm_mday, months[std::clamp(is.tm_mon, 0, 11)], is.tm_hour, is.tm_min);
}
bool ends(const std::string& path, std::initializer_list<const char*> with) {
  const std::string s = small(path);
  return std::ranges::any_of(with, [&](const char* e) { return s.ends_with(e); });
}
/// How a file is shown, without anything in it being run: a page is read here; a folder and a picture the system shows, with a
/// program of its own; of all else only its folder.
enum class Shows { Here, Outside, Not };
Shows how_shown(const std::string& path, const Looks::Is& is) {
  if (is.folder || ends(path, {".png", ".jpg", ".jpeg", ".gif", ".bmp", ".webp"})) return Shows::Outside;
  return is.size > Looks::most || ends(path, {".zip", ".exe", ".dll", ".wasm", ".pdf", ".lnk", ".url", ".msi"}) ? Shows::Not : Shows::Here;
}
/// So many steps of a block stand in its menu, which runs none of them.
constexpr std::size_t most_seen = 6;
std::string name_of(const std::string& path) {
  const std::string bare = path.substr(0, path.find_last_not_of("/\\") + 1);
  return bare.substr(bare.find_last_of("/\\") + 1);
}
constexpr const char* for_shell_is = "shell "; ///< before a step for a shell, among those that are done one after the other
std::string in_quotes(const std::string& path) { return path.find(' ') == std::string::npos ? path : "\"" + path + "\""; }
} // namespace

/// It has said what it had to say, in whichever window.
void Terminal::no_card() {
  if (_hands.pointed) _hands.pointed->quiet = true;
  for (auto& [_, own] : _beside)
    if (own.hands.pointed) own.hands.pointed->quiet = true;
}
void Terminal::set_up_hands() {
  _looks = std::make_unique<Looks>([w = waker()] { w.wake(); });
  _hands.find = [this](const std::string& words, bool whole) {
    const Around now = around();
    std::vector<Thing> out = things_in(words, {[&](const std::string& line) { return sound(line, now); },
                             [&](const std::string& path) { const Looks::Is is = _looks->at(path); return is.known ? std::optional(is.there) : std::nullopt; },
                             [](const std::string& each) { return !of_another_pc(each).empty(); }}, whole);
    // The session is asked now what these words are to it, so that it is known when somebody points at one a second later.
    for (const Thing& t : out)
      if (const Command* c = t.kind == Thing::Kind::Command && now.shape ? command_named(words_of(t.line).front().text) : nullptr; c && !c->shape.empty()) (void)now.shape(c->shape, c->version);
    return out;
  };
  _hands.click = [this](const Thing& t, const std::vector<Thing>& all, const std::string& from) {
    no_card();
    if (one_click_too_many()) return;
    if (t.kind == Thing::Kind::File) return show_file(t.line);
    if (t.kind == Thing::Kind::Shell || t.kind == Thing::Kind::Block) return see_block(t, from); // all of it is seen before any of it runs
    put_by_hand(t.line, from, {});
  };
  _hands.menu = [this](const Thing& t, const std::vector<Thing>& all, const std::string& from) { return menu_of(t, from); };
  root.add<ThingCard>(&_hands, [this](const Hands::Pointed& p) { return about(p); }).pin(Spot::TopLeft).size(fill(), fill()).name("thing");
  _marks = &root.add<Marks>().pin(Spot::TopLeft).size(fill(), fill());
}

// ---- by a letter ----

/// All that a click does something to in the first window, the nearest to the line first: what was said last, then what is named in
/// the places, then their rows. Under a page that lies over the places there is nothing to be had.
std::vector<Terminal::Taking> Terminal::all_takeable() {
  std::vector<Taking> out, rows;
  const auto of = [&](int place, const PlaceView& view) {
    for (Takeable& t : view.takeable()) (t.thing ? out : rows).push_back({{}, place, std::move(t)});
  };
  if (const auto over = _in.find(over_all); over != _in.end()) of(over_all, *over->second.view);
  else {
    if (_front < 0)
      for (Takeable& t : _back->takeable()) out.push_back({{}, in_the_log, std::move(t)});
    for (const int place : places_in_order())
      if (const auto in = _in.find(place); in != _in.end() && in->second.window == 0 && !out_of_sight(place) && !in->second.view->folded()) of(place, *in->second.view);
  }
  out.insert(out.end(), std::make_move_iterator(rows.begin()), std::make_move_iterator(rows.end()));
  return out;
}
void Terminal::show_marks() {
  no_card();
  _taking = all_takeable();
  const std::vector<std::string> names = marks_for(_taking.size());
  _taking.resize(names.size());
  for (std::size_t i = 0; i < names.size(); ++i) _taking[i].name = names[i];
  _marks->typed.clear(), look_at_marks();
  _line->deaf = !_taking.empty();
  for (auto& [_, in] : _in) in.view->deaf(!_taking.empty());
}
void Terminal::leave_marks() {
  _taking.clear(), _marks->all.clear(), _marks->typed.clear(), _line->deaf = false;
  for (auto& [_, in] : _in) in.view->deaf(false);
}
/// They go where their things go, and with them: a letter never comes to mean something else while it is there.
void Terminal::look_at_marks() {
  std::vector<Taking> now = all_takeable();
  std::erase_if(_taking, [&](Taking& t) {
    const auto is = std::ranges::find_if(now, [&](const Taking& n) { return n.place == t.place && n.is.same(t.is); });
    if (is == now.end()) return Clock::now() - t.seen > std::chrono::milliseconds(250); // a place that was built anew stands nowhere for a step
    t.is.box = is->is.box, t.seen = Clock::now(), now.erase(is);
    return false;
  });
  _marks->all.clear();
  for (const Taking& t : _taking) _marks->all.push_back({t.name, t.is.box, !t.is.thing});
}
void Terminal::marks_hear(const std::vector<Stroke>& strokes) {
  look_at_marks();
  if (_taking.empty()) return leave_marks(); // all of it went meanwhile
  for (const Stroke& s : strokes) {
    if (s.again || will_write(s) || (s.typed.empty() && s.key >= Key::LeftCtrl)) continue; // its letter comes right behind it; Shift, or what is held yet
    const std::string typed = _marks->typed + small(s.typed);
    if (s.ctrl || s.alt || s.typed.size() != 1 || std::ranges::none_of(_taking, [&](const Taking& t) { return t.name.starts_with(typed); })) {
      // Any other key only puts them away. What came right behind it in this same step is typed where the keys are.
      const std::vector<Stroke> rest(strokes.begin() + (&s - strokes.data()) + 1, strokes.end());
      leave_marks();
      if (const int place = at_place(); place != arrangement().you()) _in[place].next = rest;
      else if (_front < 0) _line->take(rest);
      return;
    }
    const auto is = std::ranges::find(_taking, typed, &Taking::name);
    if (is == _taking.end()) {
      _marks->typed = typed;
      continue;
    }
    const Taking one = *is;
    leave_marks();
    if (one.is.thing) return _hands.click(*one.is.thing, {}, one.is.from);
    if (const auto in = _in.find(one.place); in != _in.end() && in->second.view->on_choose) {
      const auto choose = in->second.view->on_choose; // copied: it may take the view out
      _by_letter = true, choose(one.is.row), _by_letter = false;
    }
    return;
  }
}

void Terminal::look_at_things() {
  _hands.rims = arrangement().buttons;
  // What is there, and what one's own words stand for, makes a thing of what was none.
  if (const std::uint64_t now = _looks->changes(); now != _looks_were) _looks_were = now, ++_hands.news;
  for (const Looks::Page& page : _looks->take()) {
    if (!page.wrong.empty()) {
      say(Said::By::Trouble, name_of(page.path), page.wrong + ": " + page.path);
      continue;
    }
    const Looks::Is is = _looks->at(page.path);
    say(Said::By::Other, name_of(page.path), page.path + (is.there ? ", " + sized(is.size) + ", from " + day_of(is.when) : "") + "\n\n" + page.words);
  }
  look_at_chain(), look_at_shown();
  // A menu that was left by Escape, or by a press beside it, leaves nobody with the keys.
  if (const auto of = _in.find(_menu_of); _menu_of >= 0 && (of == _in.end() || !of->second.view->menu_open())) {
    _menu_of = -1;
    if (of != _in.end() && of->second.view->nobody_has_keys()) go_to(of->first);
  }
}

// ---- what it is ----

std::vector<ThingCard::Row> Terminal::about(const Hands::Pointed& p) {
  std::vector<ThingCard::Row> out;
  const auto add = [&](std::string words, Tone tone = Tone::Plain) { if (!words.empty()) out.push_back({std::move(words), tone}); };
  if (p.thing.kind == Thing::Kind::File) {
    const Looks::Is is = _looks->at(p.thing.line);
    if (!is.there) return add("it is not there any more", Tone::Look), out;
    if (is.folder) add(std::format("a folder with {} in it", is.size == 0 ? "nothing" : is.size == 1 ? "one thing" : is.size >= 1000 ? "a thousand things or more" : std::to_string(is.size) + " things") + ", from " + day_of(is.when));
    else add(sized(is.size) + ", from " + day_of(is.when));
    const Shows how = how_shown(p.thing.line, is);
    add(std::string(how == Shows::Here ? "Click: read it here" : how == Shows::Not ? "Click: its folder" : is.folder ? "Click: open it" : "Click: look at it") + "   Right click: more", Tone::Faint);
    return out;
  }
  if (p.thing.kind == Thing::Kind::Block) {
    const auto shells = std::ranges::count(p.thing.steps, true, &Step::shell);
    const std::size_t many = p.thing.steps.size();
    add((many == 1 ? std::string("one step") : std::to_string(many) + " steps that belong together") + ", " + (shells == 0 ? "for WeaverOS" : std::size_t(shells) == many ? std::string("for ") + shell_name + ", in one tab" : std::string("some for ") + shell_name + " and some for WeaverOS"));
    add("Click: see them whole, and run them   Right click: more", Tone::Faint);
    return out;
  }
  if (p.thing.kind == Thing::Kind::Shell) {
    add(std::string("a line for ") + shell_name + ", and none of WeaverOS's words. It would run as you, and can do what you can");
    add("Click: see it whole, and run it   Right click: more", Tone::Faint);
    return out;
  }
  // By the very words that the row under the line would have.
  const Resolved r = resolved_for(p.thing.line);
  if (r.kind == Resolved::Kind::Waiting) return add("one moment: " + r.wrong, Tone::Faint), out;
  const Row row = row_of(r);
  add((r.acts() ? "" : "just now: ") + harmless(row.does), r.acts() ? Tone::Plain : Tone::Look);
  if (!r.through.empty() && r.acts()) add("by '" + harmless(r.through.front()) + "', a word of yours", Tone::Faint);
  add(harmless(row.faint), Tone::Faint);
  add("Click: onto your line   Right click: run it, and more", Tone::Faint);
  return out;
}

/// A line out of somebody else's words, understood as if it stood on the prompt; but what it names on another PC is not looked at.
Resolved Terminal::resolved_for(const std::string& line) {
  if (const std::string there = of_another_pc(line); !there.empty()) {
    Resolved r;
    r.kind = Resolved::Kind::Wrong, r.typed = line, r.wrong = "it names a place on another PC, " + there + ", and only a look there tells that PC of you";
    return r;
  }
  return resolve(line, around(line));
}

// ---- by a click ----

void Terminal::put_by_hand(const std::string& line, const std::string& from, std::vector<std::string> rest) {
  if (_front >= 0) to_front(-1);
  if (_in.contains(over_all)) clear_over();
  if (_text != line) put(line, {"", from, line}, true);
  fetch(), go_to(arrangement().you());
  _chain.reset();
  if (!rest.empty()) _chain = Chain{.from = from, .now = line, .rest = std::move(rest), .many = 0}, _chain->many = int(_chain->rest.size()) + 1;
}

void Terminal::show_file(const std::string& path) {
  const Looks::Is is = _looks->at(path);
  if (!is.there) return say(Said::By::Trouble, "", "It is not there any more: " + path);
  const Shows how = how_shown(path, is);
  how == Shows::Here ? fetch(), _looks->read(path) : open_outside(path, how == Shows::Not);
}

void Terminal::open_outside(const std::string& path, bool in_its_folder) {
  if (!stays_here(path_of(path))) return say(Said::By::Trouble, "", "It leads to another PC, and is not opened: " + path);
  // A check looks at what is said, and has nobody to close what is opened.
  const std::string wrong = !Place::here().told.empty() || Place::unseen ? "" : in_its_folder ? show_in_folder(path_of(path)) : open_text(path_of(path));
  if (!wrong.empty()) return say(Said::By::Trouble, "", wrong + ". It is " + path);
  say(Said::By::Terminal, "", (in_its_folder ? "Its folder is open, with it chosen: " : "Open: ") + path);
  window_ways.hide = Place::here().told.empty() && would_cover(); // it would lie over it
}

// ---- its menu ----

std::vector<MenuRow> Terminal::menu_of(const Thing& t, const std::string& from) {
  const auto opened = Clock::now();
  const auto meant = [opened] { return Clock::now() - opened > unread; };
  std::vector<MenuRow> out;
  // First, whole, what any of it is about. It is read there, and not pressed.
  if (t.kind == Thing::Kind::Block)
    for (std::size_t i = 0; i < std::min(t.steps.size(), most_seen); ++i) out.push_back({.words = i + 1 == most_seen && t.steps.size() > most_seen ? std::format("and {} more", t.steps.size() - i) : t.steps[i].line, .strong = true});
  else out.push_back({.words = t.line, .strong = true});
  const Resolved shown = t.kind == Thing::Kind::Command ? resolved_for(t.line) : Resolved{};
  if (t.kind == Thing::Kind::Command) out.push_back({.words = harmless(shown.kind == Resolved::Kind::Waiting ? shown.wrong : row_of(shown).does)});
  const auto facts = t.kind == Thing::Kind::File ? _looks->at(t.line) : Looks::Is{};
  bool first = true;
  const bool example = from == "help"; // no agent can be called so. It speaks of a garden in a practice room, and is not run from there
  for (const char* id : deeds_of(t)) {
    const std::string is = id;
    if (example && is != "put-it" && is != "copy-it") continue;
    MenuRow row{.words = action_named(id)->name, .line_before = std::exchange(first, false)};
    if (is == "see-it") row.act = [this, t, from] { see_block(t, from); };
    else if (is == "put-it") row.act = [this, t, from] { put_steps(t, from); };
    else if (is == "run-it") row.enabled = shown.acts(), row.act = [this, line = t.line, shown, meant] { if (meant()) run_as_shown(line, shown); };
    else if (is == "what-is-it") {
      if (t.kind == Thing::Kind::Shell) row.act = [this, line = t.line] { fetch(), say(Said::By::Terminal, "", about_shell(line)); };
      else {
        const std::string mine = shown.through.empty() ? "" : shown.through.front(), word = shown.command ? shown.command->word : words_of(t.line).front().text;
        row.act = [this, line = mine.empty() ? "help " + (word.find(' ') == std::string::npos ? word : "\"" + word + "\"") : "alias " + mine] { fetch(), do_it(resolved_for(line)); };
      }
    } else if (is == "name-it" || is == "key-it") {
      const std::string before = is == "key-it" ? "alias key Ctrl+" : "alias ", line = (t.kind == Thing::Kind::Shell ? "shell " : "") + t.line;
      row.act = [this, before, line, from] { put_by_hand(before + " = " + line, from, {}), _line->caret_to(before.size()); };
    } else if (is == "show-it") {
      const Shows how = how_shown(t.line, facts);
      row.words = how == Shows::Outside ? facts.folder ? "Open it" : "Look at it" : "Read it here", row.enabled = facts.there && how != Shows::Not;
      row.act = [this, path = t.line] { show_file(path); };
    } else if (is == "in-folder") row.act = [this, path = t.line] { open_outside(path, true); };
    else if (is == "copy-it") row.words = t.kind == Thing::Kind::File ? "Copy its path" : "Copy it", row.line_before = true, row.act = [line = t.line] { copy_words(line); };
    out.push_back(std::move(row));
  }
  if (t.kind == Thing::Kind::File && ends(t.line, {".zip"}))
    out.insert(out.end() - 1, MenuRow{.words = "Put `take` with it on my line", .act = [this, line = "take " + in_quotes(t.line), from] { put_by_hand(line, from, {}); }});
  no_card();
  return out;
}

std::string Terminal::about_shell(const std::string& line) {
  std::string out = std::string("It is a line for ") + shell_name + ", which reads it itself: WeaverOS does not know what it does. It would run as you, and can do whatever you can.";
  const std::vector<Word> words = words_of(line);
  if (const Found found = words.empty() || !of_another_pc(line).empty() ? Found{} : program_of(words.front().quoted ? "\"" + words.front().text + "\"" : words.front().text); !found.line.empty()) out += "\n" + words.front().text + " is " + shown(found.line);
  else if (!words.empty()) out += "\n" + words.front().text + " is no program that is found here. It may be a word of the shell's own";
  return out;
}

// ---- a block, seen whole and run with one press ----

/// On one's own line, one after the other: the next comes once the one before it has ended well.
void Terminal::put_steps(const Thing& t, const std::string& from) {
  std::vector<std::string> rest;
  if (t.kind == Thing::Kind::Block)
    for (const Step& s : t.steps) rest.push_back((s.shell ? for_shell_is : "") + s.line);
  else rest.push_back((t.kind == Thing::Kind::Shell ? for_shell_is : "") + t.line);
  // The line is one row: a step with several is for the card alone.
  if (std::ranges::any_of(rest, [](const std::string& s) { return s.contains('\n'); })) return say(Said::By::Terminal, "", "One of its steps has several rows, and your line has one. A click on it shows them all, and `Enter` there runs them.");
  const std::string first = rest.front();
  rest.erase(rest.begin()), put_by_hand(first, from, std::move(rest));
}

/// All of its steps on a card, each whole. Nothing runs before they were seen to the last.
void Terminal::see_block(const Thing& t, const std::string& from) {
  leave_block(), no_card();
  BlockCard& c = _block.emplace();
  c.from = from, c.since = Clock::now();
  c.steps = t.kind == Thing::Kind::Block ? t.steps : std::vector<Step>{{true, t.line, t.at, t.size}};
  c.box = &root.add<Layout>().pin(Spot::Middle).background([] { return look().zen.panel; }).border([] { return look().ask; }, 2).rounded(8).padding({3, 3}).name("block");
  c.view = &c.box->add<PlaceView>();
  c.view->on_choose = [this](const std::string& id) { take_step(std::size_t(std::atoi(id.c_str()))); };
  c.view->not_mine = [this](const Stroke& s) { return _keys.wants(s); };
  c.at_front = _front, c.at = at_place();
  fetch();
  if (_panel) _panel->raise();
  look_at_block(), c.view->focus();
}
void Terminal::leave_block() {
  if (!_block) return;
  const int at = _block->at;
  _block->box->remove(), _block.reset();
  if (_front < 0) go_to(_in.contains(at) ? at : arrangement().you());
}

void Terminal::look_at_block() {
  if (!_block) return;
  BlockCard& c = *_block;
  if (!c.view->body().at_end()) c.seen = false;
  else if (c.laid) c.seen = true;
  const auto shells = std::size_t(std::ranges::count(c.steps, true, &Step::shell));
  const bool mixed = shells > 0 && shells < c.steps.size(), one = c.steps.size() == 1;
  Page page;
  page.title = one ? std::string(shells ? "A line for " : "A word of WeaverOS's") + (shells ? shell_name : "") : std::format("{} steps", c.steps.size()) + (mixed ? "" : shells ? std::string(", for ") + shell_name : std::string(", for WeaverOS"));
  page.count = c.from.empty() ? "" : small(c.from) == small(_settings.name) ? "you wrote it" : c.from + " wrote it";
  int n = 0;
  for (const Step& s : c.steps) {
    PageRow r{.id = std::to_string(n), .words = s.line, .tone = PageRow::Tone::Strong, .theirs = true};
    r.mark = ++n < 10 ? std::to_string(n) : "", r.unmarked = n > 9;
    if (mixed) r.right = s.shell ? shell_name : "WeaverOS";
    if (!s.shell) {
      const Resolved is = resolved_for(s.line);
      r.more = (is.acts() || is.kind == Resolved::Kind::Waiting ? "" : "just now: ") + harmless(is.kind == Resolved::Kind::Waiting ? is.wrong : row_of(is).does);
    }
    page.rows.push_back(std::move(r));
  }
  const std::string how = shells == 0 ? "One after the other, until one goes wrong." : one ? "In a tab of its own. It would run as you, and can do what you can." : mixed ? "Each where it is meant for, one after the other, until one goes wrong. Those for the shell go into one tab." : "In one tab, one after the other, until one goes wrong. They would run as you, and can do what you can.";
  page.rows.push_back({.words = how, .tone = PageRow::Tone::Faint});
  page.deeds.push_back({"Enter", !c.seen ? "Read on: there is more below" : one ? "Run it" : std::format("Run these {}", c.steps.size()), [this] { run_block(); }, true});
  page.deeds.push_back({"p", one ? "Onto my line instead" : "One by one, onto my line", [this] {
                          Thing t{Thing::Kind::Block, 0, 0, {}, _block->steps};
                          const std::string whose = _block->from;
                          leave_block(), put_steps(t, whose);
                        }});
  page.deeds.push_back({"c", "Copy", [this] {
                          std::string all;
                          for (const Step& s : _block->steps) all += (all.empty() ? "" : "\n") + s.line;
                          copy_words(all);
                        }});
  page.deeds.push_back({"Escape", "Leave it", [this] { leave_block(); }});
  // As large as it wants to be, and no larger than the window.
  const double letter = c.view->letter_wide(), tall = theme.text_size * (arrangement().buttons ? 1.75 : 1.42);
  const double wide = std::min(width() - 40, letter * 112);
  double rows = 4.6;
  for (const Step& s : c.steps) {
    std::size_t begins = 0;
    for (std::size_t end = 0; end != std::string::npos; begins = end + 1) end = s.line.find('\n', begins), rows += std::ceil(std::max(1.0, double((end == std::string::npos ? s.line.size() : end) - begins) * letter / (wide - letter * 14)));
    rows += s.shell ? 0 : 1;
  }
  c.box->size(wide, std::min(height() - 24, rows * tall));
  if (c.view->show(std::move(page), "", "", arrangement().buttons)) c.laid = false;
  else c.laid = c.view->box().width > 0;
}

void Terminal::run_block() {
  BlockCard& c = *_block;
  if (Clock::now() - c.since < unread) return; // it was on its way before there was anything to read
  if (!c.seen) return c.view->body().scroll_to(c.view->body().scrolled() + Vector2{0, 0.85 * c.view->body().box().height});
  Chain all{.from = c.from, .many = int(c.steps.size()), .by_itself = true};
  for (const Step& s : c.steps) all.rest.push_back((s.shell ? for_shell_is : "") + s.line);
  leave_block();
  if (_in.contains(over_all)) clear_over(); // what comes of it is to be seen
  if (_front >= 0) to_front(-1);
  _chain = std::move(all);
}

/// One of them alone, onto one's line.
void Terminal::take_step(std::size_t n) {
  if (!_block || n >= _block->steps.size() || Clock::now() - _block->since < unread) return;
  const Step s = _block->steps[n];
  const std::string whose = _block->from;
  leave_block(), put_steps(Thing{Thing::Kind::Block, 0, 0, s.line, {s}}, whose);
}

void Terminal::block_hears(const std::vector<Stroke>& strokes) {
  for (const Stroke& s : strokes) {
    if (!_block) return;
    ScrollView& body = _block->view->body();
    const auto scroll = [&](double by) { body.scroll_to(body.scrolled() + Vector2{0, by}); };
    if (s.key != Key::End && _block->view->leaf(s)) continue; // End would pass over what is to be read
    if (s.key == Key::Up || s.key == Key::Down) scroll((s.key == Key::Up ? -3 : 3) * theme.text_size);
    else if (s.again) continue;
    else if (s.key == Key::Escape) return leave_block();
    else if (s.key == Key::Enter || s.key == Key::PadEnter) return run_block();
    else if (s.typed == " ") scroll(0.85 * body.box().height);
    else if (s.ctrl || s.alt || Clock::now() - _block->since < unread) continue;
    else if (s.typed.size() == 1 && s.typed[0] >= '1' && s.typed[0] <= '9') return take_step(std::size_t(s.typed[0] - '1'));
    else {
      const Page page = _block->view->page();
      for (const Deed& d : page.deeds)
        if (d.mark == small(s.typed) && d.act) return d.act();
    }
  }
}

// ---- running ----

void Terminal::run_as_shown(const std::string& line, const Resolved& shown) {
  const Resolved now = resolved_for(line);
  if (!now.acts() || !same(now, shown))
    return put_by_hand(line, "", {}), say(Said::By::Terminal, "", "Nothing was done: what the line comes to had changed. It stands on your line, and the row under it says what it is now.");
  fetch();
  if (_front >= 0) to_front(-1);
  if (_in.contains(over_all)) clear_over(); // what comes of it is to be seen
  remember(line), do_it(now);
}

void Terminal::look_at_chain() {
  if (!_chain) return;
  Chain& c = *_chain;
  if (c.in_shell) return; // its tab says when they have ended
  if (c.next) { // onto the line once that is empty, or as it was put back: nobody is written over in the middle of a word
    if (!_text.empty() && _typed_since) return;
    const std::string line = c.rest.front();
    c.rest.erase(c.rest.begin()), c.now = line, c.next = false;
    if (_front >= 0) to_front(-1);
    return put(line, {"", c.from, line}, true);
  }
  if (!c.waits_for.empty() || c.pane) return; // it is told when that has ended
  if (c.for_kit) { // done by the kit, one after the other
    if (!_todo.empty() || std::ranges::any_of(_errands, [](const auto& e) { return e->what() != "wake"; })) return;
    return chain_goes_on(!std::exchange(_errand_failed, false));
  }
  if (!c.by_itself || c.rest.empty()) return;
  if (c.rest.front().starts_with(for_shell_is)) { // as many as follow each other go there together, and into the shell that those before had
    std::vector<std::string> steps;
    while (!c.rest.empty() && c.rest.front().starts_with(for_shell_is)) steps.push_back(c.rest.front().substr(std::string_view(for_shell_is).size())), c.rest.erase(c.rest.begin());
    c.now = steps.back(), c.in_shell = true;
    return run_in_shell(std::move(steps), c.from, true);
  }
  if (!_stood.connected) return;
  const std::string line = c.rest.front();
  const Resolved now = resolved_for(line);
  if (now.kind == Resolved::Kind::Waiting) return;
  if (!now.acts()) return say(Said::By::Trouble, "", "`" + line + "` cannot be done: " + row_of(now).does), chain_ends(false);
  c.rest.erase(c.rest.begin()), c.now = line;
  remember(line), _errand_failed = false, do_it(now), chain_is_under_way(now);
}

/// Just after a line of it was begun: what its end will be known by.
void Terminal::chain_is_under_way(const Resolved& r) {
  if (!_chain) return;
  Chain& c = *_chain;
  using Kind = Resolved::Kind;
  if (r.kind == Kind::Ask || r.kind == Kind::Send) c.waits_for = "r" + std::to_string(_next_label);
  else if (r.kind == Kind::Program && !r.own_window && !r.desk && !_tabs.empty()) c.pane = _tabs.back().pane.get();
  else if (!_todo.empty()) c.for_kit = true;
  else chain_goes_on(true);
}

void Terminal::chain_hears(const std::string& label, bool good) {
  if (!_chain || _chain->waits_for.empty() || _chain->waits_for != label) return;
  // What waits for the person's yes has not ended: that is told under the same label once more.
  if (good && std::ranges::any_of(_awaited, [&](const auto& w) { return w.first == label; })) return;
  _chain->waits_for.clear(), chain_goes_on(good);
}

void Terminal::chain_goes_on(bool good) {
  Chain& c = *_chain;
  c.pane = nullptr, c.for_kit = c.in_shell = false, c.waits_for.clear();
  if (!good || c.rest.empty()) return chain_ends(good);
  if (c.by_itself) return; // the next step does it
  c.next = true;
}

bool Terminal::chain_let_go() {
  if (!_chain || !(_chain->by_itself || _chain->under_way() || _chain->next)) return _chain.reset(), false;
  say(Said::By::Terminal, "", _chain->rest.empty() ? "What was begun goes on, and nothing comes after it." : std::format("Let go: {} that {} to come after it.", _chain->rest.size() == 1 ? "the one" : "the " + std::to_string(_chain->rest.size()), _chain->rest.size() == 1 ? "was" : "were"));
  return _chain.reset(), true;
}

void Terminal::chain_ends(bool good) {
  const Chain c = *std::exchange(_chain, std::nullopt);
  if (!good && !c.rest.empty()) say(Said::By::Terminal, "", std::format("That went wrong, so what was to come after it is let go: {}", c.rest.size() == 1 ? "`" + c.rest.front() + "`" : std::to_string(c.rest.size()) + " more, from `" + c.rest.front() + "` on"));
}

} // namespace terminal
