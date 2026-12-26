// check-settled: an application that has settings of its own (assets/options.json), for kit/checks/settings.py. It says what each is
// now, and counts, which is how far it has come and no setting.
#include <zengine.hpp>

#include <settings.hpp>
using namespace zen;

class Settled : public GameState {
public:
  int count = 0;
  Settings settings;
  ZEN_KEEP(count, settings);

  static Window window() { return {.title = "Settled", .width = 420, .height = 260}; }
  Settled() {
    root.padding(16).spacing(6);
    root.add<Text>([this] { return std::format("grows in {}, evening at {}, letters {}", settings.grows_in, settings.evening, settings.letters); });
    root.add<Text>([this] { return std::format("hedgehog at {} {}, grass {:02x}{:02x}{:02x}", settings.hedgehog_x, settings.hedgehog_y, settings.grass.red, settings.grass.green, settings.grass.blue); });
    root.add<Text>("Count: {}", &count);
    root.add<Button>("One more").on_click([this] { ++count; });
  }
};
ZEN_GAME(Settled)
