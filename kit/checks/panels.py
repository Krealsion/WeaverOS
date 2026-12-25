"""panels: the window's places as hands move them: taken back and done again, lines and places dragged, caught by others, and the
mode in which all of it is shown. For terminal/hands, steps, snap and arrangement. On a desktop that is not shown (apart.py)."""
CHECK = {"seconds": 60, "needs": ["desk"], "parts": {"undo": {}, "lines": {}, "small": {}, "snap": {}}}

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


# ---- the mouse, as a hand has it ----

def mouse(t, x, y, down=-1):
    t.send(3, "%d %d %d" % (round(x), round(y), down))
    time.sleep(0.02)


def holding(t, code, on):
    t.send(2, "%d %d 0 %d" % (code, on, 0x100 if on and code == apart.ALT else 0x40 if on else 0))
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
    all_ = [x["box"] for x in s["places"]]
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
        p.that("%d pixels tall: some are folded to their titles, and one types" % tall, folded and "you" not in folded and you[3] >= min(tall - 40, 110) and fills(t), (folded, t.shows()["places"]))
    p.that("nothing of that is in the file", file_of(p) == was, file_of(p))
    gone = [x for x in t.shows()["places"] if x["box"][1] > t.shows()["tall"]]
    p.that("one that has no room even for its title is out of sight", gone, t.shows()["places"])
    n = what(t).index(gone[0]["what"]) + 1
    t.key(digit(n), apart.ALT)
    p.that("and its number brings it over the whole window", t.until(lambda: t.shows()["alone"] == gone[0]["what"] and t.shows()["at"] == gone[0]["what"]), (t.shows()["alone"], t.shows()["at"]))
    t.key(apart.ESCAPE)
    p.that("Escape goes back to the line, with the others around it", t.until(lambda: not t.shows()["alone"] and t.shows()["at"] == "you"), (t.shows()["alone"], t.shows()["at"]))
    t.resize(1920, 700)
    p.that("and with room again they are open", t.until(lambda: t.shows()["tall"] == 700 and not any(x["folded"] for x in t.shows()["places"])), t.shows()["places"])
    a = middle(line(t, "Agents and Status"))
    drag(t, a, (a[0], a[1] + 400), steps=12)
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
        p.that("  eight from it, it is in line with it", t.until(lambda: at(UPPER)[0] == other) and says() == "in line with " + LOWER, (other, at(UPPER), says()))  # noqa: B023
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
        p.that("  let go there, that is what the file says", until(lambda: "split across 50\n    decisions" in file_of(p, full=True), 5) and t.shows()["back"] == "the line between %s moved" % UPPER, (file_of(p, full=True), t.shows()["back"]))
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


PARTS = {"undo": (undo, {}), "lines": (lines, {}), "small": (small, {}), "snap": (snap, {})}

if __name__ == "__main__":
    sys.exit(own.tried(Part, PARTS))
