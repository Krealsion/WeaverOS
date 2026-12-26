#include "letter_look.hpp"
#include "cells.hpp"

#include <zengine/font.hpp>

#include <algorithm>
#include <numeric>
#include <optional>
#include <string_view>

namespace terminal {

namespace {
using Is = LookRow::Is;
constexpr const char* point = "\xe2\x80\xa2";
constexpr std::size_t most_columns = 12;
constexpr int between = 3, narrow = 12; ///< columns of a table: so far apart, and none is made narrower than this for the others' sake

struct Row { ///< of the letter, as it was typed, without its end
  std::size_t from = 0, to = 0;
};
struct Glyph { ///< or two that make one
  std::size_t at = 0, size = 0;
  int cells = 1;
  bool bold = false, code = false, blank = false, ends = false; ///< `ends`: the row does here, as it did where it was typed
};
using Glyphs = std::vector<Glyph>;

int wide(const std::string& s, const LookSpan& span, Glyphs* out) {
  int all = 0;
  const std::string_view words(s);
  for (std::size_t at = span.at; at < span.at + span.size;) {
    std::size_t next = at;
    const auto [first, second] = zen::Font::next_two(words, next);
    (void)second;
    const std::size_t end = std::min(std::max(next, at + 1), span.at + span.size);
    const int cells = cells_of(first);
    if (out) out->push_back({at, end - at, cells, span.bold, span.code, s[at] == ' ', false});
    all += cells, at = end;
  }
  return all;
}

// ---- bold, and set apart ----

/// In [from, to), which may be several rows that belong together. The signs are not in what comes out.
void spans_in(const std::string& s, std::size_t from, std::size_t to, std::vector<LookSpan>& out) {
  // First what stands between backticks, in one row each, as it is found for a click (things.cpp): in there nothing else is a sign.
  struct Part {
    std::size_t from, to, inner_from, inner_to;
  };
  std::vector<Part> code;
  for (std::size_t row = from; row < to;) {
    const std::size_t end = std::min(s.find('\n', row), to);
    for (std::size_t open = s.find('`', row); open < end;) {
      const std::size_t many = std::min(s.find_first_not_of('`', open), end) - open, close = s.find(std::string(many, '`'), open + many);
      if (close == std::string::npos || close + many > end) break;
      std::size_t a = open + many, b = close;
      if (many > 1 && b - a > 2 && s[a] == ' ' && s[b - 1] == ' ') ++a, --b;
      if (s.find_first_not_of(' ', a) < b) code.push_back({open, close + many, a, b});
      open = s.find('`', close + many);
    }
    row = end + 1;
  }
  const auto in_code = [&](std::size_t at) { return std::ranges::any_of(code, [&](const Part& p) { return at >= p.from && at < p.to; }); };
  // Then what two stars on either side make bold. One star, or three, is left as it is.
  std::vector<std::pair<std::size_t, std::size_t>> bold;
  const auto two_stars = [&](std::size_t at) {
    for (; (at = s.find("**", at)) != std::string::npos && at + 2 <= to; ++at) {
      const std::size_t many = std::min(s.find_first_not_of('*', at), to) - at;
      if (many == 2 && !in_code(at)) return at;
      at += many - 1;
    }
    return std::string::npos;
  };
  const auto blank = [&](std::size_t at) { return at >= to || at < from || s[at] == ' ' || s[at] == '\n'; };
  for (std::size_t open = two_stars(from); open != std::string::npos;) {
    const std::size_t close = two_stars(open + 2);
    if (close == std::string::npos) break;
    if (blank(open + 2) || blank(close - 1)) {
      open = close;
      continue;
    }
    bold.emplace_back(open, close), open = two_stars(close + 2);
  }
  // What is between the signs, piece by piece.
  std::size_t at = from;
  auto c = code.begin();
  auto b = bold.begin();
  const auto put = [&](std::size_t end, bool is_code) {
    while (at < end) {
      while (b != bold.end() && at >= b->second + 2) ++b;
      const bool within = b != bold.end() && at >= b->first;
      if (within && at < b->first + 2) at = b->first + 2;
      else if (within && at >= b->second) at = b->second + 2;
      else {
        const std::size_t stop = std::min(end, b == bold.end() ? end : within ? b->second : b->first);
        out.push_back({at, stop - at, within, is_code}), at = stop;
      }
    }
  };
  for (; c != code.end(); ++c) put(c->from, false), at = c->inner_from, put(c->inner_to, true), at = c->to;
  put(to, false);
}

/// `hidden`: where rows go on after the first, the blanks that they were set in by, for a list whose rows hang anyway.
Glyphs glyphs_of(const std::string& s, std::size_t from, std::size_t to, bool hang) {
  std::vector<LookSpan> spans;
  spans_in(s, from, to, spans);
  Glyphs out;
  for (const LookSpan& span : spans)
    for (std::size_t at = span.at, end = span.at + span.size; at < end;) {
      const std::size_t row = std::min(s.find('\n', at), end);
      if (row > at) (void)wide(s, {at, row - at, span.bold, span.code}, &out);
      at = row;
      if (at == end) break;
      out.push_back({at, 0, 0, false, false, false, true}), ++at;
      while (hang && at < end && s[at] == ' ') ++at;
    }
  return out;
}

// ---- into rows ----

using Line = std::vector<LookPiece>;
void add(Line& to, const Glyph& g, int col) {
  if (!to.empty()) {
    LookPiece& last = to.back();
    if (last.instead.empty() && last.at + last.size == g.at && last.bold == g.bold && last.code == g.code && last.col + last.cells == col) return void((last.size += g.size, last.cells += g.cells));
  }
  to.push_back({g.at, g.size, {}, col, g.cells, g.bold, g.code});
}
/// Broken between words where there is a place. The first row begins at `in`, those after it at `hang`; none goes past `across`.
std::vector<Line> broken_at(const Glyphs& all, int in, int hang, int across) {
  std::vector<Line> out;
  std::size_t from = 0;
  int left = in;
  for (;;) {
    std::size_t end = from, gap = 0;
    int col = left;
    while (end < all.size() && !all[end].ends && (end == from || col + all[end].cells <= across || all[end].blank)) { // a blank at the end of a row is in nobody's way
      col += all[end].cells;
      if (all[end++].blank) gap = end;
    }
    if (end < all.size() && !all[end].ends && gap > from) end = gap;
    Line line;
    col = left;
    for (std::size_t i = from; i < end; ++i) add(line, all[i], col), col += all[i].cells;
    out.push_back(std::move(line));
    if (end == all.size()) return out;
    from = end + all[end].ends, left = hang;
    if (from == all.size() && !all.back().ends) return out;
  }
}
int cells_in(const Glyphs& all) {
  int most = 0, now = 0;
  for (const Glyph& g : all) now = g.ends ? 0 : now + g.cells, most = std::max(most, now);
  return most;
}

// ---- what a row is ----

bool only(std::string_view s, std::string_view of) { return s.find_first_not_of(of) == std::string_view::npos; }
/// The beginning or the end of a block, as things.cpp has it. One that says more behind it than what is in the block is none to
/// be left out.
bool a_fence(std::string_view row, bool* plain) {
  const std::size_t from = std::min(row.find_first_not_of(' '), row.size());
  row.remove_prefix(from);
  if (!row.starts_with("```") && !row.starts_with("~~~")) return false;
  row.remove_prefix(std::min(row.find_first_not_of(row[0]), row.size()));
  while (row.ends_with(' ')) row.remove_suffix(1);
  while (row.starts_with(' ')) row.remove_prefix(1);
  *plain = row.size() <= 12 && std::ranges::all_of(row, [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '#'; });
  return true;
}
/// "## A heading": where its words begin; 0: it is none.
std::size_t a_heading(std::string_view row) {
  const std::size_t many = std::min(row.find_first_not_of('#'), row.size());
  const std::size_t from = std::min(row.find_first_not_of(' ', many), row.size());
  return many >= 1 && many <= 6 && from > many && from < row.size() ? from : 0;
}
struct Mark { ///< before a row of a list
  int in = 0;
  std::size_t at = 0, size = 0, words = 0;
  bool numbered = false;
};
std::optional<Mark> a_mark(std::string_view row) {
  Mark m;
  m.at = std::min(row.find_first_not_of(' '), row.size()), m.in = int(m.at);
  std::size_t at = m.at;
  while (at < row.size() && at - m.at < 4 && row[at] >= '0' && row[at] <= '9') ++at;
  m.numbered = at > m.at;
  if (at == row.size() || (m.numbered ? row[at] != '.' && row[at] != ')' : row[at] != '-' && row[at] != '*' && row[at] != '+')) return std::nullopt;
  m.size = at + 1 - m.at, m.words = std::min(row.find_first_not_of(' ', at + 1), row.size());
  if (m.words == at + 1 || m.words == row.size() || m.in > 24) return std::nullopt;
  return m;
}

// ---- tables ----

struct Field {
  std::size_t from = 0, to = 0;
  std::vector<std::size_t> without; ///< the strokes in front of a `|` that is none of the table's
};
/// What stands between the lines. One in backticks is none of the table's.
std::vector<Field> cells_of_row(const std::string& s, const Row& row) {
  std::vector<Field> out;
  std::size_t from = s.find('|', row.from) + 1;
  Field now{from, from, {}};
  for (std::size_t at = from; at < row.to; ++at) {
    if (s[at] == '`') {
      const std::size_t many = std::min(s.find_first_not_of('`', at), row.to) - at, close = s.find(std::string(many, '`'), at + many);
      at = close != std::string::npos && close + many <= row.to ? close + many - 1 : at + many - 1;
    } else if (s[at] == '\\' && at + 1 < row.to && s[at + 1] == '|') now.without.push_back(at), ++at;
    else if (s[at] == '|') now.to = at, out.push_back(now), now = {at + 1, at + 1, {}};
  }
  if (s.find_first_not_of(' ', now.from) < row.to) now.to = row.to, out.push_back(now);
  for (Field& c : out) {
    while (c.from < c.to && s[c.from] == ' ') ++c.from;
    while (c.to > c.from && s[c.to - 1] == ' ') --c.to;
  }
  return out;
}
bool begins_with_a_line(const std::string& s, const Row& r) { return s.find_first_not_of(' ', r.from) < r.to && s[s.find_first_not_of(' ', r.from)] == '|'; }
bool parts_a_table(const std::string& s, const Row& r) {
  const std::string_view row = std::string_view(s).substr(r.from, r.to - r.from);
  return begins_with_a_line(s, r) && only(row, "|-: ") && row.find('-') != std::string_view::npos;
}

struct Table {
  std::vector<std::vector<Glyphs>> rows; ///< the head first
  std::vector<bool> right;               ///< its words stand at the right end of the column
};
void lay_table(const Table& t, int across, std::vector<LookRow>& out) {
  const std::size_t n = t.right.size();
  std::vector<int> want(n, 0), has(n, 0);
  for (const auto& row : t.rows)
    for (std::size_t i = 0; i < n; ++i) want[i] = std::max(want[i], cells_in(row[i]));
  const int room = across - between * int(n - 1);
  int all = std::accumulate(want.begin(), want.end(), 0);
  if (all <= room) has = want;
  else {
    for (std::size_t i = 0; i < n; ++i) has[i] = std::min(want[i], narrow);
    int spare = room - std::accumulate(has.begin(), has.end(), 0);
    if (spare < 0) { // no room for columns: row by row, each word with what stands over it
      for (std::size_t r = 1; r < t.rows.size(); ++r) {
        for (std::size_t i = 0; i < n; ++i) {
          const Glyphs& words = t.rows[r][i];
          if (words.empty()) continue;
          Line head;
          int col = i ? 2 : 0;
          if (i || t.rows[r][0].empty()) {
            for (const Glyph& g : t.rows[0][i]) add(head, {g.at, g.size, g.cells, true, g.code}, col), col += g.cells;
            if (col > (i ? 2 : 0)) head.push_back({0, 0, ":", col, 1, true, false}), col += 2;
          }
          Glyphs bold = words;
          if (i == 0) for (Glyph& g : bold) g.bold = true;
          for (Line& line : broken_at(bold, col, 4, across)) {
            if (!head.empty()) line.insert(line.begin(), head.begin(), head.end()), head.clear();
            out.push_back({Is::Table, std::move(line)});
          }
        }
        if (r + 1 < t.rows.size()) out.push_back({});
      }
      return;
    }
    // What is left goes to those that want more, to the one that is furthest from it first.
    while (spare > 0) {
      std::size_t most = 0;
      for (std::size_t i = 1; i < n; ++i)
        if (want[i] * has[most] > want[most] * has[i]) most = i;
      if (has[most] >= want[most]) break;
      ++has[most], --spare;
    }
  }
  const std::size_t begins = out.size();
  bool several = false;
  std::vector<std::size_t> ends;
  for (std::size_t r = 0; r < t.rows.size(); ++r) {
    std::vector<LookRow> rows;
    int left = 0;
    for (std::size_t i = 0; i < n; left += has[i] + between, ++i) {
      Glyphs words = t.rows[r][i];
      if (r == 0) for (Glyph& g : words) g.bold = true;
      const std::vector<Line> lines = broken_at(words, 0, 0, std::max(1, has[i]));
      for (std::size_t k = 0; k < lines.size(); ++k) {
        if (rows.size() <= k) rows.push_back({Is::Table, {}});
        const int wide = lines[k].empty() ? 0 : lines[k].back().col + lines[k].back().cells, by = left + (t.right[i] ? std::max(0, has[i] - wide) : 0);
        for (LookPiece p : lines[k]) p.col += by, rows[k].pieces.push_back(std::move(p));
      }
    }
    several |= rows.size() > 1;
    for (LookRow& row : rows) out.push_back(std::move(row));
    ends.push_back(out.size() - 1);
  }
  out[ends.front()].line = true;
  if (several)
    for (std::size_t i = begins; i + 1 < out.size(); ++i) out[i].line |= std::ranges::find(ends, i) != ends.end();
}
} // namespace

std::vector<LookRow> laid_out(const std::string& s, int across) {
  across = std::max(across, 8);
  std::vector<Row> rows;
  for (std::size_t at = 0; at <= s.size();) {
    const std::size_t end = std::min(s.find('\n', at), s.size());
    rows.push_back({at, end}), at = end + 1;
  }
  const auto of = [&](std::size_t i) { return std::string_view(s).substr(rows[i].from, rows[i].to - rows[i].from); };
  const auto empty = [&](std::size_t i) { return only(of(i), " "); };
  const auto table_at = [&](std::size_t i) { return i + 1 < rows.size() && begins_with_a_line(s, rows[i]) && parts_a_table(s, rows[i + 1]) && !parts_a_table(s, rows[i]); };
  bool plain = false;
  std::vector<LookRow> out;
  const auto words = [&](std::size_t from, std::size_t to, int in, int hang, Is is, Line before = {}) {
    Glyphs all = glyphs_of(s, from, to, hang > 0);
    if (is == Is::Heading) for (Glyph& g : all) g.bold = true;
    for (Line& line : broken_at(all, in, hang, across)) {
      if (!before.empty()) line.insert(line.begin(), before.begin(), before.end()), before.clear();
      out.push_back({is, std::move(line)});
    }
  };
  /// Whether this row is only more of what stands before it: no other thing begins with it.
  const auto goes_on = [&](std::size_t i) { return !empty(i) && !a_fence(of(i), &plain) && !a_heading(of(i)) && !a_mark(of(i)) && !table_at(i); };

  for (std::size_t i = 0; i < rows.size();) {
    if (a_fence(of(i), &plain)) {
      std::size_t end = i + 1;
      bool ignored = false;
      while (end < rows.size() && !a_fence(of(end), &ignored)) ++end;
      const bool whole = plain && ignored && end < rows.size();
      if (whole) {
        for (std::size_t k = i + 1; k < end; ++k) {
          Glyphs all;
          (void)wide(s, {rows[k].from, rows[k].to - rows[k].from}, &all);
          const std::vector<Line> lines = broken_at(all, 1, 3, std::max(8, across - 1));
          for (std::size_t n = 0; n < lines.size(); ++n) out.push_back({Is::Code, lines[n], k == i + 1 && n == 0, k + 1 == end && n + 1 == lines.size()});
        }
        i = end + 1;
        continue;
      }
      // Never ended, or with more behind the fence than a word: all of it as it was typed.
      for (const std::size_t last = std::min(end + 1, rows.size()); i < last; ++i) {
        Glyphs all;
        (void)wide(s, {rows[i].from, rows[i].to - rows[i].from}, &all);
        for (Line& line : broken_at(all, 0, 0, across)) out.push_back({Is::Words, std::move(line)});
      }
    } else if (table_at(i)) {
      Table t;
      const std::vector<Field> head = cells_of_row(s, rows[i]), under = cells_of_row(s, rows[i + 1]);
      std::size_t end = i + 2;
      while (end < rows.size() && begins_with_a_line(s, rows[end])) ++end;
      // One that has more in a row than its head has names for is not understood, and nor is one that would never end.
      bool fits = !head.empty() && head.size() <= most_columns && under.size() == head.size();
      for (std::size_t k = i; k < end && fits; ++k) {
        if (k == i + 1) continue;
        const std::vector<Field> cells = cells_of_row(s, rows[k]);
        if (cells.size() > head.size()) fits = false;
        std::vector<Glyphs> row(head.size());
        for (std::size_t c = 0; c < std::min(cells.size(), head.size()); ++c) {
          row[c] = glyphs_of(s, cells[c].from, cells[c].to, false);
          std::erase_if(row[c], [&](const Glyph& g) { return std::ranges::find(cells[c].without, g.at) != cells[c].without.end(); });
        }
        t.rows.push_back(std::move(row));
      }
      if (!fits) {
        for (; i < end; ++i) words(rows[i].from, rows[i].to, 0, 0, Is::Words);
        continue;
      }
      for (const Field& c : under) t.right.push_back(c.to - c.from > 1 && s[c.to - 1] == ':' && s[c.from] != ':');
      lay_table(t, across, out), i = end;
    } else if (const std::size_t from = a_heading(of(i))) {
      words(rows[i].from + from, rows[i].to, 0, 0, Is::Heading), ++i;
    } else if (const auto mark = a_mark(of(i))) {
      std::size_t end = i + 1;
      while (end < rows.size() && goes_on(end) && of(end).find_first_not_of(' ') > mark->at) ++end; // set in further than the sign is
      Line before;
      LookPiece sign{rows[i].from + mark->at, mark->size, {}, mark->in, int(mark->size)};
      if (!mark->numbered) sign.instead = point, sign.cells = 1;
      before.push_back(std::move(sign));
      const int hang = mark->in + int(mark->size) + 1;
      const std::size_t begins = out.size();
      words(rows[i].from + mark->words, rows[end - 1].to, hang, std::min(hang, across / 2), Is::Words, std::move(before)), i = end;
      out[begins].first = out.back().last = true;
    } else if (empty(i)) {
      out.push_back({}), ++i;
    } else {
      std::size_t end = i + 1;
      while (end < rows.size() && goes_on(end)) ++end;
      words(rows[i].from, rows[end - 1].to, 0, 0, Is::Words), i = end;
    }
  }
  return out;
}

std::vector<LookBox> shown_at(const std::vector<LookRow>& rows, std::size_t at, std::size_t size) {
  std::vector<LookBox> out;
  const std::size_t end = at + size;
  std::size_t next = at;
  for (std::size_t r = 0; r < rows.size() && next < end; ++r)
    for (const LookPiece& p : rows[r].pieces) {
      if (!p.instead.empty() || p.at + p.size <= next || p.at >= end) continue;
      if (p.at > next) return {}; // something in the middle of it is left out here
      // Its letters are as wide as cells but for a few signs, and those stand in no name of a command: by its share, then.
      const std::size_t from = next - p.at, to = std::min(end, p.at + p.size) - p.at;
      const auto col = [&](std::size_t byte) { return p.col + (p.size == std::size_t(p.cells) ? int(byte) : int(double(p.cells) * double(byte) / double(p.size) + 0.5)); };
      out.push_back({r, col(from), col(to) - col(from)});
      next = p.at + to;
      if (next == end) break;
    }
  return next == end ? out : std::vector<LookBox>{};
}

std::vector<LookSpan> spans_of(const std::string& words) {
  std::vector<LookSpan> out;
  const auto as_typed = [&](std::size_t from, std::size_t to) {
    if (to <= from) return;
    if (!out.empty() && !out.back().bold && !out.back().code && out.back().at + out.back().size == from) out.back().size += to - from;
    else out.push_back({from, to - from, false, false});
  };
  // What two stars begin may end in another row, but not beyond an empty one, and in a block of code nothing is a sign: there it stays
  // as it was typed, its fences too.
  std::size_t begins = 0;
  const auto until = [&](std::size_t end) {
    std::vector<LookSpan> here;
    spans_in(words, begins, end, here);
    for (const LookSpan& s : here) s.bold || s.code ? out.push_back(s) : as_typed(s.at, s.at + s.size);
    begins = end;
  };
  bool in_a_block = false, plain = false;
  for (std::size_t at = 0; at < words.size();) {
    const std::size_t end = std::min(words.find('\n', at), words.size()), next = std::min(end + 1, words.size());
    const bool fence = a_fence(std::string_view(words).substr(at, end - at), &plain);
    if (fence || in_a_block || end == at) {
      if (begins < at) until(at);
      as_typed(at, next), begins = next;
    }
    in_a_block ^= fence, at = next;
  }
  until(words.size());
  return out;
}

} // namespace terminal
