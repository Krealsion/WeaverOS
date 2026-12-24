"""unseen: displays of Linux' that no screen shows, for checks of what stands in a window there: X11 by Xvfb with openbox,
and Wayland by sway without a screen. A check presses keys and buttons in them as the desktop itself gives them to a
window, and takes a picture. What this machine shows for real is never used: neither its DISPLAY nor its
WAYLAND_DISPLAY is handed on.
"""
import atexit
import ctypes
import json
import os
import shutil
import socket
import struct
import subprocess
import tempfile
import time

import own
from own import until

KEYS = {"Tab": 15, "Return": 28, "Escape": 1, "space": 57, "Up": 103, "Down": 108, "Prior": 104, "Next": 109, "a": 30}  # as Linux numbers them


def folder():
    """One for a display's own sockets, right in /tmp: the way to a socket has at most 107 letters, and a check's folder
    takes most of those. It goes as the check ends."""
    f = tempfile.mkdtemp(prefix="weaveros-", dir="/tmp")
    atexit.register(shutil.rmtree, f, ignore_errors=True)
    return f


class Display:
    """What both have. `env` is what a program is started with to come up here."""
    needs, how = (), ""

    def __init__(self):
        self.folder = folder()
        self.programs = []
        self.env = {k: v for k, v in os.environ.items() if k not in ("DISPLAY", "WAYLAND_DISPLAY", "XAUTHORITY", "SDL_VIDEO_DRIVER", "SWAYSOCK")}
        # A folder of its own: Wayland looks for a display in it by itself, and would find this machine's.
        self.env["XDG_RUNTIME_DIR"] = self.folder
        self.env["LIBGL_ALWAYS_SOFTWARE"], self.env["VK_DRIVER_FILES"] = "1", "/dev/null"
        self.env["DBUS_SESSION_BUS_ADDRESS"] = "unix:path=%s/none" % self.folder  # nor is anything said to its desktop

    @classmethod
    def missing(cls):
        return [n for n in cls.needs if not shutil.which(n)]

    def begin(self, *command, env=None):
        with open(os.path.join(self.folder, "said.txt"), "ab") as said:
            self.programs.append(subprocess.Popen(command, env=env or self.env, stdin=subprocess.DEVNULL, stdout=said, stderr=said))
        return self.programs[-1]

    def ask(self, *command):
        r = subprocess.run(command, env=self.env, capture_output=True, text=True)
        return r.stdout.strip()

    def said(self):
        with open(os.path.join(self.folder, "said.txt"), encoding="utf-8", errors="replace") as f:
            return f.read()

    def end(self):
        for p in reversed(self.programs):
            p.terminate()  # and not killed: Xvfb takes its socket away with it
            try:
                p.wait(5)
            except subprocess.TimeoutExpired:
                p.kill()
                p.wait()


class X11(Display):
    needs, how = ("Xvfb", "openbox", "xdotool", "import", "xrdb", "xwininfo", "xinput"), "`sudo apt install xvfb openbox xdotool xinput imagemagick x11-utils x11-xserver-utils`"
    name = "x11"

    def __init__(self, size="1280x900", scale=1, number=None):
        super().__init__()
        # Its number: one that nobody has, and far from those that a desktop's own are given.
        for n in [number] if number is not None else range(100 + own.number() * 10, 2000):
            if os.path.exists("/tmp/.X11-unix/X%d" % n) or os.path.exists("/tmp/.X%d-lock" % n) or self.elsewhere(n):
                continue
            self.number = n
            self.server = self.begin("Xvfb", ":%d" % n, "-screen", "0", size + "x24", "-nolisten", "tcp", "-noreset")
            if until(lambda: self.server.poll() is not None or (os.path.exists("/tmp/.X11-unix/X%d" % n) and self.owner(n) == self.server.pid), 5) and self.server.poll() is None:
                break  # and not another's, that was begun in the same moment
            self.programs.remove(self.server)
        self.env["DISPLAY"] = ":%d" % self.number
        if scale != 1:
            subprocess.run(["xrdb", "-merge"], input="Xft.dpi: %d\n" % (96 * scale), env=self.env, text=True)
        # The window manager is there when it says so itself. A window that knocks while openbox is still starting may stand
        # before it for minutes: it is read into a queue of openbox's own, and what waits there it forgets as it goes to sleep,
        # until X says anything else, such as a key (obt/xqueue.c of 3.6.1: `x_source_prepare` asks X alone).
        up = os.path.join(self.folder, "openbox-is-up")
        self.begin("openbox", "--startup", "touch '%s'" % up)
        until(lambda: os.path.exists(up), 5)

    @staticmethod
    def elsewhere(number):
        """Whether another Linux of the same WSL has a display of that number. They share the one space of such names that is
        no folder, and a program asks there first: its windows would be on that display, and the window manager on this."""
        with open("/proc/net/unix", encoding="utf-8", errors="replace") as f:
            return any(line.rstrip().endswith("@/tmp/.X11-unix/X%d" % number) for line in f)

    @staticmethod
    def owner(number):
        try:
            with open("/tmp/.X%d-lock" % number) as f:
                return int(f.read())
        except (OSError, ValueError):
            return 0

    def window(self, title):
        return (self.ask("xdotool", "search", "--onlyvisible", "--name", title).split() or [""])[-1]

    def by_hand(self, *presses):
        """Presses of the keyboard and the mouse that this display has, one after the other: ("keyboard", <Linux' number of
        the key>, down) or ("mouse", <button>, down). X11 lets a program press in the name of any device that is there, and
        then nothing tells it from the device: here that is how a person at the machine is played. `xdotool` presses as what
        it is."""
        x, i, t = (ctypes.CDLL(n) for n in ("libX11.so.6", "libXi.so.6", "libXtst.so.6"))
        x.XOpenDisplay.restype = i.XOpenDevice.restype = ctypes.c_void_p
        d = ctypes.c_void_p(x.XOpenDisplay(self.env["DISPLAY"].encode()))
        device = {n: ctypes.c_void_p(i.XOpenDevice(d, ctypes.c_ulong(int(self.ask("xinput", "list", "--id-only", "Xvfb " + n))))) for n in {p[0] for p in presses}}
        for which, n, down in presses:
            press, code = (t.XTestFakeDeviceKeyEvent, n + 8) if which == "keyboard" else (t.XTestFakeDeviceButtonEvent, n)
            press(d, device[which], ctypes.c_uint(code), int(down), None, 0, ctypes.c_ulong(0))
            x.XSync(d, 0)
            time.sleep(0.03)
        x.XCloseDisplay(d)

    def key(self, title, *names, program=False):
        """`program`: pressed by a program, as `xdotool` does it, and not by who sits there."""
        for name in names:
            if program:
                self.ask("xdotool", "key", name)
            else:
                self.by_hand(("keyboard", KEYS[name], True), ("keyboard", KEYS[name], False))
            time.sleep(0.03)

    def send(self, title, name):
        """A key given to the window alone, past the keyboard (XSendEvent). `xdotool key --window` presses the keyboard's
        instead, as soon as the window has it."""
        x = ctypes.CDLL("libX11.so.6")
        x.XOpenDisplay.restype = ctypes.c_void_p
        d = ctypes.c_void_p(x.XOpenDisplay(self.env["DISPLAY"].encode()))
        w, none = int(self.window(title)), ctypes.c_ulong(0)
        code = x.XKeysymToKeycode(d, ctypes.c_ulong(x.XStringToKeysym(name.encode())))
        x.XDefaultRootWindow.restype = ctypes.c_ulong
        for what in (2, 3):  # KeyPress, KeyRelease
            e = (ctypes.c_long * 24)()
            struct.pack_into("@iLiLLLLLiiiiIIi", e, 0, what, 0, 1, d.value, w, x.XDefaultRootWindow(d), 0, 0, 1, 1, 1, 1, 0, code, 1)
            x.XSendEvent(d, ctypes.c_ulong(w), 1, ctypes.c_long(what - 1), e)
        x.XSync(d, 0)
        x.XCloseDisplay(d)

    def click(self, title, x, y, button=1, program=False):
        self.ask("xdotool", "mousemove", "--window", self.window(title), str(int(x)), str(int(y)))
        time.sleep(0.05)
        if not program and button <= 3:  # that mouse has no wheel
            return self.by_hand(("mouse", button, True), ("mouse", button, False))
        self.ask("xdotool", "mousedown", str(button))
        time.sleep(0.04)
        self.ask("xdotool", "mouseup", str(button))

    def drag(self, title, x, y, to_x, to_y):
        self.ask("xdotool", "mousemove", "--window", self.window(title), str(int(x)), str(int(y)))
        time.sleep(0.05)
        self.ask("xdotool", "mousedown", "1")
        for part in (0.5, 1, 1):
            time.sleep(0.05)
            self.ask("xdotool", "mousemove", "--window", self.window(title), str(int(x + (to_x - x) * part)), str(int(y + (to_y - y) * part)))
        time.sleep(0.05)
        self.ask("xdotool", "mouseup", "1")

    def front(self, title):
        """Given the keyboard, as whoever wants to type in it does first."""
        w = self.window(title)
        if w and self.ask("xdotool", "getwindowfocus") != w:
            self.ask("xdotool", "windowactivate", w)
            time.sleep(0.2)

    def place(self, title):
        """Where the window is, without its frame: x, y, width, height."""
        said = dict(line.strip().split(":", 1) for line in self.ask("xwininfo", "-id", self.window(title)).splitlines() if ":" in line)
        return tuple(int(said.get(k, 0)) for k in ("Absolute upper-left X", "Absolute upper-left Y", "Width", "Height"))

    def picture(self, to):
        subprocess.run(["import", "-window", "root", to], env=self.env)


class Wayland(Display):
    needs, how = ("sway", "swaymsg", "grim"), "`sudo apt install sway grim`"
    name = "wayland"

    def __init__(self, size="1280x900", scale=1, tiles=False):
        super().__init__()
        self.size, self.scale = [int(n) for n in size.split("x")], scale
        config = os.path.join(self.folder, "config")
        with open(config, "w") as f:
            f.write("xwayland disable\noutput HEADLESS-1 resolution %s scale %s bg #405060 solid_color\ndefault_floating_border normal\n"
                    "seat * hide_cursor 0\n" % (size, scale))
            f.write("default_orientation vertical\n" if tiles else 'for_window [app_id=".*"] floating enable\n')
        self.begin("sway", "-c", config, env=dict(self.env, WLR_BACKENDS="headless", WLR_RENDERER="pixman", WLR_LIBINPUT_NO_DEVICES="1", WLR_NO_HARDWARE_CURSORS="1"))
        found = lambda: [n for n in os.listdir(self.folder) if n.startswith("wayland-") and not n.endswith(".lock")]  # noqa: E731
        sock = lambda: [n for n in os.listdir(self.folder) if n.startswith("sway-ipc")]  # noqa: E731
        if not until(lambda: found() and sock(), 10):
            raise RuntimeError("sway did not come up: " + self.said()[-500:])
        self.env["WAYLAND_DISPLAY"], self.env["SWAYSOCK"] = found()[0], os.path.join(self.folder, sock()[0])
        self.hands = Hands(os.path.join(self.folder, found()[0]))

    def window(self, title):
        def look(node):
            if node.get("name") == title and node.get("pid"):
                return node
            for each in node.get("nodes", []) + node.get("floating_nodes", []):
                if got := look(each):
                    return got
            return None
        return look(json.loads(self.ask("swaymsg", "-t", "get_tree", "-r") or "{}"))

    def place(self, title):
        w = self.window(title)
        return (w["rect"]["x"] + w["window_rect"]["x"], w["rect"]["y"] + w["window_rect"]["y"], w["window_rect"]["width"], w["window_rect"]["height"]) if w else (0, 0, 0, 0)

    def front(self, title):
        if not (self.window(title) or {}).get("focused"):
            self.tell('[title="%s"]' % title, "focus")
            time.sleep(0.2)

    def key(self, title, *names):
        for name in names:
            self.hands.key(KEYS[name])
            time.sleep(0.03)

    def click(self, title, x, y, button=1):
        wx, wy, _, _ = self.place(title)
        self.hands.click(wx + x, wy + y, [n / self.scale for n in self.size], {1: 0x110, 2: 0x112, 3: 0x111}[button])

    def drag(self, title, x, y, to_x, to_y):
        wx, wy, _, _ = self.place(title)
        of = [n / self.scale for n in self.size]
        self.hands.move(wx + x, wy + y, of)
        self.hands.button(0x110, 1)
        for part in (0.5, 1, 1):
            self.hands.move(wx + x + (to_x - x) * part, wy + y + (to_y - y) * part, of)
        self.hands.button(0x110, 0)

    def tell(self, *words):
        return self.ask("swaymsg", *words)

    def picture(self, to):
        subprocess.run(["grim", to], env=self.env)

    def end(self):
        self.hands.close()
        super().end()


class Hands:
    """A keyboard and a mouse for a Wayland compositor of wlroots' kin, by the protocols it has for that: to the window
    they are as real as any."""

    def __init__(self, path):
        self.s = socket.socket(socket.AF_UNIX)
        self.s.connect(path)
        self.last, self.rest = 1, b""
        registry, done = self.new(), self.new()
        self.say(1, 1, struct.pack("I", registry))  # wl_display.get_registry
        self.say(1, 0, struct.pack("I", done))      # wl_display.sync
        there = {}
        while True:
            who, what, body = self.hear()
            if who == registry and what == 0:
                name, n = struct.unpack_from("II", body)
                kind = body[8:8 + n - 1].decode()
                there[kind] = (name, struct.unpack_from("I", body, 8 + (n + 3 & ~3))[0])
            elif who == done:
                break

        def bind(kind, version=1):
            i, words = self.new(), kind.encode() + b"\0"
            self.say(registry, 0, struct.pack("II", there[kind][0], len(words)) + words.ljust(len(words) + 3 & ~3, b"\0") + struct.pack("II", version, i))
            return i
        seat, mice, boards = bind("wl_seat"), bind("zwlr_virtual_pointer_manager_v1"), bind("zwp_virtual_keyboard_manager_v1")
        self.mouse, self.board = self.new(), self.new()
        self.say(mice, 0, struct.pack("II", seat, self.mouse))
        self.say(boards, 0, struct.pack("II", seat, self.board))
        keymap = (b'xkb_keymap { xkb_keycodes { include "evdev+aliases(qwerty)" }; xkb_types { include "complete" }; '
                  b'xkb_compatibility { include "complete" }; xkb_symbols { include "pc+us+inet(evdev)" }; };\0')
        fd = os.memfd_create("keymap")
        os.write(fd, keymap)
        self.say(self.board, 0, struct.pack("II", 1, len(keymap)), fd)
        os.close(fd)
        self.settle()
        time.sleep(0.2)  # for the windows to hear that there is a keyboard

    def new(self):
        self.last += 1
        return self.last

    def say(self, who, what, body=b"", fd=None):
        words = struct.pack("IHH", who, what, 8 + len(body)) + body
        self.s.sendmsg([words], [(socket.SOL_SOCKET, socket.SCM_RIGHTS, struct.pack("i", fd))] if fd is not None else [])

    def hear(self):
        while len(self.rest) < 8 or len(self.rest) < struct.unpack_from("H", self.rest, 6)[0]:
            got = self.s.recv(65536)
            if not got:
                raise OSError("the compositor is gone")
            self.rest += got
        who, what, n = struct.unpack_from("IHH", self.rest)
        body, self.rest = self.rest[8:n], self.rest[n:]
        if who == 1 and what == 0:
            raise OSError("the compositor refused: %r" % body)
        return who, what, body

    def settle(self):
        done = self.new()
        self.say(1, 0, struct.pack("I", done))
        while self.hear()[0] != done:
            pass

    def now(self):
        return int(time.monotonic() * 1000) & 0xFFFFFFFF

    MODIFIERS = {42: 1, 29: 4, 56: 8}  # Shift, Ctrl and Alt, as the keymap counts them: such a keyboard says them itself

    def press(self, code, down):
        self.say(self.board, 1, struct.pack("III", self.now(), code, down))
        if code in self.MODIFIERS:
            self.held = getattr(self, "held", 0) | self.MODIFIERS[code] if down else getattr(self, "held", 0) & ~self.MODIFIERS[code]
            self.say(self.board, 2, struct.pack("IIII", self.held, 0, 0, 0))
        self.settle()

    def key(self, code):
        for down in (1, 0):
            self.press(code, down)
            time.sleep(0.02)

    def move(self, x, y, of):
        self.say(self.mouse, 1, struct.pack("IIIII", self.now(), int(x), int(y), int(of[0]), int(of[1])))
        self.say(self.mouse, 4)
        self.settle()
        time.sleep(0.05)

    def button(self, which, down):
        self.say(self.mouse, 2, struct.pack("III", self.now(), which, down))
        self.say(self.mouse, 4)
        self.settle()
        time.sleep(0.04)

    def click(self, x, y, of, which=0x110):
        self.move(x, y, of)
        for down in (1, 0):
            self.button(which, down)

    def close(self):
        self.s.close()


class Person:
    """Who answers the session's dialog on such a display, by real presses in it. The dialog tells where its buttons are
    (WEAVEROS_ASK_TOLD) and hears nothing from here."""
    TITLE = "WeaverOS asks you"
    BUTTONS = {"allow": 101, "rebuilds": 102, "deny": 103, "seen": 201, "notnow": 0, "no": 111, "more": 301, "less": 302}

    def __init__(self, display, folder):
        self.display, self.told = display, os.path.join(folder, "asked.json")
        self.env = dict(display.env, WEAVEROS_ASK_TOLD=self.told)
        self.by_mouse = False

    def sees(self):
        """What the dialog shows now, or nothing."""
        try:
            with open(self.told, encoding="utf-8") as f:
                told = json.load(f)
        except (OSError, ValueError):
            return None
        # One that has gone left its words behind, and the next has not said any yet.
        return told if os.path.exists("/proc/%d" % told["pid"]) and self.display.window(self.TITLE) else None

    def waits_for(self, key, seconds=10):
        """That question, up and ready to be answered."""
        until(lambda: (lambda s: s and s["key"] == key and s["ready"])(self.sees()), seconds)
        s = self.sees()
        return s if s and s["key"] == key and s["ready"] else None

    def answers(self, key, choice, seconds=10, program=False):
        """By the keyboard and by the mouse, one time so and one time so. Whether the dialog went for it: it is pressed once
        more where nothing came of it, as a person does, and that is said. `program`: under X11, by a program's presses."""
        for tries in range(1, 4):
            question = (self.sees() or {}).get("question")
            if self._pressed(key, choice, seconds, {"program": True} if program else {}):
                if tries > 1:
                    print("late    the dialog took press %d for '%s' of %s, and not the first" % (tries, choice, key), flush=True)
                return True
            now = self.sees()
            if not now or now["key"] != key or now["question"] != question and question is not None:
                return False
        return False

    def _pressed(self, key, choice, seconds, how):
        if not self.waits_for(key, seconds):
            return False
        self.display.front(self.TITLE)
        told = self.waits_for(key, seconds)
        if not told:
            return False
        i = next(n for n, b in enumerate(told["buttons"]) if b["id"] == self.BUTTONS[choice])
        self.by_mouse = not self.by_mouse
        if self.by_mouse:
            b = told["buttons"][i]
            self.display.click(self.TITLE, b["x"] + b["w"] / 2, b["y"] + b["h"] / 2, **how)
        else:
            self.display.key(self.TITLE, *["Tab"] * ((i + 1) % len(told["buttons"]) or len(told["buttons"])), "Return", **how)
        return until(lambda: (lambda s: not s or (s["question"], s["warning"], s["first"]) != (told["question"], told["warning"], told["first"]))(self.sees()), 5)


KINDS = {"x11": X11, "wayland": Wayland}
