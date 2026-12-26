// check-settled: an application that has settings of its own (assets/options.json), for kit/checks/settings.py. It says what each is
// now, and counts, which is how far it has come and no setting. SECOND is a newer version of it, with one more, one of another kind, one that
// means something else by itself, and one that is gone. Two values it cannot bear, though its maker says they fit: a hedgehog at 13, and a
// moment later one at 14. At 15 it closes.
#include <zengine.hpp>

#include <cstdlib>

#include <settings.hpp>
using namespace zen;

class Settled : public GameState {
public:
  int count = 0;
  Settings settings;
  ZEN_KEEP(count, settings);

  static Window window() { return {.title = "Settled", .width = 420, .height = 260}; }
  void update(double dt) override {
    if (settings.hedgehog_x == 13 || (settings.hedgehog_x == 14 && (_late += dt) > 0.4)) std::abort();
    if (settings.hedgehog_x == 15) exit();
  }
  Settled() {
    root.padding(16).spacing(6);
#if SECOND
    root.add<Text>([this] { return std::format("second: grows in {}, evening at {}, letters {}, wind {}", settings.grows_in, settings.evening, settings.letters, settings.wind); });
#else
    root.add<Text>([this] { return std::format("grows in {}, evening at {}, letters {}", settings.grows_in, settings.evening, settings.letters); });
    root.add<Text>([this] { return std::format("hedgehog at {} {}, grass {:02x}{:02x}{:02x}", settings.hedgehog_x, settings.hedgehog_y, settings.grass.red, settings.grass.green, settings.grass.blue); });
#endif
    root.add<Text>("Count: {}", &count);
    root.add<Button>("One more").on_click([this] { ++count; });
  }

private:
  double _late = 0;
};
ZEN_GAME(Settled)
