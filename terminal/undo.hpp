#pragma once

// What a line was before each change of it, so that Ctrl+Z has it back: also what was replaced whole, by a letter typed over all of it,
// by an older line that came in its place, or as it was entered.

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace terminal {

class Undo {
public:
  struct State {
    std::string text;
    std::size_t caret = 0, anchor = 0;
  };
  enum class By { Typing, Erasing, Whole };

  /// Called before each change: the line as it is, and what is about to be done to it. What is typed goes back word by word, and
  /// what is erased letter by letter in one go; anything else is a change of its own.
  void before(const State& now, By by, std::string_view typed = {}) {
    _forth.clear();
    const auto gap = [](char c) { return c == ' ' || c == '\n' || c == '\t'; };
    const bool goes_on = !_back.empty() && by == _by && by != By::Whole && now.caret == now.anchor && now.caret == _at;
    const bool new_word = by == By::Typing && !typed.empty() && !gap(typed.front()) && now.caret > 0 && gap(now.text[now.caret - 1]);
    _by = by;
    if (goes_on && !new_word) return;
    _back.push_back(now), _bytes += now.text.size();
    while (_back.size() > most || (_bytes > most_bytes && _back.size() > 1)) _bytes -= _back.front().text.size(), _back.erase(_back.begin());
  }
  /// And after it: where the caret is now. One that was moved since begins a change of its own.
  void after(std::size_t caret) { _at = caret; }

  /// The line as it was, or, with `forth`, as it was before that was taken back. False when there is no more.
  bool go(bool forth, State& now) {
    std::vector<State>&from = forth ? _forth : _back, &to = forth ? _back : _forth;
    if (from.empty()) return false;
    State was = std::move(from.back());
    from.pop_back();
    to.push_back(std::move(now));
    now = std::move(was);
    _bytes = 0, _by = By::Whole;
    for (const State& s : _back) _bytes += s.text.size();
    return true;
  }
  void forget() { _back.clear(), _forth.clear(), _bytes = 0, _by = By::Whole; }

private:
  static constexpr std::size_t most = 1000, most_bytes = 8 << 20;
  std::vector<State> _back, _forth;
  std::size_t _bytes = 0, _at = 0;
  By _by = By::Whole;
};

} // namespace terminal
