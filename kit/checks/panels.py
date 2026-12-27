"""panels: the window's places as hands move them: taken back and done again, lines and places dragged, caught by others, and the
mode in which all of it is shown. For terminal/hands, recolour, steps, snap and arrangement. On a desktop that is not shown (apart.py)."""
CHECK = {"seconds": 60, "needs": ["desk"], "parts": {"undo": {}, "one_moment": {}, "at_once": {"needs": ["desk", "windows"]}, "lines": {}, "small": {}, "snap": {}, "titles": {}, "arrange": {}, "joint": {}, "colours": {}, "alone": {}, "meanwhile": {"needs": ["desk", "windows"]}}}

import json
import os
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from face import LEFT, MINUS, PLUS, RIGHT, apart_by, digit, what, words  # noqa: E402
from terminal import Part, apart  # noqa: E402
from trial import own, system, until  # noqa: E402,F401

Z, Y, SPACE = 29, 28, 44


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
    p.that("for a moment the window says what was done, and by which key it is taken back", t.shows()["notice"] == "Letters closed   \u00b7   Alt+Shift+Z: back", t.shows()["notice"])
    p.that("and only for a moment", t.until(lambda: not t.shows()["notice"], 10), t.shows()["notice"])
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


# ---- the mouse, as a hand has it ----

def mouse(t, x, y, down=-1):
    t.send(3, "%d %d %d" % (round(x), round(y), down))
    time.sleep(0.02)


def holding(t, code, on):
    t.send(2, "%s %d 0 %d" % (code, on, 0x100 if on and code == apart.ALT else 0x40 if on else 0))
    time.sleep(0.05)


def drag(t, a, b, steps=8, let_go=True, free=False):
    """Down at the one, in some steps to the other, and up there. `free`: with Alt, so that it comes to rest nowhere else."""
    mouse(t, *a)
    mouse(t, *a, 1)
    if free:
        holding(t, apart.ALT, True)
    for i in range(1, steps + 1):
        mouse(t, a[0] + (b[0] - a[0]) * i / steps, a[1] + (b[1] - a[1]) * i / steps)
    if let_go:
        mouse(t, *b, 0)
    if free:
        holding(t, apart.ALT, False)


def line(t, between):
    return next((x for x in t.shows()["lines"] if x["between"] == between), None)


def middle(x):
    return (int(x["x"] + x["wide"] / 2), int(x["y"] + x["tall"] / 2))


def box(t, kind):
    return next((x["box"] for x in t.shows()["places"] if x["what"] == kind), None)


def fills(t):
    """No room is lost, nothing lies over another, and there is one line to type at."""
    s = t.shows()
    all_ = [x["box"] for x in s["places"] if x["box"][1] < s["tall"]]  # others are out of sight, where there is no room for them
    over = any(a is not b and min(a[0] + a[2], b[0] + b[2]) - max(a[0], b[0]) > 0.5 and min(a[1] + a[3], b[1] + b[3]) - max(a[1], b[1]) > 0.5 for a in all_ for b in all_)
    return not over and [x["what"] for x in s["places"]].count("you") == 1


FIVE = "split across 27\n  split down 58\n    decisions\n    letters\n  split across 63\n    you\n    split down 62\n      agents\n      status\n"
ONE, TWO = "Decisions, Letters and You", "Decisions and Letters"


def lines(p):
    write_face(p, FIVE, full=True)
    write_face(p, "split across 60\n  you\n  letters\n")
    t = p.begin()
    t.type("half a line")
    p.that("the strip has a line to take hold of", t.until(lambda: line(t, "You and Letters")), t.shows()["lines"])
    a = middle(line(t, "You and Letters"))
    mouse(t, *a)
    p.that("over it the pointer says that it goes left and right", t.until(lambda: t.shows()["pointer"] == "across"), t.shows()["pointer"])
    drag(t, a, (a[0] - 137, a[1] + 20), free=True)
    p.that("dragged in the strip it goes as far as the hand did, to the pixel", t.until(lambda: middle(line(t, "You and Letters"))[0] == a[0] - 137) and fills(t), (a, line(t, "You and Letters")))
    p.that("the change has a name", t.until(lambda: t.shows()["back"] == "the line between You and Letters moved"), t.shows()["back"])
    share = line(t, "You and Letters")["share"]
    p.that("its share is in the file, finer than a hundredth", until(lambda: "split across %g" % share in file_of(p), 5) and share != round(share), (share, file_of(p)))
    t.key(68 if system.WINDOWS else "F11")
    t.until(lambda: t.shows()["full"])
    for size in ((1920, 1080), (2560, 1440)) if system.WINDOWS else ((0, 0),):
        for look in ("rows", "buttons"):
            if t.shows()["buttons"] != (look == "buttons"):
                t.key(59 if system.WINDOWS else "F2")
            t.resize(*size) if size[0] else None
            t.until(lambda: t.shows()["buttons"] == (look == "buttons") and (not size[0] or t.shows()["wide"] == size[0]))  # noqa: B023
            time.sleep(0.3)
            name = "%d by %d, in %s: " % (*size, look)
            for which, by in ((ONE, (83, 9)), (TWO, (-15, 61)), (ONE, (-41, 0)), (TWO, (3, -38))):
                a = middle(line(t, which))
                down = line(t, which)["down"]
                drag(t, a, (a[0] + by[0], a[1] + by[1]), free=True)
                want = a[down] + by[down]
                p.that(name + "'%s' goes with the hand" % which, t.until(lambda: middle(line(t, which))[down] == want) and fills(t), (a, by, line(t, which)))  # noqa: B023
                p.that("  and is so in the file", until(lambda: "split %s %g" % ("down" if down else "across", line(t, which)["share"]) in file_of(p, full=True), 5), file_of(p, full=True))  # noqa: B023
            for _ in range(4):
                t.key(Z, apart.ALT, apart.SHIFT)
            p.that(name + "four times back, and all is as it was", t.until(lambda: file_of(p, full=True).split("\n", 1)[1] == FIVE.strip()), file_of(p, full=True))
    # a click is no drag, a double one makes them even
    a = middle(line(t, ONE))
    was = file_of(p, full=True)
    drag(t, a, (a[0] + 1, a[1]), steps=1)
    time.sleep(0.6)
    p.that("a hand that trembles moves nothing", file_of(p, full=True) == was and not t.shows()["back"], (file_of(p, full=True), t.shows()["back"]))
    for _ in range(2):
        mouse(t, *a, 1), mouse(t, *a, 0)
    p.that("a double click gives each column as much", t.until(lambda: "split across 33.33" in file_of(p, full=True)) and t.shows()["back"].startswith("even room for "), (file_of(p, full=True), t.shows()["back"]))
    # put down in the middle of it
    t.until(lambda: abs(line(t, TWO)["wide"] * 3 - t.shows()["wide"]) < 80)  # it is laid out so by now
    a = middle(line(t, TWO))
    was = file_of(p, full=True)
    drag(t, a, (a[0], a[1] + 90), let_go=False, free=True)
    p.that("while it is held the window shows it so, and the file knows nothing of it", t.until(lambda: t.shows()["held"] and middle(line(t, TWO))[1] == a[1] + 90) and file_of(p, full=True) == was, (line(t, TWO), t.shows()["held"]))
    t.key(apart.ESCAPE)
    p.that("Escape leaves it as it was", t.until(lambda: not t.shows()["held"] and middle(line(t, TWO)) == a), line(t, TWO))
    mouse(t, a[0], a[1] + 120)
    mouse(t, a[0], a[1] + 120, 0)
    time.sleep(0.3)
    p.that("and the rest of that press is nobody's", middle(line(t, TWO)) == a and file_of(p, full=True) == was, line(t, TWO))
    # the keys
    if not system.WINDOWS:
        p.write("keys.txt", "line-right = F9\n")
        t.until(lambda: t.shows()["marks"]["line-right"] == "F9")
    t.key(digit(1), apart.ALT)
    t.until(lambda: t.shows()["at"] == "decisions")
    a = middle(line(t, ONE))
    for _ in range(3):
        t.key(RIGHT, apart.ALT, apart.SHIFT) if system.WINDOWS else t.key("F9")
    step = (middle(line(t, ONE))[0] - a[0]) / 3
    p.that("a key moves it by the same few pixels each time", t.until(lambda: (middle(line(t, ONE))[0] - a[0]) in (24, 27, 30)), (a, line(t, ONE), step))
    a = middle(line(t, ONE))
    drag(t, a, (a[0] - 50, a[1]), free=True)
    t.until(lambda: middle(line(t, ONE))[0] == a[0] - 50)
    p.that("the keys stay where they were, whatever the mouse took hold of", t.shows()["at"] == "decisions", t.shows()["at"])
    t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "you")
    a = middle(line(t, ONE))
    drag(t, a, (a[0] + 20, a[1]))
    t.send(1, " more")
    p.that("and one types on", t.until(lambda: t.shows()["line"] == "half a line more"), t.shows()["line"])
    # nothing pushes the line where one types out of the window
    a = middle(line(t, "You and Agents, Status"))
    drag(t, a, (5, a[1]), steps=20)
    a = middle(line(t, ONE))
    drag(t, a, (t.shows()["wide"] - 5, a[1]), steps=20)
    time.sleep(0.3)
    you = box(t, "you")
    p.that("pushed from both sides, there is room to type all the same", you[2] >= 200 and you[0] >= 0 and you[0] + you[2] <= t.shows()["wide"] and fills(t), t.shows()["places"])


def one_moment(p):
    """What the window says of itself is of one moment: which places there are, and where they stand. A check that goes by it on a busy
    PC would press where something stood before, and nothing would come of it."""
    write_face(p, "split across 50\n  you\n  split down 50\n    letters\n    status\n")
    t = p.begin()
    t.until(lambda: what(t) == ["you", "letters", "status"])
    said, over = [b""], threading.Event()

    def look():  # a step is a few milliseconds: each writing is taken as it is, and read afterwards
        while not over.is_set():
            try:
                with open(t.told, "rb") as f:
                    now = f.read()
            except OSError:
                continue
            if now != said[-1]:
                said.append(now)
    eyes = threading.Thread(target=look)
    eyes.start()
    try:
        for _ in range(12):
            first = what(t)[1]
            drag(t, title(t, "letters"), inside(t, "status"))
            t.until(lambda: what(t)[1] != first)  # noqa: B023
            time.sleep(0.6)  # sooner it would be a double click
    finally:
        over.set(), eyes.join()
    seen = [[(x["what"], tuple(x["box"])) for x in json.loads(one)["places"]] for one in said if one]
    if system.WINDOWS:  # by F11 the window is told first, and its places are others once it has the new size
        said, over = [b""], threading.Event()
        write_face(p, USUAL, full=True)
        eyes = threading.Thread(target=look)
        eyes.start()
        try:
            for i in range(10):
                t.key(F11)
                t.until(lambda: t.shows()["full"] == (i % 2 == 0))  # noqa: B023
                time.sleep(0.2)
        finally:
            over.set(), eyes.join()
        sizes = {(s["full"], s["tall"] > 600, round(max(x["box"][1] + x["box"][3] for x in s["places"]) / s["tall"], 1)) for s in map(json.loads, filter(None, said))}
        p.that("over the whole screen and back no place is ever seen in the size of the other", {x[:2] for x in sizes} == {(True, True), (False, False)}, sizes)
    odd = [s for s in seen if [w for w, b in s[1:]] != [w for w, b in sorted(s[1:], key=lambda x: x[1][1])]]
    p.that("at each moment the places are said in the order in which they stand", len(seen) >= 12 and not odd, (len(seen), odd[:2]))


def at_once(p):
    """Down, away and up as fast as a program can say it: that comes to one step of the terminal, as in a slow one with a hand."""
    write_face(p, FIVE, full=True)
    t = p.begin()
    t.key(68)
    t.until(lambda: t.shows()["full"] and line(t, ONE))
    moved = 0
    for i in range(12):
        x, y = middle(line(t, ONE))
        to = x + (70 if i % 2 == 0 else -70)
        time.sleep(0.1)  # as quick as this they are two drags all the same, and no double click
        for says in ((x, y, 1), (to, y, -1), (to, y, 0)):
            t.send(3, "%d %d %d" % says)
        moved += bool(t.until(lambda: abs(middle(line(t, ONE))[0] - to) < 12, 2))  # noqa: B023
    p.that("a line that is dragged in one go goes along each time", moved == 12, "%d of 12" % moved)
    # As a hand has it, with steps in between, and taken hold of again at once: then each of them ends as a click does.
    moved, even = 0, 0
    for i in range(16):
        x, y = middle(line(t, ONE))
        to = x + (70 if i % 2 == 0 else -70)
        time.sleep(0.1)
        for says in ((x, y, 1), (to, y, -1), (to, y, 0)):
            t.send(3, "%d %d %d" % says)
            time.sleep(0.06)
        moved += bool(t.until(lambda: abs(middle(line(t, ONE))[0] - to) < 12, 2))  # noqa: B023
        even += "even room" in t.shows()["back"]
    p.that("two drags right after one another are two, and no double click", (moved, even) == (16, 0), (moved, even))
    time.sleep(0.7)
    x, y = middle(line(t, ONE))
    t.click(x, y), t.click(x, y)
    p.that("and a double click is one", t.until(lambda: "even room" in t.shows()["back"], 3), t.shows()["back"])
    p.that("and nothing is held then", t.until(lambda: not t.shows()["held"], 2), t.shows()["held"])
    # Two clicks that come before a slow picture, after which several steps are taken in one go: each of them is one.
    if system.WINDOWS:
        of = lambda what: next(x for x in t.shows()["places"] if x["what"] == what)  # noqa: E731
        sign = lambda what: next(s[1:3] for s in of(what)["signs"] if s[0] == "Settings")  # noqa: E731
        opened, both = lambda what: "] Back" in of(what)["words"], 0  # noqa: E731
        for _ in range(12):
            slow = (4, "0" + " " * 48_000_000)  # it only says that the keys are for the first window, as they are, and is long to read
            t.at_once(*[(3, "%d %d %d" % (*sign(what), down)) for what in ("decisions", "letters") for down in (-1, 1, 0)], slow)
            both += bool(t.until(lambda: opened("decisions") and opened("letters"), 1.5))
            for what in ("decisions", "letters"):
                if opened(what):
                    t.click(*sign(what)), t.until(lambda: not opened(what), 2)  # noqa: B023
        p.that("of two clicks before a slow picture each one counts", both == 12, "%d of 12" % both)


def small(p):
    """A window that is too small for all of it."""
    write_face(p, "split across 27\n  decisions\n  split across 66\n    split down 42\n      letters\n      you\n    split down 60\n      agents\n      status\n")
    t = p.begin()
    t.type("half a line")
    p.that("in the strip all five stand", t.until(lambda: len(what(t)) == 5) and fills(t), what(t))
    was = file_of(p)
    for tall in (190, 160, 130):
        t.resize(1200, tall)
        t.until(lambda: t.shows()["tall"] == tall)  # noqa: B023
        time.sleep(0.4)
        folded = [x["what"] for x in t.shows()["places"] if x["folded"]]
        you = box(t, "you")
        p.that("%d pixels tall: some are folded to their titles, and one types" % tall, folded and "you" not in folded and you[3] >= min(tall - 45, 110) and fills(t), (folded, t.shows()["places"]))
    p.that("nothing of that is in the file", file_of(p) == was, file_of(p))
    gone = [x for x in t.shows()["places"] if x["box"][1] > t.shows()["tall"]]
    p.that("one that has no room even for its title is out of sight", gone, t.shows()["places"])
    n = what(t).index(gone[0]["what"]) + 1
    t.key(digit(n), apart.ALT)
    p.that("and its number brings it over the whole window", t.until(lambda: t.shows()["alone"] == gone[0]["what"] and t.shows()["at"] == gone[0]["what"]), (t.shows()["alone"], t.shows()["at"]))
    t.key(apart.ESCAPE)
    p.that("Escape goes back to the line, with the others around it", t.until(lambda: not t.shows()["alone"] and t.shows()["at"] == "you"), (t.shows()["alone"], t.shows()["at"]))
    t.resize(1920 if system.WINDOWS else 1240, 700)  # that screen there is 1280 wide
    p.that("and with room again they are open", t.until(lambda: t.shows()["tall"] == 700 and not any(x["folded"] for x in t.shows()["places"])), t.shows()["places"])
    a = middle(line(t, "Agents and Status"))
    drag(t, a, (a[0], a[1] + 260), steps=12)  # and let go in the window: X11 says nothing of a mouse that was let go outside until it is pressed again
    p.that("a line that is pushed to the end folds the place there", t.until(lambda: [x["what"] for x in t.shows()["places"] if x["folded"]] == ["status"]), t.shows()["places"])
    a = middle(line(t, "Agents and Status"))
    drag(t, a, (a[0], a[1] - 200), steps=12)
    p.that("and it opens again when that is pulled back", t.until(lambda: not any(x["folded"] for x in t.shows()["places"])), t.shows()["places"])
    p.that("through all of it the line is as it was", t.shows()["line"] == "half a line", t.shows()["line"])


GRID = "split down 50\n  split across 40\n    decisions\n    you\n  split across 60\n    letters\n    status\n"
UPPER, LOWER = "Decisions and You", "Letters and Status"


def snap(p):
    """Where a line comes to rest under the hand, and where it does not."""
    write_face(p, GRID, full=True)
    write_face(p, "split across 60\n  you\n  letters\n")
    t = p.begin()
    at = lambda which: middle(line(t, which))  # noqa: E731
    says = lambda: t.shows()["rest_at"]  # noqa: E731

    def half(which):
        """The middle of a line that halves the window; all of it is the lines' room."""
        x, first = line(t, which), t.shows()["lines"][0]
        return int(first["x"] + int((first["wide"] - x["wide"]) / 2 + 0.5) + x["wide"] / 2)
    t.until(lambda: line(t, "You and Letters"))
    x = line(t, "You and Letters")
    left = box(t, "you")[0]
    wide = box(t, "letters")[0] + box(t, "letters")[2] - left
    middle_of_all = int(left + int((wide - x["wide"]) / 2 + 0.5) + x["wide"] / 2)
    a = middle(x)
    drag(t, a, (middle_of_all + 7, a[1]))
    p.that("in the strip a line comes to rest in the middle", t.until(lambda: at("You and Letters")[0] == middle_of_all) and until(lambda: "split across 50\n" in file_of(p), 5), (middle_of_all, line(t, "You and Letters"), file_of(p)))
    t.key(68 if system.WINDOWS else "F11")
    t.until(lambda: t.shows()["full"] and line(t, UPPER))
    for size in ((1920, 1080), (2560, 1440)) if system.WINDOWS else ((0, 0),):
        t.resize(*size) if size[0] else None
        t.until(lambda: not size[0] or t.shows()["wide"] == size[0])  # noqa: B023
        time.sleep(0.3)
        name = "%d by %d: " % size
        other, a = at(LOWER)[0], at(UPPER)
        drag(t, a, (other - 9, a[1]), let_go=False)
        p.that(name + "nine pixels from the other line it goes with the hand", t.until(lambda: at(UPPER)[0] == other - 9) and not says(), (other, at(UPPER), says()))  # noqa: B023
        mouse(t, other - 8, a[1])
        p.that("  eight from it, it is in line with it", t.until(lambda: at(UPPER)[0] == other) and says() == "one with " + LOWER, (other, at(UPPER), says()))  # noqa: B023
        mouse(t, other + 8, a[1])
        time.sleep(0.2)
        p.that("  and so it is from the other side", at(UPPER)[0] == other, (other, at(UPPER)))
        mouse(t, other + 9, a[1])
        p.that("  the next pixel is the hand's again: nothing sticks", t.until(lambda: at(UPPER)[0] == other + 9 and not says()), (other, at(UPPER), says()))  # noqa: B023
        mouse(t, other + 3, a[1])
        t.until(lambda: at(UPPER)[0] == other)  # noqa: B023
        for key, called in ((apart.ALT, "Alt"), (apart.CTRL, "Ctrl")):
            holding(t, key, True)
            p.that("  %s lets go of it, while the mouse stands still" % called, t.until(lambda: at(UPPER)[0] == other + 3 and not says()), (other, at(UPPER), says()))  # noqa: B023
            holding(t, key, False)
            p.that("  and without it it is caught again", t.until(lambda: at(UPPER)[0] == other), (other, at(UPPER)))  # noqa: B023
        mid = half(UPPER)
        mouse(t, mid - 5, a[1])
        p.that("  it halves the window", t.until(lambda: at(UPPER)[0] == mid and says() == "half"), (mid, at(UPPER), says()))  # noqa: B023
        mouse(t, mid - 5, a[1], 0)
        p.that("  let go there, that is what the file says", until(lambda: "split across 50\n    decisions" in file_of(p, full=True), 5) and t.until(lambda: t.shows()["back"] == "the line between %s moved" % UPPER), (file_of(p, full=True), t.shows()["back"]))
        a = at(UPPER)
        first = t.shows()["lines"][0]
        third = int(first["x"] + int((first["wide"] - line(t, UPPER)["wide"]) / 3 + 0.5) + line(t, UPPER)["wide"] / 2)
        drag(t, a, (third + 6, a[1]), steps=15)
        p.that("  and a third", t.until(lambda: at(UPPER)[0] == third) and until(lambda: "split across 33.33" in file_of(p, full=True), 5), (third, at(UPPER), file_of(p, full=True)))  # noqa: B023
        t.key(digit(1), apart.ALT)
        t.until(lambda: t.shows()["at"] == "decisions")
        if system.WINDOWS:
            t.key(RIGHT, apart.ALT, apart.SHIFT)
            p.that("  a key goes off it by its own step and is not caught", t.until(lambda: at(UPPER)[0] in (third + 8, third + 9, third + 10)), (third, at(UPPER)))  # noqa: B023
        t.key(apart.ESCAPE)
        t.until(lambda: t.shows()["at"] == "you")
        for _ in range(3 if system.WINDOWS else 2):
            t.key(Z, apart.ALT, apart.SHIFT)
        t.until(lambda: "split across 40" in file_of(p, full=True))


USUAL = "split across 27\n  decisions\n  split across 66\n    split down 42\n      letters\n      you\n    split down 60\n      agents\n      status\n"
F2, F4, F11, TAB, ENTER = (59, 61, 68, 43, 40) if system.WINDOWS else ("F2", "F4", "F11", apart.TAB, apart.ENTER)


def settled(t, kind):
    """Where that place stands once it stands still. After F11 all places are there at once, and for a step or more, on a busy PC for
    longer, they still stand as in the window's size before."""
    was = None
    for _ in range(100):
        now = box(t, kind)
        if now and now == was and (not system.WINDOWS or t.shows()["tall"] == t.window()[3][3] - t.window()[3][1]):
            break
        was = now
        time.sleep(0.05)
    return now


def inside(t, kind, across=0.5, down=0.5):
    """A spot in that place, by its shares."""
    b = settled(t, kind)
    return (int(b[0] + b[2] * across), int(b[1] + b[3] * down))


def title(t, kind):
    b = settled(t, kind)
    return (int(b[0] + 80), int(b[1] + 14))


def rows(p, full=True):
    """How it is split, as the file has it."""
    return "\n".join(r for r in file_of(p, full).splitlines() if not r.startswith("buttons"))


def in_file(p, says, full=True):
    return until(lambda: says in rows(p, full), 5)


def titles(p):
    """Places taken by their titles, as windows are, with nothing opened before."""
    write_face(p, USUAL, full=True)
    t = p.begin()
    t.type("half a line")
    t.key(F11)
    t.until(lambda: t.shows()["full"] and len(what(t)) == 5)
    for size in ((1920, 1080), (2560, 1440)) if system.WINDOWS else ((0, 0),):
        for look in ("rows", "buttons"):
            if t.shows()["buttons"] != (look == "buttons"):
                t.key(F2)
            t.resize(*size) if size[0] else None
            t.until(lambda: t.shows()["buttons"] == (look == "buttons") and (not size[0] or t.shows()["wide"] == size[0]))  # noqa: B023
            time.sleep(0.3)
            name = "%d by %d, in %s: " % (*size, look)
            drag(t, title(t, "letters"), inside(t, "status", 0.5, 0.9), let_go=False)
            goes = t.until(lambda: t.shows()["rest_at"] == "Letters below Status") and t.shows()["goes"]
            s = box(t, "status")
            p.that(name + "before one lets go it is said and shown what comes of it", goes and len(goes) == 1 and goes[0][0] == s[0] and goes[0][1] >= s[1] + s[3] * 0.4 and rows(p) == USUAL.strip(), (t.shows()["rest_at"], goes, s))
            mouse(t, *inside(t, "status", 0.5, 0.9), 0)
            p.that("  near the lower edge it comes below it, and is so in the file", in_file(p, "split down 50\n        status\n        letters") and t.until(lambda: fills(t)) and what(t) == ["decisions", "you", "agents", "status", "letters"], (rows(p), what(t)))
            drag(t, title(t, "letters"), inside(t, "decisions"))
            p.that("  in the middle of one the two change places", in_file(p, "split across 27\n  letters\n") and t.until(lambda: what(t) == ["letters", "you", "agents", "status", "decisions"]) and t.shows()["back"] == "Letters and Decisions change places", (rows(p), what(t), t.shows()["back"]))  # noqa: E501
            b = box(t, "agents")
            drag(t, title(t, "agents"), (b[0] + b[2] // 2 - 300, t.shows()["tall"] - 14))
            p.that("  at the window's lower edge it stands below all of them", t.until(lambda: rows(p).startswith("split down") and rows(p).endswith("\n  agents")) and fills(t), rows(p))
            drag(t, title(t, "status"), inside(t, "you", 0.5, 0.5))
            p.that("  over the line it comes beside it, and never in its place", t.until(lambda: " of You" in t.shows()["back"] or " You" in t.shows()["back"]) and "change places" not in t.shows()["back"] and what(t).count("you") == 1 and fills(t), (t.shows()["back"], what(t)))
            for _ in range(4):
                t.key(Z, apart.ALT, apart.SHIFT)
            p.that("  and all of it comes back", t.until(lambda: rows(p) == USUAL.strip()) and t.until(lambda: what(t) == ["decisions", "letters", "you", "agents", "status"]), rows(p))
    drag(t, title(t, "letters"), inside(t, "you", 0.5, 0.1), let_go=False)
    p.that("where it stands already nothing is shown to come of it", t.until(lambda: t.shows()["rest_at"] == "Letters") and not t.shows()["goes"], (t.shows()["rest_at"], t.shows()["goes"]))
    mouse(t, *inside(t, "status"))
    t.until(lambda: t.shows()["goes"])
    t.key(apart.ESCAPE)
    mouse(t, *inside(t, "status"), 0)
    time.sleep(0.3)
    p.that("Escape while it is held: nothing comes of it", rows(p) == USUAL.strip() and not t.shows()["goes"] and not t.shows()["back"], (rows(p), t.shows()["back"]))
    t.key(LEFT, apart.ALT) if t.shows()["at"] != "you" else None
    drag(t, title(t, "letters"), title(t, "letters"), steps=1)
    p.that("a click on a title goes there", t.until(lambda: t.shows()["at"] == "letters"), t.shows()["at"])
    time.sleep(0.6)
    spot = title(t, "status")  # asked for once: that takes a while itself, and on a busy PC too long for a double click
    for _ in range(2):
        mouse(t, *spot, 1), mouse(t, *spot, 0)
    p.that("a double click has it over the whole window", t.until(lambda: t.shows()["alone"] == "status"), t.shows()["alone"])
    time.sleep(0.6)
    for _ in range(2):
        mouse(t, 80, 44, 1), mouse(t, 80, 44, 0)
    p.that("and another one back", t.until(lambda: not t.shows()["alone"]), t.shows()["alone"])
    p.that("through all of it the line is as it was", t.shows()["line"] == "half a line", t.shows()["line"])


def bar(t, says):
    """Where in the bar below the places this stands."""
    return next(((int(x), int(y)) for w, x, y in t.shows()["edit_bar"] if says in w), None)


def press(t, says):
    at = t.until(lambda: bar(t, says)) and bar(t, says)
    if at:
        t.click(*at)
    return bool(at)


def arrange(p):
    """The mode in which all of it is taken hold of."""
    write_face(p, USUAL, full=True)
    t = p.begin()
    t.type("half a line")
    t.key(F4)
    p.that("F4 says in one word which mode it is, also in the strip", t.until(lambda: t.shows()["editing"] and t.shows()["voice"] == "MAKING EDITS") and t.shows()["chosen"] == "you", (t.shows()["voice"], t.shows()["chosen"]))
    t.send(1, "xwq")
    t.send(1, "z")
    p.that("the letters are the mode's then, and none of them takes the line away", own.stays(lambda: t.shows()["line"] == "half a line" and what(t) == ["you"], 0.4), (t.shows()["line"], what(t)))
    drag(t, bar(t, "Letters"), inside(t, "you", 0.9, 0.5))
    p.that("something new is dragged in out of the bar", t.until(lambda: what(t) == ["you", "letters"]) and in_file(p, "split across 50\n  you\n  letters", full=False) and t.shows()["back"] == "Letters right of You", (what(t), rows(p, False), t.shows()["back"]))
    t.key(apart.ESCAPE)
    p.that("Escape leaves the mode, and one types on", t.until(lambda: not t.shows()["editing"] and t.shows()["voice"] == "YOU") and (t.send(1, "!"), t.until(lambda: t.shows()["line"] == "half a line!"))[1], (t.shows()["voice"], t.shows()["line"]))
    t.key(F11)
    t.until(lambda: t.shows()["full"] and len(what(t)) == 5)
    for size in ((1920, 1080), (2560, 1440)) if system.WINDOWS else ((0, 0),):
        for look in ("rows", "buttons"):
            if t.shows()["buttons"] != (look == "buttons"):
                t.key(F2)
            t.resize(*size) if size[0] else None
            t.until(lambda: t.shows()["buttons"] == (look == "buttons") and (not size[0] or t.shows()["wide"] == size[0]))  # noqa: B023
            time.sleep(0.3)
            name = "%d by %d, in %s: " % (*size, look)
            before = box(t, "decisions")
            t.key(F4)
            p.that(name + "the window draws in a little", t.until(lambda: t.shows()["editing"] and box(t, "decisions")[0] >= before[0] + 10 and bar(t, "Done")), (before, box(t, "decisions"), t.shows()["edit_bar"]))  # noqa: B023
            time.sleep(0.2)
            mouse(t, *inside(t, "letters"), 1), mouse(t, *inside(t, "letters"), 0)
            p.that("  a click chooses one, and says what can be done with it", t.until(lambda: t.shows()["chosen"] == "letters" and bar(t, "Take it out") and bar(t, "Options")), (t.shows()["chosen"], t.shows()["edit_bar"]))
            drag(t, inside(t, "letters", 0.2, 0.7), inside(t, "agents", 0.05, 0.5))  # where the list of its colours does not lie
            p.that("  it is taken anywhere, and put beside another", in_file(p, "split across 50\n        letters\n        agents") and fills(t) and t.shows()["chosen"] == "letters", (rows(p), t.shows()["chosen"]))
            a = inside(t, "you", 0.2, 0.3)
            drag(t, a, inside(t, "decisions"), let_go=False)
            p.that("  the one where one types says that it stays", t.until(lambda: "You stay here" in t.shows()["rest_at"]) and not t.shows()["goes"], (t.shows()["rest_at"], t.shows()["goes"]))
            was = rows(p)
            mouse(t, *inside(t, "decisions"), 0)
            time.sleep(0.2)
            p.that("  and does", rows(p) == was and t.shows()["chosen"] in ("letters", "you"), rows(p))
            mouse(t, *inside(t, "status"), 1), mouse(t, *inside(t, "status"), 0)
            t.until(lambda: t.shows()["chosen"] == "status")
            press(t, "Options")
            p.that("  its options come in the place of the others, and count at once", t.until(lambda: bar(t, "open: yes")) and press(t, "open: yes") and in_file(p, "status  open=no") and t.until(lambda: bar(t, "open: no")), (t.shows()["edit_bar"], rows(p)))
            t.key(apart.ESCAPE)
            t.until(lambda: bar(t, "Take it out"))
            press(t, "Take it out")
            p.that("  one is taken out, and what was beside it has the room", t.until(lambda: "status" not in what(t)) and fills(t) and in_file(p, "agents") and "status" not in rows(p), (what(t), rows(p)))
            press(t, "All as it was")
            p.that("  and one step has all as it was when one came in", t.until(lambda: rows(p) == USUAL.strip()) and t.until(lambda: what(t) == ["decisions", "letters", "you", "agents", "status"]), (rows(p), what(t)))
            t.key(Z, apart.CTRL)
            p.that("  which is a step as any other, and Ctrl+Z takes it back here", t.until(lambda: "status" not in rows(p)), rows(p))
            press(t, "All as it was")
            t.until(lambda: rows(p) == USUAL.strip())
            press(t, "Done")
            p.that("  a click on Done leaves it, and the window is as large as it was", t.until(lambda: not t.shows()["editing"] and box(t, "decisions") == before), (t.shows()["editing"], box(t, "decisions"), before))  # noqa: B023
            for _ in range(9):
                t.key(Z, apart.ALT, apart.SHIFT)
            t.until(lambda: rows(p) == USUAL.strip() and not t.shows()["back"])
    # all of it by keys
    t.key(F4)
    t.until(lambda: t.shows()["editing"] and t.shows()["chosen"] == "you")
    for key, there in ((apart.UP, "letters"), (LEFT, "decisions"), (RIGHT, "you"), (apart.UP, "letters"), (RIGHT, "agents"), (apart.DOWN, "status")):
        t.key(key)
        p.that("an arrow chooses the next: %s" % there, t.until(lambda: t.shows()["chosen"] == there), t.shows()["chosen"])  # noqa: B023
    t.send(1, "2")
    p.that("and a number the one it stands at", t.until(lambda: t.shows()["chosen"] == "letters"), t.shows()["chosen"])
    t.key(LEFT, apart.SHIFT)
    p.that("Shift and an arrow move it: with another it changes places", t.until(lambda: what(t) == ["letters", "decisions", "you", "agents", "status"]), what(t))
    t.key(LEFT, apart.SHIFT)
    time.sleep(0.2)
    p.that("at the edge it stays", what(t) == ["letters", "decisions", "you", "agents", "status"], what(t))
    t.send(1, "2")
    t.until(lambda: t.shows()["chosen"] == "decisions")
    t.key(apart.DOWN, apart.SHIFT)
    p.that("past the line it goes to its other side", t.until(lambda: what(t) == ["letters", "you", "decisions", "agents", "status"]) and fills(t), what(t))
    t.send(1, "b")
    t.until(lambda: bar(t, "What is to stand below Decisions?"))
    t.send(1, "f")
    p.that("a letter asks for another below it, and one more says what", t.until(lambda: what(t) == ["letters", "you", "decisions", "status", "agents", "status"]) and t.shows()["chosen"] == "status", what(t))
    t.send(1, "x")
    p.that("and one takes it out", t.until(lambda: what(t).count("status") == 1), what(t))
    t.send(1, "2")
    t.until(lambda: t.shows()["chosen"] == "you")
    was = rows(p)
    t.send(1, "x"), t.send(1, "w"), t.key(LEFT, apart.SHIFT)
    p.that("the one where one types is neither taken out, changed nor moved", own.stays(lambda: rows(p) == was and what(t).count("you") == 1, 0.4) and "it stays" in t.shows()["notice"], (rows(p), t.shows()["notice"]))
    for _ in range(8):
        if t.shows()["chosen"].startswith("the line"):
            break
        was = t.shows()["chosen"]
        t.key(TAB)
        t.until(lambda: t.shows()["chosen"] != was, 2)  # noqa: B023
    p.that("Tab goes on to the lines", t.shows()["chosen"].startswith("the line between "), t.shows()["chosen"])
    which = t.shows()["chosen"][len("the line between "):]
    a, down = middle(line(t, which)), line(t, which)["down"]
    ahead = apart.DOWN if down else RIGHT
    t.key(ahead, apart.SHIFT), t.key(ahead, apart.SHIFT)
    p.that("an arrow moves it, with Shift by one pixel", t.until(lambda: middle(line(t, which))[down] == a[down] + 2), (a, line(t, which)))
    t.key(ahead)
    p.that("and without by a few", t.until(lambda: middle(line(t, which))[down] in (a[down] + 10, a[down] + 11, a[down] + 12)), (a, line(t, which)))
    t.send(1, "e")
    p.that("and `e` makes them even", t.until(lambda: "even room" in t.shows()["back"]), t.shows()["back"])
    t.send(1, "0")
    p.that("`0` has all of it as it was", t.until(lambda: rows(p) == USUAL.strip()), rows(p))
    # what could go wrong meanwhile
    t.send(1, "1")
    t.until(lambda: t.shows()["chosen"] == "decisions")
    time.sleep(1.1)
    write_face(p, "split sideways 30\n  you\n  weather\n", full=True)
    p.that("somebody writes a mistaken file under it, and the mode goes on with what there is", t.until(lambda: what(t) == ["you", "choose"] and t.shows()["editing"]) and "there is nothing called `weather`" in t.said() and t.until(lambda: t.shows()["chosen"] == "you"), (what(t), t.shows()["chosen"], t.said()[-300:]))
    for _ in range(13):
        t.send(1, "r"), time.sleep(0.05), t.send(1, "a")
        time.sleep(0.05)
    p.that("there is an end to how many", t.until(lambda: len(what(t)) == 12) and "12 places at most" in t.shows()["notice"] and what(t).count("you") == 1 and fills(t), (len(what(t)), t.shows()["notice"]))
    t.key(F11)
    p.that("F11 leaves the mode and goes to the strip", t.until(lambda: not t.shows()["full"] and not t.shows()["editing"]), (t.shows()["full"], t.shows()["editing"]))
    p.that("through all of it the line is as it was, and one types on", t.shows()["line"] == "half a line!" and (t.send(1, "?"), t.until(lambda: t.shows()["line"] == "half a line!?"))[1], t.shows()["line"])


def joint(p):
    """Two lines that are one, from the moment one of them is put on the other."""
    write_face(p, GRID, full=True)
    t = p.begin()
    t.type("half a line")
    t.key(F11)
    t.until(lambda: t.shows()["full"] and line(t, UPPER))
    at = lambda which: middle(line(t, which))[0]  # noqa: E731
    one = lambda n=1: line(t, UPPER)["joined"] == n and line(t, LOWER)["joined"] == n  # noqa: E731
    back = "the line between %s %s"
    for size in ((1920, 1080), (2560, 1440)) if system.WINDOWS else ((0, 0),):
        for look in ("rows", "buttons"):
            if t.shows()["buttons"] != (look == "buttons"):
                t.key(F2)
            t.resize(*size) if size[0] else None
            t.until(lambda: t.shows()["buttons"] == (look == "buttons") and (not size[0] or t.shows()["wide"] == size[0]))  # noqa: B023
            time.sleep(0.3)
            name = "%d by %d, in %s: " % (*size, look)
            other, a = at(LOWER), middle(line(t, UPPER))
            p.that(name + "at first each goes by itself, and nothing says otherwise", one(0) and not t.shows()["joints"] and "joint" not in rows(p), (t.shows()["lines"], rows(p)))
            drag(t, a, (other - 5, a[1]), let_go=False)
            p.that("  on the other one it says and shows, before one lets go, that they will be one", t.until(lambda: t.shows()["rest_at"] == "one with " + LOWER and len(t.shows()["joints"]) == 1) and one(0) and "joint" not in rows(p), (t.shows()["rest_at"], t.shows()["joints"]))
            mouse(t, other - 5, a[1], 0)
            p.that("  and then they are, in the file too", t.until(lambda: one() and at(UPPER) == other) and until(lambda: rows(p).count("joint=1") == 2, 5) and t.shows()["back"] == back % (UPPER, "is one with " + LOWER), (rows(p), t.shows()["back"]))  # noqa: B023
            mouse(t, 5, 300)
            p.that("  at rest nothing is drawn of it", t.until(lambda: not t.shows()["joints"]), t.shows()["joints"])
            b = middle(line(t, LOWER))
            mouse(t, *b)
            p.that("  under the mouse it is", t.until(lambda: len(t.shows()["joints"]) == 1), t.shows()["joints"])
            drag(t, b, (b[0] + 151, b[1]), let_go=False)
            p.that("  whichever one takes, the other goes along, pixel by pixel", t.until(lambda: at(LOWER) == b[0] + 151 and at(UPPER) == b[0] + 151) and fills(t), (b, at(UPPER), at(LOWER)))  # noqa: B023
            holding(t, apart.ALT, True)
            p.that("  with Alt it goes alone, and the other is where it was", t.until(lambda: at(LOWER) == b[0] + 151 and at(UPPER) == b[0]), (b, at(UPPER), at(LOWER)))  # noqa: B023
            holding(t, apart.ALT, False)
            p.that("  without it they are one again", t.until(lambda: at(UPPER) == b[0] + 151), (b, at(UPPER), at(LOWER)))  # noqa: B023
            mouse(t, b[0] + 151, b[1], 0)
            t.until(lambda: not t.shows()["held"])
            if size[0]:
                t.resize(1500, 900)
                p.that("  in a window of another size they are in line as well", t.until(lambda: t.shows()["wide"] == 1500) and own.stays(lambda: at(UPPER) == at(LOWER) and fills(t), 0.4), t.shows()["lines"])
                t.resize(*size)
                t.until(lambda: t.shows()["wide"] == size[0] and at(UPPER) == b[0] + 151)  # noqa: B023
            c = middle(line(t, LOWER))
            drag(t, c, (c[0] - 90, c[1]), free=True)
            p.that("  let go with Alt they are two, and the file says so", t.until(lambda: one(0) and at(LOWER) == c[0] - 90 and at(UPPER) == c[0]) and until(lambda: "joint" not in rows(p), 5) and t.shows()["back"] == back % (LOWER, "goes by itself"), (t.shows()["lines"], rows(p), t.shows()["back"]))  # noqa: B023
            t.key(Z, apart.ALT, apart.SHIFT)
            p.that("  which is taken back like anything else", t.until(lambda: one() and at(LOWER) == at(UPPER) == c[0]) and until(lambda: rows(p).count("joint=1") == 2, 5), (t.shows()["lines"], rows(p)))  # noqa: B023
            for _ in range(6):
                t.key(Z, apart.ALT, apart.SHIFT)
            t.until(lambda: rows(p) == GRID.strip() and not t.shows()["back"])
    # by keys, while they are arranged
    t.key(F4)
    t.until(lambda: t.shows()["editing"])
    for _ in range(9):
        if t.shows()["chosen"] == "the line between " + UPPER:
            break
        was = t.shows()["chosen"]
        t.key(TAB)
        t.until(lambda: t.shows()["chosen"] != was, 2)  # noqa: B023
    p.that("a line that is chosen can be made one with the nearest", t.until(lambda: bar(t, "[j] Join") or bar(t, "Join")), t.shows()["edit_bar"])
    other = at(LOWER)
    t.send(1, "j")
    p.that("by a key, and in the mode one sees where they meet", t.until(lambda: one() and at(UPPER) == other and len(t.shows()["joints"]) == 1 and bar(t, "Take it apart")), (t.shows()["lines"], t.shows()["joints"]))
    if system.WINDOWS:
        t.key(RIGHT, apart.SHIFT)
        p.that("an arrow moves both", t.until(lambda: at(UPPER) == other + 1 and at(LOWER) == other + 1), (other, at(UPPER), at(LOWER)))
    t.send(1, "j")
    p.that("the same key takes them apart, and neither moves by that", t.until(lambda: one(0) and not t.shows()["joints"]) and at(UPPER) == at(LOWER) == other + (1 if system.WINDOWS else 0), (t.shows()["lines"], t.shows()["joints"]))
    t.key(Z, apart.CTRL)
    t.until(one)
    drag(t, inside(t, "decisions"), inside(t, "status", 0.5, 0.9))
    p.that("what is moved so that they cannot be in line is no joint any more", t.until(lambda: "joint" not in rows(p)) and fills(t) and not t.shows()["joints"], (rows(p), t.shows()["joints"]))
    t.key(apart.ESCAPE)
    t.until(lambda: not t.shows()["editing"])
    time.sleep(1.1)
    write_face(p, "split across 40 joint=1\n  you\n  letters\n", full=True)
    p.that("a joint with no other in the file is said, and the rest holds", t.until(lambda: what(t) == ["you", "letters"]) and t.until(lambda: "joint=1" in t.said()), (what(t), t.said()[-300:]))
    p.that("through all of it the line is as it was", t.shows()["line"] == "half a line", t.shows()["line"])


def meanwhile(p):
    """What else goes on while a hand holds something, or while all of it is arranged."""
    write_face(p, USUAL, full=True)
    t = p.begin()
    t.type("half a line")
    t.key(F11)
    t.until(lambda: t.shows()["full"] and len(what(t)) == 5)
    settled(t, "status")
    a = middle(line(t, "Letters and You"))
    drag(t, a, (a[0], a[1] + 60), let_go=False)
    t.until(lambda: t.shows()["held"])
    time.sleep(1.1)
    theirs = "split across 50\n  status\n  you\n"
    write_face(p, theirs, full=True)
    p.that("somebody writes the file while a line is held: it stays in the hand", own.stays(lambda: t.shows()["held"] and len(what(t)) == 5, 1.5), (t.shows()["held"], what(t)))
    mouse(t, a[0], a[1] + 60, 0)
    p.that("let go, it is as the hand left it", t.until(lambda: not t.shows()["held"]) and in_file(p, "decisions") and len(what(t)) == 5 and t.shows()["back"] == "the line between Letters and You moved", (rows(p), t.shows()["back"]))
    t.key(Z, apart.ALT, apart.SHIFT)
    p.that("and what somebody wrote is not lost: one step back it is there", t.until(lambda: what(t) == ["status", "you"]) and in_file(p, theirs.strip()) and t.shows()["back"] == "what you wrote in faces/full.txt", (what(t), rows(p), t.shows()["back"]))
    t.key(Z, apart.ALT, apart.SHIFT)
    p.that("and before that all of it as it was", t.until(lambda: rows(p) == USUAL.strip() and len(what(t)) == 5), rows(p))
    # a card over the mode
    t.key(F4)
    t.until(lambda: t.shows()["editing"])
    t.key(58 if system.WINDOWS else "F1")
    t.until(lambda: "What would you have otherwise?" in t.shows()["card"])
    t.send(1, "xx it all")
    t.key(ENTER)
    kept = os.path.join(p.data, "terminal", "otherwise", "otherwise.jsonl")
    p.that("F1 asks while one arranges, and what one types there is the card's", until(lambda: os.path.exists(kept) and "xx it all" in open(kept, encoding="utf-8").read(), 5) and len(what(t)) == 5, (what(t), t.shows()["card"]))
    p.that("and then one arranges on", t.until(lambda: not t.shows()["card"]) and t.shows()["editing"] and (t.send(1, "5"), t.until(lambda: t.shows()["chosen"] == "status"))[1], (t.shows()["editing"], t.shows()["chosen"]))
    t.key(60 if system.WINDOWS else "F3")
    p.that("F3 leaves the mode for the help", t.until(lambda: not t.shows()["editing"] and t.shows()["at"] == "help"), (t.shows()["editing"], t.shows()["at"]))
    t.key(F4)
    p.that("over which nothing is arranged", own.stays(lambda: not t.shows()["editing"], 0.4), t.shows()["editing"])
    t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "you")
    # a program in the place where one types
    t.clear()
    t.enter("run cmd /k prompt $G" if system.WINDOWS else "run sh")
    t.until(lambda: t.shows()["front"] and t.shows()["screen"].strip(), 12)
    t.key(F4, apart.CTRL, apart.SHIFT)
    p.that("with a program in front its keys are left to it, and Ctrl+Shift+F4 arranges", t.until(lambda: t.shows()["editing"]), t.shows()["voice"])
    t.send(1, "qqq")
    drag(t, inside(t, "letters"), inside(t, "status"))
    p.that("then a place is moved beside it", t.until(lambda: what(t) == ["decisions", "status", "you", "agents", "letters"]) and fills(t), what(t))
    t.key(apart.ESCAPE)
    t.until(lambda: not t.shows()["editing"])
    t.send(1, "echo so-it-is")
    t.key(ENTER)
    p.that("and afterwards the keys are the program's again, and it heard none of the others", t.until(lambda: "echo so-it-is" in t.shows()["screen"]) and "qqq" not in t.shows()["screen"], t.shows()["screen"][-200:])


def made(t, says):
    """The row of the list that says what a place is made of: its words, its middle, whether it is lit, and how often it is seen."""
    return next((r for r in t.shows()["palette"] if r[0].startswith(says)), None)


def everywhere(t):
    return next((on for w, x, y, on in t.shows()["choices"] if w.endswith("everywhere")), None)


def colours(p):
    """The colours of what stands there, changed where it stands, for the whole window."""
    write_face(p, "split across 50\n  you\n  letters\n")
    t = p.begin()
    now, themes = (lambda: t.shows()["looks"]), os.path.join(p.data, "themes")
    dark, back, again = now(), (lambda: t.key(Z, apart.ALT, apart.SHIFT)), (lambda: t.key(Y, apart.ALT, apart.SHIFT))
    t.until(lambda: what(t) == ["you", "letters"])
    t.type("half a line")
    if system.WINDOWS:
        t.click(*inside(t, "letters", 0.5, 0.03), 3)
        p.that("a right click asks for no colour while one works", own.stays(lambda: not t.shows()["palette"], 0.4) and not t.shows()["editing"], (t.shows()["menu"], t.shows()["palette"]))
    t.key(F4)
    t.until(lambda: t.shows()["editing"])
    time.sleep(0.4)
    if system.WINDOWS:
        t.click(*inside(t, "letters", 0.5, 0.5), 3)
    else:
        t.send(1, "2"), t.until(lambda: made(t, "Its ground")), t.send(1, "c"), time.sleep(0.2), t.key(apart.ENTER)
    p.that("in the edit mode it asks for what is there, and its colours stand under its row", t.until(lambda: len(t.shows()["swatches"]) > 14 and bar(t, "`panel`")) and t.shows()["chosen"] == "letters" and not t.shows()["menu"], (t.shows()["palette"], t.shows()["edit_bar"], t.shows()["menu"]))
    t.send(1, "e")
    p.that("a letter says that it is to be so everywhere, and the row says in how many places it is", t.until(lambda: everywhere(t) and "(in 2)" in made(t, "Its ground")[0]), (t.shows()["choices"], t.shows()["palette"]))
    t.send(1, "lll")
    p.that("a letter makes it lighter, at once and in the whole window", t.until(lambda: apart_by(now()["panel"], "#000000") > apart_by(dark["panel"], "#000000") + 0.1) and now()["ground"] == dark["ground"], (dark["panel"], now()["panel"]))
    file = os.path.join(themes, "dark-mine.theme")
    text = lambda: open(file, encoding="utf-8").read() if os.path.exists(file) else ""  # noqa: E731
    light = now()["panel"]
    p.that("a theme of one's own is begun with it, and has it in the row where it stands", t.shows()["theme"] == "dark-mine" and "\npanel: %s " % light in text() and "# a place\n" in text() and text().count("panel:") == 1, text()[:900])
    p.that("and that it stays is said", "`dark-mine`, and it stays" in t.said(), t.said()[-300:])
    p.that("the line is as it was, and none of the letters is in it", t.shows()["line"] == "half a line", t.shows()["line"])
    p.that("all of that was one step, by its name", t.shows()["back"] == "`panel` lighter", t.shows()["back"])
    t.send(1, "1")
    p.that("for the next place it is that one alone again", t.until(lambda: t.shows()["chosen"] == "you") and everywhere(t) is False, t.shows()["choices"])
    t.send(1, "2"), t.until(lambda: t.shows()["chosen"] == "letters" and bar(t, "Colour it")), t.send(1, "c"), t.until(lambda: made(t, "Its ground")[3])
    for _ in range(12):
        if made(t, "Words that step back")[3]:
            break
        t.key(apart.DOWN), time.sleep(0.15)
    t.send(1, "e"), t.until(lambda: everywhere(t)), t.key(apart.ENTER)
    p.that("the arrows go through the list, and Enter takes a row", t.until(lambda: bar(t, "`faint`")), (t.shows()["palette"], t.shows()["edit_bar"]))
    for _ in range(10):
        t.send(1, "dddddd")
        time.sleep(0.1)
    t.until(lambda: "no further" in t.shows()["notice"])
    own.stays(lambda: time.sleep(0.3) or now()["faint"] in text(), 1.5)  # until the last of the letters is heard
    p.that("words are made darker as far as they can be read, and no further", all(4.5 <= apart_by(now()["faint"], now()[on]) for on in ("panel", "chosen", "raised")) and
           min(apart_by(now()["faint"], now()[on]) for on in ("panel", "chosen", "raised", "title")) < 4.9 and now()["faint"] in text(), now())
    faint = now()["faint"]
    t.key(apart.ESCAPE), t.key(apart.ESCAPE)
    p.that("Escape goes back to the places, and then out", t.until(lambda: not t.shows()["editing"]), t.shows()["editing"])
    with open(file, "a", encoding="utf-8") as f:  # as an editor does it meanwhile
        f.write("good: #aaffaa\n")
    t.until(lambda: now()["good"] == "#aaffaa")
    back()
    p.that("the key that takes back what was done to the places takes this back, and nothing that somebody else wrote there", t.until(lambda: now()["faint"] == dark["faint"]) and now()["good"] == "#aaffaa" and now()["panel"] == light and "\ngood: #aaffaa" in text(), (now(), text()[-200:]))
    p.that("and says what it was", "taken back: `faint` darker" in t.shows()["notice"], t.shows()["notice"])
    back()
    p.that("before the first of them it is the one that came with WeaverOS", t.until(lambda: t.shows()["theme"] == "dark" and now() == dark), t.shows()["theme"])
    again(), again()
    p.that("the other key does them again", t.until(lambda: t.shows()["theme"] == "dark-mine" and now()["faint"] == faint and now()["panel"] == light), (t.shows()["theme"], now()))
    t.end()
    t.start()
    p.that("and the window opens with it again, though the person's file says nothing of it", t.until(lambda: t.let_in() and t.shows()["theme"] == "dark-mine") and now()["panel"] == light, t.shows().get("theme"))


def alone(p):
    """What one place alone is coloured with: seen before it is taken, kept in its row, and nothing else is another colour."""
    write_face(p, "split across 50\n  you\n  split down 50\n    letters\n    status\n")
    t = p.begin()
    t.until(lambda: what(t) == ["you", "letters", "status"])
    grounds, looks, before = (lambda: t.shows()["grounds"]), t.shows()["looks"], t.shows()["grounds"]
    t.key(F4)
    t.until(lambda: t.shows()["editing"])
    time.sleep(0.4)
    t.send(1, "2")
    t.key(SPACE, apart.CTRL)
    p.that("no letter stands beside what a click would not do there", own.stays(lambda: not t.shows()["takes"], 0.6) and t.shows()["editing"], t.shows()["takes"])
    p.that("a place that is chosen says what it is made of, its ground first", t.until(lambda: made(t, "Its ground")) and t.shows()["palette"][0][0] == "Its ground" and made(t, "Words") and made(t, "Its title") and everywhere(t) is False, t.shows()["palette"])
    if system.WINDOWS:
        time.sleep(0.4)
        row = made(t, "Words")
        t.point(int(row[1]), int(row[2]))
        p.that("the mouse on a row lights up what it is about", t.until(lambda: made(t, "Words")[3] and not made(t, "Its ground")[3]), t.shows()["palette"])
        t.point(*inside(t, "letters", 0.3, 0.9))
        p.that("and the mouse on a thing lights up its row", t.until(lambda: made(t, "Its ground")[3] and not made(t, "Words")[3]), t.shows()["palette"])
        t.click(*inside(t, "letters", 0.3, 0.9))
        p.that("a click on the thing takes that row", t.until(lambda: len(t.shows()["swatches"]) > 14 and bar(t, "`panel`")), t.shows()["edit_bar"])
        held, x, y = t.shows()["swatches"][-4]
        t.point(int(x), int(y))
        p.that("a colour that the mouse is on is seen in that place, and taken nowhere", t.until(lambda: grounds()["letters"] == held) and {**grounds(), "letters": ""} == {**before, "letters": ""} and "color." not in file_of(p), (held, grounds(), file_of(p)))
        t.point(*inside(t, "you", 0.5, 0.5))
        p.that("once the mouse goes on it is as it was", t.until(lambda: grounds() == before), grounds())
        t.click(int(x), int(y))
        p.that("a click takes it", t.until(lambda: "color.panel=" + held in file_of(p)), file_of(p))
    else:
        t.send(1, "c"), t.until(lambda: made(t, "Its ground")[3]), t.key(apart.ENTER), t.until(lambda: bar(t, "`panel`")), t.send(1, "llllll")
        t.until(lambda: "color.panel=" in file_of(p))
    time.sleep(0.4)
    is_ = grounds()["letters"]
    p.that("it stands in the row of that place, and no other place and no theme has it", "letters  color.panel=" + is_ in file_of(p) and is_ != before["letters"] and {**grounds(), "letters": ""} == {**before, "letters": ""} and t.shows()["looks"] == looks and t.shows()["theme"] == "dark" and not os.path.exists(os.path.join(p.data, "themes")), (grounds(), file_of(p)))
    p.that("its row says that it is its own, and the step has the place's name", "(its own)" in made(t, "Its ground")[0] and t.shows()["back"].startswith("Letters: its ground"), (t.shows()["palette"], t.shows()["back"]))
    if system.WINDOWS:
        p.that("and nothing moved from under the mouse", t.until(lambda: t.shows()["swatches"][-4] == [held, x, y]), (held, x, y, t.shows()["swatches"]))
        t.send(1, "ll")
        p.that("a letter turns it, though the mouse rests on another one", t.until(lambda: grounds()["letters"] not in (is_, before["letters"])), grounds())
        t.key(Z, apart.ALT, apart.SHIFT), t.until(lambda: grounds()["letters"] == is_)
    t.send(1, "o")
    p.that("a letter makes it as the others again", t.until(lambda: grounds() == before and "color." not in file_of(p)), file_of(p))
    t.key(Z, apart.ALT, apart.SHIFT)
    p.that("and that is taken back as any other step", t.until(lambda: grounds()["letters"] == is_ and "color.panel=" + is_ in file_of(p)), file_of(p))
    t.key(apart.ESCAPE), t.key(apart.ESCAPE), t.until(lambda: not t.shows()["editing"])
    t.enter("theme light", "This is light")
    p.that("under another theme it is still its own, and all others go along", t.until(lambda: grounds()["you"] != before["you"]) and grounds()["letters"] == is_, grounds())
    t.enter("theme dark", "This is dark")
    t.key(F4), t.until(lambda: t.shows()["editing"]), time.sleep(0.4)
    for _ in range(9):
        t.key(apart.TAB), time.sleep(0.3)
        if not t.shows()["chosen"] and made(t, "Words that step back"):
            break
    p.that("the row at the top is chosen as a place is", not t.shows()["chosen"] and made(t, "Words that step back") and not made(t, "Its title"), t.shows()["palette"])
    t.send(1, "c"), t.until(lambda: t.shows()["palette"][0][3])
    for _ in range(9):
        if made(t, "Words that step back")[3]:
            break
        t.key(apart.DOWN), time.sleep(0.15)
    t.key(apart.ENTER), t.until(lambda: bar(t, "`faint`")), t.send(1, "llllll")
    p.that("and has a row of its own in the file", t.until(lambda: "\ntop  color.faint=#" in file_of(p)), file_of(p))
    p.that("its words are drawn in it", t.until(lambda: "(its own)" in made(t, "Words that step back")[0] and made(t, "Words that step back")[4] > 0) and own.stays(lambda: made(t, "Words that step back")[4] > 0, 1), t.shows()["palette"])
    t.key(apart.ESCAPE), t.until(lambda: not t.shows()["swatches"])
    if system.WINDOWS:
        t.at_once((1, "2"), (1, "c"), *((2, "%d %d 0 0" % (k, down)) for k in (apart.DOWN, apart.ENTER) for down in (1, 0)))
        p.that("of keys that come in one step each counts, and they are about the place that the first of them chose", t.until(lambda: t.shows()["chosen"] == "letters" and bar(t, "`title`")), (t.shows()["chosen"], t.shows()["edit_bar"]))
        t.key(apart.ESCAPE), t.until(lambda: not t.shows()["swatches"])
    t.send(1, "2"), t.until(lambda: made(t, "Its title")), t.send(1, "c"), t.until(lambda: made(t, "Its ground")[3])
    many = made(t, "Words that step back")[4]
    for _ in range(9):
        if made(t, "Words that step back")[3]:
            break
        t.key(apart.DOWN), time.sleep(0.15)
    t.key(apart.ENTER), t.until(lambda: bar(t, "`faint`")), t.send(1, "llllll")
    p.that("and so are those of a place, each of them", t.until(lambda: "(its own)" in made(t, "Words that step back")[0] and made(t, "Words that step back")[4] == many) and own.stays(lambda: made(t, "Words that step back")[4] == many, 1), (many, t.shows()["palette"]))
    t.send(1, "o"), t.until(lambda: "letters  color.faint" not in file_of(p) and "(its own)" not in made(t, "Words that step back")[0])
    t.key(apart.ESCAPE), t.key(apart.ESCAPE), t.until(lambda: not t.shows()["editing"])
    kept = file_of(p)
    t.end()
    t.start()
    p.that("all of it is there again when the window opens", t.until(lambda: t.let_in() and t.shows().get("grounds", {}).get("letters") == is_) and file_of(p) == kept, (t.shows().get("grounds"), file_of(p)))


PARTS = {"undo": (undo, {}), "one_moment": (one_moment, {}), "at_once": (at_once, {}), "lines": (lines, {}), "small": (small, {}), "snap": (snap, {}), "titles": (titles, {}), "arrange": (arrange, {"screen": "1920x1080"}), "joint": (joint, {}), "colours": (colours, {}), "alone": (alone, {}), "meanwhile": (meanwhile, {})}

if __name__ == "__main__":
    sys.exit(own.tried(Part, PARTS))
