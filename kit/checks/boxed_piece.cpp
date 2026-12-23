// boxed-piece: what kit/checks/boxed.py runs in Loom's box. It shows a picture and words of its own, keeps a count,
// and does on a key what a piece should not: T faults, L never ends, D goes too deep, M wants all the memory there
// is, and O asks for a window with no frame on top of all others.
#include <zengine.hpp>

#include <cstdlib>
#include <string>
#include <vector>
using namespace zen;

class Boxed : public GameState {
public:
  int count = 0;
  ZEN_KEEP(count);
  std::string said = "well";

  static Window window() { return {.title = "Boxed", .width = 320, .height = 200}; }

  Boxed() {
    root.add<Image>("ship.png").pin(Spot::TopLeft);
    root.add<Text>("Count: {}", &count).text_size(24).pin(Spot::Middle, {0, -40});
    root.add<Text>([this] { return said; }).pin(Spot::Middle, {0, 0});
    root.add<Button>("Count one more").pin(Spot::Middle, {0, 50}).on_click([this] { ++count; });
  }
  void update(double) override {
    if (input.pressed(Key::T)) std::abort();
    if (input.pressed(Key::L))
      for (volatile int i = 0;;) i = i + 1;
    if (input.pressed(Key::D)) said = std::to_string(deep(1 << 24));
    if (input.pressed(Key::M)) {
      std::vector<std::vector<char>> held;
      try {
        while (held.size() < 4000) held.emplace_back(1 << 20, 'x');
        said = "all it wanted";
      } catch (const std::bad_alloc&) {
        said = "no more room";
      }
    }
    if (input.pressed(Key::O)) window_ways.frameless = window_ways.on_top = true;
  }

private:
  static int deep(int n) {
    volatile char room[512];
    room[0] = char(n);
    return n == 0 ? room[0] : deep(n - 1) + room[0];
  }
};

ZEN_GAME(Boxed)
