#include "zip.hpp"

#include <zengine/words.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <set>
#include <string_view>
#include <utility>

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

/// The sum of these bytes too, after the ones it was `sum` of; at first 0.
std::uint32_t crc_on(std::uint32_t sum, std::string_view bytes) {
  static const auto table = [] {
    std::array<std::uint32_t, 256> t{};
    for (std::uint32_t i = 0; i < 256; ++i) {
      std::uint32_t c = i;
      for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ c >> 1 : c >> 1;
      t[i] = c;
    }
    return t;
  }();
  std::uint32_t c = ~sum;
  for (const char b : bytes) c = table[(c ^ std::uint8_t(b)) & 255] ^ c >> 8;
  return ~c;
}

// ---- one file, as it comes and as it goes ----
// Neither is ever in memory whole: a small .zip can hold very much, and four are unpacked at once.

constexpr std::size_t at_once = 64 * 1024, farthest = 32 * 1024; ///< how far back deflate may point

/// What is packed, from the .zip.
struct Packed {
  std::istream& in;
  std::uint64_t left;        ///< of it, not read yet
  const std::stop_token& stop;
  std::string part = {};
  std::size_t at = 0;
  /// Whether there is more. The end of the session is looked for here and as it goes out, so that no file is so long, nor so made, that it waits.
  bool more() {
    if (at < part.size()) return true;
    part.resize(std::size_t(std::min<std::uint64_t>(left, at_once))), at = 0;
    if (part.empty() || stop.stop_requested() || !in.read(part.data(), std::streamsize(part.size()))) return part.clear(), left = 0, false;
    return left -= part.size(), true;
  }
};

/// What was unpacked, on its way to whoever wants it.
struct Out {
  const Taker& to;
  const std::uint64_t size; ///< as much as was said, and no more
  const std::stop_token& stop;
  std::uint64_t gone = 0;
  std::uint32_t sum = 0;
  bool taken = true; ///< whoever wants it has room for it
  std::string last = {};

  bool room(std::uint64_t n) const { return gone + last.size() + n <= size; }
  /// All of it but the `keep` last bytes goes on.
  bool pass(std::size_t keep) {
    if (last.size() <= keep) return true;
    const std::string_view now = std::string_view(last).substr(0, last.size() - keep);
    if (stop.stop_requested()) return false;
    sum = crc_on(sum, now), gone += now.size();
    if (!(taken = to(now))) return false;
    last.erase(0, now.size());
    return true;
  }
  bool pass_some() { return last.size() < at_once + farthest || pass(farthest); }
};

// ---- deflate (RFC 1951) ----

struct Bits {
  Packed& in;
  std::uint64_t held = 0;
  int count = 0, none = 0; ///< `none`: of the bits held, those that are past the end, and 0

  void fill() {
    while (count <= 48) {
      if (in.more()) held |= std::uint64_t(std::uint8_t(in.part[in.at++])) << count;
      else none += 8;
      count += 8;
    }
  }
  std::uint32_t take(int n) {
    fill();
    const auto v = std::uint32_t(held & ((1ull << n) - 1));
    held >>= n, count -= n;
    return v;
  }
  bool past() const { return none > count; } ///< more was taken than there is
};

/// The codes of one block. Most are short, and found at once by the next nine bits; a longer one is counted out, as they
/// are in order. A file may be all blocks of a few bytes, so what is made for one has to be small.
struct Codes {
  static constexpr int most = 15, quick = 9;
  std::array<std::uint16_t, 1 << quick> table{}; ///< which letter it is and how many bits it took; 0: a longer one, or none
  std::array<std::uint16_t, most + 1> many{};    ///< of each length
  std::array<std::uint16_t, 288> letters{};      ///< by their codes
  bool ok = false;

  /// `one`: a single code of one bit is enough, or none, for a block that has but one thing to say.
  Codes(const std::uint8_t* lengths, std::size_t n, bool one) {
    for (std::size_t s = 0; s < n; ++s) ++many[lengths[s]];
    const std::size_t used = n - std::exchange(many[0], std::uint16_t(0));
    std::array<std::uint16_t, most + 1> from{};
    std::array<std::uint32_t, most + 1> next{};
    int free = 1; // codes of this length that no shorter one begins
    for (int l = 1; l <= most; ++l) {
      from[l] = std::uint16_t(from[l - 1] + many[l - 1]), next[l] = (next[l - 1] + many[l - 1]) << 1;
      free = free * 2 - many[l];
      if (free < 0) break; // more of them than there is room for
    }
    // Some that mean nothing are a mistake too.
    ok = free == 0 || (free > 0 && one && (used == 0 || (used == 1 && many[1] == 1)));
    for (std::size_t s = 0; ok && s < n; ++s) {
      const int l = lengths[s];
      if (!l) continue;
      letters[from[l]++] = std::uint16_t(s);
      const std::uint32_t c = next[l]++;
      if (l > quick) continue;
      std::uint32_t turned = 0; // they come with their top bit first
      for (int i = 0; i < l; ++i) turned |= (c >> i & 1) << (l - 1 - i);
      for (std::uint32_t at = turned; at < table.size(); at += 1u << l) table[at] = std::uint16_t(s << 4 | std::size_t(l));
    }
  }
  /// The next letter, or -1 where no code is.
  int read(Bits& in) const {
    in.fill();
    if (const std::uint16_t is = table[in.held & (table.size() - 1)]) return in.held >>= is & 15, in.count -= is & 15, is >> 4;
    int code = 0, first = 0, before = 0;
    for (int l = 1; l <= most; ++l) {
      code |= int(in.held >> (l - 1) & 1);
      if (code - first < many[l]) return in.held >>= l, in.count -= l, letters[std::size_t(before + code - first)];
      before += many[l], first = (first + many[l]) << 1, code <<= 1;
    }
    return -1;
  }
};

constexpr std::uint16_t length_base[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
constexpr std::uint8_t length_extra[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
constexpr std::uint16_t far_base[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
constexpr std::size_t most_letters = 288, most_far = 32;

/// The codes that a block may go by without bringing its own.
const Codes& usual(bool far) {
  static const auto lengths = [] {
    std::array<std::uint8_t, most_letters + most_far> l{};
    std::fill_n(l.begin(), 144, std::uint8_t(8)), std::fill_n(l.begin() + 144, 112, std::uint8_t(9));
    std::fill_n(l.begin() + 256, 24, std::uint8_t(7)), std::fill_n(l.begin() + 280, 8, std::uint8_t(8));
    std::fill_n(l.begin() + most_letters, most_far, std::uint8_t(5));
    return l;
  }();
  static const Codes letter(lengths.data(), most_letters, false), distance(lengths.data() + most_letters, most_far, true);
  return far ? distance : letter;
}

/// The codes that a block brings with it, packed themselves. False when they are none.
bool own_codes(Bits& in, std::array<std::uint8_t, most_letters + most_far>& lengths, std::size_t* letters, std::size_t* far) {
  *letters = in.take(5) + 257, *far = in.take(5) + 1;
  if (*letters > 286 || *far > 30) return false; // which mean nothing
  const std::size_t n = in.take(4) + 4;
  static constexpr std::uint8_t order[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
  std::array<std::uint8_t, 19> own{};
  for (std::size_t i = 0; i < n; ++i) own[order[i]] = std::uint8_t(in.take(3));
  const Codes meta(own.data(), own.size(), false);
  if (!meta.ok) return false;
  for (std::size_t i = 0; i < *letters + *far;) {
    const int s = meta.read(in);
    if (s < 0 || in.past()) return false;
    if (s < 16) {
      lengths[i++] = std::uint8_t(s);
      continue;
    }
    if (s == 16 && i == 0) return false;
    const std::uint8_t again = s == 16 ? lengths[i - 1] : std::uint8_t(0);
    const std::size_t times = s == 16 ? 3 + in.take(2) : s == 17 ? 3 + in.take(3) : 11 + in.take(7);
    if (i + times > *letters + *far) return false;
    std::fill_n(lengths.begin() + std::ptrdiff_t(i), times, again), i += times;
  }
  return true;
}

/// One block that says by its codes what is in it. False when it cannot be, or nobody wants it any more.
bool coded(Bits& in, const Codes& letter, const Codes& distance, Out& out) {
  while (out.pass_some()) {
    const int s = letter.read(in);
    if (s < 0 || s > 285 || in.past()) return false;
    if (s == 256) return true;
    if (s < 256) {
      if (!out.room(1)) return false;
      out.last.push_back(char(s));
      continue;
    }
    const std::size_t n = length_base[s - 257] + in.take(length_extra[s - 257]);
    const int d = distance.read(in);
    if (d < 0 || d > 29) return false;
    const std::size_t back = far_base[d] + in.take(d < 2 ? 0 : d / 2 - 1);
    if (back > out.last.size() || !out.room(n)) return false;
    for (std::size_t k = 0; k < n; ++k) out.last.push_back(out.last[out.last.size() - back]);
  }
  return false;
}

/// `n` bytes as they stand there.
bool stored(Packed& in, std::uint64_t n, Out& out) {
  while (n > 0) {
    if (!in.more() || !out.room(n)) return false;
    const std::size_t now = std::size_t(std::min<std::uint64_t>(n, in.part.size() - in.at));
    out.last.append(in.part, in.at, now), in.at += now, n -= now;
    if (!out.pass_some()) return false;
  }
  return true;
}

bool inflate(Packed& packed, Out& out) {
  Bits in{packed};
  for (bool last = false; !last;) {
    last = in.take(1) != 0;
    const std::uint32_t kind = in.take(2);
    if (kind == 3 || in.past()) return false;
    if (kind == 0) {
      in.take(in.count % 8);
      std::uint32_t n = in.take(16);
      if ((n ^ in.take(16)) != 0xFFFF || in.past() || !out.room(n)) return false;
      for (; n > 0 && in.count > 0; --n) out.last.push_back(char(in.held & 255)), in.held >>= 8, in.count -= 8; // those that were looked at already
      if (in.past() || !stored(packed, n, out)) return false;
      continue;
    }
    if (kind == 1) {
      if (!coded(in, usual(false), usual(true), out)) return false;
      continue;
    }
    std::array<std::uint8_t, most_letters + most_far> lengths{};
    std::size_t letters = 0, far = 0;
    if (!own_codes(in, lengths, &letters, &far)) return false;
    const Codes letter(lengths.data(), letters, true), distance(lengths.data() + letters, far, true);
    if (!letter.ok || !distance.ok || !coded(in, letter, distance, out)) return false;
  }
  return !in.past();
}

constexpr const char* broken = "it is no .zip, or a broken one";
constexpr std::uint64_t most_grown = 1032; ///< 258 bytes for two bits: as much as deflate makes of any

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
  if (whole > bounds.whole) return no(std::format("it is larger than {} GB", bounds.whole >> 30));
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
  std::vector<std::pair<std::uint64_t, std::uint64_t>> stand; // where each begins and ends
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
    // It is called there as it is here, and no more of it is said than so many bytes can ever come to.
    const auto front = bytes_at(in, head, 30 + std::uint64_t(name));
    if (!front || !front->starts_with("PK\x03\x04") || little(*front, 26, 2) != name || rows->compare(row - words - extra - name, name, *front, 30, name) != 0) return no(broken);
    e.at = std::uint64_t(head) + 30 + name + little(*front, 28, 2);
    if (e.at + e.packed > at || (e.how == 0 ? e.packed != e.size : e.size > e.packed * most_grown)) return no(broken);
    stand.emplace_back(head, e.at + e.packed), out.push_back(std::move(e));
  }
  // Two that share their bytes are how a small .zip comes to hold more than any could.
  std::ranges::sort(stand);
  for (std::size_t i = 1; i < stand.size(); ++i)
    if (stand[i].first < stand[i - 1].second) return no(broken);
  return out;
}

bool unpack(std::istream& in, const Entry& entry, const Taker& to, std::string* why, const std::stop_token& stop) {
  in.clear(), in.seekg(std::streamoff(entry.at));
  Packed packed{in, entry.packed, stop};
  Out out{to, entry.size, stop};
  const bool whole = in && (entry.how == 0 ? stored(packed, entry.packed, out) : inflate(packed, out)) && out.pass(0);
  if (stop.stop_requested() || !out.taken) return false;
  return (whole && out.gone == entry.size && out.sum == entry.crc) || (*why = "'" + entry.name + "' in it is broken", false);
}

std::optional<std::string> read(std::istream& in, const Entry& entry, std::string* why) {
  std::string out;
  const auto add = [&](std::string_view more) { return out += more, true; };
  return unpack(in, entry, add, why) ? std::optional(std::move(out)) : std::nullopt;
}

} // namespace living::zip
