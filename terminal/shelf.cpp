#include "shelf.hpp"
#include "line_words.hpp"
#include "terminal.hpp"
#include "window.hpp"

#include <places.hpp>
#include <small.hpp>
#include <zengine/assets.hpp>

#include <algorithm>
#include <chrono>
#include <format>

namespace terminal {

using namespace zen;
namespace fs = std::filesystem;

std::vector<ToHave> what_there_is(const fs::path& source) {
  std::vector<ToHave> out;
  std::error_code none;
  const fs::path folder = source / "applications";
  const auto picture = [&](const std::string& name) {
    const fs::path file = folder / (name + ".png");
    return fs::is_regular_file(file, none) ? living::utf8(file) : std::string{};
  };
  // It is no application, and nothing is put in for it: to choose it is to type `tour`.
  if (const Tour tour = Tour::read(source / "help" / "tour.json"); tour.wrong.empty() && !as_on_linux) out.push_back({"tour", tour.title, tour.says, picture("tour"), {}, {}});
  // Beside the program where it was handed out, and with what is built in a clone.
  for (const fs::path& zip : {source / "pieces" / "first-steps.zip", source / "build" / "pieces" / "first-steps.zip"})
    if (std::ranges::none_of(out, [](const ToHave& one) { return one.name == "first-steps"; }) && fs::is_regular_file(zip, none)) out.push_back({"first-steps", living::places::tutorial_title, living::places::tutorial_is, picture("first-steps"), zip, {}});
  for (const living::places::Place& each : places_known())
    if (!each.soon && std::ranges::none_of(out, [&](const ToHave& one) { return one.name == each.name; }))
      out.push_back({each.name, each.title.empty() ? each.name : each.title, each.is, picture(each.name), {}, living::places::shown(each.repo)});
  return out;
}

namespace {
/// One of them. Which is chosen is the card's to say: with the keyboard's own frame there were two, and the words below were of the other.
class Tile : public Layout {
  bool takes_focus() const override { return false; }
};
constexpr double before_it_hears = 0.6; ///< seconds in which it puts nothing in, as whoever opened it may be typing already
}

Shelf::Shelf() {
  see_through = runs_below = true;
  window_ways.frameless = window_ways.on_top = Panel::lies_over();
  _all = what_there_is(Place::here().source);
  lay_out(larger());
}

void Shelf::lay_out(double k) {
  _k = k;
  root.clear();
  // As large as there is room: the terminal is a strip across the top of the screen, and a low one on a laptop. The words
  // keep their width when the pictures are small, as they would stand in more rows.
  const int n = std::max<int>(1, int(_all.size()));
  const double room = (width() - 120 * k) / n - 38 * k;
  const double tall = _plain ? 0 : std::clamp(height() - 236 * k, 84 * k, 200 * k);
  const double wide = std::min(tall * 1.6, room), across = std::max(wide, std::min(270 * k, room));
  auto& card = root.add<Layout>().panel().padding({26 * k, 18 * k}).spacing(10 * k).pin(Spot::Middle).align(Align::Center);
  _card = &card;
  card.name("card");
  card.add<Text>([this] { return std::string(_first ? "Where do you want to begin?" : "What you can have"); }).text_size(25 * k).color(theme.text).name("question");
  auto& row = card.add<Layout>().horizontal().spacing(14 * k);
  for (int i = 0; i < int(_all.size()); ++i) {
    const ToHave& one = _all[std::size_t(i)];
    auto& tile = row.add<Tile>().panel().padding(10 * k).spacing(5 * k).width(across + 20 * k).name("tile-" + one.name);
    tile.border([this, i] { return i == _at ? theme.accent : theme.line; }, 2).background([this, i] { return i == _at ? theme.raised : theme.panel; });
    if (!_plain) {
      auto& plain = tile.add<Layout>().background(theme.ground).rounded(6 * k).size(across, wide / 1.6);
      if (!one.picture.empty()) plain.add<Image>(one.picture).size(wide, wide / 1.6).pin(Spot::Middle);
      else { // its first letter, large and quiet
        const std::size_t from = one.title.starts_with("The ") ? 4 : 0;
        plain.add<Text>(one.title.substr(from, 1)).text_size(tall * 0.5).color(theme.line).pin(Spot::Middle);
      }
    }
    tile.add<Text>(one.title).text_size(18 * k).color(theme.text);
    tile.add<Text>(one.is).text_size(13.5 * k).faint().width(fill());
    tile.on_click([this, i] { _at = i, choose(i); });
  }
  card.add<Text>([this]() -> std::string {
    const Terminal* t = below<Terminal>();
    if (!t || _all.empty()) return std::string{};
    const ToHave& one = _all[std::size_t(_at)];
    const std::string away = std::string(" This window goes away then: ") + had_back();
    if (_waits && one.name == "tour") return "One moment.";
    if (_waits) return one.zip.empty() ? std::string("One moment: it is looked for.") : std::string("One moment. Say yes in the window that asks you.");
    if (!_why.empty()) return _why;
    if (one.name == "tour") return "Enter begins it, and Escape leaves it at any moment. `tour` goes on where you were.";
    if (t->has_it(one.name)) return "Enter opens it." + away;
    if (one.zip.empty()) return "Enter looks for it at " + one.from + ". WeaverOS asks you before it runs.";
    return "Enter puts it in: WeaverOS asks you once whether it may run, and it opens." + away;
  }).text_size(15 * k).name("answer");
  card.add<Text>("Arrows or the mouse choose. Escape: not now, and `begin` shows this again.").text_size(13.5 * k).faint();
}

void Shelf::choose(int which) {
  Terminal* t = below<Terminal>();
  if (!t || _waits || which < 0 || which >= int(_all.size()) || _shown_for < before_it_hears) return;
  t->have(_all[std::size_t(which)]);
  _waits = true, _why.clear();
}

void Shelf::update(double) {
  // By the clock: where steps take long it would hear nothing for longer.
  const auto now = std::chrono::steady_clock::now();
  const double dt = _stepped == std::chrono::steady_clock::time_point{} ? 0 : std::clamp(std::chrono::duration<double>(now - _stepped).count(), 0.0, 1.0);
  _stepped = now;
  Terminal* t = below<Terminal>();
  if (!t) return;
  _first = t->is_new();
  if (t->times_up() != _came_up) _came_up = t->times_up(), _shown_for = 0;
  _shown_for += dt;
  if (_waits && !t->is_under_way()) {
    _waits = false, _why = t->why_not();
    if (_why.empty()) return t->card.clear(), pop(); // it is open
  }
  window_ways.on_top = t->on_top();
  if (t->to_hide()) window_ways.hide = true;
  const double tall = _card->box().height;
  const bool cut = tall > height() - 8;
  const int n = int(_all.size());
  if (n == 0 || input.pressed(Key::Escape)) return t->card.clear(), pop();
  if (_waits) _shown_for = std::max(_shown_for, before_it_hears + 0.01); // Escape goes back to the terminal, where what comes of it is said as well
  else if (input.pressed(Key::Right) || input.pressed(Key::Tab)) _at = (_at + 1) % n, _why.clear();
  if (!_waits && input.pressed(Key::Left)) _at = (_at + n - 1) % n, _why.clear();
  t->card = root.find("question")->words() + " | " + _all[std::size_t(_at)].name + " | " + root.find("answer")->words() + (_shown_for > before_it_hears ? "" : " (waits)") + (cut ? " (cut off)" : "");
  if ((input.pressed(Key::Enter) || input.pressed(Key::PadEnter)) && t->enter_counts()) choose(_at);
  // All of it is to be read, however low the window is. After the keys of this step, or they would be nobody's.
  // Letters are to stay letters: where they would be too small it goes without its pictures.
  if (cut && _k > 0.6 * larger()) lay_out(std::max(0.57 * larger(), _k * std::clamp((height() - 8) / tall, 0.6, 0.95)));
  else if (cut && !_plain) _plain = true, lay_out(larger());
}

void Shelf::draw(Graphics& g) {
  const double in = std::clamp(_shown_for / 0.25, 0.0, 1.0);
  g.fill_rectangle({0, 0, width(), height()}, colors::black.faded(in * 0.6));
  g.fill_shadow(_card->box().grown(10), theme.accent.faded(0.25), 30, 14);
}

} // namespace terminal
