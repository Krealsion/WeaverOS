// check-lively: for kit/checks/live.py. It goes on by itself, and what it keeps is of every kind that a person can change
// while it runs: a ball that is elsewhere at each step, a sum that is worked out anew, a place in a table that it looks up
// without asking whether there is one, one that it falls by only a moment later, one at which it closes, words that nobody but its person is to see,
// and a tree that says of itself what it likes. R has it rest, and G go on. A word on its picture is looked up without asking as
// well, and that is done while it is still being given back what it kept: `shelf`. After B it keeps one that it cannot begin with, and
// T has it fall.
#include <zengine.hpp>
#if __has_include(<zengine/allowed.hpp>)
#define SAYS_WHAT_FITS // its Zengine knows `may(...)`
#endif

#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>
using namespace zen;

enum class Weather { Dry, Wet, Snow };

class Lively : public GameState {
public:
  double ball = 0, speed = 100;
  int count = 3, sum = 6, place = 3, later = 0, leaves = 0;
  std::uint8_t narrow = 5;
  float half = 0.5f;
  bool dry = true;
  Weather weather = Weather::Wet;
  std::string words = "hello", secret = "under the mat";
  Color sky = Color::hex(0x3a7bd5);
  std::vector<int> row{1, 2, 3};
  int kind = 1, most = 9;
  double warm = 20;
  int shelf = 2;
  Kept lies{Kept::Map{}};
  ZEN_KEEP(ball, speed, count, sum, place, later, leaves, narrow, half, dry, weather, words, secret, sky, row, kind, most, warm, shelf, lies);

  static Window window() { return {.title = "check-lively", .width = 320, .height = 180}; }

  Lively() {
    root.add<Text>([this] { return on_shelf(); }).pin(Spot::Top);
    root.add<Text>("Count {}", &count).pin(Spot::Middle, {0, -30});
    root.add<Text>("Row {}", [this] { return row.empty() ? 0 : row.back(); }).pin(Spot::Middle, {0, 0});
#ifdef SAYS_WHAT_FITS
    may("kind").be_one_of({"Daisy", "Tulip", "Poppy"});
    may("warm").be_between(-20, 40);
    may("most").only_be_read();
#endif
    lies["a/b"] = 1, lies["over\nnext"] = 2, lies[std::string("r\xe2\x80\xae") + "count"] = 3, lies["plain"] = 4;
    lies["loud"] = std::string("\x1b[31mred\x1b[0m"), lies["empty"] = Kept{};
    Kept deep = 1;
    for (int i = 0; i < 30; ++i) {
      Kept next(Kept::Map{});
      next["in"] = deep, deep = next;
    }
    lies["deep"] = deep;
    if (Kept::Map* all = lies.map()) all->emplace_back("twice", Kept(5)), all->emplace_back("twice", Kept(6));
  }
  void update(double dt) override {
    if (input.pressed(Key::T)) std::abort();
    if (input.pressed(Key::B)) shelf = 99, _bears = true;
    if (input.pressed(Key::R)) rests = true;
    if (input.pressed(Key::G)) rests = false;
    ball += speed * dt;
    if (ball > 300) ball = 0;
    sum = count * 2;
    if (later && (_late += dt) > 0.4) std::abort();
    if (leaves == 2 && (_late += dt) > 0.4) exit();
  }
  void draw(Graphics& g) override {
    if (place < 0 || place > 4) std::abort(); // as one that reads beside its table
    if (leaves == 1) exit();
    g.fill_circle({ball, 90}, 4 + place, colors::white);
  }

private:
  double _late = 0;
  bool _bears = false;
  std::string on_shelf() const {
    if (!_bears && (shelf < 0 || shelf > 4)) std::abort();
    return "shelf " + std::to_string(shelf);
  }
};

ZEN_GAME(Lively)
