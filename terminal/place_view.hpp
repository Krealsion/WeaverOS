#pragma once

// A window's places as they are drawn. What stands in one is a page: a title, rows, and what can be done, each with its mark.
// The same page is drawn in two ways, as rows with marks or with buttons that have the same marks on them, so that what can
// be done in the one can be done in the other, by the same key.
//
// Boxes, scrolling, colours and the mouse are Zengine's. A button with a key's mark on it is none of its parts yet: Marked.

#include "arrangement.hpp"
#include "keys.hpp"
#include "pointing.hpp"
#include "look.hpp"
#include "title.hpp"

#include <zengine/ui/components.hpp>
#include <zengine/ui/interface.hpp>
#include <zengine/ui/layout.hpp>

#include <chrono>
#include <functional>
#include <map>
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
  enum class Tone { Plain, Strong, Faint, Good, Ask, Bad, Mine };
  std::string id;   ///< by which it is chosen; empty: it is only there to be read
  std::string mark; ///< the key that chooses it
  std::string sign; ///< before it: a dot, a question mark
  std::string words;
  Tone tone = Tone::Plain;
  std::string right; ///< at the end of the row, faintly
  bool example = false; ///< a line of help's that could stand on one's own prompt: the right button offers that
  bool theirs = false; ///< somebody else's words, with a bar beside them that no words can draw
  int rows = 0;     ///< at most so many of the window's, and a sign that there is more; 0: as many as it takes
  std::vector<Deed> deeds = {};
  Tone sign_tone = Tone::Faint;
  std::string more = {}; ///< under its words, and what belongs to them
  bool unmarked = false; ///< others beside it have a mark, and it stands in one column with them
  std::string name = {}; ///< before its words, and plainer to see than they are
  std::string whose = {}; ///< their writer, where no name stands before them
  bool dressed = false;   ///< a letter, as it was meant (letter_look.hpp). Whole, or, where only so many `rows` are seen: bold words and `these`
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
  std::vector<PageRow> talk = {}; ///< what was said about it, each a row of its own under it, before its deeds
  bool takes = false;   ///< its words are a value that the person can take hold of: they stand in a box
  std::string as_wide = {}; ///< and that is at least as wide as with these in it, so that it gets no narrower under a hand
  /// It was moved so many letters to the right while the mouse has hold of it, and whether it is let go: gives what it says now.
  std::function<std::string(double letters, bool over)> drag = {};
  bool goes_on = false; ///< its words are others again and again: they change where they stand, and nothing is built anew for it
  bool spare = false; ///< what stands at its end gives way to the words where the place is narrow
};
/// A line for the person's own words, under the chosen row. It is the same one through all that comes in meanwhile.
struct OwnLine {
  std::string to;               ///< what it is about; empty: there is none
  std::string* words = nullptr; ///< what stands on it, which outlasts the place
  std::string hint;             ///< stands there as long as nothing else does
  std::function<std::string()> does; ///< what Enter does with these words, said under them before it is pressed
  std::function<void()> enter, changed;
};
struct Page {
  std::string title, count; ///< "Decisions", "3 open"
  bool loud = false;        ///< the count is something that waits for the person
  bool live = false;        ///< it looks into something that runs, and its line has the colour of the frame around that
  std::vector<PageRow> rows;
  std::vector<Deed> deeds;  ///< of the whole place
  std::string calm;         ///< said where there are no rows
  std::vector<PageRow> beside = {}; ///< the other half, where a page has two: to the right, or under it where there is no room
  double share = 50;        ///< the first half's, in hundredths
  bool to_end = false;      ///< the other half shows its end
  bool down = false;        ///< something came at the end of the first half, and is to be seen
  int widest = 0;           ///< no wider than so many letters, though there is more room: a row's end is to be near its beginning
  OwnLine own = {};
};

/// Things to do, one after the other, as buttons or as words with their marks. `live`: whether their keys count now; `before`:
/// what a click does first.
void add_deeds(zen::Layout& to, const std::vector<Deed>& deeds, bool buttons, std::function<bool()> live, std::function<void()> before);

/// One place's.
class PlaceView : public zen::Layout {
public:
  PlaceView();
  /// `at`: the number by which one gets there. Built anew only when something is other than it was.
  /// Whether it is.
  bool show(Page page, const std::string& chosen, const std::string& at, bool buttons);
  const Page& page() const { return _page; }
  const std::string& at() const { return _at; } ///< the number by which one gets there
  /// The keys are in it: its own, or those of the line for the person's own words.
  bool has_keys() const { return focused() || writing(); }
  bool writing() const;
  void write(std::vector<Stroke> next = {}); ///< takes the keys to that line, when there is one, and what came with them
  /// The keys are in another window of ours: nothing here looks as if they were here. Whether that is new.
  bool elsewhere(bool now);
  bool lit() const { return has_keys() && !_elsewhere; }
  void put(std::string words); ///< other words on it, and one goes on at their end
  void deaf(bool now);         ///< that line takes nothing of what is typed
  void sleeps(bool now);
  const zen::Rectangle& caret() const;
  std::function<const Look*()> wears; ///< a look of its own, or none
  std::function<void(const std::string& id)> on_choose;
  std::function<void(const std::string& id, zen::Vector2 at)> on_menu; ///< the right button on a row, or beside them all: then with no id
  void open_menu(std::vector<MenuRow> rows, zen::Vector2 at);
  bool menu_open() const;
  bool nobody_has_keys() const; ///< in its window
  zen::Vector2 under_chosen() const; ///< where a menu of the row that is chosen begins, when a key asks for it
  std::function<void()> on_clicked_in; ///< something in it was done by a click
  Hands* hands = nullptr; ///< for what is named in somebody's words
  /// Each thing that is seen in its words, and the middle of it.
  std::vector<std::pair<Thing, zen::Vector2>> things() const;
  std::vector<Takeable> takeable() const; ///< what is in sight: first what is named in its words, then its rows
  std::vector<Stroke> heard();
  std::function<bool(const Stroke&)> not_mine;
  std::string words() const override; ///< all of it, for a check
  zen::ScrollView& body() { return *_body; }
  /// Page Up, Page Down, Home and End go through what is longer than its place, in every view alike. Whether it was one of them.
  bool leaf(const Stroke& s);
  /// In a letter the keys go from one thing that is named in it to the next, as the mouse would, and it comes into sight.
  std::optional<int> many_things() const; ///< nothing: it is not known yet
  bool step_on(int by);    ///< false: there is none
  bool take_thing();       ///< as a click on the one that is stood on; false: none is
  bool leave_thing();      ///< whether one was stood on
  const std::optional<Thing>& on_thing() const { return _on; }
  /// What stands at the right end of its title. `grasped`: all of it is taken hold of now, and they are not to be seen.
  TitleSigns& signs() { return *_signs; }
  const TitleSigns& signs() const { return *_signs; }
  bool grasped = false;
  /// Its title alone, where there is no room for more.
  void fold(bool now) { _folded = now; }
  bool folded() const { return _folded; }
  /// Whether its parts may stand elsewhere than they did a step ago. What nobody touches is laid out once, and not in each step.
  bool lively(const zen::Rectangle& box);
  /// The mouse has hold of something in the window. What was pressed has to be there still when it is let go.
  bool pressed() const;
  zen::Vector2 mouse_at() const; ///< in its window
  /// The mouse is at the box of this row, which has its value in it.
  bool at_box(const std::string& id) const;
  /// The part of a sheet that the mouse points at, or nothing.
  std::string pointed() const;
  /// So many letters stand beside each other in it.
  double letters_wide();
  double letter_wide() const;
  std::function<void(const std::string& id)> on_part;
  /// What of a theme is seen at this spot, by its names: the ground first (themes.hpp).
  std::vector<std::string> colours_at(zen::Vector2 at) const;
  /// Its rows and what can be done, with where each stands, for a check.
  std::vector<std::pair<std::string, zen::Rectangle>> spots() const;

protected:
  bool on_keys(const zen::Input& input) override;
  bool covers() const override { return true; }
  bool takes_focus() const override { return false; } // Tab goes from part to part of nothing here: it is the line's, or a program's
  bool focus_on_click() const override { return true; }
  void draw(zen::Graphics& g) override;
  void draw_over(zen::Graphics& g) override;
  void refresh() override; ///< its words get their colours here
  void update(double dt) override;

private:
  std::optional<Wearing> _worn; ///< from the first of it that is drawn to the last
  bool show_worn(Page page, const std::string& chosen, const std::string& at, bool buttons);
  bool _elsewhere = false;
  void add_row(zen::Layout& to, const PageRow& r, bool buttons, double w, double gap);
  Page _page;
  std::string _chosen, _at, _sign;
  bool _buttons = false;
  zen::Layout* _head = nullptr;
  TitleSigns* _signs = nullptr;
  double _title_words = 0; ///< how much room they take
  double title_bottom() const;
  zen::Layout* _foot = nullptr;
  void add_shaped(zen::Layout& to, const PageRow& r, bool buttons, double w, double gap);
  zen::Layout* _middle = nullptr;
  zen::ScrollView* _body = nullptr;
  zen::ScrollView* _side = nullptr;
  std::vector<class Sheet*> _sheets;
  std::map<std::string, std::function<void(const std::string& words, const std::string& right)>> _going; ///< the rows whose words change where they stand
  zen::Vector2 _side_scrolled;
  std::string _kept; ///< the sentence that is there now
  double _kept_for = 0;
  zen::Layout* _above = nullptr; ///< its rows as far as the chosen one; the line for one's own words stands under them
  zen::Layout* _own = nullptr;
  zen::Layout* _own_box = nullptr;
  class OwnEditor* _own_line = nullptr;
  zen::Layout* _below = nullptr;
  zen::Component* _chosen_row = nullptr;
  zen::Component* _chosen_last = nullptr; ///< of what belongs to it
  bool _reveal = false, _folded = false;
  std::optional<Thing> _on; ///< in its letter, by the keys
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
  struct Surface {
    zen::Rectangle box;
    std::optional<zen::Color> own = {}; ///< where the place has one of its own
  };
  std::vector<Surface> surfaces; ///< the ground that each stands on
  zen::Rectangle edge;
  zen::Assets* assets() const { return ui() ? ui()->assets() : nullptr; } ///< for another window of the same program

protected:
  void place(const zen::Rectangle& box) override;
  void draw(zen::Graphics& g) override;
};

} // namespace terminal
