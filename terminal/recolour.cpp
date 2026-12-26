// The window's colours changed where they are seen, in the mode in which its places are arranged: a right click asks which of those
// that stand there, and what a hand makes of it is written into the theme's file at each step, and taken back like any other.
#include "layers.hpp"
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

/// The right button on a thing asks for that very thing: its place is chosen, and its row in the list.
void Terminal::ask_colour(Vector2 at, int place) {
  if (!_edit || !place) return;
  choose_thing(place), look_through(), take_part(at);
}
void Terminal::choose_edge(int which) {
  if (_edit->chosen == which && _edit->line < 0) return take_part(_grasp->in()->mouse());
  choose_thing(which);
}
Rectangle Terminal::part_box(int place) const {
  if (place == Arrangement::top_row) return _head->box().grown(4);
  if (place == Arrangement::foot_bar && _desk_bar->count()) return {_desk_bar->box().x - 4, _desk_bar->box().y, _desk_bar->box().width + 8, _desk_bar->box().height};
  const auto it = std::ranges::find(_puts, place, &Arrangement::Put::place);
  return it == _puts.end() ? Rectangle{} : it->box;
}
std::string Terminal::name_of_part(int place) const {
  return place == Arrangement::top_row ? "The top row" : place == Arrangement::foot_bar ? "The bar below" : called(arrangement(), place);
}
void Terminal::take_part(Vector2 at) {
  if (const Seen* const s = seen_at(_edit->seen, at)) take_colour(s->name);
}
void Terminal::as_others(int place) {
  const Arrangement was = arrangement();
  for (const auto& [name, _] : was.colours(place)) arrangement().set(place, "color." + name, "");
  changed(name_of_part(place) + " in the colours of all others", was);
  _edit->asks = Editing::Asks::Nothing;
}

// ---- a look of its own ----

const Look& Terminal::plain_look(int place) const {
  const auto own = _own_looks.find(place);
  return _edit && _edit->everywhere ? _look_plain : own == _own_looks.end() ? _look_plain : own->second.plain;
}
const Look* Terminal::look_of(int place) {
  auto own = place == over_all ? std::vector<std::pair<std::string, std::string>>{} : (place < 0 ? arrangement() : holds(place)).colours(place);
  const bool tries = _edit && !_edit->tries.empty() && !_edit->everywhere && _edit->chosen == place;
  if (own.empty() && !tries) return _own_looks.erase(place) ? _pages_old = true : false, nullptr;
  std::string of = _edit ? "apart" : "";
  for (const auto& [name, is] : own) of += " " + name + is;
  if (tries) of += " tries " + _edit->colour + _edit->tries;
  OwnLook& it = _own_looks[place];
  if (it.of != of) {
    it.of = of, it.plain = Themes(themes_folder()).with_own(theme_now(), own);
    if (tries) own.emplace_back(_edit->colour, _edit->tries); // what is said last counts
    it.worn = tries ? Themes(themes_folder()).with_own(theme_now(), own) : it.plain;
    if (_edit) it.worn = told_apart(it.worn);
    it.worn.n = next_look(), _pages_old = true; // some of its words took their colour as they were built
  }
  return &it.worn;
}
std::optional<Color> Terminal::ground_of(int place) {
  const Look* const own = look_of(place);
  return own ? std::optional(own->zen.panel) : std::nullopt;
}

// ---- what the part that is chosen is made of ----

/// The window is drawn once more, for nobody to see, and each mark in it asked for its colour.
void Terminal::look_through() {
  const Rectangle box = part_box(_edit->chosen);
  Interface* const in = _grasp->in();
  if (box.height <= 0 || !in) return _edit->seen.clear(), _edit->made.clear(), void(_edit->made_is = 0);
  const Look* const own = look_of(_edit->chosen);
  std::string of = std::format("{} {} {} {} {} {}", _edit->chosen, look().n, own ? own->n : 0, box.x, box.y, box.width);
  if (!_edit->tries.empty() && !_edit->made.empty()) return; // what a thing is stays, whatever colour is held to it
  const auto now = std::chrono::steady_clock::now();
  if (of == _edit->of && now - _edit->read < std::chrono::milliseconds(300)) return; // a letter may have come
  _edit->of = std::move(of), _edit->read = now;
  Graphics g(in->size(), in->assets());
  in->draw(g);
  std::vector<Mark> all = read_ink(g.take_ink());
  // What lights up, and the list, are no part of it. The bar at the foot is drawn after them.
  const auto begins = std::ranges::find(all, Grasp::begins, &Mark::box), ends = std::ranges::find(all, Grasp::ends, &Mark::box);
  if (begins != all.end() && ends > begins) all.erase(begins, ends);
  _edit->seen = terminal::seen_in(all, own ? *own : look(), box, &_edit->behind);
  // The window itself is no mark. For the row at the top and the bar below it is what they stand on.
  if (_edit->chosen < 0 && !std::ranges::contains(_edit->seen, "ground", &Seen::name)) _edit->seen.insert(_edit->seen.begin(), Seen{"ground", "", box});
  // A row stays where it is for as long as that part is chosen: what comes to it comes at the end, and what goes leaves its row.
  std::vector<Made> made = std::exchange(_edit->made, {});
  if (std::exchange(_edit->made_is, _edit->chosen) != _edit->chosen) made.clear();
  for (Made& m : made) m.at.clear();
  for (Made& m : made_of(_edit->seen)) {
    const auto was = std::ranges::find_if(made, [&](const Made& w) { return w.name == m.name && w.meets == m.meets; });
    was == made.end() ? made.push_back(std::move(m)) : void(was->at = std::move(m.at));
  }
  _edit->made = std::move(made);
  _edit->elsewhere = made_of(terminal::seen_in(all, look(), {0, 0, width(), height()}));
}

/// Where the list covers the least: no window that lies over this one, nothing that is seen in its place, and rather its own place
/// than another. It stays where it is until somewhere else is clearly better.
Rectangle Terminal::palette_box() {
  const Rectangle p = part_box(_edit->chosen);
  if (p.height <= 0) return {-5000, -5000, 10, 10};
  const double letter = _grasp->letter(), gap = std::round(10 * _larger), title = title_tall(theme.text_size, _grasp->row());
  const Rectangle& all = _all_places;
  const double wide = std::min(std::round(letter * 46), all.width - 2 * gap), tall = std::min(_palette->tall(wide, _larger), all.height - 2 * gap);
  // It is put where there is room for the colours of a row as well, so that nothing moves from under the hand as they open.
  const double room = std::min(tall + (_edit->asks == Editing::Asks::Colour ? 0 : std::round(theme.text_size * 7)), all.height - 2 * gap);
  const std::vector<Rectangle> over = _panel->layers().covered();
  const auto common = [](const Rectangle& a, const Rectangle& b) { const Rectangle c = a.common(b); return std::max(0.0, c.width) * std::max(0.0, c.height); };
  // Near the hand, or near the place's title where that is not there; and not under it.
  if (_palette_at.width <= 0) _palette_hand = p.contains(_grasp->in()->mouse()) ? _grasp->in()->mouse() : Vector2{p.right(), p.y + title / 2};
  const Vector2 hand = _palette_hand;
  const auto cost = [&](const Rectangle& b) {
    double out = b.width * b.height - common(b, p); // another place's
    out += 0.4 * wide * std::hypot(std::max({b.x - hand.x, hand.x - b.right(), 0.0}), std::max({b.y - hand.y, hand.y - b.bottom(), 0.0}));
    if (b.grown(gap / 2).contains(hand)) out += b.width * b.height;
    for (const Rectangle& w : over) out += 6 * common(b, w);
    for (const Made& m : _edit->made)
      if (m.name != "panel")
        for (const Rectangle& r : m.at) out += 3 * common(b, r.grown(2));
    return out;
  };
  std::vector<Rectangle> may;
  const double top = p.y + title + gap;
  double under = top; // what is seen in it
  for (const Made& m : _edit->made)
    if (m.name != "panel")
      for (const Rectangle& r : m.at) under = std::max(under, r.bottom() + gap);
  const double least = p.x + gap, most = std::max(least, p.right() - wide - gap); // beside the hand, and in its place still
  for (const double x : {p.right() - wide - gap, p.x + gap, p.right() + gap, p.x - wide - gap, std::clamp(hand.x + 2 * gap, least, most), std::clamp(hand.x - wide - 2 * gap, least, most), all.right() - wide - gap, all.x + gap})
    for (const double y : {p.bottom() - room - gap, top, under, hand.y - gap, hand.y + 2 * gap, all.bottom() - room - gap, all.y + gap})
      may.push_back({std::round(std::clamp(x, all.x + gap, std::max(all.x + gap, all.right() - wide - gap))), std::round(std::clamp(y, all.y + gap, std::max(all.y + gap, all.bottom() - room - gap))), wide, room});
  Rectangle best = *std::ranges::min_element(may, {}, cost);
  const Rectangle stays{_palette_at.x, std::min(_palette_at.y, std::max(all.y + gap, all.bottom() - tall - gap)), wide, tall};
  if (_palette_at.width > 0 && cost(stays) < cost(best) + wide * tall * 0.5) return _palette_at = stays;
  best.height = tall;
  return _palette_at = best;
}

/// Colours that somebody might want there: those that go with the theme, and then all round, each so that one can tell it from the
/// next. What cannot be read is brought to what can as it is taken.
std::vector<std::vector<Color>> Terminal::wanted_colours(const Look& is, const std::string& name) const {
  const bool ground = is_ground(name), dark = is.zen.panel.brightness() < 0.5;
  const auto of = [&](const Color& c) { return as_oklch(c); };
  const double light = ground ? (dark ? 0.30 : 0.90) : dark ? 0.80 : 0.47, strong = ground ? (dark ? 0.07 : 0.055) : 0.13;
  std::vector<std::vector<Color>> out(2);
  const auto put = [](std::vector<Color>& to, const Color& c) {
    if (!std::ranges::contains(to, c)) to.push_back(c);
  };
  if (ground) {
    for (const Color& c : {is.zen.accent, is.good, is.ask, is.zen.danger, is.theirs}) put(out[0], of_oklch({light * (dark ? 0.85 : 1.02), strong * 0.6, of(c)[2]}));
    for (const Color& c : {is.zen.raised, is.title, is.zen.panel, is.zen.ground}) put(out[0], c);
  } else
    for (const Color& c : {is.zen.text, is.zen.faint, is.zen.accent, is.theirs, is.good, is.ask, is.zen.danger}) put(out[0], c);
  for (int i = 0; i < 12; ++i) put(out[1], of_oklch({light, strong, 20.0 + i * 30.0}));
  return out;
}

/// Seen from now on, and nothing is written; with none it is as it was.
void Terminal::try_colour(const std::string& value) {
  const bool all = !value.empty() && _edit->everywhere;
  if (all || (_edit->tries_all && value != _edit->tries)) {
    if (value == _edit->tries && _edit->tries_all) return;
    wear(told_apart(all ? Themes(themes_folder()).with_own(theme_now(), {{_edit->colour, value}}) : _look_plain));
    theme = [&] { Theme t = look().zen; return t.text_size = theme.text_size, t; }();
  }
  _edit->tries = value, _edit->tries_all = all;
}

void Terminal::draw_palette() {
  using Asks = Editing::Asks;
  const bool there = _edit && _edit->line < 0 && !(_drag && _drag->goes) && (_edit->asks == Asks::Nothing || _edit->asks == Asks::Colours || _edit->asks == Asks::Colour);
  if (!there) {
    if (_edit) try_colour(""), _edit->lit.clear();
    return _palette_is.clear(), _palette_rows.clear(), _palette_swatches.clear(), _palette_choices.clear(), _palette_at = {}, _palette->clear();
  }
  look_through();
  // A colour that the mouse is on is seen in its place at once, and is as it was when the mouse goes on.
  std::string tries;
  for (const Swatch* const s : _palette_swatches)
    if (s->at() && _grasp->in()->mouse() != _edit->rests) tries = hex_of(s->color());
  try_colour(tries);

  const int place = _edit->chosen;
  const Look& is = plain_look(place);
  const auto own = arrangement().colours(place);
  const auto name_of_row = [](const Made& m) { return m.name + "+" + m.meets; };
  std::string sign = std::format("{} {} {} {} {}", place, _themes_worn, _edit->everywhere, _edit->asks == Asks::Colour ? _edit->colour : "", _larger);
  for (const Made& m : _edit->made) sign += " " + name_of_row(m) + hex_of(worn(is, m.name).value_or(colors::black));
  for (const auto& [name, value] : own) sign += " " + name + value;
  if (sign != _palette_is && !_grasp->in()->held()) { // what was pressed is there still when it is let go
    _palette_is = sign, _palette_rows.clear(), _palette_swatches.clear(), _palette_choices.clear(), _palette->clear();
    const double k = _larger;
    _palette->background([] { return look().zen.raised; }).border([] { return look().rim; }, 1).rounded(6).padding({Palette::side * k, Palette::edge * k}).spacing(0);
    auto& head = _palette->add<Layout>().horizontal().width(fill()).spacing(14 * k).padding({4 * k, 0, 4 * k, 8 * k});
    head.add<Text>(name_of_part(place)).font("machine:monospace bold");
    head.add<Space>().width(fill());
    const auto choice = [this](Layout& in, const char* says, std::function<bool()> on, std::function<void()> take) { _palette_choices.push_back(&in.add<Choice>(says, std::move(on), std::move(take))); };
    choice(head, "only here", [this] { return _edit && !_edit->everywhere; }, [this] { colour_all(false); });
    choice(head, "everywhere", [this] { return _edit && _edit->everywhere; }, [this] { colour_all(true); });
    const auto places_with = [this](const std::string& name) { // of those that one sees
      const auto all = std::ranges::find_if(_edit->elsewhere, [&](const Made& m) { return m.name == name && m.meets.empty(); });
      return std::ranges::count_if(_puts, [&](const Arrangement::Put& p) { return all != _edit->elsewhere.end() && std::ranges::any_of(all->at, [&](const Rectangle& r) { const Rectangle c = p.box.common(r); return c.width > 2 && c.height > 2; }); });
    };
    const auto says = [place](const std::string& name) { return place < 0 && name == "ground" ? "Its ground" : std::string(std::ranges::find(look_names(), name, [](const LookName& n) { return std::string(n.name); })->here); };
    for (std::size_t i = 0; i < _edit->made.size(); ++i) {
      const Made& m = _edit->made[i];
      const bool its_own = std::ranges::contains(own, m.name, &std::pair<std::string, std::string>::first), chosen = _edit->asks == Asks::Colour && m.meets.empty() && _edit->colour == m.name;
      auto& row = _palette->add<ColourRow>(worn(is, m.name).value_or(colors::black), m.meets.empty() ? says(m.name) : "where `" + m.name + "` and `" + m.meets + "` meet", !m.meets.empty() ? "" : _edit->brought == m.name ? "as near as words can be read" : _edit->everywhere ? std::format("in {}", places_with(m.name)) : its_own ? "its own" : "", chosen, [this, name = m.name] {
        _edit->asks == Editing::Asks::Colour && _edit->colour == name ? void(_edit->asks = Editing::Asks::Nothing) : take_colour(name);
      });
      row.width(fill());
      _palette_rows.emplace_back(&row, i);
      if (!chosen) continue;
      auto& under = _palette->add<Layout>().width(fill()).padding({12 * k, 6 * k, 4 * k, 10 * k}).spacing(6 * k);
      const auto rows = wanted_colours(is, m.name);
      for (const std::vector<Color>& each : rows) {
        auto& line = under.add<Layout>().wrap().width(fill()).spacing(5 * k).line_spacing(5 * k);
        for (const Color& c : each) {
          Swatch& s = line.add<Swatch>(c, hex_of(c) == hex_of(worn(is, m.name).value_or(colors::black)), [this, value = hex_of(c)] { _edit ? give_colour(value, "of another colour") : void(); });
          _palette_swatches.push_back(&s);
        }
      }
      auto& turns = under.add<Layout>().wrap().width(fill()).spacing(12 * k).line_spacing(4 * k);
      add_deeds(turns, deeds_of_colours(), arrangement().buttons, [] { return true; }, [] {});
    }
    if (_edit->behind) _palette->add<Layout>().padding({4 * k, 6 * k, 4 * k, 0}).add<Text>(_edit->behind == 1 ? "One more thing has a colour that is mixed." : std::format("{} more things have colours that are mixed.", _edit->behind)).font("machine:monospace").faint();
    // It is there always, and only does nothing where there is none of its own: so nothing moves as the first is given.
    choice(_palette->add<Layout>().padding({4 * k, 8 * k, 4 * k, 0}), "in the colours of all others", [none = own.empty()] { return none; }, [this, place, none = own.empty()] { none ? void() : as_others(place); });
  }

  // The mouse on a row lights up what it is about; and on such a thing in the place, its row.
  // While it only rests there, the keys go before it.
  const Vector2 mouse = _grasp->in()->mouse();
  const bool moved = mouse != _edit->rests;
  std::string lit;
  for (const auto& [row, i] : _palette_rows)
    if (moved && row->at()) lit = name_of_row(_edit->made[i]);
  if (moved && lit.empty() && !_palette->box().contains(mouse) && part_box(place).contains(mouse))
    if (const Seen* const s = seen_at(_edit->seen, mouse)) lit = s->name + "+" + s->meets;
  if (lit.empty() && _edit->asks == Asks::Colours && _edit->row >= 0 && _edit->row < int(_edit->made.size())) lit = name_of_row(_edit->made[std::size_t(_edit->row)]);
  _edit->lit = lit;
  for (const auto& [row, i] : _palette_rows) row->lit = name_of_row(_edit->made[i]) == lit;
}

void Terminal::colour_all(bool everywhere) {
  _edit->everywhere = everywhere, _edit->brought.clear();
  if (_edit->asks == Editing::Asks::Colour) take_colour(_edit->colour); // it may be another one there
}
void Terminal::take_colour(const std::string& name) {
  if (_edit) _edit->asks = Editing::Asks::Colour, _edit->colour = name, _edit->colour_seen = worn(plain_look(_edit->chosen), name).value_or(colors::black), _edit->colour_is = as_oklch(_edit->colour_seen);
}

std::string Terminal::about_colour() const {
  const Color c = worn(plain_look(_edit->chosen), _edit->colour).value_or(colors::black);
  return std::format("{}, `{}`: {}", briefly(_edit->colour), _edit->colour, hex_of(c));
}
std::string Terminal::kept_in() const {
  if (!_edit->everywhere) return "Only here: " + name_of_part(_edit->chosen) + ". It stays so under every theme.";
  const Themes themes(themes_folder());
  return themes.file_of(theme_now()).empty() ? "`" + theme_now() + "` came with WeaverOS and stays as it is: the first change begins a theme of your own from it." : "It is kept in " + theme_now() + ".theme.";
}

std::vector<Deed> Terminal::deeds_of_colours() {
  std::vector<Deed> out;
  const bool own = !_edit->everywhere && !arrangement().colours(_edit->chosen).empty();
  if (_edit->asks == Editing::Asks::Colours) {
    out.push_back({"e", _edit->everywhere ? "Only here" : "Everywhere", [this] { colour_all(!_edit->everywhere); }});
    if (own) out.push_back({"o", "In the colours of all others", [this] { as_others(_edit->chosen); }});
  }
  if (_edit->asks != Editing::Asks::Colour) return out;
  const auto turns = [this](double l, double c, double h, const char* run) { return [this, l, c, h, run = std::string(run)] { turn_colour(l, c, h, run); }; };
  out.push_back({"l", "Lighter", turns(0.012, 0, 0, "l")});
  out.push_back({"d", "Darker", turns(-0.012, 0, 0, "d")});
  out.push_back({"m", "More colour", turns(0, 0.008, 0, "m")});
  out.push_back({"g", "Greyer", turns(0, -0.008, 0, "g")});
  out.push_back({"h", "Hue", turns(0, 0, 8, "h")});
  if (!_edit->everywhere) {
    if (own && std::ranges::contains(arrangement().colours(_edit->chosen), _edit->colour, &std::pair<std::string, std::string>::first)) out.push_back({"o", "As the others", [this] { give_colour("", "as in the others"); }});
  } else if (!Themes(themes_folder()).said(theme_now(), _edit->colour).empty()) out.push_back({"o", "As in `dark`", [this] { give_colour("", "as in `dark`"); }, false, "its row is taken out"});
  return out;
}

void Terminal::turn_colour(double lightness, double chroma, double hue, const std::string& run) {
  if (const Color now = worn(plain_look(_edit->chosen), _edit->colour).value_or(colors::black); now != _edit->colour_seen) take_colour(_edit->colour); // it was changed from elsewhere
  auto is = _edit->colour_is;
  if (is[1] < 0.004 && chroma > 0) is[2] = as_oklch(look().zen.accent)[2]; // a grey has no hue: it takes that of where one is
  if (is[1] < 0.004 && hue != 0) return notice("a grey has no hue: more colour first");
  is = turned(is, lightness, chroma, hue);
  give_colour(hex_of(of_oklch(is)), lightness > 0 ? "lighter" : lightness < 0 ? "darker" : chroma > 0 ? "with more colour" : chroma < 0 ? "greyer" : "of another hue", run);
  if (_edit && worn(plain_look(_edit->chosen), _edit->colour) == of_oklch(is)) _edit->colour_is = is; // and not what is left of it in steps of 255
}

void Terminal::give_colour(const std::string& value, const std::string& did, const std::string& run) {
  const std::string name = _edit->colour;
  _edit->rests = _grasp->in()->mouse(), try_colour("");
  if (!_edit->everywhere) { // in the row of the place, as its other options are
    const int place = _edit->chosen;
    const Arrangement before = arrangement();
    arrangement().set(place, "color." + name, value);
    (void)look_of(place);
    const Color seen = worn(plain_look(place), name).value_or(colors::black);
    _edit->brought.clear();
    if (!value.empty() && hex_of(seen) != value) {
      arrangement().set(place, "color." + name, hex_of(seen));
      run.empty() ? void(_edit->brought = name) : notice("no further: words could not be read then");
    }
    std::string its = known(name).here;
    its[0] = char(std::tolower(std::uint8_t(its[0])));
    changed(name_of_part(place) + ": " + its + " " + did, before, run.empty() ? "" : "colour " + name + run);
    return take_colour(name);
  }
  const Themes themes(themes_folder());
  const std::string was = theme_now();
  const Colouring before{was, name, themes.said(was, name)};
  Colouring now{was, name, value};
  if (themes.file_of(was).empty()) { // one that came with WeaverOS stays as it is
    std::error_code none;
    std::filesystem::create_directories(themes.folder(), none);
    now.theme = themes.free_name(was + "-mine");
    if (!write_text(themes.folder() / zen::detail::path_of(now.theme + ".theme"), themes.fresh(now.theme, was))) return notice(now.theme + ".theme could not be written");
    say(Said::By::Terminal, "", "Your own theme is begun with it, `" + now.theme + "`, and it stays. `theme " + was + "` goes back.");
  }
  if (!put_colour(now)) return;
  // By hand nothing is made that words cannot be read on: it stops where that would begin, and says so.
  if (const Color seen = worn(_look_plain, name).value_or(colors::black); !value.empty() && hex_of(seen) != value) now.value = hex_of(seen), (void)put_colour(now), notice("no further: words could not be read then");
  _arranged[_full].steps.did("`" + name + "` " + did, arrangement(), before, now, run.empty() ? "" : "colour " + name + run);
  take_colour(name);
}

bool Terminal::put_colour(const Colouring& c) {
  const Themes themes(themes_folder());
  if (const auto file = themes.file_of(c.theme); !file.empty()) {
    if (const std::string is = themes.text(c.theme), then = Themes::with(is, c.name, c.value); then != is && !write_text(file, then)) return notice(c.theme + ".theme could not be written"), false;
  }
  if (small(c.theme) != small(theme_now())) wear_by_hand(c.theme);
  wear_theme(true);
  return true;
}

} // namespace terminal
