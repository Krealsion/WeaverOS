"""tour: the house tour (help/tour.json), walked as a person walks it: what it says, that a room is done by what is so and not by what
was typed, where the game stands meanwhile, that it goes on after `restart`, and that what it left goes with one key.

The rooms are those that WeaverOS comes with; the game in them is a piece of the checks' (check-lively), as no check asks GitHub for
one. With real windows, on a desktop that is not shown. For terminal/tour, tour_place and way_back."""
CHECK = {"seconds": 60, "needs": ["desk", "windows"], "parts": {"rooms": {}, "stands": {}, "leaves": {}, "anew": {}, "words": {}, "net": {}}}

import json
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import apps  # noqa: E402
import below  # noqa: E402
import trial  # noqa: E402
from live import LIVELY  # noqa: E402
from terminal import Part, apart  # noqa: E402
from trial import REPO, own, until  # noqa: E402

F3, F11, RIGHT, DELETE, Z = 60, 68, 79, 76, 29
GAME = "lively"


def book(p):
    """The tour that comes with WeaverOS, played with the checks' piece: its values have other names."""
    with open(os.path.join(REPO, "help", "tour.json"), encoding="utf-8") as f:
        all_ = json.load(f)
    all_["game"] = GAME
    rooms = {r["id"]: r for r in all_["rooms"]}
    first, second, third = rooms["money"]["steps"]
    first["done"], second["done"]["live"], third["done"]["live"], third["opens"] = {"live": "dry", "is": "no"}, "count", "kind", "kind"
    at = os.path.join(p.data, "tour.json")
    with open(at, "w", encoding="utf-8") as f:
        json.dump(all_, f)
    os.environ["WEAVEROS_CHECK_TOUR"] = at
    return all_


class Walk(below.Desk):
    def __init__(self, name, **how):
        super().__init__(name, **how)
        self.book = book(self)

    def end(self):
        os.environ.pop("WEAVEROS_CHECK_TOUR", None)
        super().end()

    def says(self):
        return [row[0] for row in self.t.shows().get("tour", [])]

    def says_that(self, words, seconds=8):
        return self.t.until(lambda: any(words in row for row in self.says()), seconds)

    def at(self):
        """The room, the thing in it that is to be done now, and whether that is."""
        s = self.t.shows()
        return s.get("tour_room"), s.get("tour_step"), s.get("tour_done")

    def is_at(self, *where, seconds=8):
        return self.t.until(lambda: self.at() == where, seconds)

    def room(self, name):
        return next(r for r in self.book["rooms"] if r["id"] == name)

    def on(self):
        """Enter on the empty line; one that comes right after another is not taken."""
        time.sleep(1)
        self.t.key(apart.ENTER)

    def runs(self):
        self.t.enter("load %s %s" % (GAME, self.s.lib(LIVELY, GAME + ".dll")), sees="'%s' is loaded" % GAME)
        self.t.until(lambda: self.windows().get(GAME, {}).get("number"))

    def game(self):
        """Its window, as it is seen: (left, top, right, bottom), or nothing."""
        return self.box("check-lively")

    def changes(self, path, to):
        """By somebody else's hand than the one that types."""
        return self.s.guest("live", GAME, path, to, who="joshua")


def rests(where):
    """Where something is to be clicked, once it stands still: a row that was chosen has more rows a moment later."""
    was = None
    for _ in range(40):
        time.sleep(0.15)
        now = where()
        if now and now == was:
            break
        was = now
    return was


def kept(p):
    return os.path.join(p.data, "terminal", "tour.json")


def rooms(p):
    t = p.begin()
    p.that("in the strip there is none of it", not p.says() and not t.shows()["full"], p.says())
    t.enter("tour", sees="tour")
    p.that("`tour` begins with the first room, over the whole screen", p.is_at("game", 0, False) and t.until(lambda: t.shows()["full"]), (p.at(), t.shows()["full"]))
    p.that("it says what to do, and how one leaves", p.says()[0] == p.room("game")["title"] and any("get field" in row for row in p.says()) and "[Escape] Leave" in p.says(), p.says())
    p.on()
    time.sleep(0.5)
    p.that("Enter does not pass a room by in which nothing was done yet", p.at() == ("game", 0, False), p.at())
    p.runs()
    p.that("a room is done by what is so, however it came to be", p.is_at("game", 0, True) and p.says_that("cannot see a single file of yours"), (p.at(), p.says()))
    p.on()
    p.that("Enter goes on to the next", p.is_at("money", 0, False), p.at())
    p.changes("dry", "no"), p.changes("dry", "no")  # a native one asks once whether one means it
    p.that("what the game keeps is looked at", p.is_at("money", 1, False), (p.at(), p.says()))
    p.changes("count", "4000")
    p.that("too little is not enough", own.stays(lambda: p.at() == ("money", 1, False), 1), p.at())
    p.changes("count", "9999")
    p.that("and enough is, whoever did it", p.is_at("money", 1, True) and p.says_that("while it runs"), (p.at(), p.says()))
    p.on()
    live = lambda: next((x for x in t.shows()["places"] if x["what"] == "live"), {"words": "", "spots": []})  # noqa: E731
    p.that("the next thing opens the place Live, with the one value in sight that it is about, and lit", p.is_at("money", 2, False) and t.until(lambda: "\n> \u2192 kind" in live()["words"]) and "count" not in live()["words"] and "other values" in live()["words"], live()["words"])
    p.that("and the keys stay at the line", t.shows()["at"] == "you", t.shows()["at"])
    spot = rests(lambda: next((s for s in live()["spots"] if s[0].startswith("[kind")), None))
    t.pull(spot[1], spot[2], spot[1] + t.shows()["letters"] * 0.55 * 4, spot[2])
    p.that("its box dragged by a few letters, and it is another", p.is_at("money", 2, True), (p.at(), live()["words"]))
    other = rests(lambda: next((s for s in live()["spots"] if "other values" in s[0]), None))
    t.click(other[1], other[2])
    p.that("all the others are a click away", t.until(lambda: "count" in live()["words"]), live()["words"][:300])
    t.key(apart.ENTER) if time.sleep(1) is None else None
    p.that("Enter goes on from there too, and the place goes with the room", p.is_at("breath", 0, False) and t.until(lambda: not any(x["what"] == "live" for x in t.shows()["places"])), (p.at(), [x["what"] for x in t.shows()["places"]]))
    p.that("the key is named as it is set", p.says_that(own.hotkey()), (own.hotkey(), p.says()))
    p.key()
    p.that("that key puts all of it away, and a strip says how it is had back", t.until(lambda: not t.shown() and p.game() is None) and until(lambda: strip(p), 4), (t.shown(), p.order()))
    p.key()
    p.that("once more, and it is there again and the strip gone; and that was it", t.until(lambda: t.shown() and p.game()) and until(lambda: not strip(p), 4) and p.is_at("breath", 0, True), (p.at(), p.order()))
    p.on()
    p.is_at("restart", 0, False)
    p.down()
    p.that("while nothing runs, nothing is done", own.stays(lambda: p.at() == ("restart", 0, False), 1), p.at())
    p.up()
    p.that("another session, with the game in it: everything ended, and everything began", p.is_at("restart", 0, True, seconds=20), (p.at(), p.says()))
    p.on()
    p.that("for the places the game steps aside", p.is_at("letters", 0, False) and t.until(lambda: p.game() is None), (p.at(), p.order()))
    was = [x["what"] for x in t.shows()["places"]]
    title = next(x for x in t.shows()["places"] if x["what"] == "letters")["box"]
    other = next(x for x in t.shows()["places"] if x["what"] == "agents")["box"]
    t.pull(title[0] + 90, title[1] + 10, other[0] + other[2] / 2, other[1] + other[3] - 30)
    p.that("a place that was moved", p.is_at("letters", 1, False), (p.at(), was, [x["what"] for x in t.shows()["places"]]))
    t.key(Z, apart.ALT, apart.SHIFT)
    p.that("and is back", p.is_at("letters", 1, True), (p.at(), [x["what"] for x in t.shows()["places"]]))
    p.on()
    p.is_at("colours", 0, False)
    t.enter("theme dark", sees="This is dark")
    p.that("the same colours are no others", own.stays(lambda: p.at() == ("colours", 0, False), 0.6), p.at())
    t.enter("theme ember", sees="This is ember")
    p.that("others are", p.is_at("colours", 0, True), p.at())
    p.on()
    p.that("the last room says where one goes on", p.is_at("door", 0, False) and p.says_that("quests") and p.says_that("begin") and p.says_that("add claude"), p.says())
    p.on()
    p.that("and is the end of it: the game is there again, and nothing of the tour is kept", t.until(lambda: not p.says() and p.game()) and not os.path.exists(kept(p)), (p.says(), p.order()))


def strip(p):
    """The one that stands while all else is away: it has no title, and is told by its class."""
    import ctypes as C
    found = []

    def one(h, _):
        name = C.create_unicode_buffer(80)
        apart.u.GetClassNameW(apart.W.HWND(h), name, 80)
        if name.value == "WeaverOS way back" and apart.u.IsWindowVisible(apart.W.HWND(h)):
            found.append(h)
        return True
    each = C.WINFUNCTYPE(apart.W.BOOL, apart.W.HWND, apart.W.LPARAM)(one)
    p.there(lambda: apart.u.EnumDesktopWindows(p.desktop.handle, each, 0))
    return bool(found)


def covers(a, b):
    return a[0] < b[2] and a[2] > b[0] and a[1] < b[3] and a[3] > b[1]


def stands(p):
    """Where the game is while one is in a room: clear of what one has to read."""
    t = p.begin()
    p.runs()
    h, big = p.handle("check-lively"), (0, 0, 1900, 1000)
    p.t.put_window(h, *big)
    until(lambda: p.game() and p.game()[2] >= 1890, 5)
    before = p.game()
    t.enter("tour money", sees="tour money")
    p.is_at("money", 0, False)

    def clear():
        g, top = p.game(), t.shows().get("tour_top", 0)
        x, y, w, tall = t.shows()["row_box"]
        return g and g[3] <= top + 12 and not covers(g, (x, y - 20, x + w, y + tall))
    p.that("one that would cover all of it stands over the line and the tour's own rows, and smaller", t.until(clear) and p.game()[2] - p.game()[0] < 1850, (p.game(), t.shows()["row_box"], t.shows().get("tour_top")))
    shape = (before[2] - before[0]) / (before[3] - before[1])
    p.that("in the shape that it had", abs((p.game()[2] - p.game()[0]) / (p.game()[3] - p.game()[1]) - shape) < 0.08, (before, p.game()))
    first = p.game()
    with open(os.path.join(p.data, "screens.txt"), "w") as f:
        f.write("0 0 1920 1080 150 LAP0001-1\n")
    p.that("on a screen of 150 %, where all is larger, too", t.until(lambda: t.shows()["letters"] == 24) and t.until(lambda: p.game() != first) and t.until(clear), (p.game(), t.shows()["row_box"], t.shows().get("tour_top")))
    os.remove(os.path.join(p.data, "screens.txt"))
    t.until(lambda: p.game() == first)
    p.t.put_window(h, 40, 60, 600, 400)
    time.sleep(1)
    p.that("it stays where a hand puts it", p.game()[:2] == (40, 60), p.game())
    t.key(apart.ESCAPE)
    p.that("Escape leaves the tour, and the game stands where it came from", t.until(lambda: not p.says()) and t.until(lambda: abs(p.game()[2] - before[2]) < 3 and abs(p.game()[1] - before[1]) < 3), (before, p.game()))


def leaves(p):
    """What it leaves, and the one key that takes that away."""
    t = p.begin()
    p.runs()
    t.enter("tour letters", sees="tour letters")
    p.is_at("letters", 0, False)
    was = [x["what"] for x in t.shows()["places"]]
    t.enter("face quiet", sees="face quiet")
    p.that("the places are arranged otherwise in it", p.is_at("letters", 1, False) and [x["what"] for x in t.shows()["places"]] != was, [x["what"] for x in t.shows()["places"]])
    t.key(apart.ESCAPE)
    t.until(lambda: not p.says())
    p.that("left with Escape it is kept where one was", os.path.exists(kept(p)) and json.load(open(kept(p), encoding="utf-8"))["room"] == "letters" and "`tour` goes on where you were" in t.said(), t.said()[-200:])
    t.enter("tour", sees="tour")
    p.that("and `tour` goes on there", p.is_at("letters", 0, False), p.at())
    t.enter("tour 6", sees="tour 6")
    p.that("a room can be entered by its number", p.is_at("colours", 0, False), p.at())
    t.enter("theme ember", sees="This is ember")
    p.is_at("colours", 0, True)
    p.on()
    p.is_at("door", 0, False)
    time.sleep(1)
    t.key(DELETE)
    p.that("one key asks whether all that it left is to go", p.says_that("[Enter] Yes, all of it") and p.says_that("as it was before the tour"), p.says())
    time.sleep(1)
    t.key(apart.ESCAPE)
    p.that("no is no", p.says_that("[Delete]") and t.shows()["theme"] == "ember", (p.says(), t.shows()["theme"]))
    time.sleep(1)
    t.key(DELETE)
    p.says_that("[Enter] Yes, all of it")
    p.on()
    p.that("yes is all of it: the colours, the strip", t.until(lambda: not p.says() and t.shows()["theme"] == "dark" and not t.shows()["full"]), (p.says(), t.shows()["theme"], t.shows()["full"]))
    t.key(F11)
    p.that("and the places", t.until(lambda: t.shows()["full"] and [x["what"] for x in t.shows()["places"]] == was), (was, [x["what"] for x in t.shows()["places"]]))
    p.that("a game that nobody installed for the tour is not touched", GAME in p.windows(), p.windows())
    p.s.guest("close", GAME, who="joshua"), p.s.guest("unload", GAME, who="joshua")
    has = lambda: GAME in p.s.guest("apps", who="joshua")  # noqa: E731

    def through():
        t.enter("tour door", sees="tour door"), p.is_at("door", 0, False), time.sleep(1)
        t.key(DELETE), p.says_that("[Enter] Yes, all of it"), p.on(), t.until(lambda: not p.says())
    game = apps.make(os.path.join(p.data, "zips"), "1.0", name=GAME, kind="native")
    t.enter("tour door", sees="tour door"), p.is_at("door", 0, False)
    p.s.guest("take", game, who="joshua")
    p.that("one that came while the tour went on", until(has, 10), p.s.guest("apps", who="joshua"))
    through()
    p.that("goes with it", until(lambda: not has(), 10), (p.s.guest("apps", who="joshua"), t.said()[-300:]))
    p.s.guest("take", game, who="joshua"), until(has, 10)
    through()
    p.that("and one that was there before stays, which is said", own.stays(has, 1.5) and "was here before, and stays" in t.said(), (p.s.guest("apps", who="joshua"), t.said()[-300:]))


def anew(p):
    """`restart` ends the very program that shows the tour: the one that comes in its place goes on with it."""
    os.environ["WEAVEROS_CHECK_TOUR"] = os.path.join(p.data, "tour.json")
    book(p)
    p.write("settings.json", json.dumps({"name": "joshua", "prose_to": "vision", "hotkey": own.hotkey()}))
    p.s.write("session.args", "--headless\n--developer\n")
    with open(os.path.join(p.data, "config.txt"), "w", encoding="utf-8") as f:
        f.write("sound = no\nhotkey = %s\n" % own.hotkey())  # which reaches a session that a keeper starts, too
    t = p.t.start()
    says = lambda: [row[0] for row in t.shows().get("tour", [])]  # noqa: E731
    try:
        t.until(lambda: "No session is up here" in t.said())
        t.enter("start", "start: done", 30), t.until(t.let_in, 15)
        t.enter("load %s %s" % (GAME, p.s.lib(LIVELY, GAME + ".dll")), sees="'%s' is loaded" % GAME)
        t.enter("tour restart", sees="tour restart")
        t.until(lambda: t.shows().get("tour_room") == "restart")
        t.enter("restart", "restart")
        p.that("another terminal comes in its place, in the same room", t.became_another(40) and t.until(t.let_in, 20) and t.until(lambda: t.shows().get("tour_room") == "restart", 10), (t.said()[-300:], says()))
        p.that("which is done, as everything began anew", t.until(lambda: t.shows().get("tour_done") is True, 20) and any("same wave" in row for row in says()), says())
        time.sleep(1)
        t.key(apart.ESCAPE)
        t.until(lambda: not says())
        t.enter("restart", "restart")
        p.that("a tour that one has left does not come back by itself", t.became_another(40) and t.until(t.let_in, 20) and own.stays(lambda: not says(), 1), says())
    finally:
        if not t.running():
            t.start()
        t.enter("stop", "stop: done", 20)


def words(p):
    t = p.begin()
    t.enter("tour cellar", sees="has no room called")
    p.that("a room that is not there is said to be so, with those that are", all("`tour %d`" % n in t.said() for n in range(1, len(p.book["rooms"]) + 1)) and not p.says(), t.said()[-500:])
    t.key(F3)
    t.until(lambda: any(x["what"] == "help" for x in t.shows()["places"]))
    page = lambda: next((x for x in t.shows()["places"] if x["what"] == "help"), {"words": "", "spots": []})  # noqa: E731
    p.that("the first page of help has it", t.until(lambda: p.book["title"] in page()["words"]), page()["words"][:600])
    for _ in range(60):  # to where it can be seen in a low window
        if "> " + p.book["title"] in page()["words"]:
            break
        t.key(apart.DOWN), time.sleep(0.05)
    time.sleep(0.3)
    spot = next(s for s in page()["spots"] if p.book["title"] in s[0])
    t.click(spot[1], spot[2])
    p.that("and a click there begins it", p.is_at("game", 0, False) and not page()["words"], (p.at(), page()["words"][:200]))
    p.that("over the whole screen", t.until(lambda: t.shows()["full"] and t.shows()["tall"] > 700 and t.shows()["tour_top"] > 700), ({k: t.shows().get(k) for k in ("full", "tall", "tour_top", "rests")}, t.window()))
    row, letter = next(r for r in t.shows()["tour"] if "get field" in r[0]), t.shows()["letters"] * 0.55 * 1.1
    t.click(26 + letter * 8, row[2] - row[3] / 4)  # "Type get field": in the middle of the line, in the first of two rows
    p.that("a line in it goes onto the prompt by a click, and is not entered", t.until(lambda: t.shows()["line"] == "get field") and "is on its way" not in t.said(), (t.shows()["line"], row))
    t.key(apart.ENTER, apart.CTRL)
    t.clear()
    time.sleep(1)
    t.key(RIGHT)
    p.that("the arrow passes a room by", p.is_at("money", 0, False), p.at())
    p.that("where the game is not open it is said how it is had", p.says_that("get field has it here"), p.says())
    t.type("status")
    t.until(lambda: "shows" in t.row())
    t.key(apart.ESCAPE)
    p.that("Escape with something on the line does not leave it", own.stays(lambda: p.at() == ("money", 0, False), 0.6), p.at())
    t.clear()


def net(p):
    """A PC that is not on the internet: the game cannot be had, and the tour says so where one looks."""
    p.s.asks += ["--stand-in", "http://127.0.0.1:%s" % own.port()]  # where nobody listens
    if not p.s.start(asking=True):
        raise RuntimeError(p.s.last_words())
    t = p.begin()
    says = lambda: " | ".join(row[0] for row in t.shows().get("tour", []))  # noqa: E731
    t.enter("tour", sees="tour")
    t.until(lambda: "get field" in says())
    t.gives("get field")
    p.that("without a network the first room says so, and how one goes on", t.until(lambda: "GitHub cannot be reached just now" in says() and "tour goes on here" in says(), 30), (says(), t.said()[-300:]))
    p.that("and nothing is asked", p.s.asked() == [], p.s.asked())


PARTS = {"rooms": (rooms, {}), "stands": (stands, {}), "leaves": (leaves, {}), "anew": (anew, {"up": False}), "words": (words, {}), "net": (net, {"up": False})}

if __name__ == "__main__":
    sys.exit(own.tried(lambda name, **how: (Part if name in ("anew", "net") else Walk)(name, **how), PARTS))
