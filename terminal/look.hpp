#pragma once

// The colours of the terminal's own windows, by the person's word for them (the option `colors`).

#include <zengine/ui/theme.hpp>

#include <string>

namespace terminal {

inline zen::Theme look_of(const std::string& colors) {
  using zen::Color;
  zen::Theme t = colors == "light" ? zen::Theme::light() : zen::Theme::dark();
  if (colors == "light") t.danger = Color::hex(0xb3202a), t.faint = Color::hex(0x505869); // small letters are to be read on it too
  else if (colors == "contrast") {
    t.ground = t.panel = Color::hex(0x000000), t.raised = Color::hex(0x202020), t.line = t.text = Color::hex(0xffffff);
    t.faint = Color::hex(0xe0e0e0), t.accent = Color::hex(0xffd400), t.on_accent = Color::hex(0x000000), t.danger = Color::hex(0xff8080);
  } else t.ground = Color::hex(0x101318);
  return t;
}

/// What is not the person's own, and not wrong either: a line that the desk put there.
inline zen::Color amber(const zen::Theme& t) { return t.ground.brightness() > 0.5 ? zen::Color::hex(0x8a5200) : zen::Color::hex(0xf2b84b); }

} // namespace terminal
