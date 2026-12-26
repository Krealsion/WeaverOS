// `open garden`: the text that an application is made of is laid out as a file (opened.hpp), on the maker's table where the person has
// one, and else in whatever they open texts with. What is written there goes to the session, and counts in the running one at once.
// The word does no more than that: whose it is to change a text, whether the application bears it and what a next version is, all that
// is the session's (session/texts.cpp).

#include "opened.hpp"
#include "terminal.hpp"

#include "line_words.hpp"

#include <algorithm>
#include <format>
#include <fstream>

namespace terminal {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

namespace {
using zen::detail::path_of;
using zen::detail::utf8;
std::string text(const loom::Value& v, const char* field) {
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::Text) ? c->as_text() : std::string{};
}
bool yes(const loom::Value& v, const char* field) {
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::Bool) && c->as_bool();
}
constexpr const char* from_before = "The session is from before there was such a word. `restart` begins the newest one.";
} // namespace

std::filesystem::path Terminal::table_program() const {
  const std::string folder = _options.words("table");
  if (folder.empty()) return {};
#if defined(_WIN32)
  const fs::path program = path_of(folder) / "table.exe";
#else
  const fs::path program = path_of(folder) / "table";
#endif
  std::error_code none;
  return fs::is_regular_file(program, none) ? program : fs::path();
}

/// By its files: the session is not asked for what a row under the line says, or a menu.
bool Terminal::is_a_text(const std::string& name) {
  const fs::path in = Place::here().home / "apps" / path_of(name);
  std::error_code none;
  const auto stamp = fs::last_write_time(in / "app.json", none);
  if (none) return false;
  auto& [when, is] = _texts[small(name)];
  if (when == stamp) return is;
  std::ifstream file(in / "app.json", std::ios::binary);
  const auto all = zen::Kept::from_text(std::string(std::istreambuf_iterator<char>(file), {}));
  const zen::Kept* const n = all ? all->at("now/n") : nullptr;
  when = stamp;
  return is = n && n->as_whole() && fs::is_regular_file(in / std::to_string(*n->as_whole()) / "assets" / "application.txt", none);
}

void Terminal::open_app(const std::string& asked, const std::string& what) {
  const std::string name = called_here(asked); // its folder and its files are called so
  if (!_opened) _opened = std::make_unique<Opened>(Place::here().own() / "open", [wake = waker()] { wake.wake(); });
  if (what != "back") return _to_open.push_back(name);
  const auto before = _opened->before(name);
  if (!before) return say(Said::By::Terminal, "", "The text of " + name + " was not opened here, so there is none to go back to. `back " + name + "` returns to the version before.");
  if (!_opened->put(name, *before)) return say(Said::By::Trouble, "", "The text of " + name + " could not be written into " + utf8(_opened->folder_of(name)) + ".");
  _to_change[name] = {*before, true};
}

void Terminal::look_at_opened() {
  // One that was opened before this window began is looked at as well: somebody may have it on the table still.
  if (!_opened && !_looked_for_opened) {
    _looked_for_opened = true;
    if (std::error_code none; fs::is_directory(Place::here().own() / "open", none)) _opened = std::make_unique<Opened>(Place::here().own() / "open", [wake = waker()] { wake.wake(); });
  }
  if (!_opened) return;
  for (auto& [name, written] : _opened->written()) _to_change[name] = {std::move(written), false};
  if (!_link || !_stood.connected) return;
  // What a message looks like is known a moment after it is first asked for.
  if (!_to_open.empty()) {
    if (_link->no_such_shape("living.LookText", 1)) _to_open.clear(), say(Said::By::Trouble, "", from_before);
    else if (const auto shape = _link->shape("living.LookText", 1))
      for (const std::string& name : std::exchange(_to_open, {})) {
        loom::Value v(shape);
        v.set("name", loom::Cell::text(name));
        _asked[_link->ask({"living.desk"}, v)] = {name, nullptr, Asked::Why::Opens, {}};
      }
  }
  // One at a time, and always the last that was written: whoever types is faster than that.
  if (_change_ask || _to_change.empty()) return;
  if (_link->no_such_shape("living.ChangeText", 1)) return void(_to_change.clear());
  const auto shape = _link->shape("living.ChangeText", 1);
  if (!shape) return;
  const auto next = _to_change.begin();
  loom::Value v(shape);
  v.set("name", loom::Cell::text(next->first)).set("text", loom::Cell::text(next->second.first));
  _change_back = next->second.second;
  _asked[_change_ask = _link->ask({"living.desk"}, v)] = {next->first, nullptr, Asked::Why::Changes, {}};
  _to_change.erase(next);
}

bool Terminal::opened_heard(const Arrival& a, const Asked& asked) {
  // `open garden keep` was typed, and is done: that is the text to go back to from now on.
  if (asked.why == Asked::Why::Person)
    if (const auto keeps = _keeping.extract(asked.label); keeps && a.kind == Arrival::Kind::Answer && _opened) _opened->settled(keeps.mapped());
  if (asked.why != Asked::Why::Opens && asked.why != Asked::Why::Changes) return false;
  const std::string& name = asked.label;
  const std::string words = a.value ? !text(*a.value, "reason").empty() ? text(*a.value, "reason") : text(*a.value, "why") : a.words;
  if (asked.why == Asked::Why::Changes) {
    _change_ask = 0;
    const bool back = std::exchange(_change_back, false);
    if (a.kind == Arrival::Kind::Answer) {
      _change_said.clear();
      if (back) say(Said::By::Terminal, "", name + " has the text again that it had when you opened it. What it has counted stays.");
      else if (Clock::now() - _change_told > std::chrono::seconds(4)) notice(name + " has what you wrote");
      _change_told = Clock::now();
    } else if (words != std::exchange(_change_said, words)) say(Said::By::Trouble, "", words + (words.empty() || words.ends_with('.') ? "" : ".")); // once, and not at each letter
    return true;
  }
  if (a.kind != Arrival::Kind::Answer || !a.value) return say(Said::By::Trouble, "", words.empty() ? "The session did not say what the text of " + name + " is." : words + "."), true;
  if (!text(*a.value, "why").empty()) return say(Said::By::Terminal, "", text(*a.value, "why") + ". `launch " + name + "` opens its window."), true;
  const std::string version = text(*a.value, "version"), called = name + (version.empty() ? "" : " " + version);
  std::string why;
  const fs::path file = _opened->lay({name, version, text(*a.value, "text"), text(*a.value, "made_out_of"), yes(*a.value, "own"), yes(*a.value, "changed")}, &why);
  if (file.empty()) return say(Said::By::Trouble, "", "The text of " + name + " is not opened: " + why), true;
  if (!yes(*a.value, "open")) do_it(resolved("launch " + name)); // what is changed counts in the one that runs
  const std::string then = " `open " + name + " keep` makes its next version of it, and `open " + name + " back` has it as it was.";
  if (const fs::path program = table_program(); !program.empty()) {
    if (still_runs(_tables[name])) return say(Said::By::Terminal, "", called + " lies on your table already, with the text that it runs by." + then), true;
    _tables[name] = begin_program(program, {{"MAKER_TABLE", utf8(_opened->folder_of(name))}, {"MAKER_TABLE_OPENS", name}, {"WEAVEROS_HOME", utf8(Place::here().home)}}, &why);
    if (_tables[name]) return window_ways.hide = Place::here().told.empty() && would_cover(), say(Said::By::Terminal, "", called + " lies on your table. What you change there counts here at once." + then), true;
    say(Said::By::Trouble, "", "Your table did not open: " + why + ". It is " + utf8(program));
  }
  // A check looks at what is said, and has nobody to close what is opened.
  if (const std::string wrong = Place::here().told.empty() && !Place::unseen ? open_text(file) : ""; !wrong.empty()) return say(Said::By::Trouble, "", wrong + ". It is " + utf8(file)), true;
  window_ways.hide = Place::here().told.empty() && would_cover();
  say(Said::By::Terminal, "", "The text of " + called + " is open in your editor: " + utf8(file) + ". Each time you save it, it counts here at once." + then);
  return true;
}

} // namespace terminal
