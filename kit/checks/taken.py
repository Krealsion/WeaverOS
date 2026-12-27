"""taken: the takeover (takeover.py) tried where no person is: on a display that no screen shows, where the person is played by that
display's own mouse and keyboard, and what a program sends is marked as a program's, as on any other. Who may begin it, that it does
what it says, that a person's key or movement ends it at once, that it stops when something else is in front or lies over the place,
and that all is as it was afterwards.
"""
CHECK = {"seconds": 90, "limit": 900, "needs": ["linux", "x11", "eyes"], "parts": {"begun": {}, "whole": {}, "stopped": {}, "others": {}}}

import ctypes as C
import os
import re
import shutil
import signal
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import apart_linux  # noqa: E402
import own  # noqa: E402
import takeover  # noqa: E402
import unseen  # noqa: E402

LETTERS = {**apart_linux.CODES, " ": 57, "0": 11}


class Table(own.Check):
    """A display with a window of the person's own on it, which writes down what it is given, and with their hands."""

    def __init__(self):
        super().__init__()
        self.d = unseen.X11(size="1920x1080")
        self.data, self.pid, self.heard = own.folder("taken"), None, b""
        self.notes = os.path.join(self.data, "xev.txt")
        with open(self.notes, "wb") as f:
            self.d.programs.append(subprocess.Popen(["xev", "-name", "A letter to ada", "-geometry", "500x300+100+80"], env=self.d.env, stdout=f, stderr=f, stdin=subprocess.DEVNULL))
        own.until(lambda: self.d.window("A letter to ada"), 10)
        self.moves(700, 400)
        self.d.front("A letter to ada")
        self.x = C.CDLL("libX11.so.6")
        self.x.XOpenDisplay.restype, self.x.XDefaultRootWindow.restype, self.x.XCreateSimpleWindow.restype = C.c_void_p, C.c_ulong, C.c_ulong
        self.on = C.c_void_p(self.x.XOpenDisplay(self.d.env["DISPLAY"].encode()))
        self.root = self.x.XDefaultRootWindow(self.on)

    # -- the person --

    def moves(self, x, y):
        """The person's own mouse to there."""
        xl, xi, t = (C.CDLL(n) for n in ("libX11.so.6", "libXi.so.6", "libXtst.so.6"))
        xl.XOpenDisplay.restype = xi.XOpenDevice.restype = C.c_void_p
        d = C.c_void_p(xl.XOpenDisplay(self.d.env["DISPLAY"].encode()))
        device = C.c_void_p(xi.XOpenDevice(d, C.c_ulong(int(self.d.ask("xinput", "list", "--id-only", "Xvfb mouse")))))
        t.XTestFakeDeviceMotionEvent(d, device, 0, 0, (C.c_int * 2)(x, y), 2, C.c_ulong(0))
        xl.XSync(d, 0), xl.XCloseDisplay(d)

    def presses(self, key):
        self.d.by_hand(("keyboard", LETTERS[key], True), ("keyboard", LETTERS[key], False))

    def at(self):
        said = dict(line.split("=") for line in self.d.ask("xdotool", "getmouselocation", "--shell").splitlines())
        return int(said["X"]), int(said["Y"])

    def front(self):
        return self.d.ask("xdotool", "getwindowname", self.d.ask("xdotool", "getwindowfocus"))

    def typed(self):
        """The keys that the person's own window was given."""
        with open(self.notes, encoding="utf-8", errors="replace") as f:
            return re.findall(r"KeyPress event.*?keysym 0x[0-9a-f]+, (\w+)", f.read(), re.S)

    def down(self):
        """Buttons and keys that are down on this display, the hand's and the person's. Of what all devices come to together it says nothing."""
        out = [self.d.ask("xinput", "query-state", name) for name in ("Virtual core XTEST pointer", "Virtual core XTEST keyboard", "Xvfb mouse", "Xvfb keyboard")]
        return re.findall(r"(?:button|key)\[\d+\]=down", " ".join(out))

    def stands(self):
        """The hand is where it goes with the place, has the button down still, and reads what is said there before it lets go: a part of a
        second in which it sends nothing, and would not hear by itself that somebody moved."""
        at = self.at()
        return at[0] < 600 and at[1] > 700 and self.down() and not time.sleep(0.25) and self.at() == at and bool(self.down())

    # -- the takeover, in a terminal that nobody's program began --

    def begins(self, *words, as_child=False, **env):
        """A person's line in a terminal: its parent is the system. `as_child`: this check starts it itself, as a program would."""
        around = {k: v for k, v in self.d.env.items() if not k.startswith(("WEAVEROS", "CLAUDE", "CI"))}
        around.update({"PATH": os.environ["PATH"], "TERM": "xterm", "TMPDIR": self.data, "HOME": self.data, **env})
        self.master, slave = os.openpty()
        to, self.heard = os.path.join(self.data, "pid"), b""
        if os.path.exists(to):
            os.remove(to)
        child = os.fork()
        if not child:
            if not as_child and os.fork():
                os._exit(0)
            os.setsid()
            import fcntl
            import termios
            fcntl.ioctl(slave, termios.TIOCSCTTY, 0)
            for n in (0, 1, 2):
                os.dup2(slave, n)
            with open(to, "w") as f:
                f.write(str(os.getpid()))
            time.sleep(0.3)  # until its first parent has gone
            os.execvpe(sys.executable, [sys.executable, "-B", os.path.join(HERE, "takeover.py"), *words], around)
        if not as_child:
            os.waitpid(child, 0)
        os.close(slave)
        own.until(lambda: os.path.exists(to) and open(to).read(), 5)
        self.pid = int(open(to).read())
        os.set_blocking(self.master, False)

    def says(self):
        try:
            while part := os.read(self.master, 65536):
                self.heard += part
        except (BlockingIOError, OSError):
            pass
        return self.heard.decode("utf-8", "replace").replace("\r\n", "\n")

    def sees(self, words, seconds=20, going=False):
        """`going`: since it goes. Before that it has said all of its steps once."""
        there = lambda: words in (self.says() if not going else (self.says().split("It goes.") + [""])[1])  # noqa: E731
        own.until(lambda: there() or not self.runs(), seconds, 0.02)
        return there()

    def runs(self):
        try:
            with open("/proc/%d/stat" % self.pid) as f:
                return f.read().rsplit(")", 1)[1].split()[0] != "Z"
        except OSError:
            return False

    def word(self, by_hand=True, wrong=False):
        """What it asks for, typed: on the keyboard, and as the terminal passes that on; or by a program that has only the terminal."""
        if not self.sees("and Enter, and it begins"):
            raise RuntimeError("it did not ask for a word: " + self.says()[-400:])
        word = re.findall(r"Type  (\w+ \d+)  and Enter", self.says())[-1]
        for letter in word + ("7" if wrong else ""):
            self.presses(letter) if by_hand else None
            os.write(self.master, letter.encode())
        self.presses("Return") if by_hand else None
        os.write(self.master, b"\n")

    def ended(self, seconds=60):
        own.until(lambda: not self.runs(), seconds, 0.05)
        return not self.runs()

    def page(self):
        found = re.findall(r"with pictures: (\S+)", self.says())
        return open(found[-1], encoding="utf-8").read() if found else ""

    def end(self):
        if self.pid and self.runs():
            os.kill(self.pid, signal.SIGINT)
            if not self.ended(20):
                os.kill(self.pid, signal.SIGKILL)
        self.d.end()

    # -- what comes up meanwhile --

    def notice(self, x, y, wide, tall):
        """A window over all others that takes no keyboard, as a notice of the system is."""
        class How(C.Structure):
            _fields_ = [("a", C.c_ulong * 9), ("b", C.c_int), ("c", C.c_long), ("d", C.c_long), ("alone", C.c_int), ("e", C.c_ulong), ("f", C.c_ulong)]
        w = self.x.XCreateSimpleWindow(self.on, C.c_ulong(self.root), x, y, wide, tall, 0, C.c_ulong(0), C.c_ulong(0xE0C020))
        how = (C.c_long * 14)()
        how[11 if C.sizeof(C.c_long) == 8 else 0] = 1  # override_redirect
        self.x.XChangeWindowAttributes(self.on, C.c_ulong(w), C.c_ulong(1 << 9), how)
        self.x.XMapRaised(self.on, C.c_ulong(w)), self.x.XSync(self.on, 0)
        return w

    def goes_away(self, w):
        self.x.XDestroyWindow(self.on, C.c_ulong(w)), self.x.XSync(self.on, 0)

    def as_it_was(self, what, was):
        self.that(what + ": the pointer is where it was", self.at() == was[0], (self.at(), was[0]))
        self.that(what + ": the person's window has the keyboard again, and was given nothing", own.until(lambda: self.front() == was[1], 5) and self.typed() == was[2], (self.front(), self.typed()))
        self.that(what + ": no key and no button is down", not self.down(), self.down())
        self.that(what + ": its own window is gone, and its session", not self.d.window("^WeaverOS"), self.d.window("^WeaverOS"))

    def is_(self):
        return self.at(), self.front(), self.typed()


def begun(p):
    p.begins("--says")
    p.that("`--says` says what it would do, and does nothing", p.sees("pull one place under another by its title") and p.ended() and "It begins in" not in p.says(), p.says())
    p.begins(as_child=True)
    p.that("where a program started it, it does not begin, and says which", p.sees("It does not begin: 'python3") and p.ended(), p.says()[-300:])
    p.begins(CLAUDECODE="1")
    p.that("nor where an agent works", p.sees("It does not begin: it was started where an agent or a check works") and p.ended(), p.says()[-300:])
    r = subprocess.run([sys.executable, "-B", os.path.join(HERE, "takeover.py")], env={k: v for k, v in p.d.env.items() if not k.startswith("WEAVEROS")}, stdin=subprocess.DEVNULL, capture_output=True, text=True)
    p.that("nor where nobody can type", r.returncode == 2 and "nobody can type here" in r.stdout, r.stdout[-300:])
    p.begins()
    p.word(wrong=True)
    p.that("another word than the one it asks for, and nothing is done", p.sees("that was not the word, so nothing was done") and p.ended(), p.says()[-300:])
    p.begins()
    p.word(by_hand=False)
    p.that("nor when a program types the right one: no key went down for it", p.sees("the word came, and not from a keyboard") and p.ended(), p.says()[-300:])
    was = p.is_()
    p.begins()
    p.word()
    p.that("the right word from the keyboard, and it counts", p.sees("It begins in  8 seconds"), p.says()[-300:])
    p.moves(720, 410)
    p.that("the mouse moved, and it does not begin", p.sees("you thought better of it, so nothing was done", 3) and p.ended(), p.says()[-300:])
    p.that("and no window of its own ever came up", not p.d.window("^WeaverOS") and p.typed()[:len(was[2])] == was[2])


def goes(p, until, seconds=90):
    """Begun by hand, and gone on to there."""
    p.begins()
    p.word()
    p.sees("It goes.", 20)
    return p.sees(until, seconds, going=True)


def whole(p):
    p.begins()
    p.word()
    p.sees("It goes.", 20)
    was = p.is_()  # after the word: that was typed into the terminal, and here that is no window
    p.that("it says when it is through", p.sees("What it did, with pictures", 240), p.says()[-1500:])
    p.ended()
    said = p.says()
    steps = re.findall(r"^  \d+\. (.*)\n     (.*)$", (said.split("It goes.") + [""])[1], re.M)
    for words, came in steps:
        p.that("it did: %s" % words, came.startswith("as it should be"), came)
    p.that("and that was all of it", "All 8 steps were done, and 8 came out as they should." in said, said[-600:])
    p.as_it_was("afterwards", was)
    page = p.page()
    p.that("its page has a picture for each step, and says that the clipboard is as it was", page.count("<img") == 8 and "Clipboard: as it was" in page and "Pointer: back where it was" in page, page[:600])
    print("        " + (re.findall(r"with pictures: (\S+)", said) or ["no page"])[-1])


class Locked:
    """A screen that takes nothing for a while, as one that is locked. Here none can be locked, so this stands in for it."""

    def __init__(self, times):
        self.times, self.got, self.touches = times, [], []

    def does(self, *what):
        self.times -= 1
        if self.times >= 0:
            raise takeover.Stopped("it is locked")
        self.got.append(what)


def stopped(p):
    """The person's own mouse and keyboard, at moments in which most could go wrong."""
    s = Locked(3)
    guard = takeover.Guard(s)
    guard.down, guard.put, guard.since = {("down", 1)}, (5, 5), 0
    guard.touched()
    guard.gives_back({"pointer": (7, 7)})
    p.that("a screen that is locked while a button is down: it comes up as soon as anything can be sent, and then the pointer goes back", s.got == [("up", 1), ("to", 7, 7)], s.got)
    for what, step, when, does in (
            ("a movement while it pulls a place, with the button down", "  5. pull", lambda: p.down() and not time.sleep(0.4), lambda: p.moves(800, 500)),
            ("a movement while it stands and reads, with the button down", "  5. pull", p.stands, lambda: p.moves(800, 500)),
            ("a key while it types", "  2. press Ctrl+F", lambda: p.down(), lambda: p.presses("a")),
            ("a movement by one pixel while it goes to a title", "  7. make", lambda: p.at() != p.began, lambda: p.moves(p.at()[0] + 1, p.at()[1])),
            ("its terminal closed while the button is down", "  5. pull", lambda: p.down(), lambda: os.kill(p.pid, signal.SIGHUP)),
            ("a button of the mouse", "  4. open", lambda: p.at() != p.began, lambda: p.d.by_hand(("mouse", 1, True), ("mouse", 1, False)))):
        slow = {}
        if "reads" in what:  # it reads for so long that this surely falls into it
            os.makedirs(os.path.join(p.data, "slow"), exist_ok=True)
            with open(os.path.join(p.data, "slow", "tesseract"), "w") as f:
                f.write("#!/bin/sh\nsleep 0.6\nexec '%s' \"$@\"\n" % shutil.which("tesseract"))
            os.chmod(f.name, 0o755)
            slow = {"PATH": os.path.join(p.data, "slow") + os.pathsep + os.environ["PATH"]}
        p.begins(**slow)
        p.word()
        p.sees("It goes.", 20)
        was = p.is_()
        if not p.sees(step, 120, going=True):
            p.that("it came as far as '%s'" % step, False, p.says()[-500:])
            continue
        p.began, end = p.at(), time.monotonic() + 10
        while time.monotonic() < end and not when():
            time.sleep(0.005)
        held = p.down()
        does()
        moment = time.monotonic()
        up = own.until(lambda: not p.down(), 2, 0.002) and time.monotonic() - moment or 99
        came = p.sees("It stopped: its terminal was closed" if "terminal" in what else "It stopped: you stopped it", 5, going=True)
        p.ended()
        p.that("%s ends it" % what, came, p.says()[-400:])
        print("        down at that moment: %s; all of it up after %.3f s" % (held, up))
        if "down" in what:
            p.that("(a button was down)", held, held)
        p.that("%s: what was down is up at once, whatever the hand is at" % what, up < 0.05, up)
        # Where a key of the person's own went is theirs: it ends the takeover, and goes to whatever is in front.
        p.as_it_was(what, was)


def others(p):
    p.that("(it goes)", goes(p, "  4. open"), p.says()[-400:])
    time.sleep(0.2)
    had = p.typed()
    p.d.ask("xdotool", "windowactivate", p.d.window("A letter to ada"))
    p.that("another window that comes to the front stops it, and is named", p.sees("It stopped: 'A letter to ada' came to the front", 10) and p.ended(), p.says()[-400:])
    p.that("and nothing was typed into it, nor is anything down", p.typed() == had and not p.down(), (p.typed(), p.down()))

    p.that("(it goes)", goes(p, "  3. press Escape"), p.says()[-400:])
    w = p.notice(700, 0, 1220, 1080)  # over the middle and the right: what it goes for next lies under it
    time.sleep(5)
    going = p.runs() and "It stopped" not in p.says()
    p.goes_away(w)
    p.that("a notice over what it goes for: it waits until that has gone, and goes on", going and p.sees("What it did, with pictures", 240) and "It stopped" not in p.says(), p.says()[-900:])
    p.ended()

    p.that("(it goes)", goes(p, "  6. take that back"), p.says()[-400:])
    w = p.notice(0, 0, 1920, 1080)
    had = p.says()
    p.that("one that stays, or a lock over all of it: it stops", p.sees("It stopped: something lies over the place, and did not go", 60, going=True), p.says()[-600:])
    p.that("and did nothing more after that", len(re.findall(r"^  \d+\. ", p.says()[len(had):], re.M)) <= 1, p.says()[len(had):])
    p.ended(), p.goes_away(w)
    p.that("and keeps no picture with it", p.page().count("<img") <= 5, p.page().count("<img"))
    p.that("with nothing left down", not p.down(), p.down())


if __name__ == "__main__":
    name, _ = own.part(CHECK["parts"])
    table = Table()
    try:
        {"begun": begun, "whole": whole, "stopped": stopped, "others": others}[name](table)
    finally:
        table.end()
    sys.exit(table.done())
