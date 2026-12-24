#include "shelf.hpp"
#include "line_words.hpp"
#include "terminal.hpp"
#include "window.hpp"

#include <small.hpp>
#include <zengine/assets.hpp>
#include <zengine/kept.hpp>

#include <algorithm>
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
  // Beside the program where it was handed out, and with what is built in a clone.
  for (const fs::path& zip : {source / "pieces" / "first-steps.zip", source / "build" / "pieces" / "first-steps.zip"})
    if (out.empty() && fs::is_regular_file(zip, none)) out.push_back({"first-steps", "Grow a plant", "The way in: eight small things to do, and you know how WeaverOS works.", picture("first-steps"), zip, {}});
  const auto text = living::read_file(folder / "places.json");
  const auto places = text ? Kept::from_text(*text) : std::nullopt;
  const Kept* all = places ? places->find("all") : nullptr;
  if (all && all->list())
    for (const Kept& row : *all->list()) {
      const auto at = [&](const char* key) {
        const Kept* v = row.find(key);
        return v && v->as_text() ? *v->as_text() : std::string{};
      };
      const std::string name = at("name"), title = at("title");
      if (!good_name(name) || at("repo").empty() || std::ranges::any_of(out, [&](const ToHave& each) { return each.name == name; })) continue;
      out.push_back({name, title.empty() ? name : title, at("is"), picture(name), {}, at("repo")});
    }
  return out;
}

namespace {
constexpr double before_it_hears = 0.6; ///< seconds in which it takes no key, as whoever opened it may be typing already
}

Shelf::Shelf() {
  see_through = runs_below = true;
  window_ways.frameless = window_ways.on_top = Panel::lies_over();
  _all = what_there_is(Place::here().source);
  const double k = larger();
  // As large as there is room: the terminal is a strip across the top of the screen.
  const int n = std::max<int>(1, int(_all.size()));
  const double tall = std::clamp(height() - 236 * k, 84 * k, 200 * k);
  const double wide = std::min(tall * 1.6, (width() - 120 * k) / n - 18 * k);
  auto& card = root.add<Layout>().panel().padding({26 * k, 18 * k}).spacing(10 * k).pin(Spot::Middle).align(Align::Center);
  _card = &card;
  card.name("card");
  card.add<Text>([this] { return std::string(_first ? "Where do you want to begin?" : "What you can have"); }).text_size(25 * k).color(colors::white).name("question");
  auto& row = card.add<Layout>().horizontal().spacing(14 * k);
  for (int i = 0; i < int(_all.size()); ++i) {
    const ToHave& one = _all[std::size_t(i)];
    auto& tile = row.add<Layout>().panel().padding(10 * k).spacing(5 * k).width(wide + 20 * k).name("tile-" + one.name);
    tile.border([this, i] { return i == _at ? theme.accent : theme.line; }, 2).background([this, i] { return i == _at ? theme.raised : theme.panel; });
    if (!one.picture.empty()) tile.add<Image>(one.picture).size(wide, wide / 1.6);
    else { // its first letter, large and quiet
      auto& plain = tile.add<Layout>().background(theme.ground).rounded(6 * k).size(wide, wide / 1.6);
      const std::size_t from = one.title.starts_with("The ") ? 4 : 0;
      plain.add<Text>(one.title.substr(from, 1)).text_size(tall * 0.5).color(theme.line).pin(Spot::Middle);
    }
    tile.add<Text>(one.title).text_size(18 * k).color(colors::white);
    tile.add<Text>(one.is).text_size(13.5 * k).faint().width(fill());
    tile.on_click([this, i] { _at = i, choose(i); });
  }
  card.add<Text>([this] {
    const Terminal* t = below<Terminal>();
    if (!t || _all.empty()) return std::string{};
    const ToHave& one = _all[std::size_t(_at)];
    const std::string away = " This window goes away then: Ctrl+Alt and the key left of the 1 bring it back.";
    if (!_why.empty()) return _why;
    if (t->has_it(one.name)) return "Enter opens it." + away;
    if (one.zip.empty()) return "Enter fetches it from " + one.repo + ". WeaverOS asks you before it runs.";
    return "Enter puts it in: WeaverOS asks you once whether it may run, and it opens." + away;
  }).text_size(15 * k).name("answer");
  card.add<Text>("Arrows or the mouse choose. Escape: not now, and `get` shows this again.").text_size(13.5 * k).faint();
}

void Shelf::choose(int which) {
  Terminal* t = below<Terminal>();
  if (!t || which < 0 || which >= int(_all.size()) || _shown_for < before_it_hears) return;
  if (_why = t->have(_all[std::size_t(which)]); !_why.empty()) return; // there is something else to choose
  t->card.clear();
  pop();
}

void Shelf::update(double dt) {
  Terminal* t = below<Terminal>();
  if (!t) return;
  _first = t->is_new();
  if (t->times_up() != _came_up) _came_up = t->times_up(), _shown_for = 0;
  _shown_for += dt;
  if (t->to_hide()) window_ways.hide = true;
  const int n = int(_all.size());
  if (n == 0 || (input.pressed(Key::Escape) && _shown_for > before_it_hears)) return t->card.clear(), pop();
  if (input.pressed(Key::Right) || input.pressed(Key::Tab)) _at = (_at + 1) % n, _why.clear();
  if (input.pressed(Key::Left)) _at = (_at + n - 1) % n, _why.clear();
  t->card = root.find("question")->words() + " | " + _all[std::size_t(_at)].name + " | " + root.find("answer")->words() + (_shown_for > before_it_hears ? "" : " (waits)");
  if ((input.pressed(Key::Enter) || input.pressed(Key::PadEnter)) && t->enter_counts()) choose(_at);
}

void Shelf::draw(Graphics& g) {
  const double in = std::clamp(_shown_for / 0.25, 0.0, 1.0);
  g.fill_rectangle({0, 0, width(), height()}, colors::black.faded(in * 0.6));
  g.fill_shadow(_card->box().grown(10), theme.accent.faded(0.25), 30, 14);
}

} // namespace terminal
