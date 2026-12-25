#include "live_value.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>

namespace terminal {

namespace {

template <class N> std::optional<N> read(const std::string& s) {
  N v{};
  const auto got = std::from_chars(s.data(), s.data() + s.size(), v);
  return got.ec == std::errc{} && got.ptr == s.data() + s.size() ? std::optional(v) : std::nullopt;
}

/// A step for a number that is no whole one: one, ten, a tenth, and so on.
double step_of(const LiveValue& v, double from) {
  const double about = v.low && v.high && *v.high > *v.low ? (*v.high - *v.low) / 5 : std::abs(from);
  return about > 0 && std::isfinite(about) ? std::pow(10, std::clamp(std::floor(std::log10(about)), -300.0, 300.0) - 1) : 0.1;
}

std::string whole_on(const LiveValue& v, std::int64_t from, long long by) {
  constexpr std::int64_t least = std::numeric_limits<std::int64_t>::min(), most = std::numeric_limits<std::int64_t>::max();
  std::int64_t to = by > 0 && from > most - by ? most : by < 0 && from < least - by ? least : from + by;
  if (!v.names.empty()) to = std::clamp<std::int64_t>(to, 0, std::int64_t(v.names.size()) - 1);
  if (v.low && double(to) < *v.low) to = std::int64_t(std::ceil(*v.low));
  if (v.high && double(to) > *v.high) to = std::int64_t(std::floor(*v.high));
  return std::to_string(to);
}
std::string number_on(const LiveValue& v, double from, double steps) {
  const double step = step_of(v, from);
  double to = std::round((from + steps * step) / step) * step; // on the step, or a third of a hundredth would stay behind for good
  if (std::abs(to) < step / 2) to = 0;
  if (v.low) to = std::max(to, *v.low);
  if (v.high) to = std::min(to, *v.high);
  return std::isfinite(to) ? std::format("{:.12g}", to) : std::format("{}", from);
}

} // namespace

std::string shown_as(const LiveValue& v, const std::string& value) {
  if (v.kind != "whole number") return value;
  const auto n = read<std::int64_t>(value);
  return n && *n >= 0 && std::size_t(*n) < v.names.size() && !v.names[std::size_t(*n)].empty() ? v.names[std::size_t(*n)] : value;
}

std::string further(const LiveValue& v, const std::string& from, long long steps) {
  if (v.fixed || steps == 0) return from;
  if (v.yes_or_no()) return from == "yes" ? "no" : "yes";
  if (v.kind == "words" && !v.names.empty()) {
    const auto at = std::ranges::find(v.names, from);
    if (at == v.names.end()) return v.names.front();
    return v.names[std::size_t(std::clamp<long long>((at - v.names.begin()) + steps, 0, (long long)(v.names.size()) - 1))];
  }
  if (v.kind == "whole number")
    if (const auto n = read<std::int64_t>(from)) return whole_on(v, *n, steps);
  if (v.kind == "number")
    if (const auto n = read<double>(from)) return number_on(v, *n, double(steps));
  return from;
}

std::string dragged(const LiveValue& v, const std::string& from, double letters) {
  if (v.fixed || !std::isfinite(letters)) return from;
  if (!v.names.empty()) return further(v, from, std::llround(letters / 3)); // each of a few wants some room
  if (v.kind == "whole number") {
    const auto n = read<std::int64_t>(from);
    if (!n) return from;
    const double each = std::max(1.0, std::abs(double(*n)) / 50); // a large one goes by more
    return whole_on(v, *n, std::llround(std::clamp(letters * each, -1e15, 1e15)));
  }
  if (v.kind == "number")
    if (const auto n = read<double>(from)) return std::llround(letters) == 0 ? from : number_on(v, *n, double(std::llround(letters)));
  return from;
}

} // namespace terminal
