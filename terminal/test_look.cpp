// How the window looks: that whatever a theme says can be read, that a mistake in one is named by its row and costs nothing but
// itself, and that a theme is found in its folder and nowhere else.
#include "made_of.hpp"
#include "themes.hpp"

#include <options.hpp>

#include <zengine/rehearsal.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <fstream>
#include <random>

using namespace terminal;
namespace fs = std::filesystem;
using living::theme::contrast;
using living::theme::lightness;
using zen::Color;

namespace {

/// A folder of the person's, for one case.
struct Folder {
  fs::path at;
  explicit Folder(const std::string& name) : at(fs::temp_directory_path() / ("weaveros-look-" + name + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))) { fs::create_directories(at); }
  ~Folder() {
    std::error_code none;
    fs::remove_all(at, none);
  }
  void put(const std::string& name, const std::string& text) const { std::ofstream(at / name, std::ios::binary) << text; }
  Themes themes() const { return Themes(at); }
  Look look(const std::string& text) const { return put("mine.theme", text), themes().read("mine").look; }
};

/// What words cannot be read on, or nothing.
std::string unread(const Look& l) {
  const auto inks = inks_of(l);
  for (const auto& [ground, g, on] : grounds_of(l))
    for (const std::size_t i : on)
      if (const Color c = inks[i].color; g.alpha != 255 || c.alpha != 255 || contrast(c, g) < to_read) return std::format("{} on {}: {:.2f}", inks[i].name, ground, contrast(c, g));
  for (const auto& [name, g] : {std::pair{"panel", l.zen.panel}, {"ground", l.zen.ground}, {"chosen", l.chosen}})
    if (contrast(l.theirs, g) < to_see) return std::format("the bar beside somebody's words on {}: {:.2f}", name, contrast(l.theirs, g));
  if (contrast(l.zen.on_accent, l.zen.accent) < to_read) return "words on the accent";
  if (!(l.zen.rounded >= 0 && l.zen.rounded <= 16)) return "corners";
  return {};
}
bool said(const Themes::Read& r, const std::string& words) {
  return std::ranges::any_of(r.troubles, [&](const std::string& t) { return t.find(words) != std::string::npos; });
}
std::string all_of(const std::vector<std::string>& rows) {
  std::string out;
  for (const std::string& r : rows) out += r + "\n";
  return out;
}

} // namespace

ZEN_TEST("those that come with it say all that there is to say, and nothing in them has to be mended") {
  const Themes themes{fs::path()};
  for (const std::string& name : came_with()) {
    const auto r = themes.read(name);
    ZEN_CHECK_SAME(name + ": " + all_of(r.troubles) + all_of(r.look.mended), name + ": ");
    ZEN_CHECK_SAME(name + ": " + unread(r.look), name + ": ");
    const auto t = living::theme::Theme::parse(came_with(name));
    for (const LookName& n : look_names()) ZEN_CHECK_SAME(name + (t.has(n.name) ? " says " : " leaves out ") + n.name, name + " says " + n.name);
    ZEN_CHECK(!t.name().empty());
  }
  // The person's file has the same names to choose from.
  std::string names;
  for (const std::string& name : came_with()) names += (names.empty() ? "" : "|") + name;
  ZEN_CHECK_SAME(std::string(living::list::options[living::Named<'w'>("colors").at].one_of), names);
}

ZEN_TEST("in the dark ones each thing stands on a ground that can be told from the one behind it") {
  const Themes themes{fs::path()};
  for (const char* name : {"dark", "ember", "slate", "night"}) {
    const Look l = themes.read(name).look;
    const auto step = [&](Color a, Color b) { return lightness(a) - lightness(b); };
    const auto least = [&](const char* what, double is, double wants) { ZEN_CHECK_SAME(std::format("{}: {} {}", name, what, is >= wants ? "is seen" : std::format("{:.3f}", is)), std::format("{}: {} is seen", name, what)); };
    least("a place on the window", step(l.zen.panel, l.zen.ground), 0.05);
    least("its title on it", step(l.title, l.zen.panel), 0.03);
    least("the chosen row on it", step(l.chosen, l.zen.panel), 0.06);
    least("where one types, on it", step(l.zen.panel, l.field), 0.04);
    least("a button on it", step(l.zen.raised, l.zen.panel), 0.09);
    least("a button on the chosen row", step(l.zen.raised, l.chosen), 0.02);
    ZEN_CHECK(l.parted);
    ZEN_CHECK(lightness(l.zen.text) < 0.96); // nothing glares at night
  }
  ZEN_CHECK(!themes.read("dark-before").look.parted && !themes.read("contrast").look.parted); // there the lines do it
}

ZEN_TEST("whatever a theme says can be read") {
  const Folder f("any");
  std::mt19937 any(20261225);
  const auto below = [&](int n) { return int(any() % unsigned(n)); };
  const auto colour = [&]() -> std::string {
    switch (below(6)) {
    case 0: return std::format("rgb({} {} {})", below(256), below(256), below(256));
    case 1: return std::format("oklch({:.2f} {:.2f} {})", below(100) / 100.0, below(40) / 100.0, below(360));
    case 2: return std::format("{} mixed {} {:.2f}", look_names()[std::size_t(below(18))].name, look_names()[std::size_t(below(18))].name, below(100) / 100.0);
    case 3: return std::format("{} faded {:.2f}", look_names()[std::size_t(below(18))].name, below(100) / 100.0);
    case 4: return std::format("#{0:02x}{0:02x}{0:02x}", 100 + below(60)); // greys on which nothing reads well
    default: return std::format("#{:06x}", below(0x1000000));
    }
  };
  for (int n = 0; n < 3000; ++n) {
    std::string text;
    for (std::size_t i = 0; i < 18; ++i)
      if (below(5)) text += std::string(look_names()[i].name) + ": " + colour() + "\n";
    text += std::format("rounded: {}\n", below(100) - 50);
    const Look l = look_from(living::theme::Theme::parse(text, nullptr, "", {}, came_with("dark")));
    if (const std::string is = unread(l); !is.empty()) return ZEN_CHECK_SAME(is + " under\n" + text, "");
  }
  for (const auto& [ground, words] : {std::pair{"#777777", "#777777"}, {"#ffffff", "#ffffff"}, {"#000000", "#000000"}, {"#808080", "#7f7f7f"}, {"#ffffff", "#000000"}}) {
    std::string text;
    for (std::size_t i = 0; i < 18; ++i) text += std::string(look_names()[i].name) + ": " + (i < 8 ? ground : words) + "\n";
    ZEN_CHECK_SAME(unread(f.look(text)), "");
  }
}

ZEN_TEST("what was brought up is said, with what it was and what it is") {
  const Folder f("mended");
  const Look l = f.look("faint: #333a44\nchosen: #e0e0e0\n");
  ZEN_CHECK_SAME(l.mended.size(), std::size_t(2));
  ZEN_CHECK(l.mended[0].starts_with("`chosen` is #") && l.mended[0].find("and not #e0e0e0") != std::string::npos);
  ZEN_CHECK(l.mended[1].starts_with("`faint` is #") && l.mended[1].find("and not #333a44") != std::string::npos && l.mended[1].find("4.5") != std::string::npos);
  ZEN_CHECK(contrast(l.zen.faint, l.zen.panel) >= 4.5 && contrast(l.zen.faint, l.zen.panel) < contrast(l.zen.text, l.zen.panel)); // as far as it takes, and no further
}

ZEN_TEST("a mistake is named by its row, and costs only itself") {
  const Folder f("wrong");
  f.put("mine.theme", "theme Mine\naccent: #12345\nacent: #ff0000\npanel #222222\nline: accent mixed\nask: good\ngood: ask\nrounded: 90\ntext: 12\ncalendar.today: #123456\nink: #dddddd\nfaint: ink\ntext-size: 18\nfont: \"fonts/Body.ttf\"\nfrom nowhere.theme\n");
  const auto r = f.themes().read("mine");
  ZEN_CHECK(r.there);
  const std::string all = all_of(r.troubles);
  for (const char* wants : {"mine.theme, row 2: accent: '#12345' is not a colour", "row 3: nothing here is called 'acent'. `accent` perhaps?", "row 4: a row is 'name: value'", "row 5: line: 'mixed' wants", "come from each other", "row 8: `rounded` goes from 0 to 16",
                            "row 9: `text` wants a colour", "row 15: no theme file 'nowhere.theme'", "As in `dark` meanwhile"})
    ZEN_CHECK_SAME(said(r, wants) ? wants : all, wants);
  for (const char* never : {"calendar", "`ink`", "text-size", "font", "row 12"}) ZEN_CHECK_SAME(said(r, never) ? all : "", "");
  const Look dark = Themes(fs::path()).read("dark").look;
  ZEN_CHECK(r.look.zen.accent == dark.zen.accent && r.look.zen.text == dark.zen.text && r.look.zen.line == dark.zen.line);
  ZEN_CHECK(r.look.zen.faint == Color::hex(0xdddddd) && r.look.zen.rounded == 16);
  // Whoever wrote it may be anybody: nothing of it stands there as a line that could be clicked.
  f.put("mine.theme", "theme Nice `quit now`" + std::string(300, 'x') + "\nfrom get evil.theme\nquit now: #123456\naccent: `stop`\n");
  const auto sly = f.themes().read("mine");
  for (const std::string& t : sly.troubles)
    for (const char* line : {"`get", "`quit", "`stop"}) ZEN_CHECK_SAME(t.find(line) == std::string::npos ? "" : t, "");
  ZEN_CHECK_SAME(sly.troubles.size(), std::size_t(3));
  const std::string title = f.themes().all().back().title;
  ZEN_CHECK(title.size() < 70 && title.find('`') == std::string::npos);
  // A file full of nonsense is not a window full of sentences.
  std::string much;
  std::mt19937 any(3);
  for (int i = 0; i < 20000; ++i) much += char(any() % 256);
  for (int i = 0; i < 500; ++i) much += "\nx" + std::to_string(i) + ": y\x1b[2J" + std::to_string(i);
  f.put("mine.theme", much);
  const auto bad = f.themes().read("mine");
  ZEN_CHECK(bad.troubles.size() <= 13 && all_of(bad.troubles).find('\x1b') == std::string::npos && unread(bad.look).empty());
  f.put("mine.theme", std::string(5'000'000, 'a'));
  ZEN_CHECK_SAME(f.themes().read("mine").troubles.size(), std::size_t(1));
}

ZEN_TEST("a theme is a file of its folder, and names no other") {
  const Folder out("outside"), f("inside");
  out.put("secret.theme", "accent: #ff0000\n");
  const std::string elsewhere = zen::detail::utf8(out.at);
  for (const std::string& name : {elsewhere + "/secret", std::string("../") + zen::detail::utf8(out.at.filename()) + "/secret", std::string("..\\secret"), std::string("C:secret"), std::string("."), std::string(".."), std::string(""), std::string("con"), std::string("secret.theme:x"),
                                  std::string("\\\\server\\share\\x")}) {
    ZEN_CHECK_SAME(f.themes().read(name).there ? name : "", "");
    f.put("mine.theme", "from " + name + (name.empty() ? "" : ".theme") + "\nground: #111111\n");
    const auto r = f.themes().read("mine");
    ZEN_CHECK_SAME(r.look.zen.accent == Color::hex(0xff0000) ? name : "", "");
    ZEN_CHECK_SAME(r.from.size(), std::size_t(1));
  }
  std::error_code none; // where a link can be laid at all
  if (fs::create_symlink(out.at / "secret.theme", f.at / "linked.theme", none); !none) ZEN_CHECK(!f.themes().read("linked").there && f.themes().all().size() == came_with().size() + 1);
}

ZEN_TEST("one of the person's goes before one of ours, and may begin from it") {
  const Folder f("own");
  f.put("Dark.THEME", "theme My dark\naccent: #ff8800\n");
  f.put("two.theme", "from ember.theme\nground: #000000\n");
  const auto all = f.themes().all();
  ZEN_CHECK_SAME(all.size(), came_with().size() + 1);
  ZEN_CHECK_SAME(all.front().name + "|" + all[came_with().size() - 1].name + "|" + all.back().name, "light|Dark|two");
  ZEN_CHECK(f.themes().read("dark").look.zen.accent == Color::hex(0xff8800));
  const Look two = f.themes().read("two").look;
  ZEN_CHECK(two.zen.ground == zen::colors::black && two.zen.panel == Themes(fs::path()).read("ember").look.zen.panel);
}

ZEN_TEST("the older kit's themes are read as they are") {
  const Folder f("kit");
  f.put("paper.theme", "# Warm paper and ink, from the light theme: only what differs is said here.\ntheme Paper\nfrom light.theme\n\nground: #efe8da\npanel: #faf6ee\nraised: #e9e0cf\nline: #d6cbb5\ntext: #2b2418\nfaint: #6f6450\naccent: #b4532a\ncalendar.colour-1: #3d5a80\n");
  f.put("vivid.theme", "theme Vivid\nfrom dark.theme\nfrom icons.theme\nground: oklch(0.17 0.02 265)\npanel: oklch(0.22 0.025 265)\nraised: oklch(0.30 0.03 265)\nline: oklch(0.38 0.03 265)\ntext: oklch(0.95 0.01 265)\nfaint: oklch(0.72 0.03 265)\naccent: calendar.colour-1\n"
                       "on-accent: readable(accent)\ndanger: oklch(0.65 0.21 25)\ncalendar.colour-1: oklch(0.72 0.16 265)\ncalendar.colour-2: calendar.colour-1 rotated 60\ncalendar.notice: accent lightness 0.82\n");
  f.put("icons.theme", "glyph.back: \"icons/back.svg\"\n");
  for (const char* name : {"paper", "vivid"}) {
    const auto r = f.themes().read(name);
    ZEN_CHECK_SAME(all_of(r.troubles), "");
    ZEN_CHECK_SAME(unread(r.look), "");
  }
  ZEN_CHECK(f.themes().read("paper").look.zen.panel == Color::hex(0xfaf6ee));
}

ZEN_TEST("one row of a theme is changed, and what stands beside it stays") {
  const std::string text = "# mine\ntheme Mine\nChosen : panel mixed accent 0.2   # the row\n#chosen: #000000\naccent: #ff0000\nfont: \"a # b\" # no\nchosen: #111111\t# later\nlast: #222222";
  ZEN_CHECK_SAME(Themes::with(text, "chosen", "#abcdef"), "# mine\ntheme Mine\nChosen : panel mixed accent 0.2   # the row\n#chosen: #000000\naccent: #ff0000\nfont: \"a # b\" # no\nchosen: #abcdef # later\nlast: #222222");
  ZEN_CHECK_SAME(Themes::with("a: #1\nchosen:    #111111    # b\r\n", "chosen", "panel"), "a: #1\nchosen:    panel      # b\n");
  ZEN_CHECK_SAME(Themes::with("accent: #fff\n", "accent", "#abcdef") + Themes::with("accent: #fff", "text", "#abcdef") + Themes::with("", "text", "#abcdef"), "accent: #abcdef\naccent: #fff\ntext: #abcdef\ntext: #abcdef\n");
  ZEN_CHECK_SAME(Themes::with("a: #1\nchosen: #2\nb: #3\n", "chosen", ""), "a: #1\nb: #3\n");
  ZEN_CHECK_SAME(Themes::with("a: #1", "a", "") + Themes::with("a: #1\n", "b", ""), "a: #1\n");
  const Folder f("rows");
  f.put("mine.theme", text), f.put("dark-mine.theme", "");
  ZEN_CHECK_SAME(f.themes().said("mine", "chosen") + "|" + f.themes().said("mine", "ground") + "|" + f.themes().said("dark", "ground"), "#111111||");
  ZEN_CHECK_SAME(f.themes().free_name("ember-mine") + " " + f.themes().free_name("dark-mine") + " " + f.themes().free_name("mine"), "ember-mine dark-mine-2 mine-2");
}

ZEN_TEST("a colour is turned by a hand, and comes back to where it was") {
  auto c = as_oklch(Color::hex(0x22304d));
  ZEN_CHECK(of_oklch(c) == Color::hex(0x22304d));
  for (int i = 0; i < 45; ++i) c = turned(c, 0, 0, 8);
  ZEN_CHECK(of_oklch(c) == Color::hex(0x22304d)); // once round
  for (int i = 0; i < 200; ++i) c = turned(c, 0.012, 0.008, 0);
  ZEN_CHECK(of_oklch(c) == zen::colors::white);
  for (int i = 0; i < 200; ++i) c = turned(c, -0.012, -0.008, 0);
  ZEN_CHECK(of_oklch(c) == zen::colors::black);
  const Look l = look_from(living::theme::Theme::parse(came_with("ember")));
  for (const LookName& n : look_names()) ZEN_CHECK_SAME(worn(l, n.name).has_value() ? "" : n.name, std::string(n.name) == "rounded" ? "rounded" : "");
}

ZEN_TEST("a new one has every name with what it is for, and looks like the one it was begun from") {
  const Folder f("fresh");
  f.put("odd.theme", "theme Odd\nfrom ember.theme\nink: #ffeedd\ntext: ink darker 0.1\nrounded: 3\n");
  for (const char* like : {"dark", "ember", "light", "odd", "dark-before"}) {
    const std::string text = f.themes().fresh("Mine", like);
    for (const LookName& n : look_names()) ZEN_CHECK_SAME(text.find(std::string("\n") + n.name + ": ") != std::string::npos && text.find(n.says) != std::string::npos ? "" : n.name, "");
    f.put("mine.theme", text);
    const auto made = f.themes().read("mine"), was = f.themes().read(like);
    ZEN_CHECK_SAME(all_of(made.troubles) + all_of(made.look.mended), "");
    ZEN_CHECK(made.look.zen == was.look.zen && made.look.chosen == was.look.chosen && made.look.title == was.look.title && made.look.rim == was.look.rim && made.look.theirs == was.look.theirs);
  }
  for (const char* name : {"", "new", "Open", "nul", "COM1", "a/b", "..", "a.b", " a", "a\nb", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"}) ZEN_CHECK_SAME(Themes::wrong_name(name).empty() ? name : "", "");
  for (const char* name : {"mine", "My own 2", "fr\xc3\xbchling", "com"}) ZEN_CHECK_SAME(Themes::wrong_name(name), "");
}

ZEN_TEST("a place wears its own for as long as it is drawn, and all else is as before") {
  const Themes themes{fs::path()};
  zen::Theme now = look().zen;
  const zen::Theme was = now;
  const Color before = look().zen.panel;
  const Look own = themes.with_own("dark", {{"panel", "#402020"}, {"text", "#413030"}});
  ZEN_CHECK(own.zen.panel == Color::hex(0x402020) && own.zen.ground == themes.read("dark").look.zen.ground);
  ZEN_CHECK_SAME(unread(own), ""); // also what one place alone has is brought to what can be read
  {
    const Wearing it(&own, now);
    ZEN_CHECK(look().zen.panel == own.zen.panel && now.panel == own.zen.panel);
    {
      const Wearing none(nullptr, now);
      ZEN_CHECK(look().zen.panel == own.zen.panel); // one that has none of its own, in one that has
    }
  }
  ZEN_CHECK(look().zen.panel == before && now == was);
}

ZEN_TEST("a picture says what a place is made of: no two names are one colour, and a mixed one names both") {
  for (const std::string& name : came_with()) {
    const Look l = told_apart(Themes(fs::path()).read(name).look), plain = Themes(fs::path()).read(name).look;
    std::vector<Color> seen;
    for (const LookName& n : look_names())
      if (const auto c = worn(l, n.name)) {
        ZEN_CHECK_SAME(name + (std::ranges::contains(seen, *c) ? " has twice " : " has ") + n.name, name + " has " + n.name);
        const Color p = *worn(plain, n.name);
        ZEN_CHECK(std::abs(int(c->red) - p.red) <= 1 && std::abs(int(c->green) - p.green) <= 1 && std::abs(int(c->blue) - p.blue) <= 1); // nobody sees it
        seen.push_back(*c);
      }
  }
  const Look l = told_apart(Themes(fs::path()).read("dark").look);
  const auto fill = [](zen::Rectangle box, Color c) {
    zen::Mark m;
    return m.box = box, m.color = c, m;
  };
  const auto words = [&](zen::Rectangle box, Color c) {
    zen::Mark m = fill(box, c);
    return m.kind = zen::Mark::Kind::Text, m;
  };
  const Color &a = l.zen.panel, &b = l.zen.text;
  const auto mix = [](int x, int y) { return std::uint8_t(x + (y - x) * 3 / 10); };
  const Color half{mix(a.red, b.red), mix(a.green, b.green), mix(a.blue, b.blue)};
  const std::vector<zen::Mark> all{fill({0, 0, 98, 100}, a), fill({100, 0, 100, 100}, a), words({10, 10, 30, 10}, b), words({44, 10, 30, 10}, b), words({10, 60, 30, 10}, b), fill({100, 10, 30, 10}, half), fill({300, 10, 30, 10}, l.zen.danger), fill({150, 60, 10, 10}, Color::hex(0x00ff00))};
  int behind = 0;
  const auto seen = seen_in(all, l, {0, 0, 200, 100}, &behind);
  const auto made = made_of(seen);
  std::string is;
  for (const Made& m : made) is += m.name + (m.meets.empty() ? "" : "+" + m.meets) + std::format(" {}; ", m.at.size());
  ZEN_CHECK_SAME(is + std::to_string(behind), "panel 2; text 2; panel+text 1; 1"); // words beside each other are one, and two grounds are two; what is outside the room is none
  ZEN_CHECK(seen_at(seen, {12, 12}) && seen_at(seen, {12, 12})->name == "text" && seen_at(seen, {5, 50})->name == "panel" && !seen_at(seen, {250, 50}));
}
