// The windows of an arrangement's file, and where each stands on screens of any size, also when one of them is gone.

#include "windows.hpp"

#include <zengine/rehearsal.hpp>

using namespace terminal;
using zen::Rectangle;

namespace {
/// Three that are not alike: one at 100 %, a larger one at 150 %, and one that stands upright.
const std::vector<ScreenIs> three{{{0, 0, 1920, 1080}, {0, 0, 1920, 1032}, 1, "DEL40F4-1"}, {{1920, 0, 2560, 1440}, {1920, 0, 2560, 1368}, 1.5, "GSM5B7F-2"}, {{-1080, -300, 1080, 1920}, {-1080, -300, 1080, 1920}, 1, "DEL40F4-3"}};
} // namespace

ZEN_TEST("the rows of windows are taken out of the file, and come back as they were") {
  std::vector<WindowRow> rows;
  std::vector<std::string> wrong;
  const std::string rest = take_windows("buttons = no\nsplit across 27\n  decisions  window=2\n  you\nwindow 2  screen=3  at=10,5.5  size=60,80  full=no  monitor=DEL40F4-3\nwindow 3 screen=1 full=yes letters=20\n", "full.txt", &rows, &wrong);
  ZEN_CHECK(rows.size() == 2 && wrong.empty());
  ZEN_CHECK(rows[0].screen == 3 && rows[0].x == 10 && rows[0].y == 5.5 && rows[0].w == 60 && !rows[0].full && rows[0].monitor == "DEL40F4-3");
  ZEN_CHECK(rows[1].full && rows[1].letters == 20 && rows[1].monitor.empty());
  ZEN_CHECK(rest.find("window 2") == std::string::npos && rest.find("decisions  window=2") != std::string::npos);
  std::vector<WindowRow> again;
  (void)take_windows(windows_text(rows), "", &again, nullptr);
  ZEN_CHECK(again == rows);
}

ZEN_TEST("what cannot be understood is said by its row, and does no harm") {
  std::vector<WindowRow> rows;
  std::vector<std::string> wrong;
  (void)take_windows("you\nwindow one\nwindow 1\nwindow 2 at=here size=nan,1 full=perhaps\nwindow 2 screen=1\nwindow 3 at=-50,900 size=0,5000\n", "full.txt", &rows, &wrong);
  ZEN_CHECK(rows.size() == 2 && wrong.size() == 6);
  ZEN_CHECK(wrong[0].starts_with("full.txt, row 2:") && wrong[5].starts_with("full.txt, row 5:"));
  ZEN_CHECK(rows[0].x == WindowRow{}.x && rows[0].w == WindowRow{}.w);
  for (const ScreenIs& s : three) {
    const Rectangle b = box_of(rows[1], s);
    ZEN_CHECK(b.x >= s.room.x && b.y >= s.room.y && b.right() <= s.room.right() && b.bottom() <= s.room.bottom());
  }
}

ZEN_TEST("a window means the same place on a screen of any size, and is as large as one can use") {
  WindowRow r;
  r.x = 50, r.y = 0, r.w = 50, r.h = 100;
  ZEN_CHECK(box_of(r, three[0]) == (Rectangle{960, 0, 960, 1032}) && box_of(r, three[1]) == (Rectangle{3200, 0, 1280, 1368}));
  r.full = true;
  ZEN_CHECK(box_of(r, three[2]) == three[2].all);
  r.full = false, r.w = r.h = 1;
  ZEN_CHECK(box_of(r, three[1]).width == 390 && box_of(r, three[0]).width == 260); // by its scale
  // And the other way about, by hand onto another one.
  moved_to(r, {1920 + 256, 684, 1280, 342}, three);
  ZEN_CHECK(r.screen == 2 && r.monitor == "GSM5B7F-2" && r.x == 10 && r.y == 50 && r.w == 50 && r.h == 25);
  ZEN_CHECK(box_of(r, three[1]) == (Rectangle{2176, 684, 1280, 342}));
}

ZEN_TEST("a screen is known by its monitor: when another is unplugged, or this one, nothing goes astray") {
  WindowRow r;
  moved_to(r, {-900, 0, 500, 500}, three);
  ZEN_CHECK(r.screen == 3 && screen_of(r, three) == 2);
  const std::vector<ScreenIs> without_first{three[1], three[2]}, without_it{three[0], three[1]};
  ZEN_CHECK(screen_of(r, without_first) == 1);
  ZEN_CHECK(screen_of(r, without_it) == -1); // and not another one that now has its number
  r.monitor.clear(); // as a person writes it
  ZEN_CHECK(screen_of(r, three) == 2 && screen_of(r, without_it) == -1 && screen_of(r, std::vector<ScreenIs>()) == -1);
  r.monitor = "DEL40F4-3";
  const std::vector<ScreenIs> without_names(3);
  ZEN_CHECK(screen_of(r, without_names) == 2); // a system that has no names for them
}

ZEN_TEST("over a whole screen it keeps the place that it goes back to") {
  WindowRow r;
  moved_to(r, {192, 103, 960, 516}, three);
  const WindowRow was = r;
  r.full = true;
  moved_to(r, three[1].all, three);
  ZEN_CHECK(r.screen == 2 && r.x == was.x && r.w == was.w);
  const std::vector<WindowRow> none, two{{.number = 2}, {.number = 4}};
  ZEN_CHECK(free_number(none) == 2 && free_number(two) == 3);
}

ZEN_TEST("a window that is moved comes to rest at a screen's edge, at its middle, and at another window") {
  const std::vector<Rectangle> others{{400, 100, 500, 600}};
  const auto moved = [&](Rectangle hand, double reach = 8) { return at_rest(hand, Moves::Both, Moves::Both, three, others, reach); };
  ZEN_CHECK(moved({5, 6, 300, 200}) == (Rectangle{0, 0, 300, 200}));
  ZEN_CHECK(moved({905, 300, 300, 200}) == (Rectangle{900, 300, 300, 200})); // beside the other
  ZEN_CHECK(moved({1625, 837, 300, 200}) == (Rectangle{1620, 832, 300, 200})); // its far edges, over the taskbar
  ZEN_CHECK(moved({5, 6, 300, 200}, 0) == (Rectangle{5, 6, 300, 200})); // Alt
  ZEN_CHECK(moved({905, 800, 300, 200}).x == 905); // it does not come past the other, so there is no line to see
  // Pulled at an edge, the other one stays.
  ZEN_CHECK(at_rest({905, 300, 300, 200}, Moves::Low, std::nullopt, three, others, 8) == (Rectangle{900, 300, 305, 200}));
  ZEN_CHECK(at_rest({1000, 300, 915, 200}, Moves::High, std::nullopt, three, others, 8) == (Rectangle{1000, 300, 920, 200}));
}
