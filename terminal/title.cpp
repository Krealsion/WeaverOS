#include "title.hpp"
#include "look.hpp"

#include <zengine/ui/interface.hpp>

#include <algorithm>
#include <cmath>

namespace terminal {

using namespace zen;

namespace {
constexpr const char *mono = "machine:monospace", *bold = "machine:monospace bold";
}

const char* called(TitleDeed::Sign sign) {
  static constexpr const char* names[] = {"Settings", "Minimise", "Maximise", "Close"};
  return names[int(sign)];
}

double title_tall(double size, double row) { return std::round(size * 0.3) * 1.4 + row + std::round(size * 0.12); }

void draw_title(Graphics& g, const Theme& t, const Rectangle& box, double tall, bool lit, bool live, bool alone) {
  const double y = box.y + tall, round = std::min(t.rounded, tall / 2);
  const Color title = lit && look().parted ? look().chosen : look().title;
  g.fill_rectangle({box.x, box.y, box.width, tall}, title, round);
  if (!alone) g.fill_rectangle({box.x, y - round, box.width, round}, title); // round above, and straight where the place goes on
  if (live || lit || !look().parted) g.fill_rectangle({box.x, y, box.width, live || lit ? 2.0 : 1.0}, live ? look().ask : lit ? t.accent : t.line);
}

void draw_wheel(Graphics& g, Vector2 c, double size, double thick, Color ink, Color ground) {
  const double r = size * 0.62;
  for (int i = 0; i < 8; ++i) {
    const double a = 3.14159265 / 4 * i;
    g.draw_line({c.x + std::cos(a) * r * 0.62, c.y + std::sin(a) * r * 0.62}, {c.x + std::cos(a) * r, c.y + std::sin(a) * r}, ink, thick * 1.7);
  }
  g.fill_circle(c, r * 0.72, ink);
  g.fill_circle(c, r * 0.34, ground);
}

/// One of them. It has all of the title's height to be hit, and more room to its sides than its sign takes.
class TitleSign : public Component {
public:
  TitleSign(TitleSigns& in, TitleDeed d) : _in(in), _d(std::move(d)) {
    on_click([this] { _d.act(); });
    tooltip(zen::Words(std::function<std::string()>([this] { return there() ? _d.says() : std::string(); })));
  }
  std::string words() const override { return {}; } // it is a sign: what a place says is what its words say
  const TitleDeed& deed() const { return _d; }
  bool has() const { return !_d.has || _d.has(); }
  bool fits = true; ///< there is room for it
  /// It is to be seen, and can be pressed.
  bool there() const { return has() && fits && !_in._away && (_in._over || !_in._crowded); }

protected:
  bool covers() const override { return there(); }
  bool takes_focus() const override { return false; }
  Cursor cursor(Vector2) const override { return Cursor::Hand; }
  void update(double dt) override { _warm = std::clamp(_warm + (hovered() && there() ? dt : -dt) * 8, 0.0, 1.0); }
  void draw(Graphics& g) override {
    if (!there()) return;
    const Theme& t = theme();
    const bool closes = _d.sign == TitleDeed::Sign::Close;
    const Rectangle ground{box().x + 1, box().y + 2, box().width - 2, box().height - 4};
    if (_in._buttons) g.fill_rectangle(ground, t.raised.mixed(look().hover, _warm), t.rounded * 0.5), g.draw_rectangle(ground, look().rim, 1, t.rounded * 0.5);
    else if (_warm > 0) g.fill_rectangle(ground, look().hover.faded(_warm), t.rounded * 0.5);
    const Color calm = _in._over || _in._buttons ? t.faint : t.faint.faded(0.55);
    const Color ink = calm.mixed(closes ? t.danger : t.text, _warm);
    const double s = std::round(t.text_size * 0.66), thick = std::max(1.0, t.text_size / 11);
    const Vector2 c{std::round(box().center().x), std::round(box().center().y)};
    const double x0 = c.x - std::round(s / 2), y0 = c.y - std::round(s / 2), x1 = x0 + s, y1 = y0 + s;
    switch (_d.sign) {
    case TitleDeed::Sign::Minimise: g.fill_rectangle({x0, y1 - std::max(1.0, std::round(thick)), s, std::max(1.0, std::round(thick * 1.3))}, ink); break;
    case TitleDeed::Sign::Maximise:
      if (_d.on && _d.on()) { // two, one over the other: it goes back
        const double by = std::max(2.0, std::round(s * 0.26));
        g.draw_rectangle({x0, y0 + by, s - by, s - by}, ink, thick, 1);
        g.draw_line({x0 + by, y0 + by}, {x0 + by, y0}, ink, thick), g.draw_line({x0 + by, y0}, {x1, y0}, ink, thick), g.draw_line({x1, y0}, {x1, y1 - by}, ink, thick), g.draw_line({x1, y1 - by}, {x1 - by, y1 - by}, ink, thick);
      } else g.draw_rectangle({x0, y0, s, s}, ink, thick, 1);
      break;
    case TitleDeed::Sign::Close: g.draw_line({x0, y0}, {x1, y1}, ink, thick), g.draw_line({x1, y0}, {x0, y1}, ink, thick); break;
    case TitleDeed::Sign::Settings:
      draw_wheel(g, c, s, thick, ink, (_in._buttons ? t.raised : look().title).mixed(look().hover, _warm));
      if (_d.on && _d.on()) g.fill_rectangle({x0 - 1, box().bottom() - 3, s + 2, 2}, t.accent);
      break;
    }
  }

private:
  TitleSigns& _in;
  TitleDeed _d;
  double _warm = 0;
};

TitleSigns::TitleSigns() { horizontal(); }
void TitleSigns::are(std::vector<TitleDeed> deeds) {
  clear(), _all.clear();
  for (TitleDeed& d : deeds) _all.push_back(&add<TitleSign>(*this, std::move(d)));
}
double TitleSigns::each() const { return std::round(theme().text_size * 1.9); }
double TitleSigns::wide() const { return double(_fit) * each(); }
void TitleSigns::stand(const Rectangle& title, double words, bool buttons, bool away) {
  _title = title, _buttons = buttons, _away = away;
  // Where not all have room, settings goes first and close last.
  _fit = std::min(std::size_t(std::max(0.0, title.width / each())), std::size_t(std::ranges::count_if(_all, &TitleSign::has)));
  std::size_t left = _fit;
  for (auto s = _all.rbegin(); s != _all.rend(); ++s) (*s)->fits = (*s)->has() && left > 0, left -= (*s)->fits;
  _crowded = words + wide() > title.width;
  const Vector2 mouse = ui() ? ui()->mouse() : Vector2{-1, -1};
  _over = title.contains(mouse);
  for (TitleSign* s : _all) s->size(s->fits ? each() : 0, title.height);
}
Rectangle TitleSigns::seen() const {
  if (_all.empty() || std::ranges::none_of(_all, &TitleSign::there)) return {};
  const double w = wide();
  return {_title.right() - w, _title.y, w, _title.height};
}
std::vector<std::pair<std::string, Rectangle>> TitleSigns::spots() const {
  std::vector<std::pair<std::string, Rectangle>> out;
  for (const TitleSign* s : _all)
    if (s->there()) out.emplace_back(called(s->deed().sign), s->box());
  return out;
}

YouTitle::YouTitle() {
  _words = &add<Layout>().horizontal().width(fill());
  _signs = &add<TitleSigns>();
  _signs->pin(Spot::TopRight);
}
void YouTitle::show(const std::string& at, const std::string& name) {
  const std::string is = at + "\x01" + name + std::to_string(theme().text_size);
  if (is == _is) return;
  _is = is, _words->clear();
  const double w = font(mono)->advance(U'0', theme().text_size), gap = std::round(theme().text_size * 0.3);
  padding({w * 1.2, gap * 1.4, w * 1.2, 0});
  _words->spacing(w);
  if (!at.empty()) _words->add<Text>(at).font(mono).faint();
  _words->add<Text>(name).font(bold);
}
void YouTitle::update(double) {
  const double w = font(mono)->advance(U'0', theme().text_size);
  _signs->stand(box(), w * (double(_is.size()) + 1), buttons, away);
}
void YouTitle::draw(Graphics& g) { Dressed::draw(g), draw_title(g, theme(), box(), box().height, lit, false, tab); }

} // namespace terminal
