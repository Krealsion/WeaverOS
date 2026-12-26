#pragma once

// Letters on the home row for all that can be clicked just now: one key shows them, and one or two more do what a click there does.
// What there is to take is asked of the views (terminal.cpp); here is how it is named, and how that looks.

#include <zengine/types.hpp>
#include <zengine/ui/component.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace terminal {

/// Names for so many, in their order: the first ones are the shortest, and none is the beginning of another, so that no Enter is
/// needed. For more than there are names of two letters the rest has none.
std::vector<std::string> marks_for(std::size_t many);

/// The letters, over all else. The mouse goes through it.
class Marks : public zen::Component {
public:
  struct One {
    std::string name;
    zen::Rectangle at; ///< what it stands for
    bool row = false;  ///< all of a row, and not some words in it
  };
  std::vector<One> all;
  std::string typed; ///< the first of two: those that begin otherwise are gone

protected:
  bool covers() const override { return false; }
  void draw(zen::Graphics& g) override;
};

} // namespace terminal
