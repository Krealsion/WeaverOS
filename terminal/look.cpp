#include "look.hpp"
#include "themes.hpp"

#include <algorithm>
#include <cmath>
#include <format>

namespace terminal {

using zen::Color;
using living::theme::contrast;
using living::theme::hex_of;

namespace {

Look* now_worn = nullptr;
const Look* here = nullptr; ///< a place's own, while that is drawn
int looks = 0;

/// What is behind a colour that something is seen through.
Color over(Color top, Color behind) { return Color{behind.red, behind.green, behind.blue}.mixed({top.red, top.green, top.blue}, top.alpha / 255.0); }

/// Moved toward another just as far as it takes, in the smallest steps there are.
template <class Enough> Color toward(Color from, Color to, Enough enough) {
  if (enough(from)) return from;
  int none = 0, all = 256; // enough at `all`, and not at `none`
  while (all - none > 1) {
    const int half = (none + all) / 2;
    (enough(from.mixed(to, half / 256.0)) ? all : none) = half;
  }
  return from.mixed(to, all / 256.0);
}

} // namespace

const std::vector<LookName>& look_names() {
  static const std::vector<LookName> all{
      {"ground", "the window, seen between the places and behind all of them", "What things stand on, from the back to the front.", "The window between the places"},
      {"panel", "a place", nullptr, "Its ground"},
      {"title", "the row with a place's name", nullptr, "Its title"},
      {"chosen", "the row that is chosen", nullptr, "What is chosen"},
      {"field", "where you type", nullptr, "Where one types"},
      {"raised", "a button, a menu", nullptr, "Buttons"},
      {"key", "the cap of a key that you can press now", nullptr, "The caps of keys"},
      {"line", "between two things in a place, and between places that stand on the window's own colour", "Lines.", "Lines"},
      {"rim", "around a button, and around where you type", nullptr, "Edges"},
      {"text", "words", "Words.", "Words"},
      {"faint", "words that are only said beside others", nullptr, "Words that step back"},
      {"on-key", "the letter on the cap of a key", nullptr, "The letters on the caps"},
      {"accent", "where you are: what is chosen, what has the keys, and your own name", "Colours that say something.", "Where you are"},
      {"on-accent", "words on a button in that colour", nullptr, "Words on that colour"},
      {"theirs", "the bar beside what somebody else wrote", nullptr, "The bar beside what others wrote"},
      {"ask", "what waits for you, what you would better look at twice, and the frame while you arrange", nullptr, "What waits for you"},
      {"good", "what is done, and as it should be", nullptr, "What is done"},
      {"danger", "what is wrong, or lost if you go on", nullptr, "What is wrong"},
      {"rounded", "how round the corners are, from 0 to 16", "And one number.", "Corners"},
  };
  return all;
}

std::vector<Ink> inks_of(const Look& l) {
  return {{"text", l.zen.text}, {"faint", l.zen.faint}, {"ask", l.ask}, {"accent", l.zen.accent}, {"good", l.good}, {"danger", l.zen.danger}, {"on-key", l.on_key}, {"on-calls", l.on_calls}};
}
std::vector<Ground> grounds_of(const Look& l) {
  const std::vector<std::size_t> most{0, 1, 2, 3, 4, 5}, all{0, 1, 2, 3, 4, 5, 6}, few{0, 1, 2};
  return {{"panel", l.zen.panel, most}, {"ground", l.zen.ground, most}, {"title", l.title, most}, {"chosen", l.chosen, most}, {"field", l.field, all}, {"key", l.key, {6}},
          {"raised", l.zen.raised, few}, {"hover", l.hover, few}, {"picked", l.picked, most}, {"kept", l.kept, few}, {"calls", l.calls, {7}}, {"calls-dark", l.calls_dark, {7}}};
}

Look look_from(const living::theme::Theme& t) {
  Look l;
  // `accent: 12` is read well, and is no colour: then it is as in `dark` too.
  static const living::theme::Theme dark = living::theme::Theme::parse(came_with("dark"));
  const auto said = [&](const char* name) { return t.colour(name).value_or(dark.colour(name, zen::colors::black)); };
  l.zen.ground = over(said("ground"), zen::colors::black);
  const Color panel = l.zen.panel = over(said("panel"), l.zen.ground);
  const auto of = [&](const char* name) { return over(said(name), panel); };
  l.title = of("title"), l.chosen = of("chosen"), l.field = of("field"), l.zen.raised = of("raised"), l.key = of("key");
  l.zen.text = of("text"), l.zen.faint = of("faint"), l.zen.accent = of("accent"), l.zen.danger = of("danger"), l.ask = of("ask"), l.good = of("good");
  l.zen.line = of("line"), l.rim = of("rim"), l.theirs = of("theirs"), l.on_key = of("on-key");

  // Which way words are brought up: to white or to black, whichever is on the side where the theme has its words, as long as
  // that can be read on a place at all. One of the two always can: at the worst, 4.58 to 1.
  const auto far = [&](Color end) { return contrast(end, panel) >= to_read; };
  const bool bright = living::theme::lightness(l.zen.text) >= living::theme::lightness(panel);
  const Color end = bright ? far(zen::colors::white) ? zen::colors::white : zen::colors::black : far(zen::colors::black) ? zen::colors::black : zen::colors::white;

  Color* const inks[] = {&l.zen.text, &l.zen.faint, &l.ask, &l.zen.accent, &l.good, &l.zen.danger, &l.on_key};
  const std::vector<Ink> was = inks_of(l);
  std::string why[std::size(inks)];
  // Until it can be read on all of these at once: on the way to white it may come past one of them.
  const auto lift = [&](Color& c, const std::vector<Ground>& grounds, double need, std::string& why) {
    const auto fails = [&](Color c) { return std::ranges::find_if(grounds, [&](const Ground& g) { return contrast(c, g.color) < need; }); };
    const auto at = fails(c);
    if (at == grounds.end()) return;
    if (why.empty()) why = std::format("on `{}` it had {:.1f} to 1, and {} wants {:.1f}", at->name, std::floor(contrast(c, at->color) * 10) / 10, need < to_read ? "a sign that has to be seen" : "a word that can be read", need);
    c = toward(c, end, [&](Color c) { return fails(c) == grounds.end(); });
  };
  const auto mended = [&](const char* name, Color is, Color was, const std::string& why) {
    if (is != was) l.mended.push_back(std::format("`{}` is {} here and not {}: {}", name, hex_of(is), hex_of(was), why));
  };

  // Every colour of words is brought up until it can be read on a place, which is where most of them stand.
  for (std::size_t i = 0; i < std::size(inks); ++i) lift(*inks[i], {{"panel", panel, {}}}, to_read, why[i]);
  // Another ground is one on which words can stand at all. Where half of them could not be read, it is the ground that is wrong:
  // it goes toward a place's own as far as it takes. Else those few words are brought up further.
  const auto unread = [&](Color c, const std::vector<std::size_t>& on) { return std::ranges::count_if(on, [&](std::size_t i) { return contrast(*inks[i], c) < to_read; }); };
  const auto suits = [&](Color c, const std::vector<std::size_t>& on) { return toward(c, panel, [&](Color x) { return contrast(end, x) >= to_read && unread(x, on) == 0; }); };
  const std::vector<Ground> said_so = grounds_of(l);
  for (const auto& [at, g] : {std::pair{1, &l.zen.ground}, {2, &l.title}, {3, &l.chosen}, {4, &l.field}, {5, &l.key}, {6, &l.zen.raised}}) {
    const Ground& as = said_so[std::size_t(at)];
    if (contrast(end, *g) < to_read || unread(*g, as.inks) * 2 >= std::ptrdiff_t(as.inks.size())) *g = suits(*g, as.inks);
    mended(as.name, *g, as.color, "what can be read on `panel` could not be read on it");
  }
  for (std::size_t i = 0; i < std::size(inks); ++i) {
    std::vector<Ground> on = grounds_of(l);
    on.resize(7); // those that the theme says
    std::erase_if(on, [&](const Ground& g) { return std::ranges::find(g.inks, i) == g.inks.end(); });
    lift(*inks[i], on, to_read, why[i]);
    mended(was[i].name, *inks[i], was[i].color, why[i]);
  }
  // What somebody else wrote is marked as theirs under every theme.
  std::string unseen;
  const Color theirs = l.theirs;
  lift(l.theirs, {{"panel", panel, {}}, {"ground", l.zen.ground, {}}, {"chosen", l.chosen, {}}}, to_see, unseen);
  mended("theirs", l.theirs, theirs, unseen);

  // What is made out of these by us goes by them.
  l.hover = suits(l.zen.raised.mixed(l.zen.text, 0.1), said_so[7].inks), l.picked = suits(l.field.mixed(l.zen.accent, 0.35), said_so[8].inks), l.kept = suits(panel.mixed(l.good, 0.12), said_so[9].inks);
  // An alert is red as what is wrong is, though never pale, and so dark that white can be read on it, also at its brightest.
  living::colour::Three red = as_oklch(of("danger"));
  red[0] = std::min(red[0], 0.62), red[1] = std::max(red[1], 0.19);
  while (contrast(zen::colors::white, of_oklch(red)) < to_read) red[0] -= 0.01;
  l.calls = of_oklch(red), l.on_calls = zen::colors::white;
  l.calls_dark = of_oklch({red[0] * 0.68, red[1] * 0.75, red[2]});
  // Of white and black, one is always read on it.
  Color on_it = of("on-accent");
  if (contrast(on_it, l.zen.accent) < to_read) on_it = contrast(zen::colors::white, l.zen.accent) >= contrast(zen::colors::black, l.zen.accent) ? zen::colors::white : zen::colors::black;
  l.zen.on_accent = on_it;

  l.zen.rounded = std::clamp(t.number("rounded", 6), 0.0, 16.0);
  l.parted = std::abs(living::theme::lightness(l.zen.panel) - living::theme::lightness(l.zen.ground)) >= 0.03;
  return l;
}

std::optional<Color> worn(const Look& l, std::string_view name) {
  for (const auto& [is, color] : std::initializer_list<std::pair<std::string_view, Color>>{{"ground", l.zen.ground}, {"panel", l.zen.panel}, {"title", l.title}, {"chosen", l.chosen}, {"field", l.field}, {"raised", l.zen.raised}, {"key", l.key},
           {"line", l.zen.line}, {"rim", l.rim}, {"text", l.zen.text}, {"faint", l.zen.faint}, {"on-key", l.on_key}, {"accent", l.zen.accent}, {"on-accent", l.zen.on_accent}, {"theirs", l.theirs}, {"ask", l.ask}, {"good", l.good}, {"danger", l.zen.danger}})
    if (is == name) return color;
  return std::nullopt;
}
living::colour::Three as_oklch(Color c) {
  const living::theme::Colour x = living::theme::exact(c);
  return living::colour::convert({x.r, x.g, x.b}, living::colour::Space::srgb_linear, living::colour::Space::oklch);
}
Color of_oklch(const living::colour::Three& c) {
  const auto x = living::colour::convert(c, living::colour::Space::oklch, living::colour::Space::srgb_linear);
  return living::theme::shown({x[0], x[1], x[2], 1});
}
living::colour::Three turned(living::colour::Three c, double lightness, double chroma, double hue) {
  return {std::clamp(c[0] + lightness, 0.0, 1.0), std::clamp(c[1] + chroma, 0.0, 0.37), std::fmod(c[2] + hue + 360, 360.0)};
}

const Look& look() {
  if (here) return *here;
  if (!now_worn) now_worn = new Look(look_from(living::theme::Theme::parse(came_with("dark")))); // it stays for as long as the program does
  return *now_worn;
}
void wear(Look now) {
  (void)look();
  now.n = next_look();
  *now_worn = std::move(now);
}
int next_look() { return ++looks; }

Wearing::Wearing(const Look* own, const zen::Theme& theme) : _before(here) {
  if (!own) return;
  here = own;
  _theme = const_cast<zen::Theme*>(&theme), _was = theme; // its window's, which draws with it one thing after the other
  *_theme = own->zen, _theme->text_size = _was.text_size, _theme->font = _was.font;
}
Wearing::~Wearing() {
  here = _before;
  if (_theme) *_theme = _was;
}

Look told_apart(Look l) {
  Color* const all[] = {&l.zen.ground, &l.zen.panel, &l.title, &l.chosen, &l.field, &l.zen.raised, &l.key, &l.zen.line, &l.rim, &l.zen.text, &l.zen.faint, &l.on_key, &l.zen.accent, &l.zen.on_accent, &l.theirs, &l.ask, &l.good, &l.zen.danger};
  std::vector<Color> had{l.hover, l.picked, l.kept, l.calls, l.calls_dark, l.on_calls};
  const auto step = [](std::uint8_t c, int by) { return std::uint8_t(c + by >= 0 && c + by <= 255 ? c + by : c - by); };
  for (Color* const c : all) {
    const Color is = *c;
    for (int i = 1; std::ranges::contains(had, *c) && i < 27; ++i) *c = is, c->blue = step(is.blue, i % 3 - 1), c->red = step(is.red, i / 3 % 3 - 1), c->green = step(is.green, i / 9 - 1);
    had.push_back(*c);
  }
  return l;
}

} // namespace terminal
