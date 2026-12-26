#include "layers.hpp"

// How windows lie is the window manager's to say here: the desk is a window like any other, and comes to the front when it is
// clicked. Which of the session's windows are there, nobody tells us either.

namespace terminal {

struct Layers::Impl {
  bool desk = false;
};
Layers::Layers(bool, std::function<void()>) : _(std::make_unique<Impl>()) {}
Layers::~Layers() = default;
void Layers::desk(void* window) { _->desk = window != nullptr; }
bool Layers::is_desk() const { return _->desk; }
void Layers::session(unsigned long) {}
void Layers::fetch() {}
void Layers::put_away() {}
bool Layers::belongs(std::uintptr_t) const { return true; }
void Layers::awaits() {}
bool Layers::awaiting() const { return false; }
void Layers::colours(const zen::Color&, const zen::Color&) {}
std::vector<Layers::Window> Layers::without_taskbar() const { return {}; }
std::vector<zen::Rectangle> Layers::covered() const { return {}; }
int Layers::news() const { return 0; }
bool Layers::is_down(Window) const { return false; }
Layers::Window Layers::with_keys() { return 0; }
void Layers::forward(Window) {}
void Layers::front_is(Window) {}
zen::Rectangle Layers::box_of(Window) const { return {}; }
void Layers::stand(Window, const zen::Rectangle&) {}

} // namespace terminal
