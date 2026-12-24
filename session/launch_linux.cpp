#include "launch.hpp"

#include <dlfcn.h>
#include <fcntl.h>
#include <link.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>
#include <unwind.h>

#include <cstring>

#if !defined(__x86_64__)
#error "WeaverOS on Linux is for x86-64: what reads a crash here knows no other processor."
#endif

namespace living::launch {

// Who reads what this prints may go away. Linux ends a process that goes on printing then, unless it is told not to.
void begin() { (void)::signal(SIGPIPE, SIG_IGN); }

fs::path own_program() {
  std::error_code bad;
  return fs::read_symlink("/proc/self/exe", bad);
}
unsigned long own_number() { return (unsigned long)::getpid(); }
void say(const char* name, const fs::path& words) { (void)::setenv(name, words.c_str(), 1); }

std::string Library::open(const fs::path& file) {
  // What runs a module starts threads that last as long as the process. So it is loaded once and for good, from beside
  // this program, and each core that asks for it by that name is given it. Were it unloaded with a core, its threads
  // would be left in nothing. A core that wants it and does not get it says so itself.
  static void* const box = ::dlopen("libwasmtime.so", RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
  (void)box;
  // Its own names stay its own: the next core has the same ones, and is not to be given this one's.
  _h = ::dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (_h != nullptr) return {};
  const char* why = ::dlerror();
  return why != nullptr ? why : "Linux said nothing of why";
}
void* Library::find(const char* name) const { return _h != nullptr ? ::dlsym(_h, name) : nullptr; }
void Library::close() {
  if (_h != nullptr) ::dlclose(_h), _h = nullptr;
}

bool hold(const fs::path& file) {
  // The lock goes with the process; the file stays, and says nothing by being there.
  const int f = ::open(file.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
  if (f < 0) return false;
  if (::flock(f, LOCK_EX | LOCK_NB) == 0) return true;
  (void)::close(f);
  return false;
}

// ---- the crash ----
//
// All of this runs in a process that is broken, inside a signal handler: it allocates nothing and asks nothing
// that could wait for what the broken code holds. What it needs is written down beforehand.

namespace {

char running_folder[4096], crashed_file[4096]; ///< the first with its last `/`

/// The library that has this address, when it runs from `running`.
const char* piece_at(std::uintptr_t address) {
  dl_find_object found{};
  if (address == 0 || ::_dl_find_object(reinterpret_cast<void*>(address), &found) != 0 || found.dlfo_link_map == nullptr) return nullptr;
  const char* name = found.dlfo_link_map->l_name;
  const std::size_t n = std::strlen(running_folder);
  return name != nullptr && std::strncmp(name, running_folder, n) == 0 && std::strchr(name + n, '/') == nullptr ? name : nullptr;
}
bool is_code(std::uintptr_t address) {
  dl_find_object found{};
  return address != 0 && ::_dl_find_object(reinterpret_cast<void*>(address), &found) == 0;
}

struct Walk {
  const char* found = nullptr;
  int left = 200;
};
_Unwind_Reason_Code step(_Unwind_Context* at, void* data) {
  Walk& w = *static_cast<Walk*>(data);
  w.found = piece_at(_Unwind_GetIP(at));
  return w.found != nullptr || --w.left == 0 ? _URC_END_OF_STACK : _URC_NO_REASON;
}

void on_crash(int signal, siginfo_t*, void* context) {
  // It is itself again, for what comes after this: the process ends by this signal, and its keeper reads which.
  struct sigaction as_it_was{};
  as_it_was.sa_handler = SIG_DFL;
  (void)::sigaction(signal, &as_it_was, nullptr);
  (void)::alarm(5); // should the walk itself be stuck, the process ends all the same

  auto& at = static_cast<ucontext_t*>(context)->uc_mcontext.gregs;
  const greg_t ip = at[REG_RIP], sp = at[REG_RSP];
  // A call to nowhere: the way back is on top of the stack, and the walk begins from there.
  if (!is_code(std::uintptr_t(ip)) && (sp & 7) == 0) {
    unsigned char there = 0;
    const auto page = std::uintptr_t(sp) & ~std::uintptr_t(4095);
    if (::mincore(reinterpret_cast<void*>(page), 1, &there) == 0) at[REG_RIP] = *reinterpret_cast<const greg_t*>(sp), at[REG_RSP] = sp + 8;
  }
  Walk w;
  w.found = piece_at(std::uintptr_t(at[REG_RIP]));
  if (w.found == nullptr) (void)::_Unwind_Backtrace(step, &w);
  at[REG_RIP] = ip, at[REG_RSP] = sp; // a dump of the process shows it as it was
  if (w.found != nullptr) {
    if (const int f = ::open(crashed_file, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600); f >= 0) {
      (void)!::write(f, w.found, std::strlen(w.found));
      (void)::close(f);
    }
  }
  (void)::raise(signal); // waits until this handler returns
}

_Unwind_Reason_Code nothing(_Unwind_Context*, void*) { return _URC_END_OF_STACK; }

} // namespace

void name_what_brings_it_down(const fs::path& running, const fs::path& crashed) {
  const std::string folder = running.string() + "/";
  if (folder.size() >= sizeof running_folder || crashed.native().size() >= sizeof crashed_file) return;
  std::strcpy(running_folder, folder.c_str()), std::strcpy(crashed_file, crashed.c_str());
  (void)::_Unwind_Backtrace(nothing, nullptr); // what walks is loaded at its first use, and that is not to be in a crash

  // Room of its own: when a piece has used up the stack, there is none left on it.
  static unsigned char room[64 * 1024];
  stack_t own{};
  own.ss_sp = room, own.ss_size = sizeof room;
  (void)::sigaltstack(&own, nullptr);
  struct sigaction how{};
  how.sa_sigaction = on_crash;
  how.sa_flags = SA_SIGINFO | SA_ONSTACK;
  for (const int signal : {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT}) (void)::sigaction(signal, &how, nullptr);
}

} // namespace living::launch
