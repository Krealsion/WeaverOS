"""live: what a running application keeps is seen, and one value of it is changed while it runs, by a person, and taken back.

For session/live.cpp and inside.cpp, `may(...)` of Zengine where it is there, and terminal/live_place.cpp.
"""
CHECK = {"seconds": 60, "parts": {"seen": {}, "changed": {}, "falls": {"needs": ["box"]}, "given": {"needs": ["box"]}, "native": {}, "back": {}, "ends": {}, "waits": {}, "limits": {}, "later": {"needs": ["desk", "box"]}, "place": {"needs": ["desk"]}, "hand": {"needs": ["desk"]}, "arranged": {"needs": ["desk"]}, "out": {"needs": ["desk", "windows"]}}}

import json
import os
import re
import shutil
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import face  # noqa: E402
import panels  # noqa: E402
import terminal  # noqa: E402
import trial  # noqa: E402
from terminal import apart  # noqa: E402
from trial import PIECE, REPO, Check, own, system, until, where  # noqa: E402

sys.path.insert(0, os.path.join(REPO, "kit", "mcp"))
import agent  # noqa: E402 - the MCP's own client, for a look that waits

LIVELY = os.path.join(os.path.dirname(PIECE), "check-lively" + os.path.splitext(PIECE)[1])
BOXED = os.path.join(REPO, "build", "pieces", "check-lively.wasm")


class Part(Check):
    """A session with a person in it, an agent, and an application that goes on by itself."""

    def __init__(self, name, library=LIVELY):
        super().__init__()
        self.s = trial.Trial("live-" + name)
        self.s.write("guests.json", {"listen": self.s.port, "guests": [{"name": "joshua", "credential": "secret-of-joshua", "person": True}, {"name": "ada", "credential": "secret-of-ada"}]})
        self.that("the session starts", self.s.start(), self.s.last_words())
        self.library = self.s.lib(library, "lively" + os.path.splitext(library)[1])
        self.s.guest("load", "lively", self.library)
        self.that("and the application in it", until(lambda: self.s.runs("lively")), self.s.guest("notes"))

    def end(self):
        self.s.stop()

    def live(self, *words, who="joshua"):
        return self.s.guest("live", "lively", *words, who=who).strip()

    def value(self, path, who="joshua"):
        """What stands there, as it is shown; None when there is no such field."""
        name = path.split("/")[-1]
        for row in self.live(path, who=who).splitlines():
            m = re.match(r" *%s +(yes or no|whole number|number|words|colour|list|group|nothing)(?: +(.*?))?(?:   \(.*)?$" % re.escape(name), row)
            if m:
                return m.group(2) or ""
        return None

    def told(self):
        """That a native one may end the session: said once, and nothing is done by it."""
        return self.live("count", "4") + self.live("count", "4")


def seen(p):
    said = p.live()
    p.that("each field has its name, its kind and its value", re.search(r"^count +whole number +3$", said, re.M) and re.search(r"^dry +yes or no +yes$", said, re.M) and re.search(r"^sky +colour +#3a7bd5$", said, re.M)
           and re.search(r"^words +words +hello$", said, re.M) and re.search(r"^row +list +3 items$", said, re.M) and re.search(r"^  2 +whole number +3$", said, re.M), said)
    first = float(p.value("ball"))
    p.that("one that goes on is another each time", until(lambda: float(p.value("ball")) != first, 5), first)
    p.that("a name that would lead elsewhere is shown, and is not to be changed", said.count("its name cannot be pointed at") == 4 and "\nnext" not in said and "\u202e" not in said, said)
    p.that("and what stands under it either", "there is no 'lies/a/b' in" in p.live("lies/a/b", "7"), p.live("lies/a/b", "7"))
    p.that("signs that would steer a console are taken out", "\x1b" not in said, repr(said[-900:]))
    p.that("what is very deep is cut, and that is said", "there is more than is shown" in said and said.count("\n") < 80, said[-300:])
    other = p.live(who="ada")
    p.that("an agent hears what there is, and of which kind", re.search(r"^secret +words *$", other, re.M) and "is for a person to see" in other, other)
    p.that("and nothing of what stands in it", "under the mat" not in other and "#3a7bd5" not in other and not re.search(r"^(count|ball|half) .*\d", other, re.M), other)
    refused = p.live("count", "9", who="ada")
    p.that("nor does it change anything", "refused: only a person changes" in refused and p.value("count") == "3", refused)
    p.told()
    p.that("nor hears of what to, in the list and in the notes", "changed live: 1. count was , set to " in p.live(who="ada") and "changed count live" in p.s.guest("notes", "lively", who="ada") and "to 4" not in p.s.guest("notes", "lively", who="ada"),
           p.live(who="ada")[-200:] + p.s.guest("notes", "lively", who="ada"))
    p.that("nor takes it back, nor keeps it", all("refused: only a person" in p.live(w, who="ada") for w in ("back", "keep")) and p.value("count") == "4", p.live("back", who="ada"))
    p.that("of one that is not open it says so", "nothing called 'nobody' is open" in p.s.guest("live", "nobody", who="joshua"), p.s.guest("live", "nobody", who="joshua"))


def changed(p):
    first = p.live("count", "4")
    p.that("a native one is warned of once, and nothing is changed yet", "CAREFUL: 'lively' is native" in first and p.value("count") == "3", first)
    said = p.live("count", "4")
    p.that("then a value is another, and its window shows it at once", "count of lively is 4 now, and was 3" in said and "Count 4" in p.s.guest("read", "lively"), said + p.s.guest("read", "lively"))
    for path, to, shows in (("half", "0.25", "0.25"), ("half", "0.1", "0.1"), ("narrow", "255", "255"), ("dry", "no", "no"), ("words", "two words", "two words"), ("sky", "#102030", "#102030"), ("row/2", "-9", "-9"), ("weather", "0", "0"), ("lies/plain", "40", "40")):
        said = p.live(path, to)
        is_ = p.value(path) or ""
        p.that("%s is %s" % (path, to), " now, and was " in said and (is_ == shows or is_.startswith(shows + "0")), (said, is_))
    p.that("also what is drawn from a list", "Row -9" in p.s.guest("read", "lively"), p.s.guest("read", "lively"))
    for path, to, why in (("count", "many", "it is a whole number, and not 'many'"), ("count", "4.5", "it is a whole number, and not '4.5'"), ("dry", "perhaps", "it is yes or no"), ("sky", "blue", "it is a colour"), ("half", "inf", "it is a number"),
                          ("row", "[]", "whose parts are changed one by one"), ("narrow", "256", "'lively' did not take it: narrow is 255 as before, and 256 does not fit there"), ("narrow", "-1", "does not fit there"),
                          ("nothing", "1", "there is no 'nothing' in 'lively' now"), ("row/3", "1", "there is no 'row/3'"), ("lies/empty", "1", "it is a nothing"), ("count", "4", "count is 4 already")):
        said = p.live(path, to)
        p.that("%s is not %s, and it says why" % (path, to), "refused: " in said and why in said, said)
    said = p.live("sum", "1000")
    p.that("one that is worked out anew does not stay, and that is said", until(lambda: "it works this out anew at each step" in p.live("sum") or "made" in said, 5) and p.value("sum") == "8", said + p.live("sum"))
    said = p.live("leaves", "1")
    p.that("one at which it would end is not so for more than a moment", "'lively' cannot bear leaves as 1: it wants to end by it, and has 0 again" in said and p.value("count") == "4", said)
    first = p.value("ball")
    p.that("and it goes on", until(lambda: p.value("ball") != first, 5) and p.value("leaves") == "0", p.s.guest("status"))
    p.live("leaves", "2")
    p.that("nor one at which it ends a moment later", until(lambda: p.value("leaves") == "0", 6) and "it wanted to end right after leaves was changed live" in p.s.guest("notes", "lively"), p.live() + p.s.guest("notes", "lively"))
    first = p.value("ball")
    p.that("and then too it goes on", until(lambda: p.value("ball") != first, 5), p.s.guest("status"))
    before = float(p.value("ball"))
    said = p.live("ball", "10.5")
    p.that("one that goes on by itself goes on from there", " now, and was " in said and float(p.value("ball")) != before, said)


def limits(p):
    """What its maker said that a value may be, where the Zengine that it is built with has a word for that."""
    p.told()
    if "one of" not in p.live("kind"):
        said = p.live("kind", "99")
        return p.that("this Zengine has no such word yet, and any number is taken that fits its field", "kind of lively is 99 now, and was 1" in said, said)
    p.that("its limits stand beside each", "(one of Daisy, Tulip, Poppy)" in p.live("kind") and "(-20 to 40)" in p.live("warm") and "only to be read" in p.live("most"), p.live())
    for path, to, why in (("kind", "99", "it is one of Daisy, Tulip, Poppy, which are 0 to 2, and not 99"), ("kind", "-5", "and not -5"), ("kind", "Rose", "and not 'Rose'"), ("warm", "41", "it goes from -20 to 40, and 41 is outside"),
                          ("most", "1", "its maker says that it is only to be read")):
        said = p.live(path, to)
        p.that("%s is not %s, and nothing is tried" % (path, to), "refused: " in said and why in said, said)
    p.that("a number is written by its name", "kind of lively is Poppy (2) now, and was Tulip (1)" in p.live("kind", "poppy") and p.value("kind") == "2", p.live("kind"))
    p.that("and what fits is taken as always", "warm of lively is 40 now" in p.live("warm", "40"), p.live("warm"))


def falls(p):
    said = p.live("place", "99")
    p.that("what it cannot bear is not so for more than a moment, and it says so", "'lively' cannot bear place as 99: it fell by it, and has 3 again" in said and p.s.runs("lively") and p.value("place") == "3", said)
    for i in range(6):
        p.live("place", str(99 + i))
    p.that("as often as one likes, and that is not its own trouble", "TROUBLE" not in p.s.guest("notes", "lively") and p.s.runs("lively") and p.value("place") == "3" and "changed live" not in p.live(), p.live()[-300:])
    p.live("count", "7")
    p.that("and a value that it does bear is taken after that", p.value("count") == "7", p.value("count"))
    said = p.live("later", "1")
    p.that("one that it falls by a moment later is taken at first", "later of lively is 1 now" in said, said)
    p.that("and is as it was before once it fell", until(lambda: p.value("later") == "0" and "later" not in p.live().split("changed live: ", 1)[-1], 6) and "it fell right after later was changed live" in p.s.guest("notes", "lively"), p.live()[-200:] + p.s.guest("notes", "lively"))
    time.sleep(1)
    p.that("it goes on, with all else as it was", p.s.runs("lively") and p.value("count") == "7", (p.s.guest("status"), p.value("count")))


def aside(p):
    """What it kept, and could not begin with."""
    folder = os.path.join(p.s.home, "held")
    return sorted(f for f in os.listdir(folder) if f.startswith("lively.held.refused-"))


def given(p):
    """It falls as it is given back what it kept, and nothing else goes with it."""
    p.live("count", "7")
    for i in range(6):
        said = p.live("shelf", str(99 + i))
    p.that("a value that it cannot begin with is not so either, however often", "'lively' cannot bear shelf as 104: it fell by it, and has 2 again" in said and p.s.runs("lively") and p.value("shelf") == "2", (said, p.s.last_words()))
    p.that("all else that it keeps is as it was", p.value("count") == "7" and "TROUBLE" not in p.s.guest("notes", "lively"), (p.value("count"), p.s.guest("notes", "lively")))
    p.live("later", "1")
    p.that("and one that it falls by a moment later goes as before", until(lambda: p.value("later") == "0" and p.value("count") == "7", 6), p.live()[-300:])

    time.sleep(3.3)  # what was changed live just now is held to be the cause of a fall, and this one shall not be
    p.s.guest("do", "lively", "press:B")  # it goes on with that itself; the next one, made of what it keeps, does not
    p.that("it keeps something that it could not begin with", until(lambda: p.value("shelf") == "99", 5), p.value("shelf"))
    p.s.guest("do", "lively", "press:T")
    p.that("it falls, and is stopped, and that is said", until(lambda: "is stopped now" in p.s.guest("notes", "lively"), 8), p.s.guest("notes", "lively"))
    said = p.s.guest("reload", "lively")
    p.that("`reload` begins it anew without that, and says where it is now", "begins anew" in said and "lively.held.refused-" in said and until(lambda: p.s.runs("lively") and p.value("shelf") == "2" and p.value("count") == "3", 8), (said, p.live()[-300:]))
    p.that("which is there", len(aside(p)) == 1, aside(p))
    p.that("and it goes on as any other", "count of lively is 5" in p.live("count", "5"), p.value("count"))

    p.s.guest("do", "lively", "press:B")
    until(lambda: p.value("shelf") == "99", 5)
    said = p.s.guest("reload", "lively")
    p.that("so it does when it had not even fallen yet", "begins anew" in said and len(aside(p)) == 2 and until(lambda: p.value("shelf") == "2", 8), (said, aside(p)))

    p.s.guest("do", "lively", "press:B")
    until(lambda: p.value("shelf") == "99", 5)
    file = os.path.join(p.s.home, "lively.wasm")
    with open(p.library, "rb") as f, open(file, "wb") as to:
        to.write(f.read() + b"\x00\x04\x03new")  # a part of a module that nobody reads: other code by its sum
    said = p.s.guest("reload", "lively", file)
    p.that("newer code that falls over what the one before kept is not put in its place", "the old code goes on" in said and p.s.runs("lively"), said)

    p.s.guest("keep")
    p.s.guest("shutdown", "to begin again", who="joshua")
    until(lambda: p.s.proc.poll() is not None, 15)
    p.that("the session starts with such a one in it", p.s.start(), p.s.last_words())
    p.that("which begins as if nothing had been kept, and that is set aside", until(lambda: p.s.runs("lively") and p.value("shelf") == "2", 10) and aside(p), (p.live()[-300:], aside(p), p.s.guest("notes", "lively")))
    p.that("through all of it the session never went", p.s.proc.poll() is None and "could not go on" not in p.s.read("said.txt"), p.s.last_words())


def later(p):
    """One that it falls by a moment after it was said that it is so: that is said as well, to whoever changed it."""
    t = p.begin()
    t.enter("live lively later 1", sees="later of lively is 1 now")
    p.that("in one sentence, once it fell, and that it goes on", t.until(lambda: "lively fell a moment after its later was made 1. It goes on, with 0 as before" in " ".join(t.said().split()), 8), t.said()[-400:])
    time.sleep(1)
    p.that("and no second time", " ".join(t.said().split()).count("fell a moment after") == 1, t.said()[-400:])
    t.enter("live lively place 99", sees="cannot bear place as 99")
    time.sleep(1)
    p.that("one that never was so has its answer, and no more", " ".join(t.said().split()).count("a moment after") == 1, t.said()[-400:])


def native(p):
    p.told()
    file, n = os.path.join(p.s.home, "held", "lively.held"), 5
    with open(file, "rb") as f:
        was = f.read()
    end = time.time() + 16  # what is kept is put down every fifteen seconds
    while time.time() < end:
        p.live("count", str(n))
        n += 1
        time.sleep(0.8)
    with open(file, "rb") as f:
        p.that("while a value is being changed, what a native one kept before the first of it stands", f.read() == was, (len(was), os.path.getsize(file)))
    p.s.guest("keep")
    with open(file, "rb") as f:
        p.that("but for who says that it is to be kept now", f.read() != was, p.s.guest("notes"))
    p.live("count", "4")
    p.s.guest("live", "lively", "place", "77", who="joshua")
    ended = until(lambda: p.s.proc.poll() is not None, 15)
    p.that("a native one ends the session by what it cannot bear", ended, p.s.guest("status"))
    if not ended:
        return
    p.that("which begins again", p.s.start(), p.s.last_words())
    p.that("with it, and with what it had before", until(lambda: p.s.runs("lively") and p.value("place") == "3" and p.value("count") == "4", 10), p.live()[-300:])
    notes = p.s.guest("notes", "lively")
    p.that("it is said by what, and it is not counted against it", "it brought the session down right after place was changed live" in notes, notes)
    said = p.live("place", "77")
    p.that("the same is not tried again", "brought the session down by just that before" in said and p.s.proc.poll() is None, said)
    for i in range(2):
        p.s.guest("live", "lively", "place", str(80 + i), who="joshua")
        if until(lambda: p.s.proc.poll() is not None, 15):  # one that did not end is not begun a second time
            p.s.start()
    p.live("later", "1")
    if until(lambda: p.s.proc.poll() is not None, 15):
        p.s.start()
    p.that("one that it falls by a moment later is as it was before, and stands in no list", until(lambda: p.value("later") == "0", 10) and "later was" not in p.live()
           and "later was changed live, and is as it was before" in p.s.guest("notes", "lively"), p.live()[-300:] + p.s.guest("notes", "lively"))
    p.that("nor is it left out after several", until(lambda: p.s.runs("lively"), 10), p.s.guest("status"))
    listed = p.live()
    p.that("the list has what stands, and no more", "count was 3, set to 4 by joshua" in listed and "place was" not in listed, listed[-300:])


def back(p):
    p.told()
    p.that("one word takes back the last", "count of lively is 3 again" in p.live("back") and p.value("count") == "3", p.value("count"))
    p.that("and then there is nothing", "nothing of 'lively' was changed live" in p.live("back"), p.live("back"))
    p.live("count", "4")
    p.s.guest("do", "lively", "press:G")  # nothing of its own: only a step
    p.live("words", "one"), p.live("half", "0.75")
    p.that("each stands in the list, with from what and by whom", p.live().count("changed live: ") == 3 and re.search(r"count was 3, set to 4 by joshua at \d{4}-", p.live()), p.live()[-400:])
    p.that("which is there for all of them at once", p.s.guest("live", who="joshua").count("lively: ") == 3, p.s.guest("live", who="joshua"))
    n = re.search(r"changed live: (\d+)\. count", p.live()).group(1)
    p.that("one is taken back by its number", "count of lively is 3 again" in p.live("back", n) and p.value("words") == "one", p.live()[-300:])
    p.that("one is kept, and stands no more", "is its own from now on" in p.live("keep") and p.value("half") == "0.75" and p.live().count("changed live: ") == 1, p.live()[-300:])
    p.live("speed", "0"), p.live("ball", "50.5")
    p.live("speed", "100")
    time.sleep(0.3)
    said = p.live("back", re.search(r"changed live: (\d+)\. ball", p.live()).group(1))
    p.that("where another value stands by now it says so first", "by now, and not the 50.5 that was set" in said and "once more does that" in said, said)
    said = p.live("back", re.search(r"changed live: (\d+)\. ball", p.live()).group(1), "--sure")
    p.that("and then does it", "ball of lively is " in said and "again" in said, said)
    p.live("count", "5"), p.live("count", "6"), p.live("words", "two")
    p.that("all of them at once", "taken back" in p.live("back", "--all", "--sure") and p.value("count") == "3" and p.value("words") == "hello" and "changed live" not in p.live(), p.live()[-300:])
    p.live("speed", "0")
    p.live("count", "9")
    p.s.guest("reload", "lively", p.s.lib(PIECE, "other" + os.path.splitext(PIECE)[1]))
    p.that("after a new build it has other fields", until(lambda: p.value("best") is not None, 8), p.live())
    said = p.live("back", re.search(r"changed live: (\d+)\. speed", p.live()).group(1))
    p.that("and what it has no field for any more is said, and goes from the list", "there is no 'speed' in 'lively' any more" in said and "speed" not in p.live(), said)
    p.that("while what it still has, and is another there, is taken back once one is sure", "by now, and not the 9" in p.live("back") and "count of lively is 3 again" in p.live("back", "--sure") and p.value("count") == "3", p.live())


def ends(p):
    p.told()
    p.s.stop()
    p.that("the session starts again", p.s.start(), p.s.last_words())
    p.that("the change stands, and in the list too", until(lambda: p.value("count") == "4", 8) and "count was 3, set to 4 by joshua" in p.live(), p.live()[-300:])
    cores = os.path.join(p.s.home, "next-core")
    os.makedirs(cores)
    core = os.path.join(cores, "a new core" + os.path.splitext(where.CORE)[1])
    shutil.copyfile(os.path.join(os.path.dirname(trial.PROGRAM), where.CORE), core)
    p.live("words", "said just before")
    said = p.s.guest("hand-over", core, "the check asks for a new core", who="joshua")
    p.that("it is handed to another core", until(lambda: "went over" in p.s.guest("notes") or "handed" in p.s.guest("notes") or p.s.runs("lively"), 20), said)
    p.that("with what was changed only just now, and the list", until(lambda: p.value("words") == "said just before" and p.live().count("changed live: ") == 2, 10), p.live()[-400:])
    p.that("from which it is taken back", "words of lively is 'hello' again" in p.live("back") and p.value("words") == "hello", p.value("words"))
    p.s.guest("unload", "lively")
    said = p.live("back")
    p.that("one that is closed says so, and the list keeps it", "'lively' is not open now" in said and "lively: count" in p.s.guest("live", who="joshua"), said)


def waits(p):
    """Who looks into it is answered when something is another, and does not have to ask again and again."""
    def rested():
        """It took all its steps, and stands."""
        until(lambda: own.stays(lambda was=p.value("ball"): p.value("ball") == was, 0.8), 20)
    p.told()
    p.s.guest("do", "lively", "press:R")
    rested()
    person, other, agents = (agent.Loom(p.s.home, n, credential="secret-of-" + n) for n in ("joshua", "joshua", "ada"))
    came = []

    def look(c, seen):
        began = time.time()
        a = c.call("living.LookLive", {"name": "lively", "seen": seen, "colour": ""}, role="living.desk", timeout=40).fields
        came.append((c, a, time.time() - began))
        return a

    def later(c, seen):
        threading.Thread(target=look, args=(c, seen), daemon=True).start()

    def answer(c):
        return next((x for x in came if x[0] is c), None)
    try:
        a, b = look(person, ""), look(agents, "")
        p.that("the first answer comes at once", a["fields"] and not a["same"] and came[0][2] < 1, came[0][2])
        came.clear()
        later(person, a["seen"]), later(agents, b["seen"])
        p.that("the next waits while nothing is another", own.stays(lambda: not came, 1.5), came)
        p.live("count", "11")
        p.that("and comes as soon as something is", until(lambda: answer(person), 2) and any(f["path"] == "count" and f["value"] == "11" for f in answer(person)[1]["fields"]), came)
        time.sleep(0.8)
        p.that("an agent does not learn from it that a value is another", not answer(agents) or not [f for f in answer(agents)[1]["fields"] if f["value"] and f["kind"] not in ("list", "group")], came)
        time.sleep(3)  # what was changed is borne by now, and nothing of that is news any more
        rested()
        came.clear()
        seen_ = look(other, "")["seen"]
        came.clear()
        later(other, seen_)
        time.sleep(0.4)
        p.s.guest("unload", "lively")
        p.that("nor does anybody wait for one that was closed", until(lambda: answer(other), 3) and "nothing called 'lively' is open" in answer(other)[1]["words"], came)
    finally:
        for c in (person, other, agents):
            c.close()


# ---- in the terminal's window ----

RIGHT, LEFT, DOWN, UP, SPACE = (79, 80, 81, 82, 44) if system.WINDOWS else ("Right", "Left", "Down", "Up", "space")


class Seat(terminal.Part):
    """A terminal in which a person sits, and the application."""

    def __init__(self, name, library=LIVELY):
        super().__init__(name)
        self.s.guest("load", "lively", self.s.lib(library, "lively" + os.path.splitext(library)[1]))

    def open(self):
        t = self.begin()
        t.key(face.F11)  # where all of it is in sight: a strip has room for a few rows
        t.until(lambda: t.shows()["full"])
        t.enter("live lively")
        self.that("`live lively` opens a place beside the line", t.until(lambda: "live" in face.what(t) and "count" in self.words()), t.shows()["places"])
        t.type("and on")
        self.that("and whoever typed that types on at the line", t.until(lambda: t.shows()["line"] == "and on" and t.shows()["at"] == "you"), (t.shows()["line"], t.shows()["at"]))
        t.clear()
        self.goes()
        return t

    def goes(self):
        """To the place, by its number."""
        self.t.key(panels.digit(face.what(self.t).index("live") + 1), apart.ALT)
        self.that("its number has the keys go there", self.t.until(lambda: self.t.shows()["at"] == "live"), self.t.shows()["at"])

    def words(self):
        return face.words(self.t, "live")

    def row(self, name):
        """The row of this field as it stands there, or nothing."""
        return next((r for r in self.words().splitlines() if re.match(r"(> |  )\S+ *%s( |$)" % re.escape(name), r)), "")

    def choose(self, name):
        """Go to its row by the arrows, whichever way it is."""
        for _ in range(60):
            rows = self.words().splitlines()
            here = next((i for i, r in enumerate(rows) if r.startswith("> ")), 0)
            to = next((i for i, r in enumerate(rows) if r == self.row(name)), None)
            if to is None or to == here:
                return to is not None
            self.t.key(DOWN if to > here else UP)
            time.sleep(0.12)
        return False

    def box(self, name, seconds=3):
        """Where its value stands in the window, the middle of the box: known a step after the row was made."""
        def there():
            return next(((s[1], s[2]) for x in self.t.shows()["places"] if x["what"] == "live" for s in x["spots"] if re.match(r"\[ *%s  " % re.escape(name), s[0]) and s[1] > 0), None)
        return own.until(there, seconds, 0.05) if seconds else there()

    def under(self, words):
        return any(words in r for r in self.words().splitlines())


def place(p):
    t = p.open()
    first = p.row("ball")
    p.that("one that goes on by itself does so here, also when nobody touches anything", own.stays(lambda: (p.row("ball"), time.sleep(0.4))[0] != p.row("ball"), 6), first)
    p.choose("ball")
    middles, lengths, end = [], set(), time.monotonic() + 4
    while time.monotonic() < end:
        spot = next((x for x in (x for w in t.shows()["places"] if w["what"] == "live" for x in w["spots"]) if x[0].startswith("[ball  ") and x[1] > 0), None)
        if spot:
            middles.append(round(spot[1])), lengths.add(len(spot[0]))
    p.that("the box that one takes hold of gets no narrower, however short the number is at a time", len(lengths) > 1 and middles == sorted(middles), (sorted(set(middles)), sorted(lengths)))
    p.s.guest("do", "lively", "press:R")
    time.sleep(7)  # both rest by now
    still = p.row("ball")
    p.that("one that rests stands still, and the window that looks into it rests too", own.stays(lambda: p.row("ball") == still, 1) and t.until(lambda: t.shows()["rests"], 6), (p.row("ball"), t.shows()["rests"]))
    p.s.guest("do", "lively", "press:G")
    p.that("and what goes on again is seen to, though nobody touched this window", t.until(lambda: p.row("ball") != still, 2), p.row("ball"))
    p.that("a row is found by the keys", p.choose("count"), p.words())
    t.key(RIGHT)
    p.that("a native one is warned of under its row, and nothing is changed yet", t.until(lambda: p.under("CAREFUL: 'lively' is native")) and "  3" in p.row("count"), p.words())
    t.key(RIGHT)
    p.that("then the right arrow makes it one more, at once, in its own window too", t.until(lambda: "  4" in p.row("count") and "was 3, by you" in p.row("count")) and until(lambda: "Count 4" in p.s.guest("read", "lively"), 3), p.words())
    p.that("the warning is gone, and the place says how many are changed", not p.under("CAREFUL") and "changed live: 1" in p.words().splitlines()[0], p.words())
    t.key(RIGHT, apart.SHIFT)
    p.that("with Shift ten more", t.until(lambda: "  14" in p.row("count") and "was 3" in p.row("count")), p.row("count"))
    t.key(apart.ENTER)
    p.that("Enter opens a line, with what stands there", t.until(lambda: "[i] 14" in p.words()), p.words())
    t.key(apart.A, apart.CTRL), t.send(1, "many"), time.sleep(0.4), t.key(apart.ENTER)
    p.that("what does not fit is refused in words, under its row, and stays as it was", t.until(lambda: p.under("it is a whole number, and not 'many'")) and t.until(lambda: "  14" in p.row("count")), p.words())
    t.key(apart.ENTER), t.until(lambda: "[i] 14" in p.words()), t.key(apart.A, apart.CTRL), t.send(1, "20"), time.sleep(0.4), t.key(apart.ENTER)
    p.that("what fits is so", t.until(lambda: "  20" in p.row("count") and "[i]" not in p.words() and not p.under("many")), p.words())
    t.key(apart.ENTER), t.until(lambda: "[i] 20" in p.words()), t.send(1, "99"), t.key(apart.ESCAPE)
    p.that("Escape leaves the line, and nothing is changed", t.until(lambda: "[i]" not in p.words()) and t.shows()["at"] == "live" and "  20" in p.row("count"), p.words())
    p.choose("dry"), t.key(SPACE)
    p.that("Space makes a yes a no", t.until(lambda: "  no" in p.row("dry") and "changed live: " in p.words()), p.words())
    time.sleep(1)
    t.send(1, "b")
    p.that("one key takes it back", t.until(lambda: "  yes" in p.row("dry") and "was" not in p.row("dry")), p.words())
    p.choose("lies")
    t.key(RIGHT)
    p.that("a group opens to the right", t.until(lambda: p.row("a/b")), p.words())
    p.choose("a/b")
    p.that("and what cannot be changed says why", t.until(lambda: p.under("its name cannot be pointed at")) and p.box("a/b", 0) is None and not p.under("write another"), p.words())
    t.key(LEFT)
    t.until(lambda: p.row("lies").startswith("> "))
    t.key(LEFT)
    p.that("and closes to the left", t.until(lambda: not p.row("a/b") and p.row("lies").startswith("> ")), p.words())
    p.that("the word of who keeps the line is as it was", t.shows()["line"] == "", t.shows()["line"])
    time.sleep(0.6)
    t.send(1, "x")
    p.that("a place in which something stands changed asks before it goes", t.until(lambda: p.under("What is to become of") and p.under("Take ")), p.words())
    time.sleep(0.6)
    t.send(1, "n")
    p.that("and stays when it is told so", t.until(lambda: p.row("count") and "20" in p.row("count")), p.words())
    time.sleep(0.6)
    t.send(1, "x"), t.until(lambda: p.under("What is to become of")), time.sleep(0.6), t.send(1, "b")
    p.that("else all is taken back, and it is gone", t.until(lambda: "live" not in face.what(t)) and until(lambda: "Count 3" in p.s.guest("read", "lively"), 3) and "Nothing is changed live" in (t.enter("live"), t.until(lambda: "Nothing is changed live" in t.said()), t.said())[2], (face.what(t), t.said()[-300:]))
    t.enter("live lively")
    t.until(lambda: p.row("count"))
    p.s.guest("reload", "lively", p.s.lib(PIECE, "other" + os.path.splitext(PIECE)[1]))
    p.that("a new build of it shows its own fields", t.until(lambda: p.row("best") and not p.row("ball")), p.words())
    p.s.guest("unload", "lively")
    p.that("and one that ends says that it is not open", t.until(lambda: p.under("nothing called 'lively' is open")), p.words())
    t.key(apart.ESCAPE), t.until(lambda: t.shows()["at"] == "you"), t.enter("live nobody")
    p.that("as one that never was", t.until(lambda: p.under("nothing called 'nobody' is open")), p.words())


def hand(p):
    t = p.open()
    p.choose("count"), t.key(RIGHT), t.until(lambda: p.under("CAREFUL")), t.key(RIGHT), t.until(lambda: "  4" in p.row("count"))
    time.sleep(1)
    t.send(1, "b"), t.until(lambda: "  3" in p.row("count"))
    x, y = p.box("count")
    t.pull(x, y, x + 60, y)
    p.that("a number is dragged to the right, and is more", t.until(lambda: "was 3, by you" in p.row("count") and int(p.row("count").split()[3]) in range(6, 14)), p.words())
    n = p.row("count").split()[3]
    p.that("its window has it, and the list has it as one change", until(lambda: "Count " + n in p.s.guest("read", "lively"), 3) and "changed live: 1" in p.words().splitlines()[0], (n, p.s.guest("read", "lively"), p.words()))
    time.sleep(1.2)
    t.click(*p.box("count"))
    p.that("a click on the value that is chosen writes it", t.until(lambda: "[i] " + n in p.words()), p.words())
    t.key(apart.A, apart.CTRL), t.send(1, "40"), time.sleep(0.4), t.key(apart.ENTER)
    p.that("and Enter sets it", t.until(lambda: "  40" in p.row("count")), p.words())
    for _ in range(10):
        t.key(RIGHT)
    p.that("a key that is pressed fast counts each time, also before the session has answered", t.until(lambda: "  50" in p.row("count")), p.row("count"))
    p.choose("ball"), time.sleep(0.3)  # so that it is in sight, on a small screen too
    x, y = p.box("ball")
    t.pull(x, y, x + 40, y)
    p.that("also one that goes on under the hand, and that is one change too", t.until(lambda: "by you" in p.row("ball")) and "changed live: 2" in p.words().splitlines()[0], p.words())
    still = p.row("ball")
    p.that("which goes on from there", t.until(lambda: p.row("ball") != still), still)
    p.choose("dry"), time.sleep(0.5)  # so that it is in sight
    at = next(s for x in t.shows()["places"] if x["what"] == "live" for s in x["spots"] if re.match(r"\W*dry  ", s[0]) and not s[0].startswith("["))
    t.key(apart.DOWN), t.until(lambda: not p.row("dry").startswith(">")), time.sleep(0.3)  # the one below it: so it stays in sight, on a small screen too
    for n in range(3):
        at = next(s for x in t.shows()["places"] if x["what"] == "live" for s in x["spots"] if re.match(r"\W*dry  ", s[0]) and not s[0].startswith("["))
        t.click(next(x for x in t.shows()["places"] if x["what"] == "live")["box"][0] + 45, at[2])  # on its name, far from its box: the click chooses it
        p.that("a click on the row of a yes or no chooses it, and changes nothing in what runs", t.until(lambda: p.row("dry").startswith(">")) and own.stays(lambda: "  yes" in p.row("dry"), 0.5), p.row("dry")) if n in (0, 2) else time.sleep(0.5)
    t.click(*p.box("dry"))
    p.that("and one in its box does", t.until(lambda: "  no" in p.row("dry")), p.row("dry"))
    p.choose("lies"), time.sleep(0.3)  # so that it is in sight
    face.click(t, "live", "lies  ")
    p.that("a click on a group opens it", t.until(lambda: p.row("a/b")), p.words())
    p.that("and what is fixed has no box to take hold of", p.choose("plain") and p.box("plain") and any(s[0].startswith("  a/b") for x in t.shows()["places"] if x["what"] == "live" for s in x["spots"]) and p.box("a/b", 0) is None, t.shows()["places"][-1]["spots"])
    t.key(F2)
    p.choose("count")
    p.that("with buttons the same can be clicked", t.until(lambda: p.under("take it back")) and face.click(t, "live", "take it back") and t.until(lambda: "was" not in p.row("count")), p.words())
    p.that("a value beside its word is of the same row", face.click(t, "live", "more") and t.until(lambda: "was" in p.row("count")), p.words())
    told = lambda: next(x for x in t.shows()["places"] if x["what"] == "live")["spots"]  # noqa: E731
    foot = lambda: min(s[2] for s in told() if s[0].startswith("[w] "))  # noqa: E731
    p.that("a row that is scrolled away is not told as one that can be clicked: what stands at the foot is there", "There is more than is shown here" in p.words() and len(told()) > 9 and all(s[2] < foot() for s in told() if re.match(r"\[ *\w+  ", s[0])),
           (foot(), [s[:3] for s in told()]))


def changed_there(p):
    """The place, with one change that stands in it."""
    t = p.open()
    p.choose("count"), t.key(RIGHT), t.until(lambda: p.under("CAREFUL")), t.key(RIGHT)
    p.that("a change stands", t.until(lambda: "  4" in p.row("count") and "changed live: 1" in p.words().splitlines()[0]), p.words())
    return t


ASKS, GONE = "What is to become of", "What you changed live stands in lively, and no place shows it any more"


def arranged(p):
    """What takes hold of places has this one too, while something stands changed in it."""
    t = changed_there(p)
    was = face.what(t)
    t.key(panels.F4)
    t.until(lambda: t.shows()["editing"] and t.shows()["chosen"] == "live")
    t.key(LEFT, apart.SHIFT)
    p.that("it is moved, and all in it goes along", t.until(lambda: face.what(t) != was) and "  4" in p.row("count") and not p.under(ASKS), (was, face.what(t), p.words()))
    was, one, other = face.what(t), panels.settled(t, "live"), panels.settled(t, "status")
    panels.drag(t, panels.inside(t, "live"), panels.inside(t, "status"))
    p.that("it changes places with another", t.until(lambda: panels.settled(t, "live")[:2] == other[:2] or face.what(t) != was) and "changed live: 1" in p.words().splitlines()[0], (one, other, panels.settled(t, "live"), face.what(t)))
    t.key(LEFT), t.key(RIGHT)  # an arrow goes to another, which it is not to change
    time.sleep(0.3)
    if t.shows()["chosen"] != "live":  # a click on one that is chosen already is about what is under it, and its colours
        panels.mouse(t, *panels.inside(t, "live"), 1), panels.mouse(t, *panels.inside(t, "live"), 0)
    t.until(lambda: t.shows()["chosen"] == "live")
    t.send(1, "x")
    p.that("taken out it asks first, there, and the keys are the question's", t.until(lambda: p.under(ASKS) and not t.shows()["editing"] and t.shows()["at"] == "live"), (t.shows()["editing"], t.shows()["at"], p.words()))
    time.sleep(0.6)
    t.send(1, "n")
    p.that("and stays when it is told so", t.until(lambda: p.row("count")) and "  4" in p.row("count"), p.words())
    t.key(panels.F4)
    t.until(lambda: t.shows()["editing"] and t.shows()["chosen"] == "live")
    panels.drag(t, panels.bar(t, "Letters"), panels.inside(t, "live"))
    p.that("also where something is let go on it with the mouse", t.until(lambda: p.under(ASKS)) and "live" in face.what(t), (face.what(t), t.shows()["rest_at"]))
    time.sleep(0.6)
    t.send(1, "n"), t.until(lambda: p.row("count")), t.key(panels.F4)
    t.until(lambda: t.shows()["editing"] and t.shows()["chosen"] == "live")
    t.send(1, "w"), t.until(lambda: panels.bar(t, "Agents")), t.send(1, "s")
    p.that("so it does where something else is to stand there", t.until(lambda: p.under(ASKS)) and "live" in face.what(t), (face.what(t), t.shows()["edit_bar"]))
    time.sleep(0.6)
    n = face.what(t).count("agents")
    t.send(1, "k")
    p.that("and once that is settled it stands there, unasked", t.until(lambda: "live" not in face.what(t) and face.what(t).count("agents") == n + 1) and until(lambda: "Count 4" in p.s.guest("read", "lively"), 3), face.what(t))
    p.that("nothing stands changed any more", "Nothing is changed live" in (t.key(apart.ESCAPE), t.until(lambda: t.shows()["at"] == "you"), t.enter("live"), t.until(lambda: "Nothing is changed live" in t.said()), t.said())[4], t.said()[-300:])
    t.key(apart.ESCAPE), t.until(lambda: t.shows()["at"] == "you")
    t.key(Z, apart.ALT, apart.SHIFT)
    p.that("the step taken back brings it again, with the same application in it", t.until(lambda: "live" in face.what(t) and "  4" in p.row("count")), (face.what(t), p.words(), t.shows()["notice"]))
    t.key(face.digit(face.what(t).index("live") + 1), apart.ALT)
    t.until(lambda: t.shows()["at"] == "live")
    p.choose("count"), t.key(RIGHT)
    t.until(lambda: "changed live: 1" in p.words().splitlines()[0])
    t.key(Y, apart.ALT, apart.SHIFT)
    p.that("where it goes with a step it is said that something stands, and how it is taken back", t.until(lambda: "live" not in face.what(t) and GONE in t.said()), (face.what(t), t.said()[-500:]))
    for full in (False, True):  # the places are set up anew each time, and it has been said
        t.key(face.F11), t.until(lambda: t.shows()["full"] == full)  # noqa: B023
    t.key(Z, apart.ALT, apart.SHIFT)
    p.that("and it comes back with it", t.until(lambda: "live" in face.what(t) and "  5" in p.row("count") and "changed live: 1" in p.words().splitlines()[0]), (face.what(t), p.words()))
    t.key(face.digit(face.what(t).index("live") + 1), apart.ALT)
    t.until(lambda: t.shows()["at"] == "live")
    t.key(W, apart.ALT, apart.SHIFT)
    asked = t.until(lambda: p.under(ASKS))
    time.sleep(0.6)
    t.send(1, "b")
    p.that("closed by its key it asks as well, and only once", asked and t.until(lambda: "live" not in face.what(t)) and until(lambda: "Count 4" in p.s.guest("read", "lively"), 3) and own.stays(lambda: "live" not in face.what(t), 0.6), (asked, face.what(t)))
    p.that("nor is it said once more that something stands, as nothing does", t.said().count(GONE) == 1, t.said()[-600:])


def out(p):
    """In a window of its own, and under another theme."""
    import windows
    t = changed_there(p)
    t.key(apart.ENTER, apart.ALT, apart.SHIFT)
    p.that("one key gives it a window of its own", t.until(lambda: windows.where(t).get("live", 0) > 0) and t.until(lambda: "changed live: 1" in p.words().splitlines()[0]), (windows.where(t), p.words()))
    n = windows.where(t)["live"]
    t.send(4, str(windows.window(t, n)["id"]))
    p.choose("count"), t.key(RIGHT)
    p.that("where its keys are the same", t.until(lambda: "  5" in p.row("count") and "was 3" in p.row("count")), p.words())
    first = p.row("ball")
    p.that("and what goes on goes on", t.until(lambda: p.row("ball") != first), first)
    t.send(1, "x")
    p.that("it asks there before it goes", t.until(lambda: p.under(ASKS)) and windows.where(t).get("live") == n, (windows.where(t), p.words()))
    time.sleep(0.6)
    t.send(1, "n"), t.until(lambda: p.row("count"))
    time.sleep(0.6)  # what stands there came just now, and a letter for what was there before is none for it
    t.send(1, "v"), t.until(lambda: windows.where(t).get("live") == 0)
    t.send(4, "0")
    p.that("back in the first window it has not to be asked", t.until(lambda: windows.where(t).get("live") == 0) and not p.under(ASKS) and t.until(lambda: "  5" in p.row("count")), (windows.where(t), p.words()))
    p.s.guest("do", "lively", "press:R")
    time.sleep(2.5)  # it rests by then, and what is asked about it waits

    def frame():
        """The colour at the edge of its own window."""
        file = p.s.guest("picture", "lively").split(".png")[0] + ".png"
        return colour_at(file, 1, 60)
    p.that("the frame around its window has the colour that this one has for what is to be looked at", until(lambda: frame() == t.shows()["looks"]["ask"], 5), (frame(), t.shows()["looks"]["ask"]))
    was = t.shows()["looks"]["ask"]
    t.key(apart.ESCAPE), t.until(lambda: t.shows()["at"] == "you")
    t.enter("theme light")
    other = t.until(lambda: t.shows()["looks"]["ask"] != was)
    began = time.time()
    same = until(lambda: frame() == t.shows()["looks"]["ask"], 6)
    took = time.time() - began
    p.that("and under another theme that one's, without waiting for something in it to change", other and same and took < 10, (was, frame(), t.shows()["looks"]["ask"], took))
    p.s.guest("load", "other", p.s.lib(PIECE, "other" + os.path.splitext(PIECE)[1]))
    p.s.guest("do", "other", "press:Space")
    t.enter("live other")
    p.that("another application stands in the same place", t.until(lambda: p.row("best")) and face.what(t).count("live") == 1, (face.what(t), p.words()))
    time.sleep(2)
    n = t.shows()["looked"]
    p.that("and what was waited for about the one before is not taken for its answer, again and again", own.stays(lambda: t.shows()["looked"] <= n + 2, 4), (n, t.shows()["looked"]))


def colour_at(file, x, y):
    """One pixel of a PNG as "#rrggbb", by the standard alone."""
    import struct
    import zlib
    with open(file, "rb") as f:
        b = f.read()
    i, data = 8, b""
    while i < len(b):
        n, kind = struct.unpack(">I4s", b[i:i + 8])
        part = b[i + 8:i + 8 + n]
        i += 12 + n
        if kind == b"IHDR":
            wide, _, _, of = struct.unpack(">IIBB", part[:10])
        if kind == b"IDAT":
            data += part
    each, raw = {2: 3, 6: 4}[of], zlib.decompress(data)
    size, before = wide * each, bytearray(wide * each)
    for line in range(y + 1):
        at = line * (size + 1)
        how, now = raw[at], bytearray(raw[at + 1:at + 1 + size])
        for k in range(size):
            left, up, corner = now[k - each] if k >= each else 0, before[k], before[k - each] if k >= each else 0
            if how == 4:
                p = left + up - corner
                near = min((abs(p - left), 0, left), (abs(p - up), 1, up), (abs(p - corner), 2, corner))[2]
            else:
                near = (0, left, up, (left + up) // 2)[how]
            now[k] = (now[k] + near) & 255
        before = now
    return "#%02x%02x%02x" % tuple(before[x * each:x * each + 3])


F2 = 59 if system.WINDOWS else "F2"
W, Y, Z = (26, 28, 29) if system.WINDOWS else ("w", "y", "z")
PARTS = {"seen": (seen, {}), "changed": (changed, {}), "falls": (falls, {"library": BOXED}), "given": (given, {"library": BOXED}), "native": (native, {}), "back": (back, {}), "ends": (ends, {}), "waits": (waits, {}), "limits": (limits, {}), "later": (later, {"library": BOXED}), "place": (place, {}), "hand": (hand, {}), "arranged": (arranged, {}), "out": (out, {})}

if __name__ == "__main__":
    kind = Seat if len(sys.argv) > 1 and sys.argv[1] in ("later", "place", "hand", "arranged", "out") else Part
    sys.exit(own.tried(kind, PARTS))
