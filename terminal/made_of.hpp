#pragma once

// What a part of the window is made of: which colours of the look are seen in it, by their names, and where. It is read from what
// was drawn, and nobody writes a list: whatever is added to a place is in here too. For that no two names have the very same
// colour meanwhile (told_apart in look.hpp).

#include "look.hpp"

#include <zengine/graphics.hpp>

#include <string>
#include <vector>

namespace terminal {

struct Seen {
  std::string name;     ///< as the look calls it
  std::string meets;    ///< its colour is mixed out of that one and this other: "where words and ground meet"
  zen::Rectangle at;
  bool letters = false; ///< and no ground, line or sign
};
/// All that is seen in that room, what lies on top last. `behind`: how much was drawn in colours that have no name here and are not
/// mixed out of two either.
std::vector<Seen> seen_in(const std::vector<zen::Mark>& all, const Look& look, const zen::Rectangle& room, int* behind = nullptr);

struct Made {
  std::string name, meets;
  std::vector<zen::Rectangle> at; ///< words that stand beside each other are one
};
/// The same by what it is, grounds first, as the look has them.
std::vector<Made> made_of(const std::vector<Seen>& all);
/// What is seen at a spot: the one on top there, or null.
const Seen* seen_at(const std::vector<Seen>& all, zen::Vector2 at);

} // namespace terminal
