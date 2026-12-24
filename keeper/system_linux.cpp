#include "system.hpp"

#include <small.hpp>

#include <arpa/inet.h>
#include <fcntl.h>
#include <linux/posix_acl.h>
#include <linux/posix_acl_xattr.h>
#include <netinet/in.h>
#include <poll.h>
#include <pwd.h>
#include <signal.h>
#include <spawn.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>
extern "C" { // which glibc's own header forgets to say
#include <sys/pidfd.h>
}

#include <cerrno>
#include <cstdint>
#include <chrono>
#include <cstring>
#include <format>
#include <fstream>
#include <iterator>
#include <sstream>
#include <thread>

namespace keeper {

using living::utf8;

const char* const system_name = "Linux";

namespace {
std::string wrong(int error) { return std::strerror(error); }
/// What was started, as execve and its kin take it.
std::vector<char*> taken(const fs::path& program, const std::vector<std::string>& words) {
  std::vector<char*> out{const_cast<char*>(program.c_str())};
  for (const std::string& w : words) out.push_back(const_cast<char*>(w.c_str()));
  out.push_back(nullptr);
  return out;
}
constexpr unsigned long by_signal = 1000;    ///< and the signal's number: more than any program ends with itself
constexpr unsigned long unseen = 0xFFFFFFFF; ///< Linux tells how a process ended to the one that started it
/// `pidfd_info` and what goes with it, as Linux has it for ever, and as the headers of the system that this is built on may not
/// have it yet: that is an old one on purpose (release/linux), and the one it runs on is newer.
struct About {
  std::uint64_t mask, cgroup;
  std::uint32_t ids[11];
  std::int32_t exit_code;
  static constexpr std::uint64_t ended = 1 << 3;
  static const unsigned long ask;
};
static_assert(sizeof(About) == 64);
const unsigned long About::ask = _IOWR(0xFF, 11, About);
unsigned long how(int status) { return WIFSIGNALED(status) ? by_signal + (unsigned long)WTERMSIG(status) : (unsigned long)WEXITSTATUS(status); }
} // namespace

// ---- processes ----

Process::Process(unsigned long id) : _id(id), _h(::pidfd_open(pid_t(id), 0)) {}
Process::~Process() {
  if (_h != none) ::close(int(_h));
}
std::string Process::program() const {
  std::error_code bad;
  std::string name = utf8(fs::read_symlink(std::format("/proc/{}/exe", _id), bad).filename());
  // Its file was replaced while it runs, as `install` does to a keeper: it is that program still.
  if (constexpr std::string_view gone = " (deleted)"; name.ends_with(gone)) name.resize(name.size() - gone.size());
  return bad || !alive() ? std::string() : name; // after the look, so that it was this process's
}
bool Process::alive() const {
  pollfd p{int(_h), POLLIN, 0};
  return _h != none && ::poll(&p, 1, 0) == 0;
}
namespace {
/// How many of its ticks after the machine's start it began; -1 when that cannot be told.
long long ticks_of(unsigned long id) {
  std::ifstream in(std::format("/proc/{}/stat", id));
  std::string said{std::istreambuf_iterator<char>(in), {}};
  const std::size_t name = said.rfind(')'); // which may hold anything; what follows is numbers, and this is the twentieth
  if (name == std::string::npos) return -1;
  std::istringstream rest(said.substr(name + 1));
  std::string each;
  for (int n = 0; n < 20; ++n) rest >> each;
  return each.empty() || !rest ? -1 : std::strtoll(each.c_str(), nullptr, 10);
}
} // namespace
std::string Process::began() const {
  const long long ticks = ticks_of(_id);
  std::ifstream in("/proc/sys/kernel/random/boot_id"); // another at each start of the machine
  std::string boot;
  return ticks < 0 || !(in >> boot) || !alive() ? std::string() : std::format("{} {}", boot, ticks);
}
std::int64_t Process::began_at() const {
  const long long ticks = ticks_of(_id);
  std::ifstream in("/proc/stat");
  long long started = 0;
  for (std::string line; std::getline(in, line);)
    if (line.starts_with("btime ")) started = std::strtoll(line.c_str() + 6, nullptr, 10);
  return ticks < 0 || started == 0 || !alive() ? 0 : std::int64_t(started + ticks / ::sysconf(_SC_CLK_TCK));
}
void Process::end() const {
  if (_h != none) (void)::pidfd_send_signal(int(_h), SIGKILL, nullptr, 0);
}
unsigned long Process::wait() const {
  if (_h == none) return unseen;
  siginfo_t info{};
  while (::waitid(P_PIDFD, id_t(_h), &info, WEXITED) != 0) {
    if (errno == EINTR) continue;
    // No child of this one: a keeper before this one started it. Its end is waited for all the same.
    pollfd p{int(_h), POLLIN, 0};
    while (::poll(&p, 1, -1) < 0 && errno == EINTR) {}
    // From Linux 6.15 on, how it ended is told to whoever holds it, once it is laid to rest.
    for (int tries = 0; tries < 40; ++tries) {
      About about{};
      about.mask = About::ended;
      if (::ioctl(int(_h), About::ask, &about) != 0) {
        if (errno == ENOTTY || errno == EINVAL) break; // an older one
      } else if ((about.mask & About::ended) != 0) return how(about.exit_code);
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return unseen;
  }
  return info.si_code == CLD_EXITED ? (unsigned long)info.si_status : by_signal + (unsigned long)info.si_status;
}

std::string named(unsigned long code, bool) {
  if (code == unseen) return "how it ended could not be seen, as another keeper had started it";
  if (code == 1) return "code 1: its own failure (session.out says what, where its log does not)";
  if (code < by_signal) return std::format("code {}: a cause its code does not name", code);
  const int signal = int(code - by_signal);
  const auto meaning = [&]() -> const char* {
    switch (signal) {
    case SIGSEGV: return "a wrong use of memory, or a stack that was used up";
    case SIGBUS: return "a wrong use of memory, or a file that was cut short under it";
    case SIGABRT: return "it gave up by itself (std::terminate, or a corrupted heap)";
    case SIGFPE: return "a division by nothing";
    case SIGILL: return "an instruction there is none of";
    case SIGKILL: return "it was killed, by somebody or by Linux as the memory was used up";
    default: return "it was asked to end, or killed";
    }
  }();
  const char* short_name = ::sigabbrev_np(signal);
  return std::format("signal {} (SIG{}): {}", signal, short_name ? short_name : "?", meaning);
}

fs::path own_program() {
  std::error_code bad;
  std::string me = utf8(fs::read_symlink("/proc/self/exe", bad));
  if (constexpr std::string_view gone = " (deleted)"; me.ends_with(gone)) me.resize(me.size() - gone.size());
  return living::path_of(me);
}
unsigned long own_number() { return (unsigned long)::getpid(); }
void speak_utf8() {} // a terminal of Linux' reads nothing else

bool hold(const fs::path& file) {
  // The lock goes with the process; the file stays, and says nothing by being there.
  const int f = ::open(file.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
  if (f < 0) return false;
  if (::flock(f, LOCK_EX | LOCK_NB) == 0) return true;
  ::close(f);
  return false;
}

bool held(const fs::path& file) {
  const int f = ::open(file.c_str(), O_RDONLY | O_CLOEXEC);
  if (f < 0) return false;
  const bool by_somebody = ::flock(f, LOCK_SH | LOCK_NB) != 0 && errno == EWOULDBLOCK;
  ::close(f);
  return by_somebody;
}

// ---- starting one ----

unsigned long started(const fs::path& program, const std::vector<std::string>& words, const fs::path& folder, const fs::path& out, std::string* why) {
  posix_spawn_file_actions_t files;
  ::posix_spawn_file_actions_init(&files);
  ::posix_spawn_file_actions_addopen(&files, 0, "/dev/null", O_RDONLY, 0);
  ::posix_spawn_file_actions_addopen(&files, 1, out.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0600);
  ::posix_spawn_file_actions_adddup2(&files, 1, 2);
  ::posix_spawn_file_actions_addclosefrom_np(&files, 3);
  ::posix_spawn_file_actions_addchdir_np(&files, folder.c_str());
  pid_t id = 0;
  const int bad = ::posix_spawn(&id, program.c_str(), &files, nullptr, taken(program, words).data(), environ);
  ::posix_spawn_file_actions_destroy(&files);
  if (bad != 0) return *why = wrong(bad), 0;
  return (unsigned long)id;
}

namespace {

/// Run it to its end: what it printed, or nothing when it did not end well.
std::optional<std::string> said_by(const std::vector<std::string>& command) {
  int ends[2];
  if (::pipe2(ends, O_CLOEXEC) != 0) return std::nullopt;
  posix_spawn_file_actions_t files;
  ::posix_spawn_file_actions_init(&files);
  ::posix_spawn_file_actions_addopen(&files, 0, "/dev/null", O_RDONLY, 0);
  ::posix_spawn_file_actions_adddup2(&files, ends[1], 1);
  ::posix_spawn_file_actions_addopen(&files, 2, "/dev/null", O_WRONLY, 0);
  pid_t id = 0;
  const int bad = ::posix_spawnp(&id, command[0].c_str(), &files, nullptr, taken(command[0], {command.begin() + 1, command.end()}).data(), environ);
  ::posix_spawn_file_actions_destroy(&files);
  ::close(ends[1]);
  std::string out;
  char some[1024];
  for (ssize_t n; bad == 0 && ((n = ::read(ends[0], some, sizeof some)) > 0 || (n < 0 && errno == EINTR));)
    if (n > 0) out.append(some, std::size_t(n));
  ::close(ends[0]);
  int status = 1;
  while (bad == 0 && ::waitpid(id, &status, 0) < 0 && errno == EINTR) {}
  if (bad != 0 || status != 0) return std::nullopt;
  while (out.ends_with('\n')) out.pop_back();
  return out;
}

/// By the person's own systemd, which keeps it apart from all that ends with whoever asked: a terminal's window, an
/// agent's sandbox. It ends as the person signs out of the machine for the last time. 0 when there is no systemd here
/// that takes it.
unsigned long by_systemd(const fs::path& program, const std::vector<std::string>& words, const fs::path& folder) {
  const std::string unit = std::format("weaveros-keeper-{}-{}", ::getpid(), std::chrono::system_clock::now().time_since_epoch().count() % 1'000'000'000);
  std::vector<std::string> command{"systemd-run", "--user", "--quiet", "--collect", "--unit=" + unit, "--service-type=exec",
                                   "--description=WeaverOS: keeps the session up in " + utf8(folder), "--working-directory=" + utf8(folder)};
  // The session is in the keeper's part of systemd's tree. As systemd comes, the keeper would be ended with a session that
  // Linux ends for want of memory, and a keeper that was killed would not come back, though the session is ended with it.
  command.insert(command.end(), {"--property=OOMPolicy=continue", "--property=Restart=on-abnormal"});
  // What a window and its words need, which systemd's own surroundings may lack.
  for (const char* name : {"DISPLAY", "WAYLAND_DISPLAY", "XAUTHORITY", "XDG_SESSION_TYPE", "XDG_CURRENT_DESKTOP", "PULSE_SERVER", "LANG", "LC_ALL", "TZ"})
    if (std::getenv(name)) command.push_back(std::string("--setenv=") + name);
  command.push_back("--"), command.push_back(utf8(program));
  command.insert(command.end(), words.begin(), words.end());
  if (!said_by(command)) return 0;
  const auto id = said_by({"systemctl", "--user", "show", "--property=MainPID", "--value", unit});
  return id ? std::strtoul(id->c_str(), nullptr, 10) : 0;
}

/// A process of its own: in a session of its own, its parent gone at once.
unsigned long by_itself(const fs::path& program, const std::vector<std::string>& words, const fs::path& folder, std::string* why) {
  const std::vector<char*> given = taken(program, words); // before: between fork and exec nothing may be made
  int ends[2];
  if (::pipe2(ends, O_CLOEXEC) != 0) return *why = wrong(errno), 0;
  struct Word {
    pid_t id;
    int bad;
  } word{0, 0};
  const pid_t between = ::fork();
  if (between == 0) {
    (void)::setsid();
    if (const pid_t last = ::fork(); last != 0) ::_exit(last < 0 ? 1 : 0);
    word.id = ::getpid();
    (void)!::write(ends[1], &word, sizeof word);
    const int nothing = ::open("/dev/null", O_RDWR);
    for (int f = 0; f < 3; ++f) (void)::dup2(nothing, f);
    // Nor anything else that whoever asked had open: who reads the other end of it would wait for its close for ever.
    (void)::close_range(3, ~0u, CLOSE_RANGE_CLOEXEC);
    if (::chdir(folder.c_str()) == 0) ::execv(given[0], given.data());
    word.bad = errno;
    (void)!::write(ends[1], &word, sizeof word);
    ::_exit(127);
  }
  if (between < 0) *why = wrong(errno);
  ::close(ends[1]);
  Word last{};
  while (between > 0) { // the pipe is closed as the program begins
    const ssize_t n = ::read(ends[0], &last, sizeof last);
    if (n < 0 && errno == EINTR) continue;
    if (n != sizeof last) break;
    word = last;
  }
  ::close(ends[0]);
  if (between > 0) (void)::waitpid(between, nullptr, 0);
  if (word.bad != 0) return *why = wrong(word.bad), 0;
  return (unsigned long)word.id;
}

} // namespace

unsigned long started_apart(const fs::path& program, const std::vector<std::string>& words, const fs::path& folder, std::string* why) {
  if (const unsigned long id = by_systemd(program, words, folder)) return id;
  return by_itself(program, words, folder, why);
}

// ---- a port, and another account ----

int free_port(int first) {
  for (int port = first; port < first + 100; ++port) {
    const int s = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    sockaddr_in at{};
    at.sin_family = AF_INET, at.sin_port = ::htons(std::uint16_t(port)), at.sin_addr.s_addr = ::htonl(INADDR_LOOPBACK);
    const bool ok = ::bind(s, reinterpret_cast<const sockaddr*>(&at), sizeof at) == 0;
    ::close(s);
    if (ok) return port;
  }
  return first;
}

namespace {
/// Let one other account in, beside the owner, whatever the mode says to others: Linux' own access list, as the
/// attribute it is kept in. `mine`: what the owner may.
bool let(const fs::path& what, unsigned short mine, uid_t whom, unsigned short may) {
  struct {
    posix_acl_xattr_header head;
    posix_acl_xattr_entry row[5];
  } list{{POSIX_ACL_XATTR_VERSION},
         {{ACL_USER_OBJ, mine, unsigned(ACL_UNDEFINED_ID)},
          {ACL_USER, may, whom},
          {ACL_GROUP_OBJ, 0, unsigned(ACL_UNDEFINED_ID)},
          {ACL_MASK, may, unsigned(ACL_UNDEFINED_ID)},
          {ACL_OTHER, 0, unsigned(ACL_UNDEFINED_ID)}}};
  return ::setxattr(what.c_str(), "system.posix_acl_access", &list, sizeof list, 0) == 0;
}
} // namespace

std::optional<fs::path> shown_to(const std::string&, const fs::path&, std::string*) { return std::nullopt; }

std::optional<fs::path> hand_to(const std::string& account, const fs::path& folder, const std::string& name, const std::string& words, std::string* why) {
  // Whose it is to be, before anything is made.
  const passwd* them = ::getpwnam(account.c_str());
  if (them == nullptr) return *why = "Linux knows no account '" + account + "'", std::nullopt;
  const uid_t whom = them->pw_uid;
  const bool other = whom != ::geteuid();
  // Another account reaches nothing in this one's folders, so it is laid between the two, in a folder of its own: made
  // closed, filled, and opened to that account last, so that it changes nothing in it while it is written.
  std::error_code bad;
  fs::path in = folder;
  if (other) {
    // In /tmp itself, whatever TMPDIR says: that is this account's own, and may be where nobody else gets to.
    std::string made = "/tmp/weaveros-pass-XXXXXX";
    if (::mkdtemp(made.data()) == nullptr) return *why = "no folder could be made in /tmp to lay it in: " + wrong(errno), std::nullopt;
    in = made;
  } else {
    fs::create_directories(in, bad);
    fs::remove(in / name, bad);
  }
  const fs::path to = in / name;
  const auto undone = [&](std::string words) {
    const int error = errno;
    if (other) fs::remove_all(in, bad);
    else fs::remove(to, bad);
    *why = std::move(words) + ": " + wrong(error);
    return std::nullopt;
  };
  const int f = ::open(to.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
  const bool written = f >= 0 && ::write(f, words.data(), words.size()) == ssize_t(words.size());
  if (f >= 0) ::close(f);
  if (!written) return undone(utf8(to) + " could not be written");
  constexpr unsigned short all = ACL_READ | ACL_WRITE | ACL_EXECUTE;
  if (other && !(let(to, ACL_READ | ACL_WRITE, whom, ACL_READ) && let(in, all, whom, all)))
    return undone("Linux would not open it to '" + account + "' alone, in " + utf8(in.parent_path()));
  return to;
}

} // namespace keeper
