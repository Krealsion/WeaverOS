#pragma once

// What a guest says to the living session, and what the session answers. Every ask goes to the
// role `living.desk`; every answer is one of these, or `zen.Result` with words, or `zen.Refused`
// with the reason. A guest's own host knows these shapes by booting `living-words`, a weave that
// declares them all and does nothing else.

#include <zengine/messages.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace living {

inline constexpr const char* desk_role = "living.desk";

namespace msg {

/// Load a piece: a zengine game built as a weave library (`zen_add_game`'s `<name>-code`), shown in
/// a window of its own. The session loads a copy, so the build is free to write the next one.
struct Load {
  std::string name;   ///< the piece's name in the session; one piece per name
  std::string path;   ///< the library as it is built
  std::string assets; ///< the folder its files are in; empty: `assets` beside the library
  bool watch = false; ///< reload by itself whenever the library at `path` changes, and read its files again when they do
  ZENGINE_SHAPE(Load, "living.Load", 1, ZEN_FIELDS(name, path, assets, watch));
};

/// Put new code under a running piece; what it keeps goes on. An empty path takes the file it was
/// loaded from again.
struct Reload {
  std::string name, path;
  ZENGINE_SHAPE(Reload, "living.Reload", 1, ZEN_FIELDS(name, path));
};

/// Take a piece out, its state put down first so that a later load can pick it up.
struct Unload {
  std::string name;
  ZENGINE_SHAPE(Unload, "living.Unload", 1, ZEN_FIELDS(name));
};

/// Load a weave with no window at the role it names: a service the pieces ask by message, such as
/// the agenda at `living.agenda`. It is remembered and brought back after a restart before the
/// pieces, and what it keeps is put down and picked up as a piece's is (`core/held`). `Reload` and
/// `watch` work for it by its name as for a piece.
struct LoadWeave {
  std::string name; ///< its name in the session; one weave or piece per name
  std::string path; ///< the library as it is built
  std::string role; ///< where the pieces reach it, such as "living.agenda"
  bool watch = false;
  ZENGINE_SHAPE(LoadWeave, "living.LoadWeave", 1, ZEN_FIELDS(name, path, role, watch));
};

/// Take a weave out, what it keeps put down first, so that a later load of that name picks it up.
struct UnloadWeave {
  std::string name;
  ZENGINE_SHAPE(UnloadWeave, "living.UnloadWeave", 1, ZEN_FIELDS(name));
};

/// What the player does to a piece, each as `--do` says it without the time: `press:Space`,
/// `hold:Left`, `release:Left`, `type:words`, `click:words on the screen`, `click:x,y`,
/// `move:x,y`, `down:x,y` and `up:x,y` (the mouse; together, a drag), `wheel:1`. Answered with the
/// step at which the piece sees them.
struct Do {
  std::string piece;
  std::vector<std::string> doing;
  ZENGINE_SHAPE(Do, "living.Do", 1, ZEN_FIELDS(piece, doing));
};

/// The step at which what was done reaches the piece; a picture whose step is at least this one
/// shows what came of it.
struct Done {
  std::string piece;
  std::int64_t step = 0;
  ZENGINE_SHAPE(Done, "living.Done", 1, ZEN_FIELDS(piece, step));
};

/// "pause", "play", "again" (start the piece over), "show" (bring its window back), "put-away" (its window goes out of sight, as by
/// its cross, and it rests until then) or "step".
struct Drive {
  std::string piece, what;
  ZENGINE_SHAPE(Drive, "living.Drive", 1, ZEN_FIELDS(piece, what));
};

/// Take a picture of a piece's window as it is now.
struct TakePicture {
  std::string piece;
  ZENGINE_SHAPE(TakePicture, "living.TakePicture", 1, ZEN_FIELDS(piece));
};

/// Where the picture was written, as PNG, and which step of the piece it shows.
struct Pictured {
  std::string piece, file;
  std::int64_t step = 0, width = 0, height = 0;
  ZENGINE_SHAPE(Pictured, "living.Pictured", 1, ZEN_FIELDS(piece, file, step, width, height));
};

/// Read the words on a piece's window.
struct Read {
  std::string piece;
  ZENGINE_SHAPE(Read, "living.Read", 1, ZEN_FIELDS(piece));
};

/// One run of words, and where it is in the piece's own pixels.
struct Word {
  std::string text;
  double x = 0, y = 0, width = 0, height = 0;
  ZENGINE_SHAPE(Word, "living.Word", 1, ZEN_FIELDS(text, x, y, width, height));
};

struct Words {
  std::string piece;
  std::int64_t step = 0;
  std::vector<Word> words;
  ZENGINE_SHAPE(Words, "living.Words", 1, ZEN_FIELDS(piece, step, words));
};

/// What was said since note `since`: by a piece (its notes, what it threw, a build or load that
/// failed) or, with no piece, by the session itself.
struct ReadNotes {
  std::string piece; ///< empty: every piece's and the session's
  std::int64_t since = 0;
  ZENGINE_SHAPE(ReadNotes, "living.ReadNotes", 1, ZEN_FIELDS(piece, since));
};

/// Which windows the pieces have. Which lies over which is the system's to say, and whoever shows them on a desk asks that.
struct LookWindows {
  ZENGINE_SHAPE(LookWindows, "living.LookWindows", 1);
};
struct Window {
  std::string piece, title;
  std::int64_t number = 0; ///< as Windows counts them; 0 where there is none, or it has no number
  bool away = false;       ///< it was put away or minimised, by itself
  ZENGINE_SHAPE(Window, "living.Window", 1, ZEN_FIELDS(piece, title, number, away));
};
struct Windows {
  std::vector<Window> all; ///< in the order in which they were opened
  ZENGINE_SHAPE(Windows, "living.Windows", 1, ZEN_FIELDS(all));
};

struct Note {
  std::int64_t n = 0;
  std::string piece, words, at; ///< `at` is the session's local time
  bool trouble = false;
  ZENGINE_SHAPE(Note, "living.Note", 1, ZEN_FIELDS(n, piece, words, at, trouble));
};

struct Notes {
  std::int64_t next = 0; ///< ask again with this as `since` for what is newer
  std::vector<Note> notes;
  ZENGINE_SHAPE(Notes, "living.Notes", 1, ZEN_FIELDS(next, notes));
};

struct AskStatus {
  ZENGINE_SHAPE(AskStatus, "living.AskStatus", 1);
};

struct PieceStatus {
  std::string name, owner, file, assets;
  std::int64_t step = 0;
  bool paused = false, rests = false, watched = false, shown = true;
  std::string trouble; ///< the last thing that went wrong with it, while it stands
  ZENGINE_SHAPE(PieceStatus, "living.PieceStatus", 1,
                ZEN_FIELDS(name, owner, file, assets, step, paused, rests, watched, shown, trouble));
};

struct Status {
  std::string home, started, loom;
  std::int64_t pid = 0;
  bool developer = false;
  std::vector<PieceStatus> pieces;
  std::vector<std::string> guests; ///< those connected now
  std::vector<std::string> weaves; ///< each weave with no window: "agenda at agenda.store, ada's, watched"
  ZENGINE_SHAPE(Status, "living.Status", 2, ZEN_FIELDS(home, started, loom, pid, developer, pieces, guests, weaves));
};

/// End the session: every piece's state is put down, and the keeper starts it again. Say why; it is
/// written down, and a restart costs everyone working in it.
struct Shutdown {
  std::string why;
  ZENGINE_SHAPE(Shutdown, "living.Shutdown", 1, ZEN_FIELDS(why));
};

/// Who is here: guests, pieces and weaves, or the one of this name. Answered by Someones.
struct Who {
  std::string name;
  ZENGINE_SHAPE(Who, "living.Who", 1, ZEN_FIELDS(name));
};
struct Someone {
  std::string name, kind; ///< "person", "agent", "piece", "weave at <role>"
  std::string owner, build, file;
  std::string says;       ///< what it may say on the bus
  std::string held;       ///< by whom and why, when it is
  bool here = false;
  ZENGINE_SHAPE(Someone, "living.Someone", 1, ZEN_FIELDS(name, kind, owner, build, file, says, held, here));
};
struct Someones {
  std::vector<Someone> all;
  std::string words;
  ZENGINE_SHAPE(Someones, "living.Someones", 1, ZEN_FIELDS(all, words));
};

/// Hold an agent, or "all": its connections are closed and it is turned away until the hold is lifted.
/// Only a person of the session may. Answered with what was under way.
struct Hold {
  std::string name, why;
  ZENGINE_SHAPE(Hold, "living.Hold", 1, ZEN_FIELDS(name, why));
};
/// Lift a hold, or take back a denial. Where there is root that is root's, so this is refused, and says how. Where there
/// is none, on Linux until now, a person of the session asks it and it is answered in the session's dialog.
struct Lift {
  std::string name;
  ZENGINE_SHAPE(Lift, "living.Lift", 1, ZEN_FIELDS(name));
};

/// Whether the dialog takes what a program presses in it: `how` empty says how that stands. `allow` is a person's word that
/// they have seen the dialog's warning about it, and `refuse` takes that back. On Linux under X11, where a program's press can
/// be told from a hand's.
struct Presses {
  std::string how;
  ZENGINE_SHAPE(Presses, "living.Presses", 1, ZEN_FIELDS(how));
};

/// Make a way into root for the person who asks (session/root.cpp): a pipe, which is there for two
/// minutes, and which only a window that Windows' own prompt let through gets in by. Nobody who is no
/// person of the session is given one.
struct OpenRoot {
  ZENGINE_SHAPE(OpenRoot, "living.OpenRoot", 1);
};
struct RootOpens {
  std::string pipe;
  std::string letters; ///< four, which root's window shows too: one that shows others is not this
  std::int64_t process = 0; ///< the session's, whose pipe it has to be
  ZENGINE_SHAPE(RootOpens, "living.RootOpens", 1, ZEN_FIELDS(pipe, letters, process));
};

/// Give way to a new session core in this same process: what every piece and weave keeps is put
/// down, the core at `core` (a `living-core` library) is loaded in this one's place, and each of
/// them comes back in it with what it kept, as after a restart. Guests connect again. Say why.
struct HandOver {
  std::string why, core;
  ZENGINE_SHAPE(HandOver, "living.HandOver", 1, ZEN_FIELDS(why, core));
};

/// Put every piece's state down now, as a restart would.
struct Keep {
  ZENGINE_SHAPE(Keep, "living.Keep", 1);
};

// ---- applications (session/apps.cpp): what is put in once, and is called by its name from then on ----

/// Put in what somebody built: a .zip as `living_add_piece` makes one, unpacked into the session's home. A first one is
/// installed and opened once the person has allowed it; a newer one takes the place of the one there is then, and until
/// then that one goes on. Answered once it is unpacked, and runs or waits.
struct Take {
  std::string path;
  ZENGINE_SHAPE(Take, "living.Take", 1, ZEN_FIELDS(path));
};

/// Fetch an application from its place, which a list names (core/places), or an address on GitHub, which only a person says, and put
/// it in as Take does; or a newer one of what is here. No name: look whether there is a newer one of anything that is
/// here, and change nothing. Answered once it is here and runs or waits, or why it is not.
struct Get {
  std::string name;
  ZENGINE_SHAPE(Get, "living.Get", 1, ZEN_FIELDS(name));
};

/// To whoever said Get, before the answer, when that takes its time: what is on its way, and how far it is. And to whoever changed
/// something live, when it did not stand after all: `words` alone.
struct OnItsWay {
  std::string name, words;
  std::int64_t came = 0, of = 0; ///< bytes
  ZENGINE_SHAPE(OnItsWay, "living.OnItsWay", 1, ZEN_FIELDS(name, words, came, of));
};

/// Open what is installed: begin it, or show its window again. `Unload` closes it.
struct Launch {
  std::string name;
  ZENGINE_SHAPE(Launch, "living.Launch", 1, ZEN_FIELDS(name));
};

/// What an open application keeps, as it is now. The names and the kinds are anybody's to hear, and what stands in them a
/// person's: it may be more than its window shows. `seen`: as the last answer had it. While it still is so, the answer waits for
/// some twenty seconds until it is not, and is `same` then: so nobody has to ask again and again. No name: all that was
/// changed live, in any of them.
/// `colour`: of the frame that its window has while a person looks, "#f2b84b", as their own window has it; none: amber.
struct LookLive {
  std::string name, seen, colour;
  ZENGINE_SHAPE(LookLive, "living.LookLive", 1, ZEN_FIELDS(name, seen, colour));
};
/// `kind`: "whole number", "number", "yes or no", "words", "colour", and "list" or "group", which have others under them.
/// `fixed`: it cannot be changed here, and `why`. `by`: who changed it live, while that stands. What its maker said that it may
/// be: `names`, of a whole number counted from 0, or the words that fit; `low` and `high`, of a number.
struct LiveField {
  std::string path, name, kind, value;
  std::int64_t deep = 0;
  bool fixed = false;
  std::string why, by, low, high;
  std::vector<std::string> names;
  ZENGINE_SHAPE(LiveField, "living.LiveField", 1, ZEN_FIELDS(path, name, kind, value, deep, fixed, why, by, low, high, names));
};
/// One that was changed live, and neither taken back nor kept since. `state`: what is to be known of it, or nothing.
struct LiveChanged {
  std::int64_t n = 0;
  std::string name, path, was, now, by, at, state;
  ZENGINE_SHAPE(LiveChanged, "living.LiveChanged", 1, ZEN_FIELDS(n, name, path, was, now, by, at, state));
};
struct LiveFields {
  std::string name, seen;
  bool same = false, more = false, native = false;
  std::vector<LiveField> fields;
  std::vector<LiveChanged> changed;
  std::string words; ///< why there are none, or what is to be known of them
  ZENGINE_SHAPE(LiveFields, "living.LiveFields", 1, ZEN_FIELDS(name, seen, same, more, native, fields, changed, words));
};
/// One value of it is to be another: a message to the application, which may not take it. A person's to say.
struct ChangeLive {
  std::string name, path, to;
  bool sure = false; ///< without being told first that a native one may take the session down by it
  ZENGINE_SHAPE(ChangeLive, "living.ChangeLive", 1, ZEN_FIELDS(name, path, to, sure));
};
/// The last change of it, or the one with that number, is taken back; or it is `keep`, and the application's own from then on.
/// `sure`: also when it is another value by now than the one that was set.
struct EndLive {
  std::string name;
  std::int64_t n = 0;
  bool keep = false, sure = false, all = false; ///< `all` that was changed of it, the last first
  ZENGINE_SHAPE(EndLive, "living.EndLive", 1, ZEN_FIELDS(name, n, keep, sure, all));
};

/// An application that is a text: it has `assets/application.txt`, and one player plays it as it plays any other. LookText asks for
/// that text as the running one has it by now, or as its files have it when it is closed.
struct LookText {
  std::string name;
  ZENGINE_SHAPE(LookText, "living.LookText", 1, ZEN_FIELDS(name));
};
struct Text {
  std::string name, version, text;
  bool open = false, changed = false; ///< it runs; and by another text than its files have
  bool own = false;                   ///< the version is one that somebody made here
  std::string made_out_of;            ///< in its player's words, or empty: which text this one was made out of
  std::string why;                    ///< there is none, and what there is instead; everything else is empty then
  ZENGINE_SHAPE(Text, "living.Text", 1, ZEN_FIELDS(name, version, text, open, changed, own, made_out_of, why));
};
/// Its text is this now: of the one that runs, at once, with all that it has counted. Its files and its version stay as they are. One
/// that falls over a text has the one from before again, and that is the answer.
struct ChangeText {
  std::string name, text;
  ZENGINE_SHAPE(ChangeText, "living.ChangeText", 1, ZEN_FIELDS(name, text));
};
/// The text that it runs by becomes its next version, which takes the place of the one there is as by Take. `Back` returns.
struct KeepText {
  std::string name;
  ZENGINE_SHAPE(KeepText, "living.KeepText", 1, ZEN_FIELDS(name));
};

/// What can be set of an application, by its maker's own options.json: how it is meant to be, and not how far it has come. Each is among
/// the LiveFields too, at `path`, where it is seen as it is now and changed as any other. Answered by Settings.
struct LookSettings {
  std::string name;
  std::string what;  ///< one of them, or a group: `shown` is all about that
  bool open = false; ///< for a person: the file is made with a row for each, so that it can be written in
  ZENGINE_SHAPE(LookSettings, "living.LookSettings", 1, ZEN_FIELDS(name, what, open));
};
/// `kind`: yes-no, whole, number, choice, words or colour. `meant`: by its maker. `yours`: what counts, and `mine` where that is
/// another; both are for a person alone.
struct Setting {
  std::string path, name, group, kind, meant, yours, says;
  bool mine = false;
  ZENGINE_SHAPE(Setting, "living.Setting", 1, ZEN_FIELDS(path, name, group, kind, meant, yours, says, mine));
};
struct Settings {
  std::string name, file;    ///< `file`: where what is theirs stands
  std::string shown;         ///< all of it to be read, as `config` says WeaverOS's own; for a person
  std::vector<Setting> rows; ///< in the order in which its maker has them
  std::string words;         ///< why there are none, or what became of some as another version came
  ZENGINE_SHAPE(Settings, "living.Settings", 1, ZEN_FIELDS(name, file, shown, rows, words));
};

/// What is theirs of an application, or some of it, as a small file to be handed on: it says of what it is, and holds a row for each. `as`:
/// what it is called. `only`: these of it, with blanks between; empty: all.
struct GiveSettings {
  std::string name, as, only;
  ZENGINE_SHAPE(GiveSettings, "living.GiveSettings", 1, ZEN_FIELDS(name, as, only));
};
/// Such a file is laid on an application that runs: each row is a change as by a hand in `live`, held to what fits, and taken back as one.
struct LaySettings {
  std::string name, path;
  ZENGINE_SHAPE(LaySettings, "living.LaySettings", 1, ZEN_FIELDS(name, path));
};

/// Take the folder of an application that is worked on elsewhere while it runs, and tell whoever has to know where it is.
/// `to`: a whole path, a folder that is there being gone into, or "back". Without `now`, or when what would be done was not
/// shown to the same guest just before, nothing is done, and the answer says what would be. `now` is a person's to say.
struct Move {
  std::string name, to;
  bool now = false;
  ZENGINE_SHAPE(Move, "living.Move", 1, ZEN_FIELDS(name, to, now));
};

/// The version before runs again, with what is kept now, or with what it last kept itself where that lacks something that it goes by. `as_it_was`,
/// which is a person's to say: with what was kept when the newer one took its place. What was there until then is set aside (aside.cpp).
struct Back {
  std::string name;
  bool as_it_was = false;
  ZENGINE_SHAPE(Back, "living.Back", 1, ZEN_FIELDS(name, as_it_was));
};

/// Let an application out of its box, where it brought a build without one: the person is asked, in the session's own window. `back` puts it into
/// its box again, with what it keeps, and asks nothing. A person's word, both of them, and about the version that there is.
struct Trust {
  std::string name;
  bool back = false;
  ZENGINE_SHAPE(Trust, "living.Trust", 1, ZEN_FIELDS(name, back));
};

/// Take an application out, with what was decided about it. A person's word. One that keeps something is left alone, and
/// the answer says how much that is, until one of the two is said.
struct Drop {
  std::string name;
  bool keep = false, delete_kept = false;
  ZENGINE_SHAPE(Drop, "living.Drop", 1, ZEN_FIELDS(name, keep, delete_kept));
};

/// What is installed, and what runs without being so; or the one of this name. Answered by Apps.
struct LookApps {
  std::string name;
  ZENGINE_SHAPE(LookApps, "living.LookApps", 1, ZEN_FIELDS(name));
};
struct App {
  std::string name, version;          ///< "1.2", or "build 3fa92c11" of one that does not say
  std::string about, source;          ///< its maker's words
  std::string kind;                   ///< "boxed" or "native"; empty when that is not known
  std::string state;                  ///< "open", "put away", "paused", "stopped", "closed", "waits", "not running", "gone"
  std::string since;                  ///< of being open, or closed
  std::string trouble;
  std::int64_t keeps = 0;             ///< bytes
  bool installed = false;             ///< or it runs from the folder it was built in
  std::string by, at, from;           ///< who put it in, when, and out of which .zip
  std::string place;                  ///< where it was fetched: its page on GitHub. Empty when somebody gave the .zip
  std::string file;                   ///< its library
  std::string before, next;           ///< the version before; one that waits for the person
  ZENGINE_SHAPE(App, "living.App", 2, ZEN_FIELDS(name, version, about, source, kind, state, since, trouble, keeps, installed, by, at, from, place, file, before, next));
};
/// What a list names and is not here: `get` has it.
struct Offer {
  std::string name, title, is, kind, place;
  bool own = false; ///< a person added it
  ZENGINE_SHAPE(Offer, "living.Offer", 1, ZEN_FIELDS(name, title, is, kind, place, own));
};
struct Apps {
  std::vector<App> all;
  std::vector<Offer> to_be_had;
  std::string words; ///< the same as a person reads it
  ZENGINE_SHAPE(Apps, "living.Apps", 2, ZEN_FIELDS(all, to_be_had, words));
};

// ---- approvals: a guest asks and waits; only the person decides, in the session's own dialog ----
//
// Unless developer mode is on (`--developer`), a load, reload or new core the person has not
// decided on is held and the person asked; the guest is answered at once that it waits. None of
// these shapes carries a decision, and the desk takes none from a guest.

/// The requests waiting for the person, and the decisions kept. Answered by `zen.Result`.
struct LookApprovals {
  ZENGINE_SHAPE(LookApprovals, "living.LookApprovals", 1);
};

/// Ask that the person be shown "allow everything running now?", so that turning developer mode
/// off asks nothing about what runs already. Answered when the person answers, or refused when
/// they say not now; the asker cannot answer it.
struct AskSeed {
  std::string why;
  ZENGINE_SHAPE(AskSeed, "living.AskSeed", 1, ZEN_FIELDS(why));
};

/// Wait for the person's answer about the piece or weave `name` ("core" for a hand-over, "seed"
/// for the seed). Answered when they answer; at once with its decision when nothing waits.
struct AwaitApproval {
  std::string name;
  ZENGINE_SHAPE(AwaitApproval, "living.AwaitApproval", 1, ZEN_FIELDS(name));
};

} // namespace msg

/// The one lock over the shared session (merge, shared build, load into the session), held by the
/// session at `living.lock` (session/turns.cpp). Who holds it is told by who asked, as the session
/// knows its guests; only its holder gives it back; it frees itself when its time runs out, and,
/// taken `while_connected`, when no connection of its holder's has been seen for 15 s. It is kept
/// in `<home>/lock.json` and written down in `<home>/lock.log`, in `kit/lock.py`'s words, which
/// speaks to it while the session is up.
namespace turns {

inline constexpr const char* role = "living.lock";

/// Take the lock, or, held already by the asker, start its time again. `minutes`: 0 for 20, at
/// most 120. `take_over`: take one held by another that has no time of its own and is older than
/// 30 minutes (one taken by the file alone, while the session was down). Answered by Lock.
struct Take {
  std::string why;
  std::int64_t minutes = 0;
  bool while_connected = false, take_over = false;
  std::int64_t tag = 0;
  ZENGINE_SHAPE(Take, "living.lock.Take", 1,
                ZEN_FIELDS(why, minutes, while_connected, take_over, tag));
};

/// Give the lock back; only its holder can. Answered by Lock.
struct Give {
  std::int64_t tag = 0;
  ZENGINE_SHAPE(Give, "living.lock.Give", 1, ZEN_FIELDS(tag));
};

/// Who holds the lock. Answered by Lock.
struct Look {
  std::int64_t tag = 0;
  ZENGINE_SHAPE(Look, "living.lock.Look", 1, ZEN_FIELDS(tag));
};

/// The lock as it is after the ask: `ok` whether what was asked was done; `who` empty when free.
struct Lock {
  std::int64_t tag = 0;
  bool ok = false;
  std::string who, since, why, until, words;
  ZENGINE_SHAPE(Lock, "living.lock.Lock", 1, ZEN_FIELDS(tag, ok, who, since, why, until, words));
};

} // namespace turns
} // namespace living
