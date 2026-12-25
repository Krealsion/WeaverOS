#include "program_window.hpp"
#include "keys.hpp"
#include "line_words.hpp"
#include "place.hpp"
#include "terminal.hpp"
#include "themes.hpp"

#include <algorithm>
#include <cstdlib>
#include <format>
#include <string_view>

namespace terminal {

using namespace zen;

/// The helper that gets what is wanted from outside (kit/needs). It takes no Python, as that is one of the things it gets.
static Found needs(const std::vector<Word>& words, const std::string& rest) {
  const Place& place = Place::here();
  constexpr std::string_view what_for[] = {"run", "agents", "git", "applications", "native", "build"}; // as needs.json has them
  for (std::size_t i = 1; i < words.size(); ++i) // "needs more work" is no wish for it
    if (const std::string& w = words[i].text; !w.starts_with("--") && !words[i - 1].text.starts_with("--") && std::ranges::find(what_for, w) == std::end(what_for))
      return {{}, "'" + w + "' is nothing that WeaverOS wants something for: it is `needs applications`, `agents`, `git`, `native` or `build`", "needs"};
  return find_program(std::format(
#if defined(_WIN32)
                          "powershell -NoLogo -NoProfile -ExecutionPolicy Bypass -File \"{}\"{}", detail::utf8(place.source / "kit" / "needs" / "needs.ps1"),
#else
                          "sh \"{}\"{}", detail::utf8(place.source / "kit" / "needs" / "needs.sh"),
#endif
                          rest), place.programs);
}

Found program_of(const std::string& command) {
  const Place& place = Place::here();
  const std::vector<Word> words = words_of(command);
  if (place.told.empty()) renew_path(); // `needs` may have brought what this wants a moment ago; a check has a PATH of its own
  if (!words.empty() && words[0].text == "needs") return needs(words, command.substr(words[0].end));
  if (words.empty() || !opens_in_a_tab(words[0].text)) return find_program(command, place.programs);
  if (words[0].text != "logs") { // the git windows
    if (python().empty()) return {{}, "`" + words[0].text + "` is one of the tools that take Python, and there is none here", "needs git"};
    Found found = find_program(std::format("{} -B \"{}\" {}", detail::utf8(python().stem()), detail::utf8(place.source / "kit" / "git" / "repos.py"), command.substr(words[0].begin)), place.programs);
    if (found.line.empty()) found.right.clear();
    return found;
  }
  const std::string name = Settings::read(place.own() / "settings.json").name;
  if (name.empty()) return {{}, "you have no name here yet, and a log is somebody's", "call-me <name>"};
  if (python().empty()) return {{}, "`logs` is one of the tools that take Python, and there is none here. `log`, `log find` and `log follow` take none", "log"};
  Found found = find_program(std::format("{} -B \"{}\" --home \"{}\" --as {}{}", detail::utf8(python().stem()), detail::utf8(place.source / "kit" / "log" / "logs.py"), detail::utf8(place.home), name,
                                         command.substr(words[0].end)), place.programs);
  if (found.line.empty()) found.right.clear();
  return found;
}

Window ProgramWindow::window() {
  // The program's words are not the window's name: it says which program was started, and by what.
  const living::Options said = living::Options::read(Place::here().options(), Place::set);
  letters_larger = double(said.whole("letters")) / 16;
  const double k = larger();
  return {.title = "WeaverOS: " + harmless(command), .width = int(1000 * k * std::min(1.5, letters_larger)), .height = int(640 * k * std::min(1.5, letters_larger)), .scaled = false};
}

ProgramWindow::ProgramWindow() {
  rests = true; // the program's thread wakes it
  const Place& place = Place::here();
  wear(Themes(place.data / "themes").read(living::Options::read(place.options(), Place::set).words("colors")).look), theme = look().zen;
  if (!place.told.empty()) _tried = std::make_unique<Panel>(place.data / std::format("program {}", static_cast<const void*>(this)), "", true);
  const Found found = program_of(command);
  if (found.line.empty()) _wrong = found.wrong + (found.right.empty() ? "" : ". " + found.right);
  else _pane = std::make_unique<Pane>(command, found.line, place.programs, [w = waker()] { w.wake(); });
}

Rectangle ProgramWindow::area() const { return {6, 6, std::max(40.0, width() - 12), std::max(40.0, height() - 34 * _larger)}; }

void ProgramWindow::update(double dt) {
  if (const double now = drawn_larger(); now != _larger) _size *= now / _larger, _larger = now;
  if (_pane) {
    // Larger and smaller letters, as everywhere.
    if (input.ctrl() && !input.alt() && !input.shift() && input.wheel().y != 0) _size = std::clamp(_size + input.wheel().y * _larger, 8.0 * _larger, 40.0 * _larger);
    _pane->place(area(), _size);
    if (!_pane->ended()) _pane->hears(input);
    clip(*_pane);
    caret_is_at(_pane->caret());
    _pane->update(dt);
  }
  if ((!_pane || _pane->ended()) && (input.pressed(Key::Enter) || input.pressed(Key::Escape))) exit();
  write_told();
}

void ProgramWindow::draw(Graphics& g) {
  if (_pane) _pane->draw(g, true);
  const double k = _larger, y = height() - 23 * k, size = 15 * k;
  if (!_pane) g.draw_text(_wrong + ".  Enter closes this.", Rectangle{12, 12, width() - 24, height() - 60}, 18 * k, theme.danger, Align::Start);
  else if (const auto code = _pane->ended())
    g.draw_text(std::format("{} has ended with {}.  Enter closes this window.", _pane->name(), std::int64_t(*code)), {10, y}, size, *code == 0 ? theme.accent : theme.danger);
  else g.draw_text(std::format("{}   \xc2\xb7   Ctrl+Shift+C copies, Ctrl+{}V pastes, Shift+PageUp goes back{}", harmless(_pane->command()), as_on_linux ? "Shift+" : "", _pane->up() ? "   \xc2\xb7   looking back" : ""), {10, y}, size, theme.faint);
}

void ProgramWindow::write_told() {
  if (Place::here().told.empty()) return;
  Kept all(Kept::Map{});
  all["screen"] = _pane ? _pane->screen().words() : "", all["wrong"] = _wrong;
  all["ended"] = _pane && _pane->ended() ? std::int64_t(*_pane->ended()) : std::int64_t(-1);
  std::string now = all.to_text();
  if (now != _told && write_whole(Place::here().told, now)) _told = std::move(now);
}

} // namespace terminal

loom::WeaveId mount_program_window(loom::Switchboard& bus) { return zen::mount_stage<zen::Stage<terminal::ProgramWindow>>(bus, zen::role::game); }
