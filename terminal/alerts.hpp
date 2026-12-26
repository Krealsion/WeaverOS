#pragma once

// An agent calls: a letter with a mark on it (core/mail) that cannot wait until the person looks for it. Its button stands in the
// row at the top of each window of the terminal, red and pulsing calmly, until that letter was seen. Whose are shown is the
// person's to say: `alerts = ada, grace` in their config.txt. Everybody else's is a letter like any other.

#include <zengine/ui/component.hpp>

#include <chrono>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace terminal {

struct Alert {
  std::int64_t n = 0; ///< the letter's number
  std::string from, text;
  std::chrono::steady_clock::time_point since{}; ///< by this program's own clock
};

/// Whose alerts are shown, in small letters: those that the option names, or, while it names none, whoever plain words go to.
/// `nobody` is nobody.
std::vector<std::string> who_may_call(const std::string& option, const std::string& prose_to);
/// "2 alerts, vision", with each name once; empty: there is none.
std::string calls(const std::vector<Alert>& all);
/// Its words in one row, without a sign that is not seen, and no longer than this many letters.
std::string call_in_a_row(const std::string& text, std::size_t most = 200);

/// From one red to a darker one, and some seconds later back. A window that rests takes a few steps every three seconds, and no
/// others: so the colour changes in these alone, and the pulse wakes nothing.
class Pulse {
public:
  using Clock = std::chrono::steady_clock;
  static constexpr auto each = std::chrono::milliseconds(2500), glides = std::chrono::milliseconds(400);
  static constexpr int pictures = 5; ///< on the way from the one to the other
  void begin(Clock::time_point now) { _from = now - glides, _up = true; } ///< bright, as it comes
  double at(Clock::time_point now); ///< 1: bright; 0: dark
  bool moves(Clock::time_point now) const { return now - _from < glides; }

private:
  Clock::time_point _from{};
  bool _up = false;
};

/// The button: "● 1 alert, vision".
class AlertButton : public zen::Component {
public:
  struct Shows {
    std::function<std::string()> words, key; ///< `key`: before the words, where the row says keys
    std::function<double()> pulse;
    std::function<bool()> buttons;           ///< the others in its row have the height of buttons
    std::function<void()> act;
  };
  explicit AlertButton(Shows shows);
  std::string words() const override { return _shows.words(); }

protected:
  double fit_width(double widest) override;
  double fit_height(double wide) override;
  bool covers() const override { return true; }
  bool takes_focus() const override { return false; }
  zen::Cursor cursor(zen::Vector2) const override { return zen::Cursor::Hand; }
  void draw(zen::Graphics& g) override;

private:
  double before() const; ///< the words
  Shows _shows;
};

} // namespace terminal
