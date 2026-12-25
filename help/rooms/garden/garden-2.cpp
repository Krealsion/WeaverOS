// The garden's second build: evening has come, and a lantern is lit. What has grown goes on, as it is kept by the same names.
#include "garden.hpp"

const Light light{.says = "The garden, by evening", .high = Color::hex(0x2a2350), .low = Color::hex(0xe98a62), .hills = Color::hex(0x5b4a6e), .grass = Color::hex(0x3d5a4a),
                  .words = Color::hex(0xfdf3d0), .evening = true};

ZEN_GAME(Garden)
