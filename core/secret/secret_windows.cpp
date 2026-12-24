#include "secret.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <bcrypt.h>

namespace living::secret {

std::string random_bytes(std::size_t n) {
  std::string out(n, '\0');
  if (::BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(out.data()), ULONG(n), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return {};
  return out;
}

std::string sha256(const std::string& bytes) {
  std::string out(32, '\0');
  auto* in = reinterpret_cast<PUCHAR>(const_cast<char*>(bytes.data()));
  if (::BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, in, ULONG(bytes.size()), reinterpret_cast<PUCHAR>(out.data()), 32) != 0) return {};
  return hex(out);
}

std::string strangers(const std::filesystem::path&) { return {}; }
std::string strangers_in(const std::filesystem::path&) { return {}; }
void close_what_is_made() {}
std::string close_folder(const std::filesystem::path&) { return {}; }

} // namespace living::secret
