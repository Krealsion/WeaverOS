"""bar: what each place has at the right end of its title, as a window has it (settings, minimise, maximise, close), and the bar at the
foot with what is minimised and what is open in a window. For terminal/title, bar, bar_view. On a desktop that is not shown (apart.py)."""
CHECK = {"seconds": 60, "needs": ["desk"], "parts": {"signs": {}, "narrow": {}, "bar": {}, "half": {}, "you": {"needs": ["desk", "windows"]}, "windows": {"needs": ["desk", "windows"]}, "again": {"needs": ["desk", "windows"]}, "app": {"needs": ["desk", "linux"]}}}

import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import face  # noqa: E402
import windows as wins  # noqa: E402
from face import digit, what, words  # noqa: E402
from panels import F2, F4, F11, USUAL, Z, box, drag, file_of, holding, inside, middle, line, mouse, rows, settled, write_face  # noqa: E402,F401
from terminal import LIB, PIECE, Part, apart, letters  # noqa: E402
from trial import PROGRAM, own, system, until  # noqa: E402,F401

M, O, W, F3 = 16, 18, 26, 60  # noqa: E741
EDGE = 28


def place(t, kind):
    return next((x for x in t.shows()["places"] if x["what"] == kind), None)


def sign(t, kind, name):
    """Where it is to be seen now: its middle and how large it is, or nothing."""
    return next((s[1:] for s in (place(t, kind) or {"signs": []})["signs"] if s[0] == name), None)


def press(t, kind, name):
    b = box(t, kind)
    for _ in range(50):  # one that just came back is on its way still, and a hand presses where it comes to rest
        was, b = b, time.sleep(0.12) or box(t, kind)
        if b == was:
            break
    if not sign(t, kind, name):  # in a narrow title they come as the mouse does
        mouse(t, int(b[0] + b[2] // 2), int(b[1] + 9))
    at = t.until(lambda: sign(t, kind, name)) and sign(t, kind, name)
    if at:
        t.click(*at[:2])
    return bool(at)


def seen(t):
    """What is to be seen, in the order in which one reads."""
    return [x["what"] for x in t.shows()["places"] if not x["minimised"]]


def bar(t):
    return [("%s %s" % (x["mark"], x["name"]), x["down"]) for x in t.shows()["desk_bar"]]


def item(t, name):
    return next((x for x in t.shows()["desk_bar"] if x["name"] == name), None)


def click_bar(t, name):
    at = t.until(lambda: item(t, name)) and item(t, name)
    if at:
        t.click(at["x"], at["y"])
    return bool(at)


def fills(t):
    """No room is lost and nothing lies over another, of what is to be seen."""
    s = t.shows()
    all_ = [x["box"] for x in s["places"] if not x["minimised"]]
    over = any(a is not b and min(a[0] + a[2], b[0] + b[2]) - max(a[0], b[0]) > 0.5 and min(a[1] + a[3], b[1] + b[3]) - max(a[1], b[1]) > 0.5 for a in all_ for b in all_)
    foot = s["bar_top"]
    return not over and max(b[0] + b[2] for b in all_) >= s["wide"] - EDGE and foot - EDGE <= max(b[1] + b[3] for b in all_) <= foot + 1


def whole(p, rows_=USUAL):
    write_face(p, rows_, full=True)
    t = p.begin()
    t.type("half a line")
    if not t.shows()["full"]:
        t.key(F11)
    t.until(lambda: t.shows()["full"] and len(what(t)) == rows_.count("\n") - rows_.count("split"))
    time.sleep(0.3)
    return t


def sizes(t):
    """1920 by 1080 and 2560 by 1440, in rows and with buttons."""
    for size in ((1920, 1080), (2560, 1440)) if system.WINDOWS else ((0, 0),):
        for look in ("rows", "buttons"):
            if t.shows()["buttons"] != (look == "buttons"):
                t.key(F2)
            t.resize(*size) if size[0] else None
            t.until(lambda: t.shows()["buttons"] == (look == "buttons") and (not size[0] or t.shows()["wide"] == size[0]))  # noqa: B023
            time.sleep(0.3)
            yield "%d by %d, in %s: " % (*size, look)


def signs(p):
    """Each of the four, by the mouse and by its key, and the title is dragged as before."""
    t = whole(p)
    four, two = ["Settings", "Minimise", "Maximise", "Close"], ["Settings", "Maximise"]
    for name in sizes(t):
        mouse(t, 5, 5)
        p.that(name + "each place has the four, and the one where one types two", t.until(lambda: all([s[0] for s in x["signs"]] == (two if x["what"] == "you" else four) for x in t.shows()["places"])), [(x["what"], [s[0] for s in x["signs"]]) for x in t.shows()["places"]])  # noqa: E501
        s, b = sign(t, "letters", "Close"), box(t, "letters")
        p.that("  large enough to hit, at the right end", s[2] >= 24 and s[3] >= 22 and abs(s[0] + s[2] / 2 - b[0] - b[2]) <= 2 and s[1] - s[3] / 2 >= b[1] - 1, (s, b))
        press(t, "letters", "Settings")
        p.that("  settings: its options stand there, and the keys are in it", t.until(lambda: "Letters: options" in words(t, "letters") and t.shows()["at"] == "letters"), words(t, "letters")[:200])
        press(t, "letters", "Settings")
        p.that("  and once more: they are gone", t.until(lambda: "Letters: options" not in words(t, "letters")), words(t, "letters")[:100])
        press(t, "agents", "Maximise")
        p.that("  maximise: over the whole desk", t.until(lambda: t.shows()["alone"] == "agents"), t.shows()["alone"])
        press(t, "agents", "Maximise")
        p.that("  and back", t.until(lambda: not t.shows()["alone"]), t.shows()["alone"])
        press(t, "status", "Close")
        p.that("  close: what was beside it has the room", t.until(lambda: "status" not in what(t)) and t.until(lambda: fills(t)) and t.shows()["at"] == "you", what(t))
        t.key(Z, apart.ALT, apart.SHIFT)
        p.that("  and one step has it back", t.until(lambda: seen(t) == ["decisions", "letters", "you", "agents", "status"]) and until(lambda: rows(p) == USUAL.strip(), 5), rows(p))
        press(t, "agents", "Minimise")
        p.that("  minimise: into the bar", t.until(lambda: bar(t) == [("Alt+4 Agents", True)] and "agents" not in seen(t)) and t.until(lambda: fills(t)), (bar(t), seen(t)))
        click_bar(t, "Agents")
        p.that("  and a click there brings it back, with the keys", t.until(lambda: not bar(t) and "agents" in seen(t) and t.shows()["at"] == "agents") and until(lambda: rows(p) == USUAL.strip(), 5), (bar(t), t.shows()["at"], rows(p)))
        s, a = settled(t, "letters") and sign(t, "letters", "Settings"), box(t, "letters")
        drag(t, (int(s[0] - s[2] / 2 - 12), int(s[1])), inside(t, "status"))
        p.that("  the title is dragged right up to them", t.until(lambda: seen(t) == ["decisions", "status", "you", "agents", "letters"]), (seen(t), a, s))
        for _ in range(3):
            t.key(Z, apart.ALT, apart.SHIFT)
        t.until(lambda: rows(p) == USUAL.strip())
        t.key(apart.ESCAPE) if t.shows()["at"] != "you" else None
        t.until(lambda: t.shows()["at"] == "you")
    # the same by keys, in a place that has them
    t.key(digit(2), apart.ALT)
    t.until(lambda: t.shows()["at"] == "letters")
    t.key(O, apart.ALT, apart.SHIFT)
    p.that("by its key: settings", t.until(lambda: "Letters: options" in words(t, "letters")), words(t, "letters")[:100])
    t.key(O, apart.ALT, apart.SHIFT)
    t.until(lambda: "Letters: options" not in words(t, "letters"))
    t.key(M, apart.ALT, apart.SHIFT)
    p.that("minimise", t.until(lambda: bar(t) == [("Alt+2 Letters", True)] and t.shows()["at"] == "you"), (bar(t), t.shows()["at"]))
    p.that("the line is as it was", t.shows()["line"] == "half a line", t.shows()["line"])
    p.that("and `keys` has each with its key", (t.clear(), t.enter("keys", "Alt+Shift+M"))[1] and all(x in t.said() for x in ("Alt+Shift+O", "minimise", "Alt+Enter")), t.said()[-500:])


def narrow(p):
    """Where a place is narrow its name goes before the signs, until the mouse is over the title."""
    t = whole(p, "split across 8\n  decisions\n  split across 88\n    you\n    letters\n")
    t.resize(1500, 900) if system.WINDOWS else None
    time.sleep(0.4)
    mouse(t, 700, 500)
    p.that("in a narrow place they are not over its name", t.until(lambda: place(t, "decisions")["signs"] == []), place(t, "decisions")["signs"])
    b = settled(t, "decisions")
    mouse(t, int(b[0] + 30), int(b[1] + 12))
    names = lambda: [s[0] for s in place(t, "decisions")["signs"]]  # noqa: E731
    p.that("and are there with the mouse over the title, as many as have room, the last ones first", t.until(lambda: names() and names() == ["Settings", "Minimise", "Maximise", "Close"][-len(names()):] and len(names()) >= 3 and 4 * 24 + 4 > b[2] - 24 * len(names())), (names(), b))
    drag(t, (int(b[0] + 20), int(b[1] + 12)), inside(t, "letters"))
    p.that("in the title's first row", all(abs(s[2] - b[1] - s[4] / 2) <= 1 and s[4] < 32 for s in place(t, "decisions")["signs"]), (place(t, "decisions")["signs"], b)) if place(t, "decisions")["signs"] else None
    p.that("which is dragged all the same", t.until(lambda: seen(t) == ["letters", "you", "decisions"]), seen(t))


def bar_(p):
    """What is minimised: its room, its number, the file, and where it comes back to."""
    t = whole(p)
    for kind in ("letters", "status", "decisions"):
        press(t, kind, "Minimise")
        t.until(lambda: kind not in seen(t))  # noqa: B023
    p.that("three are down, and each has its number still, in the order of the desk", t.until(lambda: bar(t) == [("Alt+1 Decisions", True), ("Alt+2 Letters", True), ("Alt+5 Status", True)]), bar(t))
    p.that("those that are left have all of the room", t.until(lambda: seen(t) == ["you", "agents"] and fills(t)), [(x["what"], x["box"]) for x in t.shows()["places"]])
    p.that("nothing of them is drawn anywhere", all(x["box"][1] > t.shows()["tall"] for x in t.shows()["places"] if x["minimised"]), [(x["what"], x["box"]) for x in t.shows()["places"]])
    p.that("and the file says so", until(lambda: rows(p).count("minimised=yes") == 3 and "letters  minimised=yes" in rows(p), 5), rows(p))
    drag(t, middle(line(t, "You and Agents")), (400, 500), free=True)
    t.until(lambda: "minimised" in rows(p))
    t.key(digit(2), apart.ALT)
    p.that("Alt and its number brings it back to where it was, though a line was moved meanwhile", t.until(lambda: seen(t) == ["letters", "you", "agents"] and t.shows()["at"] == "letters") and t.until(lambda: fills(t) and box(t, "letters")[1] < box(t, "you")[1] and box(t, "letters")[0] == box(t, "you")[0]), [(x["what"], x["box"]) for x in t.shows()["places"]])  # noqa: E501
    p.that("and the others keep their numbers", bar(t) == [("Alt+1 Decisions", True), ("Alt+5 Status", True)], bar(t))
    t.key(Z, apart.ALT, apart.SHIFT)
    p.that("that is a step of undo, and so is each", t.until(lambda: seen(t) == ["you", "agents"] and t.shows()["at"] == "you") and t.shows()["forth"] == "Letters back from the bar", (seen(t), t.shows()["at"], t.shows()["forth"]))
    for _ in range(4):
        t.key(Z, apart.ALT, apart.SHIFT)
    p.that("until all of it stands as it did", t.until(lambda: rows(p) == USUAL.strip() and not bar(t)) and t.until(lambda: fills(t)), (rows(p), bar(t)))
    lowest = lambda: max(x["box"][1] + x["box"][3] for x in t.shows()["places"] if not x["minimised"])  # noqa: E731
    p.that("with nothing in it the bar is there all the same", not t.shows()["desk_bar"] and t.shows()["tall"] - 60 < t.shows()["bar_top"] < t.shows()["tall"] - 20, (t.shows()["bar_top"], t.shows()["tall"]))
    before, top = lowest(), t.shows()["bar_top"]
    press(t, "status", "Minimise")
    p.that("and no place moves up or down as the first thing comes into it", t.until(lambda: len(bar(t)) == 1) and (time.sleep(0.4), lowest(), t.shows()["bar_top"])[1:] == (before, top), (lowest(), before, t.shows()["bar_top"], top))
    click_bar(t, "Status")
    t.until(lambda: not bar(t))
    t.click(t.shows()["wide"] - 14 - 18, t.shows()["bar_top"] + 20)
    p.that("a click on its + has the row from which a place is dragged in", t.until(lambda: t.shows()["editing"]), t.shows()["editing"])
    t.click(t.shows()["wide"] - 14 - 18, t.shows()["bar_top"] + 20)
    p.that("and another ends that", t.until(lambda: not t.shows()["editing"]), t.shows()["editing"])
    t.key(apart.ESCAPE)
    for kind in ("letters", "agents"):
        press(t, kind, "Minimise")
        t.until(lambda: kind not in seen(t))  # noqa: B023
    press(t, "status", "Maximise")
    p.that("the bar stays with one over the whole desk", t.until(lambda: t.shows()["alone"] == "status") and len(bar(t)) == 2, (t.shows()["alone"], bar(t)))
    click_bar(t, "Letters")
    p.that("and what comes back is in sight", t.until(lambda: not t.shows()["alone"] and t.shows()["at"] == "letters"), (t.shows()["alone"], t.shows()["at"]))
    t.key(apart.ESCAPE)
    time.sleep(1.1)
    write_face(p, "split across 30\n  decisions  minimised=yes\n  split down 50\n    letters  minimised=never\n    you  minimised=yes\n", full=True)
    p.that("somebody writes it into the file: it counts, and what cannot be is said", t.until(lambda: bar(t) == [("Alt+1 Decisions", True)] and seen(t) == ["letters", "you"]) and "`minimised` is yes or no" in t.said() and "`you` has no option `minimised`" in t.said(), (bar(t), seen(t), t.said()[-400:]))  # noqa: E501
    t.key(F11)
    t.until(lambda: not t.shows()["full"])
    p.that("the strip has its own, and none of that", t.until(lambda: not bar(t) and seen(t) == ["you"] and place(t, "you")["signs"] == []), (bar(t), place(t, "you")["signs"]))
    p.that("through all of it the line is as it was", t.shows()["line"] == "half a line", t.shows()["line"])


def half(p):
    """Nothing of what is half written is lost by any of the four."""
    face.outbox(p, [face.asks(7, "Boxed or native?", ["boxed", "native"]), face.asks(8, "Larger letters?", ["yes", "no"])])
    t = whole(p)
    t.until(lambda: "Boxed or native?" in words(t, "decisions"))
    t.key(digit(1), apart.ALT)
    t.until(lambda: t.shows()["at"] == "decisions")
    time.sleep(0.6)
    t.send(1, "i"), time.sleep(0.3), t.send(1, "half a tho")
    has = lambda: "[i] half a tho" in words(t, "decisions")  # noqa: E731
    p.that("half a thought in Decisions", t.until(has), words(t, "decisions")[:300])
    press(t, "decisions", "Minimise")
    t.until(lambda: "decisions" not in seen(t))
    p.that("minimised, the bar says how many are open", t.until(lambda: item(t, "Decisions") and item(t, "Decisions")["count"].startswith(("1 of", "2 "))), item(t, "Decisions"))
    t.send(1, "xy")
    p.that("and what is typed then stands on the line", t.until(lambda: t.shows()["line"] == "half a linexy"), t.shows()["line"])
    at = item(t, "Decisions")
    mouse(t, at["x"], at["y"]), mouse(t, at["x"], at["y"], 1)
    face.outbox(p, [face.asks(7, "Boxed or native?", ["boxed", "native"]), face.asks(8, "Larger letters?", ["yes", "no"]), face.asks(9, "One more?", ["yes", "no"])])
    time.sleep(2.5)  # another question came while the mouse was down on it
    mouse(t, at["x"], at["y"], 0)
    p.that("a press on it counts, though the bar was to be another meanwhile", t.until(lambda: "decisions" in seen(t)), t.shows()["desk_bar"])
    p.that("back, it is there still", t.until(lambda: t.shows()["at"] == "decisions" and has()), words(t, "decisions")[:300])
    for name in ("Settings", "Settings", "Maximise", "Maximise"):
        press(t, "decisions", name), time.sleep(0.3)
    p.that("so it is after the options and over the whole desk", t.until(has), words(t, "decisions")[:300])
    press(t, "decisions", "Close")
    t.until(lambda: "decisions" not in what(t))
    t.key(Z, apart.ALT, apart.SHIFT)
    p.that("and after closing it and having it back", t.until(lambda: "decisions" in what(t) and has()), words(t, "decisions")[:300])
    p.that("nobody was sent any of it", "half a tho" not in letters(p), letters(p)[-200:])


def you(p):
    """The place where one types: settings and maximise, and no way out of sight."""
    t = whole(p)
    press(t, "you", "Maximise")
    p.that("maximise is for it as well", t.until(lambda: t.shows()["alone"] == "you"), t.shows()["alone"])
    press(t, "you", "Maximise")
    t.until(lambda: not t.shows()["alone"])
    press(t, "you", "Settings")
    p.that("its settings are the terminal's, and it says where one sets them", t.until(lambda: "`config open` opens the file" in t.said() and "letters" in t.said()) and t.shows()["line"] == "half a line", t.said()[-300:])
    was = rows(p)
    t.key(M, apart.ALT, apart.SHIFT)
    p.that("its key does nothing there, and says why", t.until(lambda: "stays in sight" in t.shows()["notice"]) and rows(p) == was, t.shows()["notice"])
    t.key(W, apart.ALT, apart.SHIFT)
    p.that("nor does the one that closes", own.stays(lambda: "you" in seen(t), 0.3), seen(t))
    for kind in ("decisions", "letters", "agents", "status"):
        press(t, kind, "Minimise")
        t.until(lambda: kind not in seen(t))  # noqa: B023
    p.that("with all others down it has the whole desk", t.until(lambda: seen(t) == ["you"] and fills(t)) and len(bar(t)) == 4, (seen(t), bar(t)))
    drag(t, (int(box(t, "you")[0] + 100), int(box(t, "you")[1] + 12)), (900, 500))
    p.that("its title moves it nowhere", seen(t) == ["you"] and rows(p).count("minimised=yes") == 4, seen(t))
    t.clear()
    t.enter("run cmd /k prompt $G" if system.WINDOWS else "run sh")
    p.that("a program stands under its title, above the bar", t.until(lambda: t.shows()["front"] and t.shows()["screen"].strip(), 12) and len(bar(t)) == 4, t.shows()["front"])
    t.key(digit(1), apart.ALT)
    p.that("and Alt with a number brings one back beside it", t.until(lambda: seen(t) == ["decisions", "you"] and t.shows()["at"] == "decisions"), seen(t))
    t.key(M, apart.ALT, apart.SHIFT)
    p.that("minimised, the keys are the program's again", t.until(lambda: seen(t) == ["you"]) and (t.send(1, "echo ab"), t.until(lambda: "echo ab" in t.shows()["screen"]))[1], t.shows()["screen"][-100:])


def windows(p):
    """A widget in a window of its own is in the bar while it is open, and goes into it and out of it."""
    t = wins.begin(p)
    wins.take_out(t)
    t.until(lambda: wins.window(t))
    p.that("it stands in the bar, and is marked as the one in front", t.until(lambda: [(x["name"], x["down"], x["front"]) for x in t.shows()["desk_bar"]] == [("Decisions", False, True)]), t.shows()["desk_bar"])
    stood = wins.window(t)["box"]
    t.send(4, "0")
    t.key(apart.ESCAPE)
    p.that("with the keys in the first it is not in front", t.until(lambda: t.shows()["keys_in"] == 0 and not item(t, "Decisions")["front"]), t.shows()["desk_bar"])
    time.sleep(0.6)
    click_bar(t, "Decisions")
    p.that("a click brings it forward, and the keys are there", t.until(lambda: t.shows()["keys_in"] == 2 and item(t, "Decisions")["front"]), (t.shows()["keys_in"], t.shows()["desk_bar"]))
    t.send(4, str(wins.window(t)["id"]))
    s = t.until(lambda: sign(t, "decisions", "Minimise")) and sign(t, "decisions", "Minimise")
    p.that("it has the same four at its title", len(place(t, "decisions")["signs"]) == 4, place(t, "decisions")["signs"])
    t.click(*s[:2])
    t.send(4, "0")
    p.that("minimised, its window is gone, and it is in the bar", t.until(lambda: not t.shows()["windows"] and item(t, "Decisions") and item(t, "Decisions")["down"]) and "minimised=yes" in wins.file(p) and "window=2" in wins.file(p), (t.shows()["windows"], t.shows()["desk_bar"]))
    p.that("nothing of it stands in the first window", "decisions" not in seen(t) and t.until(lambda: fills(t)), seen(t))
    click_bar(t, "Decisions")
    p.that("a click there, and it is in its window again, where that stood", t.until(lambda: wins.window(t) and wins.window(t)["box"] == stood and wins.where(t)["decisions"] == 2), (wins.window(t), stood))
    t.send(4, str(wins.window(t)["id"]))
    t.until(lambda: sign(t, "decisions", "Maximise"))
    t.click(*sign(t, "decisions", "Maximise")[:2])
    p.that("maximise is over all of its screen", t.until(lambda: wins.window(t)["full"]), wins.window(t))
    t.click(*sign(t, "decisions", "Maximise")[:2])
    p.that("and back", t.until(lambda: not wins.window(t)["full"] and wins.window(t)["box"] == stood), wins.window(t))
    t.send(4, "0")
    t.until(lambda: not item(t, "Decisions")["front"])
    time.sleep(0.6)
    click_bar(t, "Decisions")
    p.that("a click brings it forward however long it has been behind", t.until(lambda: item(t, "Decisions")["front"]), t.shows()["desk_bar"])
    time.sleep(0.6)
    at = item(t, "Decisions")
    t.send(4, "0")  # as on a desktop, where the press itself takes the keyboard into the first window
    t.click(at["x"], at["y"])
    p.that("and one on the one in front puts it down", t.until(lambda: item(t, "Decisions")["down"]), t.shows()["desk_bar"])
    t.key(Z, apart.ALT, apart.SHIFT)
    p.that("which is taken back as well", t.until(lambda: wins.window(t) and not item(t, "Decisions")["down"]), t.shows()["desk_bar"])


def again(p):
    """What is minimised is so after `restart`."""
    p.write("settings.json", json.dumps({"name": "joshua", "prose_to": "vision", "hotkey": own.hotkey()}))
    write_face(p, USUAL, full=True)
    t = p.t.start()
    t.until(lambda: "No session is up here" in t.said()) and t.enter("start", "start: done", 30) and t.until(t.let_in, 15)
    t.key(F11)
    t.until(lambda: len(what(t)) == 5)
    press(t, "letters", "Minimise")
    t.until(lambda: bar(t))
    t.type("restart")
    t.key(apart.ENTER)
    p.that("another terminal is there in this one's place", t.became_another(), t.said()[-300:])
    p.that("and what was minimised is so there", t.until(lambda: t.shows()["full"] and bar(t) == [("Alt+2 Letters", True)] and seen(t) == ["decisions", "you", "agents", "status"], 15), (bar(t), seen(t)))
    click_bar(t, "Letters")
    p.that("and comes back to where it was", t.until(lambda: seen(t) == ["decisions", "letters", "you", "agents", "status"]) and until(lambda: rows(p) == USUAL.strip(), 5), (seen(t), rows(p)))


def app(p):
    """An application's window in the bar on Linux. On Windows `below` has that, with which lies over which."""
    with open(os.path.join(p.home, "said.txt"), "wb") as said:
        p.s.proc = subprocess.Popen([PROGRAM, "--home", p.home, "--developer"], env={**p.desktop.display.env, "WEAVEROS_SET_SOUND": "no", "SDL_AUDIO_DRIVER": "dummy"}, stdout=said, stderr=said)
    until(lambda: os.path.exists(os.path.join(p.home, "door.json")), 20)
    t = p.begin()
    t.key(F11)
    t.until(lambda: t.shows()["full"])
    t.enter("load one %s" % p.s.lib(PIECE, "one" + LIB), sees="'one' is loaded")
    name = "check-piece"
    p.that("it stands in the bar", t.until(lambda: item(t, name) and not item(t, name)["down"]), t.shows()["desk_bar"])
    p.s.guest("drive", "one", "put-away", who="joshua")  # the application has the keys
    p.that("put away it is down", t.until(lambda: item(t, name)["down"]), t.shows()["desk_bar"])
    click_bar(t, name)
    p.that("and a click brings it back", t.until(lambda: not item(t, name)["down"]), t.shows()["desk_bar"])
    p.s.guest("unload", "one", who="joshua")
    p.that("closed, it is not in it any more", t.until(lambda: not item(t, name)), t.shows()["desk_bar"])


PARTS = {"signs": (signs, {}), "narrow": (narrow, {}), "bar": (bar_, {}), "half": (half, {}), "you": (you, {}), "windows": (windows, {}), "again": (again, {"up": False}), "app": (app, {"up": False})}

if __name__ == "__main__":
    sys.exit(own.tried(Part, PARTS))
