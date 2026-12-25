// Cases for core/theme: a theme read by name, names worked out from names, a theme from another,
// problems by row, what counts where a theme says nothing, and how much of one is read at all.
#include "theme.hpp"

#include <cstdio>
#include <string>

using namespace living::theme;

static int failures = 0;
#define CHECK(x)                                                                                                       \
  do {                                                                                                                 \
    if (!(x)) std::printf("FAILED line %d: %s\n", __LINE__, #x), ++failures;                                           \
  } while (0)

static bool near(zen::Color a, zen::Color b, int by = 1) {
  return std::abs(a.red - b.red) <= by && std::abs(a.green - b.green) <= by && std::abs(a.blue - b.blue) <= by &&
         std::abs(a.alpha - b.alpha) <= by;
}

int main() {
  // Colours as written.
  {
    std::vector<Problem> p;
    const Theme t = Theme::parse("theme Paper\n"
                                 "ground: #f6f1e7   # behind everything\n"
                                 "text: #123\n"
                                 "veil: #11223380\n"
                                 "accent: rgb(180 83 42)\n"
                                 "commas: rgb(10, 20, 30)\n"
                                 "half: rgb(100% 0% 50% / 50%)\n"
                                 "four: rgba(1, 2, 3, 0.25)\n"
                                 "text-size: 17\n"
                                 "font: \"fonts/Body.ttf\"\n"
                                 "# a whole line of comment\n"
                                 "\n",
                                 &p, "paper.theme");
    CHECK(p.empty());
    CHECK(t.name() == "Paper");
    CHECK(t.colour("ground") == zen::Color::hex(0xf6f1e7));
    CHECK(t.colour("text") == zen::Color::hex(0x112233));
    CHECK(t.colour("veil") == zen::Color(0x11, 0x22, 0x33, 0x80));
    CHECK(t.colour("accent") == zen::Color(180, 83, 42));
    CHECK(t.colour("commas") == zen::Color(10, 20, 30));
    CHECK(t.colour("half") == zen::Color(255, 0, 128, 128));
    CHECK(t.colour("four") == zen::Color(1, 2, 3, 64));
    CHECK(t.number("text-size") == 17);
    CHECK(t.words("font") == "fonts/Body.ttf");
    CHECK(!t.colour("text-size"));
    CHECK(!t.colour("nothing"));
    CHECK(t.colour("nothing", zen::colors::red) == zen::colors::red);
    CHECK(t.names().size() == 9);
    CHECK(t.names().front() == "ground");
    // Either case, and '_' as '-'.
    CHECK(t.number("Text_Size") == 17);
  }

  // Names from names, wherever in the file, with changes after them.
  {
    std::vector<Problem> p;
    const Theme t = Theme::parse("line: text faded 0.5\n"
                                 "text: #ffffff\n"
                                 "panel: #000000\n"
                                 "grey: text mixed panel 0.5\n"
                                 "light: panel lighter 0.5\n"
                                 "dark: text darker 0.5\n"
                                 "both: text mixed #000 0.5 faded 0.5\n"
                                 "size: 12\n"
                                 "same-size: size\n",
                                 &p);
    CHECK(p.empty());
    CHECK(t.colour("line") == zen::Color(255, 255, 255, 128));
    CHECK(near(*t.colour("grey"), zen::Color(128, 128, 128)));
    CHECK(near(*t.colour("grey"), zen::colors::white.mixed(zen::colors::black, 0.5)));
    CHECK(near(*t.colour("light"), zen::Color(128, 128, 128)));
    CHECK(near(*t.colour("dark"), zen::Color(128, 128, 128)));
    CHECK(near(*t.colour("both"), zen::Color(128, 128, 128, 128)));
    CHECK(t.number("same-size") == 12);
  }

  // What cannot be read is said by line, and the rest is read.
  {
    std::vector<Problem> p;
    const Theme t = Theme::parse("good: #fff\n"
                                 "no colon here\n"
                                 "bad: #12345\n"
                                 "lost: missing\n"
                                 "a: b\n"
                                 "b: a\n"
                                 "worse: good faded\n"
                                 "odd: good shimmer 2\n"
                                 "na me: #000\n"
                                 "from nowhere.theme\n"
                                 "after: good\n",
                                 &p, "broken.theme");
    CHECK(t.colour("good") == zen::colors::white);
    CHECK(t.colour("after") == zen::colors::white);
    CHECK(!t.has("bad") && !t.has("lost") && !t.has("a") && !t.has("b") && !t.has("worse") && !t.has("odd"));
    const auto said = [&](int line) {
      for (const auto& x : p)
        if (x.line == line && x.file == "broken.theme") return true;
      return false;
    };
    CHECK(said(2));
    CHECK(said(3));
    CHECK(said(4));
    CHECK(said(5) || said(6)); // a loop, said where it was found
    CHECK(said(7));
    CHECK(said(8));
    CHECK(said(9));
    CHECK(said(10));
    CHECK(!said(1) && !said(11));
    bool loop_said = false;
    for (const auto& x : p) loop_said |= x.words.find("come from each other: a -> b -> a") != std::string::npos;
    CHECK(loop_said);
  }

  // A theme from another: its names, the last word for each winning, and what is worked out from a
  // name changed with it.
  {
    const Reader read = [](const std::string& name) -> std::optional<std::string> {
      if (name == "base.theme") return "theme Base\nfrom root.theme\npanel: #101010\nline: accent faded 0.5\n";
      if (name == "root.theme") return "ground: #000\naccent: #0000ff\n";
      if (name == "self.theme") return "from self.theme\n";
      return std::nullopt;
    };
    std::vector<Problem> p;
    const Theme t = Theme::parse("from base.theme\naccent: #ff0000\n", &p, "mine.theme", read);
    CHECK(p.empty());
    CHECK(t.name() == "Base"); // it says no name of its own
    CHECK(t.colour("ground") == zen::colors::black);
    CHECK(t.colour("panel") == zen::Color::hex(0x101010));
    CHECK(t.colour("accent") == zen::Color(255, 0, 0));
    CHECK(t.colour("line") == zen::Color(255, 0, 0, 128));
    CHECK(t.files().size() == 3);
    const Theme named = Theme::parse("theme Mine\nfrom base.theme\n", nullptr, "mine.theme", read);
    CHECK(named.name() == "Mine");
    std::vector<Problem> q;
    Theme::parse("from self.theme\n", &q, "self.theme", read);
    CHECK(q.size() == 1);
  }

  // Colours in every standard, as CSS Color 4 writes them.
  {
    namespace cs = living::colour;
    std::vector<Problem> p;
    const Theme t = Theme::parse("hsl: hsl(120 100% 25%)\n"
                                 "hsl-numbers: hsl(120deg 100 25)\n"
                                 "hsla: hsla(0, 100%, 50%, 0.5)\n"
                                 "hwb: hwb(0 0% 0%)\n"
                                 "hsv: hsv(240 100 100)\n"
                                 "lab: lab(54.29 80.80 69.89)\n"
                                 "lch: lch(54.29% 106.84 40.85)\n"
                                 "oklab: oklab(0.627955 0.224863 0.125846)\n"
                                 "oklch: oklch(62.7955% 0.257683 29.2339)\n"
                                 "turn: oklch(0.627955 0.257683 0.0812053turn)\n"
                                 "p3: color(display-p3 1 0 0)\n"
                                 "p3-inside: color(display-p3 0.5 0.5 0.5)\n"
                                 "linear: color(srgb-linear 0.214041 0.214041 0.214041)\n"
                                 "xyz: color(xyz 0.9505 1 1.089)\n"
                                 "rec: color(rec2020 100% 0% 0% / 50%)\n"
                                 "cmyk: cmyk(0 100% 100% 0)\n"
                                 "warm: kelvin(2700)\n"
                                 "day: kelvin(6504)\n",
                                 &p, "standards.theme");
    for (const auto& x : p) std::printf("  %s line %d: %s\n", x.file.c_str(), x.line, x.words.c_str());
    CHECK(p.empty());
    CHECK(t.colour("hsl") == zen::Color(0, 128, 0));
    CHECK(t.colour("hsl-numbers") == zen::Color(0, 128, 0));
    CHECK(t.colour("hsla") == zen::Color(255, 0, 0, 128));
    CHECK(t.colour("hwb") == zen::Color(255, 0, 0));
    CHECK(t.colour("hsv") == zen::Color(0, 0, 255));
    for (const char* red : {"lab", "lch", "oklab", "oklch", "turn", "cmyk"}) {
      if (!near(*t.colour(red), zen::Color(255, 0, 0))) std::printf("  %s is not red\n", red), ++failures;
    }
    CHECK(near(*t.colour("p3-inside"), zen::Color(128, 128, 128)));
    CHECK(near(*t.colour("linear"), zen::Color(128, 128, 128)));
    CHECK(near(*t.colour("xyz"), zen::Color(255, 255, 255)));
    CHECK(near(*t.colour("day"), zen::Color(255, 255, 255), 2));
    const zen::Color warm = *t.colour("warm");
    CHECK(warm.red == 255 && warm.green < 200 && warm.blue < warm.green); // a lamp's warm white
    // P3's red is wider than sRGB: kept exact, fitted for the screen with its hue nearly kept.
    const auto p3 = t.colour_in("p3", cs::Space::display_p3);
    CHECK(p3 && std::abs((*p3)[0] - 1) < 1e-9 && std::abs((*p3)[1]) < 1e-9);
    const zen::Color shown_p3 = *t.colour("p3");
    CHECK(shown_p3.red == 255 && shown_p3.green < 40 && shown_p3.blue < 40);
    const auto rec = t.exact("rec");
    CHECK(rec && std::abs(rec->a - 0.5) < 1e-9);
    // Not read: said by line.
    std::vector<Problem> q;
    Theme::parse("a: color(cielab 1 2 3)\nb: oklch(1 2)\nc: hsl(x 1 1)\nd: color(oklch 1 0 0)\n", &q);
    CHECK(q.size() == 4);
  }

  // Changes in OKLCH, mixing in a space, and what is readable.
  {
    namespace cs = living::colour;
    std::vector<Problem> p;
    const Theme t = Theme::parse("accent: oklch(0.6 0.15 250)\n"
                                 "pale: accent lightness 0.9\n"
                                 "grey: accent chroma 0\n"
                                 "turned: accent rotated 120\n"
                                 "set: accent hue 30deg\n"
                                 "pct: accent lightness 50%\n"
                                 "between: #ff0000 mixed #0000ff 0.5 in oklch\n"
                                 "between-lab: #ff0000 mixed #0000ff 0.5 in oklab\n"
                                 "plain: #ff0000 mixed #0000ff 0.5\n"
                                 "on-pale: readable(pale)\n"
                                 "on-dark: readable(#101010)\n"
                                 "best: readable(#ffffff, #ffff00, #333333, #777777)\n",
                                 &p);
    for (const auto& x : p) std::printf("  line %d: %s\n", x.line, x.words.c_str());
    CHECK(p.empty());
    const auto lch = [&](const char* n) { return *t.colour_in(n, cs::Space::oklch); };
    CHECK(std::abs(lch("pale")[0] - 0.9) < 1e-6 && std::abs(lch("pale")[2] - 250) < 1e-4); // OKLab's matrices are published to about 1e-7
    CHECK(lch("grey")[1] < 1e-6);
    CHECK(std::abs(lch("turned")[2] - 10) < 1e-4); // 250 + 120, round past 360
    CHECK(std::abs(lch("set")[2] - 30) < 1e-4);
    CHECK(std::abs(lch("pct")[0] - 0.5) < 1e-6);
    // Red and blue mixed in OKLCH keep their chroma round the hue circle; in sRGB they grey to purple.
    CHECK(lch("between")[1] > lch("plain")[1]);
    CHECK(lch("between")[1] > lch("between-lab")[1]);
    CHECK(t.colour("on-pale") == zen::colors::black);
    CHECK(t.colour("on-dark") == zen::colors::white);
    CHECK(t.colour("best") == zen::Color(0x33, 0x33, 0x33));
  }

  // What is under it counts where the theme says nothing, or says it so that it cannot be read; and what is worked out there
  // follows the names that the theme does say.
  {
    const std::string under = "ground: #000000\naccent: #0000ff\ntoday: accent faded 0.5\nline: #444444\n";
    std::vector<Problem> p;
    const Theme t = Theme::parse("accent: #ff0000\nline: #12345\n", &p, "a.theme", {}, under);
    CHECK(t.colour("ground") == zen::colors::black && t.value("ground")->under);
    CHECK(t.colour("today") == zen::Color(255, 0, 0, 128));
    CHECK(t.colour("line") == zen::Color::hex(0x444444));
    CHECK(p.size() == 1 && p[0].line == 2 && p[0].file == "a.theme");
    CHECK(t.files().size() == 1);
    CHECK(!t.value("accent")->under);
    // Of a file that this one is from, too.
    const Reader read = [](const std::string&) -> std::optional<std::string> { return "line: #111111\n"; };
    CHECK(Theme::parse("from b.theme\nline: nothing\n", nullptr, "a.theme", read, under).colour("line") == zen::Color::hex(0x111111));
    // Two that come from each other here have what they had there.
    const Theme round = Theme::parse("line: accent\naccent: line\n", nullptr, "a.theme", {}, under);
    CHECK(round.has("line") && round.has("accent"));
  }

  // It has bounds, and reaches them soon: a theme may be anybody's.
  {
    std::string deep = "a0: #fff\n";
    for (int i = 1; i < 400; ++i) deep = "a" + std::to_string(i) + ": a" + std::to_string(i - 1) + "\n" + deep;
    std::vector<Problem> p;
    Theme t = Theme::parse(deep, &p);
    CHECK(!p.empty() && t.has("a0"));
    p.clear();
    std::string round = "b0: b399\n";
    for (int i = 1; i < 400; ++i) round += "b" + std::to_string(i) + ": b" + std::to_string(i - 1) + " mixed b" + std::to_string((i * 7) % 400) + " 0.5\n";
    t = Theme::parse(round, &p);
    CHECK(!p.empty());
    p.clear();
    std::string many;
    for (int i = 0; i < 2000; ++i) many += "c" + std::to_string(i) + ": #abc\n";
    t = Theme::parse(many, &p);
    CHECK(t.names().size() == 500 && p.size() == 1 && p[0].line == 501);
    p.clear();
    t = Theme::parse(std::string(70000, '#') + "\naccent: #fff\n", &p);
    CHECK(t.names().empty() && p.size() == 1);
    p.clear();
    t = Theme::parse("long: " + std::string(600, 'a') + "\nnest: " + std::string("readable(readable(readable(readable(#fff))))") + "\n", &p);
    CHECK(p.size() == 1 && p[0].line == 1 && p[0].words.find("longer than 500") != std::string::npos && t.colour("nest") == zen::colors::white); // black on white, and white on that
    p.clear();
    t = Theme::parse("a: nan\nb: inf\nc: 1e300\nd: rgb(nan 1 1)\ne: oklch(0.5 1e300 0)\nf: #fff faded inf\ng: oklch(0.5 99999 0)\nh: kelvin(-5)\n", &p);
    CHECK(p.size() == 6 && t.has("g") && t.has("h"));
    CHECK(Theme::parse("\xef\xbb\xbf" "a: #fff\r\nb: a\r\n").names().size() == 2); // as some editors save it
  }

  // How a colour is said back, and how far one is from another.
  {
    CHECK(hex_of(zen::Color(1, 171, 255)) == "#01abff" && hex_of(zen::Color(1, 2, 3, 4)) == "#01020304");
    CHECK(contrast(zen::colors::white, zen::colors::black) > 20.9 && contrast(zen::colors::white, zen::colors::white) == 1);
    CHECK(lightness(zen::colors::black) < 0.001 && lightness(zen::colors::white) > 0.999);
  }

  if (failures) std::printf("%d theme cases failed\n", failures);
  else std::printf("all theme cases pass\n");
  return failures ? 1 : 0;
}
