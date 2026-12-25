// garden: a bed with five plants, and a hedgehog that looks on. It is what stands in the practice rooms of the help, as
// something that one would not like to lose: it keeps what has grown, and when, and it has a picture among its files.
//
// Nothing in it moves by itself, and it makes no sound: what one sees is made by what was kept alone. So its picture can be
// held against the one from before. What the two builds do not share is in garden-1.cpp and garden-2.cpp.
#pragma once

#include <zengine.hpp>
using namespace zen;

/// How a build of the garden looks.
struct Light {
  const char* says;
  Color high, low;     // the sky, from its top to the hills
  Color hills, grass;
  Color words;         // on the sky
  bool evening;        // a moon, stars and a lantern in place of the sun
};
extern const Light light;

struct Plant {
  int kind = 0;
  int grown = 0;          // 0: a seed, 4: in flower
  std::int64_t when = 0;  // the minute it last grew in, by the clock on the wall there; 0: before anybody looked
  ZEN_KEEP(kind, grown, when);
};
struct Kind {
  const char* name;
  double tall;
  Color petals, middle;
};
inline const Kind kinds[] = {{"Daisy", 72, Color::hex(0xffffff), Color::hex(0xf2b632)},
                             {"Tulip", 88, Color::hex(0xe8556d), Color::hex(0xf58a9b)},
                             {"Sunflower", 138, Color::hex(0xf7c531), Color::hex(0x6b4423)},
                             {"Poppy", 84, Color::hex(0xe23d28), Color::hex(0x2b1a1a)},
                             {"Cornflower", 78, Color::hex(0x5470e0), Color::hex(0x2c3a94)}};
inline constexpr int in_flower = 4;

class Garden : public GameState {
public:
  std::vector<Plant> plants{{0, 3}, {1, 2}, {2, 3}, {3, 1}, {4, 0}};
  int watered = 0, last = -1; // how often, and which plant grew by it
  ZEN_KEEP(plants, watered, last);

  static Window window() { return {.title = "garden", .width = 560, .height = 420}; }

  Garden() {
    rests = true;
    theme = (light.evening ? Theme::dark() : Theme::light()).with_accent(Color::hex(light.evening ? 0xf0a840 : 0x2f7fd0));
    root.padding(14);
    root.add<Space>().height(fill());
    auto& below = root.add<Layout>().horizontal().align(Align::Center).width(fill());
    below.add<Text>([this] { return news(); }).width(fill());
    below.add<Button>("Water").primary().width(120).enabled_when([this] { return thirsty() != nullptr; }).on_click([this] { water(); });
  }

  void draw(Graphics& g) override {
    g.fill_rectangle({0, 0, width(), 230}, light.high, light.low);
    if (light.evening) {
      for (const Vector2 star : {Vector2{58, 78}, {150, 60}, {262, 44}, {338, 24}, {384, 82}, {524, 122}}) g.fill_circle(star, 1.8, colors::white.faded(0.9));
      std::vector<Vector2> moon;
      for (int i = 0; i <= 40; ++i) { // down its round side, and up again by the hollow one
        const double a = (i <= 20 ? i : 40 - i) * pi / 20 - pi / 2;
        moon.push_back({26 * std::cos(a) * (i <= 20 ? 1 : 0.35), 26 * std::sin(a)});
      }
      const auto placed = g.moved({474, 58});
      const auto leaning = g.turned(0.45);
      g.fill_shape(moon, Color::hex(0xfdf3d0));
    } else {
      g.fill_circle({474, 58}, 62, Color::hex(0xfff2b0), Color::hex(0xfff2b0).faded(0)), g.fill_circle({474, 58}, 28, Color::hex(0xffd84d));
    }
    g.fill_oval({-60, 168, 380, 130}, light.hills), g.fill_oval({240, 180, 420, 130}, light.hills.darker(0.08));
    g.fill_rectangle({0, 226, width(), 134}, light.grass, light.grass.darker(0.12));
    const Color fence = light.evening ? Color::hex(0xb9a9c4) : Color::hex(0xfbf7ee);
    for (const double y : {208.0, 232.0}) g.fill_rectangle({0, y, width(), 6}, fence.darker(0.1));
    for (double x = 10; x < width(); x += 30) g.fill_shape({{x, 250}, {x, 202}, {x + 7, 192}, {x + 14, 202}, {x + 14, 250}}, fence);
    g.fill_oval({22, 270, 420, 52}, Color::hex(0x4a3020)), g.fill_oval({30, 272, 404, 42}, Color::hex(0x6b4630));

    for (std::size_t i = 0; i < plants.size(); ++i) grow(g, plants[i], {74 + 79.0 * double(i), 294});
    if (light.evening) {
      g.fill_circle({504, 214}, 46, Color::hex(0xffc860).faded(0.55), Color::hex(0xffc860).faded(0));
      g.draw_line({504, 262}, {504, 200}, Color::hex(0x3a3040), 4), g.fill_rectangle({495, 200, 18, 26}, Color::hex(0xffd98a), 4), g.draw_rectangle({495, 200, 18, 26}, Color::hex(0x3a3040), 2, 4);
    }
    g.draw_image("hedgehog.png", {446, 252, 104, 78}); // from the files beside it: where they are not found, a pink box stands here

    for (std::size_t i = 0; i < plants.size(); ++i) {
      const double x = 74 + 79.0 * double(i);
      g.draw_text(kinds[plants[i].kind].name, {x, 322}, 14, colors::white, Align::Center);
      if (plants[i].when) g.draw_text(at(plants[i].when), {x, 339}, 12, colors::white.faded(0.85), Align::Center);
    }
    g.draw_text(light.says, {16, 12}, 20, light.words);
    g.fill_rectangle({0, 360, width(), 60}, theme.panel);
  }

private:
  Plant* thirsty() { // the one that has grown least
    Plant* least = nullptr;
    for (Plant& p : plants)
      if (p.grown < in_flower && (!least || p.grown < least->grown)) least = &p;
    return least;
  }
  void water() {
    if (Plant* p = thirsty()) {
      ++p->grown, ++watered, last = int(p - plants.data());
      p->when = wall_clock.known() ? wall_clock.here().time_since_epoch().count() : 0;
    }
  }
  std::string news() {
    if (!thirsty()) return "Everything is in flower.";
    if (last < 0 || last >= int(plants.size())) return "It has not rained for days.";
    const Plant& p = plants[std::size_t(last)];
    static const char* const now[] = {"", "has come up", "has leaves", "has a bud", "is in flower"};
    // No word here is the button's, as whoever presses that by its name gets the first that has it.
    return std::string("The ") + char(std::tolower(kinds[p.kind].name[0])) + (kinds[p.kind].name + 1) + " " + now[p.grown] + ". " + std::to_string(watered) +
           (watered == 1 ? " can so far." : " cans so far.");
  }
  static std::string at(std::int64_t minute) { // 24 Dec, 23:50
    static const char* const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const auto day = std::chrono::floor<std::chrono::days>(std::chrono::sys_time<std::chrono::minutes>(std::chrono::minutes(minute)));
    const std::chrono::year_month_day date(day);
    const int m = int(minute - std::int64_t(day.time_since_epoch().count()) * 1440);
    return std::to_string(unsigned(date.day())) + " " + months[unsigned(date.month()) - 1] + ", " + std::to_string(m / 60) + (m % 60 < 10 ? ":0" : ":") + std::to_string(m % 60);
  }

  static void leaf(Graphics& g, Vector2 from, double side, double size, Color c) {
    g.fill_shape({from, from + Vector2{side * size * 0.35, -size * 0.55}, from + Vector2{side * size, -size * 0.75}, from + Vector2{side * size * 0.8, -size * 0.25}}, c);
  }
  static void grow(Graphics& g, const Plant& p, Vector2 foot) {
    const Kind& kind = kinds[p.kind];
    const Color green = Color::hex(0x3f8f3a), young = Color::hex(0x79bf4b);
    g.fill_oval({foot.x - 17, foot.y - 5, 34, 13}, Color::hex(0x7d5338));
    if (p.grown == 0) return g.fill_oval({foot.x - 4, foot.y - 7, 8, 6}, Color::hex(0xd9b98a));
    const double tall = p.grown == 1 ? 16 : kind.tall * (p.grown == 2 ? 0.55 : p.grown == 3 ? 0.85 : 1);
    const Vector2 top = foot - Vector2{0, tall};
    g.draw_line(foot, top, green, p.grown == 1 ? 3 : 4);
    if (p.grown == 1) return leaf(g, top, 1, 13, young), leaf(g, top, -1, 13, young);
    leaf(g, foot - Vector2{0, tall * 0.15}, 1, 26, green), leaf(g, foot - Vector2{0, tall * 0.35}, -1, 24, green.lighter(0.1));
    if (p.grown == 2) return leaf(g, top, 1, 15, young), leaf(g, top, -1, 15, young);
    if (p.grown == 3) return g.fill_oval({top.x - 7, top.y - 12, 14, 20}, green), g.fill_oval({top.x - 4, top.y - 15, 8, 12}, kind.petals);
    if (p.kind == 1) { // a tulip is a cup
      g.fill_shape({top + Vector2{-15, -30}, top + Vector2{-6, -18}, top + Vector2{0, -32}, top + Vector2{6, -18}, top + Vector2{15, -30}, top + Vector2{13, -4}, top + Vector2{0, 5}, top + Vector2{-13, -4}}, kind.petals);
      return g.fill_oval({top.x - 6, top.y - 22, 12, 25}, kind.middle);
    }
    const bool sun = p.kind == 2, poppy = p.kind == 3;
    const int petals = poppy ? 5 : sun ? 14 : 10;
    const double far = poppy ? 10 : sun ? 21 : 13, half = poppy ? 11 : sun ? 7 : 5;
    for (int i = 0; i < petals; ++i) {
      const auto turned = g.turned(2 * pi * i / petals, top);
      g.fill_oval({top.x - half, top.y - far - half * 1.2, half * 2, far + half * 1.2}, kind.petals.mixed(kind.middle, i % 2 ? 0.0 : 0.08));
    }
    g.fill_circle(top, sun ? 13 : poppy ? 6 : 6.5, kind.middle);
  }
};
