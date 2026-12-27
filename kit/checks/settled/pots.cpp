// check-settled-pots: another program under the name of check-settled, with settings of its own (pots/options.json), of which one is called as one
// of the other's is. The very same code beside the settings of check-settled, and eight more, is that one, written anew by its maker: check-settled-anew.
#include <zengine.hpp>

#include <settings.hpp>
using namespace zen;

class Pots : public GameState {
public:
  int thrown = 0;
  Settings settings;
  ZEN_KEEP(thrown, settings);
  static Window window() { return {.title = "Pots", .width = 420, .height = 200}; }
  Pots() {
    root.padding(16).spacing(6);
    root.add<Text>([this] { return std::format("{} pots, letters {}", thrown, settings.letters); });
    root.add<Button>("Throw one").on_click([this] { ++thrown; });
#ifdef HEARS
    hear<msg::Note>([](const msg::Note&) {}); // so that it does not come in place, but as another weave
#endif
  }
};
#ifdef HEARS
ZEN_GAME(Pots, Hears<msg::Note>, Says<>)
#else
ZEN_GAME(Pots)
#endif
