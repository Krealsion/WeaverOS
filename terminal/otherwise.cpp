#include "otherwise.hpp"
#include "line_words.hpp"
#include "terminal.hpp"

#include <format>

namespace terminal {

using namespace zen;

Otherwise::Otherwise() {
  see_through = runs_below = true;
  window_ways.frameless = window_ways.on_top = Panel::lies_over();
  const double k = drawn_larger();
  auto& card = root.add<Layout>().panel().padding({26 * k, 18 * k}).spacing(9 * k).width(860 * k).pin(Spot::Middle).border([this] { return theme.accent; }, 1);
  _card = &card;
  card.add<Text>("What would you have otherwise?").text_size(23 * k);
  card.add<Text>([this] { return "In any words. With it goes how it was as you pressed the key: " + was.look + ", " + was.window + ", in " + was.where + (was.picture.empty() ? "." : ", and a picture of this window as it was, and of nothing else on your screen."); }).faint().text_size(15 * k).width(fill());
  auto& box = card.add<Layout>().width(fill()).padding({12 * k, 9 * k}).background([this] { return theme.ground; }).border([this] { return theme.accent; }, 1);
  _line = &box.add<LineEditor>(&_text);
  card.add<Text>("Enter keeps it, and your agent hears of it. Shift+Enter begins another row. Escape: nothing after all").faint().text_size(15 * k).width(fill());
  _line->on_enter = [this] {
    if (trimmed(_text).empty()) return;
    const auto then = done; // this is over with the next line
    const std::string words = trimmed(_text);
    if (Terminal* t = below<Terminal>()) t->card.clear();
    pop();
    then(words);
  };
  _line->focus();
}

void Otherwise::update(double) {
  Terminal* t = below<Terminal>();
  if (t) window_ways.on_top = t->on_top();
  if (t && t->to_hide()) window_ways.hide = true;
  if (input.pressed(Key::Escape)) {
    if (t) t->card.clear();
    return pop();
  }
  if (t) t->card = "What would you have otherwise? | " + was.look + ", " + was.window + ", " + was.where + " | " + _text;
}

void Otherwise::draw(Graphics& g) {
  g.fill_rectangle({0, 0, width(), height()}, colors::black.faded(0.45));
  g.fill_shadow(_card->box().moved({0, 6}), colors::black.faded(0.5), 30, 12);
}

} // namespace terminal
