"""panels: the window's places as hands move them: taken back and done again, lines and places dragged, caught by others, and the
mode in which all of it is shown. For terminal/hands, steps, snap and arrangement. On a desktop that is not shown (apart.py)."""
CHECK = {"seconds": 60, "needs": ["desk"], "parts": {"undo": {}}}

import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from face import LEFT, MINUS, PLUS, RIGHT, digit, what, words  # noqa: E402
from terminal import Part, apart  # noqa: E402
from trial import own, system, until  # noqa: E402,F401

Z, Y = 29, 28


def file_of(p, full=False):
    try:
        with open(os.path.join(p.data, "terminal", "faces", "full.txt" if full else "strip.txt"), encoding="utf-8") as f:
            return "\n".join(r.rstrip() for r in f.read().splitlines() if not r.startswith("#"))
    except OSError:
        return ""


def write_face(p, rows, full=False):
    os.makedirs(os.path.join(p.data, "terminal", "faces"), exist_ok=True)
    p.write("faces/full.txt" if full else "faces/strip.txt", rows)


def undo(p):
    if not system.WINDOWS:  # the desktop of these checks (openbox) has Alt+Shift with an arrow for itself
        p.write("keys.txt", "line-right = F9\n")
    t = p.begin()
    back, again = (lambda: t.key(Z, apart.ALT, apart.SHIFT)), (lambda: t.key(Y, apart.ALT, apart.SHIFT))
    back()
    p.that("with nothing done there is nothing to take back, and that is said", t.until(lambda: t.shows()["notice"] == "nothing is left to take back"), t.shows()["notice"])
    t.type("half a line")
    t.key(PLUS, apart.ALT, apart.SHIFT)
    t.until(lambda: what(t) == ["you", "choose"])
    t.send(1, "d")
    t.until(lambda: what(t) == ["you", "letters"])
    for _ in range(3):
        t.key(RIGHT, apart.ALT, apart.SHIFT) if system.WINDOWS else t.key("F9")
    wide = lambda: t.shows()["places"][0]["wide"]  # noqa: E731
    moved = t.until(lambda: wide() > 500) and wide()
    time.sleep(0.3)
    t.send(1, "o")
    t.until(lambda: "[a] show: 20" in words(t, "letters"))
    t.send(1, "a")
    p.that("an option is a change with a name, too", t.until(lambda: t.shows()["back"] == "Letters: show is 50"), t.shows()["back"])
    t.key(apart.ESCAPE)
    time.sleep(0.5)
    t.send(1, "x")
    p.that("and so is that a place was closed", t.until(lambda: what(t) == ["you"] and t.shows()["back"] == "Letters closed"), (what(t), t.shows()["back"]))
    back()
    p.that("one key brings it back as it was, where it was", t.until(lambda: what(t) == ["you", "letters"]) and wide() == moved and "show=50" in file_of(p), (what(t), wide(), moved, file_of(p)))
    p.that("the window says what came back, and by which key it goes again", "taken back: Letters closed" in t.shows()["notice"] and "Alt+Shift+Y" in t.shows()["notice"], t.shows()["notice"])
    back()
    p.that("then the option", t.until(lambda: "show=50" not in file_of(p) and t.shows()["forth"] == "Letters: show is 50"), (file_of(p), t.shows()["forth"]))
    back()
    p.that("then the line, which a key pressed three times moved in one go", t.until(lambda: wide() == 500), wide())
    back(), t.until(lambda: what(t) == ["you", "choose"]), back()
    p.that("and all of it, until the line stands alone", t.until(lambda: what(t) == ["you"] and not t.shows()["back"]), (what(t), t.shows()["back"]))
    for _ in range(5):
        again()
    p.that("the other key does it all again", t.until(lambda: what(t) == ["you"] and not t.shows()["forth"] and t.shows()["back"] == "Letters closed"), (what(t), t.shows()["forth"]))
    back()
    t.until(lambda: what(t) == ["you", "letters"])
    p.that("through all of it the line is as it was", t.shows()["line"] == "half a line", t.shows()["line"])
    t.key(LEFT, apart.ALT)
    t.until(lambda: t.shows()["at"] == "you")
    t.key(apart.A, apart.CTRL), t.send(1, "z"), t.until(lambda: t.shows()["line"] == "z")
    t.key(Z, apart.CTRL)
    p.that("Ctrl+Z is the line's own, as ever", t.until(lambda: t.shows()["line"] == "half a line") and what(t) == ["you", "letters"], (t.shows()["line"], what(t)))
    time.sleep(1.1)
    write_face(p, "split down 30\n  status\n  you\n")
    p.that("what one writes in the file is a change as well", t.until(lambda: what(t) == ["status", "you"] and t.shows()["back"] == "what you wrote in faces/strip.txt"), (what(t), t.shows()["back"]))
    back()
    p.that("and it comes back in the file too", t.until(lambda: what(t) == ["you", "letters"]) and until(lambda: "letters" in file_of(p) and "status" not in file_of(p), 5), file_of(p))
    t.clear()
    t.enter("face quiet")
    t.until(lambda: t.shows()["full"] and what(t) == ["you", "decisions"])
    p.that("the whole screen has its own changes, and `face quiet` is one", t.shows()["back"] == "`face quiet`", t.shows()["back"])
    back()
    p.that("which goes back to how the whole screen was before", t.until(lambda: len(what(t)) == 5), what(t))


PARTS = {"undo": (undo, {})}

if __name__ == "__main__":
    sys.exit(own.tried(Part, PARTS))
