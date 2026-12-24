#include "secret.hpp"

namespace living::secret {

std::string hex(const std::string& bytes) {
  std::string out;
  for (const char c : bytes) out += "0123456789abcdef"[(unsigned char)c >> 4], out += "0123456789abcdef"[c & 15];
  return out;
}

std::string unguessed(std::size_t n, const std::string& of) {
  std::string out;
  while (out.size() < n) {
    const std::string some = random_bytes(64);
    if (some.empty()) return {};
    for (const char c : some)
      if (const std::size_t x = (unsigned char)c; x < 256 / of.size() * of.size() && out.size() < n) out += of[x % of.size()]; // each as likely as another
  }
  return out;
}

} // namespace living::secret
