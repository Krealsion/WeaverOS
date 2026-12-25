"""face: the terminal's own window as a person arranges it: its keys, the whole screen, the places it is split into, and what
stands in them. For terminal/actions, arrangement, places and widgets. On a desktop that is not shown (apart.py)."""
CHECK = {"seconds": 60, "needs": ["desk"], "parts": {"keys": {}, "full": {}}}

import json
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from terminal import Part, apart, letters  # noqa: E402,F401
from trial import own, system, until  # noqa: E402,F401


def keys(p):
    t = p.begin()
    p.that("`keys` says every key, and what keys.txt calls it", t.enter("keys", "Ctrl+Shift+D") and "whole-row" in t.said() and "Everywhere, also in a program's tab" in t.said(), t.said()[-500:])
    p.write("keys.txt", "whole-row = F9\nfly = F5\ndesk = Ctrl+Tab\n")
    p.that("the file counts as it is saved, and what is wrong in it is said by its row", t.until(lambda: "keys.txt, row 2: `fly = F5`: there is no action called that" in t.said() and "row 3" in t.said() and "`next-tab` already" in t.said()), t.said()[-500:])
    t.type("x" * 400)
    t.until(lambda: "xxx" in t.row())
    tall = lambda: t.shows()["marks"]["whole-row"]  # noqa: E731
    p.that("the marks say the other key", t.until(lambda: tall() == "F9"), t.shows()["marks"])
    p.that("which does it, and the one before does not", (t.key(apart.E, apart.CTRL), own.stays(lambda: not t.shows()["whole"], 0.3), t.key(66), t.until(lambda: t.shows()["whole"]))[1::2] == (True, True), t.shows()["whole"])
    t.clear()
    os.remove(os.path.join(p.data, "terminal", "keys.txt"))
    p.that("without the file all is as it was", t.until(lambda: tall() == "Ctrl+E"), t.shows()["marks"])


F11 = 68 if system.WINDOWS else "F11"


def screens():
    """What the system says of them, in the order in which the terminal counts them."""
    import ctypes
    import ctypes.wintypes as w
    all_, each = [], ctypes.WINFUNCTYPE(w.BOOL, w.HMONITOR, w.HDC, ctypes.POINTER(w.RECT), w.LPARAM)
    ctypes.windll.user32.EnumDisplayMonitors(None, None, each(lambda m, d, r, p: all_.append((r[0].left, r[0].top, r[0].right, r[0].bottom)) or True), 0)
    return sorted(all_)


def full(p):
    t = p.begin()
    all_, where = screens(), lambda: t.window()[3]  # noqa: E731
    strip = where()
    t.type("half a line")
    t.key(F11)
    p.that("F11 puts it over the whole screen that it is on", t.until(lambda: t.shows()["full"] and where() in all_), (strip, where(), all_))
    p.that("and the line is as it was", t.shows()["line"] == "half a line", t.shows()["line"])
    t.key(F11, apart.SHIFT)
    seen = {where()}
    for _ in range(len(all_)):
        was = where()
        t.key(F11, apart.SHIFT)
        t.until(lambda: where() != was or len(all_) == 1, 3)  # noqa: B023
        seen.add(where())
    p.that("Shift+F11 goes round all the screens there are", seen == set(all_), (seen, all_))
    was = where()
    t.key(F11)
    p.that("F11 once more is the strip again, on the screen that it is on by now", t.until(lambda: not t.shows()["full"] and where() != was) and where()[2] - where()[0] == strip[2] - strip[0] and where()[3] - where()[1] <= (was[3] - was[1]) * 0.41 and
           was[0] <= where()[0] and was[1] <= where()[1], (strip, where(), was))
    last = len(all_)
    with open(os.path.join(p.data, "config.txt"), "w", encoding="utf-8") as f:
        f.write("full_screen = yes\nscreen = %d\n" % last)
    p.that("the person's file has both, by the number of the screen", t.until(lambda: t.shows()["full"] and where() == all_[-1]), (where(), all_))
    with open(os.path.join(p.data, "config.txt"), "w", encoding="utf-8") as f:
        f.write("screen = 4\n")
    p.that("one that is not there is the main one", t.until(lambda: not t.shows()["full"] and where()[:2] == (0, 0)), where()) if len(all_) < 4 else None


PARTS = {"keys": (keys, {}), "full": (full, {})}

if __name__ == "__main__":
    sys.exit(own.tried(Part, PARTS))
