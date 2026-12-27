#pragma once

// Who may say what to the session. What is not everybody's stands here, a row each, and nowhere else: the desk's gate reads it before
// anything is done (session/gate.hpp), and what can only be asked on the way asks this table too. Each word that a guest can say
// stands in a row or in one of the two lists below; one that stands in neither does not compile.
//
// The table is read by kit/checks/persons.py as it is written, so a row keeps its form: one on two lines or more, each
// thing by its name.

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>

namespace living::who {

/// Who may. A person is a guest that the guests file calls one. Where it calls nobody that, as in a session of an agent's own, whoever
/// is there counts as one, but for what is a `named` person's.
enum class Who : std::uint8_t {
  person,               ///< a person; and where the guests file names none, everybody
  named,                ///< somebody whom the guests file calls a person, and nobody else
  this_account,         ///< everybody but who came by a pass, from another account of this PC
  this_account_or_person ///< the same, and a person also by a pass
};

/// When a row is about what was said: always, or by a test that session/gate.hpp has under this name.
enum class When : std::uint8_t {
  always,
  as_it_was,          ///< with what was kept back then
  now,                ///< and not only: what would be done
  an_address,         ///< and no name of the list
  elsewhere,          ///< a path on no disk of this PC
  no_library,         ///< a file that is none, or is not there
  it_changes,         ///< and does not only ask how it stands
  there_is_no_root,   ///< as on Linux; where there is one, it is root's
  the_core_that_runs, ///< and no other
  only_other_files,   ///< with code that is allowed
  refused_before,     ///< that build, by the person
  what_it_holds,      ///< and not only what there is
  the_last_place      ///< of those in which something can be put in at once
};

/// When it is asked: before anything is done; on the way, as it is known only then; or nobody is refused, and who is not
/// meant is given another answer.
enum class Asked : std::uint8_t { first, on_the_way, otherwise };

enum class Rule : std::uint8_t {
  drop, shut_down, change_live, end_live, give_settings, lay_settings, back_as_it_was, get_an_address, hold, open_root, lift, presses,
  load_elsewhere, reload_elsewhere, load_weave_elsewhere, hand_over_elsewhere, take_elsewhere,
  load_no_library, reload_no_library, load_weave_no_library, hand_over_no_library, move_from_another_account,
  trust, move_now, hand_over_to_itself, take_other_files, load_other_files, take_what_was_refused,
  look_live, look_settings, move_theirs, take_last_place, get_last_place, look_text, change_text, keep_text
};

struct Row {
  Rule rule;
  std::string_view word; ///< the message
  When when;
  Who who;
  Asked asked;
  std::string_view what;  ///< in a few words, for a page
  std::string_view words; ///< to who is refused; `{}` is what they named. Of `otherwise`: what the others are given
};

inline constexpr Row rows[] = {
    {Rule::drop, "living.Drop", When::always, Who::person, Asked::first,
     "take an application out",
     "only a person of this session takes an application out, since what it kept and what they decided about it are theirs. `close {}` closes it; ask them for the rest, with `post`"},
    {Rule::shut_down, "living.Shutdown", When::always, Who::person, Asked::first,
     "end the session",
     "only a person of this session ends it: a guest with \"person\": true in guests.json. Ask them, with `post`"},
    {Rule::change_live, "living.ChangeLive", When::always, Who::person, Asked::first,
     "change what an application keeps while it runs",
     "only a person changes what an application keeps while it runs. Write to them what you would change, and to what"},
    {Rule::end_live, "living.EndLive", When::always, Who::person, Asked::first,
     "take back such a change, or let it stand",
     "only a person takes back or keeps what was changed live"},
    {Rule::look_text, "living.LookText", When::always, Who::person, Asked::first,
     "be told the text that an application is made of, as it is by now",
     "only a person is told the text of '{}' as it is by now: they may have changed it, and that is theirs. What its maker wrote is in its .zip, as assets/application.txt"},
    {Rule::change_text, "living.ChangeText", When::always, Who::person, Asked::first,
     "change the text that an application is made of, while it runs",
     "only a person changes the text of an application. Write to them what you would change, and to what"},
    {Rule::keep_text, "living.KeepText", When::always, Who::person, Asked::first,
     "make the next version of an application out of its text",
     "only a person makes the next version of an application out of its text"},
    {Rule::give_settings, "living.GiveSettings", When::always, Who::person, Asked::first,
     "hand on what somebody set of an application",
     "only a person hands on what they set of an application"},
    {Rule::lay_settings, "living.LaySettings", When::always, Who::person, Asked::first,
     "lay such a file on an application",
     "only a person lays a file of settings on an application. Tell them where it is, with `post`"},
    {Rule::back_as_it_was, "living.Back", When::as_it_was, Who::person, Asked::first,
     "go back to an older version with what was kept back then",
     "--as-it-was puts what was done since then aside, so a person of this session says it. Ask them, with `post`; without it, `back` is anybody's"},
    {Rule::get_an_address, "living.Get", When::an_address, Who::person, Asked::first,
     "fetch an application by an address, and not by a name of the list",
     "a person of this session names an address that is not in the list, since one can carry words out. `apps` has what `get` takes by name; ask them for others, with `post`"},
    {Rule::hold, "living.Hold", When::always, Who::named, Asked::first,
     "hold an agent",
     "only a person of this session holds an agent: a guest with \"person\": true in guests.json"},
    {Rule::open_root, "living.OpenRoot", When::always, Who::named, Asked::first,
     "open root",
     "root is for a person of this session: a guest with \"person\": true in guests.json"},
    {Rule::lift, "living.Lift", When::there_is_no_root, Who::named, Asked::first,
     "lift a hold or a denial, where that is not root's",
     "only a person of this session lifts a hold or a denial: a guest with \"person\": true in guests.json"},
    {Rule::presses, "living.Presses", When::it_changes, Who::named, Asked::first,
     "say whether the dialog takes what a program presses in it",
     "only a person of this session says that: a guest with \"person\": true in guests.json"},

    {Rule::trust, "living.Trust", When::always, Who::named, Asked::first,
     "let an application out of its box, or put it back",
     "only a person of this session lets '{}' out of its box: a guest with \"person\": true in guests.json"},

    {Rule::load_elsewhere, "living.Load", When::elsewhere, Who::named, Asked::first,
     "name a path that is on no disk of this PC",
     "a path is on a disk of this PC, such as C:\\pieces\\counter.dll, and '{}' is not: only a person names another"},
    {Rule::reload_elsewhere, "living.Reload", When::elsewhere, Who::named, Asked::first,
     "name a path that is on no disk of this PC",
     "a path is on a disk of this PC, such as C:\\pieces\\counter.dll, and '{}' is not: only a person names another"},
    {Rule::load_weave_elsewhere, "living.LoadWeave", When::elsewhere, Who::named, Asked::first,
     "name a path that is on no disk of this PC",
     "a path is on a disk of this PC, such as C:\\pieces\\counter.dll, and '{}' is not: only a person names another"},
    {Rule::hand_over_elsewhere, "living.HandOver", When::elsewhere, Who::named, Asked::first,
     "name a path that is on no disk of this PC",
     "a path is on a disk of this PC, such as C:\\pieces\\counter.dll, and '{}' is not: only a person names another"},
    {Rule::take_elsewhere, "living.Take", When::elsewhere, Who::named, Asked::first,
     "name a path that is on no disk of this PC",
     "a path is on a disk of this PC, such as C:\\pieces\\counter.dll, and '{}' is not: only a person names another"},

    // Who comes from another account sees less of this PC than the session does, and is not told by it what is there.
    {Rule::load_no_library, "living.Load", When::no_library, Who::this_account, Asked::first,
     "be told of a file that it is there, and is no library",
     "there is no library at {} that can be loaded"},
    {Rule::reload_no_library, "living.Reload", When::no_library, Who::this_account, Asked::first,
     "be told of a file that it is there, and is no library",
     "there is no library at {} that can be loaded"},
    {Rule::load_weave_no_library, "living.LoadWeave", When::no_library, Who::this_account, Asked::first,
     "be told of a file that it is there, and is no library",
     "there is no library at {} that can be loaded"},
    {Rule::hand_over_no_library, "living.HandOver", When::no_library, Who::this_account, Asked::first,
     "be told of a file that it is there, and is no library",
     "there is no library at {} that can be loaded"},
    {Rule::move_from_another_account, "living.Move", When::always, Who::this_account_or_person, Asked::first,
     "ask what moving a folder would do",
     "where things are on this PC is not for a guest from another account to ask"},

    {Rule::move_now, "living.Move", When::now, Who::person, Asked::on_the_way,
     "move the folder of an application, and not only ask what that would do",
     "Nothing is done: that is a person's to say. They type it themselves, with `now` at its end"},
    {Rule::hand_over_to_itself, "living.HandOver", When::the_core_that_runs, Who::person, Asked::on_the_way,
     "begin the session anew with the core that runs",
     "that core runs already; to begin it anew is for a person of this session, who types `restart`"},
    {Rule::take_other_files, "living.Take", When::only_other_files, Who::person, Asked::on_the_way,
     "hand in a .zip with other files beside code that is allowed",
     "its code is the one '{}' has, and only its files are others: a person of this session has to `take` it, or `get` has it from where it is to be had"},
    {Rule::load_other_files, "living.Load", When::only_other_files, Who::person, Asked::on_the_way,
     "open an installed application with other files than its own",
     "'{}' is installed, and has the files that it came with. The person would not be asked about others, as its code is allowed: a person of this session loads it so, and `launch {}` opens it as it is"},
    {Rule::take_what_was_refused, "living.Take", When::refused_before, Who::person, Asked::on_the_way,
     "ask once more for a build that was refused",
     "the person said no to this build of '{}'. They can `take` it themselves, should they want it after all"},

    {Rule::look_live, "living.LookLive", When::what_it_holds, Who::person, Asked::otherwise,
     "see what stands in what an application keeps",
     "the names of what it keeps, and of which kind each is"},
    {Rule::look_settings, "living.LookSettings", When::what_it_holds, Who::person, Asked::otherwise,
     "see what somebody set of an application",
     "what can be set of it, and what its maker meant"},
    {Rule::move_theirs, "living.Move", When::what_it_holds, Who::person, Asked::otherwise,
     "see which rows of their own files name a folder",
     "that there are some"},
    {Rule::take_last_place, "living.Take", When::the_last_place, Who::person, Asked::otherwise,
     "put something in while three others are being put in",
     "that they ask again in a moment"},
    {Rule::get_last_place, "living.Get", When::the_last_place, Who::person, Asked::otherwise,
     "put something in while three others are being put in",
     "that they ask again in a moment"},
};

/// What everybody may say, and nothing of it is anybody's alone.
inline constexpr std::string_view anybodys[] = {
    // the desk
    "living.Unload", "living.UnloadWeave", "living.Do", "living.Drive", "living.TakePicture", "living.Read", "living.ReadNotes", "living.AskStatus", "living.Keep", "living.LookApprovals", "living.AskSeed",
    "living.AwaitApproval", "living.Who", "living.Launch", "living.LookApps", "living.LookWindows",
    // letters and alerts, which are told apart by who asks
    "living.mail.Post", "living.mail.Take", "living.mail.Unread", "living.mail.Hand", "living.mail.Taken", "living.mail.Listen", "living.mail.PostAlert", "living.mail.LookAlerts", "living.mail.SeeAlert",
    // the logs, of which each person says who reads theirs (core/log); the lock; and each one's own space
    "living.log.Look", "living.log.Show", "living.log.Write",
    "living.lock.Take", "living.lock.Give", "living.lock.Look",
    "living.store.Put", "living.store.Get", "living.store.Drop", "living.store.Keys",
};

/// The session's words to itself. No guest is let say one (session/speech.cpp).
inline constexpr std::string_view the_sessions[] = {"living.Stepped", "living.Answered", "living.LiveNews", "living.mail.Settle"};

/// What is root's, in root's own window, and no message at all; and the yes about a build is given in the session's dialog alone.
inline constexpr std::string_view of_root[] = {"allow", "revoke", "deny", "lift"};

consteval bool stands_in(auto& list, std::string_view word) { return std::ranges::find(list, word) != std::end(list); }
consteval bool has_a_row(std::string_view word) { return std::ranges::any_of(rows, [&](const Row& r) { return r.word == word; }); }
/// Whether somebody has decided about this word: in one place, and in no two.
consteval bool decided(std::string_view word) { return has_a_row(word) + stands_in(anybodys, word) + stands_in(the_sessions, word) == 1; }

/// How somebody stands, as the session knows them by their connection.
struct Standing {
  bool person = false; ///< the guests file calls them one
  bool nobody = false; ///< it calls nobody that
  bool pass = false;   ///< they came by a pass
};

constexpr bool is(Who who, const Standing& s) {
  switch (who) {
  case Who::person: return s.person || s.nobody;
  case Who::named: return s.person;
  case Who::this_account: return !s.pass;
  case Who::this_account_or_person: return !s.pass || s.person || s.nobody;
  }
  return false;
}

constexpr const Row& row(Rule rule) { return *std::ranges::find(rows, rule, &Row::rule); }
constexpr bool may(Rule rule, const Standing& s) { return is(row(rule).who, s); }

/// What is said to who is refused by that rule, about what they `named`.
inline std::string no(Rule rule, std::string_view named = {}) {
  std::string out;
  for (std::string_view left = row(rule).words;;) {
    const std::size_t at = left.find("{}");
    out += left.substr(0, at);
    if (at == std::string_view::npos) return out;
    out += named, left.remove_prefix(at + 2);
  }
}

} // namespace living::who
