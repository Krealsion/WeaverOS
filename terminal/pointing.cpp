#include "pointing.hpp"
#include "editor.hpp"
#include "look.hpp"

#include <zengine/font.hpp>
#include <zengine/ui/interface.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace terminal {

using namespace zen;
using Clock = std::chrono::steady_clock;

namespace {
constexpr auto rests = std::chrono::milliseconds(280); ///< so long before the card comes: who only passes over it wants none
constexpr auto gone = std::chrono::milliseconds(120);
std::size_t letters_in(const std::string& s) { return std::size_t(std::ranges::count_if(s, [](char c) { return (std::uint8_t(c) & 0xc0) != 0x80; })); }
} // namespace

namespace {
/// Words just as they are, every space too, broken only where there is no more room.
class Exact : public Component {
public:
  Exact(std::string words, bool strong) : _words(std::move(words)), _strong(strong) {}
  std::string words() const override { return _words; }

protected:
  const char* face() const { return _strong ? "machine:monospace bold" : mono; }
  double letter() const { return font(face())->advance(U'0', theme().text_size); }
  double tall() const { return font(face())->line_height(theme().text_size); }
  std::vector<std::pair<std::size_t, std::size_t>> rows(double wide) const { return broken(_words, std::size_t(std::max(8.0, wide / letter()))); }
  double fit_width(double widest) override {
    std::size_t most = 0;
    for (const auto& [from, to] : rows(widest)) most = std::max(most, letters_in(_words.substr(from, to - from)));
    return std::min(widest, double(most) * letter() + 1);
  }
  double fit_height(double wide) override { return double(rows(wide + 1).size()) * tall(); }
  bool covers() const override { return true; } // it is read, and a press on it does nothing
  void draw(Graphics& g) override {
    const auto fixed = g.font(face());
    double y = inside().y;
    for (const auto& [from, to] : rows(inside().width + 1)) g.draw_text(std::string_view(_words).substr(from, to - from), {inside().x, y}, theme().text_size, _strong ? theme().text : theme().faint), y += tall();
  }

private:
  std::string _words;
  bool _strong;
};
/// Something to do, with the key at its right end that does the same: they stand under one another, and are learnt by the way.
class Keyed : public Button {
public:
  Keyed(std::string words, std::string key) : Button(Words(std::move(words))), _key(std::move(key)) {}
  std::string words() const override { return Button::words() + "   " + _key; }

protected:
  double size() const { return theme().text_size; }
  double fit_width(double widest) override { return Button::fit_width(widest) + size() * 2.5 + font("machine:monospace bold")->width(_key, size()); }
  void draw(Graphics& g) override {
    Button::draw(g);
    const auto fixed = g.font("machine:monospace bold");
    g.draw_text(_key, inside(), size(), look().on_key, Align::End);
  }

private:
  std::string _key;
};
} // namespace

void Hands::open(Interface& in, std::vector<MenuRow> rows, Vector2 at) {
  // Zengine's own menu, for how it opens, closes and is gone through by the arrows; with rows of ours in it.
  in.open_menu({{"", {}}}, at);
  Layout* const menu = in.open_menu_now();
  if (!menu) return;
  menu->clear();
  const double size = in.theme().text_size;
  menu->padding({size * 0.5, size * 0.5}).spacing(2).background([] { return look().title; }).border([] { return look().rim; }, 1); // over a place it is to be another ground
  Component* first = nullptr;
  for (MenuRow& r : rows) {
    if (r.line_before) menu->add<Divider>().margin({0, size * 0.25});
    if (!r.act) {
      menu->add<Exact>(std::move(r.words), r.strong).padding({size * 0.8, size * 0.12}).width(fill());
      continue;
    }
    Button& it = r.key.empty() ? menu->add<Button>(Words(std::move(r.words))) : menu->add<Keyed>(std::move(r.words), std::move(r.key));
    auto& b = it.quiet().padding({size * 0.8, size * 0.35}).width(fill()).text_align(Align::Start).text_size(std::round(size * 0.95)).enabled_when(Live<bool>(r.enabled)).on_click([&in, act = std::move(r.act)] {
      in.close_menu();
      act();
    });
    if (!first && r.enabled) first = &b;
  }
  if (first) in.focus(first, false);
}

void Hands::at(const Thing* one, const std::vector<Thing>& all, const std::string& from, const Rectangle& box) {
  const auto now = Clock::now();
  if (!one) return void(pointed.reset());
  if (!is_at(*one, from)) {
    pointed = Pointed{*one, from, box, now, now};
  }
  pointed->box = box, pointed->seen = now;
}

void Hands::draw(Graphics& g, const Theme& t, const Rectangle& b, bool on) const { draw_one(g, t, b, on, rims); }
void Hands::draw_one(Graphics& g, const Theme& t, const Rectangle& b, bool on, bool rims) {
  if (on) g.fill_rectangle({b.x - 2, b.y + 1, b.width + 4, b.height - 1}, look().picked, 3);
  if (rims) g.draw_rectangle({b.x - 3, b.y + 1, b.width + 6, b.height - 2}, on ? t.accent : look().rim, on ? 2 : 1, 4);
  else g.fill_rectangle({b.x, b.bottom() - 1, b.width, on ? 2.0 : 1.0}, on ? t.accent : look().theirs);
}

ThingCard::ThingCard(Hands* hands, std::function<std::vector<Row>(const Hands::Pointed&)> tell) : _hands(hands), _tell(std::move(tell)) {}

std::string ThingCard::words() const {
  std::string out;
  for (const Row& r : _rows) out += (out.empty() ? "" : "\n") + r.words;
  return out;
}

void ThingCard::update(double) {
  const auto now = Clock::now();
  if (_hands->pointed && now - _hands->pointed->seen > gone) _hands->pointed.reset(); // the mouse is over something else, or out of the window
  const auto& p = _hands->pointed;
  if (!p || p->quiet || now - p->since < rests || (ui() && (ui()->open_menu_now() || ui()->held()))) return _rows.clear(), _for.reset();
  if (_for && _for->thing == p->thing && _for->from == p->from && now - _told < std::chrono::milliseconds(500)) return void(_for = p);
  _for = p, _told = now, _rows = _tell(*p); // as it is now, and once more in a while: a session comes up, a file goes
}

void ThingCard::draw(Graphics& g) {
  if (!_for || _rows.empty()) return;
  const Theme& t = theme();
  const double size = t.text_size, w = font(mono)->advance(U'0', size), h = font(mono)->line_height(size), in = std::round(size * 0.55);
  const Rectangle& at = _for->box;
  // Under it, or over it where there is no room: never on it, as that is what is being read. Of rows that belong together the
  // others are read next, so there it stands beside them, and is as narrow as that wants, or over them.
  const double right = (box().right() - 4 - at.right() - 24 - in * 2) / w;
  const bool rows_follow = _for->thing.steps.size() > 1, beside = rows_follow && right >= 40;
  const auto across = std::size_t(std::clamp(beside ? right : (box().width - in * 2 - 8) / w, 20.0, 96.0));
  std::vector<std::pair<std::string, Row::Tone>> rows;
  std::size_t widest = 0;
  for (const Row& r : _rows)
    for (const auto& [from, to] : broken(r.words, across)) rows.emplace_back(r.words.substr(from, to - from), r.tone), widest = std::max(widest, letters_in(rows.back().first));
  const double wide = double(widest) * w + in * 2, tall = double(rows.size()) * h + in * 1.6;
  const double x = beside ? at.right() + 24 : std::clamp(at.x - in, box().x + 4, std::max(box().x + 4, box().right() - wide - 4));
  const double y = beside ? std::clamp(at.y - in * 0.8 - h, box().y + 4, std::max(box().y + 4, box().bottom() - tall - 4)) : (rows_follow && at.y - tall - 5 > box().y + 4) || at.bottom() + 5 + tall > box().bottom() - 4 ? std::max(box().y + 4, at.y - tall - 5) : at.bottom() + 5;
  g.fill_rectangle({x + 2, y + 3, wide, tall}, colors::black.faded(0.35), 6);
  g.fill_rectangle({x, y, wide, tall}, t.raised, 6);
  g.draw_rectangle({x, y, wide, tall}, look().rim, 1, 6);
  double row = y + in * 0.8;
  for (const auto& [words, tone] : rows) {
    const auto fixed = g.font(tone == Row::Tone::Strong ? "machine:monospace bold" : mono);
    g.draw_text(words, {x + in, row}, size, tone == Row::Tone::Faint ? t.faint : tone == Row::Tone::Look ? amber(t) : t.text), row += h;
  }
}

} // namespace terminal
