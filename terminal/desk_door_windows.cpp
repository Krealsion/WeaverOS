#include "desk_door.hpp"

#include <atomic>
#include <mutex>
#include <thread>
#include <utility>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace terminal {

struct Door::Impl {
  std::function<void()> wake;
  HANDLE reads = nullptr, writes = nullptr, ends[2] = {nullptr, nullptr};
  std::thread thread;
  std::atomic<bool> stop = false, over = false;
  std::mutex m;
  std::vector<std::string> rows;

  void read_all() {
    std::string some, bytes(16 * 1024, '\0');
    DWORD n = 0;
    while (!stop && ::ReadFile(reads, bytes.data(), DWORD(bytes.size()), &n, nullptr) && n > 0) {
      some.append(bytes.data(), n);
      std::unique_lock lock(m);
      for (std::size_t end; (end = some.find('\n')) != std::string::npos; some.erase(0, end + 1)) rows.push_back(some.substr(0, end));
      if (some.size() > most_row || rows.size() > most_rows) break;
      lock.unlock();
      if (wake) wake();
    }
    over = true;
    if (wake) wake();
  }
};

Door::Door(std::function<void()> wake) : _(std::make_unique<Impl>()) {
  Impl& d = *_;
  d.wake = std::move(wake);
  // The far ends alone can be handed on, and are named one by one to the program that gets them (program_windows.cpp).
  SECURITY_ATTRIBUTES handed{sizeof handed, nullptr, TRUE};
  if (!::CreatePipe(&d.ends[0], &d.writes, &handed, most_row) || !::CreatePipe(&d.reads, &d.ends[1], &handed, most_row)) {
    d.over = true;
    return;
  }
  ::SetHandleInformation(d.writes, HANDLE_FLAG_INHERIT, 0), ::SetHandleInformation(d.reads, HANDLE_FLAG_INHERIT, 0);
  // Who does not read what is said is not waited for.
  DWORD how = PIPE_NOWAIT;
  ::SetNamedPipeHandleState(d.writes, &how, nullptr, nullptr);
  d.thread = std::thread([&d] { d.read_all(); });
}
Door::~Door() {
  Impl& d = *_;
  given();
  d.stop = true;
  while (d.thread.joinable() && !d.over) ::CancelSynchronousIo(d.thread.native_handle()), ::Sleep(1);
  if (d.thread.joinable()) d.thread.join();
  if (d.reads) ::CloseHandle(d.reads);
  if (d.writes) ::CloseHandle(d.writes);
}
std::intptr_t Door::far_end(int which) const { return reinterpret_cast<std::intptr_t>(_->ends[which]); }
void Door::given() {
  for (HANDLE& h : _->ends)
    if (h) ::CloseHandle(std::exchange(h, nullptr));
}
std::vector<std::string> Door::take() {
  std::lock_guard lock(_->m);
  return std::exchange(_->rows, {});
}
void Door::say(const std::string& row) {
  const std::string all = row + "\n";
  DWORD n = 0;
  if (_->writes && (!::WriteFile(_->writes, all.data(), DWORD(all.size()), &n, nullptr) || n != all.size())) ::CloseHandle(std::exchange(_->writes, nullptr)); // half a row would be worse than none
}
bool Door::open() const { return !_->over; }

} // namespace terminal
