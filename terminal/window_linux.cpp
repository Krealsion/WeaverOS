#include "beside.hpp"
#include "window.hpp"
#include "layers.hpp"
#include "place.hpp"
#include "program.hpp"

#include <secret.hpp>
#include <small.hpp>
#include <zengine/assets.hpp>
#include <zengine/kept.hpp>

#include <SDL3/SDL.h>

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>

#include <dlfcn.h>
#include <poll.h>
#include <pwd.h>
#include <signal.h>
#include <spawn.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <thread>
#include <utility>

namespace terminal {

namespace {

namespace fs = std::filesystem;

std::string env(const char* name) {
  const char* value = std::getenv(name);
  return value ? value : "";
}

/// Where the terminal of this data folder is spoken to: a socket in a folder that is this account's alone, one for each
/// data folder, so that a terminal tried out in another is another terminal. Empty when there is no such folder.
fs::path ear_of(const fs::path& data) {
  const fs::path runtime = env("XDG_RUNTIME_DIR");
  const fs::path in = runtime.is_absolute() ? runtime / "weaveros" : fs::path(std::format("/tmp/weaveros-{}", ::getuid()));
  (void)::mkdir(in.c_str(), 0700);
  struct stat is{};
  if (::lstat(in.c_str(), &is) != 0 || !S_ISDIR(is.st_mode) || is.st_uid != ::getuid() || (is.st_mode & 077) != 0) return {};
  std::error_code none;
  const fs::path whole = fs::weakly_canonical(data, none);
  return in / std::format("terminal-{:016x}", std::hash<std::string>{}((none ? data : whole).string()));
}
bool address(const fs::path& ear, sockaddr_un* to) {
  to->sun_family = AF_UNIX;
  if (ear.empty() || ear.string().size() >= sizeof to->sun_path) return false;
  std::strcpy(to->sun_path, ear.c_str());
  return true;
}
bool mine(int socket) {
  ucred who{};
  socklen_t n = sizeof who;
  return ::getsockopt(socket, SOL_SOCKET, SO_PEERCRED, &who, &n) == 0 && who.uid == ::getuid();
}

/// This program's own words, as they were given.
std::vector<std::string> own_words() {
  std::ifstream in("/proc/self/cmdline", std::ios::binary);
  const std::string all((std::istreambuf_iterator<char>(in)), {});
  std::vector<std::string> out;
  for (std::size_t at = 0; at < all.size();) {
    const std::size_t end = std::min(all.find('\0', at), all.size());
    out.push_back(all.substr(at, end - at)), at = end + 1;
  }
  return out;
}

bool on_x11() {
  const char* driver = SDL_GetCurrentVideoDriver();
  return driver && std::strcmp(driver, "x11") == 0;
}

} // namespace

bool show_the_other(const fs::path& data, bool as_hotkey) {
  sockaddr_un to{};
  if (!address(ear_of(data), &to)) return false;
  const int s = ::socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
  if (s < 0) return false;
  bool heard = false;
  if (::connect(s, reinterpret_cast<const sockaddr*>(&to), sizeof to) == 0 && mine(s)) {
    // The desktop lets this one come to the front, as the person started it; so it hands that on.
    std::string token = env("XDG_ACTIVATION_TOKEN");
    if (token.empty()) token = env("DESKTOP_STARTUP_ID");
    const std::string words = (as_hotkey ? "hotkey " : "show ") + token.substr(0, 1000);
    char answer[8];
    pollfd on{s, POLLIN, 0};
    heard = ::send(s, words.data(), words.size(), MSG_NOSIGNAL) == ssize_t(words.size()) && ::poll(&on, 1, 5000) > 0 && ::recv(s, answer, sizeof answer, 0) > 0;
  }
  ::close(s);
  return heard;
}

namespace {
/// The terminal of this data folder that is open, spoken to: its socket, or -1, and its process.
int spoken_to(const fs::path& data, pid_t* process) {
  sockaddr_un to{};
  if (!address(ear_of(data), &to)) return -1;
  const int s = ::socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
  if (s < 0) return -1;
  ucred who{};
  socklen_t n = sizeof who;
  if (::connect(s, reinterpret_cast<const sockaddr*>(&to), sizeof to) != 0 || !mine(s) || ::getsockopt(s, SOL_SOCKET, SO_PEERCRED, &who, &n) != 0) return ::close(s), -1;
  *process = who.pid;
  return s;
}
} // namespace

fs::path the_other(const fs::path& data) {
  pid_t process = 0;
  const int s = spoken_to(data, &process);
  if (s < 0) return {};
  ::close(s);
  std::error_code none;
  return fs::read_symlink("/proc/" + std::to_string(process) + "/exe", none);
}

bool quit_the_other(const fs::path& data, double seconds) {
  pid_t process = 0;
  const int s = spoken_to(data, &process);
  if (s < 0) return true;
  (void)::send(s, "quit ", 5, MSG_NOSIGNAL);
  ::close(s);
  for (double waited = 0; waited < seconds; waited += 0.05) {
    if (::kill(process, 0) != 0) return true;
    ::usleep(50'000);
  }
  return false;
}

struct Panel::Impl {
  std::string title;
  Layers layers{false, {}};
  SDL_WindowID window = 0;
  bool away = false, quit = false, enter_was_down = false;
  std::function<void()> news;
  Uint64 came_up = 0;
  int times = 0;
  Opening how;

  fs::path ear;
  int listens = -1, stop = ::eventfd(0, EFD_CLOEXEC);
  std::thread hears;
  static inline Impl* up = nullptr; ///< of the window's own thread

  /// The window Zengine made for this program, once it has.
  SDL_Window* the_window() {
    if (SDL_Window* w = window ? SDL_GetWindowFromID(window) : nullptr) return w;
    window = 0;
    int n = 0;
    SDL_Window** all = SDL_GetWindows(&n);
    for (int i = 0; all && i < n; ++i)
      if (title == SDL_GetWindowTitle(all[i])) window = SDL_GetWindowID(all[i]);
    SDL_free(all);
    return window ? SDL_GetWindowFromID(window) : nullptr;
  }
  bool in_front() {
    SDL_Window* w = the_window();
    return w && !(SDL_GetWindowFlags(w) & SDL_WINDOW_HIDDEN) && (SDL_GetWindowFlags(w) & SDL_WINDOW_INPUT_FOCUS);
  }
  void toggle() { in_front() ? void(away = true) : void(show()); }
  bool show() {
    float x = 0, y = 0;
    SDL_GetGlobalMouseState(&x, &y);
    return show_over({int(x), int(y)});
  }
  bool show_over(SDL_Point here) {
    SDL_Window* w = the_window();
    if (!w) return false;
    if (on_x11()) { // over the screen the mouse is on, across its top
      put_at(w, here);
    } else if (times > 0 && !in_front()) {
      // On Wayland it is the desktop that says where, and how large it was the person. A window that stands behind another
      // is not let forward there; one that comes up is, and it is also then that SDL hands on what the desktop gave the
      // key that called.
      SDL_HideWindow(w);
    }
    SDL_ShowWindow(w), SDL_RaiseWindow(w);
    away = false, came_up = SDL_GetTicks(), ++times;
    return true;
  }
  static std::vector<zen::Rectangle> screens() {
    std::vector<zen::Rectangle> all;
    int n = 0;
    SDL_DisplayID* ids = SDL_GetDisplays(&n);
    for (int i = 0; ids && i < n; ++i)
      if (SDL_Rect r; SDL_GetDisplayBounds(ids[i], &r)) all.push_back({double(r.x), double(r.y), double(r.w), double(r.h)});
    SDL_free(ids);
    in_order(all);
    return all;
  }
  void put_at(SDL_Window* w, SDL_Point here) {
    if (const auto all = screens(); numbered(how.screen, all.size()) >= 0) here = {int(all[std::size_t(numbered(how.screen, all.size()))].center().x), int(all[std::size_t(numbered(how.screen, all.size()))].center().y)};
    SDL_DisplayID screen = how.screen == "main" ? 0 : SDL_GetDisplayForPoint(&here);
    if (!screen) screen = SDL_GetPrimaryDisplay();
    SDL_Rect r{0, 0, 1280, 800};
    how.full ? SDL_GetDisplayBounds(screen, &r) : SDL_GetDisplayUsableBounds(screen, &r);
    const zen::Rectangle all{double(r.x), double(r.y), double(r.w), double(r.h)}, at = how.full ? all : place_on(all, how);
    SDL_SetWindowAlwaysOnTop(w, how.above && !how.full);
    // Its frame goes first: as SDL takes one away it gives the window the size back that it last heard of, and with it would
    // undo the one that is said here, now and then (X11_SetWindowBordered, SDL 3.4).
    SDL_SetWindowBordered(w, false), SDL_SyncWindow(w);
    SDL_SetWindowSize(w, int(at.width), int(at.height)), SDL_SetWindowPosition(w, int(at.x), int(at.y));
  }
  /// It is in sight from when it has the keyboard, which the desktop may take a while for.
  static bool SDLCALL look(void* self, SDL_Event* e) {
    Impl& me = *static_cast<Impl*>(self);
    if (e->type != SDL_EVENT_WINDOW_FOCUS_GAINED || e->window.windowID != me.window) return true;
    if (SDL_GetTicks() - me.came_up < 2000) me.came_up = SDL_GetTicks();
    me.enter_was_down = me.enter_is_down();
    return true;
  }
  /// SDL tells of the keys that went down in this window alone. X11 repeats one that is held into whatever window has the
  /// keyboard, as if it had been pressed there; so it is asked which are down. On Wayland none that is held comes over.
  bool enter_is_down() {
    int n = 0;
    const bool* down = SDL_GetKeyboardState(&n);
    if (down[SDL_SCANCODE_RETURN] || down[SDL_SCANCODE_KP_ENTER]) return true;
    SDL_Window* w = on_x11() ? the_window() : nullptr;
    auto* display = w ? static_cast<Display*>(SDL_GetPointerProperty(SDL_GetWindowProperties(w), SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr)) : nullptr;
    static void* const x11 = ::dlopen("libX11.so.6", RTLD_NOW); // SDL's to load, and not there on every desktop
    static const auto keymap = reinterpret_cast<decltype(&::XQueryKeymap)>(x11 ? ::dlsym(x11, "XQueryKeymap") : nullptr);
    static const auto code_of = reinterpret_cast<decltype(&::XKeysymToKeycode)>(x11 ? ::dlsym(x11, "XKeysymToKeycode") : nullptr);
    if (!display || !keymap || !code_of) return false;
    char keys[32] = {};
    keymap(display, keys);
    for (const KeySym each : {XK_Return, XK_KP_Enter})
      if (const KeyCode code = code_of(display, each); code && (keys[code / 8] >> (code % 8) & 1)) return true;
    return false;
  }

  /// Hears a second start, and `--show`, on a thread of its own; what is done is done on the window's.
  void hear() {
    while (true) {
      pollfd on[2] = {{listens, POLLIN, 0}, {stop, POLLIN, 0}};
      if (::poll(on, 2, -1) < 0) continue;
      if (on[1].revents) return;
      const int s = ::accept4(listens, nullptr, nullptr, SOCK_CLOEXEC);
      if (s < 0) continue;
      pollfd one{s, POLLIN, 0};
      char words[1100];
      const ssize_t n = mine(s) && ::poll(&one, 1, 1000) > 0 ? ::recv(s, words, sizeof words, 0) : 0;
      if (n > 0) {
        auto* said = new std::string(words, std::size_t(n));
        SDL_RunOnMainThread(
            [](void* given) {
              const std::unique_ptr<std::string> what(static_cast<std::string*>(given));
              if (!up) return;
              if (up->news) up->news();
              if (what->starts_with("quit")) return void(up->quit = true);
              // SDL gives it to the desktop as the window is shown, and takes it out again.
              if (const std::size_t at = what->find(' ') + 1; at < what->size()) SDL_setenv_unsafe("XDG_ACTIVATION_TOKEN", what->c_str() + at, 1);
              what->starts_with("hotkey") ? up->toggle() : void(up->show());
            },
            said, false);
        (void)::send(s, "yes", 3, MSG_NOSIGNAL);
      }
      ::close(s);
    }
  }
};

Panel::Panel(const fs::path& data, std::string title, bool) : _(std::make_unique<Impl>()) {
  _->title = std::move(title);
  std::error_code none;
  fs::create_directories(Place::here().own(), none);
  (void)living::secret::close_folder(Place::here().own()); // what was typed, and what is handed to a newer one
  Impl::up = _.get();
  hear_closing(this);
  SDL_AddEventWatch(Impl::look, _.get());
  if (Place::unseen) return;
  // Beside it and then in its place, so that there is no moment without one when this takes another's.
  _->ear = ear_of(data);
  const fs::path next = _->ear.empty() ? fs::path{} : fs::path(_->ear.string() + std::format(".{}", ::getpid()));
  sockaddr_un at{};
  if (!address(next, &at)) return;
  _->listens = ::socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
  (void)::unlink(next.c_str());
  if (::bind(_->listens, reinterpret_cast<const sockaddr*>(&at), sizeof at) != 0 || ::listen(_->listens, 8) != 0 || ::rename(next.c_str(), _->ear.c_str()) != 0) {
    (void)::unlink(next.c_str());
    ::close(_->listens), _->listens = -1;
    return;
  }
  _->hears = std::thread([p = _.get()] { p->hear(); });
}
Panel::~Panel() {
  hear_closing(nullptr);
  Impl::up = nullptr;
  SDL_RemoveEventWatch(Impl::look, _.get());
  const std::uint64_t one = 1;
  (void)!::write(_->stop, &one, sizeof one);
  if (_->hears.joinable()) _->hears.join();
  if (_->listens >= 0) {
    // Its name may be another one's by now, who came in this one's place: that is not taken away.
    sockaddr_un to{};
    const int s = ::socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
    ::close(_->listens);
    if (!address(_->ear, &to) || ::connect(s, reinterpret_cast<const sockaddr*>(&to), sizeof to) != 0) (void)::unlink(_->ear.c_str());
    ::close(s);
  }
  ::close(_->stop);
}

std::vector<ScreenIs> screens_now() {
  bool said = false;
  if (auto all = screens_said(&said); said) return all;
  std::vector<ScreenIs> out;
  int n = 0;
  SDL_DisplayID* const every = SDL_GetDisplays(&n);
  for (int i = 0; i < n; ++i) {
    SDL_Rect all{}, room{};
    if (!SDL_GetDisplayBounds(every[i], &all)) continue;
    if (!SDL_GetDisplayUsableBounds(every[i], &room) || room.w <= 0) room = all;
    const auto box = [](const SDL_Rect& r) { return zen::Rectangle{double(r.x), double(r.y), double(r.w), double(r.h)}; };
    const float scale = SDL_GetDisplayContentScale(every[i]);
    const char* const name = SDL_GetDisplayName(every[i]);
    out.push_back({box(all), box(room), scale > 0 ? double(scale) : 1, name ? name : ""});
  }
  SDL_free(every);
  std::ranges::sort(out, [](const ScreenIs& a, const ScreenIs& b) { return a.all.x != b.all.x ? a.all.x < b.all.x : a.all.y < b.all.y; });
  // Two alike have one name: then the socket tells nothing here, and which of them it is goes by their order.
  for (std::size_t i = 0; i < out.size(); ++i) {
    int same = 1;
    for (std::size_t k = 0; k < i; ++k) same += out[k].monitor == out[i].monitor || out[k].monitor.starts_with(out[i].monitor + "-n");
    if (same > 1 && !out[i].monitor.empty()) out[i].monitor += "-n" + std::to_string(same);
  }
  return out;
}
bool Panel::is_up() const {
  SDL_Window* const w = _->the_window();
  return !w || !(SDL_GetWindowFlags(w) & SDL_WINDOW_HIDDEN);
}
void Panel::raise() {
  if (Beside::tried) Beside::keys_to(0);
  if (SDL_Window* const w = _->the_window(); w && !(SDL_GetWindowFlags(w) & SDL_WINDOW_HIDDEN)) SDL_RaiseWindow(w);
}
zen::Rectangle Panel::box() const {
  int x = 0, y = 0, w = 0, h = 0;
  if (SDL_Window* const of = _->the_window()) SDL_GetWindowPosition(of, &x, &y), SDL_GetWindowSize(of, &w, &h);
  return {double(x), double(y), double(w), double(h)};
}
// The frame is the desktop's there, in its own colours, and what a hand does with it is the desktop's too.
void dress_frame(void*, const zen::Color&, const zen::Color&) {}
void dress_frame(std::uintptr_t, const zen::Color&, const zen::Color&) {}
void when_moved(void*, std::function<zen::Rectangle(const zen::Rectangle&, std::optional<Moves>, std::optional<Moves>)>) {}
zen::Sides unseen_of(void*) { return {}; }

std::string Panel::hotkey(const std::string&) { return {}; }
std::vector<zen::Rectangle> Panel::screens() const { return Impl::screens(); }
std::string Panel::picture() const { return {}; } // no desktop there gives a program a picture of its own window alone
void Panel::opens(const Opening& how) {
  if (std::exchange(_->how, how) == how || !on_x11()) return; // on Wayland no program puts itself anywhere
  std::int64_t x = 0, y = 0;
  where(&x, &y);
  if (SDL_Window* w = _->the_window(); w && !(SDL_GetWindowFlags(w) & SDL_WINDOW_HIDDEN)) _->put_at(w, {int(x), int(y)});
}
bool Panel::show() { return _->show(); }
bool Panel::show_at(std::int64_t x, std::int64_t y) { return _->show_over({int(x), int(y)}); }
void Panel::where(std::int64_t* x, std::int64_t* y) {
  int left = 0, top = 0, wide = 0, tall = 0;
  if (SDL_Window* w = _->the_window()) SDL_GetWindowPosition(w, &left, &top), SDL_GetWindowSize(w, &wide, &tall);
  *x = left + wide / 2, *y = top + tall / 2;
}
void Panel::on_news(std::function<void()> what) { _->news = std::move(what); }
void Panel::news() {
  if (_->news) _->news();
}
void Panel::put_away() {
  _->away = true;
  if (_->news) _->news();
}
void Panel::went() {}
void Panel::calls(const std::string&, bool) {}
bool Panel::to_hide(bool) { return std::exchange(_->away, false); }
Layers& Panel::layers() { return _->layers; }
bool Panel::to_quit() { return std::exchange(_->quit, false); }
void Panel::come_up() {}
void Panel::look() {
  if (SDL_GetTicks() - _->came_up < 300 || _->enter_was_down) _->enter_was_down = _->enter_is_down();
}
bool Panel::enter_counts() {
  return SDL_GetTicks() - _->came_up >= 300 && !_->enter_was_down;
}
double twice_within() { return 500; } // each desktop keeps it elsewhere, and this is what most of them begin with
double larger() {
  int n = 0;
  SDL_Window** all = SDL_GetWindows(&n);
  SDL_Window* w = nullptr; // the first: another one of ours may stand on a screen of another scale
  for (int i = 0; all && i < n && !w; ++i)
    if (!Beside::is(SDL_GetWindowID(all[i]))) w = all[i];
  SDL_free(all);
  if (!w) return on_x11() ? std::clamp(double(SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay())), 1.0, 4.0) : 1; // not made yet
  const double scale = SDL_GetWindowDisplayScale(w), density = SDL_GetWindowPixelDensity(w);
  return scale > 0 && density > 0 ? std::clamp(scale / density, 1.0, 4.0) : 1;
}
bool Panel::lies_over() { return on_x11(); }
void Panel::way_back(const std::string&, const zen::Color&, const zen::Color&, const zen::Color&) {}
int Panel::times_up() const { return _->times; }
void Panel::open_root(const fs::path&, const std::string&, std::int64_t) {} // there is no root here, and the session says so
std::string Panel::root_trouble() { return {}; }

void before_windows(bool) {
  SDL_SetHint(SDL_HINT_APP_ID, "weaveros");
  SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0");
}
// That the window is closed is said as that. What says "quit" here is the system, which ends this program: SIGTERM, say.
bool quit_is_the_systems() { return true; }

std::string after_run() {
  const std::vector<std::string> all = own_words();
  const auto at = std::ranges::find(all, "--run");
  if (at == all.end() || at + 1 == all.end()) return {};
  if (at + 2 == all.end()) return at[1]; // a command as it was typed
  Start each(at[1]); // or in words, by a shell
  for (auto i = at + 2; i != all.end(); ++i) each += '\0' + *i;
  return shown(each);
}

// ---- where things are ----

const Place& Place::here() {
  static const Place place = [] {
    Place p;
    std::error_code none;
    std::string own = env("HOME");
    if (own.empty())
      if (const passwd* me = ::getpwuid(::getuid())) own = me->pw_dir;
    p.programs = own;
    const std::string data = env("WEAVEROS_DATA"), home = env("WEAVEROS_HOME");
    p.data = data.empty() ? p.programs / ".weaveros" : fs::path(data);
    p.home = home.empty() ? p.data / "session" : fs::path(home);
    p.told = env("WEAVEROS_TERMINAL_TOLD");
    p.file = fs::read_symlink("/proc/self/exe", none), p.beside = p.file.parent_path();
    // Handed out built, all of it is beside this; built here, the build says where the rest is.
    p.source = p.beside, p.session = p.beside / "session";
    if (const auto said = living::read_file(p.beside.parent_path() / "where-Release.json"))
      if (const auto all = zen::Kept::from_text(*said)) {
        const auto at = [&](const char* name, fs::path& to) {
          if (const zen::Kept* v = all->find(name); v && v->as_text()) to = zen::detail::path_of(*v->as_text());
        };
        at("source", p.source), at("session", p.session);
      }
    return p;
  }();
  return place;
}

void delete_those_before() {} // a program that runs is no hindrance here: a newer one is put in its place, and it goes on

const char* had_back() { return "opening WeaverOS once more brings it back."; }
std::string called_here() {
  const passwd* me = ::getpwuid(::getuid());
  if (!me) return {};
  // The whole name of the account, where it has one: up to its first comma, and of that the first word.
  std::string whole = me->pw_gecos ? me->pw_gecos : "";
  whole = whole.substr(0, whole.find_first_of(", "));
  if (whole.empty()) whole = me->pw_name;
  return std::ranges::all_of(whole, [](unsigned char c) { return std::isalnum(c) || c == '-' || c == '_'; }) ? whole : std::string{};
}

fs::path python() {
  static const fs::path found = []() -> fs::path {
    const Found f = find_program("python3", "/");
    return f.line.substr(0, f.line.find('\0'));
  }();
  return found;
}

unsigned long own_process() { return (unsigned long)::getpid(); }
void first_size(int* wide, int* tall) { *wide = 1200, *tall = 720; }

std::string open_text(const fs::path& file) {
  const std::string name = file.string();
  char* const args[] = {const_cast<char*>("xdg-open"), const_cast<char*>(name.c_str()), nullptr};
  posix_spawnattr_t how;
  ::posix_spawnattr_init(&how);
  ::posix_spawnattr_setflags(&how, POSIX_SPAWN_SETSID);
  posix_spawn_file_actions_t files;
  ::posix_spawn_file_actions_init(&files);
  ::posix_spawn_file_actions_addclosefrom_np(&files, 3);
  pid_t id = 0;
  const int no = ::posix_spawnp(&id, args[0], &files, &how, args, environ);
  ::posix_spawn_file_actions_destroy(&files), ::posix_spawnattr_destroy(&how);
  if (no != 0) return std::string("there is no xdg-open here, which opens a text with what the person has for it: ") + std::strerror(no);
  std::thread([id] { (void)::waitpid(id, nullptr, 0); }).detach();
  return {};
}
std::string show_in_folder(const fs::path& file) { return open_text(file.parent_path()); }
std::string begin_apart(const std::vector<std::string>& words) {
  std::vector<std::string> all{Place::here().file.string()};
  all.insert(all.end(), words.begin(), words.end());
  std::vector<char*> args;
  for (std::string& each : all) args.push_back(each.data());
  args.push_back(nullptr);
  posix_spawnattr_t how;
  ::posix_spawnattr_init(&how);
  ::posix_spawnattr_setflags(&how, POSIX_SPAWN_SETSID);
  posix_spawn_file_actions_t files;
  ::posix_spawn_file_actions_init(&files);
  ::posix_spawn_file_actions_addclosefrom_np(&files, 3);
  pid_t id = 0;
  const int no = ::posix_spawn(&id, args[0], &files, &how, args.data(), environ);
  ::posix_spawn_file_actions_destroy(&files), ::posix_spawnattr_destroy(&how);
  if (no != 0) return std::strerror(no);
  std::thread([id] { (void)::waitpid(id, nullptr, 0); }).detach();
  return {};
}

unsigned long begin_program(const fs::path& program, const std::vector<std::pair<std::string, std::string>>& with, std::string* why) {
  std::vector<std::string> all;
  for (char** each = environ; *each; ++each)
    if (std::ranges::none_of(with, [&](const auto& w) { return std::string_view(*each).starts_with(w.first + "="); })) all.emplace_back(*each);
  for (const auto& [name, value] : with) all.push_back(name + "=" + value);
  std::vector<char*> its;
  for (std::string& each : all) its.push_back(each.data());
  its.push_back(nullptr);
  std::string file = program.string();
  char* const args[] = {file.data(), nullptr};
  posix_spawnattr_t how;
  ::posix_spawnattr_init(&how);
  ::posix_spawnattr_setflags(&how, POSIX_SPAWN_SETSID);
  posix_spawn_file_actions_t files;
  ::posix_spawn_file_actions_init(&files);
  ::posix_spawn_file_actions_addclosefrom_np(&files, 3);
  pid_t id = 0;
  const int no = ::posix_spawn(&id, args[0], &files, &how, args, its.data());
  ::posix_spawn_file_actions_destroy(&files), ::posix_spawnattr_destroy(&how);
  if (no != 0) return *why = std::strerror(no), 0;
  std::thread([id] { (void)::waitpid(id, nullptr, 0); }).detach();
  return (unsigned long)id;
}
bool still_runs(unsigned long program) { return program && ::kill(pid_t(program), 0) == 0; }

} // namespace terminal
