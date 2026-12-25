// The window's colours changed where they are seen, in the mode in which its places are arranged: a right click asks which of those
// that stand there, and what a hand makes of it is written into the theme's file at each step, and taken back like any other.
#include "line_words.hpp"
#include "terminal.hpp"
#include "themes.hpp"

#include <zengine/ui/interface.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace terminal {

using namespace zen;
using living::theme::hex_of;

namespace {
const LookName& known(const std::string& name) { return *std::ranges::find(look_names(), name, [](const LookName& n) { return std::string(n.name); }); }
/// "The row that is chosen": what it is for, as far as a menu wants it.
std::string briefly(const std::string& name) {
  std::string out = known(name).says;
  out = out.substr(0, out.find_first_of(",:"));
  out[0] = char(std::toupper(std::uint8_t(out[0])));
  return out;
}
bool is_ground(const std::string& name) { return std::ranges::any_of(grounds_of(look()), [&](const Ground& g) { return name == g.name; }) || name == "line" || name == "rim"; }
} // namespace

void Terminal::ask_colour(Vector2 at, int place) {
  if (!_edit) return;
  std::vector<std::string> there{"ground"};
  if (const auto in = _in.find(place); in != _in.end()) there = in->second.view->colours_at(at);
  else if (place && place == arrangement().you()) there = _where->box().contains(at) ? std::vector<std::string>{"field", "rim", "text", "accent"} : std::vector<std::string>{"panel", "text", "faint", "accent", "theirs", "danger", "line"};
  std::vector<MenuRow> rows{{.words = "Another colour for", .strong = true}};
  for (const std::string& name : there) rows.push_back({.words = briefly(name), .act = [this, name] { take_colour(name); }, .line_before = &name == &there.front()});
  rows.push_back({.words = "Something else", .act = [this] { if (_edit) _edit->asks = Editing::Asks::Colours; }, .line_before = true});
  Hands::open(*_grasp->in(), std::move(rows), at);
}

void Terminal::take_colour(const std::string& name) {
  if (_edit) _edit->asks = Editing::Asks::Colour, _edit->colour = name, _edit->colour_seen = worn(look(), name).value_or(colors::black), _edit->colour_is = as_oklch(_edit->colour_seen);
}

std::string Terminal::about_colour() const {
  const Color c = worn(look(), _edit->colour).value_or(colors::black);
  return std::format("{}, `{}`: {}", briefly(_edit->colour), _edit->colour, hex_of(c));
}
std::string Terminal::kept_in() const {
  const Themes themes(themes_folder());
  return themes.file_of(theme_now()).empty() ? "`" + theme_now() + "` came with WeaverOS and stays as it is: the first change begins a theme of your own from it." : "It is kept in " + theme_now() + ".theme.";
}

std::vector<Deed> Terminal::deeds_of_colours() {
  std::vector<Deed> out;
  if (_edit->asks == Editing::Asks::Colours) {
    static constexpr const char* marks = "asdfghjklqwertuiopvbnm"; // without y and z, which go back and forth
    for (std::size_t i = 0; const LookName& n : look_names())
      if (std::string(n.name) != "rounded") out.push_back({std::string(1, marks[i++]), n.name, [this, name = std::string(n.name)] { take_colour(name); }});
    return out;
  }
  const auto turns = [this](double l, double c, double h, const char* run) { return [this, l, c, h, run = std::string(run)] { turn_colour(l, c, h, run); }; };
  out.push_back({"l", "Lighter", turns(0.012, 0, 0, "l")});
  out.push_back({"d", "Darker", turns(-0.012, 0, 0, "d")});
  out.push_back({"m", "More colour", turns(0, 0.008, 0, "m")});
  out.push_back({"g", "Greyer", turns(0, -0.008, 0, "g")});
  out.push_back({"h", "Hue", turns(0, 0, 8, "h")});
  if (!Themes(themes_folder()).said(theme_now(), _edit->colour).empty()) out.push_back({"o", "As in `dark`", [this] { give_colour("", "as in `dark`"); }, false, "its row is taken out"});
  return out;
}

void Terminal::turn_colour(double lightness, double chroma, double hue, const std::string& run) {
  if (const Color now = worn(look(), _edit->colour).value_or(colors::black); now != _edit->colour_seen) take_colour(_edit->colour); // it was changed from elsewhere
  auto is = _edit->colour_is;
  if (is[1] < 0.004 && chroma > 0) is[2] = as_oklch(look().zen.accent)[2]; // a grey has no hue: it takes that of where one is
  if (is[1] < 0.004 && hue != 0) return notice("a grey has no hue: more colour first");
  is = turned(is, lightness, chroma, hue);
  give_colour(hex_of(of_oklch(is)), lightness > 0 ? "lighter" : lightness < 0 ? "darker" : chroma > 0 ? "with more colour" : chroma < 0 ? "greyer" : "of another hue", run);
  if (_edit && worn(look(), _edit->colour) == of_oklch(is)) _edit->colour_is = is; // and not what is left of it in steps of 255
}

void Terminal::give_colour(const std::string& value, const std::string& did, const std::string& run) {
  const Themes themes(themes_folder());
  const std::string name = _edit->colour, was = theme_now();
  const Colouring before{was, name, themes.said(was, name)};
  Colouring now{was, name, value};
  if (themes.file_of(was).empty()) { // one that came with WeaverOS stays as it is
    std::error_code none;
    std::filesystem::create_directories(themes.folder(), none);
    now.theme = themes.free_name(was + "-mine");
    if (!write_text(themes.folder() / zen::detail::path_of(now.theme + ".theme"), themes.fresh(now.theme, was))) return notice(now.theme + ".theme could not be written");
    say(Said::By::Terminal, "", "Your own theme is begun with it: `" + now.theme + "`. To keep it: `config open`, and write `colors = " + now.theme + "`. `theme " + was + "` goes back.");
  }
  if (!put_colour(now)) return;
  // By hand nothing is made that words cannot be read on: it stops where that would begin, and says so.
  if (const Color seen = worn(look(), name).value_or(colors::black); !value.empty() && hex_of(seen) != value) now.value = hex_of(seen), (void)put_colour(now), notice("no further: words could not be read then");
  _arranged[_full].steps.did("`" + name + "` " + did, arrangement(), before, now, run.empty() ? "" : "colour " + name + run);
  take_colour(name);
}

bool Terminal::put_colour(const Colouring& c) {
  const Themes themes(themes_folder());
  if (const auto file = themes.file_of(c.theme); !file.empty()) {
    if (const std::string is = themes.text(c.theme), then = Themes::with(is, c.name, c.value); then != is && !write_text(file, then)) return notice(c.theme + ".theme could not be written"), false;
  }
  _tried = small(c.theme) == small(_options.words("colors")) ? "" : c.theme;
  wear_theme(true);
  return true;
}

/// Round the hues as light and as strong as it is now, and what is grey: for a click.
void Terminal::add_swatches(Layout& to) {
  const auto now = as_oklch(worn(look(), _edit->colour).value_or(colors::black));
  const double strong = std::max(now[1], is_ground(_edit->colour) ? 0.028 : 0.11);
  to.add<Swatch>(of_oklch(now), true, nullptr);
  for (int i = -1; i < 12; ++i) {
    const std::string is = hex_of(of_oklch({now[0], i < 0 ? 0 : strong, i * 30.0}));
    to.add<Swatch>(of_oklch({now[0], i < 0 ? 0 : strong, i * 30.0}), false, [this, is] { if (_edit) give_colour(is, "of another colour"); });
  }
}

} // namespace terminal
