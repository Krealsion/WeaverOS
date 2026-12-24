// The person asked, by the session's own code: a dialog shown on a thread of the session's own, one at a
// time (approvals.hpp). The dialog itself is the system's: dialog_windows.cpp, dialog_linux.cpp.

#include "approvals.hpp"
#include "root_pipe.hpp"

#include <chrono>
#include <fstream>
#include <sstream>
#include <utility>

namespace living {

namespace fs = std::filesystem;

Asker::Asker(fs::path answer_file)
    : _answer_file(std::move(answer_file)), _worker([this] { work(); }) {}

Asker::~Asker() {
  {
    std::lock_guard lock(_m);
    _stop = true;
  }
  _cv.notify_all();
  if (_worker.joinable()) _worker.join();
}

void Asker::ask(Question q) {
  {
    std::lock_guard lock(_m);
    _queue.push_back(std::move(q));
  }
  _cv.notify_all();
}

std::vector<Answer> Asker::answers() {
  std::lock_guard lock(_m);
  return std::exchange(_answered, {});
}

bool Asker::asking(int id) {
  std::lock_guard lock(_m);
  if (_showing == id) return true;
  for (const Answer& a : _answered)
    if (a.id == id) return true; // given, and not taken yet: nothing else takes its place meanwhile
  for (const Question& q : _queue)
    if (q.id == id) return true;
  return false;
}

int Asker::before(int id) {
  std::lock_guard lock(_m);
  for (std::size_t i = 0; i < _queue.size(); ++i)
    if (_queue[i].id == id) return int(i) + (_showing != 0 ? 1 : 0);
  return 0;
}

std::string Asker::in_the_way() {
  std::lock_guard lock(_m);
  return _showing ? _in_the_way : std::string();
}

std::vector<std::string> Asker::remarks() {
  std::lock_guard lock(_m);
  return std::exchange(_remarks, {});
}

std::vector<Button> buttons_of(const Question& q, bool first) {
  if (first) return {{allow_build, q.first.yes}, {q.first.for_now ? no_for_now : deny, q.first.no}};
  const auto or_else = [](const std::string& a, const char* b) { return a.empty() ? std::string(b) : a; };
  if (q.seed) return {{allow_build, or_else(q.allow, "Allow them\nEach build that runs now, as it is; a rebuild asks again")}, {deny, "Not now\nNothing is recorded"}};
  std::vector<Button> out{{allow_build, or_else(q.allow, "Allow this build\nThis build only: a rebuild asks again")}};
  if (!q.rebuilds.empty()) out.push_back({allow_rebuilds, q.rebuilds});
  out.push_back({deny, "Deny\n" + (q.deny.empty() ? "Refused now and after restarts, until you lift it" + std::string(RootPipe::there ? " as root" : "") : q.deny)});
  return out;
}

void Asker::drop(int id) {
  {
    std::lock_guard lock(_m);
    std::erase_if(_queue, [&](const Question& q) { return q.id == id; });
    if (_showing == id) _dropped = id;
  }
  _cv.notify_all();
}

void Asker::work() {
  std::unique_lock lock(_m);
  for (;;) {
    _cv.wait(lock, [&] { return _stop || !_queue.empty(); });
    if (_stop) return;
    const Question q = std::move(_queue.front());
    _queue.pop_front();
    _showing = q.id, _by_program = false;
    lock.unlock();
    const Choice c = _answer_file.empty() ? show(q) : from_file(q);
    lock.lock();
    _showing = 0;
    if (_stop) return; // closed by the session's end: not an answer
    if (_dropped == q.id) continue;
    _answered.push_back({q.id, c, _by_program});
  }
}

Choice Asker::from_file(const Question& q) {
  {
    fs::path asked = _answer_file, whole = _answer_file;
    std::ofstream out(whole += ".question", std::ios::binary | std::ios::trunc); // what it says, whole: the last one
    if (q.first) out << q.first.bold << "\n\n" << q.first.plain << "\n\n[" << q.first.yes << "]\n[" << q.first.no << "]\n\nMore about it:\n\n";
    out << q.instruction << "\n\n" << q.content << '\n';
    out.close();
    std::ofstream(asked += ".asked", std::ios::binary | std::ios::app)
        << q.id << ' ' << q.key << '\n';
  }
  for (;;) {
    {
      std::lock_guard lock(_m);
      if (_stop || _dropped == q.id) return Choice::NotNow;
    }
    std::ifstream in(_answer_file, std::ios::binary);
    std::string line;
    for (std::size_t n = 0; std::getline(in, line); ++n) {
      std::istringstream words(line);
      std::string who, what;
      words >> who >> what;
      std::lock_guard lock(_m);
      if (_used.contains(n) || (who != q.key && who != std::to_string(q.id))) continue;
      const Choice c = what == "allow"      ? Choice::AllowBuild
                       : what == "rebuilds" ? Choice::AllowRebuilds
                       : what == "deny"     ? Choice::Deny
                       : what == "no" && q.first ? choice_of(buttons_of(q, true).back().id, q.seed)
                                            : Choice::NotNow;
      _used.insert(n);
      return c;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }
}

} // namespace living
