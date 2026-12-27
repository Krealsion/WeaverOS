"""A program's real window on a display of its own that no screen shows (unseen.py): what apart.py is on Windows, by the same
names. The keys are the display's own, so what is tried is all the way that a person's take. What the terminal shows is read
from the file it writes when `WEAVEROS_TERMINAL_TOLD` names one.

Which display: `WEAVEROS_CHECK_ON`, x11 (as long as nothing is said) or wayland.
"""
import json
import os
import re
import signal
import subprocess
import time

import own
import unseen

# As Windows' checks call them; here they are the names of X11's keys.
ENTER, ESCAPE, BACK, TAB, A, E, L, UP, CTRL, SHIFT = "Return", "Escape", "BackSpace", "Tab", "a", "e", "l", "Up", "ctrl", "shift"
W, C, V, F10, HOME, END = "w", "c", "v", "F10", "Home", "End"
D, W_KEY, DOWN, ALT = "d", W, "Down", "alt"
# A check may name a letter by the number that it has on Windows (apart.py), as both keyboards have the same places.
BY_NUMBER = {**{4 + i: c for i, c in enumerate("abcdefghijklmnopqrstuvwxyz")}, **{30 + i: c for i, c in enumerate("1234567890")}, **{58 + i: "F%d" % (i + 1) for i in range(12)},
             40: ENTER, 41: ESCAPE, 42: BACK, 43: TAB, 44: "space", 45: "minus", 46: "equal", 74: HOME, 75: "Prior", 77: END, 78: "Next", 79: "Right", 80: "Left", 81: DOWN, 82: UP, 224: CTRL, 225: SHIFT, 226: ALT}
CODES = {**{letter: first + i for first, row in ((16, "qwertyuiop"), (30, "asdfghjkl"), (44, "zxcvbnm")) for i, letter in enumerate(row)},
         "BackSpace": 14, "F10": 68, "Home": 102, "End": 107, "Prior": 104, "Next": 109, "space": 57, "Left": 105, "Right": 106, "F1": 59, "F2": 60, "F3": 61, "F4": 62, "F9": 67, "F11": 87, "minus": 12, "equal": 13, **{str(n): 1 + n for n in range(1, 10)}, "ctrl": 29, "shift": 42, "alt": 56, **unseen.KEYS}
unseen.KEYS.update(CODES)


class Desktop:
    def __init__(self, name, on=None, **how):
        self.kind = on or os.environ.get("WEAVEROS_CHECK_ON", "x11")
        self.display = unseen.KINDS[self.kind](**how)

    def close(self):
        self.display.end()


class Seat:
    """One terminal, in a data folder and with a session's home of its own."""

    def __init__(self, program, data, home, desktop, name="1", more=()):
        self.program, self.data, self.home, self.desktop, self.d = program, data, home, desktop, desktop.display
        self.told = os.path.join(data, "told-%s.json" % name)
        self.out = os.path.join(data, "terminal-%s.txt" % name)
        self.env = dict(self.d.env, WEAVEROS_DATA=data, WEAVEROS_HOME=home, WEAVEROS_TERMINAL_TOLD=self.told, WEAVEROS_SET_START_SESSION="no")
        self.more = list(more)
        self.title = "WeaverOS" if not self.more else None
        self.process = self.pid = None

    def start(self):
        if os.path.exists(self.told):
            os.remove(self.told)
        self.start_program()
        time.sleep(0.4)  # an Enter in the first moment is not taken
        return self

    def start_program(self):
        with open(self.out, "wb") as f:
            self.process = subprocess.Popen([self.program, "--silent", *self.more], env={**self.env, **{k: v for k, v in os.environ.items() if k in ("WEAVEROS_CHECK_ROOM", "STAND_IN")}}, stdin=subprocess.DEVNULL, stdout=f, stderr=f, cwd="/")
        self.pid = self.process.pid
        self.until(self.shows, 15)
        if self.title is None:
            self.title = "WeaverOS: " + (self.more[1] if len(self.more) == 2 else " ".join(self.more[1:]))
        return self.until(self.window, 15)

    def again(self, *words):
        """The same program started once more, as a person or a desktop's own key does it; what it ended with."""
        return subprocess.run([self.program, *words], env=self.env, stdin=subprocess.DEVNULL, capture_output=True, timeout=20).returncode

    def resize(self, wide, tall):
        if self.desktop.kind == "x11":
            self.d.ask("xdotool", "windowsize", "--sync", str(self.d.window("^%s$" % self.title)), str(wide), str(tall))
        else:
            self.d.tell('[title="%s"]' % self.title, "resize", "set", str(wide), str(tall))

    def window(self):
        """What the display says of it: something, while it is there to be seen."""
        w = self.d.window("^%s$" % self.title if self.desktop.kind == "x11" else self.title)
        return (w, self.title, True, self.d.place("^%s$" % self.title if self.desktop.kind == "x11" else self.title)) if w else None

    def shown(self):
        return bool(self.window())

    def became_another(self, seconds=30):
        """Another terminal took this one's place (`restart`): from now on it is the one that is meant."""
        if not self.until(lambda: self.shows().get("process") not in (None, self.pid), seconds):
            return False
        self.pid = self.shows()["process"]
        time.sleep(0.5)  # an Enter in the first moment is not taken
        return self.process.wait(5) is not None

    def running(self):
        if self.process is None:
            return False
        if self.pid == self.process.pid:
            return self.process.poll() is None
        return os.path.exists("/proc/%d" % self.pid)

    def shows(self):
        for _ in range(20):  # it may be written this moment
            try:
                with open(self.told, encoding="utf-8") as f:
                    return json.load(f)
            except (OSError, ValueError):
                time.sleep(0.01)
        return {}

    def until(self, test, seconds=8):
        return bool(own.until(test, seconds, 0.03))

    def key(self, code, *with_, again=0, up=True):
        """A key down and up, with others held; `again`: it is held for so many times that it repeats."""
        held, code = 0.7 + again * 0.04 if again else 0.02, BY_NUMBER.get(code, code)
        if self.desktop.kind == "x11":
            if code[0] == "F":  # by its number: by its name xdotool presses it with another
                code = str(CODES[code] + 8)
            for m in with_:
                self.d.ask("xdotool", "keydown", m)
            self.d.ask("xdotool", "keydown", code)
            time.sleep(held)
            for each in ([code] if up else []) + list(reversed(with_)):
                self.d.ask("xdotool", "keyup", each)
        else:
            hands = self.d.hands
            for m in with_:
                hands.press(CODES[m], 1)
            hands.press(CODES[code], 1)
            time.sleep(held)
            for each in ([code] if up else []) + list(reversed(with_)):
                hands.press(CODES[each], 0)
        time.sleep(0.05)

    def point(self, x, y):
        if self.desktop.kind == "x11":
            self.d.ask("xdotool", "mousemove", "--window", str(self.d.window("^%s$" % self.title)), str(int(x)), str(int(y)))
        else:
            left, top, _, _ = self.d.place(self.title)
            self.d.hands.move(left + x, top + y, [n / self.d.scale for n in self.d.size])

    def button(self, which, down):
        """1 the left one, 3 the right, where the mouse is."""
        if self.desktop.kind == "x11":
            self.d.by_hand(("mouse", which, down))
        else:
            self.d.hands.button({1: 0x110, 3: 0x111}[which], down)

    def click(self, x, y, button=1):
        self.point(x, y)
        time.sleep(0.05)
        for down in (True, False):
            self.button(button, down)
            time.sleep(0.04)

    def pull(self, x, y, to_x, to_y):
        """The left button down there, the mouse to there, and up."""
        self.point(x, y)
        time.sleep(0.05)  # no hand presses before it is there
        self.button(1, True)
        for i in range(1, 6):
            time.sleep(0.04)
            self.point(x + (to_x - x) * i / 5, y + (to_y - y) * i / 5)
        time.sleep(0.04)
        self.button(1, False)

    def letters(self, words):
        """Letters as somebody types them."""
        if self.desktop.kind == "x11":
            # xdotool puts a letter that no key has onto a spare one, and takes it away before a window has asked for it.
            for part in re.findall(r"[ -~]+|[^ -~]+", words):
                if part.isascii():
                    self.d.ask("xdotool", "type", "--delay", "8", part)
                else:
                    self.copy(part)
                    self.key(V, CTRL, *([SHIFT] if self.more or self.shows().get("front") else []))  # a program has Ctrl+V for itself
        else:
            self.d.ask("wtype", "-d", "4", words)

    def copy(self, words):
        """Onto the display's clipboard, by another program."""
        tool = ["xclip", "-selection", "clipboard"] if self.desktop.kind == "x11" else ["wl-copy", "--type", "text/plain;charset=utf-8"]
        subprocess.run(tool, input=words.encode("utf-8"), env=self.d.env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=5)
        self.until(lambda: self.pasted() == words, 3)
        time.sleep(0.1)  # until our window has heard of it too

    def burst(self, words):
        """Letters and Enter faster than any hand, so that several lines come in one step of the window. Not faster than this:
        a key that goes down again within two milliseconds SDL takes for one that is held."""
        line = []
        for each in words.splitlines():
            line += ["type", "--delay", "2", "--args", "1", each, "key", "--delay", "2", "Return"] if self.desktop.kind == "x11" else [each, "-k", "Return"]
        self.d.ask("xdotool" if self.desktop.kind == "x11" else "wtype", *line)

    def pasted(self):
        """What another program gets from the clipboard."""
        tool = ["xclip", "-selection", "clipboard", "-o"] if self.desktop.kind == "x11" else ["wl-paste", "-n"]
        return subprocess.run(tool, env=self.d.env, capture_output=True, timeout=5).stdout.decode("utf-8", "replace")

    def picked(self):
        """What the middle button of another program would put in."""
        tool = ["xclip", "-selection", "primary", "-o"] if self.desktop.kind == "x11" else ["wl-paste", "-n", "--primary"]
        return subprocess.run(tool, env=self.d.env, capture_output=True, timeout=5).stdout.decode("utf-8", "replace")

    def drag(self, name, x, y, to_x, to_y):
        """The left button down at one place of the window, and let go at another."""
        self.d.drag(name, x, y, to_x, to_y)

    def middle(self, name, x, y):
        self.d.click(name, x, y, button=2)

    def cell(self):
        """How tall and how wide one letter is, as the terminal says it."""
        return self.shows()["cell"]

    def close_window(self):
        """As its frame's cross does it."""
        if self.desktop.kind == "x11":
            self.key("F4", "alt")  # which the window manager hears
        else:
            self.d.tell('[title="%s"]' % self.title, "kill")

    def send(self, what, words):
        """As the other system's: 1 words, 2 a key with "code down", 3 the mouse with "x y down button"."""
        parts = words.split() if what in (2, 3) else []
        if what == 3:
            self.point(float(parts[0]), float(parts[1]))
            if len(parts) > 2 and parts[2] != "-1":
                self.button(int(parts[3]) if len(parts) > 3 else 1, parts[2] == "1")
        elif what == 2 and self.desktop.kind == "x11":
            self.d.ask("xdotool", "keydown" if parts[1] == "1" else "keyup", BY_NUMBER[int(parts[0])] if parts[0].isdigit() else parts[0])
        elif what == 2:
            self.d.hands.press(CODES[BY_NUMBER[int(parts[0])] if parts[0].isdigit() else parts[0]], int(parts[1]))
        else:
            self.type(words, wait=False)

    def at_once(self, *all_):
        """Several keys and letters, one right behind the other, as `send` takes each: by one program, as fast as a display bears them. On
        Windows they come in one step of the window (apart.py). Here they are the display's own, and may come in two or three."""
        if self.desktop.kind != "x11" or any(what == 3 for what, _ in all_):
            for what, words in all_:
                self.send(what, words)
            return
        line = []
        for what, words in all_:
            if what == 1:
                line += ["type", "--delay", "3", "--args", "1", words]
            else:
                code, down = words.split()[:2]
                line += ["keydown" if down == "1" else "keyup", BY_NUMBER[int(code)] if code.isdigit() else code, "sleep", "0.003"]  # as in `burst`
        self.d.ask("xdotool", *line)

    def type(self, words, wait=True):
        """Words with lines in them are pasted, as nobody types those into one line."""
        if "\n" in words:
            self.copy(words)
            self.key(V, CTRL)
        else:
            self.letters(words)
        if wait:
            self.until(lambda: self.shows().get("line", "").endswith(words.replace("\r", "")))

    def how_it_is(self):
        if self.process is None:
            return "not started"
        if not self.running():
            return "it has ended with %s" % self.process.returncode
        with open(self.out, encoding="utf-8", errors="replace") as f:
            return "shown: %s; %s" % (self.shown(), f.read().strip()[-300:])

    def clear(self):
        """The line emptied: all of it chosen, and taken out."""
        self.key(A, CTRL)
        self.key(BACK)
        self.until(lambda: not self.shows().get("line"))

    def empty_card(self):
        self.key(A, CTRL)
        self.key(BACK)
        time.sleep(0.1)

    def let_in(self):
        return self.shows().get("standing", "").endswith("\u00b7  connected")

    def row(self):
        return self.shows().get("row", "")

    def said(self):
        return self.shows().get("said", "")

    def gives(self, words):
        """Type a line and enter it once the row says something of it."""
        self.type(words)
        # An Enter in the first moment is not taken, and on a busy PC that begins late: when the window has the keyboard.
        self.until(lambda: self.row() and "asking the session" not in self.row() and self.shows().get("enter"))
        self.key(ENTER)

    def enter(self, words, sees=None, seconds=10):
        """The same; whether `sees` then came up after it."""
        before = len(self.said())
        self.gives(words)
        return self.until(lambda: (sees or words.split("\n")[0]) in self.said()[before:], seconds)

    def hotkey(self):
        """As a desktop's own settings call it."""
        self.again("--show")

    def end(self):
        if self.running():
            os.kill(self.pid, signal.SIGKILL)
        if self.process:
            self.process.wait(5)
