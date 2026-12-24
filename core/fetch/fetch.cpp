#include "fetch.hpp"

#include <algorithm>
#include <charconv>

namespace living::fetch {

Address parts_of(const std::string& address) {
  // Letters outside of ASCII, and what steers, stand in no address: a name that only looks like another's would.
  if (address.size() > 4000 || std::ranges::any_of(address, [](char c) { return std::uint8_t(c) <= 32 || std::uint8_t(c) >= 127 || c == '\\' || c == '"' || c == '<' || c == '>'; })) return {};
  Address a;
  const std::size_t kind = address.find("://");
  if (kind == std::string::npos) return {};
  a.kind = address.substr(0, kind);
  if (a.kind != "https" && a.kind != "http") return {};
  const std::size_t from = kind + 3, end = std::min(address.find_first_of("/?#", from), address.size());
  std::string host = address.substr(from, end - from);
  a.path = address.substr(end);
  if (const std::size_t mark = a.path.find('#'); mark != std::string::npos) a.path.resize(mark);
  if (!a.path.starts_with('/')) a.path.insert(0, "/");
  a.port = a.kind == "https" ? 443 : 80;
  if (const std::size_t colon = host.rfind(':'); colon != std::string::npos) {
    const std::string number = host.substr(colon + 1);
    const auto got = std::from_chars(number.data(), number.data() + number.size(), a.port);
    if (number.empty() || got.ec != std::errc{} || got.ptr != number.data() + number.size() || a.port < 1 || a.port > 65535) return {};
    host.resize(colon);
  }
  for (char& c : host)
    if (c >= 'A' && c <= 'Z') c = char(c + 32);
  // `https://github.com@elsewhere.example/` is elsewhere.
  if (host.empty() || !std::ranges::all_of(host, [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-'; })) return {};
  a.host = host;
  return a;
}

} // namespace living::fetch
