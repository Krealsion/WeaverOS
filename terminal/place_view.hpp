#pragma once

// A window's places as they are drawn. What stands in one is a page: a title, rows, and what can be done, each with its mark.
// The same page is drawn in two ways, as rows with marks or with buttons that have the same marks on them, so that what can
// be done in the one can be done in the other, by the same key.
//
// Boxes, scrolling, colours and the mouse are Zengine's. A button with a key's mark on it is none of its parts yet: Marked.

#include "arrangement.hpp"
#include "keys.hpp"
#include "pointing.hpp"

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
struct PageRow {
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
  bool unmarked = false; ///< others beside it have a mark, and it stands in one column with them
  std::string name = {}; ///< before its words, and plainer to see than they are
};
struct Page {
  std::string title, count; ///< "Decisions", "3 open"
  bool loud = false;        ///< the count is something that waits for the person
  std::vector<PageRow> rows;
  std::vector<Deed> deeds;  ///< of the whole place
  std::string calm;         ///< said where there are no rows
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
  Hands* hands = nullptr; ///< for what is named in somebody's words
  /// Each thing that is seen in its words, and the middle of it.
  std::vector<std::pair<Thing, zen::Vector2>> things() const;
  std::vector<Stroke> heard() { return std::exchange(_heard, {}); }
  std::function<bool(const Stroke&)> not_mine;
  std::string words() const override; ///< all of it, for a check
  zen::ScrollView& body() { return *_body; }
  /// Whether its parts may stand elsewhere than they did a step ago. What nobody touches is laid out once, and not in each step.
  bool lively(const zen::Rectangle& box);
  /// The mouse has hold of something in the window. What was pressed has to be there still when it is let go.
  bool pressed() const;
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
  zen::ScrollView* _body = nullptr;
  zen::Component* _chosen_row = nullptr;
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
