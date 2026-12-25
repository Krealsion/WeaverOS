// The garden's first build: it is day.
#include "garden.hpp"

const Light light{.says = "The garden, by day", .high = Color::hex(0x6db9ee), .low = Color::hex(0xd8f0fb), .hills = Color::hex(0x9ccf82), .grass = Color::hex(0x6fb653),
                  .words = Color::hex(0x173a55), .evening = false};

ZEN_GAME(Garden)
