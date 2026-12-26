#include "held_by_hand.hpp"

#include <utility>

namespace living {

HeldByHand::HeldByHand(std::function<bool()> turn) : _turn(std::move(turn)) {}
HeldByHand::~HeldByHand() = default;
void HeldByHand::let_go() {}

} // namespace living
