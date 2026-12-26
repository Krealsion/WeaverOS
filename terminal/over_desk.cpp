// The applications' windows as they lie over the desk: which there are is the session's to say, and which lies over which is this
// program's to see to (layers.hpp).

#include "terminal.hpp"

#include "layers.hpp"

#include <algorithm>

namespace terminal {

namespace {
std::string low(std::string s) {
  std::ranges::transform(s, s.begin(), [](char c) { return char(std::tolower(std::uint8_t(c))); });
  return s;
}
} // namespace

void Terminal::look_at_app_windows(double dt) {
  _app_windows_since += dt;
  if (!_link || !_stood.connected) return void((_app_windows.clear(), _app_windows_ask = 0));
  if (const auto shape = _link->shape("living.Drive", 1)) // what a message looks like is known a moment after it is first asked for
    for (const auto& [piece, what] : std::exchange(_drives, {})) {
      loom::Value v(shape);
      v.set("piece", loom::Cell::text(piece)).set("what", loom::Cell::text(what));
      _asked[_link->ask({"living.desk"}, v)] = {"drive", nullptr, Asked::Why::Windows, {}};
      _app_windows_news = -1;
    }
  const int news = _panel->layers().news();
  if (_app_windows_ask || (news == _app_windows_news && (_app_windows_since < 3 || !_full))) return;
  const auto shape = _link->shape("living.LookWindows", 1);
  if (!shape) return; // a session from before it could say so
  _app_windows_news = news, _app_windows_since = 0;
  _asked[_app_windows_ask = _link->ask({"living.desk"}, loom::Value(shape))] = {"", nullptr, Asked::Why::Windows, {}};
}

bool Terminal::app_windows_heard(const Arrival& a, const Asked& asked) {
  if (asked.why == Asked::Why::Person) { // an answer: what was asked for may have been open all the time
    if (!_brings.empty()) _app_windows_since = 9, _app_windows_news = -1;
    return false;
  }
  if (asked.why != Asked::Why::Windows) return false;
  const loom::Cell* const all = a.value ? a.value->get("all") : nullptr;
  if (asked.label.empty()) _app_windows_ask = 0;
  if (a.kind != Arrival::Kind::Answer || !all) return true;
  _app_windows.clear();
  for (const loom::Cell& c : all->as_list()) {
    const loom::Value& w = *c.as_message();
    _app_windows.push_back({w.get("piece")->as_text(), w.get("title")->as_text(), std::uintptr_t(w.get("number")->as_int()), w.get("away")->as_bool()});
  }
  if (const auto is = std::ranges::find(_app_windows, low(_brings), [](const AppWindow& w) { return low(w.piece); }); !_brings.empty() && is != _app_windows.end() && is->number && !is->away) {
    _brings.clear();
    if (_panel->layers().awaiting()) _panel->layers().forward(is->number);
  }
  return true;
}

void Terminal::drive_app(const std::string& piece, const char* what) {
  if (_stood.connected) _drives.emplace_back(piece, what), waker().wake();
}
void Terminal::bring_app(const std::string& piece) {
  const auto is = std::ranges::find(_app_windows, piece, &AppWindow::piece);
  if (is != _app_windows.end() && is->number && !_panel->layers().is_down(is->number)) return _panel->layers().forward(is->number);
  _panel->layers().awaits(), _brings = piece;
  drive_app(piece, "show");
}

std::vector<OpenThing> Terminal::open_applications() {
  std::vector<OpenThing> out;
  const std::string front = who_is_in_front();
  for (const AppWindow& w : _app_windows) {
    if (w.title.empty()) continue; // it has shown none yet
    OpenThing t{.kind = OpenThing::Kind::Application, .id = "app " + w.piece, .name = w.title};
    t.down = w.number ? _panel->layers().is_down(w.number) : w.away;
    t.front = !t.down && t.id == front;
    t.forward = [this, piece = w.piece] { bring_app(piece); };
    t.put_down = [this, piece = w.piece] { drive_app(piece, "put-away"); };
    t.settings = [this, piece = w.piece] { live(piece); };
    out.push_back(std::move(t));
  }
  return out;
}

std::string Terminal::who_is_in_front() {
  if (const int n = window_with_keys()) return "window " + std::to_string(n);
  const Layers::Window is = _panel->layers().with_keys();
  if (!is) return {};
  for (const AppWindow& w : _app_windows)
    if (w.number == is) return "app " + w.piece;
  for (const auto& [n, own] : _beside)
    if (own.window->number() == is) return "window " + std::to_string(n);
  return {};
}

} // namespace terminal
