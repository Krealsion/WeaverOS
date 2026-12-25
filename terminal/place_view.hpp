#pragma once

// A window's places as they are drawn. What stands in one is a page: a title, rows, and what can be done, each with its mark.
// The same page is drawn in two ways, as rows with marks or with buttons that have the same marks on them, so that what can
// be done in the one can be done in the other, by the same key.
//
// Boxes, scrolling, colours and the mouse are Zengine's. A button with a key's mark on it is none of its parts yet: Marked.

#include "arrangement.hpp"
#include "keys.hpp"

#include <zengine/ui/components.hpp>
#include <zengine/ui/layout.hpp>

#include <chrono>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace terminal {

/// Something that can be done, by a key or by a click.
struct Deed {
  std::string mark; ///< "a", or "Alt+Shift+W"
  std::string name;
  std::function<void()> act;
  bool first = false; ///< the one that somebody most likely wants
  std::string faint = {};  ///< said behind it
};
/// A part of a row's words that has something to say of itself: pointed at with the mouse, or stood on with the keys.
struct PagePart {
  std::size_t from = 0, to = 0;
  std::string id;
};
struct PageRow {
  /// Usual: a row of a list. Title and Heading: over what follows. Sentence: to be read, in the letters of the system's own
  /// windows, and never wider than one reads with ease. Sheet: what is typed or came out, its letters all as wide.
  /// Kept: a sentence worth keeping, large and by itself, that comes up slowly when it is there for the first time.
  enum class Shape { Usual, Title, Heading, Sentence, Sheet, Kept };
  enum class Tone { Plain, Strong, Faint, Good, Ask, Bad };
  std::string id;   ///< by which it is chosen; empty: it is only there to be read
  std::string mark; ///< the key that chooses it
  std::string sign; ///< before it: a dot, a question mark
  std::string words;
  Tone tone = Tone::Plain;
  std::string right; ///< at the end of the row, faintly
  bool theirs = false; ///< somebody else's words, with a bar beside them that no words can draw
  int rows = 0;     ///< at most so many of the window's, and a sign that there is more; 0: as many as it takes
  std::vector<Deed> deeds = {};
  Tone sign_tone = Tone::Faint;
  std::string more = {}; ///< under its words, and what belongs to them
  bool more_good = false; ///< it says that something went well
  bool unmarked = false; ///< others beside it have a mark, and it stands in one column with them
  std::string name = {}; ///< before its words, and plainer to see than they are
  int column = 0;       ///< the name has so many letters for itself, and the words go on under themselves
  Shape shape = Shape::Usual;
  std::vector<PagePart> parts = {}; ///< a sheet's
  std::string on = {};              ///< the one whose detail is shown
  std::string prompt = {};          ///< before a sheet's words, in the sign's tone
  std::ptrdiff_t caret = -1;        ///< somebody writes in it, here
  std::vector<std::size_t> other = {}; ///< rows of it that are not as they could be expected
  bool with_it = false;             ///< it belongs to the row that is chosen: both are to be seen
  bool apart = false;               ///< some room is left over it
  int least = 0;                    ///< room for so many rows is kept, so that what is under it stays where it is
};
struct Page {
  std::string title, count; ///< "Decisions", "3 open"
  bool loud = false;        ///< the count is something that waits for the person
  std::vector<PageRow> rows;
  std::vector<Deed> deeds;  ///< of the whole place
  std::string calm;         ///< said where there are no rows
  std::vector<PageRow> beside = {}; ///< the other half, where a page has two: to the right, or under it where there is no room
  double share = 50;        ///< the first half's, in hundredths
  bool to_end = false;      ///< the other half shows its end
  bool down = false;        ///< something came at the end of the first half, and is to be seen
  int widest = 0;           ///< no wider than so many letters, though there is more room: a row's end is to be near its beginning
};

/// Things to do, one after the other, as buttons or as words with their marks. `live`: whether their keys count now; `before`:
/// what a click does first.
void add_deeds(zen::Layout& to, const std::vector<Deed>& deeds, bool buttons, std::function<bool()> live, std::function<void()> before);

/// One place's.
class PlaceView : public zen::Layout {
public:
  PlaceView();
  /// `at`: the number by which one gets there. Built anew only when something is other than it was.
  void show(Page page, const std::string& chosen, const std::string& at, bool buttons);
  const Page& page() const { return _page; }
  std::function<void(const std::string& id)> on_choose;
  std::function<void()> on_clicked_in; ///< something in it was done by a click
  std::vector<Stroke> heard() { return std::exchange(_heard, {}); }
  std::function<bool(const Stroke&)> not_mine;
  std::string words() const override; ///< all of it, for a check
  zen::ScrollView& body() { return *_body; }
  /// Whether its parts may stand elsewhere than they did a step ago. What nobody touches is laid out once, and not in each step.
  bool lively(const zen::Rectangle& box);
  /// The mouse has hold of something in the window. What was pressed has to be there still when it is let go.
  bool pressed() const;
  /// The part of a sheet that the mouse points at, or nothing.
  std::string pointed() const;
  /// So many letters stand beside each other in it.
  double letters_wide();
  std::function<void(const std::string& id)> on_part;
  /// Its rows and what can be done, with where each stands, for a check.
  std::vector<std::pair<std::string, zen::Rectangle>> spots() const;

protected:
  bool on_keys(const zen::Input& input) override;
  bool covers() const override { return true; }
  bool takes_focus() const override { return false; } // Tab goes from part to part of nothing here: it is the line's, or a program's
  bool focus_on_click() const override { return true; }
  void draw(zen::Graphics& g) override;
  void update(double dt) override;

private:
  Page _page;
  std::string _chosen, _at, _sign;
  bool _buttons = false;
  zen::Layout* _head = nullptr;
  zen::Layout* _foot = nullptr;
  void fill_with(zen::ScrollView& to, const std::vector<PageRow>& rows);
  zen::Layout* _middle = nullptr;
  zen::ScrollView* _body = nullptr;
  zen::ScrollView* _side = nullptr;
  std::vector<class Sheet*> _sheets;
  zen::Vector2 _side_scrolled;
  std::string _kept; ///< the sentence that is there now
  double _kept_for = 0;
  zen::Component* _chosen_row = nullptr;
  zen::Component* _chosen_last = nullptr; ///< of what belongs to it
  bool _reveal = false;
  std::chrono::steady_clock::time_point _until{};
  zen::Rectangle _laid;
  zen::Vector2 _scrolled;
  bool _was_focused = false;
  std::vector<Stroke> _heard;
};

/// All of them, where the arrangement has them.
class Places : public zen::Layout {
public:
  Places() { size(zen::fill(), zen::fill()); }
  /// What stands in which box, asked each time the window is laid out.
  std::function<std::vector<std::pair<zen::Component*, zen::Rectangle>>(const zen::Rectangle& room)> boxes;
  std::vector<zen::Rectangle> lines; ///< between them, and the focused one's edge last
  zen::Rectangle edge;

protected:
  void place(const zen::Rectangle& box) override;
  void draw(zen::Graphics& g) override;
};

} // namespace terminal
