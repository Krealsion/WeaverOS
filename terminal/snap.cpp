#include "snap.hpp"

#include <cmath>

namespace terminal {

Rests come_to_rest(double at, double size, Moves moves, const std::vector<Stop>& stops, double reach, const Bounds& within) {
  Rests best{at, size, std::nullopt};
  double nearest = reach;
  const auto look_from = [&](double edge) {
    for (const Stop& stop : stops) {
      const double by = stop.at - edge;
      if (std::abs(by) > nearest || (best.met && std::abs(by) == nearest)) continue;
      Rests r{moves == Moves::High ? at : at + by, moves == Moves::Both ? size : moves == Moves::Low ? size - by : size + by, stop};
      if (moves != Moves::High && (r.at < within.from || r.at > within.to)) continue;
      if (moves != Moves::Both && (r.size < within.least || r.size > within.most)) continue;
      nearest = std::abs(by), best = std::move(r);
    }
  };
  if (moves != Moves::High) look_from(at);
  if (moves != Moves::Low) look_from(at + size);
  return best;
}

} // namespace terminal
