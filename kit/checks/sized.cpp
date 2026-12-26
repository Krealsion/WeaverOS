// check-sized: how large it is, in how many sizes it was drawn, and how long it once stood still. For kit/checks/below.py, which
// moves its window and makes it another size as a hand does.

#include <zengine.hpp>

#include <chrono>
#include <utility>
using namespace zen;

class Sized : public GameState {
public:
  static Window window() { return {.title = "check-sized", .width = 420, .height = 260, .scaled = false}; }

  Sized() {
    root.add<Text>("Seconds: {:.3f}", &seconds).pin(Spot::Middle, {0, -60});
    root.add<Text>("Wide: {:.0f}", &wide).pin(Spot::Middle, {0, -20});
    root.add<Text>("Sizes: {}", &sizes).pin(Spot::Middle, {0, 20});
    root.add<Text>("Still: {:.0f}", &still).pin(Spot::Middle, {0, 60});
  }
  void update(double dt) override {
    const auto now = std::chrono::steady_clock::now();
    if (seconds > 0) still = std::max(still, std::chrono::duration<double, std::milli>(now - _last).count());
    _last = now, seconds += dt;
    wide = width();
    if (input.pressed(Key::Space)) still = 0, sizes = 0; // from here on
  }
  void draw(Graphics&) override {
    if (std::exchange(_drawn, width()) != width()) ++sizes;
  }

  double seconds = 0, wide = 0, still = 0;
  int sizes = 0;

private:
  double _drawn = 0;
  std::chrono::steady_clock::time_point _last{};
};

ZEN_GAME(Sized)
