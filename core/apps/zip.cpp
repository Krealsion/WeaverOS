#include "zip.hpp"

#include <zengine/words.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <set>
#include <string_view>

namespace living::zip {

namespace {

std::uint32_t little(std::string_view s, std::size_t at, int bytes) {
  std::uint32_t v = 0;
  for (int i = bytes; i-- > 0;) v = v << 8 | std::uint8_t(s[at + std::size_t(i)]);
  return v;
}

std::string small(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = char(c + 32);
  return s;
}

/// These bytes of it, or nothing when it has not got them.
std::optional<std::string> bytes_at(std::istream& in, std::uint64_t at, std::uint64_t n) {
  std::string out(std::size_t(n), '\0');
  in.clear();
  if (!in.seekg(std::streamoff(at)) || !in.read(out.data(), std::streamsize(n))) return std::nullopt;
  return out;
}

std::uint32_t crc_of(std::string_view bytes) {
  static const auto table = [] {
    std::array<std::uint32_t, 256> t{};
    for (std::uint32_t i = 0; i < 256; ++i) {
      std::uint32_t c = i;
      for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ c >> 1 : c >> 1;
      t[i] = c;
    }
    return t;
  }();
  std::uint32_t c = ~0u;
  for (const char b : bytes) c = table[(c ^ std::uint8_t(b)) & 255] ^ c >> 8;
  return ~c;
}

// ---- deflate (RFC 1951) ----

struct Bits {
  std::string_view in;
  std::size_t at = 0;
  std::uint64_t held = 0;
  int count = 0;

  void fill() {
    while (count <= 48) held |= std::uint64_t(at < in.size() ? std::uint8_t(in[at]) : 0) << count, ++at, count += 8;
  }
  std::uint32_t take(int n) {
    fill();
    const auto v = std::uint32_t(held & ((1ull << n) - 1));
    held >>= n, count -= n;
    return v;
  }
  bool past() const { return at - std::size_t(count / 8) > in.size(); } ///< more was taken than there is
};

/// The codes of one block: for the next 15 bits, which letter they begin with and how many of them it took.
struct Codes {
  static constexpr int most = 15;
  std::vector<std::uint16_t> table = std::vector<std::uint16_t>(std::size_t(1) << most);
  bool ok = true;

  explicit Codes(const std::uint8_t* lengths, std::size_t n) {
    std::array<std::uint32_t, most + 1> many{}, next{};
    for (std::size_t s = 0; s < n; ++s)
      if (lengths[s]) ++many[lengths[s]];
    for (std::size_t l = 1, code = 0; l <= most; ++l) {
      code = (code + many[l - 1]) << 1, next[l] = std::uint32_t(code);
      if (code + many[l] > std::size_t(1) << l) ok = false; // more of them than there is room for
    }
    for (std::size_t s = 0; ok && s < n; ++s) {
      const int l = lengths[s];
      if (!l) continue;
      const std::uint32_t c = next[std::size_t(l)]++;
      std::uint32_t turned = 0; // they come with their top bit first
      for (int i = 0; i < l; ++i) turned |= (c >> i & 1) << (l - 1 - i);
      for (std::uint32_t at = turned; at < table.size(); at += 1u << l) table[at] = std::uint16_t(s << 4 | std::size_t(l));
    }
  }
  /// The next letter, or -1 where no code is.
  int read(Bits& in) const {
    in.fill();
    const std::uint16_t is = table[in.held & (table.size() - 1)];
    if (!is) return -1;
    in.held >>= is & 15, in.count -= is & 15;
    return is >> 4;
  }
};

constexpr std::uint16_t length_base[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
constexpr std::uint8_t length_extra[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
constexpr std::uint16_t far_base[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};

/// What `packed` comes to when that is just `size` bytes, or nothing.
std::optional<std::string> inflated(std::string_view packed, std::size_t size) {
  Bits in{packed};
  std::string out;
  out.reserve(size);
  for (bool last = false; !last;) {
    last = in.take(1) != 0;
    const std::uint32_t kind = in.take(2);
    if (kind == 0) {
      in.take(in.count % 8);
      const std::uint32_t n = in.take(16), check = in.take(16);
      if ((n ^ check) != 0xFFFF || out.size() + n > size) return std::nullopt;
      const std::size_t from = in.at - std::size_t(in.count / 8);
      if (from + n > packed.size()) return std::nullopt;
      out.append(packed.substr(from, n));
      in.at = from + n, in.held = 0, in.count = 0;
      continue;
    }
    if (kind == 3) return std::nullopt;
    std::array<std::uint8_t, 320> lengths{};
    std::size_t letters = 288, far = 30;
    if (kind == 1) {
      std::fill_n(lengths.begin(), 144, std::uint8_t(8)), std::fill_n(lengths.begin() + 144, 112, std::uint8_t(9));
      std::fill_n(lengths.begin() + 256, 24, std::uint8_t(7)), std::fill_n(lengths.begin() + 280, 8, std::uint8_t(8));
      std::fill_n(lengths.begin() + 288, 30, std::uint8_t(5));
    } else {
      letters = in.take(5) + 257, far = in.take(5) + 1;
      const std::size_t n = in.take(4) + 4;
      static constexpr std::uint8_t order[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
      std::array<std::uint8_t, 19> own{};
      for (std::size_t i = 0; i < n; ++i) own[order[i]] = std::uint8_t(in.take(3));
      const Codes meta(own.data(), own.size());
      for (std::size_t i = 0; i < letters + far;) {
        const int s = meta.ok ? meta.read(in) : -1;
        if (s < 0 || in.past()) return std::nullopt;
        if (s < 16) {
          lengths[i++] = std::uint8_t(s);
          continue;
        }
        if (s == 16 && i == 0) return std::nullopt;
        const std::uint8_t again = s == 16 ? lengths[i - 1] : std::uint8_t(0);
        const std::size_t times = s == 16 ? 3 + in.take(2) : s == 17 ? 3 + in.take(3) : 11 + in.take(7);
        if (i + times > letters + far) return std::nullopt;
        std::fill_n(lengths.begin() + std::ptrdiff_t(i), times, again), i += times;
      }
    }
    const Codes letter(lengths.data(), letters), distance(lengths.data() + letters, far);
    if (!letter.ok || !distance.ok) return std::nullopt;
    while (true) {
      const int s = letter.read(in);
      if (s < 0 || s > 285 || in.past()) return std::nullopt;
      if (s == 256) break;
      if (s < 256) {
        if (out.size() == size) return std::nullopt;
        out.push_back(char(s));
        continue;
      }
      const std::size_t n = length_base[s - 257] + in.take(length_extra[s - 257]);
      const int d = distance.read(in);
      if (d < 0 || d > 29) return std::nullopt;
      const std::size_t back = far_base[d] + in.take(d < 2 ? 0 : d / 2 - 1);
      if (back > out.size() || out.size() + n > size) return std::nullopt;
      for (std::size_t k = 0; k < n; ++k) out.push_back(out[out.size() - back]);
    }
  }
  if (in.past() || out.size() != size) return std::nullopt;
  return out;
}

constexpr const char* broken = "it is no .zip, or a broken one";

} // namespace

bool good_path(const std::string& path, std::string* why) {
  const auto no = [&](const char* words) { return *why = "'" + zen::detail::whole_text(path.substr(0, 80)) + "' in it " + words, false; };
  if (zen::detail::whole_text(path) != path) return no("is called what cannot be read");
  if (path.empty() || path.starts_with('/')) return no("is a place outside of its folder");
  for (std::size_t from = 0; from <= path.size();) {
    const std::size_t end = std::min(path.find('/', from), path.size());
    const std::string part = path.substr(from, end - from);
    from = end + 1;
    if (part == ".." || part.empty() || part == ".") return no("is a place outside of its folder");
    // What Windows gives another meaning is refused everywhere: one .zip is for every system.
    if (std::ranges::any_of(part, [](char c) { return std::uint8_t(c) < 32 || c == 127 || std::string_view("\\:*?\"<>|").contains(c); }) || part.ends_with('.') || part.ends_with(' '))
      return no("is called what not every system can hold");
    const std::string stem = small(part.substr(0, part.find('.')));
    static const std::set<std::string> devices{"con", "prn", "aux", "nul", "conin$", "conout$"};
    if (devices.contains(stem) || (stem.size() == 4 && (stem.starts_with("com") || stem.starts_with("lpt")) && stem[3] >= '0' && stem[3] <= '9'))
      return no("is called what Windows keeps for a device");
  }
  return true;
}

std::optional<std::vector<Entry>> list(std::istream& in, const Bounds& bounds, std::string* why) {
  const auto no = [&](std::string words) { return *why = std::move(words), std::nullopt; };
  in.clear();
  if (!in.seekg(0, std::ios::end)) return no("it cannot be read");
  const auto whole = std::uint64_t(in.tellg());
  constexpr std::uint64_t least = 22;
  if (whole < least) return no(broken);
  if (whole > 0xFFFFFFFFull) return no("it is larger than 4 GB");
  const std::uint64_t tail_at = whole - std::min<std::uint64_t>(whole, least + 0xFFFF);
  const auto tail = bytes_at(in, tail_at, whole - tail_at);
  const std::size_t end = tail ? tail->rfind("PK\x05\x06") : std::string::npos;
  if (end == std::string::npos || end + least > tail->size()) return no(broken);
  const std::uint32_t n = little(*tail, end + 10, 2), size = little(*tail, end + 12, 4), at = little(*tail, end + 16, 4);
  if (n == 0xFFFF || size == 0xFFFFFFFFu || at == 0xFFFFFFFFu) return no("it is of the kind for more than 4 GB, which is not taken");
  if (little(*tail, end + 4, 4) != 0 || little(*tail, end + 8, 2) != n || std::uint64_t(at) + size > tail_at + end) return no(broken);
  if (n > bounds.entries) return no(std::format("it has {} files and folders in it, and {} are the most", n, bounds.entries));
  const auto rows = bytes_at(in, at, size);
  if (!rows) return no(broken);

  std::vector<Entry> out;
  std::set<std::string> names; // Windows makes no difference between large and small letters
  std::uint64_t all = 0;
  std::size_t row = 0;
  for (std::uint32_t i = 0; i < n; ++i) {
    if (row + 46 > rows->size() || rows->compare(row, 4, "PK\x01\x02") != 0) return no(broken);
    const std::uint32_t made = little(*rows, row + 4, 2), flags = little(*rows, row + 8, 2), name = little(*rows, row + 28, 2), extra = little(*rows, row + 30, 2), words = little(*rows, row + 32, 2);
    Entry e;
    e.how = int(little(*rows, row + 10, 2)), e.crc = little(*rows, row + 16, 4);
    e.packed = little(*rows, row + 20, 4), e.size = little(*rows, row + 24, 4);
    const std::uint32_t kept_as = little(*rows, row + 38, 4), head = little(*rows, row + 42, 4);
    if (row + 46 + name > rows->size()) return no(broken);
    e.name = rows->substr(row + 46, name);
    row += 46 + std::size_t(name) + extra + words;
    if (e.name.ends_with('/')) e.folder = true, e.name.pop_back();
    if (!good_path(e.name, why)) return std::nullopt;
    if (e.name.size() > bounds.letters) return no(std::format("a path in it is longer than {} letters: {}...", bounds.letters, zen::detail::whole_text(e.name.substr(0, 60))));
    // How Unix kept it: a file, a folder, or nothing said. A link and the like are neither.
    if (const std::uint32_t kind = made >> 8 == 3 || made >> 8 == 19 ? kept_as >> 28 : 0; kind != 0 && kind != 8 && kind != 4) return no("'" + e.name + "' in it is a link or the like, and not a file or a folder");
    if (flags & 1) return no("it wants a password");
    if (!e.folder && e.how != 0 && e.how != 8) return no("'" + e.name + "' in it is packed in a way that is not known here");
    if (e.packed == 0xFFFFFFFFu || e.size == 0xFFFFFFFFu || e.size > bounds.each) return no(std::format("'{}' in it is larger than {} MB", e.name, bounds.each >> 20));
    if ((all += e.size) > bounds.all) return no(std::format("all in it is more than {} GB", bounds.all >> 30));
    if (!names.insert(small(e.name)).second) return no("'" + e.name + "' is in it twice, or once more in other letters");
    const auto front = bytes_at(in, head, 30);
    if (!front || !front->starts_with("PK\x03\x04")) return no(broken);
    e.at = std::uint64_t(head) + 30 + little(*front, 26, 2) + little(*front, 28, 2);
    if (e.at + e.packed > whole) return no(broken);
    out.push_back(std::move(e));
  }
  return out;
}

std::optional<std::string> read(std::istream& in, const Entry& entry, std::string* why) {
  auto packed = bytes_at(in, entry.at, entry.packed);
  std::optional<std::string> out;
  if (packed) out = entry.how == 0 ? std::move(packed) : inflated(*packed, std::size_t(entry.size));
  if (!out || out->size() != entry.size || crc_of(*out) != entry.crc) return *why = "'" + entry.name + "' in it is broken", std::nullopt;
  return out;
}

} // namespace living::zip
