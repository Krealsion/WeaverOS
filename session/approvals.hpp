#pragma once

// What the session asks the person, and how it hears the answer (asker.cpp). A question is shown
// in a dialog of the session's own process, on a thread of its own, one at a time, so that it never
// holds up the session's turn; the answer is taken from that dialog and from nothing else. No
// message a guest, piece or weave can send reaches it: the session reads the answers in its own
// turn (approvals.cpp) and records what was decided in Loom's standing decisions.
//
// A test session alone, started headless with `--approvals-answer-file <file>` in a home no keeper
// keeps, reads the answers from lines in that file instead of showing a dialog (core.cpp says the
// flag; the session refuses to start with it otherwise).

#include <atomic>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace living {

/// What the person chose. `NotNow` is a dialog closed without a choice: nothing is decided, and it is asked again. `No` is
/// a no to what they had asked for themselves: it is not done, and nothing is held against their asking again.
enum class Choice { NotNow, AllowBuild, AllowRebuilds, Deny, No };

/// The dialog's buttons, and what each says. A dialog closed, or ended by anything else, decides nothing;
/// "allow everything running" has no denial, and its last button is "Not now".
/// Enter alone chooses none of them: it puts the question off, since the person may have been pressing
/// it for something else as the dialog came up.
inline constexpr int allow_build = 101, allow_rebuilds = 102, deny = 103, no_for_now = 111;
inline Choice choice_of(int pressed, bool seed) {
  if (pressed == allow_build) return Choice::AllowBuild;
  if (pressed == allow_rebuilds && !seed) return Choice::AllowRebuilds;
  if (pressed == deny && !seed) return Choice::Deny;
  if (pressed == no_for_now && !seed) return Choice::No;
  return Choice::NotNow;
}

/// What stands there first, in few and plain words, where a question has that (first_look.cpp). "More about it" shows
/// the whole of it, and an answer is about the same request on either page.
struct FirstLook {
  std::string bold, plain; ///< empty: there is none, and the whole is shown at once
  std::string yes, no;     ///< its two buttons
  bool warns = false;      ///< it is to be read twice
  bool for_now = false;    ///< its no is `Choice::No`; otherwise it is `Deny`
  explicit operator bool() const { return !bold.empty(); }
};

/// One question for the person.
struct Question {
  int id = 0;
  std::string key;         ///< what an answer file names it by: the artifact, or "seed"
  std::string instruction; ///< the line in bold: who asks to run what
  std::string content;     ///< the facts: what it is, its build, its file, who asked and when
  std::string rebuilds;    ///< the second choice's words; empty: not offered
  std::string notify;      ///< the notification's line
  bool seed = false;       ///< a question with no denial: yes, or not now
  std::string allow;       ///< its yes, in words of its own; empty: of "allow everything running"
  std::string deny;        ///< what its no does, in words of its own; empty: refuses all that is called so
  std::string later;       ///< what it comes to when it is put off, for a dialog that says so
  FirstLook first;
};

/// A button and what it says: what it does, and under that what it comes to.
struct Button {
  int id = 0;
  std::string words;
};
/// The question's buttons but for Cancel, the same on each system: those of its first look, or of the whole.
std::vector<Button> buttons_of(const Question& q, bool first = false);

struct Answer {
  int id = 0;
  Choice choice = Choice::NotNow;
  bool by_program = false; ///< a program's press gave it, as far as that can be told
};

/// Asks the person, one question at a time, on a thread of its own.
class Asker {
public:
  /// `answer_file` empty: a dialog for each question. Otherwise the test seam: each question is
  /// written to `<answer_file>.asked` as "<id> <key>", its words to `<answer_file>.question`, and answered by the first line of the answer
  /// file not used yet that reads "<id or key> allow|rebuilds|deny|no|notnow", `no` being that of the first look.
  explicit Asker(std::filesystem::path answer_file);
  /// A dialog still open is closed unanswered, and the thread is joined.
  ~Asker();
  Asker(const Asker&) = delete;
  Asker& operator=(const Asker&) = delete;

  void ask(Question q);
  /// What the person answered since the last call, in order.
  std::vector<Answer> answers();
  /// Whether `id` is waiting to be shown, or shown now, or its answer waits to be taken.
  bool asking(int id);
  /// How many questions the person has to answer before they see this one: 0 while it is shown, or answered already.
  int before(int id);
  /// It is decided another way: `id` is not asked any more, and its dialog is closed unanswered.
  void drop(int id);

  /// Why the person cannot see the question that is up, such as that there is no display; empty when they can. It waits,
  /// is tried again, and nothing runs by it until then.
  std::string in_the_way();
  /// What is to be written down about it since the last time this was asked.
  std::vector<std::string> remarks();

  // ---- a program's press in the dialog: on Linux under X11, where it can be told from a hand's ----
  static const bool tells_programs; ///< whether this system tells it at all
  /// From now on such presses are taken, or refused, also in the dialog that is up.
  void take_programs(bool yes) { _programs = yes; }
  /// One was refused since this session began, and the dialog said loudly what that means.
  bool warned() const { return _warned; }
  /// Since the last time this was asked, a hand at this machine said in the dialog that the warning was read.
  bool seen() { return _seen.exchange(false); }

private:
  void work();
  Choice show(const Question& q);
  Choice from_file(const Question& q);

  std::filesystem::path _answer_file;
  std::mutex _m;
  std::condition_variable _cv;
  std::deque<Question> _queue;
  std::vector<Answer> _answered;
  std::set<std::size_t> _used; ///< answer-file lines taken
  int _showing = 0, _dropped = 0; ///< `_dropped`: shown, and to be closed
  bool _stop = false;
  std::string _in_the_way;
  std::vector<std::string> _remarks;
  std::atomic<bool> _programs = false, _warned = false, _seen = false;
  bool _by_program = false; ///< the answer that is given now
  std::thread _worker; ///< last, so that everything it uses is made before it starts
};

} // namespace living
