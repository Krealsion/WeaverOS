"""face: the terminal's own window as a person arranges it: its keys, the whole screen, the places it is split into, and what
stands in them. For terminal/actions, arrangement, places and widgets. On a desktop that is not shown (apart.py)."""
CHECK = {"seconds": 60, "needs": ["desk"], "parts": {"keys": {}, "narrow": {"needs": ["desk", "windows"]}, "full": {"needs": ["desk", "windows"]}, "places": {}, "decisions": {}, "talk": {}, "stands": {}, "back": {}, "again": {}, "sentence": {}, "unsent": {},
                                                      "rows": {}, "faces": {}, "anew": {}, "otherwise": {"needs": ["desk", "windows"]}, "looks": {}}}

import json
import os
import re
import sys
import time
import zlib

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
    p.that("which does it, and the one before does not", (t.key(apart.E, apart.CTRL), own.stays(lambda: not t.shows()["whole"], 0.3), t.key(F9), t.until(lambda: t.shows()["whole"]))[1::2] == (True, True), t.shows()["whole"])
    t.clear()
    os.remove(os.path.join(p.data, "terminal", "keys.txt"))
    p.that("without the file all is as it was", t.until(lambda: tall() == "Ctrl+E"), t.shows()["marks"])
    if system.WINDOWS:  # where a step took long, all that was pressed meanwhile lies in the next one
        t.key(68), t.key(60)
        p.that("two keys of the window in one step each do their work", t.until(lambda: t.shows()["full"] and t.shows()["at"] == "help"), (t.shows()["full"], t.shows()["at"]))
        t.key(60)
        came = 0
        for i in range(8):
            t.key(digit(1), apart.ALT)
            t.until(lambda: t.shows()["at"] == "decisions")
            t.send(2, "41 1 0 0"), t.send(1, "word%d" % i), t.send(2, "41 0 0 0")
            came += t.until(lambda: t.shows()["line"].endswith("word%d" % i), 2)  # noqa: B023
        p.that("Escape, and words right after it: they stand on the line", came == 8, (came, t.shows()["line"]))


F11 = 68 if system.WINDOWS else "F11"


def screens():
    """What the system says of them, in the order in which the terminal counts them."""
    import ctypes
    import ctypes.wintypes as w
    all_, each = [], ctypes.WINFUNCTYPE(w.BOOL, w.HMONITOR, w.HDC, ctypes.POINTER(w.RECT), w.LPARAM)
    ctypes.windll.user32.EnumDisplayMonitors(None, None, each(lambda m, d, r, p: all_.append((r[0].left, r[0].top, r[0].right, r[0].bottom)) or True), 0)
    return sorted(all_)


def narrow(p):
    """The row at the top is one row, however little room there is: else all below it moves as a place gets the keys, and a click is lost."""
    outbox(p, [asks(7, "Boxed or native?", ["boxed", "native"]), asks(8, "Larger letters?", ["yes", "no"])])
    t = p.begin()
    t.until(lambda: t.shows()["full"] and "Boxed or native?" in words(t, "decisions"))
    tops = {}
    for buttons in (False, True):
        for wide in (1920, 1280, 1100, 900, 700):
            t.resize(wide, 900)
            t.until(lambda: t.shows()["wide"] == wide)  # noqa: B023
            for place in ("you", "decisions"):
                t.key(digit(1), apart.ALT) if place == "decisions" else t.key(apart.ESCAPE)
                t.until(lambda: t.shows()["at"] == place)  # noqa: B023
                time.sleep(0.15)
                tops[buttons, wide, place] = max(x["box"][1] for x in t.shows()["places"][:1])
        p.that("the places begin at the same height in a window of any width, whoever has the keys, with %s" % ("buttons" if buttons else "rows"), len({at for (b, *_), at in tops.items() if b == buttons}) == 1, tops)
        t.key(F2)
        t.until(lambda: t.shows()["buttons"] != buttons)  # noqa: B023
    t.key(apart.ESCAPE)
    t.resize(1920, 1080)
    t.until(lambda: t.shows()["wide"] == 1920 and t.shows()["at"] == "you")
    time.sleep(0.3)
    before = t.shows()["row_box"]
    t.type("drop garden")
    t.until(lambda: "takes garden out" in t.row())
    p.that("in the narrow place in the middle the row under the line has room for both halves, and nothing moves as one types", before[3] > 30 and t.shows()["row_box"] == before, (before, t.shows()["row_box"], t.row()))
    t.key(F11)
    t.until(lambda: not t.shows()["full"])
    time.sleep(0.3)
    p.that("in the wide strip one line has both", t.shows()["row_box"][3] < 30, t.shows()["row_box"])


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


if system.WINDOWS:
    F1, F2, F9, PLUS, MINUS, LEFT, RIGHT = 58, 59, 66, 46, 45, 80, 79
else:
    F1, F2, F9, PLUS, MINUS, LEFT, RIGHT = "F1", "F2", "F9", "equal", "minus", "Left", "Right"


def digit(n):
    return 29 + n if system.WINDOWS else str(n)


def what(t):
    return [x["what"] for x in t.shows()["places"]]


def words(t, kind):
    """All that stands in the first place of that kind."""
    return next((x["words"] for x in t.shows()["places"] if x["what"] == kind), "")


def click(t, kind, says):
    """One click in the first place of that kind, on what says this."""
    def spot():
        return next((s for x in t.shows()["places"] if x["what"] == kind for s in x["spots"] if says in s[0] and s[1] > 0), None)
    t.until(spot)  # it is known a step after it was made
    time.sleep(0.2)
    at = spot()
    if at:
        t.click(at[1], at[2])
    return bool(at)


def outbox(p, questions=(), agents=(), **more):
    """What an agent keeps of itself, named in the person's file."""
    box = os.path.join(p.data, "outbox")
    os.makedirs(box, exist_ok=True)
    for name, is_ in (("status.json", dict({"form": 1, "who": "vision", "agents": list(agents), "asks": []}, **more)), ("questions.json", {"next": 99, "all": list(questions)})):
        with open(os.path.join(box, name + ".new"), "w", encoding="utf-8") as f:
            json.dump(is_, f)
        os.replace(os.path.join(box, name + ".new"), os.path.join(box, name))
    with open(os.path.join(p.data, "config.txt"), "w", encoding="utf-8") as f:
        f.write("full_screen = yes\nscreen = main\noutbox = %s\nsound = no\n" % box)  # which reaches also a session that a keeper starts
    return box


def asks(n, ask, choices=(), **more):
    return dict({"n": n, "ask": ask, "why": "because of %d" % n, "kind": "choice" if choices else "open", "choices": list(choices), "would": choices[0] if choices else "", "asked": ["2026-12-24 0%d:00" % (n % 10)], "answer": "", "answered": "", "done": ""}, **more)


def places(p):
    t = p.begin()
    p.that("the strip has one place, and nothing new stands in it", what(t) == ["you"] and not t.shows()["full"], t.shows()["places"])
    t.type("half a line")
    t.key(PLUS, apart.ALT, apart.SHIFT)
    p.that("Alt+Shift+Plus splits it, and asks what is to stand there", t.until(lambda: what(t) == ["you", "choose"] and t.shows()["at"] == "choose") and "[a] Decisions" in words(t, "choose"), t.shows()["places"])
    t.send(1, "d")
    p.that("a letter puts it there", t.until(lambda: what(t) == ["you", "letters"]), what(t))
    p.that("and the line has none of that", t.shows()["line"] == "half a line", t.shows()["line"])
    wide = t.shows()["places"][0]["wide"]
    if not system.WINDOWS:  # the desktop of these checks (openbox) has Alt+Shift with an arrow for itself
        p.write("keys.txt", "line-right = F9\n")
        t.until(lambda: t.shows()["marks"]["line-right"] == "F9")
    for _ in range(3):
        t.key(RIGHT, apart.ALT, apart.SHIFT) if system.WINDOWS else t.key(F9)
    p.that("Alt+Shift+Right moves the line between them", t.until(lambda: t.shows()["places"][0]["wide"] >= wide + 10), t.shows()["places"][0])
    t.key(LEFT, apart.ALT)
    p.that("Alt+Left goes back to the line, where one types on", t.until(lambda: t.shows()["at"] == "you") and (t.send(1, " more"), t.until(lambda: t.shows()["line"] == "half a line more"))[1], t.shows()["line"])
    t.key(digit(2), apart.ALT)
    p.that("Alt+2 goes to the second", t.until(lambda: t.shows()["at"] == "letters"), t.shows()["at"])
    t.key(MINUS, apart.ALT, apart.SHIFT)
    t.until(lambda: "choose" in what(t))
    t.send(1, "f")
    file = os.path.join(p.data, "terminal", "faces", "strip.txt")
    p.that("it is written into a file as it is", t.until(lambda: what(t) == ["you", "letters", "status"]) and until(lambda: "split down 50\n    letters\n    status" in open(file, encoding="utf-8").read(), 5), open(file, encoding="utf-8").read())
    t.send(1, "o")
    p.that("each has its options, each with a letter", t.until(lambda: "[a] open: yes" in words(t, "status")), words(t, "status"))
    t.send(1, "a")
    p.that("which takes the next of what it can be, and it is in the file", t.until(lambda: "[a] open: no" in words(t, "status")) and "status  open=no" in open(file, encoding="utf-8").read(), open(file, encoding="utf-8").read())
    t.key(apart.ESCAPE)
    time.sleep(0.5)
    t.send(1, "x")
    p.that("x closes it, and its room is the other's", t.until(lambda: what(t) == ["you", "letters"] and t.shows()["at"] == "you"), what(t))
    t.key(apart.W_KEY, apart.ALT, apart.SHIFT)
    p.that("the place with the line cannot be closed", t.until(lambda: "it stays" in t.said()) and what(t) == ["you", "letters"], what(t))
    # by hand, with mistakes
    time.sleep(1.1)
    with open(file, "w", encoding="utf-8") as f:
        f.write("buttons = yes\nsplit across 30\n  weather\n  split down 70\n    you\n    agents  show=never\n")
    p.that("what is written there counts as it is saved, and what is wrong is said by its row", t.until(lambda: what(t) == ["choose", "you", "agents"] and t.shows()["buttons"]) and "faces/strip.txt, row 3: there is nothing called `weather`" in t.said() and "row 6" in t.said(), (what(t), t.said()[-400:]))
    p.that("through all of it the line is as it was", t.shows()["line"] == "half a line more", t.shows()["line"])
    # a program in the place of the line
    t.clear()
    t.enter("run cmd /k prompt $G" if system.WINDOWS else "run sh")
    p.that("a program has the line's place, and the others stay", t.until(lambda: t.shows()["front"] and t.shows()["screen"].strip(), 10) and what(t) == ["choose", "you", "agents"], t.shows()["front"])
    t.send(1, "echo ab")
    t.until(lambda: "echo ab" in t.shows()["screen"])
    t.key(digit(3), apart.ALT)
    t.until(lambda: t.shows()["at"] == "agents")
    t.send(1, "zz")
    p.that("beside it the program hears nothing", t.shows()["at"] == "agents" and own.stays(lambda: "zz" not in t.shows()["screen"], 0.4), t.shows()["screen"][-100:])
    t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "you")
    t.send(1, "cd")
    p.that("and back there it does", t.until(lambda: "echo abcd" in t.shows()["screen"]), t.shows()["screen"][-100:])
    was = t.shows()["buttons"]
    t.key(F2)
    p.that("in its tab F2 is the program's, and with Ctrl+Shift the terminal's", own.stays(lambda: t.shows()["buttons"] == was, 0.4) and (t.key(F2, apart.CTRL, apart.SHIFT), t.until(lambda: t.shows()["buttons"] != was))[1], t.shows()["buttons"])


def decisions(p):
    os.makedirs(os.path.join(p.data, "terminal", "faces"), exist_ok=True)
    p.write("faces/full.txt", "split across 27\n  split down 58\n    decisions  first=old\n    letters\n  split across 63\n    you\n    split down 62\n      agents\n      status\n")
    box = outbox(p, [asks(7, "Boxed or native?", ["boxed", "native"]), asks(8, "And what else?"), asks(9, "Look at this", kind="alert"), asks(10, "Tea or coffee?", ["tea", "coffee"]), asks(3, "Long ago?", ["yes"], answered="x", answer="yes")])
    t = p.begin()
    p.that("over the whole screen there are five places from the beginning", t.until(lambda: t.shows()["full"] and what(t) == ["decisions", "letters", "you", "agents", "status"]), t.shows()["places"])
    p.that("what is open stands there, an alert first", t.until(lambda: "Decisions (1 of 4)" in words(t, "decisions")) and "1 ! Look at this" in words(t, "decisions"), words(t, "decisions"))
    p.that("under it what vision has, with what was said", "vision has these\n  5 \u2713 Long ago?  you: yes  | heard\n" in words(t, "decisions"), words(t, "decisions"))
    t.type("half a line")
    t.key(digit(1), apart.ALT)
    t.until(lambda: t.shows()["at"] == "decisions")
    time.sleep(0.5)
    t.send(1, "2")
    p.that("its number opens one, with its choices and which one the asker would take", t.until(lambda: "> 2 ? Boxed or native?" in words(t, "decisions")) and "[a] boxed  (vision would)" in words(t, "decisions") and "[c] Compare them first" in words(t, "decisions"), words(t, "decisions"))
    time.sleep(0.5)
    t.send(1, "b")
    p.that("one letter answers, and that stands there at once", t.until(lambda: "you:  native  | just now" in words(t, "decisions")), words(t, "decisions"))
    p.that("and nothing is sent for some seconds", "native" not in letters(p) and "[u] Take it back" in words(t, "decisions"), letters(p))
    t.send(1, "u")
    p.that("in which u takes it back: then it waits again, and nobody hears of it", t.until(lambda: "[b] native" in words(t, "decisions")) and own.stays(lambda: "native" not in letters(p), 6.5, 0.5), words(t, "decisions"))
    t.send(1, "b")
    p.that("one that stays goes as a letter, with its number", t.until(lambda: "you:  native" in words(t, "decisions") and "It is with vision, who has not heard it yet" in words(t, "decisions"), 12) and "joshua -> vision on q7: q7: b) native" in letters(p), (words(t, "decisions"), letters(p)))
    with open(os.path.join(p.data, "terminal", "answers.jsonl"), encoding="utf-8") as f:
        row = json.loads(f.read().splitlines()[-1])
    p.that("and it is kept, for a terminal that begins anew", (row["question"], row["kind"], row["answer"], row["letter"]) == ("q7", "answers", "q7: b) native", "yes"), row)
    p.that("one letter came of it", letters(p).count("->") == 1, letters(p))
    t.send(1, "4")
    t.until(lambda: "> 4 ? Tea" in words(t, "decisions"))
    time.sleep(0.5)
    t.send(1, "a"), t.send(1, "a"), t.send(1, "a")
    p.that("the same letter pressed three times answers one", t.until(lambda: "you:  tea  | just now" in words(t, "decisions")) and words(t, "decisions").count("just now") == 1, words(t, "decisions"))
    t.send(1, "3")
    t.until(lambda: "> 3 ? And what else?" in words(t, "decisions"))
    time.sleep(0.5)
    t.send(1, "i")
    t.send(1, "a new one")
    p.that("one without choices is answered in one's own words, right there", t.until(lambda: "[i] a new one" in words(t, "decisions")) and t.shows()["at"] == "decisions" and t.shows()["line"] == "half a line", words(t, "decisions"))
    t.key(apart.ENTER)
    p.that("and Enter says them", t.until(lambda: "you:  a new one  | just now" in words(t, "decisions")), words(t, "decisions"))
    t.send(1, "u")
    p.that("taken back, they stand on their line again", t.until(lambda: "[i] a new one" in words(t, "decisions") and "just now" not in words(t, "decisions").split("> 3 ")[1]), words(t, "decisions"))
    t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "you")
    outbox(p, [asks(7, "Boxed or native?", ["boxed", "native"], answered="now", answer="native"), asks(11, "Something \u202enew\x1b[2J?", ["yes", "no"])], now={"words": "at work", "since": ""})
    p.that("the file is read again as it changes, and nothing in it steers", t.until(lambda: "Something <202E>new" in words(t, "decisions") and "Boxed or native?  you: native  | heard" in words(t, "decisions") and "\x1b" not in words(t, "decisions")), words(t, "decisions"))
    t.key(digit(1), apart.ALT)
    t.until(lambda: t.shows()["at"] == "decisions")
    outbox(p, [asks(12, "Another?", ["yes", "no"], kind="alert"), asks(11, "Something?", ["yes", "no"])])
    t.until(lambda: "Another?" in words(t, "decisions"))
    t.send(1, "a")
    p.that("a letter that was on its way as the rows changed answers nothing", own.stays(lambda: "just now" not in words(t, "decisions"), 0.3), words(t, "decisions"))
    for junk in ("", "[]", "{\"all\": 7}", "{\"all\": [1, {}, {\"n\": \"x\"}, null]}", "{" * 90000):
        with open(os.path.join(box, "questions.json"), "w") as f:
            f.write(junk)
        time.sleep(1.2)
    p.that("whatever is in the file, the terminal goes on", t.running() and t.shows()["line"] == "half a line", t.how_it_is())
    # quitting with an answer on its way
    outbox(p, [asks(13, "Last?", ["yes", "no"])])
    t.until(lambda: "Last?" in words(t, "decisions"))
    time.sleep(0.6)
    t.send(1, "a")
    t.until(lambda: "you:  yes  | just now" in words(t, "decisions"))
    t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "you")
    t.clear()
    t.type("quit")
    t.until(lambda: t.row().startswith("quit"))
    t.key(apart.ENTER)
    p.that("`quit` takes an answer along that could still be taken back", until(lambda: not t.running(), 10) and "q13: a) yes" in letters(p), letters(p)[-200:])


def said(who, kind, says, minutes=0):
    """A row of the talk; `minutes`: so far off is the clock of who wrote it down."""
    return {"at": time.strftime("%Y-%m-%d %H:%M", time.localtime(time.time() + 60 * minutes)), "who": who, "kind": kind, "words": says}


def about(n, subject, ask, choices, *talk, **more):
    """A question with its talk, as an agent keeps it now."""
    return dict(asks(n, "%s: %s" % (subject, ask), choices, about=subject), talk=[said("vision", "asks", "%s: %s" % (subject, ask), -60), *talk], **more)


def hints(t):
    """All that is drawn in Decisions, also what stands under the line for one's own words."""
    return " ".join(s[0] for x in t.shows()["places"] if x["what"] == "decisions" for s in x["spots"])


def order(t):
    """The subjects in Decisions, from the top."""
    import re
    return re.findall(r"^[> ] (?:\d )?[?!\u2713\u00b7\u25cf] (\w+)", words(t, "decisions"), re.M)


def talk(p):
    """A whole conversation in one place: asked, answered, heard, done, and what that raised."""
    os.makedirs(os.path.join(p.data, "terminal", "faces"), exist_ok=True)
    p.write("faces/full.txt", "split across 40\n  decisions\n  you\n")
    wall, end, parts = ("should both run at the same time?", ["at the same time", "one waits"]), ("should it have an end?", ["yes", "it never ends"]), ("shall they stay together?", ["yes", "no"])
    rest = [about(33, "Realm", *end), about(36, "Widgets", *parts)]
    outbox(p, [about(32, "Realm", *wall), *rest])
    t = p.begin()
    here = lambda: words(t, "decisions")  # noqa: E731
    p.that("what it is about stands before each question, and those about the same stand together", t.until(lambda: "Realm  Should both run at the same time?" in here() and "Realm  Should it have an end?" in here()) and order(t) in (["Realm", "Realm", "Widgets"], ["Widgets", "Realm", "Realm"]), here())
    t.key(digit(1), apart.ALT)
    t.until(lambda: t.shows()["at"] == "decisions")
    was = order(t)
    time.sleep(0.5)
    n = next(int(x[2]) for x in here().split("\n") if "Should both" in x)
    t.send(1, str(n))
    t.until(lambda: "[a] at the same time  (vision would)" in here())
    time.sleep(0.5)
    t.send(1, "a")
    p.that("an answer stands in its place at once, and no row moves", t.until(lambda: "> %d \u2713 Realm" % n in here() and "you:  at the same time  | just now" in here()) and order(t) == was, here())
    p.that("it goes, and it is said that nobody has heard it yet", t.until(lambda: "It is with vision, who has not heard it yet" in here(), 12) and "on q32: q32: a) at the same time" in letters(p) and order(t) == was, (here(), letters(p)))
    for off in (-10, 10):  # their clock and that of who writes it down need not agree
        yes = said("krealsion", "answers", "at the same time", off)
        outbox(p, [about(32, "Realm", *wall, yes), *rest])
        p.that("heard, it says so, and whose turn it is (a clock %d minutes off)" % off, t.until(lambda: "vision heard it. What comes of it will stand here" in here()) and "| heard " in here() and here().count("you:  at the same time") == 1, here())
    did, more = said("vision", "did", "in the plan"), about(39, "Realm", "who holds the wall?", ["the guards", "it pauses"], after=32)
    outbox(p, [about(32, "Realm", *wall, yes, did), *rest, more, about(40, "Garden", "red or blue?", ["red", "blue"])])
    t.until(lambda: "Who holds the wall?" in here())
    t.send(1, "a")
    p.that("what the answer raised comes in the same place, under all that was said", t.until(lambda: "> %d ? Realm" % n in here()) and here().index("you:  at the same time") < here().index("done:  in the plan") < here().index("Who holds the wall?") < here().index("[a] the guards"), here())
    p.that("a letter that was on its way answers nothing there", own.stays(lambda: "just now" not in here(), 0.3), here())
    p.that("and what was said before stands before it, once", here().count("you:  at the same time") == 1, here())
    p.that("a new one moves nothing: it comes in at the end, and the title says so", order(t) == was + ["Garden"] and "just come in" in here() and "1 new)" in here(), here())
    # one's own words, and what comes in while they are written
    t.send(1, "i")
    t.send(1, "the oldest guard")
    p.that("the row under one's own words says what Enter does", t.until(lambda: "Enter: your answer" in hints(t)), hints(t))
    outbox(p, [about(32, "Realm", *wall, yes, did), *rest, dict(more, done="2026-12-25 00:30", came="settled"), about(41, "Realm", "how old is old?", ["40", "60"], after=39)])
    p.that("another question that comes in meanwhile takes none of them", t.until(lambda: "How old is old?" in here()) and "[i] the oldest guard" in here() and t.until(lambda: "to q39" in hints(t)), (here(), hints(t)))
    t.key(apart.ENTER)
    p.that("they go to the one that they were begun for, which was closed by then", t.until(lambda: "on q39: q39 says: the oldest guard" in letters(p), 12), letters(p))
    # what decides nothing
    outbox(p, [about(32, "Realm", *wall, yes, did, done="2026-12-25 00:40"), about(36, "Widgets", *parts)])
    t.until(lambda: "How old" not in here())
    time.sleep(0.5)
    t.send(1, str(1 + order(t).index("Widgets")))
    t.until(lambda: "[a] yes" in here())
    time.sleep(0.5)
    t.key(apart.ENTER)
    t.send(1, "What is a part?")
    p.that("words that ask back leave it open, and that is said before", t.until(lambda: "Enter asks back; the question stays open" in hints(t)), hints(t))
    t.key(apart.ENTER)
    p.that("they go as what they are", t.until(lambda: "on q36: q36 says: What is a part?" in letters(p), 12), letters(p))
    what_, so = said("krealsion", "says", "What is a part?"), said("vision", "says", "A button, or a row.")
    outbox(p, [about(32, "Realm", *wall, yes, did, done="2026-12-25 00:40"), about(36, "Widgets", *parts, what_, so)])
    p.that("explained, it waits for an answer again, with its choices", t.until(lambda: "A button, or a row." in here() and "[b] no" in here()) and "(1 open)" in here(), here())
    # another answer in the place of one that nobody heard yet
    time.sleep(0.5)
    t.send(1, "a")
    t.until(lambda: "[u] Answer otherwise" in here(), 12)
    t.send(1, "u")
    t.until(lambda: "[u] Leave it as it is" in here())
    time.sleep(0.5)
    t.send(1, "b")
    p.that("until it is heard it can be another, and only that one stands there", t.until(lambda: "on q36: q36 instead: b) no" in letters(p), 12) and t.until(lambda: "you:  no" in here()) and "you:  yes" not in here(), (here(), letters(p)))
    # one that is over, by the mouse, with buttons
    no = said("krealsion", "answers", "no")
    outbox(p, [about(32, "Realm", *wall, yes, did, done="2026-12-25 00:40"), about(36, "Widgets", *parts, what_, so, no, said("vision", "did", "each goes by itself now"), done="2026-12-25 00:41")])
    t.until(lambda: "each goes by itself now" in here())
    t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "you")
    t.key(F2)
    p.that("what one has seen is folded away once one goes", t.until(lambda: "2 earlier" in here() and "Widgets" not in here()), here())
    outbox(p, [about(32, "Realm", *wall, yes, did, said("vision", "did", "built: 3f2a1c"), done="2026-12-25 00:45"), about(36, "Widgets", *parts, what_, so, no, said("vision", "did", "each goes by itself now"), done="2026-12-25 00:41")])
    p.that("and what came of one since then stands there, with its sentence", t.until(lambda: "since you looked" in here() and "Realm  built: 3f2a1c" in here()) and "1 earlier" in here(), here())
    p.that("a click opens the others", click(t, "decisions", "1 earlier") and t.until(lambda: "Widgets  each goes by itself now" in here()), here())
    p.that("one of them opens, with all that was said", click(t, "decisions", "each goes by itself now") and t.until(lambda: "A button, or a row." in here() and "say something, and it is open again" in here()), here())
    p.that("a click takes the keys to the line for one's own words", click(t, "decisions", "[i] say something") and (t.send(1, "but slower"), t.until(lambda: "[i] but slower" in here() and "this is open again" in hints(t)))[1], (here(), hints(t)))
    t.key(apart.ENTER)
    p.that("which opens it again", t.until(lambda: "you:  but slower  | just now" in here()) and t.until(lambda: "on q36: q36 says: but slower" in letters(p), 12), (here(), letters(p)))
    outbox(p, [about(32, "Realm", *wall, yes, did, done="2026-12-25 00:45"), about(33, "Realm", *end)])
    t.until(lambda: "Should it have an end?" in here())
    click(t, "decisions", "Should it have an end?")
    p.that("one click answers", t.until(lambda: "[b] it never ends" in here()) and click(t, "decisions", "[b] it never ends") and t.until(lambda: "you:  it never ends  | just now" in here()), here())
    p.that("and one takes it back", click(t, "decisions", "Take it back") and t.until(lambda: "[b] it never ends" in here()), here())
    p.that("each word went once", sorted(x.split(": ", 1)[1] for x in letters(p).splitlines() if " on q" in x) == sorted(["q32: a) at the same time", "q39 says: the oldest guard", "q36 says: What is a part?", "q36: a) yes", "q36 instead: b) no", "q36 says: but slower"]), letters(p))


def two(p, *more):
    """Two open questions in Decisions beside the line, the first of them opened and with the keys."""
    os.makedirs(os.path.join(p.data, "terminal", "faces"), exist_ok=True)
    p.write("faces/full.txt", "split across 40\n  decisions  first=old\n  you\n")
    outbox(p, [about(32, "Wall", "both at once?", ["yes", "no"]), about(33, "End", "should it end?", ["yes", "never"])])
    t = p.begin()
    t.until(lambda: "> 1 ? Wall  Both at once?" in words(t, "decisions"))
    t.key(digit(1), apart.ALT)
    t.until(lambda: t.shows()["at"] == "decisions")
    time.sleep(0.6)
    return t, lambda: words(t, "decisions")


def stands(p):
    """An answer that has gone is there until another takes its place, and nothing looks open that is not."""
    t, here = two(p)
    t.send(1, "a")
    t.until(lambda: "[u] Answer otherwise" in here(), 12)
    p.that("one answered, one open", "(1 open)" in here() and "> 1 \u2713 Wall" in here(), here())
    t.send(1, "u")
    p.that("u begins another answer, and says that the first one stands meanwhile", t.until(lambda: "[b] no" in here() and "[u] Leave it as it is" in here()) and "in the place of that one" in here(), here())
    p.that("the question looks no more open than it is", "> 1 \u2713 Wall" in here() and "(1 open)" in here(), here())
    time.sleep(0.6)
    t.key(apart.ESCAPE)
    p.that("Escape leaves all as it was, and says so", t.until(lambda: "Your answer stands: yes" in here()) and "[b] no" not in here() and "> 1 \u2713 Wall" in here() and "(1 open)" in here() and t.shows()["at"] == "decisions", (here(), t.shows()["at"]))
    t.send(1, "u")
    t.until(lambda: "[b] no" in here())
    time.sleep(0.6)
    t.key(RIGHT, apart.ALT)
    p.that("so does going away in any other way", t.until(lambda: t.shows()["at"] == "you" and "\u2713 Wall" in here()) and "? Wall" not in here() and "[b] no" not in here(), here())
    p.that("nobody heard of any of it", letters(p).count(" on q32") == 1 and "instead" not in letters(p), letters(p))
    t.end()
    t.start()
    p.that("and another terminal says the same", t.until(lambda: "\u2713 Wall  you: yes" in here(), 15) and "(1 open)" in here(), here())
    t.key(digit(1), apart.ALT)
    t.until(lambda: t.shows()["at"] == "decisions")
    time.sleep(0.6)
    t.send(1, next(x[2] for x in here().split("\n") if "Wall" in x))
    t.until(lambda: "[u] Answer otherwise" in here())
    time.sleep(0.6)
    t.send(1, "u"), t.send(1, "b")
    p.that("two keys, however quick, and the other answer stands alone while it can be taken back", t.until(lambda: "you:  no  | just now" in here()) and "you:  yes" not in here(), here())
    t.send(1, "u")
    p.that("taken back, the first one stands", t.until(lambda: "Your answer stands: yes" in here()) and "you:  yes" in here() and "instead" not in letters(p), here())
    t.send(1, "u")
    t.until(lambda: "[b] no" in here())
    time.sleep(0.6)
    t.send(1, "b")
    t.until(lambda: "[u] Take it back" not in here(), 12)
    p.that("and one that stays goes in its place", t.until(lambda: "on q32: q32 instead: b) no" in letters(p), 12) and "(1 open)" in here(), (here(), letters(p)))
    outbox(p, [about(32, "Wall", "both at once?", ["yes", "no"])])
    t.until(lambda: "End" not in here() and "[u] Answer otherwise" in here())
    time.sleep(0.8)
    t.send(1, "u")
    t.until(lambda: "[u] Leave it as it is" in here())
    t.key(RIGHT, apart.ALT)
    p.that("going away leaves it also where nothing else waits", t.until(lambda: t.shows()["at"] == "you" and "Your answer stands: no" in here()) and "[u] Leave it as it is" not in here(), here())


def back(p):
    """What asks back leaves the question open, and it looks so."""
    t, here = two(p)
    t.send(1, "i")
    t.send(1, "What is both?")
    t.until(lambda: "asks back" in hints(t))
    t.key(apart.ENTER)
    p.that("asking back is no answer: it has another sign, and is counted as open", t.until(lambda: "> 1 \u00bf Wall" in here()) and "of 2" in here().split("\n")[0], here())
    p.that("it says whose turn it is, and the choices are there", t.until(lambda: "on q32: q32 says: What is both?" in letters(p), 12) and t.until(lambda: "You asked back" in here() and "[a] yes" in here()) and "\u2713" not in here(), here())
    outbox(p, [about(32, "Wall", "both at once?", ["yes", "no"], said("krealsion", "says", "What is both?")), about(33, "End", "should it end?", ["yes", "never"])])
    p.that("heard, it is still so", t.until(lambda: "it is vision's turn" in here()) and "> 1 \u00bf Wall" in here() and "[a] yes" in here() and "of 2" in here().split("\n")[0], here())
    t.key(apart.ESCAPE)
    p.that("in the list it stands with what is open, after what waits for one", t.until(lambda: "> 1 ? End" in here() and "2 \u00bf Wall  you: What is both?  | asked back" in here()), here())
    outbox(p, [about(32, "Wall", "both at once?", ["yes", "no"], said("krealsion", "says", "What is both?"), said("vision", "says", "The gate and the wall.")), about(33, "End", "should it end?", ["yes", "never"])])
    p.that("when the answer to it comes, the row says that there is one", t.until(lambda: "? Wall  Both at once?  | vision answered" in here()), here())
    outbox(p, [about(32, "Wall", "both at once?", ["yes", "no"], said("krealsion", "says", "What is both?")), about(33, "End", "should it end?", ["yes", "never"])])
    t.until(lambda: "\u00bf Wall" in here())
    t.key(digit(1), apart.ALT)
    t.until(lambda: t.shows()["at"] == "decisions")
    time.sleep(0.6)
    t.send(1, next(x[2] for x in here().split("\n") if "Wall" in x))
    t.until(lambda: "[b] no" in here())
    time.sleep(0.6)
    t.send(1, "b")
    p.that("one can answer without waiting for that", t.until(lambda: "you:  no  | just now" in here()) and t.until(lambda: "on q32: q32: b) no" in letters(p), 12) and "\u2713 Wall" in here() and "(1 open)" in here(), (here(), letters(p)))


def again(p):
    """An answer is taken back for good: it is open again at once, and who asked hears of it, also when something came of it."""
    t, here = two(p)
    p.that("where nothing is answered there is nothing to take back", "Not answered" not in here(), here())
    t.send(1, "a")
    p.that("nor while it can be taken back without a word", t.until(lambda: "just now" in here()) and "Not answered" not in here(), here())
    t.until(lambda: "[u] Answer otherwise" in here(), 12)
    p.that("once it has gone there is a key for it", "[n] Not answered after all" in here(), here())
    time.sleep(0.8)
    by_hand(t, "no idea")
    p.that("which a sentence does not press", t.until(lambda: "[i] no idea" in here()) and "just now" not in here() and "> 1 \u2713 Wall" in here(), here())
    t.key(apart.A, apart.CTRL), t.key(apart.BACK)
    t.key(apart.ESCAPE)
    time.sleep(0.8)
    t.send(1, "n")
    p.that("it is open again at once, with its choices, and counted so", t.until(lambda: "you:  not answered after all  | just now" in here()) and "> 1 ? Wall" in here() and "[b] no" in here() and "(1 of 2)" in here(), here())
    t.send(1, "u")
    p.that("for six seconds the answer can stand after all", t.until(lambda: "Your answer stands: yes" in here()) and "> 1 \u2713 Wall" in here() and own.stays(lambda: "back" not in letters(p), 6.5, 0.5), (here(), letters(p)))
    t.send(1, "n")
    p.that("then it goes as a letter, and it says that nobody has heard of it yet", t.until(lambda: "on q32: q32 back:" in letters(p), 12) and t.until(lambda: "You took your answer back, and vision has not heard that yet" in here()) and "> 1 ? Wall" in here(), (here(), letters(p)))
    with open(os.path.join(p.data, "terminal", "answers.jsonl"), encoding="utf-8") as f:
        row = json.loads(f.read().splitlines()[-1])
    p.that("and stands in the file as what it is", (row["question"], row["kind"], row["back"]) == ("q32", "says", "yes"), row)
    end, yes, undone = about(33, "End", "should it end?", ["yes", "never"]), said("krealsion", "answers", "yes"), said("krealsion", "says", "not answered after all")
    outbox(p, [about(32, "Wall", "both at once?", ["yes", "no"], yes, undone), end])
    p.that("heard, it is open still, and waits for me", t.until(lambda: "You took your answer back. The question is open again" in here()) and "> 1 ? Wall" in here() and "[b] no" in here() and here().count("not answered after all") == 1, here())
    t.send(1, "a")
    p.that("the same answer once more is another word, and goes", t.until(lambda: "yes  | just now" in here()) and t.until(lambda: letters(p).count("on q32: q32: a) yes") == 2, 12) and "\u2713 Wall" in here(), (here(), letters(p)))
    # one that something was done for, and that is over
    did, sound = said("vision", "did", "built: 3f2a1c"), dict(answered="2026-12-25 00:30", answer="yes")
    outbox(p, [dict(about(32, "Wall", "both at once?", ["yes", "no"], yes, undone, yes, did, done="2026-12-25 00:40"), **sound), end])
    t.until(lambda: "built: 3f2a1c" in here())
    time.sleep(0.6)
    t.send(1, "n")
    p.that("one that something came of can be taken back too, and is open again", t.until(lambda: "not answered after all  | just now" in here()) and "> 1 ? Wall" in here() and t.until(lambda: letters(p).count("on q32: q32 back:") == 2, 12), (here(), letters(p)))
    outbox(p, [about(32, "Wall", "both at once?", ["yes", "no"], yes, undone, yes, did, undone), end])
    p.that("then what was done stays there, and it says who has to see to that", t.until(lambda: "vision has to say what becomes of what was done" in here()) and here().index("built: 3f2a1c") < here().rindex("not answered after all") and "> 1 ? Wall" in here() and "[b] no" in here(), here())
    t.end()
    t.start()
    p.that("another terminal says the same", t.until(lambda: "? Wall" in here() and "(1 of 2)" in here(), 15) and "\u2713" not in here(), here())


def by_hand(t, what, gap=0.07):
    """Letter by letter, as a hand types them."""
    for c in what:
        t.send(1, c)
        time.sleep(gap)


def sentence(p):
    """A sentence that was meant for another line does nothing here, whatever its letters are, and one letter still answers at once."""
    t, here = two(p)
    before = here()
    by_hand(t, "status please")
    p.that("a sentence answers nothing, and stands where one's own words do", t.until(lambda: "[i] status please" in here()) and "just now" not in here() and "(1 of 2)" in here() and t.until(lambda: "typed here, and not at your line. The second Enter: your answer" in hints(t)), (here(), hints(t)))
    t.key(apart.ENTER)
    p.that("the Enter that belongs to it sends nothing", own.stays(lambda: "[i] status please" in here() and "just now" not in here(), 0.6) and "->" not in letters(p), here())
    p.that("and the row under it says what the next one does", "Enter: your answer" in hints(t) and "second" not in hints(t), hints(t))
    t.key(apart.A, apart.CTRL), t.key(apart.BACK)
    t.key(apart.ESCAPE)
    for words_ in ("are you there", "bad idea", "what do you mean", "open the door", "x marks it", "visit me", "undo that", "aardvark", "bit by bit"):
        time.sleep(0.8)
        by_hand(t, words_)
        p.that("nor does `%s`" % words_, t.until(lambda: "[i] " + words_ in here() and "typed here" in hints(t)) and "just now" not in here() and what(t) == ["decisions", "you"] and here().split("\n")[1] == before.split("\n")[1], (what(t), here()))
        t.key(apart.A, apart.CTRL), t.key(apart.BACK)
        t.until(lambda: "[i] or in your own words" in here())
        t.key(apart.ESCAPE)
    time.sleep(0.8)
    a = time.monotonic()
    t.send(1, "a")
    p.that("one letter by itself answers at once", until(lambda: "you:  yes  | just now" in here(), 2, 0.01) and time.monotonic() - a < 0.3 * own.PATIENCE, time.monotonic() - a)
    t.send(1, "2")
    t.until(lambda: "> 2 ? End" in here())
    p.that("and a number right after it goes to the next", "> 2 ? End" in here() and "\u2713 Wall  you: yes  | just now" in here(), here())
    time.sleep(0.6)
    t.send(1, "b")
    time.sleep(0.32)
    t.send(1, "i")
    by_hand(t, "and more")
    p.that("nor does one's own words right after a letter take the answer back", t.until(lambda: "[i] and more" in here()) and "you:  never  | just now" in here() and "typed here" not in hints(t), (here(), hints(t)))
    t.key(apart.A, apart.CTRL), t.key(apart.BACK)
    t.key(apart.ESCAPE)
    time.sleep(0.6)
    t.send(1, "u")
    t.until(lambda: "[b] never" in here())
    time.sleep(0.6)
    t.send(1, "b"), t.send(1, "u")
    p.that("u right after a letter takes it back", t.until(lambda: "> 2 ? End" in here()) and own.stays(lambda: "you:  never" not in here() and "[i] or in your own words" in here(), 0.6), here())
    time.sleep(0.8)
    t.send(1, "a"), t.send(1, "r"), t.send(1, "e")
    p.that("a sentence that comes all at once, as when the PC was busy, does no more than one that comes slowly", t.until(lambda: "[i] are" in here()) and "you:  yes  | just now" not in here().split("> 2")[1], here())
    t.key(apart.A, apart.CTRL), t.key(apart.BACK)
    t.until(lambda: "[i] or in your own words" in here())
    t.key(apart.ESCAPE)
    time.sleep(0.8)
    t.send(1, "x")
    p.that("a letter for the place itself does what it says, a moment later", t.until(lambda: what(t) == ["you"]), what(t))


def unsent(p):
    """What is said without a session waits in the file, and goes as a letter once there is one: also from another terminal."""
    outbox(p, [about(32, "Realm", "should both run?", ["both", "one waits"]), about(33, "Realm", "should it end?", ["yes", "no"])])
    t = p.begin()
    file, here = os.path.join(p.data, "terminal", "answers.jsonl"), lambda: words(t, "decisions")
    rows_of = lambda: [json.loads(x) for x in open(file, encoding="utf-8").read().splitlines()] if os.path.exists(file) else []  # noqa: E731
    p.s.stop()
    t.until(lambda: not t.let_in(), 15)
    t.key(digit(1), apart.ALT)
    t.until(lambda: t.shows()["at"] == "decisions")
    time.sleep(0.5)
    t.send(1, "a")
    p.that("without a session an answer is kept in the file, and that is said", t.until(lambda: "It is kept, and goes to vision once the session is there" in here(), 12) and [(r["question"], r["answer"][5:], r["letter"]) for r in rows_of()][0][1:] == (rows_of()[0]["answer"][5:], "no"), (here(), rows_of()))
    first = rows_of()[0]
    t.key(apart.ENTER)
    t.send(1, "and \"soon\", \\ please")
    t.until(lambda: "and \"soon\"" in here())
    t.key(apart.ENTER)
    p.that("so are one's own words, letter by letter", t.until(lambda: len(rows_of()) == 2, 12) and rows_of()[1]["kind"] == "says" and rows_of()[1]["answer"] == first["question"] + " says: and \"soon\", \\ please", rows_of())
    t.end()
    t.start()
    p.that("another terminal knows of both", t.until(lambda: "and \"soon\"" in here() and "you: " in here(), 15), here())
    p.s.start()
    p.that("and sends them once the session is there, in their order", t.until(lambda: letters(p).count(" on q") == 2, 20) and letters(p).index(first["answer"]) < letters(p).index("says: and \"soon\", \\ please"), letters(p))
    p.that("their rows say so", t.until(lambda: [r["letter"] for r in rows_of()] == ["yes", "yes"]) and rows_of()[0]["answer"] == first["answer"], rows_of())
    t.end()
    t.start()
    p.that("so none goes twice", t.until(lambda: t.let_in() and "and \"soon\"" in here(), 15) and own.stays(lambda: letters(p).count(" on q") == 2, 3, 0.5), letters(p))


def faces(p):
    """The whole screens to choose from, one place alone, and the window at rest."""
    outbox(p, [asks(7, "Old?", ["yes", "no"]), asks(8, "New?", ["yes", "no"]), asks(5, "Held up?", ["yes", "no"], blocks="the whole release")],
           agents=[{"name": "n%d" % i, "job": "", "state": "going" if i < 2 else "stopped" if i == 4 else "paused" if i == 3 else "done", "since": "2026-12-24T0%d:00:00-07:00" % i if i < 9 else "", "words": ""} for i in range(9)])
    t = p.begin()
    p.that("what holds something up comes first, and then the newest", t.until(lambda: "> 1 ? Held up?" in words(t, "decisions")) and "It holds up: the whole release" in words(t, "decisions") and words(t, "decisions").index("New?") < words(t, "decisions").index("Old?"), words(t, "decisions"))
    p.that("those who are done for long are one row", "5 more are done, 1 paused, 1 did not end well" in words(t, "agents") and "n5" not in words(t, "agents"), words(t, "agents"))
    t.key(digit(4), apart.ALT)
    t.until(lambda: t.shows()["at"] == "agents")
    for _ in range(3):
        t.key(apart.DOWN)
    time.sleep(0.3)
    t.key(apart.ENTER)
    p.that("that opens", t.until(lambda: "n5" in words(t, "agents")), words(t, "agents"))
    order = [words(t, "agents").find(w) for w in ("n1", "n4", "n3", "only those of the last hour", "n8", "n2")]
    p.that("and has first who works, then who did not come to an end, and what shuts it over the rest", -1 not in order and order == sorted(order), words(t, "agents"))
    t.key(apart.ESCAPE), t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "you")
    t.enter("face", "face quiet")
    t.enter("face quiet")
    p.that("`face quiet` splits it so, and it is in the file", t.until(lambda: what(t) == ["you", "decisions"]) and "you\n  decisions" in open(os.path.join(p.data, "terminal", "faces", "full.txt"), encoding="utf-8").read(), what(t))
    t.key(digit(2), apart.ALT)
    t.until(lambda: t.shows()["at"] == "decisions")
    t.key(apart.ENTER, apart.ALT)
    p.that("Alt+Enter has a place over the whole window", t.until(lambda: t.shows()["alone"] == "decisions"), t.shows()["alone"])
    t.key(LEFT, apart.ALT)
    p.that("and going to another shows all again", t.until(lambda: t.shows()["alone"] == "" and t.shows()["at"] == "you"), t.shows())
    p.that("after a few quiet seconds the window rests", t.until(lambda: t.shows()["rests"], 8), t.shows()["rests"])
    t.resize(1400, 800)
    p.that("another size wakes it, and it is drawn in that", until(lambda: (t.shows()["wide"], t.shows()["tall"]) == (1400, 800), 1.5, 0.02), (t.shows()["wide"], t.shows()["tall"])) if system.WINDOWS else None
    t.until(lambda: t.shows()["rests"], 12)
    p.s.guest("post", "joshua", "Are you awake?", who="ada")
    p.that("and a letter comes up all the same", t.until(lambda: "Are you awake?" in t.said(), 8), t.said()[-200:])
    p.that("and at once, as the session says that one has come", *at_once(p, t, t.said))
    t.until(lambda: t.shows()["rests"], 12)
    a = time.monotonic()
    t.send(1, "x")
    p.that("a key wakes it at once, and is not lost", until(lambda: t.shows()["line"] == "x", 2, 0.01) and time.monotonic() - a < 0.5 * own.PATIENCE, (t.shows()["line"], time.monotonic() - a))
    t.clear()
    waits = []
    for n in range(20, 24):  # read beside the window (outbox_watch.hpp), whose own look around comes only each three seconds
        t.until(lambda: t.shows()["rests"], 12)
        outbox(p, [asks(n, "While it rests, %d?" % n, ["yes", "no"])])
        a = time.monotonic()
        t.until(lambda: "While it rests, %d?" % n in words(t, "decisions"))  # noqa: B023
        waits.append(round(time.monotonic() - a, 2))
    p.that("what an agent asks while the window rests stands there within a moment, each time", max(waits) < 1.5, waits)
    t.until(lambda: t.shows()["rests"], 12)
    a = time.monotonic()
    t.again("--chore", "quit")  # on the same desktop
    p.that("and so does a message of the system's, as the hotkey is one: asked to quit, it does at once", until(lambda: not t.running(), 2, 0.01) and (time.monotonic() - a < 1.5 * own.PATIENCE or not system.WINDOWS), time.monotonic() - a)  # on Linux who asked waits for a process that this check has not taken leave of


def at_once(p, t, where):
    """Whether a letter is there soon after it was written, though nobody touches the window. By chance one comes just as the
    terminal looks, and a busy PC may hold one up: of five the middle one counts."""
    took = []
    for n in range(5):
        t.until(lambda: t.shows()["rests"], 12)
        p.s.guest("post", "joshua", "Letter %d of five" % n, who="ada")
        a = time.monotonic()
        t.until(lambda: "Letter %d of five" % n in where(), 12 / own.PATIENCE)
        took.append(round(time.monotonic() - a, 2))
    return sorted(took)[2] < 1.5, took


def rows(p):
    """Agents, letters and status, from the agent's file and from the session alone; and the mouse."""
    t = p.begin()
    t.key(F11)
    p.that("without any file each says calmly what it shows", t.until(lambda: "Nothing waits here" in words(t, "decisions") and "No letters yet" in words(t, "letters")), t.shows()["places"])
    p.that("agents are those that the session lets in", t.until(lambda: "ada" in words(t, "agents") and "vision" in words(t, "agents")) and "joshua" not in words(t, "agents"), words(t, "agents"))
    p.that("status says what is open", t.until(lambda: "the session is up" in words(t, "status") and "no application is open" in words(t, "status")), words(t, "status"))
    p.s.guest("post", "joshua", "A first letter,\nof three\nrows.", "--about", "garden", who="ada")
    p.that("a letter comes up by itself, with who wrote it", t.until(lambda: "ada, garden:  A first letter," in words(t, "letters") and "(1 new)" in words(t, "letters"), 12), words(t, "letters"))
    t.key(digit(2), apart.ALT)
    p.that("where the keys are it is no news any more, and can be answered", t.until(lambda: "[r] Answer" in words(t, "letters") and "new" not in words(t, "letters").split("\n")[0]), words(t, "letters"))
    time.sleep(0.5)
    t.send(1, "r")
    p.that("r begins the letter back", t.until(lambda: t.shows()["line"] == "post ada --about garden " and t.shows()["at"] == "you"), t.shows()["line"])
    t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "you" and t.shows()["line"] == "")
    p.that("one click on an agent shows what went between you", click(t, "agents", "ada") and t.until(lambda: any(x["what"] == "shown" and "with ada" in x["words"] and "A first letter," in x["words"] for x in t.shows()["places"])), t.shows()["places"])
    p.that("and nothing is on the line by it", t.shows()["line"] == "", t.shows()["line"])
    t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "agents" and "Your letters with them" in words(t, "agents"))
    p.that("and so on the one that is chosen, with what it can do under it", click(t, "agents", "ada") and t.until(lambda: any(x["what"] == "shown" for x in t.shows()["places"])), t.shows()["at"])
    for back in ("agents", "you"):
        t.key(apart.ESCAPE)
        t.until(lambda: t.shows()["at"] == back)  # noqa: B023
    outbox(p, agents=[{"name": "digger", "job": "a hole", "state": "going", "since": "2026-12-24T10:00:00-07:00", "words": ""}, {"name": "filler", "job": "the same hole", "state": "done", "since": "2020-01-01T10:00:00-07:00", "words": "it is full"}], now={"words": "looking at a hole", "since": ""})
    p.that("with an agent's file its own stand there, those at work first, and not those of long ago", t.until(lambda: "digger  a hole" in words(t, "agents") and "filler" not in words(t, "agents") and "Agents (1 going)" in words(t, "agents")), words(t, "agents"))
    p.that("and what it does now stands under status", t.until(lambda: "looking at a hole" in words(t, "status")), words(t, "status"))
    # the mouse
    t.key(F2)
    p.that("F2 has buttons, and all the same rows", t.until(lambda: t.shows()["buttons"]) and "digger" in words(t, "agents"), t.shows()["buttons"])
    w = t.window()[3]
    t.type("kept")
    click(t, "letters", "A first letter")
    p.that("one click on a letter opens it, on its own page", t.until(lambda: t.shows()["at"] == "shown" and any("of three" in x["words"] for x in t.shows()["places"] if x["what"] == "shown")), t.shows()["at"])
    t.key(apart.ESCAPE)
    p.that("and Escape is back at the letters", t.until(lambda: t.shows()["at"] == "letters"), t.shows()["at"])
    t.click(w[2] / 2, w[3] - 60)
    p.that("and one at the line back", t.until(lambda: t.shows()["at"] == "you") and t.shows()["line"] == "kept", (t.shows()["at"], t.shows()["line"]))
    p.s.guest("post", "joshua", "A second letter.", who="grace")
    t.until(lambda: "grace:  A second letter." in words(t, "letters"), 12)
    p.that("and so with one that was not the chosen one", click(t, "letters", "A second letter") and t.until(lambda: any(x["what"] == "shown" and "A second letter." in x["words"] for x in t.shows()["places"]), 3), t.shows()["places"])
    t.key(apart.ESCAPE), t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "you")
    outbox(p, [asks(7, "Boxed or native?", ["boxed", "native"])])
    t.until(lambda: "[b] native" in words(t, "decisions"))
    p.that("one click answers", click(t, "decisions", "[b] native") and t.until(lambda: "you:  native  | just now" in words(t, "decisions")), words(t, "decisions"))
    p.that("and one takes it back", click(t, "decisions", "Take it back") and t.until(lambda: "[b] native" in words(t, "decisions")), words(t, "decisions"))
    n = len(what(t))
    p.that("one on `Close it` closes the place that it stands in", click(t, "status", "[x] Close it") and t.until(lambda: len(what(t)) == n - 1 and "status" not in what(t)) and t.running(), what(t))
    p.that("and through all of it the line is as it was", t.shows()["line"] == "kept", t.shows()["line"])
    bar = t.shows()["bar"]
    b = next(x for x in bar if x["name"] == "Rows")
    t.click(b["x"] + b["wide"] / 2, b["y"] + b["tall"] / 2)
    p.that("a click on a button does what its key does", t.until(lambda: not t.shows()["buttons"]) and t.shows()["line"] == "kept" and t.shows()["at"] == "you", (t.shows()["buttons"], t.shows()["at"]))
    t.clear()
    t.enter("face reading")
    t.until(lambda: "status" in what(t))
    p.that("a letter is in its widget as soon as it is written", *at_once(p, t, lambda: words(t, "letters")))
    p.s.stop()
    p.that("when the session goes, that is said, with what starts it", t.until(lambda: "no session" in words(t, "status") or "door" in words(t, "status"), 15), words(t, "status"))


def anew(p):
    """`restart` opens another terminal in this one's place: over the same screen, with the same places, and the line."""
    p.write("settings.json", json.dumps({"name": "joshua", "prose_to": "vision", "hotkey": own.hotkey()}))
    outbox(p, [asks(7, "Boxed or native?", ["boxed", "native"])])
    t = p.t.start()
    try:
        p.that("a session is started", t.until(lambda: "No session is up here" in t.said()) and t.enter("start", "start: done", 30) and t.until(t.let_in, 15), t.said()[-300:])
        t.enter("face quiet")
        t.until(lambda: what(t) == ["you", "decisions"])
        t.key(F2)
        t.until(lambda: t.shows()["buttons"])
        t.key(digit(2), apart.ALT)
        t.until(lambda: t.shows()["at"] == "decisions")
        time.sleep(0.5)
        t.send(1, "a")
        t.until(lambda: "you:  boxed  | just now" in words(t, "decisions"))
        t.key(apart.ESCAPE)
        t.until(lambda: t.shows()["at"] == "you")
        t.type("restart")
        t.until(lambda: "restart" in t.row())
        t.key(apart.ENTER)
        p.that("`restart` sends an answer that could still be taken back, and opens the terminal anew", t.became_another(40) and t.until(t.let_in, 15), t.said()[-300:])
        p.that("that the session ended meanwhile is no trouble: it was asked for", "everything ends, and begins anew" in t.said() and "closed its door" not in t.said(), t.said()[-500:])
        p.that("it is over the whole screen still, split as it was, with its buttons", t.until(lambda: t.shows()["full"] and what(t) == ["you", "decisions"] and t.shows()["buttons"]), t.shows()["places"])
        p.that("and knows what was answered", t.until(lambda: "you:  boxed" in words(t, "decisions") and "just now" not in words(t, "decisions")), words(t, "decisions"))
        letter = p.s.guest("mail", who="vision")
        p.that("which went once", letter.count("q7: a) boxed") == 1, letter)
    finally:
        if not t.running():
            t.start()
        t.enter("stop", "stop: done", 20)


def otherwise(p):
    t = p.begin()
    t.type("half a line")
    t.key(F1)
    p.that("F1 asks what one would have otherwise", t.until(lambda: "What would you have otherwise?" in t.shows()["card"] and "in rows, as a strip" in t.shows()["card"]), t.shows()["card"])
    t.send(1, "larger \"numbers\"")
    t.until(lambda: "larger" in t.shows()["card"])
    t.key(apart.ENTER)
    folder = os.path.join(p.data, "terminal", "otherwise")
    p.that("it is kept with how it was", t.until(lambda: "Kept in" in t.said()) and json.loads(open(os.path.join(folder, "otherwise.jsonl"), encoding="utf-8").read().splitlines()[-1])["words"] == "larger \"numbers\"", t.said()[-300:])
    row = json.loads(open(os.path.join(folder, "otherwise.jsonl"), encoding="utf-8").read().splitlines()[-1])
    with open(row["picture"], "rb") as f:
        head = f.read(24)
    w = t.window()[3]
    p.that("and a picture of this window, as large as it is", head[:8] == b"\x89PNG\r\n\x1a\n" and int.from_bytes(head[16:20], "big") == w[2] - w[0] and int.from_bytes(head[20:24], "big") == w[3] - w[1], (row, head))
    p.that("the agent hears of it as a letter", until(lambda: "larger \"numbers\"" in letters(p), 8), letters(p))
    p.that("and the line is as it was", t.shows()["line"] == "half a line" and t.shows()["card"] == "", t.shows())
    n = len(os.listdir(folder))
    t.key(F1)
    t.until(lambda: t.shows()["card"])
    t.send(1, "no")
    t.key(apart.ESCAPE)
    p.that("Escape keeps nothing, and the terminal stays", t.until(lambda: not t.shows()["card"]) and t.shown() and len(os.listdir(folder)) == n, os.listdir(folder))


def pixels(file):
    """A picture as rows of its bytes, and how many there are to one of its points."""
    with open(file, "rb") as f:
        data = f.read()
    wide, tall, kind = int.from_bytes(data[16:20], "big"), int.from_bytes(data[20:24], "big"), data[25]
    packed, at = b"", 8
    while at < len(data):
        size = int.from_bytes(data[at:at + 4], "big")
        packed += data[at + 8:at + 8 + size] if data[at + 4:at + 8] == b"IDAT" else b""
        at += size + 12
    raw, n, rows, was = zlib.decompress(packed), 4 if kind == 6 else 3, [], bytes(wide * 4)
    for y in range(tall):
        how, row = raw[y * (wide * n + 1)], bytearray(raw[y * (wide * n + 1) + 1:(y + 1) * (wide * n + 1)])
        for i in range(len(row) if how else 0):
            a, b, c = row[i - n] if i >= n else 0, was[i], was[i - n] if i >= n else 0
            near = min((abs(b - c), 0, a), (abs(a - c), 1, b), (abs(a + b - 2 * c), 2, c))[2]
            row[i] = (row[i] + (0, a, b, (a + b) // 2, near)[how]) & 255
        rows.append(bytes(row))
        was = rows[-1]
    return rows, n


def bright(colour):
    parts = [int(colour[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return sum(w * (p / 12.92 if p <= 0.04045 else ((p + 0.055) / 1.055) ** 2.4) for w, p in zip((0.2126, 0.7152, 0.0722), parts))


def apart_by(a, b):
    """The contrast between two colours, as WCAG has it."""
    a, b = sorted((bright(a), bright(b)))
    return (b + 0.05) / (a + 0.05)


def looks(p):
    t = p.begin()
    themes, now = os.path.join(p.data, "themes"), lambda: t.shows()["looks"]  # noqa: E731
    dark = now()
    p.that("by itself it is `dark`", t.shows()["theme"] == "dark" and "theme" not in t.said(), (t.shows()["theme"], t.said()[-300:]))
    t.enter("theme", "How the terminal looks")
    p.that("`theme` lists what there is, and says which it is now", all(re.search(r"^ *`theme %s` +\w" % n, t.said(), re.M) for n in ("dark", "light", "contrast", "ember", "slate", "night", "dark-before")) and re.search(r"^ *`theme dark`  .*\(now\)$", t.said(), re.M), t.said()[-900:])
    t.type("half a line")
    t.clear()
    t.enter("theme ember", "This is ember")
    ember = now()
    p.that("`theme ember` puts one on, and says that it stays and how one goes back", t.shows()["theme"] == "ember" and ember["panel"] != dark["panel"] and "This is ember, and it stays" in t.said() and "`theme dark` goes back" in t.said(), t.said()[-300:])
    t.enter("theme embr", "There is no theme `embr`")
    p.that("one that there is not changes nothing", now() == ember, t.said()[-300:])
    t.enter("theme new mine", "Your theme is made")
    file = os.path.join(themes, "mine.theme")
    made = open(file, encoding="utf-8").read() if os.path.exists(file) else ""
    p.that("`theme new mine` writes a file with every name and what it is for, and it looks as before", t.until(lambda: t.shows()["theme"] == "mine") and now() == ember and all(re.search(r"^%s: .+ # \w" % n, made, re.M) for n in ("ground", "panel", "chosen", "field", "accent", "faint", "rounded")), made)
    t.enter("theme new mine", "You have one that is called so")
    t.enter("theme new ../mine", "it is a file's name too")
    p.that("and no file is made outside its folder", os.listdir(themes) == ["mine.theme"] and not os.path.exists(os.path.join(p.data, "mine.theme")), os.listdir(themes))

    def save(words):
        with open(file, "w", encoding="utf-8", newline="\n") as f:
            f.write(words)
    t.type("half a line")
    save(re.sub("(?m)^accent: .*$", "accent: #33dd88", made))
    p.that("what is saved is seen at once, and with it what is worked out from it", t.until(lambda: now()["accent"] == "#33dd88") and now()["chosen"] != ember["chosen"] and now()["panel"] == ember["panel"], now())
    p.that("and the line is as it was", t.shows()["line"] == "half a line", t.shows()["line"])
    took = []
    for colour in ("#dd8833", "#88dd33", "#dd88cc"):  # each can be read there, so none is brought up
        time.sleep(4.2)  # the window rests, as it does while somebody writes in an editor
        began = time.monotonic()
        save(re.sub("(?m)^accent: .*$", "accent: " + colour, made))
        t.until(lambda: now()["accent"] == colour)  # noqa: B023
        took.append(time.monotonic() - began)
    p.that("at rest it is seen as soon", now()["accent"] == "#dd88cc" and max(took) < 2.5 * own.PATIENCE, took)
    save("theme Mine\naccent: #12345\npanel: #777777\ntext: #888888\nfaint: #707070\ntheirs: #777777\nacent: red\nfrom ../config.txt\nask: good\ngood: ask\n")
    p.that("a mistake is said with its row, and what is meanwhile", t.until(lambda: "mine.theme, row 2: accent: '#12345' is not a colour" in t.said() and "As in `dark` meanwhile" in t.said() and "row 7" in t.said() and "row 8: no theme file '../config.txt'" in t.said()), t.said()[-1500:])
    p.that("what could not be read is made so, and that is said", "`text` is #" in t.said() and "and not #888888" in t.said() and "`theirs` is #" in t.said(), t.said()[-900:])
    seen = now()
    p.that("words can be read on all that they stand on", all(apart_by(seen[ink], seen[on]) >= 4.5 for ink in ("text", "faint", "ask", "accent", "danger") for on in ("ground", "panel", "title", "chosen", "field")), seen)
    said = t.said().count("is not a colour")
    save(open(file, encoding="utf-8").read() + "# another row\n")
    time.sleep(1.5)
    p.that("a mistake that is there still is not said again", t.said().count("is not a colour") == said, t.said()[-600:])
    save(made)
    p.that("once it is right again, that is said", t.until(lambda: "Nothing is wrong in it any more" in t.said() and now() == ember), t.said()[-300:])
    os.remove(file)
    p.that("a file that is taken away leaves the window as the person's file has it", t.until(lambda: t.shows()["theme"] == "dark" and now() == dark and "`mine` is gone" in t.said()), t.said()[-300:])

    def config(words):
        with open(os.path.join(p.data, "config.txt"), "w", encoding="utf-8") as f:
            f.write(words)
    config("colors = mine\n")
    p.that("a name in config.txt that no theme has is said with its row", t.until(lambda: "row 1: `colors = mine`: it is one of dark, light" in t.said()), t.said()[-400:])
    save(made)
    p.that("and it counts as soon as there is such a file", t.until(lambda: t.shows()["theme"] == "mine" and now() == ember), (t.shows()["theme"], t.said()[-300:]))
    t.clear()
    t.enter("theme slate", "This is slate")
    t.end()
    t.start()
    p.that("one that was put on by hand is there again when the window opens", t.until(lambda: t.let_in() and t.shows()["theme"] == "slate"), t.shows().get("theme"))
    config("colors = night\n")
    p.that("what the file says anew goes before what was put on by hand", t.until(lambda: t.shows()["theme"] == "night"), t.shows()["theme"])
    config("colors = mine\n")
    p.that("and that does not come back with what the file said before", t.until(lambda: t.shows()["theme"] == "mine") and own.stays(lambda: t.shows()["theme"] == "mine", 1), t.shows()["theme"])
    config("colors = night\n")
    t.until(lambda: t.shows()["theme"] == "night")
    t.end()
    t.start()
    p.that("and it opens so", t.until(lambda: t.let_in() and t.shows()["theme"] == "night"), t.shows().get("theme"))
    if not system.WINDOWS:
        return
    # As it is drawn: two places, by the picture that F1 keeps of the window.
    t.key(PLUS, apart.ALT, apart.SHIFT)
    t.until(lambda: what(t) == ["you", "choose"] and t.shows()["at"] == "choose")
    t.send(1, "s")
    t.until(lambda: what(t) == ["you", "agents"])
    for theme, parted in (("dark", True), ("contrast", False)):
        t.key(LEFT, apart.ALT)
        t.until(lambda: t.shows()["at"] == "you")
        t.enter("theme " + theme, "This is " + theme)
        time.sleep(0.5)
        t.key(F1)
        t.until(lambda: t.shows()["card"])
        t.send(1, "so")
        t.key(apart.ENTER)
        t.until(lambda: not t.shows()["card"])
        folder = os.path.join(p.data, "terminal", "otherwise")
        until(lambda: os.path.exists(os.path.join(folder, "otherwise.jsonl")), 5)
        rows, n = pixels(json.loads(open(os.path.join(folder, "otherwise.jsonl"), encoding="utf-8").read().splitlines()[-1])["picture"])
        at = lambda x, y: "#%02x%02x%02x" % tuple(rows[y][x * n:x * n + 3])  # noqa: E731,B023
        middle, looks_, (w, h) = len(rows[0]) // n // 2, now(), (len(rows[0]) // n, len(rows))
        across = [at(x, h // 2) for x in range(middle - 40, middle + 40)]
        p.that("%s: the window is seen between two places, as wide as one can take hold of it" % theme if parted else theme + ": where places have the window's own colour there is a line between them",
               looks_["ground"] in across and looks_["panel"] in across and 9 <= across.count(looks_["ground"]) <= 13 if parted else "#ffffff" in across, across)  # noqa: B023
        p.that(theme + ": and where one types is a ground of its own, with a rim", (looks_["accent"] in {at(w // 4, y) for y in range(h // 2, h)}) and looks_["field"] in {at(w // 4, y) for y in range(h // 2, h)}, looks_)


PARTS = {"looks": (looks, {}), "keys": (keys, {}), "narrow": (narrow, {}), "full": (full, {}), "places": (places, {}), "decisions": (decisions, {}), "talk": (talk, {}), "stands": (stands, {}), "back": (back, {}), "again": (again, {}), "sentence": (sentence, {}), "unsent": (unsent, {}), "rows": (rows, {}), "faces": (faces, {}), "anew": (anew, {"up": False}), "otherwise": (otherwise, {})}

if __name__ == "__main__":
    sys.exit(own.tried(Part, PARTS))
