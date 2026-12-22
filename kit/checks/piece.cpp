// check-piece: a piece for the checks. It counts, by a button or Space, and what it counts is kept.
// X brings the session down, as a fault in anybody's piece does.

#include <zengine.hpp>
using namespace zen;

class Counter : public GameState {
public:
  int count = 0, best = 0;
  ZEN_KEEP(count);
  ZEN_REMEMBER(best);

  static Window window() { return {.title = "check-piece", .width = 320, .height = 180}; }

  Counter() {
    root.add<Text>("Count: {}", &count).text_size(32).pin(Spot::Middle, {0, -30});
    root.add<Button>("Count one more").pin(Spot::Middle, {0, 40}).on_click([this] { ++count; });
  }
  void update(double) override {
    if (input.pressed(Key::Space)) ++count;
    if (input.pressed(Key::X)) *static_cast<volatile int*>(nullptr) = count;
    best = std::max(best, count);
  }
};

ZEN_GAME(Counter)
