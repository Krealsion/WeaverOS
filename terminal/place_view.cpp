#include "place_view.hpp"
#include "editor.hpp"
#include "look.hpp"

#include <zengine/font.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace terminal {

using namespace zen;

namespace {
constexpr const char* bold = "machine:monospace bold";

Color colour_of(const Theme& t, PageRow::Tone tone) {
  using Tone = PageRow::Tone;
  const bool light = t.ground.brightness() > 0.5;
  switch (tone) {
  case Tone::Faint: return t.faint;
  case Tone::Good: return light ? Color::hex(0x1d7a35) : Color::hex(0x7fd18b);
  case Tone::Ask: return amber(t);
  case Tone::Bad: return t.danger;
  default: return t.text;
  }
}

/// Words in letters that are all as wide, broken where they are too long, and cut after so many rows.
class Words : public Component {
public:
  std::string all;
  PageRow::Tone tone = PageRow::Tone::Plain;
  int most = 0;
  bool heavy = false;
  std::string name; ///< what it begins with, in its own tone; the rest is fainter then
  explicit Words(std::string words, std::string first = {}) : all(first + (first.empty() || words.empty() ? "" : "  ") + words), name(std::move(first)) { width(fill()); }
  std::string words() const override { return all; }

protected:
  double letter() const { return font(mono)->advance(U'0', theme().text_size); }
  double tall_row() const { return font(mono)->line_height(theme().text_size); }
  std::vector<std::pair<std::size_t, std::size_t>> rows(double wide) const {
    auto out = broken(all, std::size_t(std::max(4.0, wide / letter())));
    if (most > 0 && out.size() > std::size_t(most)) out.resize(std::size_t(most)), out.back().second = std::string::npos; // and more
    return out;
  }
  double fit_width(double widest) override { return std::min(widest, font(mono)->width(all, theme().text_size) + 1); }
  double fit_height(double wide) override { return tall_row() * double(rows(wide).size()); }
  void draw(Graphics& g) override {
    const auto fixed = g.font(heavy ? bold : mono);
    double y = box().y;
    const std::size_t across = std::size_t(std::max(4.0, box().width / letter()));
    for (const auto& [from, to] : rows(box().width)) {
      std::string row = all.substr(from, to == std::string::npos ? to : to - from);
      if (to == std::string::npos) row = row.substr(0, broken(row, std::max<std::size_t>(3, across - 1)).front().second) + "\xe2\x80\xa6";
      const std::size_t mine = name.empty() ? row.size() : from < name.size() ? std::min(name.size() - from, row.size()) : 0;
      g.draw_text(row.substr(0, mine), {box().x, y}, theme().text_size, colour_of(theme(), tone));
      if (mine < row.size()) g.draw_text(row.substr(mine), {box().x + font(mono)->width(row.substr(0, mine), theme().text_size), y}, theme().text_size, colour_of(theme(), PageRow::Tone::Faint));
      y += tall_row();
    }
  }
};

/// What can be done, with its key: a row, or a button with the key's mark on it. One part draws both.
class Marked : public Component {
public:
  /// `before`: done first by a click, whose place has the keys from then on.
  Marked(const Deed& d, bool button, bool narrow, std::function<bool()> live, std::function<void()> before) : _d(d), _button(button), _live(std::move(live)) {
    if (!narrow) width(fill());
    if (d.act) on_click([before = std::move(before), act = d.act] { before(), act(); });
  }
  std::string words() const override { return "[" + _d.mark + "] " + _d.name + (_d.faint.empty() ? "" : "  " + _d.faint); }

protected:
  double letter() const { return font(mono)->advance(U'0', theme().text_size); }
  double tall_row() const { return font(mono)->line_height(theme().text_size); }
  double lead() const { return letter() * (double(std::max<std::size_t>(1, _d.mark.size())) + (_button ? 2.4 : 1.6)); }
  double side() const { return _button ? letter() * 1.1 : 0; }
  double up() const { return _button ? std::round(tall_row() * 0.22) : 0; }
  std::string said() const { return _d.name + (_d.faint.empty() ? "" : "  " + _d.faint); }
  std::vector<std::pair<std::size_t, std::size_t>> rows(double wide) const { return broken(said(), std::size_t(std::max(4.0, (wide - lead() - side() * 2) / letter()))); }
  double fit_width(double widest) override { return std::min(widest, std::ceil(lead() + side() * 2 + font(mono)->width(said(), theme().text_size) + 1)); }
  double fit_height(double wide) override { return tall_row() * double(rows(wide).size()) + up() * 2; }
  bool covers() const override { return true; }
  bool takes_focus() const override { return false; }
  Cursor cursor(Vector2) const override { return Cursor::Hand; }
  void update(double dt) override { _warm = std::clamp(_warm + (hovered() ? dt : -dt) * 8, 0.0, 1.0); }
  void draw(Graphics& g) override {
    const Theme& t = theme();
    const double size = t.text_size, h = tall_row(), w = letter();
    const bool strong = _button && _d.first;
    const Color ink = strong ? t.on_accent : t.text;
    if (_button) {
      g.fill_rectangle(box(), (strong ? t.accent : t.raised).mixed(ink, 0.12 * _warm).darker(held() ? 0.14 : 0), t.rounded * 0.6);
      if (!strong) g.draw_rectangle(box(), t.line, 1, t.rounded * 0.6);
    } else if (_warm > 0) g.fill_rectangle(box(), t.raised.faded(_warm * 0.7), 3);
    const double x = box().x + side(), y = box().y + up();
    {
      const auto fixed = g.font(bold);
      if (_button) g.fill_rectangle({x - w * 0.3, y + 1, w * (double(_d.mark.size()) + 0.6), h - 2}, strong ? t.on_accent.faded(0.22) : t.ground, 3);
      g.draw_text(_d.mark, {x, y}, size, strong ? t.on_accent : _live() ? t.accent : t.faint); // it does something only where the keys are
    }
    const auto fixed = g.font(mono);
    const std::string all = said();
    double at = y;
    for (const auto& [from, to] : rows(box().width)) {
      const std::size_t plain = std::clamp(_d.name.size(), from, to);
      g.draw_text(all.substr(from, plain - from), {x + lead() - side() * 0.2, at}, size, ink);
      if (plain < to) g.draw_text(all.substr(plain, to - plain), {x + lead() - side() * 0.2 + font(mono)->width(all.substr(from, plain - from), size), at}, size, strong ? t.on_accent.faded(0.8) : t.faint);
      at += h;
    }
  }

private:
  Deed _d;
  bool _button;
  std::function<bool()> _live;
  double _warm = 0;
};
} // namespace

void add_deeds(Layout& to, const std::vector<Deed>& deeds, bool buttons, std::function<bool()> live, std::function<void()> before) {
  for (const Deed& d : deeds) to.add<Marked>(d, buttons, true, live, before);
}

PlaceView::PlaceView() {
  size(fill(), fill());
  _head = &add<Layout>().horizontal().width(fill());
  _body = &add<ScrollView>();
  _body->size(fill(), fill());
  // What can be done with the place itself is there where the keys or the mouse are, and its room is always kept.
  _foot = &add<Layout>().wrap().width(fill());
  _foot->faded([this] { return focused() || hovered() ? 1.0 : 0.0; });
}

std::string PlaceView::words() const {
  std::string out = _page.title + (_page.count.empty() ? "" : " (" + _page.count + ")") + "\n";
  for (const PageRow& r : _page.rows) {
    out += (r.id.empty() || r.id != _chosen ? "  " : "> ") + (r.mark.empty() ? "" : r.mark + " ") + (r.sign.empty() ? "" : r.sign + " ") + r.name + (r.name.empty() || r.words.empty() ? "" : "  ") + r.words + (r.right.empty() ? "" : "  | " + r.right) + "\n" + (r.more.empty() ? "" : "    " + r.more + "\n");
    for (const Deed& d : r.deeds) out += "    [" + d.mark + "] " + d.name + (d.faint.empty() ? "" : "  " + d.faint) + "\n";
  }
  if (_page.rows.empty()) out += "  " + _page.calm + "\n";
  for (const Deed& d : _page.deeds) out += "[" + d.mark + "] " + d.name + "  ";
  return out;
}

void PlaceView::show(Page page, const std::string& chosen, const std::string& at, bool buttons) {
  const bool other = chosen != _chosen;
  Page was = std::exchange(_page, std::move(page));
  const std::string before = std::exchange(_chosen, chosen);
  // What is done by a click is done as it is now, though nothing looks different.
  const std::string sign = words() + "\x01" + at + (buttons ? "b" : "k") + std::format("{}", theme().text_size) + std::to_string(int(theme().ground.brightness() * 100)) + (_page.loud ? "!" : "");
  (void)was, (void)before;
  if (sign == _sign && _buttons == buttons) return;
  _sign = sign, _at = at, _buttons = buttons, _reveal = other;
  const double w = font(mono)->advance(U'0', theme().text_size), gap = std::round(theme().text_size * 0.3);
  padding({w * 1.2, gap * 1.4}).spacing(gap);

  _head->clear();
  _head->spacing(w);
  if (!at.empty()) _head->add<Text>(at).font(mono).faint();
  _head->add<Text>(_page.title).font(bold);
  if (!_page.count.empty()) {
    auto& n = _head->add<Text>(_page.count).font(mono);
    if (_page.loud) n.color([this] { return amber(theme()); });
    else n.faint();
  }

  const std::function<void()> clicked = [this] { focus(), on_clicked_in ? on_clicked_in() : void(); };
  const std::function<bool()> live = [this] { return focused(); };
  const Vector2 where = _body->scrolled();
  _body->clear();
  _body->spacing(buttons ? gap * 1.6 : gap * 0.7);
  _chosen_row = nullptr;
  if (_page.rows.empty() && !_page.calm.empty()) _body->add<Words>(_page.calm).tone = PageRow::Tone::Faint;
  for (const PageRow& r : _page.rows) {
    const bool is = !r.id.empty() && r.id == _chosen;
    auto& row = _body->add<Layout>().width(fill()).spacing(gap * 0.6);
    row.padding({w * 0.5, buttons ? gap * 0.8 : gap * 0.2});
    if (is) _chosen_row = &row, row.background([this] { return theme().panel; }).rounded(4);
    if (!r.id.empty()) row.on_click([this, id = r.id] { if (on_choose) on_choose(id); });
    auto& line = row.add<Layout>().horizontal().spacing(w).width(fill());
    if (!r.mark.empty()) line.add<Text>(r.mark).font(bold).color([this] { return focused() ? theme().accent : theme().faint; });
    if (!r.sign.empty()) line.add<Text>(r.sign).width(w).font(bold).color([this, tone = r.sign_tone] { return colour_of(theme(), tone); });
    if (r.theirs) line.add<Space>().width(2).height(fill()).background([this] { return theme().accent; });
    auto& words = line.add<Words>(r.words, r.name);
    words.tone = r.tone, words.most = r.rows, words.heavy = r.tone == PageRow::Tone::Strong;
    if (!r.right.empty()) line.add<Text>(r.right).font(mono).faint();
    if (!r.more.empty()) {
      auto& more = row.add<Layout>().width(fill()).padding({w * 2, 0, 0, 0}).add<Words>(r.more);
      more.tone = r.more.starts_with("NOT SENT") ? PageRow::Tone::Bad : r.sign_tone == PageRow::Tone::Good && !r.deeds.empty() ? PageRow::Tone::Good : PageRow::Tone::Faint;
    }
    if (r.deeds.empty()) continue;
    auto& deeds = row.add<Layout>().width(fill()).spacing(buttons ? gap : gap * 0.3).padding({w * 2, gap * 0.4, 0, gap * 0.4});
    for (const Deed& d : r.deeds) deeds.add<Marked>(d, buttons, false, live, clicked);
  }
  _body->scroll_to(where);

  _foot->clear();
  _foot->spacing(buttons ? w : w * 2).line_spacing(gap);
  add_deeds(*_foot, _page.deeds, buttons, live, clicked);
}

bool PlaceView::on_keys(const Input& input) {
  const std::vector<Stroke> now = strokes_of(input);
  _heard = now;
  return std::ranges::none_of(now, [&](const Stroke& s) { return not_mine && not_mine(s); });
}

void PlaceView::update(double) {
  if (std::exchange(_reveal, false) && _chosen_row && _chosen_row->box().height > 0) _body->reveal(_chosen_row->box());
}

void PlaceView::draw(Graphics& g) {
  // Under the title, brighter where the keys are.
  const double y = _head->box().bottom() + std::round(theme().text_size * 0.12);
  g.fill_rectangle({box().x, y, box().width, focused() ? 2.0 : 1.0}, focused() ? theme().accent : theme().line);
}

void Places::place(const Rectangle& b) {
  Layout::place(b);
  if (!boxes) return;
  for (const auto& [child, where] : boxes(b)) place_child(*child, where);
}

void Places::draw(Graphics& g) {
  for (const Rectangle& line : lines) g.fill_rectangle(line, theme().line);
}

} // namespace terminal
