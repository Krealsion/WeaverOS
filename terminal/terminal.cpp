#include "terminal.hpp"
#include "line_words.hpp"
#include "welcome.hpp"
#include "program_window.hpp"

#include <algorithm>
#include <cstdlib>
#include <format>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace terminal {

using namespace zen;
namespace fs = std::filesystem;
using zen::detail::path_of;
using zen::detail::utf8;

namespace {

constexpr const char* title = "WeaverOS";
constexpr std::size_t most_answers = 200, most_history = 1000;

std::wstring env(const wchar_t* name) {
  wchar_t out[4096];
  const DWORD n = ::GetEnvironmentVariableW(name, out, 4096);
  return n > 0 && n < 4096 ? std::wstring(out, n) : std::wstring{};
}
std::optional<std::string> read_file(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  if (!in) return std::nullopt;
  return std::string(std::istreambuf_iterator<char>(in), {});
}
std::string one_line(const std::string& s) { return harmless(s); }
/// The applications that are installed in this home, by their names.
std::vector<std::string> installed() {
  std::vector<std::string> out;
  std::error_code none;
  for (const auto& each : fs::directory_iterator(Place::here().home / "apps", none))
    if (std::error_code bad; fs::exists(each.path() / "app.json", bad) && !utf8(each.path().filename()).starts_with(".")) out.push_back(utf8(each.path().filename()));
  return out;
}
/// Many lines, without the empty ones at the end.
std::string many_lines(const std::string& s) {
  std::string out;
  for (std::size_t i = 0; i < s.size(); ++i)
    if (s[i] != '\r' || i + 1 == s.size() || s[i + 1] != '\n') out += s[i];
  while (!out.empty() && out.back() == '\n') out.pop_back();
  return harmless(out, true);
}

/// The row under the line. It is the terminal's own: nobody's words are drawn as it.
class PreviewRow : public Component {
public:
  std::string does, faint;
  Color color = colors::white;
  bool whole = false;
  PreviewRow() { width(fill()); }
  std::string words() const override { return does + (faint.empty() ? "" : "  " + faint); }

protected:
  double letter() const { return font(mono)->advance(U'0', theme().text_size); }
  double fit_width(double widest) override { return widest; }
  double fit_height(double width) override {
    const double h = font(mono)->line_height(theme().text_size);
    return whole ? h * double(std::min<std::size_t>(12, broken(words(), std::size_t(std::max(8.0, width / letter()))).size())) : h;
  }
  void draw(Graphics& g) override {
    const auto only = g.clipped(box());
    const auto fixed = g.font(mono);
    const double size = theme().text_size, h = font(mono)->line_height(size), w = letter();
    const auto across = std::size_t(std::max(8.0, box().width / w));
    if (whole) {
      const std::string all = words();
      double y = box().y;
      for (const auto& [from, to] : broken(all, across)) g.draw_text(std::string_view(all).substr(from, to - from), {box().x, y}, size, color), y += h;
      return;
    }
    const auto rows = broken(does, across - 1);
    const std::string first = does.substr(0, rows.front().second);
    const bool cut = rows.size() > 1;
    g.draw_text(first, box().position(), size, color);
    const double end = box().x + font(mono)->width(first, size);
    if (cut) g.draw_text("\xe2\x80\xa6 Ctrl+E shows it whole", {std::min(end, box().right() - w * 24), box().y}, size, theme().accent);
    else g.draw_text(faint, {end + w * 2, box().y}, size, theme().faint);
  }
};

} // namespace

// ---- where things are, and what was settled ----

Settings Settings::read(const fs::path& file) {
  Settings s;
  const auto text = read_file(file);
  if (!text) return s;
  const auto all = Kept::from_text(*text);
  if (!all || !all->map()) return s.wrong = utf8(file) + " cannot be read; it is left as it is", s;
  const auto take = [&](const char* name, std::string& to) {
    if (const Kept* v = all->find(name); v && v->as_text()) to = *v->as_text();
  };
  take("name", s.name), take("prose_to", s.prose_to), take("hotkey", s.hotkey);
  s.asked_prose = all->find("prose_to") != nullptr;
  return s;
}
std::string Settings::write(const fs::path& file) const {
  if (!wrong.empty()) return wrong;
  Kept all(Kept::Map{});
  all["name"] = name, all["hotkey"] = hotkey;
  if (asked_prose) all["prose_to"] = prose_to;
  return write_whole(file, all.to_text()) ? "" : utf8(file) + " could not be written";
}

// ---- the window ----

Window Terminal::window() {
  const int w = ::GetSystemMetrics(SM_CXSCREEN), h = ::GetSystemMetrics(SM_CYSCREEN);
  return {.title = title, .width = std::max(640, w), .height = std::max(300, h * 2 / 5), .scaled = false};
}

Terminal::Terminal() {
  const Place& place = Place::here();
  theme.text_size = 16;
  theme.ground = Color::hex(0x101318);
  window_ways.frameless = window_ways.on_top = true;
  _settings = Settings::read(place.own() / "settings.json");
  _panel = std::make_unique<Panel>(place.data, L"WeaverOS", !place.told.empty());

  root.padding({14, 8}).spacing(6);
  auto& head = root.add<Layout>().horizontal().spacing(18).width(fill());
  // Whose the keys are now, in the terminal's own look: no program can draw up here.
  head.add<Text>([this] { return _front < 0 ? std::string("YOU") : std::string("PROGRAM"); }).font("machine:monospace bold").color([this] { return _front < 0 ? colors::white : theme.accent; }).name("voice");
  head.add<Text>([this] {
    return _stood.connected ? _stood.name + "  \xc2\xb7  connected" : _settings.name + "  \xc2\xb7  " + _stood.words;
  }).faint().font(mono).name("standing");
  head.add<Text>([this] {
    return _waiting == 0 ? std::string{} : std::format("{} {} for your answer, in the session's own dialog", _waiting, _waiting == 1 ? "waits" : "wait");
  }).color(theme.accent).font(mono).name("waiting");
  _head = &head;
  head.add<Text>([this] {
    std::string out;
    for (std::size_t i = 0; i < _tabs.size(); ++i)
      if (_tabs[i].shown) out += (out.empty() ? "" : "   ") + std::string(int(i) == _front ? "[" : " ") + _tabs[i].pane->name() + (_tabs[i].pane->ended() ? " (ended)" : "") + (int(i) == _front ? "]" : " ");
    if (!out.empty() && _front < 0) out += "  \xc2\xb7  Ctrl+Tab";
    return out;
  }).font(mono).name("tabs");
  auto& you = root.add<Layout>().width(fill()).height(fill()).spacing(6).shown_when([this] { return _front < 0; });
  _back = &you.add<Scrollback>();
  you.add<Text>([this] {
    std::string out;
    for (const std::string& o : _offers) out += (out.empty() ? "" : "   ") + o;
    return out;
  }).faint().font(mono).shown_when([this] { return !_offers.empty(); }).name("offers");
  auto& line = you.add<Layout>().horizontal().spacing(10).width(fill()).padding({0, 6});
  line.add<Text>(std::string("you >")).color(theme.accent).font(mono);
  _line = &line.add<LineEditor>(&_text);
  auto& row = you.add<PreviewRow>();
  row.name("row");
  _line->on_enter = [this] { enter(); };
  _line->on_change = [this] { _offers.clear(), _drafted.clear(); };
  _line->on_tab = [this] { _row.kind == Resolved::Kind::Near ? put_right() : complete(); };
  _line->on_ctrl_tab = [this](bool back) { to_next(back); };
  _line->on_older = [this](int by) { older(by); };
  _line->focus();

  if (const auto lines = read_file(place.own() / "history.txt")) {
    for (std::size_t at = 0; at < lines->size();) {
      const std::size_t end = std::min(lines->find('\n', at), lines->size());
      std::string l = lines->substr(at, end - at);
      for (std::size_t i = 0; (i = l.find("\\n", i)) != std::string::npos; ++i) l.replace(i, 2, "\n");
      if (!l.empty()) _history.push_back(std::move(l));
      at = end + 1;
    }
    while (_history.size() > most_history) _history.pop_front();
  }
  _in_history = _history.size();
  if (!_settings.wrong.empty()) say(Said::By::Trouble, "", _settings.wrong);
  if (Place::again) { // what was on the one before, at once; its name, its key and what it did meanwhile when it is gone
    _before = std::make_unique<Before>(Place::again);
    if (Carried from; Carried::read(&from)) take_over(from);
  } else take_hotkey();
  // A command's word as a name was meant as the command, by who had not seen that they were asked.
  _welcome = !good_name(_settings.name) || is_reserved(small(_settings.name)) || !_settings.asked_prose;
  if (wchar_t me[4096]; ::GetModuleFileNameW(nullptr, me, 4096) > 0) {
    std::error_code none;
    _own_stamp = fs::last_write_time(me, none);
  }
  if (!_before) begin_link();
  look_at_files();
}

void Terminal::take_hotkey() {
  if (const std::string wrong = Place::unseen ? "" : _panel->hotkey(_settings.hotkey); !wrong.empty())
    say(Said::By::Trouble, "", wrong + ". Write another one after \"hotkey\" in " + utf8(Place::here().own() / "settings.json") + ".");
}

void Terminal::begin_link() {
  _link.reset();
  _asked.clear(), _letters_ask = _approvals_ask = _follow_ask = 0;
  _reader = {}, _reader_ask = 0;
  if (_settings.name.empty() || _welcome) return void(_stood = {false, "", "no name yet", 0});
  _link = std::make_unique<Link>(Link::Setup{Place::here().home, _settings.name, 500, {}});
}

void Terminal::say(Said::By by, std::string who, std::string words) {
  _back->say({by, one_line(who), many_lines(words)});
}

// ---- each update ----

Resolved Terminal::resolved() {
  Around a;
  a.aliases = &_aliases;
  a.standing = _stood;
  a.prose_to = _settings.prose_to;
  if (!a.prose_to.empty() && small(a.prose_to) == small(_settings.name)) a.prose_wrong = "plain words go to you yourself, so nobody would answer", a.prose_right = "prose-to <an agent's name>";
  else if (_reader.known && !_reader.let_in) a.prose_wrong = "no " + a.prose_to + " is let in here, so nobody would read it", a.prose_right = "add " + a.prose_to;
  a.folder = Place::here().source;
  a.find = program_of;
  a.installed = [](const std::string& name) {
    const auto all = installed();
    return std::ranges::any_of(all, [&](const std::string& each) { return small(each) == small(name); });
  };
  if (_link) {
    a.shape = [this](const std::string& n, std::uint32_t v) { return _link->shape(n, v); };
    a.no_such_shape = [this](const std::string& n, std::uint32_t v) { return _link->no_such_shape(n, v); };
  }
  a.answer = [this](const std::string& label) {
    const auto at = _answers.find(label);
    return at == _answers.end() ? nullptr : &at->second;
  };
  return resolve(_text, a);
}

void Terminal::update(double dt) {
  if (_before && waits_for_the_one_before()) return;
  if (_updates < 3 && ++_updates == 3) _panel->show(); // its window is made by now, and has lost its frame
  if (_welcome && _updates == 3) _welcome = false, push<Welcome>();
  const bool covered = !card.empty();
  if (_next) return look_at_next(), void(_panel->to_hide()); // the other one is coming up over it: it stays until then
  if (!covered && _panel->to_hide()) window_ways.hide = true;
  _looked += dt, _by_itself += dt;
  if (_looked > 0.5) _looked = 0, look_at_files();
  look_at_arrivals();
  look_at_errands();
  ask_by_itself();
  follow_on();
  put_down_own();
  look_at_programs(dt);
  if (const std::string wrong = _panel->root_trouble(); !wrong.empty()) say(Said::By::Trouble, "", wrong);

  const bool ctrl = input.ctrl() && !input.alt();
  if (!covered && ctrl && input.pressed(Key::Tab)) return to_next(input.shift()), write_told(); // from You it is the line's to say
  if (_front >= 0) { // every other key is the program's
    Tab& tab = _tabs[std::size_t(_front)];
    if (ctrl && input.shift() && input.pressed(Key::W)) return close_tab(std::size_t(_front)), write_told();
    if (tab.pane->ended()) {
      if (input.pressed(Key::Enter) || input.pressed(Key::Escape)) close_tab(std::size_t(_front));
    } else if (!covered) tab.pane->hears(input);
    if (_front >= 0)
      if (const std::string words = tab.pane->copied(); !words.empty()) copy_words(words);
    return write_told();
  }
  // Keys that are not the line's.
  if (input.pressed(Key::Escape)) {
    if (!_offers.empty()) _offers.clear();
    else window_ways.hide = true;
  }
  if (input.pressed(Key::PageUp)) _back->page(-1);
  if (input.pressed(Key::PageDown)) _back->page(1);
  if (ctrl && (input.pressed(Key::Enter) || input.pressed(Key::PadEnter)) && !_text.empty() && !_row.prose)
    _line->set(as_prose(_text)); // and the row says so, before any Enter
  if (ctrl && input.pressed(Key::E)) _whole = !_whole;
  if (ctrl && input.pressed(Key::C) && !_back->chosen().empty()) _back->copy_chosen();
  Key which = Key::None;
  if (ctrl && input.any_pressed(&which) && which != Key::None) {
    const std::string name = std::string("Ctrl+") + (input.shift() ? "Shift+" : "") + name_of(which);
    if (const Aliases::Row* r = _aliases.for_key(name); r) _line->set(r->line), _drafted.clear(); // shown as any line is, and Enter does it
  }

  Resolved now = resolved();
  if (now.typed != _row.typed) _changed = false;
  else if (_row.acts() && !same(now, _row)) _changed = true;
  _row = std::move(now);

  PreviewRow& row = static_cast<PreviewRow&>(*root.find("row"));
  const Row said = row_of(_row);
  using Kind = Resolved::Kind;
  row.whole = _whole;
  row.does = one_line(said.does), row.faint = one_line(said.faint);
  row.color = _row.kind == Kind::Wrong ? theme.danger : _row.kind == Kind::Near ? theme.accent : theme.text;
  if (_row.kind == Kind::Near) row.does += ". Tab: " + one_line(_row.right), row.faint = "Ctrl+Enter: send it as plain words";
  else if (_row.kind == Kind::Wrong && !_row.right.empty()) row.faint = one_line(_row.right);
  if (_changed) row.does = "CHANGED, look again: " + row.does, row.color = theme.accent;
  if (!_row.through.empty() && _row.acts()) row.faint = "by '" + one_line(_row.through.front()) + "'" + (row.faint.empty() ? "" : "; " + row.faint);
  write_told();
}

void Terminal::enter() {
  // A key that was down as the window came up decides nothing that is on it.
  if (!_panel->enter_counts()) return;
  const Place& place = Place::here();
  // Only what the row showed is done. If it is something else by now, this Enter was for what it was.
  const Resolved now = resolved();
  if (_changed || !same(now, _row)) {
    _row = now, _changed = false;
    if (_row.acts()) say(Said::By::Terminal, "", "Nothing was sent: what the line comes to had changed. The row under it says what it is now.");
    return;
  }
  if (!_row.acts()) return;
  const Resolved r = _row;
  if (_history.empty() || _history.back() != r.typed) {
    _history.push_back(r.typed);
    if (_history.size() > most_history) _history.pop_front();
    std::string kept = r.typed;
    for (std::size_t i = 0; (i = kept.find('\n', i)) != std::string::npos; i += 2) kept.replace(i, 1, "\\n");
    std::error_code bad;
    fs::create_directories(place.own(), bad);
    std::ofstream(place.own() / "history.txt", std::ios::binary | std::ios::app) << kept << "\n";
  }
  _in_history = _history.size();
  _line->set(""), _offers.clear(), _whole = false;
  do_it(r);
}

void Terminal::do_it(const Resolved& r) {
  using Kind = Resolved::Kind;
  say(Said::By::Person, _settings.name, r.typed);
  if (r.kind == Kind::Program) return run(r);
  if (r.kind == Kind::Local) return do_here(r);
  const std::string label = "r" + std::to_string(++_next_label);
  say(Said::By::Terminal, label, row_of(r).does);
  keep_own("> " + r.typed + "\n" + label + ": " + row_of(r).does);
  const std::uint64_t ask = r.kind == Kind::Ask ? _link->ask(r.to, *r.message, r.seconds) : _link->send(r.to, *r.message);
  Asked& it = _asked[ask] = {label, r.command, Asked::Why::Person, {}, r.prose};
  // Whom a letter is for is woken for it, as the agents' own `tell` does.
  if (r.message->schema().name() == "living.mail.Post") {
    std::stringstream names(r.message->get("to")->as_text());
    for (std::string n; std::getline(names, n, ',');)
      if (good_name(trimmed(n)) && trimmed(n) != _settings.name) it.wake.push_back(trimmed(n));
  }
}

void Terminal::do_here(const Resolved& r) {
  const Place& place = Place::here();
  const std::string& word = r.command->word;
  if (word == "clear") return _back->clear();
  if (word == "quit") {
    if (const std::string names = still_running(); !names.empty())
      return say(Said::By::Trouble, "", "These still run in tabs, and would end with the terminal: " + names + ". `quit now` ends them.");
    return exit();
  }
  if (word == "quit now") return exit();
  if (word == "restart" || word == "restart now") {
    if (const std::string names = still_running(); word == "restart" && !names.empty())
      return say(Said::By::Trouble, "", "These still run in tabs, and would end with the terminal: " + names + ". `restart now` ends them.");
    std::vector<std::string> args{"restart", "--as", _settings.name};
    if (word == "restart now") args.push_back("--now");
    return then_kit("restart", std::move(args));
  }
  if (word == "help") {
    std::string out;
    if (const Command* c = r.given.empty() ? nullptr : command_named(r.given.front())) out = usage(*c) + "\n" + c->help;
    else {
      std::size_t widest = 0;
      for (const Command& each : commands()) widest = std::max(widest, usage(each).size());
      widest = std::min<std::size_t>(widest, 60);
      for (const Command& each : commands()) out += std::format("{:<{}}  {}\n", usage(each), widest, each.help);
      out += std::format("{:<{}}  {}\n", "send|ask @<role> <Shape> field=value ...", widest, "a message of your own; ask waits for its answer");
      out += "Words that are no command go to " + (_settings.prose_to.empty() ? std::string("nobody yet") : _settings.prose_to) +
             ". PageUp goes back up this list. Tab completes, Up brings back a line, Shift+Enter begins another, Ctrl+E shows the row whole, Escape puts this away. This is WeaverOS " WEAVEROS_VERSION ".";
    }
    return say(Said::By::Terminal, "", out);
  }
  if (word == "prose-to") {
    if (!good_name(r.given.front()) || is_reserved(small(r.given.front()))) return say(Said::By::Trouble, "", "'" + r.given.front() + "' cannot be a name here");
    _settings.prose_to = r.given.front(), _settings.asked_prose = true, _reader = {}, _by_itself = 9;
    const std::string wrong = _settings.write(place.own() / "settings.json");
    return wrong.empty() ? say(Said::By::Terminal, "", "Plain words go to " + _settings.prose_to + " now.") : say(Said::By::Trouble, "", wrong);
  }
  if (word == "call-me") {
    const std::string& name = r.given.front();
    if (!good_name(name) || is_reserved(small(name))) return say(Said::By::Trouble, "", "'" + name + "' cannot be a name here: letters, digits, - and _, and no command's word");
    return set_name(name);
  }
  if (word == "log stop") return _follow.reset(), say(Said::By::Terminal, "", "No log is followed now.");
  // The rest is done in another process of this program's (chore.hpp).
  std::vector<std::string> args{word == "share-log" ? "add" : word};
  if (word == "share-log") args.insert(args.end(), {_settings.name, "--person", "--reader", r.given.front()});
  else if (word == "update") args.insert(args.end(), {"--as", _settings.name, "--why", r.given.front()});
  else if (word == "pass") {
    args.push_back(r.given[0]);
    if (!r.given[1].empty()) args.push_back(r.given[1]);
  } else if (word == "stop") args.insert(args.end(), {"--as", _settings.name});
  else if (word == "add") {
    args.push_back(r.given.front());
    if (r.given.front() == _settings.name) args.push_back("--person");
  }
  then_kit(word, args);
}

void Terminal::then_kit(const std::string& what, std::vector<std::string> args) {
  _todo.push_back({what, std::move(args)});
}

void Terminal::set_name(const std::string& name) {
  const std::string was = std::exchange(_settings.name, name);
  if (const std::string wrong = _settings.write(Place::here().own() / "settings.json"); !wrong.empty()) say(Said::By::Trouble, "", wrong);
  std::vector<std::string> args{"add", name, "--person"};
  if (!was.empty() && was != name) args.insert(args.end(), {"--was", was});
  then_kit("name", std::move(args));
  begin_link();
}

void Terminal::welcomed(const std::string& name, const std::string& prose_to) {
  const bool up = session_is_up();
  const auto in = agents();
  _settings.prose_to = prose_to, _settings.asked_prose = true;
  set_name(name);
  if (!prose_to.empty() && std::ranges::find(in, prose_to) == in.end()) then_kit("add", {"add", prose_to});
  if (!up) then_kit("start", {"start"});
  say(Said::By::Terminal, "", "You are " + name + ". " + (prose_to.empty() ? "Plain words go to nobody yet: `prose-to <name>` says to whom." : "Plain words go to " + prose_to + ".") + " `help` lists the commands.");
  card.clear();
}

std::vector<std::string> Terminal::agents() const {
  std::vector<std::string> out;
  const auto text = read_file(Place::here().home / "guests.json");
  const auto all = text ? Kept::from_text(*text) : std::nullopt;
  const Kept* rows = all ? all->find("guests") : nullptr;
  if (rows && rows->list())
    for (const Kept& row : *rows->list()) {
      const Kept *n = row.find("name"), *p = row.find("person");
      if (n && n->as_text() && !(p && p->as_bool().value_or(false))) out.push_back(*n->as_text());
    }
  return out;
}

void Terminal::run_kit(const std::string& what, const std::vector<std::string>& args) {
  const Place& place = Place::here();
  // A clone is built by what is in it, which takes Python and a compiler. All else is this program's own.
  std::error_code none;
  const bool builds = what == "update" && fs::exists(place.source / "CMakeLists.txt", none) && !python().empty();
  if (what == "wake" || builds) {
    std::vector<std::string> line{"-B", utf8(place.source / path_of(builds ? "weaveros.py" : args[0]))};
    if (builds) line.insert(line.end(), {"--home", utf8(place.home)});
    line.insert(line.end(), args.begin() + (builds ? 0 : 1), args.end());
    return begin_errand(what, python(), line);
  }
  std::vector<std::string> line{"--chore"};
  line.insert(line.end(), args.begin(), args.end());
  line.insert(line.end(), {"--home", utf8(place.home)});
  wchar_t me[4096] = {};
  ::GetModuleFileNameW(nullptr, me, 4096);
  begin_errand(what, me, line);
}

void Terminal::begin_errand(const std::string& what, const fs::path& program, const std::vector<std::string>& args) {
  std::wstring line = L"\"" + program.wstring() + L"\"";
  for (const std::string& each : args) {
    const std::wstring a = path_of(each).wstring();
    line += L" \""; // as Windows' own programs take a line apart
    std::size_t slashes = 0;
    for (const wchar_t c : a) {
      if (c == L'"') line.append(slashes + 1, L'\\');
      slashes = c == L'\\' ? slashes + 1 : 0;
      line += c;
    }
    line.append(slashes, L'\\');
    line += L'"';
  }
  _errands.push_back(std::make_unique<Errand>(what, line, Place::here().source));
}

// ---- programs ----

zen::Rectangle Terminal::area() const { return {8, 34, std::max(40.0, width() - 16), std::max(40.0, height() - 62)}; }

void Terminal::run(const Resolved& r) {
  const Place& place = Place::here();
  say(Said::By::Terminal, "", row_of(r).does);
  keep_own("> " + r.typed + "\n" + row_of(r).does);
  if (r.own_window) {
    wchar_t me[4096] = {};
    ::GetModuleFileNameW(nullptr, me, 4096);
    std::wstring line = L"\"" + std::wstring(me) + L"\" --silent --run " + path_of(r.given.front()).wstring();
    STARTUPINFOW how{sizeof how};
    PROCESS_INFORMATION made{};
    if (!::CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &how, &made))
      return say(Said::By::Trouble, "", std::format("the window could not be opened: Windows' error {}", ::GetLastError()));
    ::CloseHandle(made.hThread), ::CloseHandle(made.hProcess);
    window_ways.hide = !Place::unseen; // it comes up where the terminal was
    return;
  }
  Tab tab{std::make_unique<Pane>(r.given.front(), r.start, place.programs, [w = waker()] { w.wake(); })};
  tab.pane->place(area(), theme.text_size);
  _tabs.push_back(std::move(tab));
}

void Terminal::look_at_programs(double dt) {
  for (std::size_t i = 0; i < _tabs.size(); ++i) {
    Tab& tab = _tabs[i];
    tab.age += dt;
    tab.pane->place(area(), theme.text_size);
    tab.pane->update(dt);
    if (tab.shown) continue;
    // One that only says something and ends has it said here, as an answer. What takes longer, or takes
    // the whole screen, comes to the front.
    if (const auto code = tab.pane->ended(); code && !tab.pane->was_used()) {
      const std::string name = tab.pane->name(), words = tab.pane->said();
      if (!words.empty()) say(Said::By::Session, name, words.size() > 200'000 ? words.substr(words.size() - 200'000) : words);
      if (*code != 0) say(Said::By::Trouble, name, std::format("it ended with {}", std::int64_t(*code)));
      else if (words.empty()) say(Said::By::Terminal, name, "done; it said nothing");
      _tabs.erase(_tabs.begin() + std::ptrdiff_t(i));
      if (_front > int(i)) --_front;
      --i;
    } else if (tab.age > 0.7 || tab.pane->was_used()) tab.shown = true, to_front(int(i));
  }
}

void Terminal::to_front(int tab) {
  if (_front >= 0) _tabs[std::size_t(_front)].pane->focus(false);
  _front = tab;
  if (_front >= 0) _tabs[std::size_t(_front)].pane->focus(true);
  else _line->focus();
}

void Terminal::to_next(bool back) {
  std::vector<int> all{-1};
  for (std::size_t i = 0; i < _tabs.size(); ++i)
    if (_tabs[i].shown) all.push_back(int(i));
  const auto at = std::size_t(std::ranges::find(all, _front) - all.begin());
  to_front(all[(at + (back ? all.size() - 1 : 1)) % all.size()]);
}

void Terminal::close_tab(std::size_t tab) {
  const std::string name = _tabs[tab].pane->name();
  const auto code = _tabs[tab].pane->ended();
  if (int(tab) == _front) to_front(-1);
  _tabs.erase(_tabs.begin() + std::ptrdiff_t(tab));
  if (_front > int(tab)) --_front;
  say(Said::By::Terminal, name, code ? std::format("ended with {}", std::int64_t(*code)) : std::string("ended with its tab"));
}

std::string Terminal::still_running() const {
  std::string out;
  for (const Tab& t : _tabs)
    if (!t.pane->ended()) out += (out.empty() ? "" : ", ") + t.pane->name();
  return out;
}

void Terminal::draw(Graphics& g) {
  if (_front < 0 || _front >= int(_tabs.size())) return;
  const Pane& pane = *_tabs[std::size_t(_front)].pane;
  const zen::Rectangle box = area();
  g.draw_rectangle(box.grown(3), theme.accent.faded(0.6), 1);
  pane.draw(g, card.empty());
  const auto fixed = g.font(mono);
  const auto code = pane.ended();
  g.draw_text(code ? std::format("{} has ended with {}. Enter closes the tab.", pane.name(), std::int64_t(*code))
                   : std::format("{}   \xc2\xb7   Ctrl+Tab: the next, and You   \xc2\xb7   Ctrl+Shift+W ends it{}", one_line(pane.command()), pane.up() ? "   \xc2\xb7   looking back" : ""),
              {box.x, box.bottom() + 6}, 14, code ? theme.accent : theme.faint);
}

void Terminal::look_at_files() {
  // While `update` is at it, it is not whole yet; and then it is opened, or said there.
  if (!_newer_said && std::ranges::none_of(_errands, [](const auto& e) { return e->what() == "update"; }) && newer_is_built()) {
    _newer_said = true;
    say(Said::By::Terminal, "", "A newer terminal is built. `restart` opens it in this one's place.");
  }
  const fs::path own = Place::here().own();
  std::map<fs::path, fs::file_time_type> stamps;
  std::error_code none;
  const auto stamp = [&](const fs::path& f) {
    const auto t = fs::last_write_time(f, none);
    if (!none) stamps[f] = t;
  };
  stamp(own / "aliases.txt");
  for (const auto& each : fs::directory_iterator(own / "commands", none)) stamp(each.path());
  if (stamps == _stamps && !_stamps.empty()) return;
  if (stamps.empty() && _stamps.empty() && _aliases.rows().empty()) return;
  _stamps = std::move(stamps);
  _aliases = Aliases::read(own / "aliases.txt", own / "commands");
  for (const std::string& c : _aliases.complaints()) say(Said::By::Trouble, "aliases", c);
}

void Terminal::look_at_errands() {
  if (!_todo.empty() && std::ranges::none_of(_errands, [](const auto& e) { return e->what() != "wake"; })) {
    say(Said::By::Terminal, _todo.front().what, "began");
    run_kit(_todo.front().what, _todo.front().args);
    _todo.pop_front();
  }
  for (auto& e : _errands) {
    for (std::string& l : e->said())
      if (e->what() != "wake" || l.find("woke") != std::string::npos) say(Said::By::Session, e->what(), l); // that nobody was woken is no news
    if (const auto code = e->ended()) {
      if (*code != 0) say(Said::By::Trouble, e->what(), std::format("it ended with {}", *code));
      else if (e->what() != "wake") say(Said::By::Terminal, e->what(), "done");
      if (*code == 0 && e->what() == "restart") _again = true;
      if (*code == 0 && e->what() == "update" && newer_is_built()) {
        _newer_said = true;
        if (const std::string names = still_running(); names.empty()) _again = true;
        else say(Said::By::Terminal, "", "A newer terminal is built too, and opens when nothing runs in tabs any more: " + names + ". `restart` then, or `restart now`, which ends them.");
      }
      e.reset();
    }
  }
  std::erase(_errands, nullptr);
  if (_again && !_next && _todo.empty() && std::ranges::none_of(_errands, [](const auto& e) { return e->what() != "wake"; })) begin_again();
}

// ---- a newer terminal in this one's place ----

bool Terminal::newer_is_built() const {
  wchar_t me[4096];
  if (::GetModuleFileNameW(nullptr, me, 4096) == 0) return false;
  std::error_code none;
  const auto stamp = fs::last_write_time(me, none);
  return !none && _own_stamp != fs::file_time_type{} && stamp != _own_stamp;
}

Carried Terminal::carried() {
  Carried c;
  c.said.assign(_back->all().begin(), _back->all().end());
  c.own.assign(_own_waiting.begin(), _own_waiting.end());
  c.line = _text, c.next_label = _next_label;
  if (_follow) c.follows = _follow->of, c.follows_from = _follow->next;
  _panel->where(&c.x, &c.y);
  return c;
}

void Terminal::take_over(const Carried& from) {
  _back->clear();
  for (const Said& each : from.said) _back->say(each);
  _own_waiting.assign(from.own.begin(), from.own.end());
  _next_label = int(from.next_label);
  _follow.reset();
  if (from.follows_from >= 0) _follow = {from.follows, from.follows_from};
  if (_text != from.line) _line->set(from.line);
  _at = {from.x, from.y};
}

void Terminal::begin_again() {
  _again = false;
  if (Place::unseen || !carried().write()) return say(Said::By::Trouble, "", "The newer terminal is not opened: what is here could not be handed to it. `quit`, and open it again.");
  _next = std::make_unique<Next>();
}

void Terminal::look_at_next() {
  switch (_next->look()) {
  case Next::Is::Opening: return;
  case Next::Is::Up:
    (void)carried().write(); // as it is now, to the last letter
    return exit();
  case Next::Is::Failed:
    say(Said::By::Trouble, "", "The newer terminal did not open: " + _next->why() + ". This one goes on.");
    _next.reset();
    Carried::forget();
  }
}

bool Terminal::waits_for_the_one_before() {
  if (_updates < 3) {
    if (++_updates == 3) _panel->show_at(_at.first, _at.second), _before->i_am_up();
    return true;
  }
  if (!_before->gone()) return true;
  _before.reset();
  if (Carried from; Carried::read(&from)) take_over(from);
  Carried::forget();
  take_hotkey();
  begin_link();
  return false;
}

void Terminal::look_at_arrivals() {
  if (!_link) return;
  const Standing now = _link->standing();
  if (now.connected != _stood.connected || now.session != _stood.session) {
    if (now.connected) say(Said::By::Terminal, "", "the session let you in as " + now.name + (now.session == 1 ? ". `help` lists what you can type here, and `apps` your applications" : ""));
    else if (_stood.connected) say(Said::By::Trouble, "", now.words);
    _by_itself = 9;
    _who_fell = now.connected && now.session > 1 ? 4 : 0, _fell_since = 0;
    if (!now.connected) _waiting = 0;
  }
  if (!now.connected && _todo.empty() && _errands.empty() && now.words == "no session is up here" && _stood.words != now.words) say(Said::By::Terminal, "", "No session is up here: `start` starts one.");
  _stood = now;
  std::size_t lost = 0;
  for (const Arrival& a : _link->take(&lost)) {
    const auto asked = _asked.find(a.ask);
    if (a.kind != Arrival::Kind::Word) {
      if (asked == _asked.end()) continue;
      const Asked it = asked->second;
      _asked.erase(asked);
      ended(a, it);
    } else if (a.value) {
      std::string words;
      for (const std::string& l : shown(*a.value)) words += l + "\n";
      say(Said::By::Other, a.as_role.empty() ? "#" + std::to_string(a.sender) : a.as_role, words);
    }
  }
  if (const auto shape = _awaited.empty() || !now.connected ? nullptr : _link->shape("living.AwaitApproval", 1)) { // known a moment after it is first asked for
    const Command* wait = command_named("approvals wait");
    for (const auto& [label, name] : std::exchange(_awaited, {})) {
      loom::Value v(shape);
      v.set("name", loom::Cell::text(name));
      _asked[_link->ask({"living.desk"}, v, wait->seconds)] = {label, wait, Asked::Why::Person, {}};
    }
  }
  if (lost > 0) say(Said::By::Trouble, "", std::format("{} messages came while this was away and there was no room for them", lost));
}

void Terminal::ended(const Arrival& a, const Asked& asked) {
  using Kind = Arrival::Kind;
  if (asked.why == Asked::Why::Letters) {
    _letters_ask = 0;
    const loom::Cell* all = a.value ? a.value->get("letters") : nullptr;
    if (a.kind != Kind::Answer || !all) return;
    for (const loom::Cell& c : all->as_list()) {
      const loom::Value& l = *c.as_message();
      if (l.get("from")->as_text() == _settings.name) continue; // one's own is on the screen already
      const std::string about = l.get("about")->as_text();
      say(Said::By::Other, l.get("from")->as_text(), (about.empty() ? "" : "[" + about + "] ") + l.get("text")->as_text());
      keep_own(l.get("from")->as_text() + " wrote: " + l.get("text")->as_text());
    }
    return;
  }
  if (asked.why == Asked::Why::Approvals) {
    _approvals_ask = 0;
    const loom::Cell* words = a.value ? a.value->get("value") : nullptr;
    if (a.kind != Kind::Answer || !words || !words->is(loom::Kind::Text)) return;
    // Its list has a row for each question: the one that is shown, and those that come after it.
    const std::string& s = words->as_text();
    _waiting = 0;
    for (const std::string_view one : {"; being asked\n", "; to be asked, after "})
      for (std::size_t at = 0; (at = s.find(one, at)) != std::string::npos; ++at) ++_waiting;
    return;
  }
  if (asked.why == Asked::Why::Fell) {
    const loom::Cell* notes = a.value ? a.value->get("notes") : nullptr;
    if (a.kind != Kind::Answer || !notes) return;
    _fell_since = a.value->get("next")->as_int();
    for (const loom::Cell& c : notes->as_list()) {
      const loom::Value& n = *c.as_message();
      const std::string piece = n.get("piece")->as_text(), words = n.get("words")->as_text();
      if (n.get("trouble")->as_bool() && !piece.empty() && words.find("the session down") != std::string::npos) say(Said::By::Trouble, "", piece + ": " + words);
    }
    return;
  }
  if (asked.why == Asked::Why::Reader) {
    _reader_ask = 0;
    const loom::Cell* all = a.value ? a.value->get("all") : nullptr;
    if (a.kind != Kind::Answer || !all) return;
    _reader = {.known = true};
    for (const loom::Cell& c : all->as_list()) {
      const loom::Value& v = *c.as_message();
      if (small(v.get("name")->as_text()) == small(_settings.prose_to)) _reader.let_in = true, _reader.here = v.get("here")->as_bool(), _reader.held = !v.get("held")->as_text().empty();
    }
    return;
  }
  if (asked.why == Asked::Why::Own) {
    const loom::Cell* ok = a.value ? a.value->get("ok") : nullptr;
    if (a.kind == Kind::Answer && ok && !ok->as_bool() && !std::exchange(_own_refused, true))
      say(Said::By::Trouble, "", "Your own log is not kept: the session does not know '" + _settings.name + "' as a person. `add " + _settings.name + "` says so.");
    return;
  }
  if (asked.why == Asked::Why::Follow) {
    _follow_ask = 0;
    if (!_follow || a.kind != Kind::Answer || !a.value->get("ok")->as_bool()) return;
    _follow->next = a.value->get("next")->as_int();
    if (a.value->get("entries")->as_list().empty()) return;
    std::string words;
    auto lines = asked.command->show(*a.value);
    for (std::size_t i = 1; i < lines.size(); ++i) words += lines[i] + "\n"; // which log it is was said as it began
    return say(Said::By::Session, _follow->of.empty() ? "log" : "own log", words);
  }
  std::string words;
  if (a.kind == Kind::Answer) {
    for (const std::string& l : asked.command && asked.command->show && a.value->schema().name() != "zen.Result" ? asked.command->show(*a.value) : shown(*a.value))
      words += l + "\n";
    _answers.insert_or_assign(asked.label, *a.value);
    _labels.push_back(asked.label);
    if (_labels.size() > most_answers) _answers.erase(_labels.front()), _labels.pop_front();
    say(Said::By::Session, asked.label, words);
    keep_own(asked.label + ": " + words.substr(0, 4000));
    if (a.value->schema().name() == "living.RootOpens" && asked.command && asked.command->word == "root")
      _panel->open_root(Place::here().beside, a.value->get("pipe")->as_text(), a.value->get("process")->as_int());
    if (asked.command && asked.command->word == "log follow" && a.value->get("ok")->as_bool()) _follow = {a.value->get("of")->as_text(), a.value->get("next")->as_int()};
    // What the mail said is who reads it now, and who when. Where an answer comes is said once.
    if (asked.prose && !std::exchange(_told_where, true)) say(Said::By::Terminal, "", "An answer comes up here by itself.");
    if (const loom::Cell* ok = a.value->get("ok"); !asked.wake.empty() && ok && ok->is(loom::Kind::Bool) && ok->as_bool() && a.value->schema().name() == "living.mail.Posted")
      if (python().empty()) {
        if (!std::exchange(_told_no_python, true)) say(Said::By::Terminal, "", "Nobody is woken from here: that is one of the agents' tools, which take Python, and there is none. The letter waits until they look.");
      } else for (const std::string& who : asked.wake)
        run_kit("wake", {"kit/wake/wake.py", "post", "--to", who, "--from", _settings.name, "a letter from " + _settings.name + ": `mail` has it"});
    return;
  }
  if (a.kind == Kind::Done) return say(Said::By::Terminal, asked.label, a.words);
  // What waits for the person is not refused: the session asks them now. What comes of that is said here too.
  if (const std::size_t to = a.words.find("' waits for the person's decision"); a.kind == Kind::Refused && a.words.starts_with("'") && to != std::string::npos) {
    _awaited.emplace_back(asked.label, a.words.substr(1, to - 1));
    keep_own(asked.label + ": " + a.words);
    return say(Said::By::Session, asked.label, a.words.substr(0, a.words.find("; `approvals wait")));
  }
  keep_own(asked.label + (a.kind == Kind::Refused ? ": refused: " : ": not known: ") + a.words);
  if (a.kind == Kind::Refused) return say(Said::By::Trouble, asked.label, "refused: " + a.words);
  say(Said::By::Trouble, asked.label, "NOT KNOWN whether it was done: " + a.words + ". See `status` or `log` before doing it again.");
}

void Terminal::ask_by_itself() {
  // Letters for the person come up by themselves, and so does that something waits for them.
  if (!_link || !_stood.connected || _by_itself < 3) return;
  const auto take = _link->shape("living.mail.Take", 1), look = _link->shape("living.LookApprovals", 1);
  if (!take || !look) return;
  _by_itself = 0;
  if (!_letters_ask) {
    loom::Value v(take);
    v.set("since", loom::Cell::integer(-1)).set("about", loom::Cell::text("")).set("tag", loom::Cell::integer(0));
    _asked[_letters_ask = _link->ask({"living.mail"}, v)] = {"", nullptr, Asked::Why::Letters, {}};
  }
  if (const auto who = _settings.prose_to.empty() || _reader_ask ? nullptr : _link->shape("living.Who", 1)) {
    loom::Value v(who);
    v.set("name", loom::Cell::text(_settings.prose_to));
    _asked[_reader_ask = _link->ask({"living.desk"}, v)] = {"", nullptr, Asked::Why::Reader, {}};
  }
  if (const auto notes = _who_fell > 0 ? _link->shape("living.ReadNotes", 1) : nullptr) {
    loom::Value v(notes);
    v.set("piece", loom::Cell::text("")).set("since", loom::Cell::integer(_fell_since));
    _asked[_link->ask({"living.desk"}, v)] = {"", nullptr, Asked::Why::Fell, {}};
    --_who_fell;
  }
  if (!_approvals_ask) _asked[_approvals_ask = _link->ask({"living.desk"}, loom::Value(look))] = {"", nullptr, Asked::Why::Approvals, {}};
}

void Terminal::keep_own(std::string words) {
  if (_own_refused) return;
  _own_waiting.push_back(std::move(words));
  if (_own_waiting.size() > 500) _own_waiting.pop_front();
  put_down_own();
}

void Terminal::put_down_own() {
  if (_own_waiting.empty() || !_link || !_stood.connected) return;
  const auto shape = _link->shape("living.log.Write", 1);
  if (!shape) return;
  for (const std::string& words : std::exchange(_own_waiting, {})) {
    loom::Value v(shape);
    v.set("of", loom::Cell::text(_settings.name)).set("words", loom::Cell::text(zen::detail::whole_text(words))).set("tag", loom::Cell::integer(0));
    _asked[_link->ask({"living.log"}, v)] = {"", nullptr, Asked::Why::Own, {}};
  }
}

void Terminal::follow_on() {
  _followed += 1.0 / 60;
  if (!_follow || !_link || !_stood.connected || _follow_ask || _followed < 1) return;
  const auto shape = _link->shape("living.log.Look", 1);
  if (!shape) return;
  _followed = 0;
  loom::Value v(shape);
  v.set("of", loom::Cell::text(_follow->of)).set("words", loom::Cell::text("")).set("since", loom::Cell::integer(_follow->next));
  v.set("most", loom::Cell::integer(200)).set("tag", loom::Cell::integer(0));
  _asked[_follow_ask = _link->ask({"living.log"}, v)] = {"", command_named("log"), Asked::Why::Follow, {}};
}

// ---- the line's helpers ----

void Terminal::put_right() {
  if (!_row.right.empty()) _line->set(_row.right);
}

void Terminal::complete() {
  There t;
  const auto there = installed();
  std::set<std::string> names(there.begin(), there.end()), roles{"living.desk", "living.mail", "living.store", "living.lock", "living.log"};
  for (auto label = _labels.rbegin(); label != _labels.rend(); ++label) { // what the last `status` said
    const loom::Value& v = _answers.at(*label);
    if (v.schema().name() != "living.Status") continue;
    for (const loom::Cell& p : v.get("pieces")->as_list()) names.insert(p.as_message()->get("name")->as_text());
    for (const loom::Cell& g : v.get("guests")->as_list()) names.insert(g.as_text());
    for (const loom::Cell& w : v.get("weaves")->as_list()) {
      const std::string& s = w.as_text();
      names.insert(s.substr(0, s.find(" at ")));
      if (const std::size_t at = s.find(" at "); at != std::string::npos) roles.insert(s.substr(at + 4, s.find(',', at) - at - 4));
    }
    break;
  }
  t.names.assign(names.begin(), names.end()), t.roles.assign(roles.begin(), roles.end());
  if (_link) {
    for (const auto& [name, versions] : _link->heard()) t.shapes.push_back(name);
    t.shape = [this](const std::string& n, std::uint32_t v) { return _link->shape(n, v); };
  }
  t.files = [](const std::string& begun) {
    std::vector<std::string> out;
    const fs::path whole = Place::here().source / path_of(begun), folder = begun.ends_with('/') || begun.ends_with('\\') ? whole : whole.parent_path();
    const std::string kept = begun.substr(0, begun.find_last_of("/\\") == std::string::npos ? 0 : begun.find_last_of("/\\") + 1);
    std::error_code none;
    for (const auto& each : fs::directory_iterator(folder, none)) {
      out.push_back(kept + utf8(each.path().filename()) + (each.is_directory(none) ? "\\" : ""));
      if (out.size() == 500) break;
    }
    return out;
  };
  const std::vector<std::string> all = completions(_text, _aliases, t);
  _offers.clear();
  if (all.empty()) return;
  // As far as they agree is put in; what they are is shown.
  std::string agreed = all.front();
  for (const std::string& a : all)
    agreed.resize(std::size_t(std::ranges::mismatch(agreed, a, [](char x, char y) { return small(std::string(1, x)) == small(std::string(1, y)); }).in1 - agreed.begin()));
  const auto words = words_of(_text);
  const bool fresh = _text.empty() || _text.back() == ' ';
  if (!fresh && agreed.size() > words.back().text.size()) {
    const bool quoted = agreed.find(' ') != std::string::npos;
    _line->set(_text.substr(0, words.back().begin) + (quoted ? "\"" + agreed + "\"" : agreed) +
               (all.size() == 1 && !agreed.ends_with('=') && !agreed.ends_with('\\') ? " " : ""));
  }
  if (all.size() > 1) _offers.assign(all.begin(), all.begin() + std::ptrdiff_t(std::min<std::size_t>(all.size(), 12)));
}

void Terminal::older(int by) {
  if (_history.empty() || (by > 0 && _in_history >= _history.size())) return;
  if (_in_history == _history.size()) _drafted = _text;
  const auto to = std::clamp<std::ptrdiff_t>(std::ptrdiff_t(_in_history) + by, 0, std::ptrdiff_t(_history.size()));
  _in_history = std::size_t(to);
  const std::string draft = _drafted;
  _line->set(_in_history == _history.size() ? draft : _history[_in_history]);
  _drafted = draft;
}

/// For a check: the row, the head and all that was said, each time any of it is another.
void Terminal::write_told() {
  const fs::path& file = Place::here().told;
  if (file.empty()) return;
  Kept all(Kept::Map{});
  all["process"] = std::int64_t(::GetCurrentProcessId());
  all["row"] = root.find("row")->words();
  all["line"] = _text;
  all["standing"] = root.find("standing")->words();
  all["waiting"] = std::int64_t(_waiting);
  all["said"] = _back->words();
  all["card"] = card;
  all["front"] = _front < 0 ? "" : _tabs[std::size_t(_front)].pane->name();
  all["screen"] = _front < 0 ? "" : _tabs[std::size_t(_front)].pane->screen().words();
  all["tabs"] = root.find("tabs")->words();
  std::string now = all.to_text();
  if (now == _told) return;
  if (write_whole(file, now)) _told = std::move(now);
}

} // namespace terminal

using terminal::Terminal;
ZEN_GAME(Terminal)
