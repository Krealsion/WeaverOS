// boxed-piece: what kit/checks/boxed.py runs in Loom's box. It shows a picture and words of its own, keeps a count,
// and does on a key what a piece should not: T faults, L never ends, D goes too deep, M wants all the memory there
// is, and O asks for a window with no frame on top of all others. What it asks the session for is no better: W shows a
// picture from outside of its folder, C puts words on the clipboard, S saves more than fits, N writes a thousand notes,
// F plays a thousand sounds at once, R says what is in secret.txt and B what is in deeper/secret.txt, P draws what
// cannot be drawn, and H leaves nobody else any time. Q is a piece that has much to do, and means well, and Y one that has
// some to do, as a game of any size has: a PC with nothing else to do keeps up with it. U ends it, as its own "Exit" does. For
// kit/checks/files.py, which runs it native too, K plays a sound of its own, I has it rest, and E breaks it down.
// It says what the clock on the wall says, and, once it rests, how many updates it takes all the same. After Z it
// faults in the step in which it is told the next minute.
#include <zengine.hpp>

#include <cstdlib>
#include <format>
#include <optional>
#include <string>
#include <vector>
using namespace zen;

struct Copier : Component {
  void copy() { ui()->copy("what nobody copied"); }
  std::string read(const std::string& name) { return ui()->assets()->read(name).value_or("there is no " + name); }
};

class Boxed : public GameState {
public:
  int count = 0;
  std::string much;
  int minutes = 0; ///< the updates it took while it rested
  ZEN_KEEP(count, much, since, minutes);
  std::string said = "well", shown;
  std::string since; // as it started
  std::optional<std::chrono::sys_time<std::chrono::minutes>> falls_at;
  int heavy = 0, busy = 0;
  bool absurd = false;

  static Window window() { return {.title = "Boxed", .width = 320, .height = 200}; }

  Boxed() {
    root.add<Image>("ship.png").pin(Spot::TopLeft);
    root.add<Text>("Count: {}", &count).text_size(24).pin(Spot::Middle, {0, -40});
    root.add<Text>([this] { return said; }).pin(Spot::Middle, {0, 0});
    root.add<Button>("Count one more").pin(Spot::Middle, {0, 50}).on_click([this] { ++count; });
    root.add<Text>([this] { return std::format("{:%F %H:%M}", wall_clock.here()); }).pin(Spot::Bottom, {0, -4});
    root.add<Text>([this] { return since; }).pin(Spot::Top, {0, 4});
    root.add<Text>([this] { return std::format("rested {}", minutes); }).pin(Spot::BottomLeft, {4, -4}).shown_when([this] { return minutes > 0; });
  }
  void start() override { since = std::format("since {:%H:%M}", wall_clock.here()); }
  void update(double) override {
    if (rests && time() > 0) ++minutes;
    if (input.pressed(Key::T)) std::abort();
    if (input.pressed(Key::U)) exit();
    if (input.pressed(Key::Z)) falls_at = wall_clock.utc();
    if (falls_at && wall_clock.utc() != *falls_at) std::abort();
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
    if (input.pressed(Key::W)) shown = "../outside.png";
    if (input.pressed(Key::G)) shown = "ship.png";
    if (input.pressed(Key::C)) _copier->copy();
    if (input.pressed(Key::S)) _saves = 20;
    if (input.pressed(Key::R)) said = _copier->read("secret.txt");
    if (input.pressed(Key::B)) said = _copier->read("deeper/secret.txt");
    much = _saves > 0 ? std::string(1 << 18, 'x') : "";
    if (_saves > 0) save_game(std::to_string(_saves--));
    if (input.pressed(Key::N))
      for (int i = 0; i < 250; ++i) log("a word, and another: {}", i);
    if (input.pressed(Key::F))
      for (int i = 0; i < 1000; ++i) play(Tone{});
    if (input.pressed(Key::K)) play("bell.wav");
    if (input.pressed(Key::I)) rests = true;
    if (input.pressed(Key::E)) throw std::runtime_error("it broke");
    if (input.pressed(Key::P)) absurd = !absurd;
    if (input.pressed(Key::H)) heavy = 28; // nearly as much as the box lets it do in a step
    if (input.pressed(Key::Q)) busy = busy ? 0 : 7; // 140 of the 200 million steps it may take
    if (input.pressed(Key::Y)) busy = busy ? 0 : 2;
    for (volatile int i = 0; i < busy * 2'000'000;) i = i + 1; // quick ones
    for (volatile int i = 0; i < heavy * 4'000; i = i + 1) {   // and slow ones
      try {
        if (i >= 0) throw std::to_string(i);
      } catch (const std::string& s) {
        _last = s;
      }
    }
  }
  void draw(Graphics& g) override {
    if (!shown.empty()) g.draw_image(shown, Rectangle{0, 100, 60, 60});
    if (!absurd) return;
    g.fill_shader({0, 0, 50, 50}, "r = " + std::string(20000, '('));
    g.draw_image("ship.png", {-1e7, -1e7, 1e9, 1e9});
    for (int i = 0; i < 300; ++i) g.fill_pattern({0, 0, 5000, 5000}, {"dots", colors::white, 9.0 + i, 3});
  }

private:
  int _saves = 0;
  std::string _last;
  Copier* _copier = &root.add<Copier>();
  static int deep(int n) {
    volatile char room[512];
    room[0] = char(n);
    return n == 0 ? room[0] : deep(n - 1) + room[0];
  }
};

ZEN_GAME(Boxed)
