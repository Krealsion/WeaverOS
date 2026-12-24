// check-piece: a piece for the checks. It counts, by a button or Space, and what it counts is kept.
// X brings the session down, as a fault in anybody's piece does. After B it does so as it begins, from its next start on.

#include <zengine.hpp>
using namespace zen;

class Counter : public GameState {
public:
  int count = 0, best = 0;
  bool falls = false;
  ZEN_KEEP(count, falls);
  ZEN_REMEMBER(best);

  static Window window() { return {.title = "check-piece", .width = 320, .height = 180}; }

  Counter() {
    root.add<Text>("Count: {}", &count).text_size(32).pin(Spot::Middle, {0, -30});
    root.add<Button>("Count one more").pin(Spot::Middle, {0, 40}).on_click([this] { ++count; });
  }
  void update(double) override {
    if (input.pressed(Key::Space)) ++count;
    if (input.pressed(Key::B)) falls = _later = true;
    if (input.pressed(Key::X)) *static_cast<volatile int*>(nullptr) = count;
    best = std::max(best, count);
  }
  void draw(Graphics&) override {
    if (falls && !_later) *static_cast<volatile int*>(nullptr) = count;
  }

private:
  bool _later = false;
};

ZEN_GAME(Counter)
