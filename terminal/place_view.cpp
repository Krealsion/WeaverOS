#include "place_view.hpp"
#include "editor.hpp"
#include "letter_look.hpp"
#include "look.hpp"

#include <zengine/font.hpp>
#include <zengine/ui/interface.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace terminal {

using namespace zen;

namespace {
constexpr const char* bold = "machine:monospace bold";

Color colour_of(const Theme& t, PageRow::Tone tone) {
  using Tone = PageRow::Tone;
  switch (tone) {
  case Tone::Faint: return t.faint;
  case Tone::Good: return look().good;
  case Tone::Ask: return look().ask;
  case Tone::Bad: return t.danger;
  case Tone::Mine: return t.accent;
  default: return t.text;
  }
}

/// How many letters a key's mark has: an arrow is one, though it is three bytes.
double letters_of(const std::string& mark) { return double(std::ranges::count_if(mark, [](char c) { return (std::uint8_t(c) & 0xc0) != 0x80; })); }

/// The letter of a key, where it can be pressed on a cap of its own, and else faint: it does something only where the keys are.
void draw_mark(Graphics& g, const Theme& t, const std::string& mark, Vector2 at, double size, double letter, double tall, bool live) {
  if (live) g.fill_rectangle({at.x - letter * 0.3, at.y + 1, letter * (letters_of(mark) + 0.6), tall - 2}, look().key, std::min(4.0, t.rounded * 0.5));
  g.draw_text(mark, at, size, live ? look().on_key : t.faint);
}

/// A font of letters that are all as wide, and words broken into rows for so much room: measured once, and again only when
/// the room or the letters are others. A window at rest asks for the same sixty times a second.
struct Measured {
  std::shared_ptr<const Font> thin, thick;
  double size = 0, letter = 0, tall = 0;
  struct For {
    double room = -1;
    std::vector<std::pair<std::size_t, std::size_t>> rows;
  };
  For kept[2]; ///< a list that is longer than its place is asked about with the room of the bar beside it and without, each time
  int last = 0;
  void look(const std::shared_ptr<const Font>& t, const std::shared_ptr<const Font>& b, double now) {
    if (t == thin && size == now) return;
    thin = t, thick = b, size = now, letter = t->advance(U'0', now), tall = t->line_height(now), kept[0] = kept[1] = {};
  }
  const std::vector<std::pair<std::size_t, std::size_t>>& in(const std::string& all, double wide) {
    for (const For& each : kept)
      if (each.room == wide) return each.rows;
    For& now = kept[last = 1 - last];
    return now.room = wide, now.rows = broken(all, std::size_t(std::max(4.0, wide / letter)));
  }
};

/// Words in letters that are all as wide, broken where they are too long, and cut after so many rows.
class Words : public Component {
public:
  std::string all;
  PageRow::Tone tone = PageRow::Tone::Plain;
  int most = 0;
  bool heavy = false;
  std::string name; ///< what it begins with, in its own tone; the rest is fainter then
  Hands* hands = nullptr; ///< somebody else's words: what is named in them can be clicked
  std::string whose;
  const Thing* thing_at(Vector2 where, Rectangle* box = nullptr) const {
    const Thing* out = nullptr;
    each_thing([&](const Thing& t, const Rectangle& b) { return !b.contains(where) || (out = &t, box ? void(*box = b) : void(), false); });
    return out;
  }
  const std::vector<Thing>& things() const { return _things; }
  /// Only one that is seen whole is one: what is cut off with a sign for more is no line that anybody has read.
  template <class F> void each_thing(F what) const {
    if (!hands || _cut.empty()) return;
    if (!_spans.empty()) return each_dressed(what);
    const auto& rows = _m.in(all, _cut_for);
    const std::size_t n = std::min(_cut.size(), rows.size()), seen = n < rows.size() ? rows[n - 1].first : all.size();
    for (std::size_t i = 0; i < n; ++i)
      for (const Thing& t : _things) {
        const auto [a, b] = rows[i];
        const std::size_t begin = std::max(t.at, a), to = std::min(t.at + t.size, b);
        if (begin >= to || t.at + t.size > seen) continue;
        const std::shared_ptr<const Font>& f = heavy && begin < name.size() ? _m.thick : _m.thin;
        const double x = _at.x + f->width(std::string_view(all).substr(a, begin - a), _m.size);
        if (!what(t, Rectangle{x, _at.y + double(i) * _m.tall, f->width(std::string_view(all).substr(begin, to - begin), _m.size), _m.tall})) return;
      }
  }
  /// Bold words and `these` are seen as such, in rows that stay as they were typed. Its signs still have their room where a row is broken.
  void dress() {
    _spans = spans_of(all);
    if (_spans.size() == 1) _spans.clear(); // there is nothing of the kind in it
  }
  explicit Words(std::string words, std::string first = {}) : all(first + (first.empty() || words.empty() ? "" : "  ") + words), name(std::move(first)) { width(fill()); }
  std::string words() const override { return all; }

protected:
  bool takes_focus() const override { return false; } // as PlaceRow
  const Measured& measured() { return _m.look(font(mono), font(bold), theme().text_size), _m; }
  std::size_t how_many(double wide) {
    (void)measured();
    const std::size_t n = _m.in(all, wide).size();
    return most > 0 ? std::min(n, std::size_t(most)) : n;
  }
  double fit_width(double widest) override { return std::min(widest, measured().thin->width(all, theme().text_size) + 1); }
  double fit_height(double wide) override { return double(how_many(wide)) * measured().tall; }
  void draw(Graphics& g) override { say(g, box()); }
  void update(double) override {
    if (!hands) return;
    if (_looked != hands->news) {
      _looked = hands->news, _things = hands->find(all, false);
      // What has a sign in it that is not seen here does not read as it would be run.
      if (!_spans.empty()) std::erase_if(_things, [&](const Thing& t) { return std::ranges::none_of(_spans, [&](const LookSpan& s) { return s.at <= t.at && t.at + t.size <= s.at + s.size; }); });
    }
    if (!hovered() || (ui() && ui()->held())) return;
    Rectangle at;
    const Thing* one = thing_at(ui()->mouse(), &at);
    if (one) each_thing([&](const Thing& t, const Rectangle& b) { return &t != one || (at = around(at, b), true); });
    hands->at(one, _things, whose, at);
  }
  Cursor cursor(Vector2 where) const override { return thing_at(where) ? Cursor::Hand : Cursor::Arrow; }
  void cut_anew() { _cut_for = -1; }
  void say(Graphics& g, const Rectangle& room) {
    (void)measured();
    _at = room.position();
    if (_cut_for != room.width || _cut_size != _m.size) { // what each row says, with a sign where there is more
      const std::size_t n = how_many(room.width);
      const auto& rows = _m.in(all, room.width);
      _cut_for = room.width, _cut_size = _m.size, _cut.clear();
      for (std::size_t i = 0; i < n; ++i) {
        const auto [from, to] = rows[i];
        std::string row = all.substr(from, to - from);
        const bool more = i + 1 == n && n < rows.size();
        if (!_spans.empty()) {
          Cut cut;
          double x = 0;
          const std::size_t end = more ? from + broken(row, std::max<std::size_t>(3, std::size_t(std::max(4.0, room.width / _m.letter)) - 1)).front().second : to;
          for (const LookSpan& s : _spans) {
            for (std::size_t a = std::max(s.at, from), b = std::min(s.at + s.size, end); a < b;) { // its name is a part by itself
              const std::size_t stop = a < name.size() ? std::min(b, name.size()) : b;
              Part p{a, stop - a, x, 0, s.bold || (heavy && a < name.size()), s.code};
              p.wide = (p.bold ? _m.thick : _m.thin)->width(std::string_view(all).substr(p.at, p.size), _m.size);
              x += p.wide, cut.parts.push_back(p), a = stop;
            }
          }
          if (more) cut.rest = "\xe2\x80\xa6", cut.after = x;
          _cut.push_back(std::move(cut));
          continue;
        }
        if (more) row = row.substr(0, broken(row, std::max<std::size_t>(3, std::size_t(std::max(4.0, room.width / _m.letter)) - 1)).front().second) + "\xe2\x80\xa6";
        const std::size_t mine = name.empty() ? row.size() : from < name.size() ? std::min(name.size() - from, row.size()) : 0;
        const double after = mine < row.size() ? _m.thin->width(row.substr(0, mine), _m.size) : 0;
        _cut.push_back({row.substr(0, mine), row.substr(mine), after});
      }
    }
    double y = room.y;
    for (const Cut& cut : _cut) {
      for (const Part& p : cut.parts)
        if (p.code) g.fill_rectangle({room.x + p.x - _m.letter * 0.2, y + 1, p.wide + _m.letter * 0.4, _m.tall - 2}, look().field, std::min(3.0, theme().rounded * 0.5));
      y += _m.tall;
    }
    if (hands) each_thing([&](const Thing& t, const Rectangle& b) { return hands->draw(g, theme(), b, hands->is_at(t, whose)), true; });
    const auto fixed = g.font(heavy ? bold : mono);
    y = room.y;
    for (const auto& [first, rest, after, parts] : _cut) {
      for (const Part& p : parts) {
        const auto of = g.font(p.bold ? bold : mono);
        const bool mine = p.at < name.size() || name.empty();
        g.draw_text(all.substr(p.at, p.size), {room.x + p.x, y}, _m.size, colour_of(theme(), mine ? tone : heavy || tone == PageRow::Tone::Mine || tone == PageRow::Tone::Good ? PageRow::Tone::Plain : PageRow::Tone::Faint));
      }
      if (!first.empty()) g.draw_text(first, {room.x, y}, _m.size, colour_of(theme(), tone));
      if (!rest.empty()) {
        const auto thin = g.font(mono);
        g.draw_text(rest, {room.x + after, y}, _m.size, colour_of(theme(), heavy || tone == PageRow::Tone::Mine || tone == PageRow::Tone::Good ? PageRow::Tone::Plain : PageRow::Tone::Faint));
      }
      y += _m.tall;
    }
  }

private:
  struct Part { ///< of a dressed row
    std::size_t at = 0, size = 0;
    double x = 0, wide = 0;
    bool bold = false, code = false;
  };
  struct Cut {
    std::string first, rest;
    double after = 0;
    std::vector<Part> parts = {};
  };
  template <class F> void each_dressed(F what) const {
    const auto& rows = _m.in(all, _cut_for);
    const std::size_t n = std::min(_cut.size(), rows.size()), seen = n < rows.size() ? rows[n - 1].first : all.size();
    for (std::size_t i = 0; i < n; ++i)
      for (const Part& p : _cut[i].parts)
        for (const Thing& t : _things) {
          const std::size_t begin = std::max(t.at, p.at), to = std::min(t.at + t.size, p.at + p.size);
          if (begin >= to || t.at + t.size > seen) continue;
          const std::shared_ptr<const Font>& f = p.bold ? _m.thick : _m.thin;
          if (!what(t, Rectangle{_at.x + p.x + f->width(std::string_view(all).substr(p.at, begin - p.at), _m.size), _at.y + double(i) * _m.tall, f->width(std::string_view(all).substr(begin, to - begin), _m.size), _m.tall})) return;
        }
  }
  std::vector<LookSpan> _spans; ///< none: it is drawn as it was typed
  mutable Measured _m;
  std::vector<Cut> _cut;
  double _cut_for = -1, _cut_size = 0;
  Vector2 _at; ///< where its first row stands
  std::vector<Thing> _things;
  std::uint64_t _looked = 0;
};

/// A letter whole, as it was meant. What is named in it is found in it as it was written, and stands where that is seen.
class Letter : public Component {
public:
  /// `on`: the one of its things that the keys stand on.
  Letter(std::string words, std::string whose, Hands* hands, bool theirs, std::optional<Thing>& on) : _words(std::move(words)), _whose(std::move(whose)), _hands(hands), _theirs(theirs), _on(on) {
    width(fill());
    if (!_hands) return;
    on_click([this] {
      if (const Thing* one = thing_at(ui()->mouse())) _hands->click(*one, _things, _whose);
    });
    on_context([this](Vector2 at) {
      if (const Thing* one = thing_at(at)) Hands::open(*ui(), _hands->menu(*one, _things, _whose), at);
    });
  }
  std::string words() const override { return _words; }
  const std::string& whose() const { return _whose; }
  template <class F> void each_thing(F what) const {
    for (const auto& [i, boxes] : _seen)
      for (const LookBox& b : boxes)
        if (!what(_things[i], box_of(b))) return;
  }
  /// Nothing, as long as it was not laid out and looked through: one that was made just now is no letter without things.
  std::optional<int> many() const { return _rows.empty() || !_hands || _looked != _hands->news ? std::nullopt : std::optional(int(_seen.size())); }
  /// From the one that is stood on to the next that is seen, and round again. Where it stands, with all of its rows.
  std::optional<Rectangle> step(int by) {
    if (_seen.empty()) return _on.reset(), std::nullopt;
    const auto at = std::ranges::find_if(_seen, [&](const auto& s) { return _on && _things[s.first] == *_on; });
    const std::ptrdiff_t many = std::ptrdiff_t(_seen.size()), now = at == _seen.end() ? (by > 0 ? -1 : many) : at - _seen.begin();
    const auto& [i, boxes] = _seen[std::size_t((now + by + many) % many)];
    _on = _things[i];
    Rectangle all = box_of(boxes.front());
    for (const LookBox& b : boxes) all = around(all, box_of(b));
    return all;
  }
  bool take() {
    const auto at = std::ranges::find_if(_seen, [&](const auto& s) { return _on && _things[s.first] == *_on; });
    if (at == _seen.end()) return false; // it is none any more, or is not seen as it would be run
    const Thing one = _things[at->first];
    const std::vector<Thing> all = _things;
    return _hands->click(one, all, std::string(_whose)), true; // and by then this letter may be gone
  }

protected:
  bool takes_focus() const override { return false; } // as PlaceRow
  double fit_height(double wide) override { return lay(wide), _tall; }
  void update(double) override {
    if (!_hands) return;
    if (_looked != _hands->news) _looked = _hands->news, _things = _hands->find(_words, false), find_them();
    if (!hovered() || (ui() && ui()->held())) return;
    Rectangle at;
    const Thing* one = thing_at(ui()->mouse(), &at);
    if (one) each_thing([&](const Thing& t, const Rectangle& b) { return &t != one || (at = around(at, b), true); });
    _hands->at(one, _things, _whose, at);
  }
  Cursor cursor(Vector2 where) const override { return thing_at(where) ? Cursor::Hand : Cursor::Arrow; }
  bool covers() const override { return _hands; }
  void draw(Graphics& g) override {
    const Rectangle room = inside();
    lay(room.width);
    const Theme& t = theme();
    const double x = room.x, w = _letter, size = _size;
    if (_theirs) g.fill_rectangle({x, room.y, 2, room.height}, look().theirs);
    const double left = x + in(), right = room.right();
    for (std::size_t i = 0; i < _rows.size(); ++i) {
      const LookRow& row = _rows[i];
      const double y = room.y + _at[i];
      if (row.is == LookRow::Is::Code) { // one ground under all of its rows, round where it begins and ends
        const double round = std::min(t.rounded, _row / 2), above = row.first ? 0 : round + 1, under = row.last ? 0 : round + 1;
        const Rectangle mine{left, y - (row.first ? pad() : 0), right - left, _row + (row.first ? pad() : 0) + (row.last ? pad() : 0)};
        g.fill_rectangle(mine, look().field, row.first || row.last ? round : 0);
        if (above > 0 && row.last) g.fill_rectangle({mine.x, mine.y, mine.width, round}, look().field);
        if (under > 0 && row.first) g.fill_rectangle({mine.x, mine.bottom() - round, mine.width, round}, look().field);
      } else
        for (const LookPiece& p : row.pieces)
          if (p.code) g.fill_rectangle({left + w * p.col - w * 0.25, y + 1, w * (p.cells + 0.5), _row - 2}, look().field, std::min(3.0, t.rounded * 0.5));
    }
    if (_hands) each_thing([&](const Thing& one, const Rectangle& b) { return _hands->draw(g, t, b, _hands->is_at(one, _whose) || (_on && one == *_on)), true; });
    for (std::size_t i = 0; i < _rows.size(); ++i) {
      const LookRow& row = _rows[i];
      const double y = room.y + _at[i];
      for (const LookPiece& p : row.pieces) {
        const auto font = g.font(p.bold ? bold : mono);
        g.draw_text(p.instead.empty() ? _words.substr(p.at, p.size) : p.instead, {left + w * p.col, y + (_row - _high) / 2}, size, t.text);
      }
      if (row.line) g.fill_rectangle({left, std::round(y + _row + between_rows() * 0.4), std::min(right - left, w * _wide_of[i]), 1}, t.line);
    }
  }

private:
  double in() const { return _theirs ? _letter * 1.1 : 0; }
  double pad() const { return std::round(_row * 0.25); }
  double between_rows() const { return std::round(_row * 0.45); }
  const Thing* thing_at(Vector2 where, Rectangle* box = nullptr) const {
    const Thing* out = nullptr;
    each_thing([&](const Thing& t, const Rectangle& b) { return !b.contains(where) || (out = &t, box ? void(*box = b) : void(), false); });
    return out;
  }
  Rectangle box_of(const LookBox& b) const { return {inside().x + in() + _letter * b.col, inside().y + _at[b.row], _letter * b.cells, _row}; }
  void find_them() {
    _seen.clear();
    for (std::size_t i = 0; i < _things.size(); ++i) {
      std::vector<LookBox> boxes;
      const Thing& t = _things[i];
      // Row by row, as the ends of rows are not seen: where one of them is not seen as it is run, all of it is none.
      const auto rows_of = [&](std::size_t from, const std::size_t to) {
        while (from < to) {
          const std::size_t end = std::min(_words.find('\n', from), to), begins = std::min(_words.find_first_not_of(' ', from), end);
          std::size_t last = end;
          while (last > begins && _words[last - 1] == ' ') --last;
          const auto here = last > begins ? shown_at(_rows, begins, last - begins) : std::vector<LookBox>{};
          if (last > begins && here.empty()) return false;
          boxes.insert(boxes.end(), here.begin(), here.end()), from = end + 1;
        }
        return true;
      };
      const bool whole = t.steps.empty() ? rows_of(t.at, t.at + t.size) : std::ranges::all_of(t.steps, [&](const Step& s) { return rows_of(s.at, s.at + s.size); });
      if (whole && !boxes.empty()) _seen.emplace_back(i, std::move(boxes));
    }
  }
  void lay(double wide) {
    const auto thin = font(mono);
    if (thin == _font && _size == theme().text_size && _for == wide) return;
    _font = thin, _size = theme().text_size, _for = wide, _letter = thin->advance(U'0', _size), _high = thin->line_height(_size), _row = std::round(_high * 1.2); // a letter is read, and has some air between its rows
    _rows = laid_out(_words, int(std::max(8.0, (wide - in()) / _letter)));
    while (_rows.size() > 1 && _rows.back().pieces.empty()) _rows.pop_back(); // it ends with its words
    _at.clear(), _wide_of.clear();
    double y = 0;
    int table = 0;
    for (std::size_t i = 0; i < _rows.size(); ++i) {
      const LookRow& row = _rows[i];
      const bool code = row.is == LookRow::Is::Code, after_words = i > 0 && !_rows[i - 1].pieces.empty();
      if (code && row.first) y += pad() + (after_words ? pad() : 0);
      else if (after_words && (row.is == LookRow::Is::Heading || (row.first && !_rows[i - 1].last))) y += pad();
      else if (row.first && after_words) y += std::round(pad() * 0.5);
      _at.push_back(y), y += _row;
      if (code && row.last) y += pad() + (i + 1 < _rows.size() && !_rows[i + 1].pieces.empty() ? pad() : 0);
      if (row.line) y += between_rows();
      _wide_of.push_back(0);
      // The line under a row of a table is as long as the widest of its rows.
      if (row.is != LookRow::Is::Table) table = 0;
      else {
        for (const LookPiece& p : row.pieces) table = std::max(table, p.col + p.cells);
        for (std::size_t k = i + 1; k-- > 0 && _rows[k].is == LookRow::Is::Table;) _wide_of[k] = table;
      }
    }
    _tall = std::max(_row, y), find_them();
  }

  std::string _words, _whose;
  Hands* _hands;
  bool _theirs;
  std::optional<Thing>& _on;
  std::vector<LookRow> _rows;
  std::vector<double> _at;   ///< where each begins, from the top
  std::vector<int> _wide_of; ///< in letters, of the table that it is in
  std::vector<Thing> _things;
  std::vector<std::pair<std::size_t, std::vector<LookBox>>> _seen;
  std::uint64_t _looked = 0;
  std::shared_ptr<const Font> _font;
  double _size = 0, _for = -1, _letter = 1, _high = 1, _row = 1, _tall = 1;
};

/// A row's own words: its mark, its sign, the bar beside what is somebody else's, what it says and what stands at its end. One
/// part and not six, as there are many rows and each part is laid out again in each step.
class RowLine : public Words {
public:
  /// Other words in the same row, and how wide it is to be at least.
  void say_now(const std::string& words, const std::string& right, const std::string& as_wide) {
    if (all != words) all = words, _wide_for = 0, cut_anew();
    if (_r.as_wide != as_wide) _r.as_wide = as_wide, _wide_for = 0;
    if (_r.right != right) _r.right = right, _end = 0, cut_anew();
  }
  bool was_dragged() const { return _moved; }
  /// What it says as a whole, its name too.
  std::string words() const override { return _r.column ? _r.name + "  " + all : all; }
  /// The box with its value, for a check; nothing when there is none.
  Rectangle taken_at() const { return _r.takes ? const_cast<RowLine*>(this)->box_of() : Rectangle{}; }
  const std::string& row() const { return _r.id; }
  RowLine(const PageRow& r, std::function<bool()> live) : Words(r.words, r.column ? std::string{} : r.name), _r(r), _live(std::move(live)) { tone = r.tone, most = r.rows, heavy = r.tone == PageRow::Tone::Strong; if (r.dressed) dress(); }

protected:
  double before() { // where its words begin
    const double w = measured().letter;
    return (_r.mark.empty() ? _r.unmarked ? w * 1.9 : 0 : w * (double(_r.mark.size()) + 0.9)) + (_r.sign.empty() ? 0 : w * 1.9) + (_r.theirs ? w * 1.1 : 0) + column();
  }
  double column() { return _r.column ? measured().letter * double(_r.column) : 0; }
  double end(double wide) {
    if (_r.right.empty() || (_r.spare && wide < measured().letter * 34)) return 0;
    if (_end <= 0 || _end_for != measured().size) _end_for = measured().size, _end = measured().thin->width(_r.right, measured().size) + measured().letter * 1.5;
    // It never lies over a value that one can take hold of: where both have no room, it is the one that goes.
    return _r.spare && _r.takes && wide - before() - _end < measured().letter * std::clamp(letters_of(all) + 1, 5.0, 11.0) ? 0 : _end;
  }
  double fit_height(double wide) override { return Words::fit_height(wide - before() - end(wide)); }
  /// Where the words stand that can be taken hold of, with some room around them: enough for a hand also where it is one digit.
  Rectangle box_of() {
    const Rectangle in = inside();
    const double w = measured().letter, room = in.width - before() - end(in.width);
    if (_wide_for != measured().size) _wide = std::max(measured().thin->width(all, measured().size), _r.as_wide.empty() ? 0.0 : measured().thin->width(_r.as_wide, measured().size)), _wide_for = measured().size;
    return {in.x + before() - w * 0.5, in.y - 1, std::min(room, std::max(w * 4, _wide)) + w, measured().tall + 2};
  }
  void on_press(Vector2 at) override { _from = at, _moved = false, _taken = _r.drag && box_of().contains(at); }
  void on_drag(Vector2 at) override {
    if (!_taken) return;
    const double letters = (at.x - _from.x) / measured().letter;
    if (!_moved && std::abs(letters) < 0.5) return;
    _moved = true, say_now(_r.drag(letters, false), _r.right, _r.as_wide);
  }
  void on_release(Vector2 at) override {
    if (_taken && _moved) say_now(_r.drag((at.x - _from.x) / measured().letter, true), _r.right, _r.as_wide);
    _taken = false;
  }
  Cursor cursor(Vector2 where) const override {
    if (_taken || (_r.takes && const_cast<RowLine*>(this)->box_of().contains(where))) return _r.drag ? Cursor::Across : Cursor::Words;
    return !_r.id.empty() && _r.goes_on ? Cursor::Hand : Words::cursor(where);
  }
  void draw(Graphics& g) override {
    const Rectangle in = inside();
    const double w = measured().letter, size = measured().size;
    if (_r.takes) {
      const Rectangle b = box_of();
      const bool at_it = _taken || (hovered() && ui() && b.contains(ui()->mouse()));
      const double round = std::min(4.0, theme().rounded * 0.5);
      g.fill_rectangle(b, at_it ? look().hover : look().field, round);
      g.draw_rectangle(b, _taken ? theme().accent : look().rim, 1, round);
    }
    double x = in.x + (_r.unmarked ? w * 1.9 : 0);
    if (!_r.mark.empty() || !_r.sign.empty()) {
      const auto fixed = g.font(bold);
      if (!_r.mark.empty()) draw_mark(g, theme(), _r.mark, {x, in.y}, size, w, measured().tall, _live()), x += w * (double(_r.mark.size()) + 0.9);
      if (!_r.sign.empty()) g.draw_text(_r.sign, {x, in.y}, size, colour_of(theme(), _r.sign_tone)), x += w * 1.9;
    }
    if (_r.theirs) g.fill_rectangle({x, in.y, tone == PageRow::Tone::Strong ? 3.0 : 2.0, in.height}, look().theirs), x += w * 1.1;
    if (_r.column) {
      const auto fixed = g.font(heavy ? bold : mono);
      g.draw_text(_r.name, {x, in.y}, size, colour_of(theme(), PageRow::Tone::Plain));
      if (tone == PageRow::Tone::Plain && !_r.takes) tone = PageRow::Tone::Faint; // the name is what one looks for
      x += column();
    }
    const double at_end = end(in.width);
    say(g, {x, in.y, in.right() - at_end - x, in.height});
    if (at_end <= 0) return;
    const auto fixed = g.font(mono);
    g.draw_text(_r.right, {in.right() - at_end + w * 1.5, in.y}, size, theme().faint);
  }
  bool covers() const override { return !_r.id.empty() || hands; }

private:
  PageRow _r;
  std::function<bool()> _live;
  double _end = 0, _end_for = 0;
  Vector2 _from;
  bool _taken = false, _moved = false;
  double _wide = 0, _wide_for = 0;
};

/// What can be done, with its key: a row, or a button with the key's mark on it. One part draws both.
class Marked : public Component {
public:
  /// `before`: done first by a click, whose place has the keys from then on.
  Marked(const Deed& d, bool button, bool narrow, std::function<bool()> live, std::function<void()> before) : _d(d), _said(d.name + (d.faint.empty() ? "" : "  " + d.faint)), _button(button), _live(std::move(live)) {
    if (!narrow) width(fill());
    if (d.act) on_click([before = std::move(before), act = d.act] { before(), act(); });
  }
  std::string words() const override { return "[" + _d.mark + "] " + _d.name + (_d.faint.empty() ? "" : "  " + _d.faint); }

protected:
  const Measured& measured() const { return _m.look(font(mono), font(bold), theme().text_size), _m; }
  double letter() const { return measured().letter; }
  double tall_row() const { return measured().tall; }
  double lead() const { return letter() * (std::max(1.0, letters_of(_d.mark)) + (_button ? 2.4 : 1.6)); }
  double side() const { return _button ? letter() * 1.1 : 0; }
  double up() const { return _button ? std::round(tall_row() * 0.22) : 0; }
  const std::string& said() const { return _said; }
  const std::vector<std::pair<std::size_t, std::size_t>>& rows(double wide) const {
    const double room = wide - lead() - side() * 2;
    return _m.in(_said, room);
  }
  double fit_width(double widest) override { return std::min(widest, std::ceil(lead() + side() * 2 + font(mono)->width(said(), theme().text_size) + 1)); }
  double fit_height(double wide) override { return tall_row() * double(rows(wide).size()) + up() * 2; }
  bool covers() const override { return true; }
  bool takes_focus() const override { return false; }
  Cursor cursor(Vector2) const override { return Cursor::Hand; }
  void update(double dt) override { _warm = std::clamp(_warm + (hovered() ? dt : -dt) * 8, 0.0, 1.0); }
  void draw(Graphics& g) override {
    const Theme& t = theme();
    const double size = t.text_size, h = tall_row(), w = letter();
    const bool strong = _button && _d.first;
    const Color ink = t.text;
    if (_button) { // the one that somebody most likely wants has a rim: filled, it would look as if it were pressed already
      g.fill_rectangle(box(), held() ? t.raised.mixed(look().field, 0.3) : t.raised.mixed(look().hover, _warm), t.rounded * 0.6);
      g.draw_rectangle(box(), strong ? t.accent : look().rim, strong ? 2 : 1, t.rounded * 0.6);
    } else if (_warm > 0) g.fill_rectangle(box(), look().hover.faded(_warm * 0.7), 3);
    const double x = box().x + side(), y = box().y + up();
    {
      const auto fixed = g.font(bold);
      if (!_button) draw_mark(g, t, _d.mark, {x, y}, size, w, h, _live());
      else {
        g.fill_rectangle({x - w * 0.3, y + 1, w * (letters_of(_d.mark) + 0.6), h - 2}, look().field, 3);
        g.draw_text(_d.mark, {x, y}, size, _live() || strong ? look().on_key : t.faint);
      }
    }
    const auto fixed = g.font(mono);
    const std::string all = said();
    double at = y;
    for (const auto& [from, to] : rows(box().width)) {
      const std::size_t plain = std::clamp(_d.name.size(), from, to);
      g.draw_text(all.substr(from, plain - from), {x + lead() - side() * 0.2, at}, size, ink);
      if (plain < to) g.draw_text(all.substr(plain, to - plain), {x + lead() - side() * 0.2 + font(mono)->width(all.substr(from, plain - from), size), at}, size, t.faint);
      at += h;
    }
  }

private:
  Deed _d;
  std::string _said;
  bool _button;
  std::function<bool()> _live;
  mutable Measured _m;
  double _warm = 0;
};
} // namespace

/// Something typed, or what came of it, row by row as it is. Its parts are underlined, thinly, or have a rim where there are
/// buttons; the one whose detail is shown stands out. One of them can have a caret.
class Sheet : public Component {
public:
  Sheet(const PageRow& r, bool buttons, std::function<void(const std::string&)> on_part) : _r(r), _rims(buttons && !r.parts.empty()) {
    width(fill());
    if (!r.parts.empty()) on_click([this, on_part = std::move(on_part)] { if (const std::string id = at(ui()->mouse()); !id.empty()) on_part(id); });
  }
  std::string words() const override { return _r.prompt + _r.words; }
  std::string pointed() const { return hovered() ? at(ui()->mouse()) : std::string{}; }

protected:
  const Measured& measured() const { return _m.look(font(mono), font(bold), theme().text_size), _m; }
  double lead() const { return _r.prompt.empty() ? _r.other.empty() ? 0 : measured().letter * 1.2 : measured().thin->width(_r.prompt, measured().size); }
  double tall() const { return std::round(measured().tall * (_rims ? 1.35 : 1.0)); }
  /// What came is often a list: one of its rows that is too long goes on under its own column.
  const std::vector<Hung>& rows(double wide) const {
    const double room = std::max(8.0, (wide - lead() - measured().letter) / _m.letter);
    if (_rows_for == room && _rows_size == _m.size) return _rows;
    _rows_for = room, _rows_size = _m.size, _rows.clear();
    if (_r.prompt.empty()) return _rows = hung(_r.words, std::size_t(room));
    for (const auto& [from, to] : broken(_r.words, std::size_t(room))) _rows.push_back({from, to, 0});
    return _rows;
  }
  double fit_width(double widest) override { return widest; }
  double fit_height(double wide) override { return tall() * double(std::max<std::size_t>(rows(wide).size(), std::size_t(_r.least))) + (_r.parts.empty() ? 0 : 3); }
  bool covers() const override { return !_r.parts.empty() || _r.example; }
  bool takes_focus() const override { return false; }
  Cursor cursor(Vector2) const override { return at(ui()->mouse()).empty() ? Cursor::Arrow : Cursor::Hand; }
  /// Where a part stands in each row that it is in.
  template <class F> void each_box(const PagePart& p, F what) const {
    const auto& all = rows(box().width);
    for (std::size_t i = 0; i < all.size(); ++i) {
      const std::size_t from = std::max(p.from, all[i].from), to = std::min(p.to, all[i].to);
      if (from >= to) continue;
      const double x = box().x + lead() + _m.letter * double(all[i].in) + _m.thin->width(std::string_view(_r.words).substr(all[i].from, from - all[i].from), _m.size);
      if (!what(Rectangle{x, box().y + double(i) * tall(), _m.thin->width(std::string_view(_r.words).substr(from, to - from), _m.size), tall()})) return;
    }
  }
  std::string at(Vector2 mouse) const {
    std::string out;
    for (const PagePart& p : _r.parts)
      each_box(p, [&](const Rectangle& b) { return !b.contains(mouse) || (out = p.id, false); });
    return out;
  }
  void draw(Graphics& g) override {
    const Theme& t = theme();
    const double size = measured().size, h = tall(), w = _m.letter, down = std::round((h - _m.tall) / 2), left = box().x + lead();
    const auto fixed = g.font(mono);
    if (!_r.prompt.empty()) g.draw_text(_r.prompt, {box().x, box().y + down}, size, colour_of(t, _r.sign_tone));
    for (const PagePart& p : _r.parts) {
      const bool on = p.id == _r.on;
      each_box(p, [&](const Rectangle& b) {
        Hands::draw_one(g, t, b, on, _rims);
        return true;
      });
    }
    const Color ink = colour_of(t, _r.tone);
    std::size_t line = 0;
    double y = box().y;
    const auto& all = rows(box().width);
    for (std::size_t i = 0; i < all.size(); ++i, y += h) {
      const auto [from, to, in] = all[i];
      const double x = left + w * double(in);
      if (i > 0 && all[i - 1].to != from) ++line; // it was not only broken to fit
      if (std::ranges::find(_r.other, line) != _r.other.end()) g.fill_rectangle({box().x, y + 1, 3, h - 2}, amber(t));
      g.draw_text(std::string_view(_r.words).substr(from, to - from), {x, y + down}, size, ink);
      if (_r.caret >= 0 && std::size_t(_r.caret) >= from && (std::size_t(_r.caret) < to || (std::size_t(_r.caret) == to && (i + 1 == all.size() || all[i + 1].from != to))))
        g.fill_rectangle({x + _m.thin->width(std::string_view(_r.words).substr(from, std::size_t(_r.caret) - from), size), y + down, std::max(2.0, std::round(w * 0.2)), _m.tall}, colour_of(t, _r.sign_tone));
    }
  }

private:
  PageRow _r;
  bool _rims;
  mutable Measured _m;
  mutable std::vector<Hung> _rows;
  mutable double _rows_for = -1, _rows_size = 0;
};

/// A row of a place that is made of several parts, and is clicked as one. As all that can be clicked in a place it takes no key by itself:
/// the place has them, or a program in its tab, which else lost Tab and Ctrl+Tab to the first of these.
class PlaceRow : public Layout {
  bool takes_focus() const override { return false; }
};

/// The line for the person's own words: it says what it is for while nothing is on it.
class OwnEditor : public LineEditor {
public:
  OwnEditor() : LineEditor(&_none) {}
  std::string hint;
  const std::string& text() const { return *_about; }
  void about(std::string* words) { turn_to(_about = words ? words : &_none); }
  std::string words() const override { return "[i] " + (_about->empty() ? hint : *_about); }

protected:
  bool takes_focus() const override { return false; } // `i` and a click bring one here, and no Tab
  void draw(Graphics& g) override {
    LineEditor::draw(g);
    if (!_about->empty()) return;
    const auto fixed = g.font(mono);
    const auto only = g.clipped(box());
    g.draw_text(hint, {box().x + (focused() ? font(mono)->advance(U'0', theme().text_size) * 0.6 : 0), box().y}, theme().text_size, theme().faint);
  }

private:
  std::string _none;
  std::string* _about = &_none;
};

void add_deeds(Layout& to, const std::vector<Deed>& deeds, bool buttons, std::function<bool()> live, std::function<void()> before) {
  for (const Deed& d : deeds) to.add<Marked>(d, buttons, true, live, before);
}

PlaceView::PlaceView() {
  size(fill(), fill());
  _head = &add<Layout>().horizontal().width(fill());
  _signs = &add<TitleSigns>();
  _signs->pin(Spot::TopRight);
  _middle = &add<Layout>().horizontal().size(fill(), fill()).shown_when([this] { return !_folded; });
  _body = &_middle->add<ScrollView>();
  _body->size(fill(), fill());
  _side = &_middle->add<ScrollView>();
  _side->size(fill(), fill()).shown_when([this] { return !_page.beside.empty(); });
  _above = &_body->add<Layout>().width(fill());
  _own = &_body->add<Layout>().width(fill()).background([] { return look().chosen; }).shown_when([this] { return !_page.own.to.empty(); });
  _own_box = &_own->add<PlaceRow>().horizontal().width(fill()).background([] { return look().field; }).border([this] { return writing() ? theme().accent : look().rim; }, 1).rounded(4).on_click([this] { write(); });
  _own_box->add<Text>("i").font(bold).color([this] { return focused() && !_elsewhere ? look().on_key : theme().faint; });
  _own_line = &_own_box->add<OwnEditor>();
  _own_line->not_mine = [this](const Stroke& s) { return not_mine && not_mine(s); };
  _own_line->on_enter = [this] {
    if (const auto enter = _page.own.enter; enter && _page.own.words && !_page.own.words->empty()) enter();
  };
  _own_line->on_change = [this] { _page.own.changed ? _page.own.changed() : void(); };
  // Its room is kept from the moment that one writes, so that nothing moves with a letter.
  _own->add<Text>([this] { return _page.own.does ? _page.own.does() : std::string(); }).font(mono).faint().width(fill()).shown_when([this] { return writing() || !_own_line->text().empty(); });
  _below = &_body->add<Layout>().width(fill());
  // What can be done with the place itself is there where the keys or the mouse are, and its room is always kept.
  // Where there is little room the rows have it.
  _foot = &add<Layout>().wrap().width(fill()).shown_when([this] { return !_folded && (box().height <= 0 || box().height > font(mono)->line_height(theme().text_size) * 11); });
  _foot->faded([this] { return lit() || hovered() ? 1.0 : 0.0; });
}

std::vector<std::pair<std::string, Rectangle>> PlaceView::spots() const {
  std::vector<std::pair<std::string, Rectangle>> out;
  // What is scrolled away lies behind the title, or behind what stands at the foot: a click there would be for that.
  const auto add = [&](const std::string& words, const Rectangle& b, const Rectangle* seen) {
    if (!seen || seen->height <= 0 || b.height <= 0 || (b.center().y >= seen->y && b.center().y <= seen->bottom())) out.emplace_back(words, b);
  };
  const auto walk = [&](auto& self, const Layout& l, const Rectangle* seen) -> void {
    for (std::size_t i = 0; i < l.count(); ++i)
      if (const auto* inner = dynamic_cast<const Layout*>(&l.child(i))) self(self, *inner, inner == _body || inner == _side ? &inner->box() : seen);
      else if (const std::string words = l.child(i).words(); !words.empty()) {
        add(words, l.child(i).box(), seen);
        if (const auto* row = dynamic_cast<const RowLine*>(&l.child(i)); row && row->taken_at().width > 0) add("[" + words + "]", row->taken_at(), seen);
      }
  };
  walk(walk, *this, nullptr);
  return out;
}

std::vector<std::string> PlaceView::colours_at(Vector2 at) const {
  if (at.y < title_bottom()) return {"title", "text", "faint", "ask"};
  if (_own->shown() && _own_box->box().contains(at)) return {"field", "rim", "faint", "text"};
  bool button = false;
  const auto walk = [&](auto& self, const Layout& l) -> void {
    for (std::size_t i = 0; i < l.count(); ++i)
      if (const auto* inner = dynamic_cast<const Layout*>(&l.child(i))) self(self, *inner);
      else if (_buttons && dynamic_cast<const Marked*>(&l.child(i)) && l.child(i).box().contains(at)) button = true;
  };
  walk(walk, *this);
  if (button) return {"raised", "rim", "field", "text", "on-key", "faint"};
  const bool chosen = _chosen_row && (_chosen_row->box().contains(at) || (_own->shown() && _own->box().contains(at)));
  return {chosen ? "chosen" : "panel", "text", "faint", "theirs", "accent", "ask", "good", "key", "on-key"};
}

std::vector<std::pair<Thing, Vector2>> PlaceView::things() const {
  std::vector<std::pair<Thing, Vector2>> out;
  const auto walk = [&](auto& self, const Layout& l) -> void {
    for (std::size_t i = 0; i < l.count(); ++i)
      if (const auto* inner = dynamic_cast<const Layout*>(&l.child(i))) self(self, *inner);
      else if (const auto* words = dynamic_cast<const Words*>(&l.child(i))) {
        const Thing* last = nullptr;
        words->each_thing([&](const Thing& t, const Rectangle& b) { return (&t != last ? void(out.emplace_back(t, Vector2{b.x + b.width / 2, b.y + b.height / 2})) : void()), last = &t, true; });
      } else if (const auto* letter = dynamic_cast<const Letter*>(&l.child(i))) {
        const Thing* last = nullptr;
        letter->each_thing([&](const Thing& t, const Rectangle& b) { return (&t != last ? void(out.emplace_back(t, Vector2{b.x + b.width / 2, b.y + b.height / 2})) : void()), last = &t, true; });
      }
  };
  walk(walk, *this);
  return out;
}

std::vector<Takeable> PlaceView::takeable() const {
  std::vector<Takeable> things, rows;
  const Rectangle seen = _body->box();
  const auto in_sight = [&](const Rectangle& b) { return b.height > 0 && b.center().y > seen.y && b.center().y < seen.bottom(); };
  const auto named = [&](const auto& words, const std::string& whose) {
    const Thing* last = nullptr;
    words.each_thing([&](const Thing& t, const Rectangle& b) {
      if (&t != last && in_sight(b)) things.push_back({t, whose, {}, b});
      return last = &t, true;
    });
  };
  const auto walk = [&](auto& self, const Layout& l) -> void {
    for (std::size_t i = 0; i < l.count(); ++i) {
      if (const auto* inner = dynamic_cast<const Layout*>(&l.child(i))) self(self, *inner);
      else if (const auto* letter = dynamic_cast<const Letter*>(&l.child(i))) named(*letter, letter->whose());
      else if (const auto* words = dynamic_cast<const Words*>(&l.child(i))) {
        named(*words, words->whose);
        if (const auto* row = dynamic_cast<const RowLine*>(words); row && !row->row().empty() && in_sight({row->box().x, row->box().y, row->box().width, 2})) rows.push_back({{}, {}, row->row(), row->box()});
      }
    }
  };
  walk(walk, *this);
  things.insert(things.end(), rows.begin(), rows.end());
  return things;
}

namespace {
Letter* letter_in(Layout& l) {
  for (std::size_t i = 0; i < l.count(); ++i) {
    if (auto* letter = dynamic_cast<Letter*>(&l.child(i))) return letter;
    if (auto* inner = dynamic_cast<Layout*>(&l.child(i)))
      if (Letter* const letter = letter_in(*inner)) return letter;
  }
  return nullptr;
}
} // namespace

void PlaceView::open_menu(std::vector<MenuRow> rows, Vector2 at) {
  if (ui()) Hands::open(*ui(), std::move(rows), at);
}
bool PlaceView::menu_open() const { return ui() && ui()->open_menu_now(); }
bool PlaceView::nobody_has_keys() const { return ui() && !ui()->focused(); }
Vector2 PlaceView::under_chosen() const {
  if (!_chosen_row || _chosen_row->box().height <= 0) return {box().x + theme().text_size, title_bottom()};
  const Rectangle row = _chosen_row->box();
  return {row.x + theme().text_size * 2, std::clamp(row.y + theme().text_size * 1.6, box().y, box().bottom())};
}

bool PlaceView::at_box(const std::string& id) const {
  bool is = false;
  const auto walk = [&](auto& self, const Layout& l) -> void {
    for (std::size_t i = 0; i < l.count(); ++i)
      if (const auto* inner = dynamic_cast<const Layout*>(&l.child(i))) self(self, *inner);
      else if (const auto* row = dynamic_cast<const RowLine*>(&l.child(i))) is |= row->row() == id && ui() && row->taken_at().contains(ui()->mouse());
  };
  walk(walk, *this);
  return is;
}

std::optional<int> PlaceView::many_things() const {
  const Letter* l = letter_in(const_cast<PlaceView&>(*this));
  return l ? l->many() : 0;
}
bool PlaceView::step_on(int by) {
  Letter* l = letter_in(*this);
  const auto at = l ? l->step(by) : std::nullopt;
  if (at) _body->reveal({at->x, at->y, at->width, std::min(at->height, _body->box().height)});
  return at.has_value();
}
bool PlaceView::take_thing() {
  Letter* l = letter_in(*this);
  return l && l->take();
}
bool PlaceView::leave_thing() { return std::exchange(_on, std::nullopt).has_value(); }

bool PlaceView::leaf(const Stroke& s) {
  if (s.ctrl || s.alt || s.shift) return false;
  const Vector2 at = _body->scrolled();
  if (s.key == Key::PageUp || s.key == Key::PageDown) return _body->scroll_to(at + Vector2{0, (s.key == Key::PageUp ? -0.85 : 0.85) * _body->box().height}), true;
  if (s.key == Key::Home) return _body->scroll_to({}), true;
  if (s.key == Key::End) return _body->scroll_to(at + Vector2{0, 1e7}), true;
  return false;
}

std::string PlaceView::words() const {
  std::string out = _page.title + (_page.count.empty() ? "" : " (" + _page.count + ")") + "\n";
  const auto say = [&](const PageRow& r) {
    if (r.shape != PageRow::Shape::Usual && r.deeds.empty()) {
      out += "  " + r.prompt + (r.caret < 0 ? r.words : r.words.substr(0, std::size_t(r.caret)) + "|" + r.words.substr(std::size_t(r.caret))) + (r.right.empty() ? "" : "  | " + r.right) + "\n";
      return;
    }
    out += (r.id.empty() || r.id != _chosen ? "  " : "> ") + (r.mark.empty() ? "" : r.mark + " ") + (r.sign.empty() ? "" : r.sign + " ") + r.name + (r.column ? std::string(std::size_t(std::max(0, r.column - int(r.name.size()) - 2)), ' ') : "") + (r.name.empty() || r.words.empty() ? "" : "  ") + r.words + (r.right.empty() ? "" : "  | " + r.right) + "\n" + (r.more.empty() ? "" : "    " + r.more + "\n");
    for (const PageRow& t : r.talk) {
      if (!t.words.empty() || !t.name.empty()) out += "    | " + (t.sign.empty() ? "" : t.sign + " ") + t.name + (t.name.empty() || t.words.empty() ? "" : "  ") + t.words + (t.right.empty() ? "" : "  | " + t.right) + "\n" + (t.more.empty() ? "" : "      " + t.more + "\n");
      for (const Deed& d : t.deeds) out += "    [" + d.mark + "] " + d.name + (d.faint.empty() ? "" : "  " + d.faint) + "\n";
    }
    for (const Deed& d : r.deeds) out += "    [" + d.mark + "] " + d.name + (d.faint.empty() ? "" : "  " + d.faint) + "\n";
    if (!r.id.empty() && r.id == _chosen && !_page.own.to.empty()) out += "    [i] " + (_page.own.words && !_page.own.words->empty() ? *_page.own.words : _page.own.hint) + "\n";
  };
  for (const PageRow& r : _page.rows) say(r);
  if (_page.rows.empty()) out += "  " + _page.calm + "\n";
  if (!_page.beside.empty()) out += "beside:\n";
  for (const PageRow& r : _page.beside) say(r);
  for (const Deed& d : _page.deeds) out += "[" + d.mark + "] " + d.name + "  ";
  return out;
}

/// One of its rows, with what belongs to it. What was said about it stands under it, set in.
void PlaceView::add_row(Layout& to, const PageRow& r, bool buttons, double w, double gap) {
  const std::function<void()> clicked = [this] { focus(), on_clicked_in ? on_clicked_in() : void(); };
  const std::function<bool()> live = [this] { return focused() && !_elsewhere; };
  if (r.shape != PageRow::Shape::Usual) return add_shaped(to, r, buttons, w, gap);
  if (r.dressed && r.rows == 0 && r.name.empty()) return void(to.add<Letter>(r.words, r.whose, hands, r.theirs, _on).padding({w * 0.5, gap * 0.4}));
  const bool is = !r.id.empty() && r.id == _chosen;
  const auto dress = [&](Component& c) {
    c.padding({w * 0.5, buttons ? gap * 0.8 : gap * 0.2});
    if (is) _chosen_row = &c, c.background([] { return look().chosen; }).rounded(_page.own.to.empty() ? 4 : 0); // what one writes stands under it, and is of one piece with it
    if (!r.id.empty()) c.on_click([this, id = r.id] { if (on_choose) on_choose(id); }), c.on_context([this, id = r.id](Vector2 at) { if (on_menu) on_menu(id, at); });
  };
  // A click on what is named in somebody else's words is for that, and beside it for the row as always.
  const auto named = [&](RowLine& line) {
    if (r.goes_on && !r.id.empty()) {
      _going[r.id] = [me = &line](const PageRow& now) { me->say_now(now.words, now.right, now.as_wide); };
      return void(line.on_click([this, me = &line, id = r.id] { if (!me->was_dragged() && on_choose) on_choose(id); }));
    }
    // Of a row with more under it the first line is hit, and not the row: a click on it is one on the row.
    if (!r.theirs || !hands) return r.id.empty() ? void() : void(line.on_click([this, id = r.id] { if (on_choose) on_choose(id); }));
    line.hands = hands, line.whose = r.whose.empty() ? r.name : r.whose;
    line.on_click([this, me = &line, id = r.id] {
      if (const Thing* one = me->thing_at(ui()->mouse())) return hands->click(*one, me->things(), me->whose);
      if (!id.empty() && on_choose) on_choose(id);
    });
    line.on_context([this, me = &line, id = r.id](Vector2 at) {
      if (const Thing* one = me->thing_at(at)) Hands::open(*ui(), hands->menu(*one, me->things(), me->whose), at);
      else if (!id.empty() && on_menu) on_menu(id, at);
    });
  };
  if (r.deeds.empty() && r.more.empty() && r.talk.empty()) {
    auto& line = to.add<RowLine>(r, live);
    return dress(line), named(line);
  }
  auto& row = to.add<PlaceRow>().width(fill()).spacing(gap * 0.6);
  dress(row);
  named(row.add<RowLine>(r, live));
  if (!r.more.empty()) {
    auto& more = row.add<Layout>().width(fill()).padding({w * 2, 0, 0, 0}).add<Words>(r.more);
    more.tone = r.more.starts_with("NOT SENT") ? PageRow::Tone::Bad : PageRow::Tone::Faint;
  }
  if (!r.talk.empty()) {
    auto& talk = row.add<Layout>().width(fill()).spacing(gap).padding({w * 1.5, gap * 0.4, 0, gap * 0.4});
    for (const PageRow& t : r.talk) {
      if (!t.words.empty() || !t.name.empty()) add_row(talk, t, buttons, w, gap);
      else for (const Deed& d : t.deeds) talk.add<Marked>(d, buttons, true, live, clicked);
    }
  }
  if (r.deeds.empty()) return;
  auto& deeds = row.add<Layout>().width(fill()).spacing(buttons ? gap : gap * 0.3).padding({w * 2, gap * 0.4, 0, gap * 0.4});
  for (const Deed& d : r.deeds) deeds.add<Marked>(d, buttons, false, live, clicked);
}

bool PlaceView::show(Page page, const std::string& chosen, const std::string& at, bool buttons) {
  const Wearing its(wears ? wears() : nullptr, theme()); // some colours are taken as a row is built
  return show_worn(std::move(page), chosen, at, buttons);
}
bool PlaceView::show_worn(Page page, const std::string& chosen, const std::string& at, bool buttons) {
  const bool other = chosen != _chosen;
  Page was = std::exchange(_page, std::move(page));
  const std::string before = std::exchange(_chosen, chosen);
  _own_line->about(_page.own.words), _own_line->hint = _page.own.hint;
  if (_page.own.to.empty() && writing()) focus();
  // What is done by a click is done as it is now, though nothing looks different.
  std::string more;
  std::vector<std::pair<std::string, std::string>> going; // these change where they stand
  for (PageRow& r : _page.rows)
    if (r.goes_on) going.emplace_back(std::exchange(r.words, ""), std::exchange(r.right, ""));
  for (const auto* half : {&_page.rows, &_page.beside})
    for (const PageRow& r : *half)
      if (r.shape != PageRow::Shape::Usual) {
        more += "\x02" + r.on + "\x02" + std::to_string(int(r.tone)) + std::to_string(int(r.sign_tone));
        for (const std::size_t n : r.other) more += "," + std::to_string(n);
        for (const PagePart& p : r.parts) more += ";" + p.id + std::to_string(p.from);
      }
  // Its two halves stand one above the other where there is little room; how much there is, is not known before it was laid out once.
  const bool under = !_page.beside.empty() && box().width > 0 && letters_wide() < 110;
  const std::string own = _page.own.words ? std::exchange(*_page.own.words, "") : ""; // what is typed there builds nothing anew
  const std::string sign = words() + more + "\x01" + at + (buttons ? "b" : "k") + std::format("{}", theme().text_size) + std::to_string(look().n) + (_page.loud ? "!" : "") + (under ? "u" : "");
  if (_page.own.words) *_page.own.words = own;
  std::size_t nth = 0;
  for (PageRow& r : _page.rows)
    if (r.goes_on) std::tie(r.words, r.right) = std::move(going[nth++]);
  (void)was, (void)before;
  if (sign == _sign && _buttons == buttons) {
    for (const PageRow& r : _page.rows)
      if (const auto line = r.goes_on ? _going.find(r.id) : _going.end(); line != _going.end()) line->second(r);
    return false;
  }
  _going.clear();
  _sign = sign, _at = at, _buttons = buttons, _reveal = _reveal || other, _laid = {};
  const double w = font(mono)->advance(U'0', theme().text_size), gap = std::round(theme().text_size * 0.3);
  padding({w * 1.2, gap * 1.4}).spacing(gap);
  _middle->margin({0, gap * 0.8, 0, 0});

  _head->clear();
  _head->spacing(w);
  if (!at.empty()) _head->add<Text>(at).font(mono).faint();
  _head->add<Text>(_page.title).font(bold);
  if (!_page.count.empty()) {
    auto& n = _head->add<Text>(_page.count).font(mono);
    if (_page.loud) n.color([this] { return amber(theme()); });
    else n.faint();
  }

  const auto letters = [](const std::string& s) { return double(std::ranges::count_if(s, [](char c) { return (std::uint8_t(c) & 0xC0) != 0x80; })); };
  _title_words = w * (letters(at) + letters(_page.title) + letters(_page.count) + 5);

  const Vector2 where = _body->scrolled(), beside = _side->scrolled();
  if (under) _middle->vertical();
  else _middle->horizontal();
  _middle->spacing(under ? gap * 2 : w * 2.4);
  if (under) _body->size(fill(), fill(_page.share)), _side->size(fill(), fill(100 - _page.share));
  else _body->size(fill(_page.beside.empty() ? 1 : _page.share), fill()), _side->size(fill(100 - _page.share), fill());
  _body->max_width(_page.widest && _page.beside.empty() ? w * _page.widest : 1e9);
  const double between = buttons ? gap * 1.6 : gap * 0.7;
  // The line for one's own words stands between the two, and is never taken out: what is being typed in it would be lost.
  _above->clear(), _below->clear(), _side->clear(), _sheets.clear();
  _above->spacing(between), _below->spacing(between).padding({0, between, 0, 0}), _side->spacing(between);
  _own->spacing(gap * 0.6).padding({w * 2.5, gap * 0.4, w * 0.5, gap * 1.2});
  _own_box->spacing(w).padding({w * 0.8, std::round(theme().text_size * 0.3)});
  _chosen_row = _chosen_last = nullptr;
  if (_page.rows.empty() && !_page.calm.empty()) _above->add<Words>(_page.calm).tone = PageRow::Tone::Faint;
  Layout* to = _above;
  for (const PageRow& r : _page.rows) {
    add_row(*to, r, buttons, w, gap);
    if (r.with_it && _chosen_row) _chosen_last = &to->child(to->count() - 1);
    if (!r.id.empty() && r.id == _chosen && !_page.own.to.empty()) to = _below;
  }
  for (const PageRow& r : _page.beside) add_row(*_side, r, buttons, w, gap);
  if (_page.down) _body->scroll_to_end();
  else _body->scroll_to(where);
  if (_page.to_end) _side->scroll_to_end();
  else _side->scroll_to(beside);

  const std::function<void()> clicked = [this] { focus(), on_clicked_in ? on_clicked_in() : void(); };
  _foot->clear();
  _foot->spacing(buttons ? w : w * 2).line_spacing(gap);
  add_deeds(*_foot, _page.deeds, buttons, [this] { return focused() && !_elsewhere; }, clicked);
  return true;
}

double PlaceView::letter_wide() const { return font(mono)->advance(U'0', theme().text_size); }
double PlaceView::letters_wide() { return box().width / font(mono)->advance(U'0', theme().text_size); }
Vector2 PlaceView::mouse_at() const { return ui() ? ui()->mouse() : Vector2{}; }

std::string PlaceView::pointed() const {
  for (const Sheet* s : _sheets)
    if (std::string id = s->pointed(); !id.empty()) return id;
  return {};
}

bool PlaceView::writing() const { return _own_line->focused(); }
void PlaceView::write(std::vector<Stroke> next) {
  if (!_page.own.to.empty()) _own_line->focus(), _own_line->take(std::move(next)), _reveal = true;
}
void PlaceView::put(std::string words) { _own_line->set(std::move(words)); }
void PlaceView::sleeps(bool now) { _own_line->asleep = now; }
bool PlaceView::elsewhere(bool now) { return _own_line->elsewhere = now, std::exchange(_elsewhere, now) != now; }
const Rectangle& PlaceView::caret() const { return _own_line->drawn_caret(); }
std::vector<Stroke> PlaceView::heard() {
  std::vector<Stroke> own = _own_line->heard(), mine = std::exchange(_heard, {});
  if (writing()) return own;
  // What came in one step with the Enter that ended it: a key of the whole window does its work all the same, and a letter is
  // nobody's, as here it would be a mark.
  std::erase_if(own, [&](const Stroke& s) { return !not_mine || !not_mine(s); });
  own.insert(own.end(), mine.begin(), mine.end());
  return own;
}

/// A row whose words have a shape of their own: a title, a sentence, what was typed. What can be done with it stands under it.
void PlaceView::add_shaped(Layout& to, const PageRow& r, bool buttons, double w, double gap) {
  using Shape = PageRow::Shape;
  const auto shaped = [&](Layout& to, const PageRow& r) {
    const double size = theme().text_size;
    const auto tone = [this, t = r.tone] { return colour_of(theme(), t); };
    if (r.shape == Shape::Sheet) {
      auto& sheet = to.add<Sheet>(r, buttons, [this](const std::string& id) { focus(), on_part ? on_part(id) : void(); });
      if (r.apart) sheet.margin({0, gap * 2, 0, 0});
      if (r.example && hands)
        sheet.on_context([this, line = r.words](Vector2 at) {
          for (const Thing& one : hands->find(line, true)) Hands::open(*ui(), hands->menu(one, {one}, "help"), at);
        });
      return void(_sheets.push_back(&sheet));
    }
    if (r.shape == Shape::Kept) {
      if (_kept != r.words) _kept = r.words, _kept_for = 0;
      auto& card = to.add<Layout>().width(fill()).max_width(size * 46).padding({size * 1.6, size * 1.5}).margin({0, gap * 3, 0, gap * 3}).rounded(8).background([] { return look().kept; });
      card.add<Text>(r.words).font("machine:sans bold").text_size(std::round(size * 1.9)).width(fill()).color([this] { return theme().text.mixed(theme().ground, 1 - std::clamp(_kept_for / 0.9, 0.0, 1.0)); });
      return;
    }
    if (r.shape == Shape::Heading) return void(to.add<Text>(r.words).font(bold).color(tone).margin({0, gap * 1.6, 0, gap * 0.4}).width(fill()));
    Layout* in = &to;
    if (r.least > 0 || r.apart) { // the room is kept under the words, and not half of it over them
      in = &to.add<Layout>().width(fill()).min_height(double(r.least) * font("machine:sans")->line_height(std::round(size * 1.06)));
      if (r.apart) in->margin({0, gap * 2, 0, 0});
    }
    auto& words = in->add<Text>(r.words).font(r.shape == Shape::Title ? "machine:sans bold" : "machine:sans").color(tone).width(fill());
    if (r.shape == Shape::Title) words.text_size(std::round(size * 1.6)).max_width(size * 44).margin({0, gap, 0, gap});
    else words.text_size(std::round(size * 1.06)).max_width(size * 40);
  };
  if (r.deeds.empty()) return shaped(to, r);
  auto& few = to.add<Layout>().width(fill()).spacing(gap);
  if (!r.words.empty() || r.shape == Shape::Sheet) shaped(few, r);
  const std::function<void()> clicked = [this] { focus(), on_clicked_in ? on_clicked_in() : void(); };
  add_deeds(few.add<Layout>().wrap().width(fill()).spacing(buttons ? w : w * 2).line_spacing(gap).padding({0, gap * 0.4, 0, gap * 0.6}), r.deeds, buttons, [this] { return focused() && !_elsewhere; }, clicked);
}

bool PlaceView::on_keys(const Input& input) {
  const std::vector<Stroke> now = strokes_of(input);
  _heard = now;
  return std::ranges::none_of(now, [&](const Stroke& s) { return not_mine && not_mine(s); });
}

void PlaceView::deaf(bool now) { _own_line->deaf = now; }

bool PlaceView::pressed() const { return ui() && ui()->held(); }

bool PlaceView::lively(const Rectangle& now) {
  const auto at = std::chrono::steady_clock::now();
  const bool here = lit();
  if (now != _laid || hovered() || here != _was_focused || _body->scrolled() != _scrolled || _side->scrolled() != _side_scrolled || !_heard.empty() || writing()) _until = at + std::chrono::milliseconds(700); // a scroll takes a moment to come to rest
  _laid = now, _was_focused = here, _scrolled = _body->scrolled(), _side_scrolled = _side->scrolled();
  return at < _until;
}

double PlaceView::title_bottom() const { return _head->box().bottom() + std::round(theme().text_size * 0.12); }

void PlaceView::update(double dt) {
  // In its first row, though a name that is too long for a narrow place goes on in another.
  _signs->stand({box().x, box().y, box().width, std::max(1.0, std::min(title_bottom() - box().y, title_tall(theme().text_size, font(mono)->line_height(theme().text_size))))}, _title_words, _buttons, grasped);
  if (!_kept.empty() && _kept_for < 1) _kept_for += dt, _until = std::max(_until, std::chrono::steady_clock::now() + std::chrono::milliseconds(200));
  if (!_reveal || !_chosen_row || _chosen_row->box().height <= 0 || (_chosen_last && _chosen_last->box().height <= 0)) return; // once all of it is laid out
  _reveal = false;
  Rectangle all = _chosen_row->box();
  const double room = _body->box().height;
  if (_chosen_last) all.height = std::min(std::max(all.bottom(), _chosen_last->box().bottom()) - all.y, room);
  // All of it with the line under it; where that is too much, its end, as what is asked now stands there.
  if (!_page.own.to.empty()) all.height = std::max(all.height, _own->box().bottom() - all.y);
  if (all.height > room) all.y = all.bottom() - room, all.height = room;
  _body->reveal(all);
}

void Dressed::draw(Graphics& g) {
  const Look* const own = wears ? wears() : nullptr;
  _worn.emplace(own, theme());
  if (own && grounded) g.fill_rectangle(box().grown(4), own->zen.ground, 4);
}
void Dressed::draw_over(Graphics&) { _worn.reset(); }

void Dressed::refresh() {
  const Wearing its(wears ? wears() : nullptr, theme());
  Layout::refresh();
}
void PlaceView::refresh() {
  const Wearing its(wears ? wears() : nullptr, theme());
  Layout::refresh();
}

void PlaceView::draw_over(Graphics&) { _worn.reset(); }
void PlaceView::draw(Graphics& g) {
  _worn.emplace(wears ? wears() : nullptr, theme());
  // Its title has a ground of its own, and that of what is chosen where the keys are, with a line under it.
  const Theme& t = theme();
  draw_title(g, t, box(), title_bottom() - box().y, lit(), _page.live, _folded);
  if (_folded) return;
  // Beside the chosen row, and all that belongs to it, a bar: so it is found where a theme has it on hardly another ground.
  if (_chosen_row && _chosen_row->box().height > 0) {
    const auto only = g.clipped(_body->box().grown(4));
    Rectangle row = _chosen_row->box();
    if (_own->shown()) row.height = std::max(row.height, _own->box().bottom() - row.y);
    g.fill_rectangle({row.x - 3, row.y, 3, row.height}, lit() ? t.accent : look().rim, 1.5);
  }
  if (_page.beside.empty()) return;
  const Rectangle &a = _body->box(), &b = _side->box(); // between the two halves
  if (b.x > a.x) g.fill_rectangle({std::round((a.right() + b.x) / 2), a.y, 1, a.height}, theme().line);
  else g.fill_rectangle({a.x, std::round((a.bottom() + b.y) / 2), a.width, 1}, theme().line);
}

void Places::place(const Rectangle& b) {
  // Its own box alone: a layout would put all that is in it one under the other first, for nothing.
  auto in_it = std::exchange(_children, {});
  Layout::place(b);
  _children = std::move(in_it);
  if (!boxes) return;
  for (const auto& [child, where] : boxes(b))
    if (auto* view = dynamic_cast<PlaceView*>(child); !view || view->lively(where)) place_child(*child, where);
}

void Places::draw(Graphics& g) {
  // Each on a ground of its own; a line between them only where that cannot be told from the window's (Grasp draws one under the
  // mouse in any case, and there the pointer is another).
  for (const Surface& s : surfaces) g.fill_rectangle(s.box, s.own.value_or(theme().panel), s.box.x > 0 ? theme().rounded : 0);
  if (!look().parted)
    for (const Rectangle& line : lines) g.fill_rectangle(line, theme().line);
}

} // namespace terminal
