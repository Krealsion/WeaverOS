// check-settled: an application that has settings of its own (assets/options.json), for kit/checks/settings.py. It says what each is
// now, and counts, which is how far it has come and no setting. SECOND is a newer version of it, with one more, one of another kind, one that
// means something else by itself, and one that is gone. Two values it cannot bear, though its maker says they fit: a hedgehog at 13, and a
// moment later one at 14. At 15 it closes. At 16 it never stands: it goes one further.
// By its own buttons it has larger letters, and moves the hedgehog again and again. CALLED is what its maker calls the class (renamed.cpp).
#include <zengine.hpp>

#include <cstdlib>
#include <type_traits>

#include <settings.hpp>
using namespace zen;

#ifndef CALLED
#define CALLED Settled
#endif

/// Built firm it is a constant, of which no more can be made.
template <class T> void more(T& value) {
  if constexpr (!std::is_const_v<T>) value += 1;
}

class CALLED : public GameState {
public:
  int count = 0;
  Settings settings;
  ZEN_KEEP(count, settings);

  static Window window() { return {.title = "Settled", .width = 420, .height = 340}; }
  void update(double dt) override {
    if (settings.hedgehog_x == 13 || (settings.hedgehog_x == 14 && (_late += dt) > 0.4)) std::abort();
    if (settings.hedgehog_x == 15) exit();
    if (settings.hedgehog_x == 16) more(settings.hedgehog_x);
#if !SECOND
    if (_restless && (_since += dt) > 5.2) _since = 0, more(settings.hedgehog_y);
#endif
  }
  CALLED() {
    root.padding(16).spacing(6);
#if SECOND
    root.add<Text>([this] { return std::format("second: grows in {}, evening at {}, letters {}, wind {}", settings.grows_in, settings.evening, settings.letters, settings.wind); });
#else
    root.add<Text>([this] { return std::format("grows in {}, evening at {}, letters {}", settings.grows_in, settings.evening, settings.letters); });
    root.add<Text>([this] { return std::format("hedgehog at {} {}, grass {:02x}{:02x}{:02x}", settings.hedgehog_x, settings.hedgehog_y, settings.grass.red, settings.grass.green, settings.grass.blue); });
#endif
    root.add<Text>("Count: {}", &count);
    root.add<Button>("One more").on_click([this] { ++count; });
#if !SECOND
    root.add<Button>("Larger letters").on_click([this] { more(settings.letters); });
    root.add<Button>("Restless").on_click([this] { _restless = !_restless; });
#endif
  }

private:
  double _late = 0, _since = 0;
  bool _restless = false;
};
ZEN_GAME(CALLED)
