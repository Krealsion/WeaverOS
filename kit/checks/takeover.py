"""takeover: the last look before a release. A hand (hand.py) does the walks of the checks on the real screen, with the real pointer
and the real keyboard, in a WeaverOS of its own, while its person sits there and watches.

    python kit/checks/takeover.py              says what it would do, and asks for a word; anything else than that word leaves all as it is
    python kit/checks/takeover.py --says       only says it

It is begun by a person, by hand, in a terminal, and by nothing else: where a program or an agent started it, it says so and ends. Then
it waits ten seconds. **Any key and any movement of the mouse ends it at once**, before it begins and while it goes.

- It sees who moved. What a program sends is marked by the system: under X11 it comes from the devices called XTEST, on Windows from no
  device at all. Whatever comes from another one is the person's. And before each step the pointer has to be where the hand put it.
- It presses and types only while its own window is the one in front, and only while its own window is what lies under the pointer.
  It looks before each press and each key. When something else comes to the front, it stops. When something lies over the place, as a
  notice does, it waits for up to ten seconds until that has gone, and stops then. When it does not find what it looks for, it stops too:
  a hand that does not know where it is presses nothing.
- When the screen is locked, or Windows asks something on its own dark screen, it stops.
- As it ends, however it does, no key and no button is left down, the pointer is back where it was, the window that had the keyboard has
  it again, and its own terminal and session are gone. What it holds down comes up in the very moment that the person moves, and not when
  the hand would have come to it. The clipboard it never touches, and it says whether that is so.
- It never lasts longer than it said beforehand.
- What it leaves is a page with a picture of its own window after each step. Of a step that was stopped there is no picture, as something
  of the person's may have been in it.

**On Windows this has never been run.** It was written, and read once more. Under X11 it was tried on a display that no screen shows,
with a person played by that display's own mouse and keyboard: `python weaveros.py test --only taken`.
"""
import argparse
import html
import json
import os
import random
import secrets
import shutil
import signal
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import own  # noqa: E402
from hand import Eyes, Hand, Unseen, X11Body, drawn_on_windows  # noqa: E402
from system import WINDOWS  # noqa: E402

COUNTS, WAITS, LONGEST = 10, 10, 240  # seconds: before it begins, for something that lies over the place, and all of it at most
WORDS = "river mill garden bridge lantern meadow harbour orchard".split()
#: Who may have started it. Everything else between this and the system is a program that did.
BY_HAND = {"bash", "zsh", "fish", "sh", "dash", "nu", "pwsh", "powershell", "cmd", "windowsterminal", "openconsole", "conhost", "explorer", "weaveros", "xterm", "konsole", "gnome-terminal-", "ptyxis", "ptyxis-agent",
           "kitty", "alacritty", "foot", "wezterm-gui", "tmux: server", "screen", "login", "systemd", "init", "gnome-shell", "plasmashell", "userinit", "winlogon"}
AGENTS = ("CLAUDECODE", "CLAUDE_CODE_ENTRYPOINT", "CODEX_SANDBOX", "GEMINI_CLI", "CI", "GITHUB_ACTIONS", "WEAVEROS_CHECK", "WEAVEROS_MAY_END_WITH_ME")


class Stopped(Exception):
    """Why it goes no further, in words for the person."""


# ---- who began it ----

def parents():
    """The names of the programs that this one comes from, from the nearest to the first."""
    if WINDOWS:
        import ctypes as C
        import ctypes.wintypes as W

        class Entry(C.Structure):
            _fields_ = [("size", W.DWORD), ("_u", W.DWORD), ("pid", W.DWORD), ("_h", C.c_void_p), ("_m", W.DWORD), ("_t", W.DWORD), ("parent", W.DWORD), ("_p", C.c_long), ("_f", W.DWORD), ("file", W.WCHAR * 260)]
        k = C.WinDLL("kernel32")
        k.CreateToolhelp32Snapshot.restype = W.HANDLE
        k.Process32FirstW.argtypes = k.Process32NextW.argtypes = [W.HANDLE, C.POINTER(Entry)]
        k.CloseHandle.argtypes = [W.HANDLE]
        all_, snap, e = {}, k.CreateToolhelp32Snapshot(2, 0), Entry()
        e.size = C.sizeof(Entry)
        more = k.Process32FirstW(snap, C.byref(e))
        while more:
            all_[e.pid] = (e.parent, e.file)
            more = k.Process32NextW(snap, C.byref(e))
        k.CloseHandle(snap)

        def began(pid):
            k.OpenProcess.restype = W.HANDLE
            h, times = k.OpenProcess(0x1000, False, pid), [W.FILETIME() for _ in range(4)]
            if not h:
                return 0
            k.GetProcessTimes(W.HANDLE(h), *map(C.byref, times)), k.CloseHandle(h)
            return times[0].dwHighDateTime << 32 | times[0].dwLowDateTime

        def look(pid):
            """The parent that is said may have ended long ago, and its number be another's now: that one began later than its child."""
            parent, name = all_.get(pid, (0, ""))
            if name.lower() == "explorer.exe" or parent and began(parent) > (began(pid) or 1 << 64):
                parent = 0  # the desktop itself, or nobody that is still there
            return (parent, name) if name else None
    else:
        def look(pid):
            try:
                with open("/proc/%d/stat" % pid) as f:
                    said = f.read()
            except OSError:
                return None
            return int(said.rsplit(")", 1)[1].split()[1]), said.split("(", 1)[1].rsplit(")", 1)[0]
    out, at, seen = [], look(os.getpid()), set()
    while at and at[0] > 0 and at[0] not in seen:
        seen.add(at[0])
        pid, at = at[0], look(at[0])
        if at:
            out.append(at[1])
    return out


def begun_by_a_program():
    """What stands against it that a person typed this line; or nothing."""
    for name in AGENTS:
        if os.environ.get(name):
            return "it was started where an agent or a check works (%s is set)" % name
    if not (sys.stdin and sys.stdin.isatty() and sys.stdout.isatty()):
        return "nobody can type here: it was started by a program, or what it says goes elsewhere"
    for name in parents():
        plain = name.lower().removesuffix(".exe")
        if plain not in BY_HAND and not plain.startswith(("systemd", "init", "relay(", "sessionleader")):  # the last ones are WSL's
            return "'%s' started it, and that is no terminal and no shell" % name
    return ""


# ---- the screen ----

class X11Screen:
    """The display that the person sits at. What a program sends to it comes from the devices called XTEST, and nothing else does."""

    def __init__(self):
        import ctypes as C
        self.C, self.env = C, dict(os.environ)
        x = C.CDLL("libX11.so.6")
        x.XInitThreads()  # one of them listens
        self.calm = C.CFUNCTYPE(C.c_int, C.c_void_p, C.c_void_p)(lambda d, e: 0)
        x.XSetErrorHandler(self.calm)  # a window that went away meanwhile is no reason to end here, with a button down
        if os.environ.get("WAYLAND_DISPLAY") or not os.environ.get("DISPLAY"):
            raise Stopped("under Wayland no program can move the pointer, and that is good: this goes on X11 alone")
        self.body = X11Body(self, as_program=True)
        self.x, self.d = self.body.lib[0], self.body.on
        self.window = self.frame = 0
        self.touches, self.keys, self.going, self.at_once = [], 0, True, None
        self.ready = threading.Event()
        threading.Thread(target=self._listens, daemon=True).start()
        if not self.ready.wait(5):
            raise Stopped("nothing is heard of the mouse and the keyboard here, so nobody could stop it")

    desktop = property(lambda self: self)
    display = property(lambda self: self)
    kind = "x11"

    def ask(self, *words):
        return subprocess.run(words, env=self.env, capture_output=True, text=True).stdout.strip()

    def _listens(self):
        """What comes from a device of the person's own, in a line to the display that only listens."""
        C = self.C
        x, xi, _ = self.body.lib
        d = C.c_void_p(x.XOpenDisplay(self.env["DISPLAY"].encode()))
        ours = {int(self.ask("xinput", "list", "--id-only", "Virtual core XTEST " + n)) for n in ("pointer", "keyboard")}

        class Mask(C.Structure):
            _fields_ = [("device", C.c_int), ("size", C.c_int), ("mask", C.POINTER(C.c_ubyte))]

        class Cookie(C.Structure):
            _fields_ = [("type", C.c_int), ("serial", C.c_ulong), ("sent", C.c_int), ("display", C.c_void_p), ("extension", C.c_int), ("kind", C.c_int), ("cookie", C.c_uint), ("data", C.c_void_p)]

        class Raw(C.Structure):
            _fields_ = [("type", C.c_int), ("serial", C.c_ulong), ("sent", C.c_int), ("display", C.c_void_p), ("extension", C.c_int), ("kind", C.c_int), ("time", C.c_ulong), ("device", C.c_int), ("source", C.c_int)]
        bits = (C.c_ubyte * 4)()
        for kind in (13, 15, 17):  # a key down, a button down, a movement; of the keys and buttons that come up it hears nothing
            bits[kind >> 3] |= 1 << (kind & 7)
        major, minor = C.c_int(2), C.c_int(2)
        xi.XIQueryVersion(d, C.byref(major), C.byref(minor))
        xi.XISelectEvents(d, C.c_ulong(self.body.root), C.byref(Mask(1, 4, bits)), 1)
        x.XSync(d, 0)
        self.ready.set()
        event = (C.c_long * 24)()
        while self.going:
            x.XNextEvent(d, event)
            e = C.cast(event, C.POINTER(Cookie)).contents
            if e.type == 35 and x.XGetEventData(d, C.byref(e)):
                raw = C.cast(e.data, C.POINTER(Raw)).contents
                if raw.source not in ours:
                    self.keys += raw.kind == 13
                    self.hears({13: "a key was pressed", 15: "a button of the mouse was pressed", 17: "the mouse was moved"}[raw.kind])
                x.XFreeEventData(d, C.byref(e))

    def hears(self, what):
        self.touches.append((time.monotonic(), what))
        if self.at_once:
            self.at_once()

    def locked(self):
        return ""  # a lock under X11 is a window over all others, and that is seen as one

    def pointer(self):
        C, out = self.C, [self.C.c_int() for _ in range(4)]
        root, child, mask = C.c_ulong(), C.c_ulong(), C.c_uint()
        self.x.XQueryPointer(self.d, C.c_ulong(self.body.root), C.byref(root), C.byref(child), *[C.byref(o) for o in out], C.byref(mask))
        self.under = child.value
        return out[0].value, out[1].value

    def takes(self, pid):
        """This program's window is the one it works in."""
        found = [w for w in self.ask("xdotool", "search", "--onlyvisible", "--pid", str(pid)).split() if self.ask("xdotool", "getwindowname", w).startswith("WeaverOS")]
        if not found:
            return False
        C, self.window = self.C, int(found[-1])
        at = self.window
        while True:  # what the window manager put around it
            root, parent, children, n = C.c_ulong(), C.c_ulong(), C.POINTER(C.c_ulong)(), C.c_uint()
            self.x.XQueryTree(self.d, C.c_ulong(at), C.byref(root), C.byref(parent), C.byref(children), C.byref(n))
            if not parent.value or parent.value == root.value:
                break
            at = parent.value
        self.frame = at
        return True

    def front(self):
        """Whether its own window has the keyboard; else the name of the one that has."""
        w, how = self.C.c_ulong(), self.C.c_int()
        self.x.XGetInputFocus(self.d, self.C.byref(w), self.C.byref(how))
        self.has = w.value
        return "" if w.value == self.window else "'%s'" % self.ask("xdotool", "getwindowname", str(w.value)) if w.value > 1 else "nothing"

    def over(self):
        """Whether something else than its own window lies under the pointer."""
        self.pointer()
        return self.under != self.frame

    def covered(self):
        """Whether anything lies over its own window, wherever: then no picture is kept, as it would have that in it."""
        C, x = self.C, self.x

        class About(C.Structure):
            _fields_ = [(n, C.c_int) for n in ("x", "y", "wide", "tall", "rim", "depth")] + [("visual", C.c_void_p), ("root", C.c_ulong)] + [(n, C.c_int) for n in ("kind", "bits", "win", "backing")] + [
                ("planes", C.c_ulong), ("pixel", C.c_ulong), ("under", C.c_int), ("colours", C.c_ulong), ("installed", C.c_int), ("shown", C.c_int), ("_more", C.c_long * 12)]
        root, parent, all_, n, a = C.c_ulong(), C.c_ulong(), C.POINTER(C.c_ulong)(), C.c_uint(), About()
        x.XQueryTree(self.d, C.c_ulong(self.body.root), C.byref(root), C.byref(parent), C.byref(all_), C.byref(n))
        them = list(all_[:n.value])  # from the lowest to the uppermost
        left, top, wide, tall = self.box()
        for w in them[them.index(self.frame) + 1:] if self.frame in them else them:
            if x.XGetWindowAttributes(self.d, C.c_ulong(w), C.byref(a)) and a.shown == 2 and a.kind == 1 and a.x < left + wide and a.y < top + tall and a.x + a.wide > left and a.y + a.tall > top:
                return True
        return False

    def box(self):
        said = dict(line.split("=", 1) for line in self.ask("xdotool", "getwindowgeometry", "--shell", str(self.window)).splitlines() if "=" in line)
        return tuple(int(said[k]) for k in ("X", "Y", "WIDTH", "HEIGHT"))

    def before(self):
        """What is to be as it was."""
        self.window = 0
        self.front()
        return {"pointer": self.pointer(), "front": self.has, "clipboard": self.x.XGetSelectionOwner(self.d, self.C.c_ulong(self.x.XInternAtom(self.d, b"CLIPBOARD", 0)))}

    def gives_front(self, was):
        if was["front"] > 1:
            self.ask("xdotool", "windowactivate", str(was["front"]))

    def picture(self):
        return self.body.picture()

    def does(self, *what):
        self.body.does(*what)


class WindowsScreen:
    """Windows' own desktop. NEVER RUN: written to the same measure as the one for X11, and read once more."""

    def __init__(self):
        import ctypes as C
        import ctypes.wintypes as W
        self.C, self.W = C, W
        u = self.u = C.WinDLL("user32", use_last_error=True)
        self.k = C.WinDLL("kernel32", use_last_error=True)
        u.SetProcessDpiAwarenessContext.argtypes = [C.c_void_p]
        u.SetProcessDpiAwarenessContext(C.c_void_p(-4))  # its places are the screen's own pixels, on each of several screens
        u.SetThreadDpiAwarenessContext.argtypes = [C.c_void_p]
        u.SetThreadDpiAwarenessContext(C.c_void_p(-4))  # where Python has said already how it is, this counts

        class Mouse(C.Structure):
            _fields_ = [("x", W.LONG), ("y", W.LONG), ("data", W.DWORD), ("flags", W.DWORD), ("time", W.DWORD), ("extra", C.c_size_t)]

        class Key(C.Structure):
            _fields_ = [("vk", W.WORD), ("scan", W.WORD), ("flags", W.DWORD), ("time", W.DWORD), ("extra", C.c_size_t)]

        class Either(C.Union):
            _fields_ = [("mouse", Mouse), ("key", Key)]

        class Input(C.Structure):
            _fields_ = [("type", W.DWORD), ("is_", Either)]
        self.Mouse, self.Key, self.Either, self.Input = Mouse, Key, Either, Input
        u.SendInput.argtypes = [W.UINT, C.POINTER(Input), C.c_int]
        for name in ("GetForegroundWindow", "OpenInputDesktop", "WindowFromPoint", "GetAncestor"):
            getattr(u, name).restype = W.HWND
        u.WindowFromPoint.argtypes, u.GetAncestor.argtypes = [W.POINT], [W.HWND, W.UINT]
        u.CloseDesktop.argtypes, u.GetUserObjectInformationW.argtypes = [W.HANDLE], [W.HANDLE, C.c_int, C.c_void_p, W.DWORD, C.POINTER(W.DWORD)]
        u.GetWindowThreadProcessId.argtypes, u.IsWindowVisible.argtypes = [W.HWND, C.POINTER(W.DWORD)], [W.HWND]
        u.GetWindowTextW.argtypes, u.GetWindowRect.argtypes = [W.HWND, W.LPWSTR, C.c_int], [W.HWND, C.POINTER(W.RECT)]
        u.SetForegroundWindow.argtypes, u.IsWindow.argtypes = [W.HWND], [W.HWND]
        u.VkKeyScanW.argtypes, u.VkKeyScanW.restype = [W.WCHAR], C.c_short
        self.window, self.touches, self.keys, self.going, self.at_once, self.ready = 0, [], 0, True, None, threading.Event()
        threading.Thread(target=self._listens, daemon=True).start()
        if not self.ready.wait(5):
            raise Stopped("nothing is heard of the mouse and the keyboard here, so nobody could stop it")

    def _listens(self):
        """Raw input: a window that nobody sees is told of all that a device does. It stands in nobody's way, as a hook would: the mouse
        is no slower for it. What SendInput sends has no device."""
        C, W, u, k = self.C, self.W, self.u, self.k

        class Device(C.Structure):
            _fields_ = [("page", W.USHORT), ("usage", W.USHORT), ("flags", W.DWORD), ("window", W.HWND)]

        class Head(C.Structure):
            _fields_ = [("type", W.DWORD), ("size", W.DWORD), ("device", W.HANDLE), ("w", W.WPARAM)]

        class Class(C.Structure):
            _fields_ = [("style", W.UINT), ("proc", C.c_void_p), ("a", C.c_int), ("b", C.c_int), ("instance", W.HANDLE), ("icon", W.HANDLE), ("cursor", W.HANDLE), ("ground", W.HANDLE), ("menu", W.LPCWSTR), ("name", W.LPCWSTR)]
        Proc = C.WINFUNCTYPE(C.c_ssize_t, W.HWND, W.UINT, W.WPARAM, W.LPARAM)
        u.DefWindowProcW.restype, u.DefWindowProcW.argtypes = C.c_ssize_t, [W.HWND, W.UINT, W.WPARAM, W.LPARAM]
        u.GetRawInputData.argtypes = [W.HANDLE, W.UINT, C.c_void_p, C.POINTER(W.UINT), W.UINT]
        u.CreateWindowExW.restype = W.HWND
        u.CreateWindowExW.argtypes = [W.DWORD, W.LPCWSTR, W.LPCWSTR, W.DWORD, C.c_int, C.c_int, C.c_int, C.c_int, W.HWND, W.HANDLE, W.HANDLE, C.c_void_p]
        k.GetModuleHandleW.restype, k.GetModuleHandleW.argtypes = W.HANDLE, [W.LPCWSTR]

        def hears(w, m, a, b):
            if m == 0xFF:  # WM_INPUT
                size = W.UINT(256)
                data = C.create_string_buffer(256)
                if u.GetRawInputData(W.HANDLE(b), 0x10000003, data, C.byref(size), C.sizeof(Head)) not in (0, 0xFFFFFFFF, -1):
                    head = C.cast(data, C.POINTER(Head)).contents
                    rest = data.raw[C.sizeof(Head):]
                    if head.device:
                        if head.type == 1 and not int.from_bytes(rest[2:4], "little") & 1:  # RAWKEYBOARD: code, flags; 1 is up
                            self.keys += 1
                            self.hears("a key was pressed")
                        elif head.type == 0:  # RAWMOUSE: flags, two bytes of nothing, buttons, ..., x at 12, y at 16
                            pressed = int.from_bytes(rest[4:6], "little") & 0xD55  # each button as it goes down, and both wheels
                            moved = rest[12:20] != b"\0" * 8
                            if pressed or moved:
                                self.hears("a button of the mouse was pressed" if pressed else "the mouse was moved")
            return u.DefWindowProcW(w, m, a, b)
        self.proc = Proc(hears)  # for as long as the window is there
        me = k.GetModuleHandleW(None)
        u.RegisterClassW.argtypes = [C.POINTER(Class)]
        u.RegisterClassW(C.byref(Class(0, C.cast(self.proc, C.c_void_p), 0, 0, me, None, None, None, None, "WeaverOS takeover")))
        w = u.CreateWindowExW(0, "WeaverOS takeover", "", 0, 0, 0, 0, 0, W.HWND(-3), None, me, None)
        both = (Device * 2)(Device(1, 2, 0x100, w), Device(1, 6, 0x100, w))  # the mouse and the keyboard, also while another window is in front
        u.RegisterRawInputDevices.argtypes = [C.POINTER(Device), W.UINT, W.UINT]
        if not w or not u.RegisterRawInputDevices(both, 2, C.sizeof(Device)):
            return
        self.ready.set()
        m = W.MSG()
        while self.going and u.GetMessageW(C.byref(m), None, 0, 0) > 0:
            u.DispatchMessageW(C.byref(m))

    hears = X11Screen.hears

    def locked(self):
        """The desktop that has the mouse is another one, or nobody's to open: a lock, or the question for administrator rights."""
        d = self.u.OpenInputDesktop(0, False, 1)
        if not d:
            return "the screen is locked, or Windows asks something"
        name = self.C.create_unicode_buffer(100)
        self.u.GetUserObjectInformationW(d, 2, name, 200, None)
        self.u.CloseDesktop(d)
        return "" if name.value == "Default" else "Windows shows its screen '%s'" % name.value

    def pointer(self):
        p = self.W.POINT()
        self.u.GetCursorPos(self.C.byref(p))
        return p.x, p.y

    def _of(self, w):
        pid = self.W.DWORD()
        self.u.GetWindowThreadProcessId(self.W.HWND(w), self.C.byref(pid))
        return pid.value

    def _name(self, w):
        name = self.C.create_unicode_buffer(200)
        self.u.GetWindowTextW(self.W.HWND(w), name, 200)
        return "'%s'" % name.value

    def takes(self, pid):
        found, C, W = [], self.C, self.W

        def each(w, _):
            if self._of(w) == pid and self.u.IsWindowVisible(W.HWND(w)) and self._name(w).startswith("'WeaverOS"):
                found.append(w)
            return True
        self.u.EnumWindows(C.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)(each), 0)
        self.window, self.pid = (found[0], pid) if found else (0, pid)
        return bool(found)

    def front(self):
        w = self.u.GetForegroundWindow()
        return "" if w and w == self.window else self._name(w) if w else "nothing"

    def over(self):
        w = self.u.WindowFromPoint(self.W.POINT(*self.pointer()))
        return self.u.GetAncestor(self.W.HWND(w), 2) != self.window

    def covered(self):
        return False  # its picture is of its own window alone, whatever lies over that

    def box(self):
        r = self.W.RECT()
        self.u.GetWindowRect(self.W.HWND(self.window), self.C.byref(r))
        return r.left, r.top, r.right - r.left, r.bottom - r.top

    def before(self):
        return {"pointer": self.pointer(), "front": self.u.GetForegroundWindow(), "clipboard": self.u.GetClipboardSequenceNumber()}

    def gives_front(self, was):
        """By then its own window is gone, and Windows has most often given the keyboard back by itself: whom it lets take it is its own affair."""
        if was["front"] and self.u.GetForegroundWindow() != was["front"] and self.u.IsWindow(self.W.HWND(was["front"])):
            self.u.SetForegroundWindow(self.W.HWND(was["front"]))

    def picture(self):
        """Its own window as it is on the screen."""
        w, h = self.box()[2:]
        return w, h, drawn_on_windows(self.window, w, h)

    def does(self, what, *more):
        C, one = self.C, self.Input()
        if what in ("to", "down", "up"):
            one.type, m = 0, self.Mouse()
            if what == "to":
                left, top, wide, tall = (self.u.GetSystemMetrics(n) for n in (76, 77, 78, 79))  # all screens together
                m.x, m.y = (int(((at - begins) * 65536 + 32768) // long_) for at, begins, long_ in ((more[0], left, wide), (more[1], top, tall)))
                m.flags = 0x8000 | 0x4000 | 0x0001  # absolute, over all screens, a movement
            else:
                m.flags = {1: 0x2, 3: 0x8}[more[0]] << (what == "up")
            one.is_.mouse = m
        else:
            name, down = more
            codes = {"enter": 0x0D, "escape": 0x1B, "back": 8, "tab": 9, "space": 0x20, "left": 0x25, "up": 0x26, "right": 0x27, "down": 0x28, "home": 0x24, "end": 0x23, "pageup": 0x21, "pagedown": 0x22,
                     "ctrl": 0x11, "shift": 0x10, "alt": 0x12, **{"f%d" % n: 0x6F + n for n in range(1, 13)}}
            code = codes[name] if name in codes else self.u.VkKeyScanW(name) & 0xFF  # by the keyboard that the person has
            far = name in ("left", "up", "right", "down", "home", "end", "pageup", "pagedown")  # else they are those of the block of numbers
            one.type, one.is_.key = 1, self.Key(code, self.u.MapVirtualKeyW(code, 0), (0 if down else 2) | far, 0, 0)
        if self.u.SendInput(1, C.byref(one), C.sizeof(self.Input)) != 1:
            raise Stopped("Windows did not take what was sent: a window with more rights is in front")


# ---- between the hand and the screen ----

class Guard:
    """The body of the hand. It looks before each thing that is sent, and nothing goes past it."""

    def __init__(self, screen, longest=LONGEST):
        self.screen, self.put, self.down, self.lock = screen, None, set(), threading.RLock()
        self.since, self.until, self.origin, self.waited, self.ended = time.monotonic(), time.monotonic() + longest, (0, 0), 0.0, False
        screen.at_once = self.touched

    def touched(self):
        """The person moved: from here on nothing is sent any more, and what the hand holds down comes up. Said by whoever listens, in that moment."""
        if time.monotonic() > self.since:
            with self.lock:
                self.ended = True
                try:
                    self.lets_go()
                except Stopped:  # the screen is locked in this very moment: it is tried again until it can be (gives_back)
                    pass

    def moved(self):
        return next((why for at, why in self.screen.touches if at > self.since), "")

    def waits(self, test, seconds, why):
        """For something of its own that comes up. The person can end that too."""
        end = min(self.until, time.monotonic() + seconds)
        while not test():
            if self.moved():
                raise Stopped("you stopped it: " + self.moved())
            if time.monotonic() > end:
                raise Stopped(why())
            time.sleep(0.05)

    def fine(self, press=False):
        """Whether it may go on; else it says why not, and that is the end of it."""
        s = self.screen
        if self.moved():
            raise Stopped("you stopped it: " + self.moved())
        if time.monotonic() > self.until:
            raise Stopped("it took longer than it said")
        if why := s.locked():
            raise Stopped(why)
        off = lambda: self.put and max(abs(a - b) for a, b in zip(s.pointer(), self.put)) > 1  # noqa: E731
        soon = time.monotonic() + 0.03  # until the system has it there
        while off():
            if time.monotonic() > soon:
                raise Stopped("the pointer is not where the hand left it: somebody or something else moves it")
        if why := s.front():
            raise Stopped("%s came to the front" % why)
        if press and s.over():
            end = time.monotonic() + WAITS
            while s.over():
                self.fine()
                if time.monotonic() > end:
                    raise Stopped("something lies over the place, and did not go")
                time.sleep(0.05)
                self.waited += 0.05

    def size(self):
        x, y, w, h = self.screen.box()
        self.origin = (x, y)
        return w, h

    def picture(self):
        self.fine()
        wide, tall, data = self.screen.picture()
        x, y, w, h = self.screen.box()
        self.origin = (x, y)
        if (wide, tall) == (w, h):
            return wide, tall, data
        return w, h, b"".join(data[(r * wide + x) * 4:(r * wide + x + w) * 4] for r in range(y, y + h))

    def does(self, what, *more):
        self.fine(press=what == "down" or what == "key" and more[1])
        if what == "to":
            more = (self.origin[0] + int(more[0]), self.origin[1] + int(more[1]))
        with self.lock:
            if self.ended:
                self.fine()
            self.screen.does(what, *more)
            if what == "to":
                self.put = more
            elif what == "down" or what == "key" and more[1]:
                self.down.add((what, more[0]))
            else:
                self.down.discard(("down", more[0]) if what == "up" else ("key", more[0]))
        if what == "key" and more[1] and (why := self.screen.front()):  # it went in the very moment
            raise Stopped("%s came to the front as '%s' was pressed" % (why, more[0]))

    def gives_back(self, was):
        """All up, and the pointer where it was. While the screen is locked nothing can be sent: it waits for that, however long."""
        said = False
        while True:
            try:
                self.lets_go()
                if self.put:
                    self.screen.does("to", *was["pointer"])
                return
            except Stopped as e:
                if not said:
                    print("What it held down could not be let go yet: %s. It tries until it can." % e, flush=True)
                said = True
                time.sleep(0.5)

    def lets_go(self):
        """No key and no button is left down. That is sent whatever is in front: what goes up does nothing by itself."""
        with self.lock:
            for what, which in list(self.down):
                self.screen.does("up", which) if what == "down" else self.screen.does("key", which, 0)
            self.down.clear()


# ---- what it does ----

def walk():
    """(what the person is told, what the hand does, what is to be on the picture then)."""
    TITLES, LEFT = (0, 28, 5000, 32), (0, 0.5, 0.3, 0.14)
    left = lambda h: tuple(n * of for n, of in zip(LEFT, h.body.size() * 2))  # noqa: E731
    title = lambda h, words: h.eyes.find(words, within=TITLES)  # noqa: E731

    def runs(h):
        spot = h.sees("who ada", last=True, within=h.eyes.place(h.sees("You", within=TITLES)))
        h.clicks(h.opens(lambda: h.clicks(spot, button=3), "Run it")[1])

    def pulls(h):
        x, y, w, t = h.eyes.place(h.sees("Letters", within=left(h)))
        h.pulls(h.sees("Agents", within=TITLES), (x + w * 0.3, y + t * 0.8, w * 0.4, t * 0.16), "under Letters", says="Agents below Letters")

    def under(h):
        a, b = h.eyes.find("Agents", within=(0, 0.5 * h.body.size()[1], 0.3 * h.body.size()[0], 5000)), h.eyes.find("Letters", within=left(h))
        return a and b and a.box[1] > b.box[1] + 40
    return [
        ("go to its own window, and press F11, so that it has the whole screen", lambda h: (h.goes(h.eyes.whole()), h.presses("f11")), lambda h: title(h, "Agents") and title(h, "You")),
        ("press Ctrl+F and type `river`, which looks for a letter", lambda h: h.types("river", behind=("f", "ctrl")), lambda h: h.eyes.find("find > river")),
        ("press Escape until it is back", lambda h: (h.presses("escape"), time.sleep(0.5), h.presses("escape")), lambda h: title(h, "Agents") and not h.eyes.find("find > river")),
        ("open the menu of a command in a letter, and choose `Run it`", runs, lambda h: h.eyes.find("joshua who ada") or h.eyes.find("ada is")),
        ("pull one place under another by its title", pulls, under),
        ("take that back by Alt+Shift+Z", lambda h: h.presses("z", "alt", "shift"), lambda h: title(h, "Agents")),
        ("make a place as large as the window by a double click on its title", lambda h: h.clicks(h.sees("Letters", within=left(h)), times=2), lambda h: title(h, "Letters") and not title(h, "Agents")),
        ("and go back by Alt+Enter", lambda h: h.presses("enter", "alt"), lambda h: title(h, "Agents")),
    ]


class Trial:
    """A terminal and a session of its own, with a data folder of its own: what the person has open is not touched, and not asked either."""

    def __init__(self):
        import panels
        import trial
        from terminal import PROGRAM
        self.data = own.folder("takeover")
        self.s = trial.Trial("takeover", home=os.path.join(self.data, "session"))
        rows = [{"name": "joshua", "credential": secrets.token_hex(12), "person": True, "readers": ["vision"]}] + [{"name": n, "credential": secrets.token_hex(12)} for n in ("vision", "ada", "grace")]
        self.s.write("guests.json", {"listen": self.s.port, "guests": rows})
        os.makedirs(os.path.join(self.data, "terminal", "faces"))
        for name, words in (("settings.json", json.dumps({"name": "joshua", "prose_to": "vision", "hotkey": own.hotkey()})), ("faces/full.txt", panels.FIVE)):
            with open(os.path.join(self.data, "terminal", name), "w", encoding="utf-8", newline="\n") as f:
                f.write(words)
        self.program, self.p = PROGRAM, None

    def start(self):
        if not self.s.start():
            raise Stopped("its own session did not come up: " + self.s.last_words())
        for who, words in (("ada", "The river is up."), ("vision", "Ask who is here by `who ada`, or have a look with `status`.")):
            self.s.guest("post", "joshua", words, who=who)
        env = {k: v for k, v in os.environ.items() if k != "WEAVEROS_TERMINAL_TOLD"}  # as a person has it, and not as a check does
        env.update(WEAVEROS_DATA=self.data, WEAVEROS_HOME=self.s.home, WEAVEROS_SET_START_SESSION="no", WEAVEROS_SET_SOUND="no", SDL_AUDIO_DRIVER="dummy")
        self.p = subprocess.Popen([self.program, "--silent"], env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return self.p.pid

    def closes(self):
        if self.p and self.p.poll() is None:
            self.p.terminate()
            try:
                self.p.wait(5)
            except subprocess.TimeoutExpired:
                self.p.kill()

    def end(self):
        self.closes()
        self.s.stop()
        shutil.rmtree(self.data, ignore_errors=True)


def says(steps):
    print("""
TAKEOVER. For about one minute, and never for more than %d, a hand of WeaverOS's own checks would use YOUR mouse and YOUR keyboard on
YOUR screen.

It opens a WeaverOS of its own, with nothing of yours in it, and works in that window alone. In it, it would:
""" % round(LONGEST / 60))
    for i, (words, _, _) in enumerate(steps):
        print("  %d. %s" % (i + 1, words))
    print("""
Before you say yes: save what you are writing, and put your own WeaverOS out of the way, as it may lie over this one.

It ends at once when you move the mouse, press a button or press any key. It stops by itself when another window comes to the front or
the screen is locked. After it your pointer and your window are back where they were. Your clipboard, your files, your WeaverOS and what
is in your other windows it never touches. Leave the mouse alone while it goes, and do not lean on the table.
""")


def agrees(screen):
    """The word, typed on a keyboard. Whether it was: as many keys went down on a real one as it has letters."""
    word = "%s %d" % (random.SystemRandom().choice(WORDS), random.SystemRandom().randint(1000, 9999))
    had = screen.keys
    try:
        typed = input("Type  %s  and Enter, and it begins %d seconds later. Anything else, and nothing happens: " % (word, COUNTS)).strip()
    except (EOFError, KeyboardInterrupt):
        typed = ""
    if typed != word:
        raise Stopped("that was not the word, so nothing was done")
    time.sleep(0.2)
    if screen.keys - had < len(word):
        raise Stopped("the word came, and not from a keyboard: a program typed it, so nothing was done")


def counts(guard):
    """Ten seconds in which one can still think better of it."""
    guard.since = time.monotonic() + 0.5  # the finger that pressed Enter
    for n in range(COUNTS, 0, -1):
        print("\rIt begins in %2d seconds. Any key, or the mouse, and it does not. " % n, end="", flush=True)
        end = time.monotonic() + 1
        while time.monotonic() < end:
            if any(at > guard.since for at, _ in guard.screen.touches):
                raise Stopped("you thought better of it, so nothing was done")
            time.sleep(0.02)
    print("\rIt goes. Any key, or the mouse, and it ends.                                    ", flush=True)


def report(folder, rows, end, was, now):
    with open(os.path.join(folder, "report.html"), "w", encoding="utf-8") as f:
        f.write("<!doctype html><meta charset=utf-8><title>Takeover</title><style>body{font:16px sans-serif;max-width:70em;margin:2em auto}img{width:100%;border:1px solid #888}li{margin:1em 0}</style><h1>The takeover</h1>")
        f.write("<p>%s</p><p>Pointer: %s. Clipboard: %s.</p><ol>" % (html.escape(end), "back where it was" if now["pointer"] == was["pointer"] else "at %s, and it was at %s" % (now["pointer"], was["pointer"]),
                                                                    "as it was" if now["clipboard"] == was["clipboard"] else "something changed it meanwhile"))
        for words, came, picture, did in rows:
            f.write("<li><b>%s</b>: %s<br><small>%s</small>%s</li>" % (html.escape(words), html.escape(came), html.escape("; ".join(did)), "<br><img src='%s'>" % picture if picture else ""))
        f.write("</ol>")
    return os.path.join(folder, "report.html")


def goes(screen, folder, who="steady", seed=1, steps=None):
    """All of it, from the count down to the page. Whatever happens, the last lines of this are done."""
    guard, trial, rows, end, was = Guard(screen), None, [], "", screen.before()
    steps = steps or walk()

    def ends(*_):
        raise Stopped("its terminal was closed, or somebody ended it")
    for name in ("SIGTERM", "SIGHUP", "SIGBREAK"):
        if hasattr(signal, name):
            signal.signal(getattr(signal, name), ends)
    if WINDOWS:  # its console is closed: Windows gives it five seconds, and what the hand holds down comes up in the first moment
        import ctypes
        closing = ctypes.WINFUNCTYPE(ctypes.c_int, ctypes.c_uint)(lambda what: (guard.since > time.monotonic() or guard.touched(), 0)[1])
        ctypes.WinDLL("kernel32").SetConsoleCtrlHandler(closing, True)
    try:
        counts(guard)
        trial = Trial()
        guard.until = time.monotonic() + LONGEST
        pid = trial.start()
        guard.waits(lambda: screen.takes(pid), 30, lambda: "its own window did not come up")
        guard.waits(lambda: not screen.front(), 10, lambda: "its own window did not get the keyboard: %s has it" % screen.front())
        time.sleep(1.0)
        h = Hand(None, who, seed, body=guard, eyes=Eyes(guard))
        for n, (words, does, there) in enumerate(steps):
            print("  %d. %s" % (n + 1, words), flush=True)
            had, waited = len(h.did), guard.waited
            rows.append([words, "stopped here", "", []])
            try:
                does(h)
                last = time.monotonic() + 4
                while not (ok := there(h)) and time.monotonic() < last:
                    time.sleep(0.1)
                came = "as it should be" if ok else "NOT as it should be"
            except Unseen as e:
                guard.fine(press=True)  # it may be that something lies over it
                raise Stopped("it does not find its way: %s" % e) from None
            finally:
                rows[-1][3] = [str(d) for d in h.did[had:]]
            if guard.waited > waited:
                came += ", after something that lay over it for %.0f s had gone" % (guard.waited - waited)
            picture = h.eyes.look()
            rows[-1][1] = came
            if not screen.covered():
                picture.png(os.path.join(folder, "%d.png" % (n + 1)))
                rows[-1][2] = "%d.png" % (n + 1)
            print("     " + came, flush=True)
        good = sum(r[1].startswith("as it") for r in rows)
        end = "All %d steps were done, and %d came out as they should." % (len(rows), good)
    except Stopped as e:
        end = "It stopped: %s." % e
    except KeyboardInterrupt:
        end = "It stopped: you pressed Ctrl+C."
    except Exception as e:  # noqa: BLE001 - whatever it is, what follows has to be done
        end = "It stopped: something in it broke, %s: %s" % (type(e).__name__, e)
    finally:
        for each in (signal.SIGINT, *[getattr(signal, n) for n in ("SIGTERM", "SIGHUP", "SIGBREAK") if hasattr(signal, n)]):
            signal.signal(each, signal.SIG_IGN)  # what follows is done to its end
        screen.at_once = None
        guard.gives_back(was)
        for last in (trial.closes, lambda: screen.gives_front(was), trial.end) if trial else ():
            try:
                last()
            except Exception as e:  # noqa: BLE001 - one of them that fails does not keep the others from it
                print("One thing could not be put right: %s" % e, flush=True)
    now = screen.before()
    screen.going = False
    print(end, flush=True)
    if rows:
        print("What it did, with pictures: " + report(folder, rows, end, was, now), flush=True)
    return 0 if end.startswith("All") and all(r[1].startswith("as it") for r in rows) else 1


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--says", action="store_true", help="what it would do, and nothing else")
    p.add_argument("--hand", default="steady", choices=("steady", "hurried", "unsure"))
    p.add_argument("--seed", type=int, default=1)
    a = p.parse_args()
    steps = walk()
    says(steps)
    if a.says:
        return 0
    if why := begun_by_a_program():
        print("It does not begin: %s. A person types this line, in a terminal, by hand." % why)
        return 2
    try:
        screen = WindowsScreen() if WINDOWS else X11Screen()
        agrees(screen)
    except Stopped as e:
        print("It does not begin: %s." % e)
        return 2
    folder = os.path.join(own.REPO, "build", "takeover", time.strftime("%Y-%m-%d-%H%M%S-") + str(os.getpid()))
    os.makedirs(folder)
    return goes(screen, folder, a.hand, a.seed, steps)


if __name__ == "__main__":
    sys.exit(main())
