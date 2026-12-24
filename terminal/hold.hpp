#pragma once

// On Linux alone: the process between the terminal and what runs in a tab (`weaveros --hold`, hold_linux.cpp).

namespace terminal {

/// `args`: the program's file and its words. 0, 1 and 2 are its terminal, and 3 is the way to who asked.
int hold(int count, char** args);

} // namespace terminal
