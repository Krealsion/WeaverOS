"""live: what a running application keeps is seen, and one value of it is changed while it runs, by a person, and taken back.

For session/live.cpp and inside.cpp.
"""
CHECK = {"seconds": 60, "parts": {"seen": {}, "changed": {}, "falls": {"needs": ["box"]}, "native": {}, "back": {}, "ends": {}, "waits": {}}}

import json
import os
import re
import shutil
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
from trial import PIECE, REPO, Check, own, until, where  # noqa: E402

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
        self.s.guest("load", "lively", self.s.lib(library, "lively" + os.path.splitext(library)[1]))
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
        a = c.call("living.LookLive", {"name": "lively", "seen": seen}, role="living.desk", timeout=40).fields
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


PARTS = {"seen": (seen, {}), "changed": (changed, {}), "falls": (falls, {"library": BOXED}), "native": (native, {}), "back": (back, {}), "ends": (ends, {}), "waits": (waits, {})}

if __name__ == "__main__":
    sys.exit(own.tried(Part, PARTS))
