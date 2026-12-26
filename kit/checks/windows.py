"""windows: a place of the terminal in a window of its own: out and back, on any screen, over all of it, when that screen is gone, as a
hand moves it, and at rest. The screens are only said to be there: 1920x1080 at 100 %, 2560x1440 at 150 %, and one that stands
upright. For terminal/own_window, beside and windows. On a desktop that is not shown (apart.py)."""
CHECK = {"seconds": 60, "needs": ["desk"], "parts": {"called": {"needs": ["desk", "windows"]}, "here": {}, "out": {"needs": ["desk", "windows"]}, "screens": {"needs": ["desk", "windows"]}, "keys": {"needs": ["desk", "windows"]}, "back": {"needs": ["desk", "windows"]}, "hand": {"needs": ["desk", "windows"]}, "again": {"needs": ["desk", "windows"]}, "themed": {"needs": ["desk", "windows"]}, "rest": {"needs": ["desk", "windows"], "alone": True}}}

import json
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import face  # noqa: E402
from terminal import Part, apart, letters  # noqa: E402
from trial import own, system, until  # noqa: E402,F401

F1, F2, F3, F11, LEFT, RIGHT, ENTER = 58, 59, 60, 68, 80, 79, 40
FIRST, LARGE, UPRIGHT = "0 0 1920 1080 100 DEL40F4-1", "1920 0 2560 1440 150 GSM5B7F-2", "-1080 -300 1080 1920 100 DEL40F4-3"  # as they are counted: 2, 3, 1
OUT = "Decisions  ·  WeaverOS"


def screens(p, *rows):
    with open(os.path.join(p.data, "screens.txt"), "w") as f:
        f.write("\n".join(rows) + "\n")
    time.sleep(0.8)  # they are looked at twice in a second


def file(p):
    return open(os.path.join(p.data, "terminal", "faces", "full.txt"), encoding="utf-8").read()


def rows_of(p):
    return [line for line in file(p).splitlines() if line.startswith("window ")]


def where(t):
    return {x["what"]: x["window"] for x in t.shows()["places"]}


def window(t, n=2):
    return t.shows()["windows"].get(str(n), {})


def begin(p):
    face.outbox(p, [face.asks(7, "Boxed or native?", ["boxed", "native"]), face.asks(8, "Larger letters?", ["yes", "no"])])
    t = p.begin()
    screens(p, FIRST, LARGE, UPRIGHT)
    t.until(lambda: t.shows()["full"] and "Boxed or native?" in face.words(t, "decisions"))
    return t


def take_out(t, what="decisions"):
    n = [x["what"] for x in t.shows()["places"]].index(what) + 1
    t.key(face.digit(n), apart.ALT)
    t.until(lambda: t.shows()["at"] == what)
    t.key(ENTER, apart.ALT, apart.SHIFT)
    return t.until(lambda: where(t)[what] > 0)


def press(t, says, what="decisions", n=2):
    """With the mouse, in its own window, on what says this."""
    t.send(4, str(window(t, n)["id"]))
    def spot():
        return next((s for x in t.shows()["places"] if x["what"] == what for s in x["spots"] if says in s[0] and s[1] > 0), None)
    t.until(spot)
    at = spot() or (says, 5, 5)
    t.click(at[1], at[2])
    t.until(lambda: not window(t, n), 3)
    t.send(4, "0")


def here(p):
    """On the screen there is, by keys that go where the desktop has the keyboard."""
    face.outbox(p, [face.asks(7, "Boxed or native?", ["boxed", "native"])])
    t = p.begin()
    t.until(lambda: t.shows()["full"] and "Boxed or native?" in face.words(t, "decisions"))
    t.key(face.digit(1), apart.ALT)
    t.until(lambda: t.shows()["at"] == "decisions")
    t.key(apart.ENTER, apart.ALT, apart.SHIFT)
    p.that("a place has a window of its own, and the keyboard is in it", t.until(lambda: where(t)["decisions"] == 2 and t.shows()["keys_in"] == 2), (where(t), t.shows()["keys_in"]))
    time.sleep(0.8)
    t.send(1, "a") if system.WINDOWS else t.letters("a")
    p.that("what is asked is answered there", t.until(lambda: "you:  boxed" in face.words(t, "decisions")), face.words(t, "decisions"))
    t.key(apart.ESCAPE)
    p.that("Escape goes to the line in the first", t.until(lambda: t.shows()["keys_in"] == 0 and t.shows()["at"] == "you"), (t.shows()["keys_in"], t.shows()["at"]))
    t.type("half a line")
    p.that("where one types", t.shows()["line"] == "half a line", t.shows()["line"])
    t.key(face.digit(5), apart.ALT)
    p.that("Alt and its number goes there again", t.until(lambda: t.shows()["keys_in"] == 2), t.shows()["keys_in"])
    t.key(apart.ENTER, apart.ALT, apart.SHIFT)
    p.that("and it comes back", t.until(lambda: where(t)["decisions"] == 0 and not t.shows()["windows"]) and t.shows()["line"] == "half a line", (where(t), t.shows()["line"]))


def out(p):
    t = begin(p)
    t.type("half a line")
    before = file(p) if os.path.exists(os.path.join(p.data, "terminal", "faces", "full.txt")) else ""
    p.that("one key takes a place out into a window of its own", take_out(t) and OUT in t.windows() and t.shows()["keys_in"] == 2, (t.shows()["windows"], t.windows()))
    p.that("the others have its room, and it keeps where it was in the file", "decisions  window=2" in file(p) and len(rows_of(p)) == 1 and next(x for x in t.shows()["places"] if x["what"] == "letters")["x"] == 0, file(p))
    time.sleep(0.6)
    t.send(1, "a")
    p.that("what is asked is answered there", t.until(lambda: "you:  yes  | just now" in face.words(t, "decisions")), face.words(t, "decisions"))
    t.key(apart.ESCAPE)
    p.that("Escape goes to the line, which is in the first, as it was", t.until(lambda: t.shows()["at"] == "you" and t.shows()["keys_in"] == 0) and t.shows()["line"] == "half a line", t.shows()["at"])
    p.that("and the answer goes its way", t.until(lambda: "a) yes" in letters(p), 12), letters(p)[-200:])
    t.key(face.digit(5), apart.ALT)
    p.that("Alt and its number goes there from anywhere", t.until(lambda: t.shows()["at"] == "decisions" and t.shows()["keys_in"] == 2), t.shows()["at"])
    t.key(ENTER, apart.ALT, apart.SHIFT)
    p.that("the same key brings it back to where it was", t.until(lambda: where(t)["decisions"] == 0 and OUT not in t.windows()) and [x["what"] for x in t.shows()["places"]][0] == "decisions" and "window" not in file(p).split("saves")[-1].split("soon as you save.")[-1], (before, file(p)))
    t.send(1, "v")
    p.that("so does a letter at its foot, and it stands where it stood", t.until(lambda: where(t)["decisions"] == 2) and "at=15,12" in rows_of(p)[0], face.words(t, "decisions")[-300:])
    t.until(lambda: OUT in t.windows())
    p.that("there the foot says of each what it does", t.until(lambda: "[v] Back into the first window" in face.words(t, "decisions")) and "[x] Take it away" in face.words(t, "decisions") and "Close it" not in face.words(t, "decisions"), face.words(t, "decisions")[-200:])
    t.tell_window(t.windows()[OUT][0], 0x10)  # its X
    p.that("a window that is closed brings its place home, and says so once", t.until(lambda: where(t)["decisions"] == 0) and t.until(lambda: "Decisions is back in the first window." in t.said()) and t.said().count("back in the first window") == 1 and t.running(), t.said()[-300:])
    take_out(t, "letters")
    t.send(1, "x")
    p.that("what is taken away there is gone, and its window with it", t.until(lambda: "letters" not in where(t) and not t.shows()["windows"]) and t.shows()["at"] == "you" and not rows_of(p), (where(t), file(p)))


def screens_(p):
    t = begin(p)
    p.that("letters are 16 on a screen of 100 %", t.shows()["letters"] == 16, t.shows()["letters"])
    take_out(t)
    p.that("it comes up on the next screen, and as large to the eye on one of 150 %", window(t)["letters"] == 24 and window(t)["box"][0] >= 1920 and "monitor=GSM5B7F-2" in rows_of(p)[0], (window(t), rows_of(p)))
    small = window(t)["box"]
    t.key(F11)
    p.that("F11 is this window over all of its screen", t.until(lambda: window(t)["box"] == [1920, 0, 2560, 1440] and window(t)["full"]) and t.shows()["full"], window(t))
    t.key(F11)
    p.that("and back to where it stood", t.until(lambda: window(t)["box"] == small), (window(t), small))
    t.key(F11, apart.SHIFT)
    p.that("Shift+F11 takes it to the next one", t.until(lambda: -1080 <= window(t)["box"][0] < 0 and window(t)["letters"] == 16) and "monitor=DEL40F4-3" in rows_of(p)[0], (window(t), rows_of(p)))
    row = rows_of(p)
    screens(p, FIRST, LARGE)
    p.that("when that screen is gone its place stands in the first window, and the file is as it was", t.until(lambda: where(t)["decisions"] == 0 and not t.shows()["windows"]) and rows_of(p) == row and "decisions  window=2" in file(p), (where(t), file(p)))
    p.that("where one can use it", "Boxed or native?" in face.words(t, "decisions"), face.words(t, "decisions")[:200])
    screens(p, FIRST, LARGE, UPRIGHT)
    p.that("and it is out there again as soon as the screen is", t.until(lambda: where(t)["decisions"] == 2 and -1080 <= window(t)["box"][0] < 0), (where(t), window(t)))
    screens(p, "0 0 2880 1620 150 DEL40F4-1", LARGE, UPRIGHT)
    p.that("the first window's letters go by its screen, too", t.until(lambda: t.shows()["letters"] == 24), t.shows()["letters"])
    p.write("faces/full.txt", file(p).replace("full=no", "full=yes  letters=20"))
    p.that("what one writes into the file counts as it is saved", t.until(lambda: window(t).get("full") and window(t)["letters"] == 20 and window(t)["box"] == [-1080, -300, 1080, 1920]), window(t))
    p.write("faces/full.txt", file(p) + "window 1 screen=1\nwindow 3 at=here\n")
    p.that("and what is wrong in it is said by its row", t.until(lambda: "a window has a number from 2 on" in t.said() and "`at=here` is not understood" in t.said()), t.said()[-400:])


def keys(p):
    t = begin(p)
    take_out(t)
    t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "you")
    take_out(t, "agents")
    p.that("two windows, each with its own", t.until(lambda: where(t)["agents"] == 3 and where(t)["decisions"] == 2), where(t))
    ids = {0: 0, 2: window(t)["id"], 3: window(t, 3)["id"]}
    lit = {}
    for n, w in ids.items():
        t.send(4, str(w))
        t.until(lambda: t.shows()["keys_in"] == n)  # noqa: B023
        time.sleep(0.2)
        lit[n] = [x["what"] for x in t.shows()["places"] if x["lit"]]
    p.that("in all three windows one place alone looks as if the keys were there, and there they are", lit == {0: ["you"], 2: ["decisions"], 3: ["agents"]}, lit)
    t.send(4, str(ids[0]))
    t.send(1, "first")
    p.that("what is typed in the first stands on the line", t.until(lambda: t.shows()["line"] == "first"), t.shows()["line"])
    t.send(4, str(ids[2]))
    time.sleep(0.6)
    t.send(1, "i")
    time.sleep(0.3)
    t.send(1, "second")
    p.that("what is typed in the second stands there, and nowhere else", t.until(lambda: "[i] second" in face.words(t, "decisions")) and t.shows()["line"] == "first", (face.words(t, "decisions"), t.shows()["line"]))
    t.send(4, str(ids[3]))
    t.send(1, "third")
    p.that("a word that nothing there wants comes to nobody", own.stays(lambda: t.shows()["line"] == "first" and "[i] second" in face.words(t, "decisions"), 0.6), (t.shows()["line"], face.words(t, "decisions")))
    t.send(4, str(ids[2]))
    at = next(s for x in t.shows()["places"] if x["what"] == "decisions" for s in x["spots"] if "Larger letters?" in s[0])
    t.click(at[1], at[2])
    p.that("the mouse does there what it is on", t.until(lambda: "> 2 ? Larger letters?" in face.words(t, "decisions") or "> 1 ? Larger letters?" in face.words(t, "decisions")), face.words(t, "decisions"))
    at = next(s for x in t.shows()["places"] if x["what"] == "decisions" for s in x["spots"] if "Larger letters?" in s[0])
    t.click(at[1], at[2])  # on the chosen one, from the line that one was writing on
    time.sleep(0.3)
    t.key(F2)
    p.that("F2 is for all of them", t.until(lambda: t.shows()["buttons"]) and t.shows()["keys_in"] == 2, t.shows()["buttons"])
    t.key(F2)
    t.key(F3)
    p.that("F3 opens help in the first window", t.until(lambda: t.shows()["at"] == "help" and t.shows()["keys_in"] == 0), (t.shows()["at"], t.shows()["keys_in"]))
    t.key(F3)
    p.that("and goes back to where one was", t.until(lambda: t.shows()["at"] == "decisions" and t.shows()["keys_in"] == 2), (t.shows()["at"], t.shows()["keys_in"]))
    t.key(F1)
    p.that("F1 asks in the first window, and knows where it was pressed", t.until(lambda: "in a window of its own" in t.shows()["card"] and "Decisions" in t.shows()["card"]) and t.shows()["keys_in"] == 0, (t.shows()["card"], t.shows()["keys_in"]))
    t.key(apart.ESCAPE)
    p.that("and goes back there as well", t.until(lambda: t.shows()["at"] == "decisions" and t.shows()["keys_in"] == 2), (t.shows()["at"], t.shows()["keys_in"]))
    t.key(LEFT, apart.ALT)
    p.that("Alt and an arrow goes on into the next window where one ends", t.until(lambda: t.shows()["keys_in"] == 0), (t.shows()["keys_in"], t.shows()["at"]))
    t.key(F11)
    p.that("in the strip the windows stay, as one looks at them", t.until(lambda: not t.shows()["full"]) and own.stays(lambda: len(t.shows()["windows"]) == 2, 0.6) and "Larger letters?" in face.words(t, "decisions"), (t.shows()["windows"], where(t)))
    t.key(face.digit(2), apart.ALT)
    p.that("and are gone to from there", t.until(lambda: t.shows()["keys_in"] == 2), t.shows()["keys_in"])
    t.key(ENTER, apart.ALT, apart.SHIFT)
    p.that("one that is brought back then stands in the whole screen's file, and is there with F11", t.until(lambda: not window(t)) and "decisions\n" in file(p) and (t.key(F11), t.until(lambda: where(t).get("decisions") == 0))[1], (file(p), where(t)))


Z, Y, X = 29, 28, "x"


def back(p):
    """What was done to a window of its own is taken back by the key that takes back a line that was moved, and done again by the other."""
    t = begin(p)
    take_out(t)
    t.until(lambda: OUT in t.windows())
    w, box = t.windows()[OUT]
    rim = [window(t)["box"][0] - box[0], window(t)["box"][1] - box[1]]
    t.put_window(w, 1920 + 256 - rim[0], 137 - rim[1], 1280, 684)  # somewhere that nobody would guess
    t.until(lambda: "at=10,10" in (rows_of(p) or [""])[0], 5)
    stood, whole = rows_of(p), file(p)
    p.that("a window stands where a hand put it", "at=10,10" in (stood or [""])[0], stood)
    t.send(4, str(window(t)["id"]))
    time.sleep(0.5)
    p.that("what x does there is said there", "Take it away" in face.words(t, "decisions") and "Back into the first window" in face.words(t, "decisions"), face.words(t, "decisions")[-300:])
    t.send(1, X)
    p.that("x takes the place away, and its window with it", t.until(lambda: "decisions" not in where(t) and not t.shows()["windows"]) and "decisions" not in file(p), (where(t), file(p)))
    p.that("and the keys are where one types", t.until(lambda: t.shows()["at"] == "you" and t.shows()["keys_in"] == 0), (t.shows()["at"], t.shows()["keys_in"]))
    t.key(Z, apart.ALT, apart.SHIFT)
    p.that("the key that takes back brings it, in its window, where that stood", t.until(lambda: where(t).get("decisions") == 2 and rows_of(p) == stood), (where(t), rows_of(p), stood))
    p.that("with nothing else otherwise in the file", file(p) == whole, (whole, file(p)))
    p.that("and says so", "taken back: Decisions taken away" in t.shows()["notice"], t.shows()["notice"])
    t.key(Z, apart.ALT, apart.SHIFT)
    p.that("once more, and it is in the first window as before it was taken out", t.until(lambda: where(t)["decisions"] == 0 and not t.shows()["windows"] and not rows_of(p)), (where(t), rows_of(p)))
    t.key(Y, apart.ALT, apart.SHIFT)
    p.that("done again, it has its window where a hand had put it", t.until(lambda: where(t)["decisions"] == 2 and rows_of(p) == stood), (where(t), rows_of(p)))
    t.send(4, "0")
    t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["keys_in"] == 0)
    t.tell_window(t.windows()[OUT][0], 0x10)  # its X
    p.that("one that is closed brings its place home, and says so", t.until(lambda: where(t)["decisions"] == 0 and "Decisions is back in the first window" in t.shows()["said"]), (where(t), t.shows()["said"][-200:]))
    t.key(Z, apart.ALT, apart.SHIFT)
    p.that("that too is taken back", t.until(lambda: where(t)["decisions"] == 2 and rows_of(p) == stood), (where(t), rows_of(p)))
    take_out(t, "agents")
    t.until(lambda: where(t)["agents"] == 3)
    t.key(Z, apart.ALT, apart.SHIFT)  # with the keys in the window that goes
    p.that("in a window of its own the key does it as well, and the keys go home with the place", t.until(lambda: where(t)["agents"] == 0 and t.shows()["at"] == "agents" and t.shows()["keys_in"] == 0), (where(t), t.shows()["at"], t.shows()["keys_in"]))
    p.that("the other window stays", where(t)["decisions"] == 2 and rows_of(p) == stood, (where(t), rows_of(p)))
    # With the mouse, in the window that goes by it: it is shut while it is still at that press.
    press(t, "Take it away")
    p.that("a press on `Take it away` does as x does", t.until(lambda: "decisions" not in where(t) and not t.shows()["windows"]), where(t))
    t.key(Z, apart.ALT, apart.SHIFT)
    p.that("and is taken back", t.until(lambda: where(t).get("decisions") == 2 and rows_of(p) == stood), (where(t), rows_of(p)))
    time.sleep(0.4)
    press(t, "Back into the first window")
    p.that("a press on `Back into the first window` brings it back", t.until(lambda: where(t)["decisions"] == 0 and not t.shows()["windows"]), where(t))
    t.key(apart.ESCAPE)
    t.type("goes on")
    p.that("and the terminal goes on", t.until(lambda: t.shows()["line"] == "goes on"), (t.shows()["line"], t.shows()["at"], t.shows()["keys_in"], face.words(t, "decisions")[:200]))


def hand(p):
    t = begin(p)
    take_out(t)
    t.until(lambda: OUT in t.windows())
    w, box = t.windows()[OUT]
    rim = [window(t)["box"][0] - box[0], window(t)["box"][1] - box[1]]
    x, y, r, b = box
    # Pulled at its left edge to five pixels from the screen's: Windows asks where it is to be, and the hand has it there.
    t.tell_window(w, 0x231)
    got = t.tell_window(w, 0x214, 1, (1925 - rim[0], y, r, b))
    p.that("an edge that comes near a screen's rests there", got[0] + rim[0] == 1920 and got[2] == r, (got, rim))
    got = t.tell_window(w, 0x214, 1, (1980 - rim[0], y, r, b))
    p.that("and one that is not near stays with the hand", got[0] + rim[0] == 1980, (got, rim))
    t.tell_window(w, 0x232)
    before = rows_of(p)
    t.put_window(w, 1920 + 256 - rim[0], 137 - rim[1], 1280, 684)
    p.that("where a hand leaves it is kept, in hundredths of the screen", t.until(lambda: rows_of(p) != before and "at=10,10" in rows_of(p)[0], 5), rows_of(p))
    t.put_window(w, 100 - rim[0], 100 - rim[1], 900, 600)
    p.that("also on another screen, whose size of letters it takes on", t.until(lambda: "screen=2" in rows_of(p)[0] and "monitor=DEL40F4-1" in rows_of(p)[0] and window(t)["letters"] == 16, 5), (rows_of(p), window(t)))


def again(p):
    p.write("settings.json", json.dumps({"name": "joshua", "prose_to": "vision", "hotkey": own.hotkey()}))
    face.outbox(p, [face.asks(7, "Boxed or native?", ["boxed", "native"])])
    t = p.t.start()
    try:
        p.that("a session is started", t.until(lambda: "No session is up here" in t.said()) and t.enter("start", "start: done", 30) and t.until(t.let_in, 15), t.said()[-300:])
        screens(p, FIRST, LARGE, UPRIGHT)
        goes_on(p, t)
    finally:
        if not t.running():
            t.start()
        t.enter("stop", "stop: done", 20)


def goes_on(p, t):
    take_out(t)
    t.key(F11)
    t.until(lambda: window(t)["full"])
    t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "you")
    t.enter("restart now")
    p.that("`restart` opens the terminal anew", t.became_another(40) and t.until(t.let_in, 15), t.said()[-300:])
    p.that("with the window where it was, over all of its screen", t.until(lambda: window(t).get("box") == [1920, 0, 2560, 1440] and window(t)["full"] and "Boxed or native?" in face.words(t, "decisions"), 15), (window(t), where(t)))
    p.that("and the keys are at the line", t.shows()["at"] == "you" and t.shows()["keys_in"] == 0, t.shows()["at"])
    t.type("quit")
    t.until(lambda: "quit" in t.row())
    t.key(apart.ENTER)
    p.that("`quit` closes all of them", until(lambda: not t.running(), 10), t.windows() if t.running() else "")


def rest(p):
    t = begin(p)
    take_out(t)
    t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["keys_in"] == 0)
    p.that("a third window", take_out(t, "agents"), where(t))
    t.key(apart.ESCAPE)
    p.that("with three windows it comes to rest", t.until(lambda: t.shows()["rests"], 15), t.shows()["rests"])
    time.sleep(2)
    drawn = [w["shown"] for w in t.shows()["windows"].values()]
    a, spent = time.monotonic(), own.spent(t.process) if hasattr(own, "spent") else None
    time.sleep(8)
    p.that("where nothing happens nothing is drawn, but for the times beside things", all(w["shown"] - d <= 1 for w, d in zip(t.shows()["windows"].values(), drawn)), (drawn, t.shows()["windows"]))
    if spent is not None:
        part = (own.spent(t.process) - spent) / (time.monotonic() - a) * 100
        p.that("and it costs next to nothing", part < 1.5, "%.2f %% of a core" % part)
    face.outbox(p, [face.asks(9, "Are you there?", ["yes"])])
    p.that("what comes in while all of them rest is there at once", t.until(lambda: "Are you there?" in face.words(t, "decisions"), 2.5), face.words(t, "decisions"))


def themed(p):
    """A window of its own looks as the first one does, whatever that is made to look like."""
    t = begin(p)
    take_out(t)
    t.key(apart.ESCAPE)
    same = lambda: (window(t)["ground"], window(t)["panel"]) == (t.shows()["looks"]["ground"], t.shows()["looks"]["panel"])  # noqa: E731
    p.that("it has the colours of the first", t.until(lambda: t.shows()["at"] == "you") and same(), (window(t), t.shows()["looks"]))
    dark = window(t)["panel"]
    t.enter("theme ember", "This is ember")
    p.that("another theme is on it at once", t.until(lambda: window(t)["panel"] != dark and same()), (window(t), t.shows()["looks"]))
    t.enter("theme new mine", "Your theme is made")
    at = os.path.join(p.data, "themes", "mine.theme")
    made = open(at, encoding="utf-8").read()
    t.hotkey() if not t.shown() else None  # over a whole screen the terminal goes out of the editor's way
    with open(at, "w", encoding="utf-8") as f:
        f.write(re.sub("(?m)^panel: .*$", "panel: #102030", made))
    p.that("and what is saved in one's own", t.until(lambda: window(t)["panel"] == "#102030" and same()), (window(t), t.shows()["looks"]))
    t.key(face.digit(5), apart.ALT)
    t.until(lambda: t.shows()["at"] == "decisions" and t.shows()["keys_in"] == 2)
    time.sleep(0.4)
    t.key(F1)
    t.until(lambda: t.shows()["card"])
    t.send(1, "so")
    t.key(ENTER)
    t.until(lambda: not t.shows()["card"])
    rows = [json.loads(r) for r in open(os.path.join(p.data, "terminal", "otherwise", "otherwise.jsonl"), encoding="utf-8").read().splitlines()]
    points, n = face.pixels(rows[-1]["picture"])
    colour = lambda x, y: "#%02x%02x%02x" % tuple(points[y][x * n:x * n + 3])  # noqa: E731
    looks, wide, tall = t.shows()["looks"], len(points[0]) // n, len(points)
    p.that("its place stands on a surface of its own there too, with its title where the keys are", colour(2, tall // 2) == looks["ground"] and colour(wide - 40, tall // 2) == looks["panel"] and looks["chosen"] in {colour(wide // 2, y) for y in range(8, 60)},
           (colour(2, tall // 2), colour(wide - 40, tall // 2), looks))


COVER = """
import ctypes as C, ctypes.wintypes as W
u = C.WinDLL('user32'); u.CreateWindowExW.restype = W.HWND
u.CreateWindowExW(0x08000088, 'STATIC', 'something over it', 0x90000000, -2000, -2000, 9000, 9000, None, None, None, None)
m = W.MSG()
while u.GetMessageW(C.byref(m), None, 0, 0) > 0: u.DispatchMessageW(C.byref(m))
"""


def called(p):
    """The key that brings the terminal up and puts it away. On this desktop no window ever has the keyboard: it is always somewhere else."""
    t = p.t
    t.start()
    p.that("it is up", t.until(t.let_in) and t.until(t.shown), t.window())
    time.sleep(0.5)

    def once(up):
        """One press: how long it took, or None when it did not come to that."""
        began = time.monotonic()
        t.hotkey()
        return time.monotonic() - began if own.until(lambda: t.shown() == up, 4, 0.005) else None

    def stays(up, seconds=1.0):
        return own.until(lambda: t.shown() == up, 4, 0.01) and not own.until(lambda: t.shown() != up, seconds, 0.01)

    took = []
    for up in (False, True) * 6:
        if None not in took:
            took.append(once(up))
            time.sleep(0.4)
    p.that("one press puts away what one sees, wherever the keyboard is, and one brings it back, six times over", None not in took, took)
    if None in took:
        return  # all that follows begins with a key that does this
    print("to put away: %s ms; to bring up: %s ms" % tuple(" ".join("%.0f" % (1000 * x) for x in sorted(took[i::2])) for i in (0, 1)))

    # The program stands still, as on a PC that is too busy for it, and the key is pressed again and again.
    nt = apart.C.WinDLL("ntdll")
    for up in (False, True):
        for times in (2, 5):
            nt.NtSuspendProcess(apart.W.HANDLE(t.process))
            for _ in range(times):
                t.hotkey()
                time.sleep(0.12)
            nt.NtResumeProcess(apart.W.HANDLE(t.process))
            p.that("pressed %d times while it stood still, it %s once and stays so" % (times, "comes up" if up else "goes away"), stays(up), t.window())
            time.sleep(0.4)
            if t.shown() == up:
                once(not up)
                time.sleep(0.4)
        if t.shown() != up:
            once(up)
            time.sleep(0.4)

    # What lies under another program's window is not seen: there the key brings it to the front.
    over = lambda: t.desktop.there.submit(lambda: apart.C.WinDLL("user32").WindowFromPoint(apart.W.POINT(400, 100))).result()  # noqa: E731
    p.that("(nothing lies over it)", t.shown() and over() == t.window()[0], (over(), t.window()))
    cover, _, _ = t.desktop.start([sys.executable, "-c", COVER])
    try:
        p.that("(now something does)", t.until(lambda: over() not in (0, t.window()[0])), (over(), t.window()))
        t.hotkey()
        p.that("under another program's window it comes to the front, and does not go away", t.until(lambda: over() == t.window()[0]) and stays(True), (over(), t.window()))
        time.sleep(0.4)
        p.that("and goes away by the next press", once(False) is not None, t.window())
    finally:
        apart.k.TerminateProcess(apart.W.HANDLE(cover), 0)


PARTS = {"called": (called, {}), "here": (here, {}), "back": (back, {}), "out": (out, {}), "screens": (screens_, {}), "keys": (keys, {}), "hand": (hand, {}), "again": (again, {"up": False}), "themed": (themed, {}), "rest": (rest, {})}

if __name__ == "__main__":
    sys.exit(own.tried(Part, PARTS))
