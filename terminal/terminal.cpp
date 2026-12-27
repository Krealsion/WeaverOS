#include "terminal.hpp"
#include "bar_view.hpp"
#include "chore.hpp"
#include "head_word.hpp"
#include "layers.hpp"
#include "line_words.hpp"
#include "outside.hpp"
#include "shelf.hpp"
#include "themes.hpp"
#include "welcome.hpp"
#include "program_window.hpp"

#include <home.hpp>
#include <places.hpp>
#include <small.hpp>

#include <algorithm>
#include <cstdlib>
#include <format>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>

namespace terminal {

using namespace zen;
namespace fs = std::filesystem;
using zen::detail::path_of;
using zen::detail::utf8;

namespace {

constexpr const char* title = "WeaverOS";
constexpr double letters = 16; ///< how large, where nothing is larger than usual and the person said nothing else
/// For so long after a line was put there, no Enter is for it: it was on its way before anybody could have read it.
constexpr auto goes_after = std::chrono::seconds(4); ///< a shell in which all went well, unless somebody does something there
constexpr auto unread = std::chrono::milliseconds(400);
/// So lately somebody has to have done something in the desk for a line of its to be what they picked.
constexpr auto just_picked = std::chrono::seconds(5);
constexpr std::size_t most_under = 20;
constexpr std::size_t most_answers = 200, most_history = 1000; ///< of lines that are not kept for the next time

std::optional<std::string> read_file(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  if (!in) return std::nullopt;
  return std::string(std::istreambuf_iterator<char>(in), {});
}
std::string one_line(const std::string& s) { return harmless(s); }
/// What nobody typed: it is done without a word, and says what went wrong when something did.
bool by_itself(const std::string& what) { return what == "name" || what == "starting"; }
/// A line as history.txt has it, however many rows it was typed in.
std::string as_row(std::string line) {
  for (std::size_t i = 0; (i = line.find('\n', i)) != std::string::npos; i += 2) line.replace(i, 1, "\\n");
  return line;
}
/// "20261224-143005", for the name of a file that is put aside.
std::string stamp_now() {
  std::string at = living::local_time();
  std::erase_if(at, [](char c) { return c == '-' || c == ':'; });
  std::ranges::replace(at, ' ', '-');
  return at;
}
/// The applications that are installed in this home, by their names.
std::vector<std::string> installed() {
  std::vector<std::string> out;
  std::error_code none;
  for (const auto& each : fs::directory_iterator(Place::here().home / "apps", none))
    if (std::error_code bad; fs::exists(each.path() / "app.json", bad) && !utf8(each.path().filename()).starts_with(".")) out.push_back(utf8(each.path().filename()));
  return out;
}
/// Those that can be had, by the list that comes with WeaverOS and the one that a person added to.
std::vector<std::string> offers() {
  std::vector<std::string> out;
  for (const living::places::Place& each : places_known()) out.push_back(each.name);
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
  std::string whole_key; ///< that shows it whole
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
    const double lines = whole ? double(std::min<std::size_t>(12, broken(words(), std::size_t(std::max(8.0, width / letter()))).size())) : 1;
    return h * std::max(lines, narrow(width) ? 2.0 : 1.0);
  }
  /// There is no room for both halves in one line, and what is taken back by what stands in the second: then each has one, whatever is
  /// typed, so that nothing moves with a letter.
  bool narrow(double width) const { return width < letter() * 130; }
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
    const bool cut = broken(does, across - 1).size() > 1;
    const std::string first = does.substr(0, broken(does, cut ? std::max<std::size_t>(8, across - std::min<std::size_t>(across, 25)) : across - 1).front().second); // with room for what is said behind it
    g.draw_text(first, box().position(), size, color);
    const double end = box().x + font(mono)->width(first, size);
    if (cut) g.draw_text("\xe2\x80\xa6 " + whole_key + " shows it whole", {end, box().y}, size, theme().accent);
    if (narrow(box().width)) {
      const bool more = broken(faint, across - 1).size() > 1;
      const std::string rest = faint.substr(0, more ? broken(faint, across - 2).front().second : faint.size());
      g.draw_text(rest + (more ? "\xe2\x80\xa6" : ""), {box().x, box().y + h}, size, theme().faint);
    } else if (!cut) g.draw_text(faint, {end + w * 2, box().y}, size, theme().faint);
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
  take("name", s.name), take("prose_to", s.prose_to), take("hotkey", s.hotkey), take("desk", s.desk), take("desk_known", s.desk_known);
  s.asked_prose = all->find("prose_to") != nullptr;
  return s;
}
std::string Settings::write(const fs::path& file) const {
  if (!wrong.empty()) return wrong;
  // What else stands there is the person's, or a later terminal's, and stays.
  const auto text = read_file(file);
  Kept all = text ? Kept::from_text(*text).value_or(Kept(Kept::Map{})) : Kept(Kept::Map{});
  if (!all.map()) all = Kept(Kept::Map{});
  all["name"] = name;
  if (hotkey.empty()) std::erase_if(*all.map(), [](const auto& each) { return each.first == "hotkey"; });
  if (!desk.empty()) all["desk"] = desk;
  if (!desk_known.empty()) all["desk_known"] = desk_known;
  if (asked_prose) all["prose_to"] = prose_to;
  return write_whole(file, all.to_text()) ? "" : utf8(file) + " could not be written";
}

// ---- the window ----

Window Terminal::window() {
  int w = 0, h = 0;
  first_size(&w, &h);
  return {.title = title, .width = std::max(640, w), .height = std::max(300, h), .scaled = false};
}

Terminal::Terminal() {
  const Place& place = Place::here();
  theme.text_size = letters;
  window_ways.frameless = window_ways.on_top = Panel::lies_over();
  _settings = Settings::read(place.own() / "settings.json");
  _panel = std::make_unique<Panel>(place.data, title, !place.told.empty());
  _panel->on_news([w = waker()] { w.wake(); }), _away.says = [p = _panel.get()](const std::string& words, bool anew) { p->calls(words, anew); };
  Beside::on_news([w = waker()] { w.wake(); }), Beside::tried = !place.told.empty() && !as_on_linux; // there a check has a desktop on which windows do have the keyboard
  const std::string not_made = make_options();
  std::error_code no_stamp;
  _options_stamp = _options_next = fs::last_write_time(place.options(), no_stamp);
  if (no_stamp) _options_stamp = _options_next = {};
  _options = read_options();

  go_by_options();
  auto& head = root.add<Dressed>().horizontal().spacing(head_between).width(fill());
  const auto edge = [this](Dressed& it, int which) {
    it.wears = [this, which] { return look_of(which); }, it.grounded = true;
    it.pressable = [this] { return _edit.has_value(); };
    it.on_click([this, which] { _edit ? choose_edge(which) : void(); });
  };
  edge(head, Arrangement::top_row);
  // Whose the keys are now, in the terminal's own look: no program can draw up here.
  head.add<Text>([this] {
    if (_edit && !window_with_keys()) return std::string("MAKING EDITS");
    if (const int at = at_place(); at != arrangement().you()) return "YOU, in " + (at == over_all ? over_name() : widget_named(holds(at).what(at))->name);
    return _front < 0 ? std::string("YOU") : std::string("PROGRAM");
  }).font("machine:monospace bold").color([this] { return _edit && !window_with_keys() ? amber(theme) : _front < 0 || at_place() != arrangement().you() ? theme.text : theme.accent; }).name("voice");
  head.add<Text>([this] { return _standing_fits ? standing() : std::string{}; }).faint().font(mono).name("standing");
  head.add<HeadWord>([this] { return newer_word(); }, [this] { update_word("update", ""); }).faint().font(mono).name("newer");
  head.add<Text>([this] {
    return _waiting == 0 ? std::string{} : std::format("{} {} for your answer, in the session's own dialog", _waiting, _waiting == 1 ? "waits" : "wait");
  }).color([this] { return theme.accent; }).font(mono).name("waiting");
  _head = &head;
  head.add<Text>([this] {
    std::string out;
    for (std::size_t i = 0; i < _tabs.size(); ++i)
      if (_tabs[i].shown) out += (out.empty() ? "" : "   ") + std::string(int(i) == _front ? "[" : " ") + _tabs[i].pane->name() + (_tabs[i].pane->ended() ? " (ended)" : "") + (int(i) == _front ? "]" : " ");
    if (!out.empty() && _front < 0) out += "  \xc2\xb7  " + _keys.of("next-tab");
    return out;
  }).font(mono).name("tabs");
  head.add<Text>([this] { return _under_way; }).color([this] { return theme.accent; }).font(mono).name("under way");
  head.add<Text>([this] { return _notice; }).color([this] { return amber(theme); }).font(mono).name("notice");
  head.add<Space>().width(fill());
  head.add<AlertButton>(alert_shows()).name("alert");
  _bar = &head.add<Layout>().horizontal().spacing(14).shown_when([this] { return _bar && _bar->count() > 0; });
  auto& over_another = root.add<Layout>().stacked().size(fill(), fill());
  _places = &over_another.add<Places>();
  _places->boxes = [this](const Rectangle& room) { return lay_places(room); };
  _grasp = &over_another.add<Grasp>();
  _grasp->boxes = [this](const Rectangle& room) { return lay_hands(room); };
  auto& over_hands = over_another.add<Places>(); // over what takes hold of a place
  _palette = &over_hands.add<Palette>();
  over_hands.boxes = [this](const Rectangle&) { return std::vector<std::pair<Component*, Rectangle>>{{_palette, !_edit || _palette_is.empty() ? Rectangle{-5000, -5000, 10, 10} : palette_box()}}; };
  _edit_bar = &root.add<Layout>().width(fill()).shown_when([this] { return _edit.has_value(); });
  _tour_bar = &root.add<Layout>().width(fill()).shown_when([this] { return _tour_bar->count() > 0; });
  auto& foot = root.add<Dressed>().horizontal().width(fill()).shown_when([this] { return _desk_bar->count() > 0; });
  edge(foot, Arrangement::foot_bar), _desk_bar = &foot;
  auto& you = _places->add<Dressed>().width(fill()).height(fill()).spacing(6).shown_when([this] { return _front < 0; });
  _you = &you;
  you.wears = [this] { return look_of(arrangement().you()); };
  _you_title = &_places->add<YouTitle>();
  _you_title->wears = you.wears;
  _back = &you.add<Scrollback>();
  _back->on_larger = [this](int by) { letters_for_now(_letters + by); };
  _back->hands = &_hands;
  you.add<Text>([this] {
    std::string out;
    for (const std::string& o : _offers) out += (out.empty() ? "" : "   ") + o;
    return out;
  }).faint().font(mono).shown_when([this] { return !_offers.empty(); }).name("offers");
  // Where one types is sunk in, with a rim that says whether the keys are there: it is found at a glance in any arrangement.
  auto& line = you.add<Layout>().horizontal().spacing(10).width(fill()).background([] { return look().field; }).border([this] { return _line->focused() && !_line->elsewhere ? theme.accent : look().rim; }, 1).rounded(4);
  (_where = &line)->padding({10 * _larger, 6 * _larger});
  // Who a line is from stands before it for as long as it is there: the desk says who, and that it does is said too.
  line.add<Text>([this] { return _stands.id.empty() ? std::string("you >") : "you, from " + (_stands.from.empty() ? "" : _stands.from + " by ") + "the desk >"; })
      .color([this] { return _stands.id.empty() ? theme.accent : amber(theme); })
      .font(mono)
      .name("whose");
  _line = &line.add<LineEditor>(&_text);
  auto& row = you.add<PreviewRow>();
  row.name("row");
  row.whole_key = _keys.of("whole-row");
  _line->on_enter = [this] { enter(); };
  _line->on_change = [this] {
    _offers.clear(), _drafted.clear(), _typed_since = true;
    // Ctrl+Z had it back over what was clicked: then it is not to come back once more.
    if (!_under.empty() && _under.back().second.id.empty() && !_text.empty() && _text == _under.back().first) _under.pop_back(), _stands = {}, chain_let_go();
    if (_text.empty()) _put = {}, _stands.put.clear();
    if (!_drafted_is.id.empty()) tell_desk(std::exchange(_drafted_is, {}).id, "thrown"); // another line was taken in its place, and is written on
    // Nothing of it is left: it was put away, or written over.
    if (!_stands.id.empty() && (_text.empty() || (_text.front() != _stands.put.front() && _text.back() != _stands.put.back()))) let_go("thrown");
  };
  _line->on_tab = [this] {
    if (!_stands.id.empty() && !of_another_pc(_text).empty()) return; // nor is one looked at to complete it
    _row.kind == Resolved::Kind::Near ? put_right() : complete();
  };
  key_of_sign = key_with;
  set_up_hands();
  _line->not_mine = [this](const Stroke& s) { return _keys.wants(s); };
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
    const auto kept = std::size_t(_options.whole("typed_lines"));
    if (std::error_code none; kept == 0 && !Place::unseen) _history.clear(), fs::remove(place.own() / "history.txt", none);
    const bool many = _history.size() > kept * 2;
    while (_history.size() > kept) _history.pop_front();
    if (many && !Place::unseen) { // it grows by a row for each line, and is cut now and then
      std::string all;
      for (const std::string& l : _history) all += as_row(l) + "\n";
      (void)write_whole(place.own() / "history.txt", all);
    }
  }
  _in_history = _history.size();
  read_arrangements(true), read_answers();
  if (!_settings.wrong.empty()) say(Said::By::Trouble, "", _settings.wrong);
  if (!not_made.empty()) say(Said::By::Trouble, "config", not_made);
  for (const auto& each : _options.troubles()) say(Said::By::Trouble, "config", _options.sentence(each));
  if (Place::again) { // what was on the one before, at once; its name, its key and what it did meanwhile when it is gone
    _before = std::make_unique<Before>(Place::again);
    if (Carried from; Carried::read(&from)) take_over(from);
  } else take_hotkey();
  // A command's word as a name was meant as the command, by who had not seen that they were asked.
  _welcome = !good_name(_settings.name) || is_reserved(small(_settings.name)) || !_settings.asked_prose;
  std::error_code none;
  _own_stamp = fs::last_write_time(place.file, none);
  if (!_before) begin_link();
  look_at_files();
  // Whoever opens it wants what is in it, unless they set it otherwise. One that was ended by `stop` stays so until `start`.
  if (_options.yes("start_session") && !_welcome && !_before && !Place::unseen && fs::exists(place.home / "guests.json", none) && !fs::exists(place.home / "keeper.stop", none) && !session_is_up()) then_kit("starting", {"start"});
}

void Terminal::take_hotkey() {
  _hotkey = _options.words("hotkey");
  if (const std::string wrong = Place::unseen ? "" : _panel->hotkey(_hotkey); !wrong.empty())
    say(Said::By::Trouble, "", wrong + ". `config open`: write another one after `hotkey =`.");
}

// ---- the person's config.txt ----

std::string Terminal::make_options() {
  const Place& place = Place::here();
  std::error_code none;
  if (Place::unseen || fs::exists(place.options(), none)) return {};
  std::map<std::string, std::string> set;
  if (!_settings.hotkey.empty() && _settings.hotkey != "Ctrl+Alt+backtick") set["hotkey"] = _settings.hotkey;
  if (!write_text(place.options(), living::Options::made(set)))
    return utf8(place.options()) + " could not be made, in which you set things. All is as it is by itself, and goes on.";
  if (_settings.hotkey.empty() || !_settings.wrong.empty()) return {};
  // It stands in one place from now on. The file as it was is kept, for who goes back to a terminal from before.
  const fs::path own = place.own() / "settings.json";
  fs::copy_file(own, place.own() / "settings.before-config.json", fs::copy_options::skip_existing, none);
  if (none) return {};
  _settings.hotkey.clear();
  return _settings.write(own);
}

living::Options Terminal::read_options() const {
  living::Options out = living::Options::read(Place::here().options(), Place::set);
  // The keeper gives the session these words, and a switch goes before the file.
  if (const auto args = read_file(Place::here().home / "session.args"))
    for (std::stringstream all(*args); !all.eof();) {
      std::string row;
      std::getline(all, row);
      if (trimmed(row) == "--sound") out.settle("sound", true, "session.args");
    }
  return out;
}

void Terminal::go_by_options() {
  _letters = int(_options.whole("letters")), _letters_since.reset();
  letters_larger = _letters / letters;
  if (_colors_set != _options.words("colors")) _colors_set = _options.words("colors"), _tried = worn_by_hand(); // what the file says anew goes before what was tried
  wear_theme();
  if (_options.yes("full_screen") != _full_set || _options.words("screen") != _screen_set) { // what the file says anew goes before what a key did
    _full_set = _options.yes("full_screen"), _screen_set = _options.words("screen"), _on_screen.clear();
    if (!_places) _full = _full_set; // there is no window yet
    else if (to_be_full() != _full_set) toggle_full();
  }
  _panel->opens(opening());
  window_ways.on_top = opening().above;
  if (!_hotkey.empty() && _hotkey != _options.words("hotkey")) take_hotkey();
}

Opening Terminal::opening() const {
  return {_options.words("opens"), int(_options.whole("height")), int(_options.whole("width")), _on_screen.empty() ? _options.words("screen") : _on_screen, Panel::lies_over() && !to_be_full() && _options.yes("stays_above"), to_be_full()};
}
/// A strip lies over whatever comes up elsewhere, an editor say. The desk lies under it.
bool Terminal::would_cover() const { return !Place::unseen && opening().above; }

void Terminal::to_next_screen() {
  const auto all = _panel->screens();
  if (all.size() < 2) return say(Said::By::Terminal, "", "There is one screen, and this is on it.");
  std::int64_t x = 0, y = 0;
  _panel->where(&x, &y);
  const auto here = std::ranges::find_if(all, [&](const Rectangle& r) { return r.contains({double(x), double(y)}); });
  _on_screen = std::to_string((here == all.end() ? 0 : std::size_t(here - all.begin()) + 1) % all.size() + 1);
  _panel->opens(opening());
}

void Terminal::lay_out(double larger) {
  _larger = larger, theme.text_size = letters * larger;
  root.padding({14 * larger, 8 * larger}).spacing(6 * larger);
  if (_where) _where->padding({10 * larger, 6 * larger});
}

void Terminal::letters_for_now(int size) {
  const living::Option& o = living::list::options[living::Named<'n'>("letters").at];
  _letters = size ? std::clamp(size, int(o.least), int(o.most)) : int(_options.whole("letters"));
  letters_larger = _letters / letters;
  lay_out(drawn_larger());
  _letters_since = std::chrono::steady_clock::now();
}

void Terminal::look_at_options() {
  std::error_code none;
  const auto stamp = fs::last_write_time(Place::here().options(), none);
  const auto now = none ? fs::file_time_type{} : stamp;
  if (now == _options_stamp) return;
  if (now != _options_next) return void((_options_next = now, _stirred = std::chrono::steady_clock::now())); // an editor may still be at it: the next look tells, and is soon
  _options_stamp = now;
  living::Options read = read_options();
  const std::vector<std::string> other = read.since(_options);
  _options = std::move(read);
  for (const std::string& each : other) say(Said::By::Terminal, "config", each);
  for (const auto& each : _options.troubles()) say(Said::By::Trouble, "config", _options.sentence(each));
  for (const auto& each : _options.hints()) say(Said::By::Terminal, "config", _options.sentence(each));
  if (other.empty() && _options.troubles().empty() && _options.hints().empty()) say(Said::By::Terminal, "config", "saved, and nothing is other than it was");
  go_by_options();
}

// ---- how it looks ----

fs::path themes_folder() { return Place::here().data / "themes"; }

void Terminal::wear_theme(bool by_hand) {
  const Themes themes(themes_folder());
  if (!_tried.empty() && !themes.has(_tried)) say(Said::By::Terminal, "theme", "`" + _tried + "` is gone, and it is as your file says again."), _tried.clear();
  Themes::Read read = themes.read(theme_now());
  _theme_files = {themes.folder()};
  _theme_files.insert(_theme_files.end(), read.from.begin(), read.from.end());
  _theme_stamps = _theme_next = Themes::stamps_of(_theme_files);
  watch_theme();
  std::vector<std::string> said = read.troubles;
  for (const std::string& each : read.look.mended) said.push_back(theme_now() + ".theme: " + each);
  _look_plain = read.look, _own_looks.clear(), ++_themes_worn;
  wear(_edit ? told_apart(read.look) : read.look); // while they are arranged one can ask of anything what colour it is
  theme = look().zen;
  lay_out(drawn_larger());
  if (_panel) _panel->layers().colours(theme.ground, theme.text);
  for (const auto& [n, _] : _beside) dress_window(n);
  _pages_old = true;
  if (said == _theme_said) return;
  if (by_hand) return _theme_said = std::move(said), _theme_said_of = theme_now(), void(); // `theme` says it, for who asks
  for (const std::string& each : said) say(Said::By::Trouble, "theme", each + (each.ends_with('?') ? "" : "."));
  if (said.empty() && _theme_said_of == theme_now()) say(Said::By::Terminal, "theme", "Nothing is wrong in it any more.");
  _theme_said = std::move(said), _theme_said_of = theme_now();
}

void Terminal::watch_theme() {
  if (!_beat) return;
  const std::lock_guard lock(_beat->m);
  _beat->files = _theme_files.size() > 1 ? _theme_files : std::vector<fs::path>{}, _beat->stamps = _theme_stamps;
}

void Terminal::look_at_theme() {
  const std::string now = Themes::stamps_of(_theme_files);
  if (now == _theme_stamps) return;
  _stirred = std::chrono::steady_clock::now(); // so that the next look is soon, also where nobody touches the window
  if (now != _theme_next) return void(_theme_next = now); // an editor may still be at it: the next look tells
  if (const std::string is = read_options().words("colors"); is != _options.words("colors")) return _theme_stamps = now, _options_stamp = _options_next = {}, void(); // the one that the file names came, or went
  wear_theme();
}

void Terminal::wear_by_hand(const std::string& name) {
  _tried = small(name) == small(_options.words("colors")) ? "" : name;
  (void)write_whole(Place::here().own() / "worn.txt", _tried + "\n" + _options.words("colors") + "\n");
}
std::string Terminal::worn_by_hand() {
  const std::filesystem::path file = Place::here().own() / "worn.txt";
  std::string name, then;
  {
    std::ifstream in(file, std::ios::binary);
    std::getline(in, name), std::getline(in, then);
  }
  if (then == _options.words("colors")) return Themes(themes_folder()).has(name) ? name : "";
  std::error_code none;
  std::filesystem::remove(file, none); // or it would come back with what the file said before
  return "";
}

void Terminal::theme_word(const Resolved& r) {
  const Themes themes(themes_folder());
  const std::string& word = r.command->word;
  const std::string name = r.given.empty() ? "" : trimmed(r.given.front());
  const std::vector<ThemeThere> all = themes.all();
  const auto called = [&](const std::string& which) {
    const auto at = std::ranges::find(all, small(which), [](const ThemeThere& t) { return small(t.name); });
    return at == all.end() ? std::string{} : at->name;
  };
  if (word == "theme" && name.empty()) {
    std::size_t wide = 0;
    for (const ThemeThere& t : all) wide = std::max(wide, t.name.size());
    std::string out = "How the terminal looks. Each of these puts one on, and `theme new mine` begins one of your own from what you see now.";
    for (const ThemeThere& t : all) out += std::format("\n  `theme {}`{}  {}{}{}", t.name, std::string(wide - t.name.size(), ' '), t.title, t.own ? t.title.empty() ? "yours" : ", yours" : "", small(t.name) == small(theme_now()) ? _tried.empty() ? "  (now)" : "  (now, tried)" : "");
    if (!_tried.empty()) out += "\nYou chose it by hand, and it stays. Your file says `" + _options.words("colors") + "`: " + theme_back();
    say(Said::By::Terminal, "", out + "\nYours are files in " + utf8(themes.folder()) + ". What you save in one is seen at once.");
    for (const std::string& each : _theme_said) say(Said::By::Trouble, "", each + (each.ends_with('?') ? "" : "."));
    return;
  }
  if (word == "theme") {
    const std::string is = called(small(name).ends_with(".theme") ? name.substr(0, name.size() - 6) : name);
    if (is.empty()) {
      std::string list;
      for (const ThemeThere& t : all) list += (list.empty() ? "" : ", ") + t.name;
      return say(Said::By::Trouble, "", "There is no theme `" + harmless(name) + "`. There are " + list + ". `theme new " + (Themes::wrong_name(name).empty() ? name : "mine") + "` would begin one.");
    }
    wear_by_hand(is);
    wear_theme();
    return say(Said::By::Terminal, "", _tried.empty() ? "This is " + is + ", as your file has it." : "This is " + is + ", and it stays. " + theme_back());
  }
  const bool fresh = word == "theme new";
  if (const std::string wrong = Themes::wrong_name(name); fresh && !wrong.empty()) return say(Said::By::Trouble, "", wrong + ".");
  fs::path file = themes.file_of(name);
  if (fresh && !file.empty()) return say(Said::By::Trouble, "", "You have one that is called so: `theme open " + name + "` opens it.");
  if (!fresh && file.empty())
    return say(Said::By::Trouble, "", !came_with(small(name)).empty() ? "`" + small(name) + "` came with WeaverOS, and no file has it. `theme " + small(name) + "`, and then `theme new mine`, begins one of your own from it." : "You have no theme that is called `" + harmless(name) + "`. `theme` lists them, and `theme new " + (Themes::wrong_name(name).empty() ? name : "mine") + "` begins one.");
  if (fresh) {
    std::error_code none;
    fs::create_directories(themes.folder(), none);
    file = themes.folder() / path_of(name + ".theme");
    if (!write_text(file, themes.fresh(name, theme_now()))) return say(Said::By::Trouble, "", utf8(file) + " could not be made.");
  }
  if (const std::string is = utf8(file.stem()); small(is) != small(theme_now())) wear_by_hand(is);
  wear_theme();
  // A check looks at what is said, and has nobody to close an editor.
  if (const std::string wrong = Place::here().told.empty() && !Place::unseen ? open_text(file) : ""; !wrong.empty()) return say(Said::By::Trouble, "", wrong + ". The file is " + utf8(file));
  say(Said::By::Terminal, "", (fresh ? "Your theme is made, and open: " : "It is open: ") + utf8(file) + ". What you save is seen here at once, and a mistake is said with its row." + (_tried.empty() ? "" : " " + theme_back()));
}

void Terminal::alias(const Resolved& r) {
  const AliasDone done = only_looks_at_aliases(r) ? done_by(r, around(), {}, &write_whole) : put_or_drop_alias({r.given[0] == "put" ? AliasWish::What::Put : AliasWish::What::Drop, r.given[1], r.given[2]});
  say(done.ok ? Said::By::Terminal : Said::By::Trouble, "", done.words);
}

AliasDone Terminal::put_or_drop_alias(AliasWish wish) {
  const AliasPlan plan = planned(std::move(wish), around());
  if (!plan.can()) return {false, plan.wrong + "."};
  const AliasDone done = carry_out(plan, Place::here().own() / "aliases.txt", &write_whole);
  if (done.ok) _stamps.clear(), look_at_files(); // so that it is one for the very next line
  return done;
}

void Terminal::config(const Resolved& r) {
  const Place& place = Place::here();
  const std::string& word = r.command->word;
  std::error_code none;
  if (word == "config" && config_of(r.given.front())) return;
  if (word == "config") {
    const living::Options now = read_options();
    say(Said::By::Terminal, "", now.shown(r.given.front(), false));
    if (r.given.front().empty()) // last, where they are seen, and as what they are
      for (const auto& each : now.troubles()) say(Said::By::Trouble, "", now.sentence(each));
    return;
  }
  const bool there = fs::exists(place.options(), none);
  if (word == "config renew" && there) {
    fs::path old = place.data / ("config.before-" + stamp_now() + ".txt");
    const std::string anew = living::Options::read(place.options()).made_anew();
    fs::rename(place.options(), old, none);
    if (none || !write_text(place.options(), anew)) return say(Said::By::Trouble, "", utf8(place.options()) + " could not be made anew." + (none ? "" : " It is " + utf8(old) + " now."));
    return say(Said::By::Terminal, "", "Your file is made anew, with every option and all that you had set in it. The one before is " + utf8(old) + ".");
  }
  if (!there && !write_text(place.options(), living::Options::made())) return say(Said::By::Trouble, "", utf8(place.options()) + " could not be made.");
  if (word == "config renew") return say(Said::By::Terminal, "", "Your file is made: " + utf8(place.options()));
  // A check looks at what is said, and has nobody to close an editor.
  if (const std::string wrong = place.told.empty() && !Place::unseen ? open_text(place.options()) : ""; !wrong.empty())
    return say(Said::By::Trouble, "", wrong + ". The file is " + utf8(place.options()));
  say(Said::By::Terminal, "", "Your file is open: " + utf8(place.options()) + ". Take the # in front of a row away, write your value, and save. What it does is seen here at once, or it is said when.");
  window_ways.hide = would_cover(); // it would lie over the editor
}

/// `config garden`: how that is set, as `config` says it of the terminal itself. WeaverOS's own names come first.
bool Terminal::config_of(const std::string& what) {
  const std::string all = trimmed(what), name = all.substr(0, all.find(' '));
  if (name.empty() || name.contains('=') || trimmed(all.substr(name.size())).starts_with('=') || _options.knows(name) || _options.knows(all)) return false;
  if (!_link || !_stood.connected || _link->no_such_shape("living.LookSettings", 1)) return false;
  _config_of = all, ask_config();
  return true;
}
/// What the session is to be asked looks like is known a moment after it is first wanted.
void Terminal::ask_config() {
  if (_config_of.empty()) return;
  const auto shape = _link ? _link->shape("living.LookSettings", 1) : nullptr;
  if (!shape && _link && _stood.connected && !_link->no_such_shape("living.LookSettings", 1)) return;
  const std::string all = std::exchange(_config_of, {}), name = all.substr(0, all.find(' ')), rest = trimmed(all.substr(name.size()));
  if (!shape) return say(Said::By::Terminal, "", read_options().shown(all, false));
  loom::Value v(shape);
  const bool open = small(rest) == "open";
  v.set("name", loom::Cell::text(name)).set("what", loom::Cell::text(open ? "" : rest)).set("open", loom::Cell::boolean(open));
  _asked[_link->ask({"living.desk"}, v, 20)] = {all, nullptr, open ? Asked::Why::ConfigOpen : Asked::Why::Config, {}};
}

void Terminal::begin_link() {
  _link.reset();
  _asked.clear(), _letters_ask = _approvals_ask = _follow_ask = 0;
  _reader = {}, _reader_ask = 0;
  _status_ask = _people_ask = _mail_ask = 0, _status.reset(), _pages_old = true;
  _shown.wants.reset(), _box = {}; // another session has other letters, and so has another name
  if (_shown.open && _shown.is.what != ToShow::What::Newer) close_shown();
  _live.ask = _live.change = _live_all_ask = 0, _live_all.clear(), _live.seen.clear(), _live.wants.reset(), _live.since = 9;
  _post_ask = 0, _post_wrong.clear(), _post_again = {};
  _alerts_ask = 0, _alerts_old = true, _alerts_known = false, _alerts_all.clear(), _alerts_seen.clear(), _alerts_unsaid.clear(), settle_alerts();
  if (_settings.name.empty() || _welcome) return void(_stood = {false, "", "no name yet", 0});
  _link = std::make_shared<Link>(Link::Setup{Place::here().home, _settings.name, 500, [w = waker()] { w.wake(); }, [this](const Arrival& a) { _away.came(a); }});
  tell_away();
}

void Terminal::say(Said::By by, std::string who, std::string words) {
  _back->say({by, one_line(who), many_lines(words)});
}

// ---- each update ----

Around Terminal::around(const std::string& text) {
  Around a;
  a.aliases = &_aliases;
  a.standing = _stood;
  a.prose_to = _settings.prose_to;
  if (!a.prose_to.empty() && small(a.prose_to) == small(_settings.name)) a.prose_wrong = "plain words go to you yourself, so nobody would answer", a.prose_right = "prose-to <an agent's name>";
  else if (_reader.known && !_reader.let_in) a.prose_wrong = "no " + a.prose_to + " is let in here, so nobody would read it", a.prose_right = "add " + a.prose_to;
  a.folder = Place::here().source;
  a.find = program_of;
  a.program = [this](const std::string& name) { return _on_path.has(name); };
  a.desk = [this] { return the_desk().found; };
  a.desk_runs = desk_tab() >= 0, a.older = _newer_said;
  if (!a.desk_runs && trimmed(text) == "desk") a.desk_beware = the_desk().beware, a.desk_note = the_desk().note;
  a.key = [this](const std::string& key) {
    KeyForLine is = _keys.for_line(key);
    return Around::KeyIs{std::move(is.name), std::move(is.wrong), std::move(is.now)};
  };
  a.installed = [](const std::string& name) {
    const auto all = installed();
    return std::ranges::any_of(all, [&](const std::string& each) { return small(each) == small(name); });
  };
  a.is_a_text = [this](const std::string& name) { return is_a_text(name); }, a.table = !table_program().empty();
  a.offered = [](const std::string& name) { return std::ranges::any_of(offers(), [&](const std::string& each) { return small(each) == small(name); }); };
  if (_link) {
    a.shape = [this](const std::string& n, std::uint32_t v) { return _link->shape(n, v); };
    a.no_such_shape = [this](const std::string& n, std::uint32_t v) { return _link->no_such_shape(n, v); };
  }
  a.answer = [this](const std::string& label) {
    const auto at = _answers.find(label);
    return at == _answers.end() ? nullptr : &at->second;
  };
  if (!_stands.id.empty()) a.find = [](const std::string& command) { return of_another_pc(command).empty() ? program_of(command) : Found{{}, "it is on another PC, and is not looked for there", {}}; };
  return a;
}

Resolved Terminal::resolved(const std::string& text) {
  if (!_stands.id.empty()) // somebody else's words: what is looked for because of them is looked for on this PC alone
    if (const std::string there = of_another_pc(text); !there.empty()) {
      Resolved r;
      r.kind = Resolved::Kind::Wrong, r.typed = text, r.wrong = "it names a place on another PC, " + there + ", and only a look there tells that PC of you";
      r.right = "type it yourself, if you mean it";
      return r;
    }
  return resolve(text, around(text));
}

bool Terminal::a_menu_is_open() const {
  return _back->menu() || std::ranges::any_of(_in, [](const auto& each) { return each.second.view->menu_open(); });
}
/// For the next step, by who has them as this one ends.
KeysAre Terminal::what_keys_are() const {
  if (a_menu_is_open()) return KeysAre::AMenus;
  if (!card.empty()) return KeysAre::Written;
  if (_block || _edit || !_taking.empty()) return KeysAre::Meant;
  const int place = at_place();
  const auto in = _in.find(place);
  if (place == arrangement().you() || in == _in.end() || in->second.view->writing()) return KeysAre::Written;
  if (place == over_all && (_shown.open ? _shown.finds : _help->writes != HelpState::Writes::None)) return KeysAre::Written;
  return KeysAre::Meant;
}

void Terminal::update(double dt) {
  mouse_goes_on();
  windows_begin(dt);
  step(dt);
  look_at_windows(std::chrono::steady_clock::now());
  windows_end(dt);
  one_key_a_step(what_keys_are()), keys_go_on();
  // The last of the further windows has gone while the first is put away: it rests from now on (window.cpp, goes_on).
  if (_updates >= 3 && is_away() && !Beside::any_up()) window_ways.hide = true;
}
void Terminal::step(double dt) {
  // By the clock, and not by how many steps were taken: at rest there are few.
  const auto now_at = std::chrono::steady_clock::now();
  if (_stepped != std::chrono::steady_clock::time_point{}) dt = std::clamp(std::chrono::duration<double>(now_at - _stepped).count(), 0.0, 1.0);
  _stepped = now_at;
  look_at_rest(now_at);
  look_at_pulse(now_at);
  if (const double now = drawn_larger(); now != _larger) lay_out(now);
  if (_turns && (Vector2{width(), height()} != _turns->from || ++_turns->steps > 1)) turn_full(_turns->full); // that it has no other size may be so as well
  const auto writes = std::ranges::find_if(_in, [](const auto& each) { return each.second.view->writing(); });
  caret_is_at(writes != _in.end() ? writes->second.view->caret() : _front >= 0 ? _tabs[std::size_t(_front)].pane->caret() : _line->drawn_caret());
  _panel->look();
  if (_before && waits_for_the_one_before()) return;
  const bool away = Place::out_of_sight && !_welcome; // who has no name here yet is asked, also at the start of the day
  if (_updates < 3 && ++_updates == 3) away ? void(window_ways.hide = true) : void(_panel->show()); // its window is made by now, and has lost its frame
  if (_welcome && _updates == 3) _welcome = false, push<Welcome>();
  else if (_shelf && card.empty()) _shelf = false, push<Shelf>();
  const bool covered = !card.empty();
  if (_next) return look_at_next(), void(_panel->to_hide(false)); // the other one is coming up over it: it stays until then
  if (!covered && (_panel->to_hide() || std::exchange(_room, false))) window_ways.hide = true;
  if (_asked_at && !covered)
    if (const int at = std::exchange(_asked_at, 0); window_of(at)) go_to(at); // F1 was pressed in a window of its own, and one goes on there
  _looked += dt, _by_itself += dt;
  if (_looked > 0.5) _looked = 0, look_at_files(), whether_newer(), look_at_options(), look_at_theme(), look_at_keeper();
  look_at_arrivals();
  look_at_alerts();
  look_at_errands();
  look_at_newer();
  look_at_opened();
  ask_by_itself();
  follow_on();
  put_down_own();
  look_at_programs(dt);
  look_at_wants();
  if (!covered) look_at_door();
  look_at_room();
  look_at_places(dt);
  look_at_app_windows(dt);
  look_at_things();
  look_at_hands(dt);
  look_at_tour(dt);
  if (!_tour) draw_tour();
  draw_head(), draw_titles(), draw_bar();
  look_at_closing();
  if (const std::string wrong = _panel->root_trouble(); !wrong.empty()) say(Said::By::Trouble, "", wrong);

  const bool ctrl = input.ctrl() && !input.alt();
  // While a menu is open all keys are its own, and in the step in which it closes too: the one that closed it, or chose in it, is for
  // nothing else. Then they go back to who had them; while places are edited, or over a block, that is neither the line nor a place.
  const bool menu = a_menu_is_open();
  const bool keys_of_menu = menu || _menu_was;
  if (!menu && std::exchange(_menu_was, menu) && !covered && !_drag && !_edit && !_block && (_keys_were == arrangement().you() || _in.contains(_keys_were))) {
    const auto at = _in.find(_keys_were);
    if (at == _in.end() ? !_line->focused() && _front < 0 && std::ranges::none_of(_in, [](const auto& each) { return each.second.view->has_keys(); }) : at->second.view->nobody_has_keys()) go_to(_keys_were);
  }
  _menu_was = menu;
  // Where the keys are: at the line, in a program's tab, or in one of the places beside them.
  if (!menu && !covered && _front < 0 && !_drag && !_edit && !_block && !_line->focused() && std::ranges::none_of(_in, [](const auto& each) { return each.second.window == 0 && each.second.view->has_keys(); }) && !window_with_keys()) { // a click on what takes no keys
    int there = arrangement().you();
    for (const auto& [place, in] : _in)
      if (in.window == 0 && in.view->box().contains(input.mouse())) there = place;
    go_to(there);
  }
  const int place = at_place();
  const bool beside = place != arrangement().you();
  if (!menu) _keys_were = place;
  // What lies over the first window has the keys while that is there. A further one goes on without it.
  const bool gone = is_away();
  if (_drag && gone) let_go_of_it(true);
  std::vector<Stroke> strokes = _block && !gone ? _block->view->heard() : _edit && !gone ? _grasp->heard() : beside ? _in[place].view->heard() : _line->focused() ? _line->heard() : strokes_of(input);
  // Where a step took long, more than one key of the window's lies in the next: each does its work, one in a step and in their
  // order. Letters are none of these: whoever has the keys took them already.
  strokes.insert(strokes.begin(), _left.begin(), _left.end()), _left.clear();
  const auto of_window = [&](const Stroke& s) { return !s.again && _keys.wants(s); };
  if (const auto first = std::ranges::find_if(strokes, of_window); first != strokes.end()) {
    std::copy_if(first + 1, strokes.end(), std::back_inserter(_left), of_window);
    strokes.erase(std::remove_if(first + 1, strokes.end(), of_window), strokes.end());
    if (!_left.empty()) waker().wake();
  }
  _back->ctrl = ctrl;
  if (!strokes.empty()) _stirred = now_at;
  if (_letters_since && std::chrono::steady_clock::now() - *_letters_since > std::chrono::seconds(1)) {
    _letters_since.reset();
    if (_letters != _options.whole("letters")) say(Said::By::Terminal, "", std::format("The letters are {} large for now. `letters = {}` in your file keeps them so: `config open`.", _letters, _letters));
  }
  // By the list of actions. At the line a row of the person's aliases goes before one that is made for everybody.
  const auto wanted = [&](const char* id) {
    return _keys.pressed(id, strokes, _front >= 0 && !beside) && (_front >= 0 || beside || std::ranges::none_of(_keys.chords(id), [&](const Chord& c) { return _aliases.for_key(name_of(c)); }));
  };
  if (_block && !gone) { // it is over all else, and has the keys; a click beside it leaves it
    look_at_block();
    if (std::chrono::steady_clock::now() - _block->since > unread && input.pressed(Mouse::Left) && !_block->box->box().contains(input.mouse())) return leave_block();
    if (!_block->view->has_keys()) _block->view->focus();
    return block_hears(strokes);
  }
  if (_drag) { // it is put down first
    if (_drag->by->escaped()) let_go_of_it(true);
    return;
  }
  if (keys_of_menu) return void(_left.clear());
  if (!_taking.empty()) { // the letters are in the first window, and lie over all but a card
    if (covered || window_with_keys() || input.pressed(Mouse::Left) || input.pressed(Mouse::Right) || input.wheel() != Vector2{}) leave_marks();
    else return marks_hear(strokes);
  }
  if (!covered || gone) { // a card lies over the first window alone
    if (gone) { // each of these is in the first; and where a card lies over that, it is what one sees there
      const bool there = std::ranges::any_of(std::initializer_list<const char*>{"next-tab", "tab-before", "desk", "help", "edit"}, wanted);
      if (covered && (there || wanted("otherwise"))) return fetch();
      if (there) fetch();
    }
    if (wanted("next-tab")) return to_next(false); // from You it is the line's to say
    if (wanted("tab-before")) return to_next(true);
    if (wanted("desk")) return to_desk_or_back();
    const int window = window_with_keys();
    if (!window && !gone && !_edit && wanted("take")) return show_marks(); // while places are edited a click does none of that
    if (!gone && (_shown.open || !_in.contains(over_all)) && wanted("find")) return find_letters(); // help has a finder of its own
    if (wanted("full")) return window ? full_window(window) : toggle_full();
    if (wanted("otherwise")) return ask_otherwise();
    if (wanted("next-screen")) return window ? window_to_next_screen(window) : to_next_screen();
    if (wanted("alert")) return show_alert();
    // Either may lie there since before it was put away: then that is what was asked for, and it is not closed unseen.
    if (wanted("help")) return gone && _help && _in.contains(over_all) && !_shown.open ? go_to(over_all) : toggle_help();
    if (wanted("edit")) return gone && _edit ? void() : toggle_edit();
    if (!window && tour_hears(strokes, place)) return;
    if (_edit && !window && !wanted("take-back") && !wanted("do-again") && !wanted("buttons") && !wanted("help")) return edit_hears(strokes);
    if (places_hear(wanted, strokes)) return;
    if (beside) return place != over_all ? place_hears(place, strokes) : _shown.open ? shown_hears(strokes) : help_hears(strokes);
  }
  if (_front >= 0) { // every other key is the program's
    Tab& tab = _tabs[std::size_t(_front)];
    if (tab.door && (std::ranges::any_of(strokes, [](const Stroke& s) { return !s.again; }) || input.pressed(Mouse::Left))) _desk_heard = std::chrono::steady_clock::now();
    if (wanted("end-tab")) return close_tab(std::size_t(_front));
    if (tab.pane->ended()) {
      if (input.pressed(Key::Enter) || input.pressed(Key::Escape)) close_tab(std::size_t(_front));
    } else if (!covered && tab.lines) shell_hears(tab, strokes);
    else if (!covered) {
      const bool does = !strokes.empty() || input.pressed(Mouse::Left) || input.wheel().y != 0;
      // Nothing is typed there and nothing runs, and that is known: then one is done with it.
      if (tab.shell && strokes.size() == 1 && strokes[0].key == Key::Escape && !strokes[0].again && !strokes[0].ctrl && !strokes[0].shift && !strokes[0].alt && tab.pane->waits() && tab.pane->program()->alone()) return leave_shell(tab);
      if (does) tab.for_it = false; // somebody is at it: it stays
      if (std::ranges::any_of(strokes, [](const Stroke& s) { return s.key == Key::Enter || s.key == Key::PadEnter; })) tab.verdict.clear(), tab.done.reset();
      tab.pane->hears(input);
    }
    if (_front >= 0) clip(*tab.pane);
    return;
  }
  // Keys that are not the line's.
  if (wanted("away")) {
    if (!_offers.empty()) _offers.clear();
    else if (chain_let_go()) {}
    else if (!_stands.id.empty() || !_under.empty() || !_stands.put.empty()) let_go("thrown"), put_back();
    else if (!_full) window_ways.hide = true; // over a whole screen it is a place to work at, and goes by its own key
  }
  if (wanted("look-back")) _back->page(-1);
  if (wanted("look-on")) _back->page(1);
  if ((wanted("plain-words") || (ctrl && input.pressed(Key::PadEnter))) && !_text.empty() && !_row.prose)
    _line->set(as_prose(_text)); // and the row says so, before any Enter
  if (wanted("whole-row")) _whole = !_whole;
  _line->back_key = key_with('z', Key::Z), _line->forth_key = key_with('y', Key::Y);
  if (wanted("copy") && !_back->chosen().empty()) _back->copy_chosen();
  if (wanted("larger")) letters_for_now(_letters + 1);
  if (wanted("smaller")) letters_for_now(_letters - 1);
  if (wanted("usual-size")) letters_for_now(0);
  Key which = Key::None;
  if (ctrl && input.any_pressed(&which) && which != Key::None) {
    const std::string name = std::string("Ctrl+") + (input.shift() ? "Shift+" : "") + name_of(which);
    if (const Aliases::Row* r = _aliases.for_key(name); r) let_go("thrown"), _line->set(r->line), _drafted.clear(); // shown as any line is, and Enter does it
  }

  Resolved now = resolved();
  if (now.typed != _row.typed) _changed = false;
  else if (_row.acts() && !same(now, _row)) _changed = true;
  _row = std::move(now);

  PreviewRow& row = static_cast<PreviewRow&>(*root.find("row"));
  const Row said = row_of(_row);
  using Kind = Resolved::Kind;
  row.whole = _whole, row.whole_key = _keys.of("whole-row");
  row.does = one_line(said.does), row.faint = one_line(said.faint);
  if (_whole && _row.message && _row.command) row.faint += (row.faint.empty() ? "" : "   ") + one_line(as_spoken(_row).does); // what goes out by it, for who wants to know
  row.color = _row.kind == Kind::Wrong ? theme.danger : _row.kind == Kind::Near || !_row.beware.empty() ? theme.accent : theme.text;
  if (_row.kind == Kind::Near) row.does += ". Tab: " + one_line(_row.right), row.faint = "Ctrl+Enter: send it as plain words";
  else if (_row.guessed) row.faint = _keys.of("plain-words") + ": send it as plain words";
  else if (_row.kind == Kind::Wrong && !_row.right.empty()) row.faint = one_line(_row.right);
  if (_changed) row.does = "CHANGED, look again: " + row.does, row.color = theme.accent;
  if (!_row.through.empty() && _row.acts()) row.faint = "by '" + one_line(_row.through.front()) + "'" + (row.faint.empty() ? "" : "; " + row.faint);
}

void Terminal::enter() {
  // A key that was down as the window came up decides nothing that is on it.
  if (!_panel->enter_counts() || std::chrono::steady_clock::now() - _put < unread) return;
  // Only what the row showed is done. If it is something else by now, this Enter was for what it was.
  const Resolved now = resolved();
  if (_changed || !same(now, _row)) {
    _row = now, _changed = false;
    if (_row.acts()) say(Said::By::Terminal, "", "Nothing was sent: what the line comes to had changed. The row under it says what it is now.");
    return;
  }
  if (!_row.acts()) return;
  const Resolved r = _row;
  const bool of_chain = _chain && !_chain->by_itself && !_chain->under_way() && !_chain->next && r.typed == _chain->now;
  if (_chain && !of_chain && !_chain->by_itself && !_chain->under_way() && !_chain->next) _chain.reset(); // something else was typed in its place
  remember(r.typed);
  _line->set(""), _offers.clear(), _whole = false;
  if (!_stands.id.empty()) {
    // In other words it is still that line, as long as it does the same kind of thing.
    const auto first = [](const std::string& s) { const auto all = words_of(s); return all.empty() ? std::string{} : all.front().text; };
    keep_own("the next line came from the desk" + (_stands.from.empty() ? "" : ", which says it is " + _stands.from + "'s"));
    let_go(r.typed == _stands.put ? "entered" : first(r.typed) == first(_stands.put) ? "changed" : "thrown");
  }
  if (!_drafted_is.id.empty()) tell_desk(std::exchange(_drafted_is, {}).id, "thrown");
  put_back();
  _typed_since = false, _errand_failed = false;
  if (_tour) _tour->quiet = std::chrono::steady_clock::now() + std::chrono::milliseconds(900); // this Enter was for the line
  do_it(r);
  if (of_chain) chain_is_under_way(r);
}

void Terminal::remember(const std::string& typed) {
  const Place& place = Place::here();
  if (_history.empty() || _history.back() != typed) {
    _history.push_back(typed);
    if (_history.size() > std::max(most_history, std::size_t(_options.whole("typed_lines")))) _history.pop_front();
    if (_options.whole("typed_lines") > 0) {
      std::error_code bad;
      fs::create_directories(place.own(), bad);
      std::ofstream(place.own() / "history.txt", std::ios::binary | std::ios::app) << as_row(typed) << "\n";
    }
  }
  _in_history = _history.size();
}

void Terminal::do_it(const Resolved& r) {
  using Kind = Resolved::Kind;
  say(Said::By::Person, _settings.name, r.typed);
  if (_tour) _tour->no_net = false; // it may be there by now
  if (r.kind == Kind::Program) return run(r);
  if (r.kind == Kind::Local) return do_here(r);
  const std::string label = "r" + std::to_string(++_next_label);
  // The row under the line has just said what it comes to. It is said again where that is another word than the one that was typed.
  if (!r.command || !r.through.empty()) say(Said::By::Terminal, label, row_of(r).does);
  keep_own("> " + r.typed + "\n" + label + ": " + as_spoken(r).does);
  if (const std::string what = r.message->schema().name(); what == "living.Launch" || what == "living.Load" || (what == "living.Drive" && r.message->get("what")->as_text() == "show")) {
    _panel->layers().awaits();
    _brings = r.message->get(what == "living.Drive" ? "piece" : "name")->as_text();
  }
  const std::uint64_t ask = r.kind == Kind::Ask ? _link->ask(r.to, *r.message, r.seconds) : _link->send(r.to, *r.message);
  Asked& it = _asked[ask] = {label, r.command, Asked::Why::Person, {}, r.prose};
  if (r.command == &keep_line() && r.message) _keeping[label] = called_here(r.message->get("name")->as_text());
  // Whom a letter is for is woken for it, as the agents' own `tell` does.
  if (r.message->schema().name() == "living.mail.Post") {
    std::stringstream names(r.message->get("to")->as_text());
    for (std::string n; std::getline(names, n, ',');)
      if (good_name(trimmed(n)) && small(trimmed(n)) != small(_settings.name)) it.wake.push_back(trimmed(n));
  }
}

void Terminal::do_here(const Resolved& r) {
  const Place& place = Place::here();
  const std::string& word = r.command->word;
  if (word == "clear") return _back->clear();
  if (word == "quit") {
    if (const std::string names = still_running(); !names.empty())
      return _panel->come_up(), say(Said::By::Trouble, "", "These still run in tabs, and would end with the terminal: " + names + ". `quit now` ends them.");
    return without_desk("quit", false, [this] { exit(); });
  }
  if (word == "quit now") return without_desk("quit now", true, [this] { exit(); });
  if (word == "restart" || word == "restart now") {
    if (const std::string names = still_running(); word == "restart" && !names.empty())
      return say(Said::By::Trouble, "", "These still run in tabs, and would end with the terminal: " + names + ". `restart now` ends them.");
    std::vector<std::string> args{"restart", "--as", _settings.name};
    if (word == "restart now") args.push_back("--now");
    // The desk first, while there is a session yet for what is on its way in it.
    const bool open = desk_tab() >= 0;
    return without_desk(word.c_str(), word == "restart now", [this, open, args] { _desk_again = open, then_kit("restart", args); });
  }
  if (word == "face") return face(r.given.front());
  if (word == "open") return open_app(r.given.front(), r.given.back());
  if (word == "live") return live(r.given.front(), false); // whoever types goes on typing
  if (word == "show") return show(r.given.front());
  if (word.starts_with("alias")) return alias(r);
  if (word == "shell") { // what belongs together goes there together, and each is entered there
    std::vector<std::string> lines;
    if (!r.given.front().empty()) lines.push_back(r.given.front());
    std::string from;
    if (_chain && !_chain->by_itself && _chain->now == r.typed && std::ranges::all_of(_chain->rest, [](const std::string& each) { return each.starts_with("shell "); })) {
      from = _chain->from;
      for (const std::string& each : _chain->rest) lines.push_back(each.substr(std::min<std::size_t>(each.size(), 6))); // "shell " stands before each
      _chain.reset();
    }
    return to_shell(lines, from);
  }
  if (word == "keys") {
    const fs::path file = place.own() / "keys.txt";
    std::error_code none;
    if (small(r.given.front()) != "open") return say(Said::By::Terminal, "", _keys.shown());
    if (!fs::exists(file, none) && !write_text(file, Keys::made())) return say(Said::By::Trouble, "", utf8(file) + " could not be made.");
    if (const std::string wrong = place.told.empty() && !Place::unseen ? open_text(file) : ""; !wrong.empty()) return say(Said::By::Trouble, "", wrong + ". The file is " + utf8(file));
    window_ways.hide = place.told.empty() && would_cover(); // it would lie over the editor
    return say(Said::By::Terminal, "", "Your keys are open: " + utf8(file) + ". What you change counts as soon as you save.");
  }
  if (word == "tour") return tour(trimmed(r.given.front()));
  if (word == "begin") return void((_shelf = true, _new = false));
  if (word == "help") {
    std::string out;
    if (const Command* c = r.given.empty() ? nullptr : command_named(r.given.front())) out = usage(*c) + "\n" + c->help + "\n" + _keys.of("help") + " says more, with `" + c->word + "` on the line.";
    else if (r.given.front() == "all") { // every word, wherever one was in help the last time; and from there back to its first page
      if (_shown.open || !_in.contains(over_all)) toggle_help();
      return _help->at = HelpState::At::Board, _help->before.clear(), help_to(HelpState::At::Words, "");
    }
    else {
      // What somebody needs on their first evening. The rest is one word away.
      for (const auto& [typed, does] : std::initializer_list<std::pair<const char*, const char*>>{
               {"begin", "what there is to begin with, to choose from"},
               {"apps", "your applications, and those you could have"},
               {"get <name>", "have one of these, or a newer one"},
               {"launch <name>", "open one that you have; `close <name>` closes it"},
               {"status", "what runs, how it is, and who is here"},
               {"config open", "larger letters, other colours, another key, sound"},
               {"update", "a newer WeaverOS, when there is one"},
               {"needs", "what WeaverOS can use from outside, such as an agent, and getting it"},
               {"run <program>", as_on_linux ? "a text program in a tab, such as `run bash`" : "a text program in a tab, such as `run cmd`"},
               {"quit", "close this window; WeaverOS runs on unseen, with your applications"},
               {"stop", "end all of it; `start` begins it again, with what you had"},
               {"help all", "every word, and what it does; `help get` says more about one"}})
        out += std::format("{:<16}{}\n", typed, does);
      out += std::format("{:<16}{}\n", _keys.of("help"), "help: what you can learn by doing it, and all there is to look up");
      if (!_settings.prose_to.empty()) out += "A sentence goes to " + _settings.prose_to + ", who answers here.\n";
      out += std::string("Under the line stands what Enter will do. Tab completes a word, and Up brings back what you typed. Escape puts this away: ") + had_back() + " This is WeaverOS " WEAVEROS_VERSION ".";
    }
    return say(Said::By::Terminal, "", out);
  }
  if (word == "prose-to") {
    if (!good_name(r.given.front()) || is_reserved(small(r.given.front()))) return say(Said::By::Trouble, "", "'" + r.given.front() + "' cannot be a name here");
    _settings.prose_to = r.given.front(), _settings.asked_prose = true, _reader = {}, _by_itself = 9;
    const std::string wrong = _settings.write(place.own() / "settings.json");
    return wrong.empty() ? say(Said::By::Terminal, "", "Plain words go to " + _settings.prose_to + " now.") : say(Said::By::Trouble, "", wrong);
  }
  if (word == "desk-is") {
    const fs::path at = path_of(r.given.front()).lexically_normal();
    std::error_code none;
    if (!at.is_absolute() || !fs::is_regular_file(at, none)) return say(Said::By::Trouble, "", "'" + r.given.front() + "' is no file: it wants the whole path of the desk's desk.py");
    _settings.desk = utf8(at), _desk = {};
    const std::string wrong = _settings.write(place.own() / "settings.json");
    return wrong.empty() ? say(Said::By::Terminal, "", "`desk` opens " + _settings.desk + " now, and " + _keys.of("desk") + " goes there and back.") : say(Said::By::Trouble, "", wrong);
  }
  if (word == "call-me") {
    const std::string& name = r.given.front();
    if (!good_name(name) || is_reserved(small(name))) return say(Said::By::Trouble, "", "'" + name + "' cannot be a name here: letters, digits, - and _, and no command's word");
    return set_name(name);
  }
  if (word.starts_with("config")) return config(r);
  if (word.starts_with("theme")) return theme_word(r);
  if (word.starts_with("update")) return update_word(word, r.given.empty() ? "" : trimmed(r.given.front()));
  if (word == "log stop") return _follow.reset(), say(Said::By::Terminal, "", "No log is followed now.");
  // The rest is done in another process of this program's (chore.hpp).
  std::vector<std::string> args{word == "share-log" ? "add" : word};
  if (word == "share-log") args.insert(args.end(), {_settings.name, "--person", "--reader", r.given.front()});
  else if (word == "pass") {
    args.push_back(r.given[0]);
    if (!r.given[1].empty()) args.push_back(r.given[1]);
  } else if (word == "stop") args.insert(args.end(), {"--as", _settings.name});
  else if (word == "add") {
    args.push_back(_let_in = r.given.front());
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

/// The row about it as the file was made with it: in this one alone an answer is written, and only at the first start. All else in the
/// file is its person's to write.
static std::size_t newer_row(const std::string& file) {
  static const std::string row = "\n#newer_from_web = no";
  const std::size_t at = file.find(row);
  return at == std::string::npos || (at + row.size() < file.size() && std::string_view("\r\n").find(file[at + row.size()]) == std::string_view::npos) ? std::string::npos : at + 1;
}
bool Terminal::may_ask_about_newer() const {
  const auto file = read_file(Place::here().options());
  return file && !_options.yes("newer_from_web") && newer_row(*file) != std::string::npos;
}

void Terminal::welcomed(const std::string& name, const std::string& prose_to, bool tell_newer) {
  if (auto file = tell_newer ? read_file(Place::here().options()) : std::nullopt)
    if (const std::size_t at = newer_row(*file); at != std::string::npos)
      if (file->replace(at, std::string_view("#newer_from_web = no").size(), "newer_from_web = yes"); !write_whole(Place::here().options(), *file)) // as it was read, with its own ends of the rows
        say(Said::By::Trouble, "", utf8(Place::here().options()) + " could not be written, so nobody asks the web by itself. `update` looks whenever you type it.");
  const bool up = session_is_up();
  const auto in = agents();
  _settings.prose_to = prose_to, _settings.asked_prose = true;
  set_name(name);
  if (!prose_to.empty() && std::ranges::find(in, prose_to) == in.end()) then_kit("add", {"add", prose_to});
  if (!up) then_kit("starting", {"start"});
  say(Said::By::Terminal, "", "You are " + name + ". " + (prose_to.empty() ? "" : "Plain words go to " + prose_to + ". ") + "`help` lists what you can type here, and `config open` is where you set larger letters, other colours or another key.");
  card.clear();
  _new = true, _shelf = !what_there_is(Place::here().source).empty();
}

// ---- what there is to begin with ----

std::vector<living::places::Place> places_known() {
  std::vector<living::places::Place> out;
  const auto own = read_file(Place::here().home / "places.json");
  for (const living::places::List& list : {living::places::read(living::places::came_with(), false), own ? living::places::read(*own, true) : living::places::List{}}) out.insert(out.end(), list.all.begin(), list.all.end());
  return out;
}

bool Terminal::has_it(const std::string& name) const { return std::ranges::contains(installed(), name); }
std::string Terminal::called_here(const std::string& name) const {
  for (const std::string& each : installed())
    if (small(each) == small(name)) return each;
  return name;
}

void Terminal::have(const ToHave& one) {
  if (one.name == "tour") return _why_not.clear(), tour("");
  _wants = has_it(one.name) ? "launch " + one.name : one.zip.empty() ? "get " + one.name : "take \"" + utf8(one.zip) + "\"";
  _goes_for = one.name, _why_not.clear();
}

void Terminal::look_at_wants() {
  if (_panel->to_quit()) { // as if it were typed
    if (const Command* quit = command_named("quit")) {
      Resolved r;
      r.kind = Resolved::Kind::Local, r.command = quit, r.typed = "quit";
      return do_here(r);
    }
  }
  if (_wants.empty() || !_stood.connected) return;
  const Resolved r = resolved(_wants);
  if (r.kind == Resolved::Kind::Waiting) return; // what `take` is has to be heard first
  const std::string line = std::exchange(_wants, {});
  if (r.acts()) return do_it(r);
  _goes_for.clear(), _why_not = r.wrong;
  say(Said::By::Trouble, "", line + ": " + r.wrong);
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
    if (builds && is_clone()) line.push_back("--rows"); // one that is older says all that the compiler does
    return begin_errand(what, python(), line);
  }
  std::vector<std::string> line{"--chore"};
  line.insert(line.end(), args.begin(), args.end());
  line.insert(line.end(), {"--home", utf8(place.home)});
  begin_errand(what, place.file, line);
}

void Terminal::begin_errand(const std::string& what, const fs::path& program, const std::vector<std::string>& args) {
  _errands.push_back(std::make_unique<Errand>(what, start_of(program, args), Place::here().source));
}

// ---- programs ----

zen::Rectangle Terminal::area() const {
  if (arrangement().count() > 1) return {_you_box.x + 3, _you_box.y + 3, std::max(40.0, _you_box.width - 6), std::max(40.0, _you_box.height - 30 * _larger)};
  const double bar = _desk_bar->count() ? _desk_bar->box().height + 6 : 0;
  return {8, 34 * _larger, std::max(40.0, width() - 16), std::max(40.0, height() - 62 * _larger - bar)}; }

void Terminal::run(const Resolved& r) {
  const Place& place = Place::here();
  if (r.desk) return open_desk(r);
  say(Said::By::Terminal, "", row_of(r).does);
  keep_own("> " + r.typed + "\n" + row_of(r).does);
  if (r.own_window) {
    if (const std::string wrong = begin_apart({"--silent", "--run", r.given.front()}); !wrong.empty()) return say(Said::By::Trouble, "", "the window could not be opened: " + wrong);
    window_ways.hide = !Place::unseen && !_full; // it comes up where the strip was, and over the desk
    return;
  }
  Tab tab{nullptr, std::make_unique<Pane>(r.given.front(), r.start, place.programs, [w = waker()] { w.wake(); })};
  tab.pane->place(area(), theme.text_size);
  _tabs.push_back(std::move(tab));
}

void Terminal::look_at_programs(double dt) {
  for (std::size_t i = 0; i < _tabs.size(); ++i) {
    Tab& tab = _tabs[i];
    tab.age += dt;
    tab.pane->place(area(), theme.text_size);
    tab.pane->update(dt);
    if (tab.lines) look_at_lines(tab);
    if (tab.leaves && tab.pane->ended()) { // it was told to, and there is nothing to say about it
      if (int(i) == _front) to_front(-1);
      _tabs.erase(_tabs.begin() + std::ptrdiff_t(i));
      if (_front > int(i)) --_front;
      --i;
      continue;
    }
    // What was clicked is done, and nobody looked into its shell since: that goes by itself.
    if (tab.done && tab.for_it && !tab.leaves && !_chain && std::chrono::steady_clock::now() - *tab.done > goes_after) leave_shell(tab);
    if (tab.shown) continue;
    // One that only says something and ends has it said here, as an answer. What takes longer, or takes
    // the whole screen, comes to the front.
    if (_chain && _chain->pane == tab.pane.get() && tab.pane->ended()) chain_goes_on(*tab.pane->ended() == 0);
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
  if (_tabs[tab].lines) lines_gone(_tabs[tab]);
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
    if (!t.pane->ended() && !t.door) out += (out.empty() ? "" : ", ") + t.pane->name();
  return out;
}

// ---- the desk ----

const Terminal::Desk& Terminal::the_desk() {
  const auto now = std::chrono::steady_clock::now();
  if (now - _desk.looked < std::chrono::seconds(1)) return _desk;
  _desk = Desk{.looked = now};
  const fs::path settings = Place::here().own() / "settings.json";
  if (const Settings s = Settings::read(settings); s.wrong.empty()) _settings.desk = s.desk, _settings.desk_known = s.desk_known; // the person may write it there by hand
  std::error_code none;
  const fs::path at = path_of(_settings.desk);
  if (_settings.desk.empty()) return _desk.found = {{}, "where the desk is has not been said yet", "desk-is <the whole path of its desk.py>"}, _desk;
  if (!of_another_pc(_settings.desk).empty() || !at.is_absolute() || !fs::is_regular_file(at, none)) return _desk.found = {{}, "there is no desk at " + _settings.desk, "desk-is <the whole path of its desk.py>"}, _desk;
  if (python().empty()) return _desk.found = {{}, "the desk takes Python, and there is none here", {}}, _desk;
  _desk.found.line = start_of(python(), {utf8(at)});
  if (const std::string who = who_else_writes(at); !who.empty()) {
    // Said once, and again when anything about it is another: who they are, the folder's rights, or the folder.
    _desk.rights = utf8(at) + " | " + who + " | " + rights_around(at);
    if (_settings.desk_known == _desk.rights) _desk.note = who + " can write in its folder, as you have seen";
    else _desk.beware = who + " can change what this does, by writing in its folder, and it runs as you";
  }
  return _desk;
}

int Terminal::desk_tab() const {
  for (std::size_t i = 0; i < _tabs.size(); ++i)
    if (_tabs[i].door && !_tabs[i].pane->ended()) return int(i);
  return -1;
}

void Terminal::open_desk(const Resolved& r) {
  if (const int there = desk_tab(); there >= 0) return _before_desk = nullptr, to_front(there);
  say(Said::By::Terminal, "", row_of(r).does);
  keep_own("> " + r.typed + "\n" + row_of(r).does);
  if (!r.beware.empty() && r.beware == the_desk().beware) { // the person saw it, and pressed Enter
    _settings.desk_known = _desk.rights;
    if (const std::string wrong = _settings.write(Place::here().own() / "settings.json"); !wrong.empty()) say(Said::By::Trouble, "", wrong);
    _desk = {};
  }
  while (true) { // one that has ended gives its place to the new one
    const auto old = std::ranges::find_if(_tabs, [](const Tab& t) { return t.door != nullptr; });
    if (old == _tabs.end()) break;
    close_tab(std::size_t(old - _tabs.begin()));
  }
  Tab tab{std::make_unique<Door>([w = waker()] { w.wake(); }), nullptr};
  tab.door->say(row_of_words({{"door", "1"}, {"takes", "[\"put\", \"shell\"]"}, {"name", _settings.name}}));
  tab.pane = std::make_unique<Pane>("desk", r.start, Place::here().programs, [w = waker()] { w.wake(); }, tab.door.get());
  tab.pane->place(area(), theme.text_size); // and with that it is started
  tab.shown = true;
  _tabs.push_back(std::move(tab));
  _before_desk = nullptr;
  to_front(int(_tabs.size()) - 1);
}

void Terminal::to_desk_or_back() {
  const int there = desk_tab();
  if (there >= 0 && there == _front) {
    const auto before = std::ranges::find_if(_tabs, [this](const Tab& t) { return _before_desk && t.pane.get() == _before_desk; });
    return to_front(before == _tabs.end() ? -1 : int(before - _tabs.begin()));
  }
  if (there >= 0) return _before_desk = _front < 0 ? nullptr : _tabs[std::size_t(_front)].pane.get(), to_front(there);
  if (_front >= 0) to_front(-1);
  if (_text != "desk") put("desk", {}); // it runs not yet, and what starts it is looked at first
}

void Terminal::look_at_door() {
  for (std::size_t i = 0; i < _tabs.size(); ++i) {
    if (!_tabs[i].door) continue;
    for (const std::string& row : _tabs[i].door->take()) {
      const Handed h = handed_of(row);
      if (h.what == Handed::What::Nothing) continue;
      if (h.id.empty()) continue; // it could not be told what became of it
      const auto no = [&](const std::string& why) { tell_desk(h.id, "refused", why); };
      if (!h.wrong.empty()) no(h.wrong);
      // Only what somebody has just picked: while they look at the desk, and right after they did something in it.
      else if (int(i) != _front) no("the desk is not in front");
      else if (std::chrono::steady_clock::now() - _desk_heard > just_picked) no("nobody has pressed a key in the desk just now");
      else if (h.what == Handed::What::Shell) for_shell(h);
      else {
        const std::string odd = odd_in(h.lines.front());
        put(plain_view(h.lines.front()), {h.id, h.named && h.from.empty() ? "somebody" : h.from, plain_view(h.lines.front())});
        to_front(-1);
        if (!odd.empty()) say(Said::By::Trouble, "", "Look twice at the line from the desk: " + odd + ".");
        tell_desk(h.id, "there");
      }
    }
  }
}

void Terminal::desk_again() {
  if (!std::exchange(_desk_again, false)) return;
  const Desk& d = the_desk();
  if (d.found.line.empty()) return say(Said::By::Trouble, "", "The desk is not opened again: " + d.found.wrong);
  if (!d.beware.empty()) return put("desk", {}); // something about its folder is new, and that is the person's to see
  Resolved r;
  r.kind = Resolved::Kind::Program, r.typed = "desk", r.desk = true, r.given = {"desk"}, r.start = d.found.line, r.note = d.note;
  open_desk(r);
  to_front(-1); // `restart` was typed here
}

void Terminal::without_desk(const char* word, bool anyway, std::function<void()> then) {
  const int there = desk_tab();
  send_answers(true); // one that could still be taken back goes now
  if (there < 0 && !words_go()) return then();
  if (there >= 0) _tabs[std::size_t(there)].door->say(row_of_words({{"close", "1"}}));
  _closing = {word, anyway, std::move(then), std::chrono::steady_clock::now() + std::chrono::seconds(anyway ? 2 : 5)};
}

void Terminal::look_at_closing() {
  if (!_closing) return;
  const int there = desk_tab();
  if ((there >= 0 || words_go()) && std::chrono::steady_clock::now() < _closing->until) return;
  const Closing c = *std::exchange(_closing, std::nullopt);
  if (there >= 0 && !c.anyway)
    return _panel->come_up(), say(Said::By::Trouble, "", "The desk is still open: something in it is not done yet, and it says what. `" + c.word + "` is not done. Close it there, or `" + (c.word == "quit" ? "quit now" : "restart now") + "`, which ends it.");
  for (std::size_t i = _tabs.size(); i-- > 0;)
    if (_tabs[i].door) close_tab(i);
  c.then();
}

// ---- lines for a shell ----

namespace {
/// PowerShell's own prompt, `PS C:\a folder> `, with or without something before it, says where it is. Empty for any other.
std::string powershell_is_in(const std::string& before) {
  const std::size_t from = before.find("PS ");
  if (from == std::string::npos || !before.ends_with("> ") || before.ends_with(">> ")) return {};
  const std::string in = before.substr(from + 3, before.size() - from - 5);
  return in.size() >= 3 && in[1] == ':' ? in : std::string{};
}
} // namespace

bool Terminal::at_prompt(const Tab& tab, std::string* folder) {
  const Program* program = tab.pane->program();
  if (!program || tab.pane->ended() || tab.pane->up() > 0 || tab.pane->screen().whole_screen() || !program->alone()) return false;
  if (tab.pane->shell().says) { // it says so itself
    if (folder) *folder = tab.pane->shell().in.empty() ? utf8(program->in()) : tab.pane->shell().in;
    return tab.pane->waits();
  }
  bool behind = false;
  const std::string before = tab.pane->before_cursor(&behind);
  if (behind) return false;
  if (folder) *folder = utf8(program->in());
  if (const std::string in = powershell_is_in(before); !in.empty()) {
    if (folder) *folder = in;
    return true;
  }
  return !tab.prompt.empty() && before == tab.prompt;
}

void Terminal::tell_of(const ForShell& l, const char* is, const std::string& why) {
  if (l.id.empty()) return;
  std::vector<std::pair<std::string, std::string>> all{{"id", l.id}, {"is", is}};
  if (l.lines.size() > 1) all.emplace_back("line", std::to_string(l.at));
  if (!why.empty()) all.emplace_back("why", why);
  if (const int there = desk_tab(); there >= 0) _tabs[std::size_t(there)].door->say(row_of_words(all));
}

void Terminal::lines_gone(Tab& tab) {
  for (ForShell& l = *tab.lines; l.at < l.lines.size(); ++l.at) tell_of(l, "thrown");
  tab.lines.reset();
}

void Terminal::for_shell(const Handed& h) {
  const auto no = [&](const std::string& why) { tell_desk(h.id, "refused", why); };
  std::error_code none;
  if (const std::string there = of_another_pc(h.in); !there.empty()) return no("its folder is on another PC: " + there);
  const fs::path in = h.in.empty() ? Place::here().programs : path_of(h.in).lexically_normal().make_preferred();
  if (!in.is_absolute() || !fs::is_directory(in, none)) return no("there is no folder " + h.in);
  // On the prompt here such a line cannot be entered; in a shell nothing could keep it from that.
  for (const std::string& line : h.lines)
    if (const std::string there = of_another_pc(line); !there.empty()) return no("it names a place on another PC, " + there + ": type it yourself, if you mean it");
  ForShell l;
  l.id = h.id, l.from = h.named && h.from.empty() ? "somebody" : h.from, l.lines = h.lines, l.since = l.still = std::chrono::steady_clock::now();
  for (const std::string& line : h.lines)
    if (const std::string odd = odd_in(line); !odd.empty() && l.odd.find(odd) == std::string::npos) l.odd += (l.odd.empty() ? "" : "; ") + odd;
  into_shell(std::move(l), in);
}

void Terminal::to_shell(const std::vector<std::string>& lines, const std::string& from, bool enters) {
  if (lines.empty()) return into_shell(std::nullopt, Place::here().programs);
  ForShell l;
  l.from = from, l.lines = lines, l.enters = enters, l.since = l.still = std::chrono::steady_clock::now();
  for (const std::string& line : lines)
    if (const std::string odd = odd_in(line); !odd.empty() && l.odd.find(odd) == std::string::npos) l.odd += (l.odd.empty() ? "" : "; ") + odd;
  into_shell(std::move(l), Place::here().programs);
}

/// Steps that the person saw, all of them, and said "run" to. What of them is entered is what they saw.
void Terminal::run_in_shell(std::vector<std::string> steps, const std::string& from, bool of_chain) {
  ForShell l;
  l.from = from, l.lines = std::move(steps), l.enters = l.whole = true, l.of_chain = of_chain, l.since = l.still = std::chrono::steady_clock::now();
  // Those of the same block go where the ones before them went, wherever that is by now.
  if (of_chain && _chain && _chain->shell)
    for (std::size_t i = 0; i < _tabs.size(); ++i)
      if (_tabs[i].pane.get() == _chain->shell && !_tabs[i].pane->ended() && !_tabs[i].lines) return _tabs[i].lines = std::move(l), _tabs[i].done.reset(), to_front(int(i));
  into_shell(std::move(l), Place::here().programs);
  if (of_chain && _chain && _front >= 0) _chain->shell = _tabs[std::size_t(_front)].pane.get();
}

void Terminal::into_shell(std::optional<ForShell> l, const fs::path& in) {
  if (l) {
    const std::string what = (!l->id.empty() ? (l->from.empty() ? "From the desk" : l->from + ", by the desk") + ", for" : l->from.empty() ? "For" : "Clicked in what " + l->from + " wrote, for") + " a shell in " + utf8(in) + ": ";
    std::string all;
    for (const std::string& line : l->lines) all += (all.empty() ? "" : "\n") + line;
    say(Said::By::Terminal, "", what + (l->lines.size() > 1 || all.contains('\n') ? "\n" : "") + all), keep_own(what + all);
  }
  const auto same_folder = [&](std::string at) {
    if (at.size() > 3 && (at.back() == '\\' || at.back() == '/')) at.pop_back();
    const std::string wanted = utf8(in.has_filename() || !in.has_relative_path() ? in : in.parent_path());
    return as_on_linux ? at == wanted : small(at) == small(wanted);
  };
  // One that was opened for this before, and stands at its prompt there with nothing written.
  for (std::size_t i = 0; i < _tabs.size(); ++i)
    if (std::string at; _tabs[i].shell && !_tabs[i].lines && at_prompt(_tabs[i], &at) && same_folder(at)) return (l ? void(_tabs[i].lines = std::move(l)) : void()), to_front(int(i));
  Tab tab;
  const std::string word = new_word();
  tab.pane = std::make_unique<Pane>(as_on_linux ? "shell" : "powershell", shell_of(word), in, [w = waker()] { w.wake(); });
  tab.pane->listen(word), tab.pane->place(area(), theme.text_size);
  tab.shown = tab.shell = true, tab.for_it = l && l->whole, tab.lines = std::move(l);
  _tabs.push_back(std::move(tab));
  to_front(int(_tabs.size()) - 1);
}

std::string Terminal::nth_row(const std::string& line, std::size_t row, bool* last) {
  std::size_t from = 0;
  for (; row > 0; --row) from = std::min(line.find('\n', from), line.size() - 1) + 1;
  const std::size_t end = std::min(line.find('\n', from), line.size());
  if (last) *last = end == line.size();
  return line.substr(from, end - from);
}

void Terminal::look_at_steps(Tab& tab) {
  ForShell& l = *tab.lines;
  using Is = ForShell::Is;
  using std::chrono::milliseconds;
  using std::chrono::seconds;
  const Pane& pane = *tab.pane;
  if (pane.ended()) return steps_end(tab, false, "the shell has ended");
  const auto now = std::chrono::steady_clock::now();
  if (const std::uint64_t c = pane.screen().changes(); c != l.seen) l.seen = c, l.still = now;
  const bool settled = now - l.still > milliseconds(60); // what it says comes before it is drawn
  bool last = true;
  const std::string row = nth_row(l.lines[l.at], l.row, &last);
  const ShellSays& says = pane.shell();
  const auto asks_on = [&] { return !trimmed(says.more).empty() && trimmed(pane.before_cursor()) == trimmed(says.more); }; // for a further row of the same line
  const auto type = [&] { tab.verdict.clear(), tab.pane->types(row), l.is = Is::Typed, l.since = l.still = now; };
  switch (l.is) {
  case Is::Coming:
    if (says.says && pane.waits() && settled) return type();
    // One that says nothing of itself is asked for nothing: the steps stand in the log, and go there one by one, by the person's hand.
    if (now - l.since > seconds(20) || (!says.says && at_prompt(tab) && now - l.still > seconds(3))) return steps_end(tab, false, "this shell does not say when it is at its prompt, so nothing was typed there");
    return;
  case Is::Typed:
    // It is entered only when it stands there just as it was seen, with nothing else: a shell can be set up to write along, and
    // somebody may have typed there meanwhile.
    l.as_sent = trimmed(pane.before_cursor()) == trimmed((l.row > 0 ? says.more : says.prompt) + row);
    if (l.as_sent && settled) {
      l.entered = pane.screen().went() + std::uint64_t(pane.screen().cursor().y);
      l.prompts = says.prompts, l.is = last ? Is::Runs : Is::More, l.row += !last, l.since = l.still = now;
      return tab.pane->enters();
    }
    if (now - std::max(l.still, l.since) > seconds(3)) l.is = Is::Stands, l.since = now, l.touched = false; // the person looks at it
    return;
  case Is::More:
    // It was run already, though there is more of it: then it is not what was seen.
    if (says.prompts != l.prompts) return settled ? steps_end(tab, false, "the shell took its first rows for all of it") : void();
    if (settled && asks_on()) return type();
    if (now - l.since > seconds(20)) return steps_end(tab, false, "the shell did not ask for its next row");
    return;
  case Is::Runs:
    // It was whole as far as we can read, and the shell knows better: it would take the next step for the rest of this one.
    if (says.prompts == l.prompts && now - l.still > seconds(1) && asks_on() && pane.program()->alone()) return steps_end(tab, false, "the shell waits for more of it");
    if (says.prompts == l.prompts || !settled) return;
    if (!says.ran) return steps_end(tab, false, "it was not run");
    if (!says.good) return steps_end(tab, false, says.code ? std::format("it ended with {}", says.code) : "");
    if (l.at + 1 == l.lines.size()) return steps_end(tab, true);
    if (!pane.waits()) return now - l.still > seconds(1) ? steps_end(tab, false, "something else stands at its prompt") : void();
    ++l.at, l.row = 0;
    return tab.verdict.clear(), tab.pane->types(nth_row(l.lines[l.at], 0)), void((l.is = Is::Typed, l.since = l.still = now));
  case Is::Stands: return;
  }
}

/// All of them went well; or one did not, and those behind it are not run. The shell stays as it is, for the person to go on in.
void Terminal::steps_end(Tab& tab, bool good, const std::string& why) {
  const ForShell l = *std::exchange(tab.lines, std::nullopt);
  // The last row of what came of it: between where it was entered and the prompt that stands there now.
  std::string came;
  const Screen& screen = tab.pane->screen();
  const auto row_at = [&](std::uint64_t n) { // of all that it ever had
    if (n >= screen.went()) return n - screen.went() < std::uint64_t(screen.rows()) ? Screen::words(screen.row(int(n - screen.went()))) : std::string();
    const std::uint64_t back = screen.went() - n;
    return back <= screen.past().size() ? Screen::words(screen.past()[screen.past().size() - std::size_t(back)]) : std::string();
  };
  const std::uint64_t here = screen.went() + std::uint64_t(screen.cursor().y);
  for (std::uint64_t n = here; n > l.entered + 1 && here - n < 100 && came.empty(); --n) came = trimmed(row_at(n - 1));
  const std::size_t many = l.lines.size();
  if (good) {
    say(Said::By::Session, tab.pane->name(), (many > 1 ? std::format("All {} steps went well", many) : std::string("It went well")) + (came.empty() ? "." : ". The last it said: " + came));
    tab.done = std::chrono::steady_clock::now();
  } else {
    const std::string which = many > 1 ? std::format("Step {} of {}", l.at + 1, many) : std::string("It"), left = l.at + 1 < many ? many - l.at - 1 == 1 ? " The one behind it was not run." : std::format(" The {} behind it were not run.", many - l.at - 1) : "";
    tab.verdict = which + " went wrong" + (why.empty() ? "" : ": " + why) + "." + left;
    say(Said::By::Trouble, tab.pane->name(), tab.verdict + (many > 1 ? "\n" + l.lines[l.at] : "") + (tab.pane->ended() ? "" : "\nIts shell is open, for you to go on in."));
    tab.for_it = false;
  }
  if (l.of_chain && _chain) chain_goes_on(good);
}

void Terminal::leave_shell(Tab& tab) {
  if (tab.leaves || !tab.pane->waits()) return;
  tab.leaves = true, tab.pane->types("exit"), tab.pane->enters();
}

void Terminal::look_at_lines(Tab& tab) {
  if (tab.lines->whole) return look_at_steps(tab);
  ForShell& l = *tab.lines;
  using Is = ForShell::Is;
  using std::chrono::milliseconds;
  if (tab.pane->ended()) return lines_gone(tab);
  const auto now = std::chrono::steady_clock::now();
  if (const std::uint64_t c = tab.pane->screen().changes(); c != l.seen) l.seen = c, l.still = now;
  const std::string& line = l.lines[l.at];
  const auto as_sent = [&] { return trimmed(tab.pane->before_cursor()).ends_with(trimmed(line)); };
  if (l.is == Is::Stands) return (void)(l.as_sent = l.as_sent || (!l.touched && as_sent()));
  if (l.is == Is::Typed) {
    // It has to be there to be read, and to be what was sent: a shell can be set up to write along. On a busy PC one takes
    // its time to begin, and between two letters: it is waited for while it writes.
    l.as_sent = as_sent();
    const bool begun = tab.pane->before_cursor() != tab.prompt;
    if (!l.as_sent && now - (begun ? std::max(l.still, l.since) : l.since) < std::chrono::seconds(begun ? 2 : 10) && now - l.since < std::chrono::seconds(30)) return;
    l.is = Is::Stands, l.since = now, l.touched = false;
    if (l.enters && l.as_sent && l.odd.empty()) { // the person said "run it", and it stands there as they saw it
      tab.pane->enters();
      if (++l.at == l.lines.size()) return tab.lines.reset();
      return void((l.is = Is::Runs, l.since = l.still = now));
    }
    return tell_of(l, "there");
  }
  // A prompt that is known is there at once. Of another it is a guess: nothing is written any more, and nothing runs in front.
  // PowerShell runs much by itself, and says nothing meanwhile: where its own prompt stood before, that is waited for.
  const Program* program = tab.pane->program();
  const bool guess = program && powershell_is_in(tab.prompt).empty() && !tab.pane->before_cursor().empty() && program->alone() && tab.pane->screen().cursor().shown && !tab.pane->screen().whole_screen() &&
                     now - l.still > milliseconds(as_on_linux && l.is == Is::Coming ? 400 : l.is == Is::Coming ? 1500 : 3000) && now - l.since > milliseconds(400);
  if (!(at_prompt(tab) && now - l.still > milliseconds(60) && now - l.since > milliseconds(150)) && !guess) {
    if (l.is == Is::Coming && now - l.since > std::chrono::seconds(30)) tell_of(l, "refused", "the shell did not come to its prompt"), tab.lines.reset();
    return;
  }
  if (l.is == Is::Coming) tab.prompt = tab.pane->before_cursor();
  tab.pane->types(line);
  l.is = Is::Typed, l.since = now;
}

void Terminal::shell_hears(Tab& tab, const std::vector<Stroke>& strokes) {
  ForShell& l = *tab.lines;
  using Is = ForShell::Is;
  if (l.is == Is::Runs) return tab.pane->hears(input); // what it does wants keys, perhaps
  if (l.whole && l.is == Is::Stands) { // it does not stand there as it was seen: whatever the person does now, it is theirs to do
    if (strokes.empty()) return tab.pane->hears(input);
    steps_end(tab, false, "it did not stand there as it was sent, and is not entered");
    return tab.pane->hears(input);
  }
  if (l.whole) { // it is typed for them; Escape lets go of it as long as nothing was entered
    if (std::ranges::none_of(strokes, [](const Stroke& s) { return s.key == Key::Escape && !s.again; })) return;
    const bool typed = l.is != Is::Coming;
    steps_end(tab, false, "you let go of it");
    return typed ? tab.pane->hears(input, true) : void();
  }
  // Until it stands there and could be read, no key is for it; and one that was held down since before that is none after it.
  if (l.is != Is::Stands || std::chrono::steady_clock::now() - l.since < unread) {
    // But for the one that puts it away: that does no harm however early it comes.
    if (std::ranges::any_of(strokes, [](const Stroke& s) { return s.key == Key::Escape && !s.again; })) {
      const bool typed = l.is != Is::Coming;
      lines_gone(tab);
      if (typed) tab.pane->hears(input, true);
    }
    return;
  }
  bool held = false;
  for (const Stroke& s : strokes) {
    const bool enter = s.key == Key::Enter || s.key == Key::PadEnter || (s.ctrl && !s.alt && (s.key == Key::M || s.key == Key::J));
    if (enter && s.again) held = true;
    else if (enter) {
      tell_of(l, l.touched ? "changed" : "entered");
      if (++l.at == l.lines.size()) tab.lines.reset();
      else l.is = Is::Runs, l.since = l.still = std::chrono::steady_clock::now();
      return tab.pane->hears(input);
    } else if ((s.key == Key::Escape && !s.shift) || (s.key == Key::C && s.ctrl && !s.shift)) {
      lines_gone(tab);
      return tab.pane->hears(input);
    } else if ((s.key != Key::None && s.key < Key::LeftCtrl && !(s.shift && (s.key == Key::PageUp || s.key == Key::PageDown)) && !(s.ctrl && s.shift && s.key == Key::C)) || !s.typed.empty() || !s.pasted.empty()) l.touched = true;
  }
  tab.pane->hears(input, held);
}

/// Under a shell of ours: how it went, and by which key one is back. That it stands at its prompt is known, or it is not said.
std::string Terminal::foot_of_shell(const Tab& tab) const {
  const Pane& pane = *tab.pane;
  const std::string end = _keys.of("end-tab"), went = !tab.verdict.empty() ? tab.verdict : tab.done ? "All of it went well." : "";
  const std::string back = tab.leaves ? "" : !pane.shell().says ? pane.program() && pane.ran() > 3 ? "This shell does not say when it is done: " + end + " ends its tab" : std::string() :
                           !pane.waits() ? std::string() : !pane.program()->alone() ? "What was begun here runs on: " + end + " ends the tab, and that" :
                           tab.done && tab.for_it ? "Escape: done. It goes by itself in a moment, unless you do something here" : std::string("Escape: done");
  return went + (went.empty() || back.empty() ? "" : "   ") + back;
}

std::string Terminal::foot(const Tab& tab, bool* look) const {
  const ForShell& l = *tab.lines;
  using Is = ForShell::Is;
  if (l.whole) {
    *look = l.is == Is::Stands;
    const std::string step = l.lines.size() > 1 ? std::format("Step {} of {}: ", l.at + 1, l.lines.size()) : std::string();
    if (l.is == Is::Stands) return step + "IT DOES NOT STAND THERE AS IT WAS SENT, and is not entered. What you type now is yours";
    if (l.is == Is::Coming) return step + "comes as soon as the shell stands at its prompt. Escape lets go of it";
    return step + one_line(l.lines[l.at]) + (l.at + 1 < l.lines.size() ? "   \xc2\xb7   after one that goes wrong nothing more is run" : "");
  }
  const std::string whose = l.id.empty() ? "The line" : l.from.empty() ? "A line from the desk" : l.from + "'s line, by the desk,", which = l.lines.size() > 1 ? std::format(" ({} of {})", l.at + 1, l.lines.size()) : "";
  *look = l.is == Is::Stands && (!l.odd.empty() || !l.as_sent);
  if (l.is == Is::Runs) return std::format("{} more{}, at the next prompt. Closing the tab lets go of them", l.lines.size() - l.at, l.id.empty() ? "" : " from the desk");
  if (l.is != Is::Stands) return whose + which + " comes as soon as the shell stands at its prompt";
  // What is to be looked at comes first: in a small window the end of the row is not there.
  return (l.odd.empty() ? "" : "LOOK TWICE: " + l.odd + ". ") + (l.as_sent ? "" : "IT DOES NOT STAND THERE AS IT WAS SENT: look. ") + whose + which + (l.touched ? " was changed, and is not entered yet." : " is typed and not entered.") + " Enter runs it in this shell, Escape puts it away.";
}

void Terminal::put(const std::string& line, Stands what, bool by_hand) {
  if (!_text.empty() && !(by_hand && _stands.id.empty() && _stands.put == _text)) { // one that was clicked before and not touched is none to keep
    _under.emplace_back(_text, _stands);
    if (_under.size() > most_under) { // the oldest that is not the person's own
      const auto one = std::ranges::find_if(_under, [](const auto& u) { return !u.second.id.empty(); });
      if (one != _under.end()) tell_desk(one->second.id, "thrown"), _under.erase(one);
    }
  }
  _in_history = _history.size(), _drafted.clear();
  if (!_drafted_is.id.empty()) tell_desk(std::exchange(_drafted_is, {}).id, "thrown");
  by_hand ? _line->set(line) : _line->hand(line);
  _offers.clear(), _whole = false;
  _stands = std::move(what), _put = std::chrono::steady_clock::now();
}

void Terminal::put_back() {
  _stands = {};
  if (_under.empty()) return _put = {}, _line->set(""); // an empty line has nothing that would have to be read
  _stands = _under.back().second;
  _stands.id.empty() ? _line->set(_under.back().first) : _line->hand(_under.back().first);
  _put = std::chrono::steady_clock::now();
  _under.pop_back();
}

void Terminal::let_go(const char* what) {
  if (!_stands.id.empty()) tell_desk(_stands.id, what);
  _stands = {};
}

void Terminal::tell_desk(const std::string& id, const char* is, const std::string& why) {
  if (id.empty()) return; // it is none of its
  std::vector<std::pair<std::string, std::string>> all{{"id", id}, {"is", is}};
  if (!why.empty()) all.emplace_back("why", why);
  if (const int there = desk_tab(); there >= 0) _tabs[std::size_t(there)].door->say(row_of_words(all));
}

void Terminal::draw(Graphics& g) {
  write_told(); // once all of it is laid out: before that, what there is and where it stands are of two steps
  if (_front < 0 || _front >= int(_tabs.size()) || _in.contains(over_all)) return;
  const Pane& pane = *_tabs[std::size_t(_front)].pane;
  const zen::Rectangle box = area();
  g.draw_rectangle(box.grown(3), theme.accent.faded(0.6), 1);
  pane.draw(g, card.empty() && at_place() == arrangement().you());
  const auto fixed = g.font(mono);
  const auto code = pane.ended();
  const Tab& tab = _tabs[std::size_t(_front)];
  if (tab.shell && !tab.lines && !code)
    if (const std::string words = foot_of_shell(tab); !words.empty())
      return g.draw_text(words, {box.x, box.bottom() + 6 * _larger}, 14 * _larger, !tab.verdict.empty() ? theme.danger : tab.done ? theme.accent : theme.faint);
  if (tab.lines) {
    bool look = false;
    const std::string words = foot(tab, &look);
    return g.draw_text(words, {box.x, box.bottom() + 6 * _larger}, 14 * _larger, look ? theme.danger : amber(theme));
  }
  g.draw_text(code ? std::format("{} has ended with {}. Enter closes the tab.", pane.name(), std::int64_t(*code))
                   : std::format("{}   \xc2\xb7   {}   \xc2\xb7   {} ends it{}", one_line(pane.command()), _tabs[std::size_t(_front)].door ? _keys.of("desk") + ": back" : _keys.of("next-tab") + ": the next, and You", _keys.of("end-tab"), pane.up() ? "   \xc2\xb7   looking back" : ""),
              {box.x, box.bottom() + 6 * _larger}, 14 * _larger, code ? theme.accent : theme.faint);
}

void Terminal::look_at_files() {
  // While `update` is at it, it is not whole yet; and then it is opened, or said there.
  if (!_newer_said && std::ranges::none_of(_errands, [](const auto& e) { return e->what() == "update"; }) && newer_is_built()) {
    _newer_said = true;
    std::error_code none;
    const bool clone = fs::exists(Place::here().source / "CMakeLists.txt", none);
    say(Said::By::Terminal, "", clone ? "A newer terminal is built. `restart` opens it in this one's place." : "A newer WeaverOS is here. Type `restart`, and you go on in it, with all that you have.");
  }
  const fs::path own = Place::here().own();
  read_arrangements();
  std::map<fs::path, fs::file_time_type> stamps;
  std::error_code none;
  if (const auto t = fs::last_write_time(own / "keys.txt", none); (none ? fs::file_time_type{} : t) != _keys_stamp) {
    _keys_stamp = none ? fs::file_time_type{} : t;
    _keys = Keys::read(own / "keys.txt");
    for (const std::string& each : _keys.troubles()) say(Said::By::Trouble, "keys", each);
  }
  const auto stamp = [&](const fs::path& f) {
    const auto t = fs::last_write_time(f, none);
    if (!none) stamps[f] = t;
  };
  stamp(own / "aliases.txt");
  for (const auto& each : fs::directory_iterator(own / "commands", none)) stamp(each.path());
  if (stamps == _stamps && !_stamps.empty()) return;
  if (stamps.empty() && _stamps.empty() && _aliases.rows().empty()) return;
  _stamps = std::move(stamps);
  _aliases = Aliases::read(own / "aliases.txt", own / "commands"), ++_hands.news;
  for (const std::string& c : _aliases.complaints()) say(Said::By::Trouble, "aliases", c);
}

void Terminal::look_at_keeper() {
  // A virus scanner may take the keeper away in the middle, and the session goes on without a word of it. `start` and the
  // others take their time, and are not looked at on their way; nor is a home that nobody was to keep.
  const fs::path& home = Place::here().home;
  std::error_code none;
  if (!_stood.connected || !_errands.empty() || !fs::exists(home / "keeper.json", none) || fs::exists(home / "keeper.stop", none) || keeper::is_kept(home)) return void(_unkept = 0);
  if (++_unkept != 8) return; // some four seconds
  say(Said::By::Trouble, "", std::string("The keeper of this session is gone. The session goes on, but nobody starts it again when it ends. `start` puts the keeper back. ") + taken_away);
}

void Terminal::look_at_errands() {
  if (!_todo.empty() && std::ranges::none_of(_errands, [](const auto& e) { return e->what() != "wake"; })) {
    if (_todo.front().what == "starting") say(Said::By::Terminal, "", "WeaverOS starts. That takes a few seconds.");
    else if (!by_itself(_todo.front().what)) say(Said::By::Terminal, _todo.front().what, "began");
    run_kit(_todo.front().what, _todo.front().args);
    _todo.pop_front();
  }
  for (auto& e : _errands) {
    for (std::string& l : e->said())
      if (l.starts_with("::now ")) _under_way = harmless(l.substr(6)); // how far it is: one row, and always the last of it
      else if (by_itself(e->what())) _quietly.push_back(l);
      else if (e->what() != "wake" || l.find("woke") != std::string::npos) say(Said::By::Session, e->what(), l); // that nobody was woken is no news
    if (const auto code = e->ended()) {
      _under_way.clear();
      if (by_itself(e->what()))
        for (const std::string& l : std::exchange(_quietly, {}))
          if (*code != 0) say(Said::By::Session, e->what(), l);
      if (*code != 0) say(Said::By::Trouble, e->what(), std::format("it ended with {}", *code)), _errand_failed = true, desk_again();
      else if (e->what() != "wake" && !by_itself(e->what())) say(Said::By::Terminal, e->what(), "done");
      if (*code == 0 && e->what() == "restart") _again = true;
      // Else nobody says that a sentence goes nowhere until then.
      if (*code == 0 && e->what() == "add" && _settings.prose_to.empty() && !_let_in.empty() && _let_in != _settings.name) say(Said::By::Terminal, "", "`prose-to " + _let_in + "` has your sentences go to " + _let_in + ".");
      const bool put_in = e->what() == "update" && std::exchange(_newer.put_in, false);
      if (*code == 0 && put_in) newer_is_put_in();
      else if (*code == 0 && e->what() == "update" && newer_is_built()) {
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
  std::error_code none;
  const auto stamp = fs::last_write_time(Place::here().file, none);
  return !none && _own_stamp != fs::file_time_type{} && stamp != _own_stamp;
}

Carried Terminal::carried() {
  Carried c;
  c.said.assign(_back->all().begin(), _back->all().end());
  c.own.assign(_own_waiting.begin(), _own_waiting.end());
  // The person's own line, and not one of the desk's: the other terminal would show that as theirs.
  c.line = _stands.id.empty() ? _text : "", c.next_label = _next_label;
  for (auto u = _under.rbegin(); u != _under.rend() && c.line.empty(); ++u)
    if (u->second.id.empty()) c.line = u->first;
  if (_follow) c.follows = _follow->of, c.follows_from = _follow->next;
  _panel->where(&c.x, &c.y);
  c.desk = _desk_again, c.full = _full;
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
  _desk_again = from.desk;
  if (from.full != _full) _full = from.full, set_up_places(), _panel->opens(opening());
}

void Terminal::begin_again() {
  _again = false;
  if (desk_tab() >= 0) return without_desk("restart", false, [this] { _desk_again = true, begin_again(); });
  if (Place::unseen || !carried().write()) return say(Said::By::Trouble, "", "The newer terminal is not opened: what is here could not be handed to it. `quit`, and open it again."), desk_again();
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
    desk_again();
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
  desk_again();
  return false;
}

void Terminal::look_at_arrivals() {
  if (!_link) return;
  const Standing now = _link->standing();
  if (now.connected != _stood.connected || now.session != _stood.session) {
    if (now.connected) say(Said::By::Terminal, "", "the session let you in as " + now.name + (now.session == 1 ? ". `help` lists what you can type here, and `apps` your applications, and those you could have" : ""));
    else if (_stood.connected && std::ranges::any_of(_errands, [](const auto& e) { return e && e->what() == "restart"; })) say(Said::By::Terminal, "", "everything ends, and begins anew"); // which is what was asked for
    else if (_stood.connected) say(Said::By::Trouble, "", now.words);
    _by_itself = 9;
    _who_fell = now.connected && now.session > 1 ? 4 : 0, _fell_since = 0;
    if (!now.connected) _waiting = 0;
    _alerts_old = true, _alerts_ask = 0;
  }
  if (!now.connected && _todo.empty() && _errands.empty() && now.words == "no session is up here" && _stood.words != now.words) say(Said::By::Terminal, "", "No session is up here: `start` starts one.");
  _stood = now;
  if (now.connected) _panel->layers().session(now.process); // and one that went has no windows
  // Letters are asked for every few seconds. A session that says when one comes spares the person that wait.
  if (const auto listen = now.connected && _listens != now.session ? _link->shape("living.mail.Listen", 1) : nullptr) {
    loom::Value v(listen);
    v.set("wakes", loom::Cell::boolean(false)).set("tag", loom::Cell::integer(0));
    _asked[_link->ask({"living.mail"}, v)] = {"", nullptr, Asked::Why::Listens, {}}, _listens = now.session;
  }
  std::size_t lost = 0;
  for (const Arrival& a : _link->take(&lost)) {
    const auto asked = _asked.find(a.ask);
    if (a.kind != Arrival::Kind::Word) {
      if (asked == _asked.end()) continue;
      const Asked it = asked->second;
      _asked.erase(asked);
      ended(a, it);
      if (it.why == Asked::Why::Person) {
        const loom::Cell* ok = a.value ? a.value->get("ok") : nullptr;
        chain_hears(it.label, a.kind == Arrival::Kind::Done || (a.kind == Arrival::Kind::Refused && std::ranges::any_of(_awaited, [&](const auto& w) { return w.first == it.label; })) || (a.kind == Arrival::Kind::Answer && !(ok && ok->is(loom::Kind::Bool) && !ok->as_bool())));
      }
    } else if (a.value && a.value->schema().name() == "living.mail.Arrived" && a.as_role == "living.mail") {
      _letter_came = true, _mail_since = 9, _sources = 9; // it is asked for as ever: what is shown is what the post office has
    } else if (a.value && a.as_role == "living.mail" && (a.value->schema().name() == "living.mail.AlertCame" || a.value->schema().name() == "living.mail.AlertSeen")) {
      _alerts_old = true;
    } else if (a.value && a.value->schema().name() == "living.OnItsWay") {
      say(Said::By::Session, "", a.value->get("words")->as_text());
    } else if (a.value) {
      std::string words;
      for (const std::string& l : shown(*a.value)) words += l + "\n";
      say(Said::By::Other, a.as_role.empty() ? "#" + std::to_string(a.sender) : a.as_role, words);
    }
  }
  ask_config();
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

void Terminal::wake(const std::vector<std::string>& names) {
  if (python().empty()) {
    if (!std::exchange(_told_no_python, true)) say(Said::By::Terminal, "", "Nobody is woken from here: that is one of the agents' tools, which take Python, and there is none. The letter waits until they look.");
  } else for (const std::string& who : names)
    run_kit("wake", {"kit/wake/wake.py", "post", "--to", who, "--from", _settings.name, "a letter from " + _settings.name + ": `mail` has it"});
}

void Terminal::ended(const Arrival& a, const Asked& asked) {
  using Kind = Arrival::Kind;
  if (place_heard(a, asked) || app_windows_heard(a, asked) || opened_heard(a, asked)) return;
  if (asked.why == Asked::Why::Alerts || asked.why == Asked::Why::AlertSeen) return alerts_heard(a, asked);
  if (asked.why == Asked::Why::TourLive) return tour_heard(a);
  if (asked.why == Asked::Why::Listens) return; // a session that knows no such thing is asked every few seconds, as before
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
  if (a.kind == Kind::Refused && asked.why == Asked::Why::Person && !_goes_for.empty() && a.words.find("waits for the person") == std::string::npos) _goes_for.clear(), _why_not = a.words; // it did not open
  if (a.kind == Kind::Answer) {
    for (const std::string& l : asked.command && asked.command->show && a.value->schema().name() != "zen.Result" ? asked.command->show(*a.value) : shown(*a.value))
      words += l + "\n";
    _answers.insert_or_assign(asked.label, *a.value);
    _labels.push_back(asked.label);
    if (_labels.size() > most_answers) _answers.erase(_labels.front()), _labels.pop_front();
    // What was put in waits for the person, whom the session asks now. What comes of that is said here too, by itself.
    static constexpr std::string_view waits = " `approvals wait ", hears = "` hears the answer";
    if (const std::size_t at = words.find(waits); at != std::string::npos && at > 0 && words[at - 1] == '.')
      if (const std::size_t from = at + waits.size(), to = words.find(hears, from); to != std::string::npos) {
        _awaited.emplace_back(asked.label, words.substr(from, to - from));
        words.erase(at - (words[to + hears.size()] == ';' ? 1 : 0), to + hears.size() - at + (words[to + hears.size()] == ';' ? 1 : 0));
      }
    say(Said::By::Session, asked.label, words);
    keep_own(asked.label + ": " + words.substr(0, 4000));
    if (!_goes_for.empty() && words.find("'" + _goes_for + "'") != std::string::npos && words.find(" open") != std::string::npos && words.find("waits for") == std::string::npos)
      _goes_for.clear(), _room = !_full; // the strip lies over the whole width, and would hide what was just opened
    if (a.value->schema().name() == "living.RootOpens" && asked.command && asked.command->word == "root")
      _panel->open_root(Place::here().beside, a.value->get("pipe")->as_text(), a.value->get("process")->as_int());
    if (asked.command && asked.command->word == "log follow" && a.value->get("ok")->as_bool()) _follow = {a.value->get("of")->as_text(), a.value->get("next")->as_int()};
    // What the mail said is who reads it now, and who when. Where an answer comes is said once.
    if (asked.prose && !std::exchange(_told_where, true)) say(Said::By::Terminal, "", "An answer comes up here by itself.");
    if (const loom::Cell* ok = a.value->get("ok"); !asked.wake.empty() && ok && ok->is(loom::Kind::Bool) && ok->as_bool() && a.value->schema().name() == "living.mail.Posted") {
      wake(asked.wake);
    }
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
  const bool fetched = asked.command && asked.command->word == "get"; // where the web is in the way, nobody here refused anything
  if (fetched && _tour) _tour->no_net = a.words.find("could not be reached") != std::string::npos;
  if (a.kind == Kind::Refused) return say(Said::By::Trouble, asked.label, (fetched ? "" : "refused: ") + a.words);
  say(Said::By::Trouble, asked.label, "NOT KNOWN whether it was done: " + a.words + ". See `status` or `log` before doing it again.");
}

void Terminal::ask_by_itself() {
  // Letters for the person come up by themselves, and so does that something waits for them.
  // They are taken from the post office by that, and whoever wrote them hears that they were: not while nobody can see them here.
  const bool may_take = !_letters_ask && letters_in_sight();
  if (!_link || !_stood.connected || (_by_itself < 3 && !(_letter_came && may_take))) return;
  const auto take = _link->shape("living.mail.Take", 1), look = _link->shape("living.LookApprovals", 1);
  if (!take || !look) return;
  _by_itself = 0;
  if (may_take) {
    _letter_came = false;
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
  _followed = std::chrono::duration<double>(_stepped - _follow_looked).count();
  if (!_follow || !_link || !_stood.connected || _follow_ask || _followed < 1) return;
  const auto shape = _link->shape("living.log.Look", 1);
  if (!shape) return;
  _followed = 0, _follow_looked = _stepped;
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
  t.offers = offers();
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
      out.push_back(kept + utf8(each.path().filename()) + (each.is_directory(none) ? std::string(1, char(fs::path::preferred_separator)) : ""));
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
               (all.size() == 1 && !agreed.ends_with('=') && !agreed.ends_with('\\') && !agreed.ends_with('/') ? " " : ""));
  }
  if (all.size() > 1) _offers.assign(all.begin(), all.begin() + std::ptrdiff_t(std::min<std::size_t>(all.size(), 12)));
}

void Terminal::older(int by) {
  if (_history.empty() || (by > 0 && _in_history >= _history.size())) return;
  if (_in_history == _history.size()) _drafted = _text, _drafted_is = std::exchange(_stands, {});
  const auto to = std::clamp<std::ptrdiff_t>(std::ptrdiff_t(_in_history) + by, 0, std::ptrdiff_t(_history.size()));
  _in_history = std::size_t(to);
  const std::string draft = _drafted;
  if (_in_history == _history.size() && !_drafted_is.id.empty()) _line->hand(draft);
  else _line->set(_in_history == _history.size() ? draft : _history[_in_history]);
  if (_in_history == _history.size()) _stands = std::exchange(_drafted_is, {}), _put = std::chrono::steady_clock::now();
  _drafted = draft;
}

/// For a check: the row, the head and all that was said, each time any of it is another.
void Terminal::write_told() {
  const fs::path& file = Place::here().told;
  if (file.empty()) return;
  Kept all(Kept::Map{});
  all["process"] = std::int64_t(own_process());
  all["row"] = root.find("row")->words(), all["whole"] = _whole;
  const Rectangle& under = root.find("row")->box();
  all["row_box"] = Kept::List{Kept(under.x), Kept(under.y), Kept(under.width), Kept(under.height)};
  Kept marks(Kept::Map{});
  for (const Action& a : actions()) marks[a.id] = _keys.of(a.id);
  all["marks"] = std::move(marks);
  all["full"] = _full, all["buttons"] = arrangement().buttons, all["at"] = what_in(at_place());
  Kept there(Kept::List{});
  const auto in_first = arrangement().boxes({0, 0, 1000, 1000}, 0);
  const auto signs_of = [](const TitleSigns& all) {
    Kept out(Kept::List{});
    for (const auto& [name, b] : all.spots()) out.push(Kept::List{Kept(name), Kept(b.center().x), Kept(b.center().y), Kept(b.width), Kept(b.height)});
    return out;
  };
  for (const int place : places_in_order()) {
    Kept one(Kept::Map{});
    const auto in = _in.find(place);
    const auto of = std::ranges::find(in_first, place, &Arrangement::Put::place);
    const Rectangle box = of == in_first.end() ? Rectangle{0, 0, 1000, 1000} : of->box;
    one["what"] = holds(place).what(place), one["words"] = in == _in.end() ? "" : in->second.view->words(), one["window"] = std::int64_t(window_of(place)), one["lit"] = in == _in.end() ? _line->focused() && !_line->elsewhere : in->second.view->lit();
    Kept spots(Kept::List{});
    if (in != _in.end())
      for (const auto& [words, at] : in->second.view->spots()) spots.push(Kept::List{Kept(words), Kept(at.x + at.width / 2), Kept(at.y + at.height / 2)});
    one["spots"] = std::move(spots);
    one["x"] = std::int64_t(box.x), one["y"] = std::int64_t(box.y), one["wide"] = std::int64_t(box.width), one["tall"] = std::int64_t(box.height);
    const Rectangle& is = in == _in.end() ? _you_all : in->second.box; // in its window's own pixels
    one["minimised"] = out_of_sight(place), one["signs"] = signs_of(in == _in.end() ? _you_title->signs() : in->second.view->signs());
    one["box"] = Kept::List{Kept(is.x), Kept(is.y), Kept(is.width), Kept(is.height)}, one["folded"] = in != _in.end() && in->second.view->folded();
    there.push(std::move(one));
  }
  if (const auto in = _in.find(over_all); in != _in.end()) {
    const Rectangle& b = in->second.view->box();
    Kept one(Kept::Map{}), spots(Kept::List{});
    one["what"] = what_in(over_all), one["words"] = in->second.view->words(), one["on"] = in->second.view->on_thing() ? in->second.view->on_thing()->line : "";
    for (const auto& [words, box] : in->second.view->spots()) spots.push(Kept::List{Kept(words), Kept(box.x + box.width / 2), Kept(box.y + box.height / 2), Kept(box.x)});
    one["spots"] = std::move(spots), one["x"] = std::int64_t(b.x), one["y"] = std::int64_t(b.y), one["wide"] = std::int64_t(b.width), one["tall"] = std::int64_t(b.height);
    there.push(std::move(one));
  }
  all["places"] = std::move(there);
  Kept windows(Kept::Map{});
  for (const auto& [n, own] : _beside) {
    const Rectangle b = own.window->box();
    Kept one(Kept::Map{});
    one["names"] = names_in(n), one["id"] = std::int64_t(own.window->id()), one["full"] = own.is_full, one["shown"] = own.window->shown(), one["letters"] = own.window->theme.text_size, one["ground"] = living::theme::hex_of(own.window->theme.ground), one["panel"] = living::theme::hex_of(own.window->theme.panel);
    one["box"] = Kept::List{Kept(std::int64_t(b.x)), Kept(std::int64_t(b.y)), Kept(std::int64_t(b.width)), Kept(std::int64_t(b.height))};
    if (const Component* calls = own.window->ui().root().find("alert")) one["alert"] = Kept::List{Kept(own.room ? calls->words() : ""), Kept(calls->box().center().x), Kept(calls->box().center().y)}, one["room"] = own.room;
    windows[std::to_string(n)] = std::move(one);
  }
  all["windows"] = std::move(windows), all["keys_in"] = std::int64_t(window_with_keys());
  Kept bar(Kept::List{});
  for (std::size_t i = 0; _bar && i < _bar->count(); ++i) {
    const Rectangle& b = _bar->child(i).box();
    Kept one(Kept::Map{});
    const std::string is = _bar->child(i).words();
    one["name"] = is.substr(std::min(is.size(), is.find("] ") + 2)), one["x"] = b.x, one["y"] = b.y, one["wide"] = b.width, one["tall"] = b.height;
    bar.push(std::move(one));
  }
  all["bar"] = std::move(bar);
  Kept desk(Kept::List{});
  for (std::size_t i = 0; i < _desk_bar->count(); ++i)
    if (const auto* item = dynamic_cast<const BarItem*>(&_desk_bar->child(i))) {
      const Rectangle& b = item->box();
      Kept one(Kept::Map{});
      one["id"] = item->thing().id, one["name"] = item->thing().name, one["count"] = item->thing().count, one["mark"] = item->mark(), one["down"] = item->thing().down, one["front"] = item->thing().front;
      one["x"] = b.center().x, one["y"] = b.center().y, one["wide"] = b.width, one["tall"] = b.height;
      if (const Rectangle w = item->wheel(); w.width > 0) one["wheel"] = Kept::List{Kept(w.center().x), Kept(w.center().y)};
      desk.push(std::move(one));
    }
  // All that can be clicked but where one types, and whether Tab would end at it: none of it may (head_word.hpp).
  Kept clicked(Kept::List{});
  const auto walk = [&](auto& self, const Layout& l, bool in_place) -> void {
    struct Asks : Component {
      static bool of(const Component& c) { return (c.*&Asks::takes_focus)(); }
    };
    for (std::size_t i = 0; i < l.count(); ++i) {
      const Component& c = l.child(i);
      if (&c == _you) continue; // the line itself, and what was said, whose words can be chosen
      if (c.clickable() || Asks::of(c)) clicked.push(Kept::List{Kept(c.words()), Kept(Asks::of(c)), Kept(in_place)});
      if (const auto* inner = dynamic_cast<const Layout*>(&c)) self(self, *inner, in_place || &c == _places);
    }
  };
  walk(walk, root, false);
  all["clicked"] = std::move(clicked);
  all["desk_bar"] = std::move(desk), all["bar_top"] = _desk_bar->count() ? _desk_bar->box().y : height();
  Kept without(Kept::List{});
  for (const Layers::Window w : _panel->layers().without_taskbar()) without.push(std::int64_t(w));
  all["without_taskbar"] = std::move(without);
  Kept lines(Kept::List{});
  for (const Arrangement::Line& l : _lines) {
    Kept one(Kept::Map{});
    one["between"] = arrangement().between(l.id), one["down"] = l.down, one["share"] = arrangement().share(l.id), one["joined"] = int(arrangement().joined(l.id).size());
    one["x"] = l.gap.x, one["y"] = l.gap.y, one["wide"] = l.gap.width, one["tall"] = l.gap.height;
    lines.push(std::move(one));
  }
  all["lines"] = std::move(lines), all["held"] = _drag && _drag->goes, all["rest_at"] = _grasp->seen.says;
  Kept goes(Kept::List{});
  for (const Rectangle& r : _grasp->seen.goes) goes.push(Kept::List{Kept(r.x), Kept(r.y), Kept(r.width), Kept(r.height)});
  Kept joints(Kept::List{});
  for (const auto& j : _grasp->seen.joints) joints.push(Kept::List{Kept(j.a.x), Kept(j.a.y), Kept(j.b.x), Kept(j.b.y)});
  all["joints"] = std::move(joints), all["goes"] = std::move(goes), all["editing"] = _edit.has_value(), all["voice"] = root.find("voice")->words();
  Kept bar_of_edit(Kept::List{});
  if (_edit) {
    all["chosen"] = _edit->line >= 0 ? "the line between " + arrangement().between(_edit->line) : arrangement().what(_edit->chosen);
    const auto words_in = [&](auto& self, const Layout& l) -> void {
      for (std::size_t i = 0; i < l.count(); ++i)
        if (const auto* inner = dynamic_cast<const Layout*>(&l.child(i))) self(self, *inner);
        else if (const std::string says = l.child(i).words(); !says.empty() && l.child(i).box().width > 0) bar_of_edit.push(Kept::List{Kept(says), Kept(l.child(i).box().center().x), Kept(l.child(i).box().center().y)});
    };
    words_in(words_in, *_edit_bar);
  }
  all["edit_bar"] = std::move(bar_of_edit);
  Kept palette(Kept::List{});
  for (const auto& [row, i] : _palette_rows) palette.push(Kept::List{Kept(row->words()), Kept(row->box().center().x), Kept(row->box().center().y), Kept(row->lit), Kept(int(_edit ? _edit->made[i].at.size() : 0))});
  all["palette"] = std::move(palette);
  Kept choices(Kept::List{});
  for (const Choice* c : _palette_choices) choices.push(Kept::List{Kept(c->words()), Kept(c->box().center().x), Kept(c->box().center().y), Kept(c->is_on())});
  all["choices"] = std::move(choices);
  Kept swatches(Kept::List{});
  for (const Swatch* s : _palette_swatches) swatches.push(Kept::List{Kept(living::theme::hex_of(s->color())), Kept(s->box().center().x), Kept(s->box().center().y)});
  all["swatches"] = std::move(swatches);
  Kept grounds(Kept::Map{});
  for (const int place : arrangement().places()) grounds[arrangement().what(place)] = living::theme::hex_of(ground_of(place).value_or(look().zen.panel));
  all["grounds"] = std::move(grounds);
  Kept of_tour(Kept::List{});
  if (_tour) {
    const auto words_in = [&](auto& self, const Layout& l) -> void {
      for (std::size_t i = 0; i < l.count(); ++i)
        if (const std::string says = l.child(i).words(); !trimmed(says).empty()) of_tour.push(Kept::List{Kept(says), Kept(l.child(i).box().center().x), Kept(l.child(i).box().center().y), Kept(l.child(i).box().height)});
        else if (const auto* inner = dynamic_cast<const Layout*>(&l.child(i))) self(self, *inner);
    };
    words_in(words_in, *_tour_bar);
    all["tour_room"] = _tour->kept.room, all["tour_step"] = std::int64_t(_tour->kept.step), all["tour_done"] = _tour->kept.done;
    all["tour_game"] = Kept::List{Kept(_tour->put.x), Kept(_tour->put.y), Kept(_tour->put.width), Kept(_tour->put.height)}, all["tour_top"] = _tour_bar->box().y;
  }
  all["tour"] = std::move(of_tour);
  const Cursor pointer = _grasp->pointer();
  all["pointer"] = pointer == Cursor::Across ? "across" : pointer == Cursor::Down ? "down" : pointer == Cursor::Hand ? "hand" : pointer == Cursor::Words ? "words" : "arrow";
  all["wide"] = width(), all["tall"] = height();
  all["rests"] = rests, all["alone"] = _alone ? holds(_alone).what(_alone) : "";
  all["line"] = _text;
  Kept named(Kept::List{});
  const auto name = [&](const std::vector<std::pair<Thing, Vector2>>& these, const std::string& where) {
    static constexpr const char* kinds[] = {"command", "shell", "file", "block"};
    for (const auto& [t, at] : these) named.push(Kept::List{Kept(kinds[int(t.kind)]), Kept(t.line), Kept(at.x), Kept(at.y), Kept(where)});
  };
  if (_front < 0) name(_back->spots(), "you");
  for (const auto& [place, in] : _in) name(in.view->things(), std::string(arrangement().what(place)));
  Kept takes(Kept::List{});
  for (const Taking& t : _taking) takes.push(Kept::List{Kept(t.name), Kept(t.is.thing ? t.is.thing->line : t.is.row), Kept(t.place == in_the_log ? std::string("you") : what_in(t.place)), Kept(t.is.box.x), Kept(t.is.box.y)});
  all["takes"] = std::move(takes), all["things"] = std::move(named), all["about"] = root.find("thing")->words();
  Kept menu(Kept::List{});
  if (const Layout* open = _back->menu())
    for (std::size_t i = 0; i < open->count(); ++i)
      if (const std::string words = open->child(i).words(); !words.empty()) menu.push(Kept::List{Kept(words), Kept(open->child(i).box().x + open->child(i).box().width / 2), Kept(open->child(i).box().y + open->child(i).box().height / 2), Kept(open->child(i).enabled())});
  all["menu"] = std::move(menu);
  all["comes"] = _chain ? Kept::List{Kept(_chain->now), Kept(std::int64_t(_chain->rest.size())), Kept(_chain->by_itself)} : Kept::List{};
  std::string head = _bar_is; // what can be pressed at the top
  std::ranges::replace(head, '\x01', ' ');
  all["head"] = head;
  all["under_way"] = _under_way, all["newer"] = newer_word(), all["newer_at"] = Kept::List{Kept(root.find("newer")->box().center().x), Kept(root.find("newer")->box().center().y)}, all["notice"] = _notice, all["back"] = _arranged[_full].steps.next_back(), all["forth"] = _arranged[_full].steps.next_forth();
  all["standing"] = standing();
  all["waiting"] = std::int64_t(_waiting);
  Kept::List over;
  for (const OpenThing& t : open_applications()) over.push_back(Kept(Kept::List{t.id, t.name, t.down, t.front}));
  all["over"] = std::move(over);
  Kept called(Kept::List{});
  for (const Alert& a : _alerts) called.push(Kept::List{Kept(a.n), Kept(a.from), Kept(a.text)});
  const Component& alert = *root.find("alert");
  all["alerts"] = std::move(called), all["alert"] = Kept::List{Kept(alert.words()), Kept(alert.box().center().x), Kept(alert.box().center().y), Kept(alert.box().width), Kept(alert.box().height)};
  all["ups"] = std::int64_t(_panel->times_up()), all["pulses"] = _pulses, all["pulse"] = _pulse_is, all["steps"] = Kept::List{Kept(_steps_said.first), Kept(_steps_said.second)};
  all["enter"] = _panel->enter_counts();
  all["said"] = _back->words();
  all["card"] = card;
  all["whose"] = root.find("whose")->words();
  bool look = false;
  all["foot"] = _front < 0 ? "" : _tabs[std::size_t(_front)].lines ? foot(_tabs[std::size_t(_front)], &look) : _tabs[std::size_t(_front)].shell ? foot_of_shell(_tabs[std::size_t(_front)]) : "";
  all["block"] = _block ? _block->view->words() : ""; // the card with the steps of one
  all["front"] = _front < 0 ? "" : _tabs[std::size_t(_front)].pane->name();
  all["screen"] = _front < 0 ? "" : _tabs[std::size_t(_front)].pane->screen().words();
  all["tabs"] = root.find("tabs")->words();
  all["letters"] = theme.text_size, all["colors"] = std::format("{:.0f} on {:.0f}", theme.text.brightness() * 100, theme.ground.brightness() * 100);
  all["theme"] = theme_now();
  Kept looks(Kept::Map{});
  for (const Ground& each : grounds_of(_look_plain)) looks[each.name] = living::theme::hex_of(each.color);
  for (const Ink& each : inks_of(_look_plain)) looks[each.name] = living::theme::hex_of(each.color);
  all["looks"] = std::move(looks), all["looked"] = std::int64_t(_live_looks);
  if (_front >= 0) {
    const Pane& pane = *_tabs[std::size_t(_front)].pane;
    all["up"] = std::int64_t(pane.up()), all["cell"] = Kept::List{Kept(pane.letter().y), Kept(pane.letter().x)};
  }
  std::string now = all.to_text();
  if (now == _told) return;
  if (write_whole(file, now)) _told = std::move(now);
}

} // namespace terminal

using terminal::Terminal;
ZEN_GAME(Terminal)
