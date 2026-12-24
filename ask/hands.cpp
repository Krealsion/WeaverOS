#include "hands.hpp"

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/extensions/XInput2.h>

#include <dlfcn.h>

#include <algorithm>
#include <cstring>
#include <deque>

namespace ask {

namespace {
int no_matter(Display*, XErrorEvent*) { return 0; }
} // namespace

struct Hands::Impl {
  // X11's libraries are SDL's to load, and not there on every desktop: so by name, as SDL does.
  void *x11 = ::dlopen("libX11.so.6", RTLD_NOW), *xi = ::dlopen("libXi.so.6", RTLD_NOW);
#define X(from, name) decltype(&::name) name = reinterpret_cast<decltype(&::name)>(from ? ::dlsym(from, #name) : nullptr)
  X(x11, XOpenDisplay); X(x11, XCloseDisplay); X(x11, XQueryExtension); X(x11, XSync); X(x11, XPending); X(x11, XNextEvent); X(x11, XGetEventData);
  X(x11, XFreeEventData); X(x11, XInternAtom); X(x11, XFree); X(x11, XDefaultRootWindow); X(x11, XSetErrorHandler);
  X(xi, XIQueryVersion); X(xi, XISelectEvents); X(xi, XIGetProperty);
#undef X
  Display* own = nullptr; ///< a connection beside SDL's: what each device does is told to it, whoever has the keyboard
  int input = 0, dropped = 0;
  bool takes = false, now = false; ///< `now`: what SDL is about to hear is a program's
  std::deque<bool> whose;          ///< of each press in SDL's queue
  struct Pressed {
    Time time;
    int which, device;
  };
  std::deque<Pressed> pressed;

  bool open() {
    if (!XOpenDisplay || !XGetEventData || !XISelectEvents || !XIGetProperty || !(own = XOpenDisplay(nullptr))) return false;
    int event = 0, error = 0, major = 2, minor = 2;
    if (!XQueryExtension(own, "XInputExtension", &input, &event, &error) || XIQueryVersion(own, &major, &minor) != Success) return false;
    unsigned char mask[XIMaskLen(XI_LASTEVENT)] = {};
    XISetMask(mask, XI_RawKeyPress), XISetMask(mask, XI_RawButtonPress);
    XIEventMask what{XIAllMasterDevices, int(sizeof mask), mask};
    XISelectEvents(own, XDefaultRootWindow(own), &what, 1);
    XSync(own, False);
    return true;
  }
  /// The device that this press came from, as its time and its key or button say; 0 when none told of it.
  int device_of(Time time, int which) {
    XSync(own, False); // what the server told before it told SDL is here now
    while (XPending(own)) {
      XEvent e;
      XNextEvent(own, &e);
      if (e.type != GenericEvent || e.xcookie.extension != input || !XGetEventData(own, &e.xcookie)) continue;
      const auto* raw = static_cast<const XIRawEvent*>(e.xcookie.data);
      pressed.push_back({raw->time, raw->detail, raw->sourceid});
      XFreeEventData(own, &e.xcookie);
    }
    while (pressed.size() > 200) pressed.pop_front();
    const auto it = std::ranges::find_if(pressed, [&](const Pressed& p) { return p.time == time && p.which == which; });
    return it == pressed.end() ? 0 : it->device;
  }
  bool is_none(int device) {
    const Atom named = XInternAtom(own, "XTEST Device", True);
    if (device == 0 || named == None) return false;
    Atom type = None;
    int form = 0;
    unsigned long n = 0, left = 0;
    unsigned char* data = nullptr;
    const auto before = XSetErrorHandler(no_matter); // it may be gone since
    const bool got = XIGetProperty(own, device, named, 0, 1, False, XA_INTEGER, &type, &form, &n, &left, &data) == Success;
    XSync(own, False), XSetErrorHandler(before);
    const bool yes = got && data && n > 0 && data[0] != 0;
    if (data) XFree(data);
    return yes;
  }

  static bool SDLCALL look(void* self, XEvent* e) {
    Impl& me = *static_cast<Impl*>(self);
    me.now = false;
    int device = 0;
    if (e->type == KeyPress) device = me.device_of(e->xkey.time, int(e->xkey.keycode));
    else if (e->type == ButtonPress) device = me.device_of(e->xbutton.time, int(e->xbutton.button));
    else if (e->type == GenericEvent && e->xcookie.extension == me.input && (e->xcookie.evtype == XI_KeyPress || e->xcookie.evtype == XI_ButtonPress)) {
      if (e->xcookie.data) device = static_cast<const XIDeviceEvent*>(e->xcookie.data)->sourceid; // SDL has read it before it asks
    } else return true;
    if (!e->xany.send_event && !me.is_none(device)) return true;
    me.now = me.takes;
    return me.takes || (++me.dropped, false);
  }
  /// SDL puts what it made of that into its queue before it asks for the next, and says so here.
  static bool SDLCALL queued(void* self, SDL_Event* e) {
    Impl& me = *static_cast<Impl*>(self);
    if (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) me.whose.push_back(me.now);
    return true;
  }
  ~Impl() {
    SDL_SetX11EventHook(nullptr, nullptr);
    SDL_RemoveEventWatch(queued, this);
    if (own) XCloseDisplay(own);
  }
};

Hands::Hands() : _(std::make_unique<Impl>()) {
  const char* driver = SDL_GetCurrentVideoDriver();
  if (driver && std::strcmp(driver, "x11") == 0 && _->open()) SDL_SetX11EventHook(Impl::look, _.get());
  SDL_AddEventWatch(Impl::queued, _.get());
}
Hands::~Hands() = default;
int Hands::dropped() const { return _->dropped; }
void Hands::take(bool yes) { _->takes = yes; }
bool Hands::a_program() {
  if (_->whose.empty()) return false;
  const bool yes = _->whose.front();
  _->whose.pop_front();
  return yes;
}

} // namespace ask
