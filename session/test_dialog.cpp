// What the dialog's buttons mean (approvals.hpp). The dialog itself is only shown to a person.

#include "approvals.hpp"

#include <zengine/rehearsal.hpp>

using living::Choice;

ZEN_TEST("a button is what it says, and a dialog that ends any other way decides nothing") {
  ZEN_CHECK(living::choice_of(living::allow_build, false) == Choice::AllowBuild);
  ZEN_CHECK(living::choice_of(living::allow_rebuilds, false) == Choice::AllowRebuilds);
  ZEN_CHECK(living::choice_of(living::deny, false) == Choice::Deny);
  for (const int other : {0, 1, 2, 7, 100, 104, -1}) // closed, Escape, and whatever else Windows gives back
    for (const bool seed : {false, true}) ZEN_CHECK(living::choice_of(other, seed) == Choice::NotNow);
}

ZEN_TEST("the no of a first look is one for now, and no denial") {
  ZEN_CHECK(living::choice_of(living::no_for_now, false) == Choice::No);
  ZEN_CHECK(living::choice_of(living::no_for_now, true) == Choice::NotNow); // everything running has no first look
}

ZEN_TEST("everything running is allowed by its first button alone, and never denied") {
  ZEN_CHECK(living::choice_of(living::allow_build, true) == Choice::AllowBuild);
  ZEN_CHECK(living::choice_of(living::allow_rebuilds, true) == Choice::NotNow);
  ZEN_CHECK(living::choice_of(living::deny, true) == Choice::NotNow);
}
