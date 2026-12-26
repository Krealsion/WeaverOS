#include "actions.hpp"
#include "line_words.hpp"

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>

namespace terminal {

using zen::Key;

namespace {
using Where = Action::Where;

std::size_t at_of(std::string_view id) {
  const auto& all = actions();
  return std::size_t(std::ranges::find_if(all, [&](const Action& a) { return id == a.id; }) - all.begin());
}
/// Those of its signs that stand on another key on another keyboard, by a word.
constexpr std::pair<const char*, Key> named[] = {{"plus", Key::Equals}, {"minus", Key::Minus}, {"pageup", Key::PageUp}, {"pagedown", Key::PageDown}, {"up", Key::Up}, {"down", Key::Down}, {"left", Key::Left},
                                                 {"right", Key::Right}, {"enter", Key::Enter}, {"escape", Key::Escape}, {"tab", Key::Tab}, {"space", Key::Space}, {"home", Key::Home}, {"end", Key::End},
                                                 {"backspace", Key::Backspace}, {"delete", Key::Delete}, {"insert", Key::Insert}};
constexpr const char* groups[] = {"Everywhere, also in a program's tab", "At your line", "In a program's tab", "In a place beside it", "The line's own", "With what is named in a letter or an answer: pointed at it says what it is, and a right click has these"};
} // namespace

const std::vector<Action>& actions() {
  static const std::vector<Action> all{
      {"next-tab", "Next tab", "the next tab; you are one of them", "Ctrl+Tab"},
      {"tab-before", "Tab before", "the tab before", "Ctrl+Shift+Tab"},
      {"desk", "Desk", "to your desk, and back", "Ctrl+Shift+D"},
      {"alert", "Alert", "shows what an agent calls you for, the letter whole; its button is red until you saw it", "Ctrl+Shift+A", Where::Anywhere, "notification urgent"},
      {"full", "Full screen", "over the whole screen, with other things beside your line, and back to the strip", "F11", Where::Anywhere, "windows monitor maximize"},
      {"next-screen", "Next screen", "onto the next of your screens", "Shift+F11", Where::Anywhere, "windows monitor"},
      {"buttons", "Buttons", "buttons, or rows with the same marks: there and back", "F2"},
      {"otherwise", "Otherwise?", "asks what you would have otherwise, and keeps it with how it was just then", "F1"},
      {"help", "Help", "help over the whole window: about what stands on your line, or the board of quests; and back", "F3"},
      {"edit", "Make edits", "a click on a place says what it is made of, to colour it; move places, put others in, take them out; and back", "F4", Where::Anywhere, "arrange widgets layout resize drag theme colors"},
      {"split-right", "Split", "another place to the right of this one", "Alt+Shift+Plus", Where::Anywhere, "widgets add panel"},
      {"split-down", "Split below", "another place under this one", "Alt+Shift+Minus"},
      {"to-place", "Go to a place", "to the place with that number, also one that is minimised: Alt+2, Alt+3 and so on", "Alt+1"},
      {"go-left", "Go left", "to the place on the left", "Alt+Left"},
      {"go-right", "Go right", "to the place on the right", "Alt+Right"},
      {"go-up", "Go up", "to the place above", "Alt+Up"},
      {"go-down", "Go down", "to the place below", "Alt+Down"},
      {"line-left", "Line left", "moves the line between two places to the left", "Alt+Shift+Left", Where::Anywhere, "resize narrower wider"},
      {"line-right", "Line right", "and to the right", "Alt+Shift+Right"},
      {"line-up", "Line up", "moves the line between two places up", "Alt+Shift+Up", Where::Anywhere, "resize"},
      {"line-down", "Line down", "and down", "Alt+Shift+Down"},
      {"find", "Find a letter", "the list of your letters, of which only those stay that have the words you type", "Ctrl+F", Where::Anywhere, "search look for mail"},
      {"take", "By a letter", "shows a letter at all that can be clicked just now, and that letter clicks it", "Ctrl+Space", Where::Anywhere, "hints jump keyboard mouse home row"},
      {"row-menu", "What it can do", "all that the row you are on can do, each with its key beside it, and what the place can; the right button on a row has the same", "F10", Where::Anywhere, "menu context right click"},
      {"settings", "Settings", "what can be set of this place, and back", "Alt+Shift+O", Where::Anywhere, "options config"},
      {"minimise", "Minimise", "this place into the bar at the foot, and what is beside it has the room; a click there, or its number, brings it back to just where it was", "Alt+Shift+M", Where::Anywhere, "minimize hide taskbar"},
      {"alone", "Maximise", "this place over the whole window, and back", "Alt+Enter", Where::Anywhere, "maximize zoom"},
      {"own-window", "Own window", "this place in a window of its own, and back to where it was", "Alt+Shift+Enter", Where::Anywhere, "widgets windows monitor detach"},
      {"close-place", "Close it", "closes this place; what is beside it has the room", "Alt+Shift+W", Where::Anywhere, "widgets remove"},
      {"take-back", "Take back", "takes back the last change of how the window is split", "Alt+Shift+Z", Where::Anywhere, "undo revert widgets layout"},
      {"do-again", "Do again", "and does again what was taken back", "Alt+Shift+Y", Where::Anywhere, "redo"},
      {"end-tab", "End it", "ends the program, and all it started", "Ctrl+Shift+W", Where::Tab},
      {"whole-row", "Whole row", "shows the row under the line whole, and the message that goes out by it", "Ctrl+E", Where::You},
      {"plain-words", "As a letter", "makes the line plain words, that go to your agent", "Ctrl+Enter", Where::You},
      {"larger", "Larger", "larger letters, for now", "Ctrl+Plus", Where::You},
      {"smaller", "Smaller", "smaller letters, for now", "Ctrl+Minus", Where::You},
      {"usual-size", "Usual size", "the letters as your file has them", "Ctrl+0", Where::You},
      {"look-back", "Look back", "back through what was said", "PageUp", Where::You},
      {"look-on", "Look on", "and on again", "PageDown", Where::You},
      {"copy", "Copy", "copies what you chose with the mouse", "Ctrl+C", Where::You},
      {"away", "Put away", "puts back what stood on the line, or puts the terminal away", "Escape", Where::You},
      {"enter", "Enter", "does what the row under the line says", "Enter", Where::Line},
      {"new-row", "Another row", "begins another row in the line", "Shift+Enter", Where::Line},
      {"complete", "Complete", "completes the word, or puts a slip right", "Tab", Where::Line},
      {"line-before", "Line before", "a line that you entered before; Down goes on again", "Up", Where::Line},
      {"undo", "Undo", "takes back what was typed over, replaced or entered; Ctrl+Y does it again", "Ctrl+Z", Where::Line},
      {"put-it", "Put it on my line", "a click on a command does that, and runs nothing: Enter does. Ctrl+Z has back what stood there", "", Where::Thing},
      {"run-it", "Run it", "just as it is shown", "", Where::Thing},
      {"see-it", "See it whole, and run it", "a click on a line for a shell, or on a block of lines, does that: all of its steps stand there before `Enter` runs them, one after the other, until one goes wrong", "", Where::Thing},
      {"what-is-it", "What does it do?", "what help has about its word", "", Where::Thing},
      {"name-it", "Make it a word of mine", "begins an alias with it, whose name is yours to write", "", Where::Thing},
      {"key-it", "Make it a key of mine", "the same for a key with Ctrl", "", Where::Thing},
      {"show-it", "Show it", "a click on a file or a folder does that: a page is read here, a picture and a folder are opened", "", Where::Thing},
      {"in-folder", "Open its folder", "with the file chosen in it", "", Where::Thing},
      {"copy-it", "Copy it", "the whole line, or the whole path", "", Where::Thing},
  };
  return all;
}
const Action* action_named(std::string_view id) {
  const std::size_t at = at_of(id);
  return at < actions().size() ? &actions()[at] : nullptr;
}

Chord chord_of(std::string_view words) {
  Chord out;
  const std::string all = small(trimmed(std::string(words)));
  for (std::size_t at = 0; at <= all.size();) {
    const std::size_t end = std::min(all.find('+', at), all.size());
    const std::string part = trimmed(all.substr(at, end - at));
    const bool last = end == all.size();
    at = end + 1;
    if (!last) {
      if (part == "ctrl") out.ctrl = true;
      else if (part == "shift") out.shift = true;
      else if (part == "alt") out.alt = true;
      else return {};
      continue;
    }
    if (part.size() == 1 && part[0] >= 'a' && part[0] <= 'z') out.key = Key(int(Key::A) + part[0] - 'a');
    else if (part == "0") out.key = Key::Num0;
    else if (part.size() == 1 && part[0] >= '1' && part[0] <= '9') out.key = Key(int(Key::Num1) + part[0] - '1');
    else if (part.size() > 1 && part[0] == 'f' && std::ranges::all_of(part.substr(1), [](char c) { return c >= '0' && c <= '9'; })) {
      const int n = std::atoi(part.c_str() + 1);
      if (n < 1 || n > 12) return {};
      out.key = n == 1 ? Key(f1_as) : n == 11 ? Key(f11_as) : n == 12 ? Key(f12_as) : Key(int(Key::F1) + n - 1);
    } else {
      const auto is = std::ranges::find_if(named, [&](const auto& each) { return part == each.first; });
      if (is == std::end(named)) return {};
      out.key = is->second;
    }
  }
  return out;
}

bool Chord::is(const Stroke& s) const {
  if (key == Key::None || s.ctrl != ctrl || s.shift != shift || s.alt != alt) return false;
  const bool plus = key == Key::Equals, minus = key == Key::Minus;
  // Z and Y have each other's place on many a keyboard, and one of them takes back what the other does again.
  const char sign = plus ? '+' : minus ? '-' : key == Key::Z ? 'z' : key == Key::Y ? 'y' : 0;
  if (s.key == (sign && key_of_sign ? key_of_sign(sign, key) : key)) return true;
  return s.key == (plus ? Key::PadPlus : minus ? Key::PadMinus : key == Key::Num0 ? Key::Pad0 : key == Key::Enter ? Key::PadEnter : Key::None) && s.key != Key::None;
}

std::string name_of(const Chord& c) { return std::string(c.ctrl ? "Ctrl+" : "") + (c.alt ? "Alt+" : "") + (c.shift ? "Shift+" : "") + zen::name_of(c.key); }

void Keys::settle() {
  _chords.clear(), _words.clear();
  for (const Action& a : actions()) {
    _words.emplace_back(a.keys);
    _chords.emplace_back();
    for (std::size_t at = 0; at <= _words.back().size();) {
      const std::size_t end = std::min(_words.back().find(',', at), _words.back().size());
      if (const Chord c = chord_of(_words.back().substr(at, end - at)); c.key != Key::None) _chords.back().push_back(c);
      at = end + 1;
    }
  }
}

KeyForLine Keys::for_line(const std::string& key) const {
  const Chord c = chord_of(key);
  if (c.key == Key::None) return {"", "'" + harmless(key) + "' is no key that is known here", ""};
  const std::string name = name_of(c);
  if (!c.ctrl || c.alt) return {"", "a key for a line begins with Ctrl, and may have Shift too: " + name + " is none of these", ""};
  for (const auto& [mine, does] : {std::pair{Key::A, "chooses all of the line"}, {Key::C, "copies"}, {Key::V, "pastes"}, {Key::X, "cuts"}, {Key::Y, "does again what was taken back"}, {Key::Z, "takes back"}})
    if (c.key == mine && !c.shift) return {"", name + " " + does + " here, as everywhere", ""};
  for (std::size_t i = 0; i < _chords.size(); ++i)
    if (std::ranges::find(_chords[i], c) != _chords[i].end()) return {name, "", "at the line that key is `" + std::string(actions()[i].name) + "` until then"};
  return {name, "", ""};
}

Keys Keys::from(const std::string& text) {
  Keys out;
  std::size_t row = 0;
  for (std::size_t at = 0; at < text.size();) {
    const std::size_t end = std::min(text.find('\n', at), text.size());
    std::string words = trimmed(text.substr(at, end - at));
    at = end + 1, ++row;
    if (words.starts_with("\xef\xbb\xbf")) words.erase(0, 3);
    if (words.empty() || words[0] == '#') continue;
    const auto wrong = [&](const std::string& why) { out._troubles.push_back(std::format("keys.txt, row {}: `{}`: {}", row, harmless(words), why)); };
    const std::size_t eq = words.find('=');
    if (eq == std::string::npos) {
      wrong("it is not `action = key`");
      continue;
    }
    const std::string id = small(trimmed(words.substr(0, eq))), keys = trimmed(words.substr(eq + 1));
    const std::size_t which = at_of(id);
    if (which == actions().size()) {
      wrong("there is no action called that. `keys` lists them");
      continue;
    }
    if (actions()[which].where == Where::Line) {
      wrong("that key is the line's own, and stays");
      continue;
    }
    if (actions()[which].where == Where::Thing) {
      wrong("that is done by the mouse, and has no key yet");
      continue;
    }
    std::vector<Chord> chords;
    bool good = true;
    for (std::size_t from = 0; good && !keys.empty() && small(keys) != "none" && from <= keys.size();) {
      const std::size_t comma = std::min(keys.find(',', from), keys.size());
      const Chord c = chord_of(keys.substr(from, comma - from));
      good = c.key != Key::None, chords.push_back(c), from = comma + 1;
    }
    if (!good) {
      wrong("that is no key: Ctrl, Alt or Shift with a letter, a digit, F1 to F12, Plus, Minus, an arrow, PageUp and the like, or `none`. " + out._words[which] + " counts meanwhile");
      continue;
    }
    // One key does one thing where both could be meant.
    std::string other;
    for (std::size_t i = 0; i < actions().size() && other.empty(); ++i)
      for (const Chord& c : chords)
        if (i != which && (actions()[i].where == actions()[which].where || actions()[i].where == Where::Anywhere || actions()[which].where == Where::Anywhere || actions()[i].where == Where::Line) &&
            std::ranges::find(out._chords[i], c) != out._chords[i].end())
          other = actions()[i].id;
    if (!other.empty()) {
      wrong("that key is `" + other + "` already. Give that another first, in a row above this one");
      continue;
    }
    out._chords[which] = std::move(chords), out._words[which] = small(keys) == "none" ? "" : keys;
  }
  return out;
}

Keys Keys::read(const std::filesystem::path& file) {
  std::ifstream in(file, std::ios::binary);
  return in ? from(std::string(std::istreambuf_iterator<char>(in), {})) : Keys();
}

const std::vector<Chord>& Keys::chords(std::string_view id) const {
  static const std::vector<Chord> none;
  const std::size_t at = at_of(id);
  return at < _chords.size() ? _chords[at] : none;
}
bool Keys::pressed(std::string_view id, const std::vector<Stroke>& strokes, bool in_tab) const {
  std::vector<Chord> mine = chords(id);
  if (in_tab) {
    std::erase_if(mine, [](const Chord& c) { return !c.ctrl && !c.alt && c.shift; });
    for (Chord& c : mine)
      if (!c.ctrl && !c.alt) c.ctrl = c.shift = true;
  }
  return std::ranges::any_of(strokes, [&](const Stroke& s) { return !s.again && std::ranges::any_of(mine, [&](const Chord& c) { return c.is(s); }); });
}
bool Keys::wants(const Stroke& s) const {
  if (const auto& to = chords("to-place"); !to.empty() && s.key >= Key::Num1 && s.key <= Key::Num9) { // each of the digits, and not the first alone
    Chord c = to.front();
    if (c.key = s.key; c.is(s)) return true;
  }
  for (std::size_t i = 0; i < _chords.size(); ++i)
    if (const Where w = actions()[i].where; (w == Where::Anywhere || w == Where::You) && std::ranges::any_of(_chords[i], [&](const Chord& c) { return c.is(s); })) return true;
  return false;
}
std::string Keys::of(std::string_view id, bool in_tab) const {
  const std::size_t at = at_of(id);
  if (at >= _words.size() || _chords[at].empty()) return {};
  const Chord& c = _chords[at].front();
  const std::string words = trimmed(_words[at].substr(0, _words[at].find(',')));
  return !in_tab || c.ctrl || c.alt ? words : c.shift ? std::string{} : "Ctrl+Shift+" + words;
}

std::string Keys::shown() const {
  std::string out;
  std::size_t widest = 0;
  for (const std::string& w : _words) widest = std::max(widest, w.size());
  for (int g = 0; g < int(std::size(groups)); ++g) {
    std::string rows;
    for (std::size_t i = 0; i < actions().size(); ++i)
      if (int(actions()[i].where) == g) rows += std::format("  {:<{}}  {:<14} {}\n", actions()[i].where == Where::Thing ? "" : _words[i].empty() ? "(no key)" : _words[i], std::max<std::size_t>(widest, 8), actions()[i].id, actions()[i].says);
    if (!rows.empty()) out += std::string(out.empty() ? "" : "\n") + groups[g] + "\n" + rows;
  }
  return out + "\nThe word in the middle is what keys.txt calls it: `keys open`, and there `desk = Ctrl+Shift+Q`.";
}

std::string Keys::made() {
  std::string out = "# Your keys. A row with a # in front of it does nothing, and shows what counts. Take the # away and write another key.\n"
                    "# Ctrl, Alt or Shift, and a letter, a digit, F1 to F12, Plus, Minus, Left, Right, Up, Down, PageUp, PageDown, Space.\n"
                    "# Two keys with a comma between them both do it; `none` takes the key away. It counts as soon as you save.\n";
  for (const Action& a : actions())
    if (a.where != Where::Line && a.where != Where::Thing) out += std::format("\n# {}\n#{} = {}\n", a.says, a.id, a.keys);
  return out;
}

} // namespace terminal
