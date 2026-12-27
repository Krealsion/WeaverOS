// What `make --watch` says of an application that is written just now, in a file beside the library that it puts there
// (kit/setup/watched.py): that this is the quick one, what is wrong in the text that was saved last, and that it is still being built.
// What ran goes on then, and somebody who looks at the window has to know that it is not of their text.
#include "session.hpp"
#include "small.hpp"

#include <algorithm>

namespace living {

void Session::look_at_making(Piece& p) {
  std::error_code bad;
  const fs::path file = path_of(utf8(p.file) + ".watched");
  const auto stamp = fs::last_write_time(file, bad);
  if (bad ? !p.making.quick : p.making.quick && stamp == p.making.stamp) return;
  Making now;
  if (!bad) {
    const auto size = fs::file_size(file, bad);
    const auto text = !bad && size < 64 * 1024 ? read_file(file) : std::nullopt;
    const auto all = text ? zen::Kept::from_text(*text) : std::nullopt;
    if (!all) return; // it is read again at the next look
    now.quick = true, now.stamp = stamp;
    if (const zen::Kept* wrong = all->find("wrong"); wrong && wrong->as_text()) now.wrong = short_of(log::as_said(*wrong->as_text()), 300);
    if (const zen::Kept* since = all->find("builds"); since && since->as_text()) now.builds = short_of(log::as_said(*since->as_text()), 20);
    _made_lately = now_ms();
  }
  const bool other = now.wrong != p.making.wrong || now.builds != p.making.builds;
  p.making = now;
  if (other && !p.stopped) step(p, 0); // seen at once, also at one that rests or is paused
}

std::vector<zen::Mark> Session::making_mark(const Piece& p) const {
  if ((p.making.wrong.empty() && p.making.builds.empty()) || !p.screen->wished()) return {};
  const std::string& wrong = p.making.wrong;
  const std::string head = wrong.empty() ? "What was saved at " + p.making.builds + " is being built. What runs is from before." : "What was saved last does not build, and what runs is from before.";
  return at_the_foot(p, head, wrong);
}

/// Over its picture, at the foot: what it is about, small, and under that what matters, where there is more.
std::vector<zen::Mark> Session::at_the_foot(const Piece& p, const std::string& head, const std::string& wrong) const {
  const zen::Vector2 size = p.screen->size() / p.screen->density();
  const double wide = std::max(60.0, size.x - 24);
  const auto font = zen::Font::basic();
  const double first = font->measure(head, 12, wide).y, second = wrong.empty() ? 0 : font->measure(wrong, 14, wide).y + 4;
  const double high = std::min(first + second + 18, size.y), top = size.y - high;
  zen::Graphics g(size, p.assets.get());
  g.fill_rectangle({0, top, size.x, high}, zen::Color(20, 22, 28, 240));
  g.fill_rectangle({0, top, size.x, 3}, zen::Color(255, 214, 102));
  g.draw_text(head, zen::Rectangle{12, top + 10, wide, first}, 12, zen::Color(255, 214, 102), zen::Align::Start);
  if (!wrong.empty()) g.draw_text(wrong, zen::Rectangle{12, top + 14 + first, wide, second - 4}, 14, zen::colors::white, zen::Align::Start);
  return zen::read_ink(g.take_ink());
}

} // namespace living
