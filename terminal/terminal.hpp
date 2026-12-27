#pragma once

// The terminal: what is typed, the row that says what it comes to, and what came of it. The person
// speaks in it as You, an ordinary guest of the session.

#include "marks.hpp"
#include "beside.hpp"
#include "help_place.hpp"
#include "alerts.hpp"
#include "actions.hpp"
#include "again.hpp"
#include "arrangement.hpp"
#include "alias_word.hpp"
#include "desk_door.hpp"
#include "editor.hpp"
#include "errand.hpp"
#include "for_a_shell.hpp"
#include "line.hpp"
#include "live_value.hpp"
#include "looks.hpp"
#include "link.hpp"
#include "look.hpp"
#include "made_of.hpp"
#include "palette_view.hpp"
#include "opened.hpp"
#include "open_things.hpp"
#include "outbox.hpp"
#include "outbox_watch.hpp"
#include "pane.hpp"
#include "place.hpp"
#include "hands_view.hpp"
#include "newer.hpp"
#include "place_view.hpp"
#include "pointing.hpp"
#include "show_place.hpp"
#include "snap.hpp"
#include "steps.hpp"
#include "tour.hpp"
#include "window.hpp"

#include <options.hpp>
#include <zengine.hpp>

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <places.hpp>

#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>

namespace terminal {

/// What the person settled by a command, in <data>/terminal/settings.json, which is this program's to write. What they set
/// by hand is in their own config.txt, which is not (core/options).
struct Settings {
  std::string name, prose_to;
  std::string hotkey; ///< from before there was a config.txt: it is taken along into that
  std::string desk; ///< where the desk is, whole
  std::string desk_known; ///< the rights of its folder that the person saw and pressed Enter for
  bool asked_prose = false; ///< it was asked once who plain words go to
  std::string wrong;        ///< why the file could not be read; it is then left alone
  static Settings read(const std::filesystem::path& file);
  std::string write(const std::filesystem::path& file) const; ///< what went wrong, or nothing
};

/// Where applications are to be had: the list that comes with WeaverOS, and the person's own.
std::vector<living::places::Place> places_known();

class Terminal : public zen::GameState {
  struct Tab;

public:
  static zen::Window window();
  Terminal();
  void update(double dt) override;
  void draw(zen::Graphics& g) override;

  // ---- for the first questions, on their card over it (welcome.hpp) ----
  /// They were answered: kept, let in, and the session started when none is up.
  void welcomed(const std::string& name, const std::string& prose_to, bool tell_newer);
  bool may_ask_about_newer() const; ///< the file that was made at the first start says nothing of it yet, and nobody wrote there
  /// The agents the guests file lets in.
  std::vector<std::string> agents() const;
  bool session_is_up() const { return Link::session_runs(Place::here().home); }
  bool enter_counts() { return _panel->enter_counts(); }
  bool to_hide() { return _panel->to_hide(); }
  bool on_top() const { return opening().above; } ///< as what covers it for a moment is then too
  int times_up() const { return _panel->times_up(); }

  // ---- for what one can have, on its card (shelf.hpp) ----
  bool is_new() const { return _new; } ///< the first questions were answered just now
  std::string called_here(const std::string& name) const; ///< an application, in the letters in which it is installed
  bool has_it(const std::string& name) const;
  /// Put it in, or open it when it is in: the line for that is entered as soon as the session is there.
  void have(const struct ToHave& one);
  bool is_under_way() const { return !_goes_for.empty(); } ///< until it is open, or is not to be
  const std::string& why_not() const { return _why_not; }  ///< it is not to be; nothing when it opened
  std::string card; ///< what the card says, for a check

private:
  /// An ask whose end is waited for.
  struct Asked {
    std::string label;
    const Command* command = nullptr;
    enum class Why { Person, Letters, Approvals, Own, Follow, Reader, Fell, Status, People, Mail, Answer, Otherwise, Listens, Live, LiveDone, LiveAll, LiveSet, Config, ConfigOpen, Shown, Windows, Alerts, AlertSeen, TourLive, Opens, Changes } why = Why::Person;
    std::vector<std::string> wake; ///< whom a letter is for
    bool prose = false;
  };
  /// Whether whom plain words go to could read them.
  struct Reader {
    bool known = false, let_in = false, here = false, held = false;
  };

  void enter();
  void begin_link();
  void take_hotkey();
  // ---- the person's config.txt ----
  std::string make_options(); ///< when there is none, with what settings.json had of it. What went wrong, or nothing
  living::Options read_options() const;
  void go_by_options();       ///< all that counts at once
  void lay_out(double larger); ///< than usual, all of it
  // ---- the applications' windows, over the desk (over_desk.cpp) ----
  /// Those of the applications, for whoever shows what is open. It is what is known, and asks nobody.
  std::vector<OpenThing> open_applications();
  /// "app garden" or "window 2"; "" for the desk, and for another program's. At a click in the desk: who was it until then.
  std::string who_is_in_front();
  void look_at_app_windows(double dt);
  bool app_windows_heard(const Arrival& a, const Asked& asked);
  void drive_app(const std::string& piece, const char* what);
  void bring_app(const std::string& piece); ///< over all others, with the keys
  bool would_cover() const;   ///< what comes up elsewhere now
  Opening opening() const;    ///< as the file has it, but for what a key made otherwise meanwhile
  void to_next_screen();
  void letters_for_now(int size); ///< by Ctrl and the wheel, plus, minus or 0; 0: as the person's file has them
  void look_at_options();
  void config(const Resolved& r);
  // ---- how it looks (themes.hpp) ----
  std::string theme_now() const { return _tried.empty() ? _options.words("colors") : _tried; } ///< by its name
  void wear_theme(bool by_hand = false); ///< as its file has it now; what is wrong in it is said, once, but not to a hand that turns a colour
  void look_at_theme(); ///< whether a file of it was saved
  void watch_theme();   ///< and so also while the window rests
  void theme_word(const Resolved& r);
  /// From now on, also after a restart, and for as long as the person's file says no other than it does now.
  void wear_by_hand(const std::string& name);
  std::string worn_by_hand(); ///< what is kept of it is gone once the file says another
  std::string theme_back() const { return _tried.empty() ? "" : "`theme " + _options.words("colors") + "` goes back."; }
  void alias(const Resolved& r);
  /// For the line, and for whoever has one to give away: `alias_plan` at each letter of its name, then this once.
  AliasPlan alias_plan(AliasWish wish) { return planned(std::move(wish), around()); }
  AliasDone put_or_drop_alias(AliasWish wish);
  void do_it(const Resolved& r);
  void do_here(const Resolved& r);
  // ---- programs, each in a tab ----
  void run(const Resolved& r);
  void look_at_programs(double dt);
  void to_front(int tab); ///< -1: You
  void to_next(bool back);  ///< You are one of them
  void close_tab(std::size_t tab);
  std::string still_running() const; ///< their names, or nothing
  zen::Rectangle area() const; ///< where a program in front is drawn
  void look_at_files();
  // ---- the window's places, and what stands in them (face.cpp) ----
  struct InPlace {
    PlaceView* view = nullptr;
    int window = 0;         ///< that it is drawn in; 0: the first
    zen::Rectangle box;     ///< where it stands in it
    bool away = false;      ///< the window is too small for it
    std::string chosen, open;
    bool settings = false;  ///< its options stand there instead
    std::vector<std::string> ids; ///< of its rows, as they were last
    std::chrono::steady_clock::time_point changed{}; ///< and since when
    std::chrono::steady_clock::time_point answered{}; ///< something in it, last
    // ---- of Decisions alone ----
    std::vector<std::pair<std::string, int>> held; ///< its rows in their order, each with where it stands: so it stays while a hand is there
    bool had_keys = false, unfolded = false;
    std::string changing; ///< the question to which another answer is about to be given; the one that went stands until then
    std::string kept;     ///< and one to which none was given after all: that is said
    struct Typed { ///< the letters that came right after each other, last
      std::string text;
      bool keys = true; ///< each of them had something to do when it came
      std::chrono::steady_clock::time_point at{};
      std::vector<std::function<void()>> back; ///< takes back what each of them did
      std::string later; ///< one that is for the place itself, and waits whether another follows
    } typed;
    std::vector<Stroke> next; ///< came in the same step as one that did something: they are heard once that is to be seen
    std::string stood_for, stood; ///< what a letter would have answered to the chosen one
    std::chrono::steady_clock::time_point asked{}; ///< and since when it is something else
  };
  struct Arranged {
    Arrangement is;
    std::vector<WindowRow> windows; ///< that places of it have for themselves
    Steps steps; ///< that led to it
    std::filesystem::file_time_type stamp{};
    bool for_agents = false; ///< nobody arranged it, and it has places for what an agent writes
  };
  Arrangement& arrangement() { return _arranged[_full].is; }
  const Arrangement& arrangement() const { return _arranged[_full].is; }
  std::filesystem::path arrangement_file(bool full) const;
  void read_arrangements(bool first = false);
  bool somebody_writes(); ///< an agent is let in, or keeps what it asks in a folder
  std::filesystem::file_time_type _guests_stamp{};
  bool _has_agents = false, _strip_said = false;
  void read_answers();
  void keep_arrangement(); ///< as it is now, in its file
  void keep_arrangement(bool full);
  // ---- places in windows of their own (own_window.cpp) ----
  static constexpr int of_full = 1000; ///< the whole screen's places are counted from there, so that no two have one number
  struct OwnWindow {
    Hands hands; ///< the same things and deeds as in the first window, and where the mouse is in this one
    std::unique_ptr<Beside> window;
    Places* places = nullptr;
    zen::Rectangle box; ///< where it was put, or came to rest
    bool is_full = false;
    bool room = false; ///< for the button of an alert, over its places
  };
  Arrangement& holds(int place);
  const Arrangement& holds(int place) const;
  int meant_for(int place) const;
  int window_of(int place) const;
  int window_with_keys() const;
  int window_beside(int n, Way way) const; ///< the next one that way on the desktop, or -1
  int first_in(int n) const;
  WindowRow* row_of_window(int n);
  std::string names_in(int n) const;
  bool out_of_sight(int place) const; ///< it is minimised
  std::map<int, std::pair<std::string, std::string>> _closed_with; ///< what was chosen and opened in places that are gone, by their numbers
  std::vector<int> places_in_order() const;
  Arrangement seen_in(int n) const;
  void look_at_windows(std::chrono::steady_clock::time_point now);
  void put_windows_right();
  void remember_windows();          ///< where each place's window stands now
  double lines_wide(int n) const;
  void rows_as_remembered(bool full); ///< for the places as they are now
  bool open_window(int n, const WindowRow& row, const zen::Rectangle& box);
  void shut_window(int n);
  void dress_window(int n);
  std::vector<std::pair<zen::Component*, zen::Rectangle>> lay_window(int n, const zen::Rectangle& room);
  void own_window(int place); ///< out into one, or back to where it was
  void bring_home(int n);
  void full_window(int n);
  void window_to_next_screen(int n);
  void windows_begin(double dt);
  void windows_end(double dt);
  void put_there(int place, const std::string& what, const std::string& name); ///< `name`: of that step
  void step(double dt);
  // ---- what hands do to them (hands.cpp) ----
  /// Something in the arrangement is other than it `was`: it is shown so, kept in its file, and can be taken back by that name.
  void changed(const std::string& name, const Arrangement& was, const std::string& run = {}) { changed(_full, name, was, run); }
  void changed(bool full, const std::string& name, const Arrangement& was, const std::string& run = {}); ///< the whole screen's, or the strip's
  bool full_has(int place) const { return !_arranged[0].is.has(place); }
  bool in_hand() const; ///< which of the two the keys are at, as a window of its own may be of the other
  void take_back();
  void do_again();
  double line_wide() const;               ///< from place to place, with the line in the middle of it
  Arrangement::Least least_room() const; ///< for the letters as they are now
  void move_line(int line, Way way, double by); ///< by a key, exactly so many pixels
  void keys_back();
  void take_place(std::size_t which, zen::Vector2 at);
  void take_new(Hold* by, const std::string& what, zen::Vector2 at);
  double share_beside_all(Side side) const;
  Arrangement as_dropped(int* place) const; ///< with what is held let go where it is, and its number there
  std::string said_of_drop() const;         ///< "Letters: left of Status"
  void see_drag();
  // ---- the mode in which all of it is arranged ----
  struct Editing {
    enum class Asks { Nothing, Right, Below, Instead, Options, Colours, Colour };
    Arrangement was;  ///< as one came in
    int chosen = 0;   ///< a place, or
    int line = -1;    ///< a line, when it is one
    int keys_at = 0;  ///< where they go back to
    Asks asks = Asks::Nothing;
    std::string colour; ///< the one that is being changed, by its name in the theme
    bool everywhere = false; ///< a colour is for all places, and not for this one alone
    std::vector<Seen> seen;  ///< what the part that is chosen shows now, and the same by what it is
    std::vector<Made> made;
    int made_is = 0;         ///< of which part that is
    std::vector<Made> elsewhere; ///< the same of all the window, for a colour that is everywhere
    std::string brought;     ///< the colour that could not be taken as it was wanted, as words on it could not be read
    int behind = 0;          ///< so much of it has a colour that nothing is known of
    std::string of;          ///< what that was read from
    std::chrono::steady_clock::time_point read{};
    std::string tries;       ///< the colour that the mouse is on: it is seen, and not taken
    bool tries_all = false;  ///< and it is seen everywhere
    zen::Vector2 rests{-1, -1}; ///< where the mouse was as one was given: until it moves it tries none, and keys can turn that one
    int row = -1;            ///< the one that the keys are at, once they are in the list
    int pressed_on = 0;      ///< the place that was chosen already as the button went down
    std::string lit;         ///< the row that the mouse is on, or whose thing it is on in the place
    zen::Color colour_seen; ///< as it was put there last, and the same without what a screen's 255 steps take from it
    living::colour::Three colour_is{};
  };
  void toggle_edit();
  // The colours of what stands there (recolour.cpp).
  /// A place's own look, or null: then it is as all the others.
  const Look* look_of(int place);
  const Look& plain_look(int place) const; ///< the same as the theme has it, and not told apart
  void look_through();  ///< what the chosen part is made of, read from the window as it is drawn
  std::vector<std::vector<zen::Color>> wanted_colours(const Look& is, const std::string& name) const; ///< that go with it, and all round
  void choose_edge(int which); ///< the row at the top, or the bar at the foot
  zen::Rectangle part_box(int place) const; ///< of a place, or of one of those two
  std::string name_of_part(int place) const;
  void take_part(zen::Vector2 at); ///< the row of what is seen there
  void as_others(int place);
  void colour_all(bool everywhere); ///< what is coloured from now on
  void try_colour(const std::string& value);
  void draw_palette();  ///< the list of it, and what lights up
  zen::Rectangle palette_box();
  std::optional<zen::Color> ground_of(int place);
  void ask_colour(zen::Vector2 at, int place); ///< a right click there: which of those that are seen there
  void take_colour(const std::string& name);
  void turn_colour(double lightness, double chroma, double hue, const std::string& run);
  void give_colour(const std::string& value, const std::string& did, const std::string& run = {}); ///< to the one being changed; empty: as in `dark`
  bool put_colour(const Colouring& c); ///< into its theme's file, which is worn then
  std::vector<Deed> deeds_of_colours();
  std::string about_colour() const, kept_in() const;
  void leave_edit();
  void edit_hears(const std::vector<Stroke>& strokes);
  void choose_thing(int place, int line = -1);
  void next_thing(bool back);
  void put_in(const std::string& what, int onto, Side side);
  void move_chosen(Way way);
  std::vector<Deed> deeds_of_chosen();
  std::vector<Deed> deeds_of_edit();
  void draw_edit_bar();
  zen::Rectangle drawn_in(const zen::Rectangle& room) const; ///< the window draws in a little meanwhile
  void take_line(std::size_t which, zen::Vector2 at);
  void even_line(std::size_t which);
  void drag_on(zen::Vector2 at);
  std::vector<Stop> stops_for(const Arrangement& a, const std::vector<Arrangement::Line>& lines, const Arrangement::Line& line) const;
  void see_joints();
  std::vector<Arrangement::Line>::const_iterator nearest_to(int line) const;
  void let_go_of_it(bool as_it_was); ///< `as_it_was`: nothing comes of it
  std::vector<std::pair<zen::Component*, zen::Rectangle>> lay_hands(const zen::Rectangle& room);
  void came_back(bool full, const Arrangement& was); ///< all is shown as the arrangement is, which was that one
  void look_at_hands(double dt);
  void notice(std::string words); ///< at the top of the window, for some seconds
  void set_up_places();
  std::vector<std::pair<zen::Component*, zen::Rectangle>> lay_places(const zen::Rectangle& room);
  int at_place() const; ///< the one that has the keys
  /// The first window is put away. Where a further one stands there all goes on: what comes in is seen in it, and it takes keys and
  /// clicks. Nothing that comes in brings the first back, and nothing counts as seen that stands in that alone.
  bool is_away() const { return !Place::unseen && !_panel->is_up(); }
  bool in_sight(const InPlace& in) const { return in.window ? _beside.contains(in.window) && _beside.at(in.window).window->in_sight() : !is_away(); }
  /// A letter that comes now is said where one types, or stands in Letters in a further window: somebody can see it.
  bool letters_in_sight() const;
  /// Somebody asks for something, by a key or a click in a further window, that is to be seen in the first alone: it comes for that.
  /// Escape and what closes do not ask for it: whoever wants something gone does not want something else to come.
  void fetch();
  void go_to(int place);
  bool places_hear(const std::function<bool(const char*)>& wanted, const std::vector<Stroke>& strokes);
  void place_hears(int place, const std::vector<Stroke>& strokes);
  bool a_sentence(int place, const Stroke& s, bool key); ///< it goes on, and none of its letters was meant as a key
  void close_place(int place);
  // ---- as a window has it (bar.cpp) ----
  std::vector<TitleDeed> title_deeds(int place);
  void settings(int place);
  void minimise(int place, bool down);
  void minimise_window(int n);
  void maximise(int place);
  std::vector<OpenThing> open_things();
  std::string mark_of_number(std::size_t n) const; ///< "Alt+3"
  std::string mark_of(const OpenThing& t, std::size_t others) const;
  void draw_titles();
  void draw_bar();
  bool number_in_bar(std::size_t n);
  void toggle_full();
  /// The places are those of the other one from now on. The window is told first, and has its new size from the next step on.
  void turn_full(bool full);
  bool to_be_full() const { return _turns ? _turns->full : _full; }
  void draw_head(); ///< what can be done with the window, at its top
  void ask_otherwise();
  void keep_otherwise(const struct AsItWas& was, const std::string& words);
  void choose_row(int place, const std::string& id);
  void open_row(int place, const std::string& id);
  void row_menu(int place, const std::string& id, zen::Vector2 at);
  // ---- a letter for each that can be clicked (marks.hpp) ----
  struct Taking {
    std::string name;
    int place = 0; ///< whose it is; `in_the_log`: of what was said over the line
    Takeable is;
    std::chrono::steady_clock::time_point seen{};
  };
  static constexpr int in_the_log = -2;
  std::vector<Taking> _taking; ///< none: they are not shown
  Marks* _marks = nullptr;
  bool _by_letter = false; ///< a row is taken by its letter just now: where the mouse is says nothing about that
  std::vector<Taking> all_takeable();
  void show_marks();
  void leave_marks();
  void look_at_marks();
  void marks_hear(const std::vector<Stroke>& strokes);
  bool a_menu_is_open() const;
  KeysAre what_keys_are() const;
  bool _menu_was = false; ///< a menu was open a step ago
  int _keys_were = -1;    ///< the place that had the keys before it was, and has them again afterwards
  // ---- help, over all of them (help_place.cpp) ----
  static constexpr int over_all = 1000000; ///< its number, which no place of an arrangement has
  std::string what_in(int place) const { return place == over_all ? _shown.open ? "shown" : "help" : holds(place).what(place); }
  std::unique_ptr<HelpState> _help;
  Told _detail; ///< of the part that is pointed at or stood on, while a page is made
  void toggle_help();
  void close_help();
  void help_to(HelpState::At at, const std::string& id);
  void help_back();
  void open_quest(const std::string& id);
  void make_room();
  void room_does(const std::string& line, int step); ///< `step`: of the quest's; -1: as somebody typed it
  void room_answer(bool yes);
  void look_at_room();
  void quest_is_done();
  void keep_known();
  void try_step(std::size_t step);
  void take_tool();
  void help_chosen(const std::string& id, bool by_mouse);
  void help_hears(const std::vector<Stroke>& strokes);
  std::string mark(char letter) const;
  Page help_page();
  Page board();
  Page quest_page();
  Page word_page();
  Page words_page();
  Page keys_page();
  Page known_page();
  std::vector<PageRow> known_rows();
  void put_line(std::vector<PageRow>& rows, const std::string& name, const std::string& line, const std::vector<Told>& told, const std::string& prompt, PageRow::Tone tone);
  void steps_of(const Quest& q, std::vector<PageRow>& rows);
  void room_half(const Quest& q, std::vector<PageRow>& rows);
  void look_at_places(double dt);
  bool place_heard(const Arrival& a, const Asked& asked);
  Page page_of(int place);
  Page choose(int place);
  Page settings_of(int place);
  Page decisions(int place);
  Page workers(int place);
  Page mail(int place);
  Page how_it_is(int place);
  // ---- one thing whole, over all of them as help is (show_place.cpp) ----
  ShownHere _shown;
  Mailbox _box;
  void show(const std::string& words); ///< the command
  void show_it(ToShow t);
  void open_letter(std::int64_t n); ///< one that the widget has: also where the session is not there
  bool one_click_too_many() const;
  void what_the_widget_has(); ///< of the letters, for a page that opens before the session has answered
  void find_letters(std::vector<Stroke> next = {}); ///< the list of them, with a caret for the words one looks for; and what came with that key
  void open_shown();
  void shown_is(ToShow t);
  void close_shown();
  void clear_over(); ///< help, or this
  void ask_for_letters(const std::string& about);
  void shown_heard(const Arrival& a);
  void look_at_shown();
  void show_over(ToShow t);
  // ---- a newer WeaverOS (newer_place.cpp) ----
  struct NewerHere {
    std::unique_ptr<Errand> look;
    std::vector<Newer> all;
    Newer here;
    bool wrong = false;       ///< the looking itself did not go; `said`: why
    std::string said;
    std::int64_t looked = 0;
    bool by_hand = false;     ///< the person chose, and what comes in meanwhile chooses nothing else
    std::optional<bool> whole; ///< all that is new in the chosen one is shown, or not, as the person had it; else where there is room for it
    // What says by itself that there is something.
    std::unique_ptr<Errand> peek;
    Newer lies;               ///< there, and not looked at yet
    std::string seen;         ///< the commit of the last one that was looked at
    std::string from;         ///< the bundle, as it was the last time
    std::int64_t web = 0;     ///< when the web was asked by itself
    std::chrono::steady_clock::time_point next{};
    bool put_in = false;      ///< the installer is at it: once that is done, all of it begins anew
  } _newer;
  std::unique_ptr<Errand> ask_for_newer(std::vector<std::string> args); ///< of kit/newer in a clone, and else of this program itself
  void newer_is_put_in();
  void whether_newer();
  void newer_is_seen(const std::string& commit);
  void keep_newer() const;
  std::string newer_word() const; ///< for the row at the top
  std::string my_agent() const;
  bool is_clone() const;
  void update_word(const std::string& word, const std::string& given);
  void look_for_newer();
  void look_at_newer();
  const Newer* chosen_newer() const;
  bool first_asks(const Newer& n) const;
  Page newer_page();
  void enter_newer();
  void have_newer(const std::string& place, const std::string& commit, const std::string& why);
  Page shown_page();
  void shown_back();
  void shown_chosen(const std::string& id, bool by_mouse);
  void step_in_letter(int by);
  void take_in_letter();
  void shown_hears(const std::vector<Stroke>& strokes);
  std::string over_name() const;
  // ---- what a running application keeps (live_place.cpp) ----
  struct LiveChange {
    std::int64_t n = 0;
    std::string path, was, now, by, at, state;
  };
  struct LiveSetting { ///< how it is meant to be: one that its maker gave a name
    std::string path, name, group, meant, yours, says;
    bool mine = false; ///< and it is otherwise, by the person's own file
  };
  struct LiveHere {
    std::string of; ///< which one is looked into
    std::vector<LiveSetting> settings;
    std::string settings_words, settings_of; ///< what became of the file; and by what they were asked for
    std::uint64_t settings_ask = 0;
    bool settings_old = false; ///< what they were asked for by may be another
    std::vector<LiveValue> fields;
    std::vector<LiveChange> changed;
    std::string seen, words;
    std::string only; ///< this value alone is in sight, and what it is in: the tour asks for it, and nobody is to look for it among all the others
    bool native = false, more = false;
    std::set<std::string> open; ///< the groups that are unfolded
    std::map<std::string, std::string> longest; ///< of each number, by its path, the longest that it was: its box stays as wide
    struct Hand { ///< what was set here just now, which stands until the session has said it too
      std::string path, value;
      std::chrono::steady_clock::time_point until{};
    } hand;
    std::optional<std::pair<std::string, std::string>> wants; ///< the change that goes next
    std::string writes, text;        ///< the value that is being written, and what stands on its line
    std::string drag_of, drag_from;  ///< the one that the mouse has hold of, and what it was then
    std::chrono::steady_clock::time_point dragged_at{};
    std::string said, said_of, about; ///< what the session refused, and of which
    std::int64_t ending = -1, sure_of = -1; ///< the change that is to be taken back, and the one that is once somebody asks again
    struct End {
      std::int64_t n = 0;
      bool keep = false, all = false, sure = false;
    };
    std::optional<End> ends;
    std::chrono::steady_clock::time_point sure_until{};
    bool wrong = false;
    int opened = 0;   ///< the place that was opened for whoever types at the line, until it is known whether it is in sight
    int leaving = -1; ///< the place that is about to go, or to be something else
    std::function<void()> then; ///< and that, once what stands changed is settled
    bool said_gone = false;     ///< that no place shows it any more
    int look = 0;               ///< the one whose colour the frame has
    std::uint64_t ask = 0, change = 0;
    double since = 9;
  } _live;
  std::int64_t _live_looks = 0; ///< how often it was asked for, for a check
  std::vector<std::string> _live_all; ///< the application of each change that stands anywhere, for the place that says how it is
  std::uint64_t _live_all_ask = 0;
  int _live_all_since = 9;
  // An application that is made of a text (opens.cpp).
  void open_app(const std::string& name, const std::string& what); ///< `open garden`, and `back`
  void look_at_opened();
  bool opened_heard(const Arrival& a, const Asked& asked);
  bool is_a_text(const std::string& name);
  std::filesystem::path table_program() const; ///< nothing: the person has none
  std::unique_ptr<Opened> _opened;
  bool _looked_for_opened = false;
  std::vector<std::string> _to_open;                                 ///< the session is still to be asked for their texts
  std::map<std::string, std::pair<std::string, bool>> _to_change;    ///< what was written, by the application; and whether that is the one from before
  std::uint64_t _change_ask = 0;                                     ///< the one that is on its way
  bool _change_back = false;
  std::map<std::string, std::string> _keeping;                       ///< `open garden keep`, by the number of its answer
  std::string _change_said;                                          ///< why the last was refused
  std::chrono::steady_clock::time_point _change_told{};
  std::map<std::string, unsigned long> _tables;                      ///< the program that has it open
  std::map<std::string, std::pair<std::filesystem::file_time_type, bool>> _texts; ///< which are made of a text, as their files said at that time
  void live(const std::string& name, bool go = true); ///< the command; `go`: the keys go to its place
  bool live_shown() const;
  void look_at_live(double dt);
  void send_live();
  void set_live(const std::string& path, const std::string& to);
  void end_live(std::int64_t n, bool keep, bool all);
  void live_heard(const Arrival& a, const Asked& asked);
  void ask_settings();
  void settings_heard(const Arrival& a);
  const LiveSetting* live_setting(const std::string& path) const;
  PageRow live_row(int place, const LiveValue& v, int column, const std::string& name); ///< one value, and under the chosen one what can be done with it
  /// `config garden`, `config garden letters`, `config garden open`: whether that is about an application, and is asked.
  bool config_of(const std::string& what);
  std::string _config_of; ///< that, until it is known how the session is asked
  void ask_config();
  void config_heard(const Arrival& a, const Asked& asked);
  const LiveValue* live_value(const std::string& path) const;
  const LiveValue* live_over(const LiveValue& v) const;
  std::string live_now(const LiveValue& v) const;
  Page living_data(int place);
  bool leave_live(int place, std::function<void()> then);
  bool live_to_settle() const; ///< something stands changed that is no setting: that is the person's own already
  void look_into(const std::string& name);
  void live_places_changed();
  void step_live(const std::string& path, long long by);
  void write_live(int place, const std::string& path);
  bool live_hears(int place, const Stroke& s);
  void live_clicked(int place, const std::string& path);
  void face(const std::string& name); ///< the command
  static std::string one_line_of(const std::string& s);
  // ---- the house tour (tour_place.cpp) ----
  struct TourHere {
    Tour book;
    TourKept kept;
    int goes_to = -1;    ///< the room that is entered as soon as the window is over the whole screen
    std::map<std::string, std::string> live; ///< what the game keeps, by its paths
    std::string seen;
    bool knows = false;  ///< the session has said it once
    std::uint64_t ask = 0;
    double since = 9;
    bool no_net = false; ///< the game could not be fetched
    bool asks = false;   ///< whether all that it left is to go
    int live_place = 0;  ///< the place Live, where the tour put it there
    int live_shown = 0;  ///< the one that this step opened, whoever put it there
    bool opened = false; ///< and its value is chosen in it
    bool aside = false;  ///< the game is put away for this room
    std::uintptr_t window = 0; ///< the game's, and where it was put
    zen::Rectangle put;
    std::chrono::steady_clock::time_point quiet{};
  };
  std::unique_ptr<TourHere> _tour; ///< while one is in it
  bool _tour_looked = false;
  zen::Layout* _tour_bar = nullptr;
  std::string _tour_is; ///< as it was made last
  void tour(const std::string& called); ///< the command
  const TourRoom* tour_room() const;
  const TourStep* tour_step() const;
  TourSees tour_sees() const;
  void enter_room(int at);
  void begin_step(int n);
  void leave_room();
  void keep_tour();
  void tour_goes_on();
  void tour_passes(); ///< to the next room, whatever was done in this one
  void leave_tour(bool through);
  void tour_takes_away();
  void look_at_tour(double dt);
  void tour_heard(const Arrival& a);
  void stand_game(bool as_it_was);
  std::string tour_words(std::string say) const;
  std::string tour_says() const;
  std::vector<Deed> deeds_of_tour();
  bool tour_hears(const std::vector<Stroke>& strokes, int place);
  void draw_tour();
  // ---- what an agent calls the person for (alerts_here.cpp) ----
  static constexpr auto waits_long = std::chrono::minutes(3); ///< then it stands first in Decisions as well
  std::vector<Alert> _alerts_all, _alerts; ///< for this person and not seen yet; and those of them that they want to see as alerts
  std::set<std::int64_t> _alerts_seen, _alerts_unsaid; ///< here; and those of which the session does not know it yet
  std::string _alerts_whose;
  bool _alerts_old = true, _alerts_known = false;
  std::uint64_t _alerts_ask = 0;
  std::chrono::steady_clock::time_point _alert_shown{}, _steps_looked{};
  Pulse _pulse;
  double _pulse_is = 1;
  std::int64_t _pulses = 0, _steps = 0; ///< for a check: how often it was another red, and how many steps were taken
  std::pair<std::int64_t, double> _steps_said{};
  void look_at_alerts();
  void alerts_heard(const Arrival& a, const Asked& asked);
  void settle_alerts();
  void tell_away();
  void show_alert(std::int64_t n = 0); ///< 0: the first of them
  void saw_letter(std::int64_t n);
  AlertButton::Shows alert_shows();
  void look_at_pulse(std::chrono::steady_clock::time_point now);
  // ---- the talk between the person and who asks ----
  struct Given { ///< said just now, and to be taken back for some seconds
    Question q;
    std::string words;
    bool back = false; ///< it takes an answer back
    bool says = false, instead = false; ///< `instead`: of the answer that went before and was not heard yet
    std::string own, talk; ///< the person's own words, for the line that they come back to
    std::chrono::steady_clock::time_point until{};
  };
  struct Talk { ///< a question with all that its answers raised, as it stands now
    std::string id;
    std::vector<const Question*> all;
    const Question* now = nullptr; ///< the one that it is about
    Turn turn = Turn::Nobodys;
    bool open = false;      ///< something in it is not answered yet, whoever's turn it is
    std::int64_t last = 0;  ///< when something was said
    int size = 0;           ///< how much was
    bool last_mine = false;
  };
  struct Own { ///< words that are not entered yet
    std::string text;
    std::optional<Question> of; ///< what they are to, from their first letter on
    bool caught = false;        ///< they were typed where letters are keys: the first Enter does not send them
  };
  std::vector<Talk> talks() const;
  Turn turn_of(const Question& q) const;
  bool is_open(const Question& q) const;
  std::string answer_to(const Question& q) const; ///< the person's, as it stands; empty: none does
  std::vector<const Sent*> unheard(const Question& q) const;
  const Question* question(const std::string& id) const;
  PageRow talk_row(const Talk& t, int place, bool chosen);
  void open_talk(PageRow& r, const Talk& t, int place);
  OwnLine own_line(const Talk& t, int place);
  bool only_says(const Question& q, const std::string& words, int place) const;
  void saw_talks();
  bool changes(const Question& q, int place) const; ///< another answer to it is about to be given there
  void give(const Question& q, const std::string& words, bool says, const std::string& own, const std::string& talk, int place, bool back = false);
  void send_answers(bool at_once);
  void keep_sent(const Given& g);
  void look_at_sent(); ///< which of them were heard
  void post_next();    ///< the first of them that did not go as a letter yet
  bool words_go() const; ///< something of the person's is on its way, and will not wait for long
  void begin_line(const std::string& line);
  void wake(const std::vector<std::string>& names);
  // ---- the desk, and what it hands to the prompt (desk_door.hpp) ----
  struct Desk { ///< what `desk` starts, and who else can write there; looked at once in a second
    Found found;
    std::string beware, note, rights;
    std::chrono::steady_clock::time_point looked{};
  };
  const Desk& the_desk();
  int desk_tab() const; ///< the one that runs, or -1
  void open_desk(const Resolved& r);
  void to_desk_or_back();
  void desk_again(); ///< it was open before `restart`
  /// Once the desk has closed, as by its own key: it is asked to, and has a moment for what is on its way. One that does not
  /// is named and `then` is not done; or, `anyway`, it is ended.
  void without_desk(const char* word, bool anyway, std::function<void()> then);
  void look_at_closing();
  void look_at_door();
  /// A line that did not come from the keyboard here, onto the prompt. What stands there comes back after it.
  struct Stands {
    std::string id;   ///< the desk's word for it; empty: it is the person's own
    std::string from; ///< whose words it is, as the desk says
    std::string put;  ///< as it came
  };
  /// `by_hand`: the person clicked for it, so it is their own, and Ctrl+Z has back what stood there.
  void put(const std::string& line, Stands what, bool by_hand = false);
  void put_back(); ///< what stood there before
  void let_go(const char* what); ///< the desk is told what became of its line, and it is the person's own from here on
  void tell_desk(const std::string& id, const char* is, const std::string& why = {});
  // ---- what is named in somebody's words, and can be clicked (things.hpp, clicks.cpp) ----
  void set_up_hands();
  void no_card();
  void look_at_things();
  std::vector<ThingCard::Row> about(const Hands::Pointed& p);
  Resolved resolved_for(const std::string& line);
  void put_by_hand(const std::string& line, const std::string& from, std::vector<std::string> rest);
  void show_file(const std::string& path);
  void open_outside(const std::string& path, bool in_its_folder);
  std::vector<MenuRow> menu_of(const Thing& t, const std::string& from);
  // ---- a block of lines, on a card over the rest ----
  struct BlockCard {
    std::vector<Step> steps;
    std::string from; ///< whose words they are
    zen::Layout* box = nullptr;
    PlaceView* view = nullptr;
    bool laid = false, seen = false; ///< `seen`: to its end
    int at = 0, at_front = -1;       ///< where the keys were
    std::chrono::steady_clock::time_point since{};
  };
  std::optional<BlockCard> _block;
  void see_block(const Thing& t, const std::string& from);
  void leave_block();
  void look_at_block();
  void run_block();
  void take_step(std::size_t n);
  void block_hears(const std::vector<Stroke>& strokes);
  void put_steps(const Thing& t, const std::string& from);
  static std::string about_shell(const std::string& line);
  void run_as_shown(const std::string& line, const Resolved& shown);
  void remember(const std::string& typed); ///< for Up, and for the next time
  /// Rows of commands that belong together: the next comes once the one before it has ended well.
  struct Chain {
    std::string from, now;         ///< `now`: the one that stands on the line, or was done last
    std::vector<std::string> rest;
    int many = 0;
    bool by_itself = false;        ///< each is done without being entered: the person saw them all, and said so
    bool next = false;             ///< one is to come onto the line
    std::string waits_for;         ///< the label of its answer
    const Pane* pane = nullptr;    ///< or the program that it runs
    const Pane* shell = nullptr;   ///< the one that its steps for a shell go to
    bool in_shell = false;         ///< and some of them are at it there now
    bool for_kit = false;          ///< or what the kit does for it
    bool under_way() const { return !waits_for.empty() || pane || in_shell || for_kit; }
  };
  void look_at_chain();
  void chain_is_under_way(const Resolved& r);
  void chain_hears(const std::string& label, bool good);
  void chain_goes_on(bool good);
  void chain_ends(bool good);
  bool chain_let_go();
  // ---- lines for a shell, the desk's or one's own: typed there, and entered by the person ----
  struct ForShell {
    std::string id, from, odd; ///< no id: it is none of the desk's
    bool enters = false;       ///< the person said "run it": it is entered once it stands there as it was sent
    /// All of them were seen, and run with one press: each once the one before ended well, and after one that did not none. One of them
    /// may have several rows: these are typed one after the other, as the shell asks for more.
    bool whole = false, of_chain = false; ///< `of_chain`: words of WeaverOS's may come after it
    std::size_t row = 0;
    std::uint64_t prompts = 0; ///< how often the shell had come to its prompt when the last Enter went
    std::uint64_t entered = 0; ///< and in which row that was, of all that it ever had: what comes under it is what came of it
    std::vector<std::string> lines;
    std::size_t at = 0; ///< which of them it is about now
    enum class Is {
      Coming, ///< the shell is not at its prompt yet
      Typed,  ///< and is not to be read there yet
      Stands,
      More,   ///< one of its rows was entered, and the shell asks for the next
      Runs    ///< the one before was entered, and this one comes at the next prompt; or, `whole`, this one runs
    } is = Is::Coming;
    std::chrono::steady_clock::time_point since{}, still{}; ///< so for how long; and the screen
    std::uint64_t seen = 0;
    bool touched = false, as_sent = true;
  };
  void for_shell(const Handed& h);
  void to_shell(const std::vector<std::string>& lines, const std::string& from, bool enters = false); ///< no lines: only a shell
  void run_in_shell(std::vector<std::string> steps, const std::string& from, bool of_chain);
  void into_shell(std::optional<ForShell> l, const std::filesystem::path& in);
  void look_at_lines(Tab& tab);
  void look_at_steps(Tab& tab);
  void steps_end(Tab& tab, bool good, const std::string& why = {});
  void leave_shell(Tab& tab); ///< it stands at its prompt with nothing typed: `exit`, and its tab goes with it
  static std::string nth_row(const std::string& line, std::size_t row, bool* last = nullptr);
  void shell_hears(Tab& tab, const std::vector<Stroke>& strokes);
  void tell_of(const ForShell& l, const char* is, const std::string& why = {});
  void lines_gone(Tab& tab); ///< none of them comes to anything any more
  /// Whether it stands at its prompt with nothing behind that, and in which folder, where that can be told.
  static bool at_prompt(const Tab& tab, std::string* folder = nullptr);
  std::string foot(const Tab& tab, bool* look) const; ///< the row under it, while it has lines
  std::string foot_of_shell(const Tab& tab) const;    ///< and while it has none
  // ---- a newer terminal in this one's place (again.hpp) ----
  bool newer_is_built() const;
  void begin_again();            ///< once nothing is under way
  void look_at_next();
  Carried carried();
  void take_over(const Carried& from);
  bool waits_for_the_one_before(); ///< while it does, nothing is to be done here
  void look_at_arrivals();
  void look_at_errands();
  void ask_by_itself();
  /// Into the person's own log: what they typed, what came of it, and letters to them.
  void keep_own(std::string words);
  void put_down_own();
  /// What came into the log that is followed.
  void follow_on();
  void run_kit(const std::string& what, const std::vector<std::string>& args);
  void begin_errand(const std::string& what, const std::filesystem::path& program, const std::vector<std::string>& args);
  /// After what the kit is doing now.
  void then_kit(const std::string& what, std::vector<std::string> args);
  void set_name(const std::string& name);
  void ended(const Arrival& a, const Asked& asked);
  Resolved resolved() { return resolved(_text); }
  Resolved resolved(const std::string& text);
  Around around(const std::string& text = {});
  void look_at_wants();
  void say(Said::By by, std::string who, std::string words);
  void put_right();
  void complete();
  void older(int by);
  void write_told();

  Settings _settings;
  living::Options _options;
  std::filesystem::file_time_type _options_stamp{}, _options_next{}; ///< read; and seen, but it may be half written yet
  std::string _hotkey; ///< that is asked of the system
  int _letters = 16; ///< as they are now
  bool _full_set = false;     ///< as the file had it when it was looked at last
  std::string _screen_set = "mouse";
  bool _full = false;         ///< over a whole screen, for now
  struct Turns {
    bool full = false;
    zen::Vector2 from; ///< the size that the window had
    int steps = 0;
  };
  /// The window is on its way from the one to the other. Until it is there the old picture stands: the places of the one in the
  /// size of the other would be seen for as long as a step takes.
  std::optional<Turns> _turns;
  std::string _on_screen;     ///< by its number, when a key brought it there
  std::optional<std::chrono::steady_clock::time_point> _letters_since; ///< they are other than the file has them, and it is not said yet
  Aliases _aliases;
  Keys _keys;
  OnPath _on_path;
  std::vector<Stroke> _left; ///< keys of the window that came in one step with another, for the next
  std::filesystem::file_time_type _keys_stamp{};
  std::unique_ptr<Panel> _panel;
  Away _away; ///< before the link and the beat, whose threads have it
  std::shared_ptr<Link> _link;
  std::string _text, _drafted;
  LineEditor* _line = nullptr;
  Stands _stands;                                       ///< what is on the line
  std::vector<std::pair<std::string, Stands>> _under;   ///< and what was before, the last of them first to come back
  Stands _drafted_is;                                   ///< of `_drafted`
  std::chrono::steady_clock::time_point _put{};         ///< when something was last put there
  std::chrono::steady_clock::time_point _desk_heard{};  ///< when the person last did something in the desk
  Desk _desk;
  struct Closing {
    std::string word;
    bool anyway = false;
    std::function<void()> then;
    std::chrono::steady_clock::time_point until{};
  };
  std::optional<Closing> _closing;
  bool _desk_again = false;
  const Pane* _before_desk = nullptr;                   ///< where Ctrl+Shift+D goes back to; null: You
  Scrollback* _back = nullptr;
  Hands _hands;
  std::string _colors_set; ///< what the person's file said of it the last time
  std::string _tried; ///< the theme that was put on by hand; empty: the one of the person's file
  std::vector<std::filesystem::path> _theme_files;
  std::string _theme_stamps, _theme_next; ///< of its files, and of their folder
  std::vector<std::string> _theme_said; ///< what was wrong in it, and in which
  std::string _theme_said_of;
  std::unique_ptr<Looks> _looks;
  std::uint64_t _looks_were = 0;
  std::optional<Chain> _chain;
  bool _typed_since = false;   ///< on the line, since something was entered
  std::string _let_in; ///< by `add`, the last
  bool _errand_failed = false;
  Places* _places = nullptr;
  zen::Layout* _you = nullptr;
  YouTitle* _you_title = nullptr;
  zen::Rectangle _you_all; ///< and all of its place, with the title
  zen::Layout* _desk_bar = nullptr;
  std::string _desk_bar_is;
  InFront _in_front;
  int _you_signs_of = 0; ///< the place whose signs those are
  zen::Layout* _where = nullptr; ///< in it: where one types
  zen::Rectangle _you_box; ///< where that stands in the window
  std::array<Arranged, 2> _arranged; ///< the strip's, and the whole screen's
  std::map<int, OwnWindow> _beside; ///< the strip's from 102 on
  std::vector<std::map<int, OwnWindow>::node_type> _shut; ///< until this step is over
  struct AppWindow {
    std::string piece, title;
    std::uintptr_t number = 0; ///< as the system has it; 0 where there is none
    bool away = false;
  };
  std::vector<AppWindow> _app_windows; ///< in the order in which they were opened, as the session last said
  std::uint64_t _app_windows_ask = 0;
  int _app_windows_news = -1;
  double _app_windows_since = 0;
  std::vector<std::pair<std::string, std::string>> _drives; ///< an application and what is to be done with it, in the next step
  std::string _brings; ///< it was asked for, and may be there already, under something else
  std::vector<ScreenIs> _screens;
  std::chrono::steady_clock::time_point _screens_looked{};
  bool _windows_old = true;
  int _asked_at = 0; ///< the place in a window of its own where F1 was pressed
  int _window_refused = 0;
  std::map<int, WindowRow> _window_stood; ///< where each place's window was before it came home
  Grasp* _grasp = nullptr;
  Palette* _palette = nullptr;
  std::string _palette_is;
  std::vector<std::pair<ColourRow*, std::size_t>> _palette_rows; ///< and which of `made` each is
  std::vector<Swatch*> _palette_swatches;
  std::vector<Choice*> _palette_choices;
  zen::Vector2 _palette_hand; ///< where the mouse was as it was put there
  zen::Rectangle _palette_at; ///< where it was put; it stays there for as long as that is as good as any
  int _themes_worn = 0;
  Look _look_plain;
  struct OwnLook {
    std::string of;
    Look plain, worn;
  };
  std::map<int, OwnLook> _own_looks;
  std::vector<Arrangement::Line> _lines; ///< as they stand in the window now
  std::vector<Hold*> _grips;             ///< one for each
  zen::Rectangle _all_places;            ///< where all of them stand
  struct Drag {
    Hold* by = nullptr;
    int line = -1;
    zen::Vector2 from; ///< where the button went down: each movement is worked out from there
    double off = 0;    ///< of the mouse in the line, then
    Arrangement was;
    bool goes = false; ///< it is no click any more
    std::optional<Stop> met; ///< where it came to rest
    bool parted = false;     ///< it was one with another, and goes by itself now
    int place = 0;           ///< no line, but a place, by its title
    std::string what;        ///< or something new, that is put in
    std::optional<Arrangement::Drop> drop; ///< where it would come to when it is let go now
  };
  std::optional<Drag> _drag;
  int _keys_at = 0; ///< the place that had them before the mouse went down
  bool _wrote = false; ///< and it was one's own line in it
  std::vector<Arrangement::Put> _puts; ///< as they stand in the window now
  std::vector<Hold*> _titles;          ///< what each of them is taken by
  std::optional<Editing> _edit;
  double _in_by = 0;                   ///< how far the window is drawn in, from 0 to 1
  zen::Layout* _edit_bar = nullptr;
  std::string _edit_is;                ///< the bar, as it was made last
  std::string _notice;
  std::chrono::steady_clock::time_point _noticed{};
  std::map<int, InPlace> _in; ///< after the windows, as their parts are in these
  bool _pages_old = true;
  void look_at_rest(std::chrono::steady_clock::time_point now);
  std::chrono::steady_clock::time_point _stepped{}, _stirred{}, _mouse_stirred{}; ///< the last: only the mouse
  /// While nothing happens the window rests, and looks around now and then for what comes by no event, such as a file that
  /// somebody saved. Each look takes half a second, in which it is as awake as ever.
  struct Beat {
    std::atomic<bool> beats = false;
    std::mutex m; // the two below
    std::vector<std::filesystem::path> files; ///< of a theme of the person's own: they are looked at meanwhile, as whoever saves one has their editor in front
    std::string stamps;
    std::condition_variable_any over;
    std::jthread thread;
  };
  std::unique_ptr<Beat> _beat;
  int _alone = 0; ///< the place that has all the room for now, or none
  double _sources = 9, _paged = 9;
  Outbox _outbox;
  OutboxWatch _watch{[w = waker()] { w.wake(); }};
  std::vector<Given> _given;
  std::vector<Sent> _sent;          ///< the oldest first, each until it is heard
  std::map<std::string, Own> _own;  ///< by the talk's name
  std::map<std::string, int> _talks_seen; ///< how much of each was there when the person looked last
  bool _talks_known = false;
  std::uint64_t _post_ask = 0;
  Sent _posting;
  std::string _post_wrong; ///< why a letter did not go
  std::chrono::steady_clock::time_point _post_again{};
  std::optional<loom::Value> _status;
  struct Somebody {
    std::string name, kind, held;
    bool here = false;
  };
  std::vector<Somebody> _people;
  struct Letter {
    std::int64_t n = 0;
    std::string from, to, about, text;
    std::int64_t at = 0;
    std::string when;
  };
  std::deque<Letter> _mail;
  std::int64_t _mail_next = 0, _mail_seen = -1;
  std::uint64_t _status_ask = 0, _people_ask = 0, _mail_ask = 0;
  int _status_since = 9, _people_since = 9, _mail_since = 9;
  Resolved _row;          ///< what the row shows, and what Enter does
  bool _changed = false;  ///< it is not what it was, though the line is: Enter is only "I saw"
  int _updates = 0; ///< the first few alone
  double _larger = 1; ///< than usual, all that is drawn here
  bool _whole = false;    ///< the row is shown whole, however long
  std::vector<std::string> _offers;
  std::map<std::uint64_t, Asked> _asked;
  std::map<std::string, loom::Value> _answers;
  std::deque<std::string> _labels, _history;
  std::size_t _in_history = 0;
  int _next_label = 0;
  std::vector<std::unique_ptr<Errand>> _errands;
  std::string _under_way; ///< how far the one is that says so
  struct Tab {
    std::unique_ptr<Door> door; ///< the desk's alone
    std::unique_ptr<Pane> pane;
    double age = 0;
    bool shown = false; ///< it has been in front: one that says something and ends at once never is
    bool shell = false; ///< opened for a line of the desk's
    std::string prompt; ///< what stood before the first of them
    std::optional<ForShell> lines;
    std::string verdict;  ///< what went wrong in it, until the person goes on there
    bool leaves = false;  ///< it was told to end
    bool for_it = false;  ///< opened for what was clicked: it goes by itself once that has ended well
    std::optional<std::chrono::steady_clock::time_point> done{}; ///< since when that is so
  };
  std::vector<Tab> _tabs;
  int _front = -1;
  zen::Layout* _head = nullptr;
  zen::Layout* _bar = nullptr; ///< in it, at its end
  std::string _bar_is;
  static constexpr double head_between = 18; ///< from one part of that row to the next
  bool _standing_fits = true; ///< beside all else that the row at the top has
  std::string standing() const { return _stood.connected ? _stood.name + "  \xc2\xb7  connected" : _settings.name + "  \xc2\xb7  " + _stood.words; }
  std::filesystem::file_time_type _own_stamp{};
  bool _newer_said = false;
  void look_at_keeper();
  int _unkept = 0;       ///< looks in a row in which the session was there, and nobody to start it again when it ends
  bool _again = false;          ///< asked for: it is begun as soon as the errands are done
  std::unique_ptr<Next> _next;
  std::unique_ptr<Before> _before;
  std::pair<std::int64_t, std::int64_t> _at{0, 0}; ///< where that one was
  Standing _stood;
  There _there;
  std::size_t _waiting = 0;
  double _looked = 1, _by_itself = 9, _followed = 0;
  struct Following {
    std::string of;
    std::int64_t next = 0;
  };
  std::optional<Following> _follow;
  std::chrono::steady_clock::time_point _follow_looked{};
  std::deque<std::string> _own_waiting; ///< for that log, until the session is there and has said its shape
  bool _own_refused = false; ///< said once: this person's own log is not kept
  std::uint64_t _letters_ask = 0, _approvals_ask = 0, _follow_ask = 0;
  std::uint64_t _listens = 0;   ///< the session that was asked to say when a letter comes, by its number
  bool _letter_came = false;    ///< it said so, and the letter was not asked for yet
  std::map<std::filesystem::path, std::filesystem::file_time_type> _stamps;
  bool _welcome = false; ///< the first questions are still to be asked
  bool _new = false, _shelf = false; ///< they were answered; and what one can have is to be shown next
  std::string _wants;     ///< a line that waits for the session
  std::string _goes_for;  ///< when this one opens, the terminal makes room
  std::string _why_not;   ///< it did not
  bool _room = false;     ///< it did: this is to be put away
  Reader _reader;
  std::uint64_t _reader_ask = 0;
  std::vector<std::pair<std::string, std::string>> _awaited; ///< what waits for the person since they loaded it: its answer's label, and its name
  int _who_fell = 0; ///< how often it is still asked what brought the session before this one down: it says so while it brings back what was loaded
  std::int64_t _fell_since = 0;
  bool _told_no_python = false;
  bool _told_where = false; ///< that an answer comes up here
  struct Todo {
    std::string what;
    std::vector<std::string> args;
  };
  std::deque<Todo> _todo; ///< the kit's, one after the other
  std::vector<std::string> _quietly; ///< what one said that nobody typed
  std::string _told;
};

} // namespace terminal
