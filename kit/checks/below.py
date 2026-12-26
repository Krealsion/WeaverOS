"""below: over the whole screen the terminal is a desk. It lies below every other window, a click in it moves none of them, and
its key fetches it with all windows of WeaverOS over it and puts them away together. And where an application's window comes up.
With a session whose windows are real ones, on a desktop that is not shown (apart.py). No window has the keys there: who has
them is told to the terminal, and what Windows does at a click or Alt+Tab is done by hand. For terminal/layers, over_desk and
session/standing."""
CHECK = {"seconds": 60, "needs": ["desk", "windows"], "parts": {"order": {}, "whole": {}, "stands": {}, "known": {}, "bar": {}, "dropped": {}, "asked": {}, "held": {}, "over": {}, "beside": {}}}

import ctypes as C
import ctypes.wintypes as W
import json
import os
import struct
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
from terminal import PIECE, Part, apart  # noqa: E402
from trial import PROGRAM, client, own, system, until, where  # noqa: E402

F4, F11, OTHERS = 61, 68, "another program's"
TICKS, SIZED, HAND = (os.path.join(where.checks(), system.library(name)) for name in ("check-ticks", "check-sized", "check-hand"))
QUIET = {"WEAVEROS_SET_SOUND": "no", "SDL_AUDIO_DRIVER": "dummy"}
u, k = apart.u, C.WinDLL("kernel32")
ACTIVATE, MOUSEACTIVATE, LET_GO, CLICKED_BY_NOBODY = 0x06, 0x21, 0x202, 1
u.CreateWindowExW.restype = W.HWND
MOST = (1500, 900)  # over more than half of the desk, on a screen of 1920 by 1080: it is not seen any more, and the hotkey fetches it
STAYS = 0x13  # neither moved, nor made another size, nor given the keys


class Desk(Part):
    """A terminal, and a session whose applications have windows that lie among those of others."""

    def __init__(self, name, asking=False, also=None, **how):
        super().__init__(name, up=False, **how)
        self.also = also or {}
        self.session = self.pid = None
        self.asking = asking
        self.nobody = self.there(lambda: u.CreateWindowExW(0x80, "STATIC", "", 0x90000000, -30000, -30000, 10, 10, None, None, None, None))
        self.up()

    def up(self):
        door = os.path.join(self.home, "door.json")
        if os.path.exists(door):
            os.remove(door)
        self.session, self.pid, _ = self.desktop.start([PROGRAM, "--home", self.home, *([] if self.asking else ["--developer"])], {**QUIET, **self.also}, os.path.join(self.home, "said.txt"))
        if not until(lambda: os.path.exists(door), 20):
            raise RuntimeError(self.s.read("said.txt"))

    def down(self):
        self.s.guest("shutdown", "the check is done with it", who="joshua")
        if k.WaitForSingleObject(W.HANDLE(self.session), 30000) != 0:
            k.TerminateProcess(W.HANDLE(self.session), 1)

    def end(self):
        self.t.end()
        self.down()
        self.desktop.close()

    def there(self, what):
        return self.desktop.there.submit(what).result()

    def lie(self):
        """Every window that is seen, the one on top first: (what it is, its handle, its box)."""
        out = []

        def one(h, _):
            pid, name, r = W.DWORD(), C.create_unicode_buffer(300), W.RECT()
            if not u.IsWindowVisible(W.HWND(h)):
                return True
            u.GetWindowThreadProcessId(W.HWND(h), C.byref(pid))
            u.GetWindowTextW(W.HWND(h), name, 300)
            u.GetWindowRect(W.HWND(h), C.byref(r))
            what = "desk" if pid.value == self.t.pid and h == (self.t.window() or [0])[0] else name.value
            if what and pid.value in (self.t.pid, self.pid, os.getpid()):
                out.append((what, h, (r.left, r.top, r.right, r.bottom)))
            return True
        each = C.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)(one)
        self.there(lambda: u.EnumDesktopWindows(W.HANDLE(u.GetThreadDesktop(k.GetCurrentThreadId())), each, 0))
        return out

    def order(self):
        return [w[0] for w in self.lie()]

    def lies(self, *order, seconds=6):
        return self.t.until(lambda: self.order() == list(order), seconds)

    def handle(self, what):
        return next((w[1] for w in self.lie() if w[0] == what), None)

    def box(self, what):
        return next((w[2] for w in self.lie() if w[0] == what), None)

    def rises(self, what):
        """Windows makes it the active one, as at a click, by which it comes over all others: so it does where its program may
        have the front. For any other it is asked to lie over all, and then no longer, which nobody is denied."""
        h = self.handle(what)

        def pair():
            for over in (-1, -2):
                u.SetWindowPos(W.HWND(h), W.HWND(over), 0, 0, 0, 0, STAYS)

        def do():
            its, mine = u.GetWindowThreadProcessId(W.HWND(h), None), k.GetCurrentThreadId()
            if its == mine:  # it is the active one of this thread's already
                return pair()
            if not u.AttachThreadInput(mine, its, True):
                raise OSError("the window's thread could not be joined")
            u.SetActiveWindow(W.HWND(self.nobody))  # it was the active one of its own thread, and nothing would be done
            u.SetActiveWindow(W.HWND(h))
            now = u.GetActiveWindow()
            u.AttachThreadInput(mine, its, False)
            if now != h:
                raise OSError("it was not made the active one")
            pair()
        self.there(do)

    def key(self):
        """The hotkey, by somebody who has seen what came of it before: what is pressed sooner is dropped."""
        time.sleep(0.4)
        self.t.hotkey()

    def has_keys(self, what):
        self.t.send(5, str(self.handle(what) or 0))

    def clicked(self, x, y):
        """In the desk, with all that Windows does before its program hears of the button."""
        h = self.handle("desk")
        self.t.tell_window(h, MOUSEACTIVATE, h)
        self.rises("desk")
        self.has_keys("desk")
        self.t.click(x, y)
        self.t.tell_window(h, LET_GO)

    def picked(self):
        """By Alt+Tab."""
        h = self.handle("desk")
        self.has_keys("desk")
        self.t.tell_window(h, ACTIVATE, CLICKED_BY_NOBODY)

    def screens(self):
        all_ = []
        each = C.WINFUNCTYPE(W.BOOL, W.HMONITOR, W.HDC, C.POINTER(W.RECT), W.LPARAM)(lambda m, dc, r, _: all_.append((r.contents.left, r.contents.top, r.contents.right, r.contents.bottom)) or True)
        self.there(lambda: u.EnumDisplayMonitors(None, None, each, 0))
        return all_

    def another(self, x, y, w, h, title=OTHERS):
        """A window of another program's: this one."""
        self.handle_of_another = self.there(lambda: u.CreateWindowExW(0, "STATIC", title, 0x10CF0000, x, y, w, h, None, None, None, None))
        self.rises(title)

    def windows(self):
        """What the session says of its windows."""
        c = client.Connection("127.0.0.1:" + self.s.port, "secret-of-ada", claimed="ada+compat")
        try:
            return {w["piece"]: w for w in c.call("living.LookWindows", {}, role="living.desk").fields["all"]}
        finally:
            c.close()

    def opens(self, name, lib=PIECE):
        """An application by that name, with it for a title, as all the checks have are called alike."""
        self.t.enter("load %s %s" % (name, self.s.lib(lib, name + ".dll")), sees="'%s' is loaded" % name)
        self.t.until(lambda: self.windows().get(name, {}).get("number"))
        h = self.windows()[name]["number"]
        self.there(lambda: u.SetWindowTextW(W.HWND(h), name))
        return h

    def over(self):
        """What the terminal knows of them: {name: (down, in front)}, in its order."""
        return {o[0][4:]: (o[2], o[3]) for o in self.t.shows().get("over", [])}


def begin(p):
    t = p.begin()
    if not t.shows()["full"]:
        t.key(F11)
    p.that("over the whole screen", t.until(lambda: t.shows()["full"]) and p.lies("desk"), p.order())
    return t


def order(p):
    """Which lies over which."""
    t = begin(p)
    p.opens("one")
    p.that("what is opened from the desk comes up over it", p.lies("one", "desk"), p.order())
    p.that("and has the keys", t.until(lambda: p.over().get("one") == (False, True)), p.over())
    x, y = p.box("desk")[2] // 2, p.box("desk")[3] - 90
    p.clicked(x, y)
    time.sleep(0.4)
    p.that("a click in the desk leaves it below", p.order() == ["one", "desk"], p.order())
    t.type("status")
    p.that("and what is typed is the desk's", t.until(lambda: t.shows()["line"] == "status"), t.shows()["line"])
    t.clear()

    p.opens("two")
    p.that("a second one comes over the first", p.lies("two", "one", "desk"), p.order())
    p.rises("one")
    p.that("one that is clicked comes over the other, and the desk stays", p.lies("one", "two", "desk"), p.order())
    p.another(90, 80, *MOST)
    p.has_keys(OTHERS)
    was = p.box(OTHERS)
    p.that("another program's lies over all of it", p.lies(OTHERS, "one", "two", "desk"), p.order())
    p.key()
    p.that("the hotkey fetches the desk with all of ours over it, in their order", p.lies("one", "two", "desk", OTHERS), p.order())
    p.key()
    p.that("and puts all of it away together", p.lies(OTHERS), p.order())
    p.key()
    p.that("and all are there again, as they lay", p.lies("one", "two", "desk", OTHERS), p.order())
    p.that("nothing was done to the other program's", p.box(OTHERS) == was, (p.box(OTHERS), was))

    p.rises(OTHERS)
    p.has_keys(OTHERS)
    p.that("the other program's comes over it again", p.lies(OTHERS, "one", "two", "desk"), p.order())
    p.picked()
    p.that("so it is when it is picked by Alt+Tab", p.lies("one", "two", "desk", OTHERS), p.order())
    p.rises(OTHERS)
    p.clicked(x, y)
    time.sleep(0.4)
    p.that("a click where it can be seen fetches nothing", p.order() == [OTHERS, "one", "two", "desk"], p.order())
    p.key()
    p.that("and the hotkey fetches it then, as hardly any of it is seen, wherever the keys are", p.lies("one", "two", "desk", OTHERS), p.order())
    p.rises(OTHERS)
    p.lies(OTHERS, "one", "two", "desk")

    t.key(F11)
    p.that("as a strip it lies in front of all, as ever", p.lies("desk", OTHERS, "one", "two"), p.order())
    t.key(apart.ESCAPE)
    p.that("and goes alone", p.lies(OTHERS, "one", "two"), p.order())
    p.key()
    t.key(F11)
    p.that("over the whole screen again it is below", p.lies("one", "two", "desk", OTHERS), p.order())


def whole(p):
    """A game over the whole screen, and one on another."""
    t = begin(p)
    one = p.opens("one")
    p.opens("two")
    x0, y0, x1, y1 = p.box("desk")
    t.put_window(one, x0, y0, x1 - x0, y1 - y0)
    t.until(lambda: p.box("one") == (x0, y0, x1, y1))
    p.rises("one")
    p.has_keys("one")
    p.that("one that covers all of it lies over it, as any does", p.lies("one", "two", "desk"), p.order())
    p.key()
    p.that("the hotkey fetches the desk from under it", p.lies("two", "desk", "one"), p.order())
    p.key()
    p.that("and then puts all away", t.until(lambda: p.order() == []), p.order())
    p.key()
    p.that("and has the desk in sight again, and it stays so", p.lies("two", "desk", "one") and own.stays(lambda: p.order() == ["two", "desk", "one"], 0.6), p.order())
    t.enter("launch one", sees="is open already")
    p.that("asked for by its name it is there again", p.lies("one", "two", "desk"), p.order())
    t.put_window(one, x0 + 60, y0 + 50, x1 - x0 - 120, y1 - y0 - 100)
    t.until(lambda: p.box("one")[0] == x0 + 60)
    p.key()
    p.that("a large one, that leaves an edge of the desk, is the desk's: one press puts all of it away", t.until(lambda: p.order() == [], 3), p.order())
    p.key()
    p.that("and one brings it back", p.lies("one", "two", "desk", seconds=3), p.order())
    p.that("Windows' taskbar steps back for each of them, and with it from the bar at the foot", t.until(lambda: sorted(t.shows()["without_taskbar"]) == sorted([one, p.handle("two")])), (t.shows()["without_taskbar"], one, p.handle("two")))
    t.put_window(one, x1 + 40, y1 + 40, 400, 300)
    p.has_keys("one")
    t.until(lambda: p.box("one")[0] == x1 + 40)
    p.key()
    p.that("one beside the desk goes with it", t.until(lambda: p.order() == []), p.order())
    p.key()
    p.that("and comes with it", t.until(lambda: sorted(p.order()) == ["desk", "one", "two"] and p.order()[-1] == "desk"), p.order())
    if len(p.screens()) > 1:
        p.that("and that one's screen keeps its taskbar", t.until(lambda: t.shows()["without_taskbar"] == [p.handle("two")]), (t.shows()["without_taskbar"], p.handle("two")))
    # A session that is long at something, as one that loads a game: whoever presses the key does not wait for it.
    trial.suspend(p.pid, True)
    try:
        p.key()
        gone = t.until(lambda: "desk" not in p.order(), 1)
        p.key()
        began = time.monotonic()
        back = t.until(lambda: "desk" in p.order(), 1)
        p.that("while the session stands still the desk goes and comes all the same", gone and back, (gone, back, time.monotonic() - began))
    finally:
        trial.suspend(p.pid, False)
    p.that("and its windows come over it once it goes on", t.until(lambda: sorted(p.order()) == ["desk", "one", "two"] and p.order()[-1] == "desk"), p.order())
    p.another(90, 80, *MOST)
    p.has_keys(OTHERS)
    was = p.order()[1:]
    trial.suspend(p.pid, True)
    try:
        p.key()
        p.that("fetched meanwhile it comes over another program's at once", t.until(lambda: p.order()[:1] == ["desk"] and OTHERS in p.order(), 1), p.order())
        t.send(1, "meanwhile")
        p.that("and takes what is typed", t.until(lambda: t.shows()["line"] == "meanwhile", 2), t.shows()["line"])
    finally:
        trial.suspend(p.pid, False)
    p.that("and they over it, in their order, as soon as they can", p.lies(*was, OTHERS), (p.order(), was))
    p.there(lambda: u.SetWindowPos(W.HWND(p.handle_of_another), None, 0, 0, 600, 400, 0x16))  # no more than a corner is under it
    p.rises(OTHERS)
    p.has_keys(OTHERS)
    p.lies(OTHERS, *was)
    before = p.box(OTHERS)
    p.key()
    p.that("under a small window of another program's one still sees it: one press puts all of it away, though the keys are there", p.lies(OTHERS, seconds=3), p.order())
    p.key()
    p.that("and the next brings it back as it lay, the other program's where it was", p.lies(*was, OTHERS, seconds=3) and p.box(OTHERS) == before, (p.order(), p.box(OTHERS), before))


def stands(p):
    """Where a window comes up."""
    t = begin(p)
    room = W.RECT()
    p.there(lambda: u.SystemParametersInfoW(0x30, 0, C.byref(room), 0))  # what no taskbar takes of the first screen
    middle = lambda b: (abs((b[0] + b[2]) - (room.left + room.right)) < 6, abs((b[1] + b[3]) - (room.top + room.bottom)) < 6)  # noqa: E731
    one = p.opens("one")
    if (p.box("desk")[0], p.box("desk")[1]) == (0, 0):
        p.that("the first time in the middle of the screen", middle(p.box("one")) == (True, True), (p.box("one"), (room.left, room.top, room.right, room.bottom)))
    p.opens("two")
    a, b = p.box("one"), p.box("two")
    p.that("a second that is as large does not hide it", 20 <= b[0] - a[0] <= 80 and b[0] - a[0] == b[1] - a[1], (a, b))
    size = (a[2] - a[0], a[3] - a[1])
    t.put_window(one, 61, 73, *size)
    file = os.path.join(p.home, "windows.json")

    def kept():
        try:
            with open(file, encoding="utf-8") as f:
                return json.load(f)
        except (OSError, ValueError):
            return {}
    p.that("where it stands is written down", until(lambda: abs(kept().get("one", {}).get("x", 0) - 61) < 20, 5), kept())
    t.enter("unload one", sees="is unloaded")
    t.until(lambda: p.handle("one") is None)
    p.opens("one")
    p.that("the next time it is there again", p.box("one") == (61, 73, 61 + size[0], 73 + size[1]), p.box("one"))
    others = [r for r in p.screens() if r != p.box("desk")]
    if others:  # a PC with one screen has nothing to show here
        x, y = others[-1][0] + 90, others[-1][1] + 110
        t.put_window(p.handle("one"), x, y, *size)
        until(lambda: abs(kept().get("one", {}).get("x", 0) - x) < 20, 5)
        t.enter("unload one", sees="is unloaded")
        t.until(lambda: p.handle("one") is None)
        p.opens("one")
        p.that("also on another screen", p.box("one") == (x, y, x + size[0], y + size[1]), (p.box("one"), others[-1]))
        p.key()
        t.until(lambda: p.order() == [])
        p.key()
        p.that("from which it goes and to which it comes with the desk", t.until(lambda: p.order()[-1:] == ["desk"] and len(p.order()) == 3) and p.box("one")[:2] == (x, y), (p.order(), p.box("one")))
        t.put_window(p.handle("one"), 61, 73, *size)
        until(lambda: abs(kept().get("one", {}).get("x", 0) - 61) < 20, 5)
    p.down()
    p.up()
    p.that("and after a restart of the session", t.until(lambda: p.order().count("check-piece") == 2, 15) and (61, 73, 61 + size[0], 73 + size[1]) in [w[2] for w in p.lie()], p.lie())
    p.that("over the desk, though nobody opened it from there", t.until(lambda: p.order()[-1:] == ["desk"] and len(p.order()) == 3), p.order())
    # By the cross at its corner it is put away, and that is so until somebody wants it.
    at = lambda name: next((w["number"] for n, w in p.windows().items() if n == name), 0)  # noqa: E731
    t.until(lambda: t.let_in() and at("one"))
    p.there(lambda: u.PostMessageW(W.HWND(at("one")), 0x10, 0, 0))
    p.that("what was put away is written down as well", until(lambda: kept().get("one", {}).get("away") is True, 5), kept())
    p.down()
    p.up()
    t.until(lambda: t.let_in() and "one" in p.windows(), 15)
    p.that("and stays away over a restart, while the others are there", t.until(lambda: p.order().count("check-piece") == 1, 15) and own.stays(lambda: p.order().count("check-piece") == 1, 1.5), (p.order(), p.windows()))
    p.that("the bar has it, as one that is put away", t.until(lambda: p.over().get("one", (False,))[0]), p.over())
    t.enter("launch one", sees="is open again")
    p.that("until it is wanted: then it is where it stood", t.until(lambda: (61, 73, 61 + size[0], 73 + size[1]) in [w[2] for w in p.lie()]) and until(lambda: "away" not in kept().get("one", {}), 5), (p.lie(), kept()))
    p.there(lambda: u.PostMessageW(W.HWND(at("one")), 0x10, 0, 0)), until(lambda: kept().get("one", {}).get("away"), 5)
    t.enter("unload one", sees="is unloaded")
    p.opens("one")
    p.that("one that was closed is seen when it is opened anew", p.box("one") is not None, (p.lie(), kept()))
    t.until(lambda: p.order()[-1:] == ["desk"] and len(p.order()) == 3)
    # As by `restart`: the new terminal comes up in the place of the one before, over the session's windows that are there already. It
    # asks for the session once the other is gone, and learns only then whose they are.
    was, before = [w[1] for w in p.lie()][:-1], t.process
    with open(os.path.join(p.data, "config.txt"), "w", encoding="utf-8") as f:
        f.write("full_screen = yes\n")
    t.process, pid, t.tid = p.desktop.start([t.program, "--silent", "--again", str(t.pid)], t.env, t.out)
    until(lambda: any(w[2] and w[1] == "WeaverOS" for w in p.desktop.windows(pid)), 15)
    time.sleep(0.3)
    k.TerminateProcess(W.HANDLE(before), 0)
    t.pid = pid
    p.that("a terminal that takes another's place has the windows over it that were there before", t.until(lambda: t.shows().get("process") == pid and t.let_in(), 15)
           and t.until(lambda: t.shows()["full"] and [w[1] for w in p.lie()][:-1] == was and p.order()[-1:] == ["desk"], 6), (p.lie(), was))

    def stood(**at):
        t.until(lambda: t.let_in())
        t.enter("unload one", sees="is unloaded")
        time.sleep(0.6)
        p.down()
        with open(file, encoding="utf-8") as f:
            all_ = json.load(f)
        all_["one"] = {**all_["one"], **at}
        with open(file, "w", encoding="utf-8") as f:
            json.dump(all_, f)
        p.up()
        t.until(lambda: t.let_in(), 15)
        p.opens("one")
        return p.box("one")
    inside = lambda b: room.left <= b[0] + 12 and room.top <= b[1] + 12 and b[2] - 12 <= room.right and b[3] - 12 <= room.bottom  # noqa: E731
    gone = stood(x=9000, y=9000)
    p.that("where that screen is gone it is on one that is there", inside(gone), gone)
    under = stood(x=300, y=-400)
    p.that("and so it is where its title could not be taken hold of", inside(under), under)


def known(p):
    """What the terminal knows of them, for its bar."""
    t = begin(p)
    p.opens("one")
    p.opens("ticks", TICKS)
    p.that("they are known in the order in which they were opened, and the one with the keys", t.until(lambda: list(p.over().items()) == [("one", (False, False)), ("ticks", (False, True))]), p.over())
    p.clicked(p.box("desk")[2] // 2, p.box("desk")[3] - 90)
    t.enter("launch one", sees="is open already")
    p.that("one that is open is brought to the front", p.lies("one", "ticks", "desk") and t.until(lambda: p.over()["one"] == (False, True)), (p.order(), p.over()))
    t.enter("drive ticks put-away", sees="ticks: put-away")
    p.that("one that is put away is down", p.lies("one", "desk") and t.until(lambda: p.over()["ticks"] == (True, False)), (p.order(), p.over()))
    p.that("and the session knows it", p.windows()["ticks"]["away"] and not p.windows()["one"]["away"], p.windows())
    p.key()
    t.until(lambda: p.order() == [])
    p.key()
    p.that("fetched with all the others it stays down", p.lies("one", "desk"), p.order())
    t.enter("drive ticks show", sees="ticks: show")
    p.that("shown, it is over all again", p.lies("ticks", "one", "desk") and t.until(lambda: p.over()["ticks"] == (False, True)), (p.order(), p.over()))

    def seconds():
        return next((float(w.split(": ")[1]) for w in p.s.guest("read", "ticks").splitlines() if w.startswith("Seconds: ")), -1)
    before = seconds()
    p.that("it goes on while it is seen", until(lambda: seconds() > before + 0.5, 6), (before, seconds()))
    p.key()
    t.until(lambda: p.order() == [])
    time.sleep(0.3)
    before = seconds()
    time.sleep(1.5)
    p.that("while all is put away it stands still", seconds() - before < 0.1, (before, seconds()))
    p.that("and is not down for that", not p.windows()["ticks"]["away"], p.windows())
    p.key()
    t.until(lambda: p.order()[-1:] == ["desk"])
    p.that("and goes on as it is fetched", until(lambda: seconds() > before + 0.3, 6), (before, seconds()))

    one = p.handle("one")
    title = lambda: p.there(lambda: at_title(one))  # noqa: E731
    dark = t.until(lambda: sum(title()) < 150)
    p.that("its title is as dark as the desk", dark, title())
    t.enter("theme light", "This is light")
    p.that("and follows the theme", t.until(lambda: sum(title()) > 450), title())


def bar(p):
    """The bar at the foot has them, and a click there does to each what it says."""
    t = begin(p)
    p.opens("one")
    ticks = p.opens("ticks", TICKS)
    items = lambda: {x["name"]: (x["down"], x["front"]) for x in t.shows()["desk_bar"]}  # noqa: E731
    named = {n: w["title"] for n, w in p.windows().items()}
    p.that("both are in it, the one with the keys marked", t.until(lambda: items() == {named["one"]: (False, False), named["ticks"]: (False, True)}), (items(), named))

    def press(name):
        t.until(lambda: named[name] in items())
        at = next(x for x in t.shows()["desk_bar"] if x["name"] == named[name])
        p.clicked(at["x"], at["y"])
    press("ticks")
    p.that("a click on the one in front puts it down, though the click itself took the keys from it", p.lies("one", "desk") and t.until(lambda: items()[named["ticks"]] == (True, False)), (p.order(), items()))
    p.key()
    t.until(lambda: p.order() == [])
    p.that("away with all the others nothing else is down", items()[named["one"]][0] is False, items())
    p.key()
    p.lies("one", "desk")
    press("ticks")
    p.that("another brings it back, over all, with the keys", p.lies("ticks", "one", "desk") and t.until(lambda: items()[named["ticks"]] == (False, True)), (p.order(), items()))
    press("one")
    p.that("one that lies behind comes forward", p.lies("one", "ticks", "desk") and t.until(lambda: items()[named["one"]] == (False, True)), (p.order(), items()))
    p.clicked(p.box("desk")[2] // 2, p.box("desk")[3] - 90)
    time.sleep(0.8)
    p.that("a click in a place leaves both where they lie, and none has the keys", p.order() == ["one", "ticks", "desk"] and not any(f for _, f in items().values()), (p.order(), items()))
    press("one")
    p.that("and then the one on top gets the keys first, and is not put down", t.until(lambda: items()[named["one"]] == (False, True)) and p.order() == ["one", "ticks", "desk"], (p.order(), items()))
    p.there(lambda: u.ShowWindow(W.HWND(ticks), 6))  # by the button of Windows' own
    p.that("one that is minimised by its own button is down there too", t.until(lambda: items()[named["ticks"]] == (True, False)), items())
    press("ticks")
    p.that("and comes back from there", t.until(lambda: items()[named["ticks"]] == (False, True)) and p.order()[0] == "ticks", (p.order(), items()))

    wheel = lambda name: next(x for x in t.shows()["desk_bar"] if x["name"] == named[name]).get("wheel")  # noqa: E731
    at = next(x for x in t.shows()["desk_bar"] if x["name"] == named["one"])
    t.point(at["x"], at["y"])
    p.that("the one under the mouse has the sign of its settings, and no other", t.until(lambda: wheel("one")) and not wheel("ticks"), t.shows()["desk_bar"])
    was = items(), p.order()
    p.clicked(*[round(x) for x in wheel("one")])
    p.that("which shows what can be set of it, and leaves its window where it is", t.until(lambda: any(x["what"] == "live" for x in t.shows()["places"]) and "Live: one" in t.shows()["row"] + str(t.shows()["places"])) and items()[named["one"]][0] == was[0][named["one"]][0], (items(), was, t.shows()["places"]))
    t.key(apart.ESCAPE), t.until(lambda: t.shows()["at"] == "you")

    def row(name):
        """One click on its row in Status."""
        at = next(s for x in t.shows()["places"] if x["what"] == "status" for s in x["spots"] if s[0].split()[:2] == ["\u00b7", name] or s[0].split()[:1] == [name])
        p.clicked(at[1], at[2])
    row("one")
    p.that("one click on its row in Status brings an application to the front", p.lies("one", "ticks", "desk") and t.until(lambda: items()[named["one"]] == (False, True)), (p.order(), items()))
    press("one")
    t.until(lambda: items()[named["one"]] == (True, False))
    row("one")
    p.that("and back, where it was put down", p.lies("one", "ticks", "desk") and t.until(lambda: items()[named["one"]] == (False, True)), (p.order(), items()))


def drops(h, path):
    """A file is let go of over this window, as Windows itself tells it."""
    words = path.encode("utf-16-le") + b"\0\0\0\0"
    k.GlobalAlloc.restype, k.GlobalAlloc.argtypes = C.c_void_p, [W.UINT, C.c_size_t]
    k.GlobalLock.restype, k.GlobalLock.argtypes, k.GlobalUnlock.argtypes = C.c_void_p, [C.c_void_p], [C.c_void_p]
    held = k.GlobalAlloc(0x2042, 20 + len(words))
    at = k.GlobalLock(held)
    C.memmove(at, struct.pack("<IiiII", 20, 40, 40, 0, 1) + words, 20 + len(words))
    k.GlobalUnlock(held)
    return u.PostMessageW(W.HWND(h), 0x233, held, 0)


def dropped(p):
    """A file of settings on the window of an application: they are laid on it."""
    import settings
    t = begin(p)
    lib = p.s.lib(settings.SETTLED, "settled.dll")
    t.enter('load settled %s --assets "%s"' % (lib, settings.ASSETS), sees="'settled' is loaded")
    t.until(lambda: p.windows().get("settled", {}).get("number"))
    h = p.windows()["settled"]["number"]
    says = lambda: " ".join(p.s.guest("read", "settled", who="joshua").split())  # noqa: E731
    until(lambda: "letters 14" in says())
    folder = own.folder("dropped here")
    spring, other = os.path.join(folder, "spring \u2013 mine.txt"), os.path.join(folder, "a letter.txt")
    with open(spring, "w", encoding="utf-8") as f:
        f.write("# as somebody set it\n[settled]\nletters = 20\ngrass = #c08a3a\n")
    with open(other, "w", encoding="utf-8") as f:
        f.write("Dear Ada,\nletters = 9\n")
    p.there(lambda: drops(h, spring))
    p.that("what it sets is so at once", until(lambda: "letters 20" in says() and "grass c08a3a" in says(), 8), (says(), p.s.guest("notes", "settled")[-600:]))
    p.that("and is said, with what file it was", until(lambda: "a file was dropped on its window: 'spring \u2013 mine.txt' is laid on settled: letters is 20; grass is #c08a3a" in p.s.guest("notes", "settled"), 4), p.s.guest("notes", "settled")[-600:])
    p.there(lambda: drops(h, other))
    p.that("any other file does nothing, and that is said too", until(lambda: "'a letter.txt' holds no settings that somebody handed on" in p.s.guest("notes", "settled"), 6) and "letters 20" in says(), p.s.guest("notes", "settled")[-600:])


def at_title(h):
    """The colour of a window's title, from the window's own picture."""
    g, r = C.WinDLL("gdi32"), W.RECT()
    for f, gives, takes in ((u.GetWindowDC, W.HDC, [W.HWND]), (g.CreateCompatibleDC, W.HDC, [W.HDC]), (g.CreateCompatibleBitmap, W.HBITMAP, [W.HDC, C.c_int, C.c_int]),
                            (g.SelectObject, W.HGDIOBJ, [W.HDC, W.HGDIOBJ]), (g.GetPixel, W.COLORREF, [W.HDC, C.c_int, C.c_int]), (u.PrintWindow, W.BOOL, [W.HWND, W.HDC, W.UINT]),
                            (g.DeleteObject, W.BOOL, [W.HGDIOBJ]), (g.DeleteDC, W.BOOL, [W.HDC]), (u.ReleaseDC, C.c_int, [W.HWND, W.HDC])):
        f.restype, f.argtypes = gives, takes
    u.GetWindowRect(W.HWND(h), C.byref(r))
    of = u.GetWindowDC(h)
    on, paper = g.CreateCompatibleDC(of), g.CreateCompatibleBitmap(of, r.right - r.left, r.bottom - r.top)
    before = g.SelectObject(on, paper)
    u.PrintWindow(h, on, 2)
    c = g.GetPixel(on, (r.right - r.left) // 2, 12)
    g.SelectObject(on, before), g.DeleteObject(paper), g.DeleteDC(on), u.ReleaseDC(h, of)
    return c & 255, c >> 8 & 255, c >> 16 & 255


def asked(p):
    """The session's own dialog lies over everything, whatever is fetched."""
    t = begin(p)
    asks = "WeaverOS asks you"
    t.enter("load one %s" % p.s.lib(PIECE, "one.dll"), sees="load one")
    p.that("the dialog is over the desk", p.lies(asks, "desk", seconds=15), p.order())
    p.another(90, 80, *MOST)
    p.has_keys(OTHERS)
    p.key()
    p.that("and over what is fetched", p.lies(asks, "desk", OTHERS), p.order())
    p.clicked(p.box("desk")[2] // 2, p.box("desk")[3] - 90)
    time.sleep(0.3)
    p.that("and after a click there", p.order() == [asks, "desk", OTHERS], p.order())
    p.key()
    p.that("it stays when all is put away, as it waits for an answer", p.lies(asks, OTHERS), p.order())


TAKES, STEPS, LETS_GO, HOLDS, SWEEPS = range(0x8001, 0x8006)  # what check-hand hears
# Nobody shows what Direct3D hands over on a desktop that is not seen: it waits 75 ms for each picture there. This way it waits for
# the next of sixty a second, as before a screen.
AS_BEFORE_A_SCREEN = {"SDL_RENDER_DRIVER": "software"}


class Hand:
    """A hand on a window, by check-hand: it takes the session's messages in a loop, as Windows does for as long as a person holds a
    window, and moves the window from in there. Windows' own loop is never begun by a check: it puts the person's pointer onto the
    window, and there is one pointer for all desktops. That it goes the same way with a real hand is for a person to see."""

    def __init__(self, p, name):
        self.p, self.name, self.h = p, name, p.windows()[name]["number"]
        self.ear = int(self.words("hand")[0]["text"].split(": ")[1])

    def tell(self, what, a=0, b=0):
        """Said to it and waited for; it answers a number."""
        out = C.c_size_t()
        self.p.there(lambda: u.SendMessageTimeoutW(W.HWND(self.ear), what, W.WPARAM(a), W.LPARAM(b), 2, 10000, C.byref(out)))
        return out.value

    def holds(self):
        return self.tell(HOLDS) == 1

    def takes(self):
        self.p.there(lambda: u.PostMessageW(W.HWND(self.ear), TAKES, W.WPARAM(self.h), 0))
        return until(self.holds, 5)

    def step(self, right, wider=0):
        """And how long it took until the window was there, with what is in it."""
        a = time.perf_counter()
        self.tell(STEPS, right, wider)
        return time.perf_counter() - a

    def lets_go(self):
        self.tell(LETS_GO)
        return not self.holds()

    def wide(self):
        r = W.RECT()
        self.p.there(lambda: u.GetClientRect(W.HWND(self.h), C.byref(r)))
        return r.right

    def words(self, of=None):
        c = client.Connection("127.0.0.1:" + self.p.s.port, "secret-of-ada", claimed="ada+compat")
        try:
            return c.call("living.Read", {"piece": of or self.name}, role="living.desk").fields["words"]
        finally:
            c.close()

    def laid_out(self):
        """For how wide a window that is, what is in it: its first row stands in the middle."""
        row = self.words()[0]
        return round(2 * row["x"] + row["width"])

    def says(self):
        """What is written in it, by the first word of each row; asked of the session, and how long that took."""
        a = time.perf_counter()
        words = [w["text"] for w in self.words()]
        return {k_: float(v) for k_, v in (row.split(": ") for row in words if ": " in row)}, time.perf_counter() - a


def held(p):
    """While a hand has a window nothing stands still: neither what is in it, nor another, nor the session."""
    begin(p)
    p.opens("hand", HAND)
    p.opens("sized", SIZED)
    p.opens("ticks", TICKS)
    hand, other = Hand(p, "sized"), Hand(p, "ticks")
    until(lambda: hand.says()[0]["Seconds"] > 0.5, 8)
    p.s.guest("press", "sized", "Space")  # it counts from here
    was = p.box("sized")
    p.that("a hand takes a window by its title", hand.takes(), hand.holds())
    try:
        hand.words()
    except client.Denied as e:  # it stands still, and nothing below could be asked
        return p.that("the session goes on meanwhile", False, e)
    (before, _), (beside, _), began, slow, took = hand.says(), other.says(), time.perf_counter(), 0, []
    for i in range(60):
        took.append(hand.step(4))
        time.sleep(0.01)
        if i % 20 == 5:
            slow = max(slow, hand.says()[1])
    time.sleep(1)  # and it rests, with the window in it
    now, there, gone = hand.says()[0], other.says()[0], time.perf_counter() - began
    p.that("it still has it, and the window goes along", hand.holds() and p.box("sized")[0] == was[0] + 240, (was, p.box("sized")))
    p.that("the window is with the hand: most steps are there within two pictures of a screen", sorted(took)[45] < 0.035, [round(1000 * s) for s in sorted(took)])
    p.that("whoever asks the session has an answer meanwhile", slow < 0.5, slow)
    fast = [(b["Seconds"] - a["Seconds"]) / gone for a, b in ((before, now), (beside, there))]
    p.that("and each second is a second, in this one and in the other", all(0.85 < f < 1.15 for f in fast), fast)
    p.that("it never stood still for long", now["Still"] < 1000, now)
    p.that("it lets go", hand.lets_go(), hand.holds())

    for how in ("", "pause"):
        if how:
            p.s.guest("drive", "sized", how)
        sizes = hand.says()[0]["Sizes"]
        p.that("one takes it by its edge" + (", and it is paused" if how else ""), hand.takes(), hand.holds())
        if not how:
            hand.tell(SWEEPS, 12, 9)
            now = until(lambda: hand.says()[0]["Sizes"] - sizes >= 12, 2) and hand.says()[0]  # noqa: B023
            p.that("it is drawn in each size that it has on the way", bool(now), (sizes, hand.says()[0], p.box("sized")))
        fits = []
        for _ in range(12):
            hand.step(0, wider=9)
            fits.append((hand.laid_out(), hand.wide()))
        p.that("at each step what is in it has the size that the window has then", all(abs(a - b) <= 1 for a, b in fits) and hand.holds(), fits)
        p.that("it lets go again", hand.lets_go(), hand.holds())
    p.s.guest("drive", "sized", "play")

    # The menu of a title has such a loop too: for its messages session/test_held_by_hand.cpp stands, and for the rest a hand.
    before = hand.says()[0]["Seconds"]
    p.that("and then it goes on as ever", until(lambda: hand.says()[0]["Seconds"] > before + 0.5, 4), (before, hand.says()))


def over(p):
    """What takes the window away, or the whole session, does so while a hand has it."""
    begin(p)
    p.opens("hand", HAND)
    p.opens("sized", SIZED)
    p.opens("ticks", TICKS)
    hand = Hand(p, "sized")
    p.that("a hand takes a window by its edge", hand.takes(), hand.holds())
    hand.step(0, wider=9)
    p.that("an application is closed while a hand has its window", "unloaded" in p.s.guest("unload", "sized"), p.s.read("said.txt")[-400:])
    p.that("the window is gone, and the hand has nothing", p.lies("ticks", "hand", "desk") and until(lambda: not hand.holds(), 5), (p.order(), hand.holds()))
    before = Hand(p, "ticks").says()[0]["Seconds"]
    p.that("the others go on", until(lambda: Hand(p, "ticks").says()[0]["Seconds"] > before + 0.5, 4), before)
    p.opens("sized", SIZED)
    hand = Hand(p, "sized")
    p.that("it is opened again, and a hand has it again", hand.takes(), hand.holds())
    p.s.guest("shutdown", "in the middle of it", who="joshua")
    p.that("the session ends when it is told to, whoever has a window", k.WaitForSingleObject(W.HANDLE(p.session), 15000) == 0, p.s.read("said.txt")[-400:])
    p.up()


def beside(p):
    """While places are edited, the list of what one is made of keeps clear of a game that lies over them."""
    t = begin(p)
    one = p.opens("one")
    t.key(F4)
    t.until(lambda: t.shows()["editing"])
    t.send(1, "2")
    rows = lambda: [(r[1], r[2]) for r in t.shows()["palette"]]  # noqa: E731
    x0, y0 = p.box("desk")[:2]
    p.that("the list stands beside the place", t.until(lambda: len(rows()) > 3), t.shows()["palette"])
    time.sleep(0.5)
    left, top, right, foot = p.box("one")
    x, y = rows()[0]
    t.put_window(one, int(x0 + x - (right - left) / 2), int(y0 + y - 40), right - left, foot - top)

    def clear():
        a, b, c, d = p.box("one")
        return rows() and not any(a - x0 <= x <= c - x0 and b - y0 <= y <= d - y0 for x, y in rows())
    p.that("a game that comes to lie over it has it go where one sees it", t.until(lambda: p.box("one")[1] == int(y0 + y - 40)) and t.until(clear), (p.box("one"), p.box("desk"), rows()))


PARTS = {"order": (order, {}), "whole": (whole, {}), "stands": (stands, {}), "known": (known, {}), "bar": (bar, {}), "dropped": (dropped, {}), "asked": (asked, {"asking": True}), "held": (held, {"also": AS_BEFORE_A_SCREEN}), "over": (over, {}), "beside": (beside, {})}

if __name__ == "__main__":
    sys.exit(own.tried(Desk, PARTS))
