// check-ticks: how many seconds it has been told of. For kit/checks/pace.py, which holds them to the clock on the wall.

#include <zengine.hpp>
using namespace zen;

class Ticks : public GameState {
public:
  static Window window() { return {.title = "check-ticks", .width = 240, .height = 80}; }

  Ticks() { root.add<Text>("Seconds: {:.3f}", &seconds).pin(Spot::Middle); }
  void update(double dt) override { seconds += dt; }

  double seconds = 0;
};

ZEN_GAME(Ticks)
