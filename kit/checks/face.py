"""face: the terminal's own window as a person arranges it: its keys, the whole screen, the places it is split into, and what
stands in them. For terminal/actions, arrangement, places and widgets. On a desktop that is not shown (apart.py)."""
CHECK = {"seconds": 60, "needs": ["desk"], "parts": {"keys": {}}}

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


PARTS = {"keys": (keys, {})}

if __name__ == "__main__":
    sys.exit(own.tried(Part, PARTS))
