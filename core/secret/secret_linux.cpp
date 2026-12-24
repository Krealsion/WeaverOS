#include "secret.hpp"

#include <pwd.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <unistd.h>

#include <array>
#include <bit>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <vector>

namespace living::secret {

std::string random_bytes(std::size_t n) {
  std::string out(n, '\0');
  for (std::size_t at = 0; at < n;) {
    const ssize_t got = ::getrandom(out.data() + at, n - at, 0);
    if (got < 0 && errno != EINTR) return {};
    if (got > 0) at += std::size_t(got);
  }
  return out;
}

namespace {
// SHA-256 as FIPS 180-4 has it. Linux has none that a program can call without a library beside it.
constexpr std::array<std::uint32_t, 64> k{
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
    0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
    0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
    0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
    0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
    0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

void take(std::array<std::uint32_t, 8>& h, const unsigned char* block) {
  std::array<std::uint32_t, 64> w;
  for (int i = 0; i < 16; ++i) w[i] = std::uint32_t(block[4 * i]) << 24 | std::uint32_t(block[4 * i + 1]) << 16 | std::uint32_t(block[4 * i + 2]) << 8 | block[4 * i + 3];
  for (int i = 16; i < 64; ++i) {
    const std::uint32_t a = w[i - 15], b = w[i - 2];
    w[i] = w[i - 16] + (std::rotr(a, 7) ^ std::rotr(a, 18) ^ (a >> 3)) + w[i - 7] + (std::rotr(b, 17) ^ std::rotr(b, 19) ^ (b >> 10));
  }
  auto s = h;
  for (int i = 0; i < 64; ++i) {
    const std::uint32_t one = s[7] + (std::rotr(s[4], 6) ^ std::rotr(s[4], 11) ^ std::rotr(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + k[i] + w[i];
    const std::uint32_t two = (std::rotr(s[0], 2) ^ std::rotr(s[0], 13) ^ std::rotr(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
    s = {one + two, s[0], s[1], s[2], s[3] + one, s[4], s[5], s[6]};
  }
  for (int i = 0; i < 8; ++i) h[i] += s[i];
}
} // namespace

std::string sha256(const std::string& bytes) {
  std::array<std::uint32_t, 8> h{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  std::string all = bytes + '\x80';
  while (all.size() % 64 != 56) all += '\0';
  for (int i = 7; i >= 0; --i) all += char(std::uint64_t(bytes.size()) * 8 >> 8 * i);
  for (std::size_t at = 0; at < all.size(); at += 64) take(h, reinterpret_cast<const unsigned char*>(all.data()) + at);
  std::string out;
  for (const std::uint32_t each : h)
    for (int i = 3; i >= 0; --i) out += char(each >> 8 * i);
  return hex(out);
}

void close_what_is_made() { (void)::umask(077); }

namespace {
std::string account(uid_t number) {
  const passwd* them = ::getpwuid(number);
  return them != nullptr ? them->pw_name : "number " + std::to_string(number);
}
} // namespace

std::string strangers(const std::filesystem::path& file) {
  struct stat is{};
  return ::lstat(file.c_str(), &is) == 0 && is.st_uid != ::geteuid() && is.st_uid != 0 ? account(is.st_uid) : std::string();
}

std::string strangers_in(const std::filesystem::path& folder) {
  struct stat is{};
  if (::stat(folder.c_str(), &is) != 0) return {};
  if (is.st_uid != ::geteuid()) return folder.string() + " belongs to the account '" + account(is.st_uid) + "', which can change all that is in it: choose a folder of your own";
  std::vector<std::filesystem::path> look{folder};
  while (!look.empty()) {
    const std::filesystem::path in = std::move(look.back());
    look.pop_back();
    if (::stat(in.c_str(), &is) == 0 && (is.st_mode & 077) != 0) (void)::chmod(in.c_str(), is.st_mode & 0700);
    std::error_code bad;
    for (std::filesystem::directory_iterator each(in, bad), end; !bad && each != end; each.increment(bad)) {
      if (const std::string whose = strangers(each->path()); !whose.empty())
        return each->path().string() + " belongs to the account '" + whose + "', and was put there while " + folder.string() + " was open to it: take it away, or choose another folder";
      if (std::error_code gone; each->symlink_status(gone).type() == std::filesystem::file_type::directory) look.push_back(each->path());
    }
  }
  return {};
}

std::string close_folder(const std::filesystem::path& folder) {
  struct stat is{};
  if (::stat(folder.c_str(), &is) != 0) return folder.string() + " could not be looked at: " + std::strerror(errno);
  if (is.st_uid != ::geteuid()) return folder.string() + " belongs to another account, which can read all that is in it";
  if ((is.st_mode & 077) == 0) return {};
  // Asked again after: a disk of Windows' that Linux has on loan takes no such word, and says it did.
  if (::chmod(folder.c_str(), is.st_mode & 0700) == 0 && ::stat(folder.c_str(), &is) == 0 && (is.st_mode & 077) == 0) return {};
  return folder.string() + " is open to every account of this machine, and could not be closed: choose a folder on a disk of Linux's own";
}

} // namespace living::secret
