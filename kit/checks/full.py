"""full: what an application holds and cannot be kept is said, where its person looks, while there is still something to be done about it. Too much for
the box to put down, a disk or a program that lets nothing be written, and more than the box can take up again after a restart.

For session/unkept.cpp and Held::put_down. kit/checks/full is the application: it holds more with each press.
"""
CHECK = {"seconds": 60, "needs": ["box"], "parts": {"much": {}, "row": {"seconds": 80}, "held": {}, "again": {}}}

import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
from trial import REPO, Check, own, until  # noqa: E402
from aside import not_written_over  # noqa: E402
from boxed import pixel  # noqa: E402

FULL = os.path.join(REPO, "build", "pieces", "check-full.wasm")


class Part(Check):
    """A session with that application in it, boxed."""

    def __init__(self, name):
        super().__init__()
        self.s = trial.Trial("full-" + name)
        self.that("the session starts", self.s.start(), self.s.last_words())
        self.s.guest("load", "full", self.s.lib(FULL, "full.wasm"))
        self.that("and the application in it", until(lambda: "count 0" in self.says()), self.s.guest("notes"))

    def end(self):
        self.s.stop()

    def says(self):
        return " ".join(self.s.guest("read", "full").split())

    def press(self, button, then):
        self.s.guest("do", "full", "click:" + button)
        return until(lambda: then in self.says(), 6)

    def trouble(self):
        return next((line.strip() for line in self.s.guest("apps", "full").splitlines() if "TROUBLE" in line), "")

    def sign(self):
        """Whether something stands at the foot of its window."""
        file = self.s.guest("picture", "full").split(".png")[0] + ".png"
        return os.path.exists(file) and tuple(pixel(file, 5, 516)[:3]) != tuple(pixel(file, 5, 20)[:3])

    def on_the_disk(self):
        self.s.guest("keep")
        return os.path.getsize(os.path.join(self.s.home, "held", "full.held"))

    def again(self):
        self.s.stop()
        self.that("the session ends, and begins anew", self.s.start() and until(lambda: "small" in self.says()), self.s.last_words())


def much(p):
    p.press("Large 8192", "large 1")
    size = p.on_the_disk()
    p.that("eight megabytes are kept, and nothing is said", size > 8 << 20 and p.trouble() == "" and not p.sign(), (size, p.trouble()))
    p.press("Large 8192", "large 2"), p.on_the_disk()
    p.that("sixteen are written down, and would not come back: that is said in `apps`, with since when, and what one can do", "it holds more than it can take up again" in p.trouble() and "since " in p.trouble() and "Take something out of it" in p.trouble(), p.trouble())
    p.press("Large 8192", "large 3")
    was = p.on_the_disk()
    p.press("One more", "count 4")
    p.that("with still more nothing gets to the disk any more", p.on_the_disk() == was, was)
    said = p.trouble()
    p.that("and stands at the foot of the window, for as long as it is so", p.sign() and until(lambda: p.sign(), 2), said)
    p.that("in the notes once, and not four times a minute", (p.s.guest("keep"), p.s.guest("keep"), p.s.guest("notes", "full"))[2].count("holds more than it can take up again") == 1, p.s.guest("notes", "full"))
    said = p.s.guest("close", "full")
    p.that("closing it would lose that, so it is not closed at the first word", "not closed" in said and "once more" in said and p.s.runs("full"), said)
    p.press("Take it out", "large 0")
    p.on_the_disk()
    p.that("with something taken out it is kept again, and the words are gone", until(lambda: p.trouble() == "" and not p.sign(), 6) and p.on_the_disk() < 1 << 20, (p.trouble(), p.on_the_disk()))
    p.press("Large 8192", "large 1"), p.on_the_disk(), p.press("Large 8192", "large 2"), p.on_the_disk()
    p.again()
    p.that("one that ended so has after a restart what was seen to come back", until(lambda: "large 1" in p.says()), p.says())
    p.that("and says so, with where the rest lies", until(lambda: "could not take up what it held last, 16 MB, and has what it held at" in p.trouble() and p.sign()), (p.trouble(), p.says()))


def row(p):
    """After a minute the words make room: what helps may be a button just there."""
    p.press("Large 8192", "large 1"), p.on_the_disk(), p.press("Large 8192", "large 2"), p.on_the_disk()

    def high():
        """How many points of the window the words take."""
        file = p.s.guest("picture", "full").split(".png")[0] + ".png"
        ground = tuple(pixel(file, 455, 20)[:3])
        return sum(1 for y in range(300, 520, 5) if tuple(pixel(file, 455, y)[:3]) != ground) * 5
    first = high()
    p.that("all of it stands there at first", first >= 50, first)
    p.that("and one row of it after a minute, for as long as it is so", until(lambda: 0 < high() <= 35, 75) and "Take something out of it" in p.trouble(), (high(), p.trouble()))


def held(p):
    p.press("One more", "count 1"), p.on_the_disk()
    let_go = not_written_over(os.path.join(p.s.home, "held", "full.held"))
    p.press("One more", "count 2"), p.on_the_disk()
    p.that("a program that holds its file for a moment is none of its person's business", p.trouble() == "" and not p.sign(), p.trouble())
    time.sleep(11)
    p.press("One more", "count 3"), p.on_the_disk()
    p.that("one that goes on holding it is", until(lambda: "its file cannot be written" in p.trouble() and "will be there when it is opened again" in p.trouble() and p.sign(), 8), p.trouble())
    let_go()
    p.on_the_disk()
    p.that("let go, all of it is kept, and the words are gone", until(lambda: p.trouble() == "" and not p.sign(), 6), p.trouble())
    p.again()
    p.that("and is there after a restart, with nothing said", "count 3" in p.says() and p.trouble() == "", (p.says(), p.trouble()))


def again(p):
    for n in range(3):
        p.press("Add 10000", "small %d0000" % (n + 1)), p.on_the_disk()
    p.that("thirty thousand things are kept, and nothing is said", p.trouble() == "" and not p.sign(), p.trouble())
    p.press("Add 10000", "small 40000")
    size = p.on_the_disk()
    p.that("forty thousand are written down whole, and more than the box can take up, which is said at once", size > 3 << 20 and "it holds more than it can take up again" in p.trouble() and p.sign(), (size, p.trouble()))
    p.again()
    p.that("after a restart it has the thirty thousand, and does not begin empty", until(lambda: "small 30000" in p.says()), p.says())
    until(lambda: "could not take up" in p.trouble(), 6)
    said = p.trouble()
    aside = [f for f in os.listdir(os.path.join(p.s.home, "held")) if ".refused-" in f]
    p.that("that is said, with where the forty thousand lie", "could not take up what it held last" in said and len(aside) == 1 and aside[0] in said and "not lost" in said, (said, aside))
    p.that("at the foot of its window too", p.sign())
    p.that("and there they lie, whole", os.path.getsize(os.path.join(p.s.home, "held", aside[0])) == size, size)


PARTS = {"much": (much, {}), "row": (row, {}), "held": (held, {}), "again": (again, {})}


if __name__ == "__main__":
    sys.exit(own.tried(Part, PARTS))
