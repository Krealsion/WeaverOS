"""update: `update`, with real keys: what there is that is newer stands on a page over the window, one Enter has it, and nothing comes here
without that; how far it is stands in one row, and the newer terminal opens by itself. The clone, the agent and the web are made for it
(kit/newer/test_newer.py), and what builds there is a stand-in. For terminal/newer and newer_place. On a desktop that is not shown.
"""
CHECK = {"seconds": 60, "needs": ["desk", "git"], "parts": {"had": {}, "by_itself": {}, "nothing": {}, "not_yet": {}, "typed": {}}}

import json
import os
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "newer")]
from terminal import PROGRAM, REPO, Part, apart, own, system  # noqa: E402
from clicks import ESC  # noqa: E402
import test_newer  # noqa: E402

DOWN = 81
# What the newer one builds with: it says how far it is, waits until it may go on, and puts another terminal in the place of this one.
BUILDS = '''import os, shutil, sys, time
here = os.path.dirname(os.path.abspath(__file__))
with open(os.path.join(here, "build", "asked.txt"), "a") as f: f.write(" ".join(sys.argv[1:]) + "\\n")
while not os.path.exists(os.path.join(here, "build", "go")):
    print("::now building WeaverOS: 3 s, and the last time it took 2 min", flush=True); time.sleep(0.2)
os.remove(os.path.join(here, "build", "go"))
if os.path.exists(os.path.join(here, "build", "wrong")): print("a.cpp(3): error C2065: no such thing"); sys.exit(1)
it = os.path.join(here, "build", "weaveros", "%s"); shutil.copyfile(it, it + ".new"); os.replace(it, it + ".was"); os.replace(it + ".new", it)
print("the new core runs", flush=True)
''' % system.program("weaveros")


class Update(Part):
    def __init__(self, name):
        super().__init__(name)
        self.c = c = test_newer.Clone(name)
        build = c.t.path("clone", "build")
        shutil.rmtree(os.path.join(build, "weaveros"))
        shutil.copytree(os.path.dirname(PROGRAM), os.path.join(build, "weaveros"))
        with open(os.path.join(REPO, "build", "where-Release.json"), encoding="utf-8") as f:
            where = json.load(f)
        with open(os.path.join(build, "where-Release.json"), "w", encoding="utf-8") as f:
            json.dump({**where, "source": c.t.path("clone").replace("\\", "/"), "loom": "", "zengine": ""}, f)
        c.is_built()
        with open(os.path.join(self.data, "config.txt"), "w", encoding="utf-8") as f:
            f.write("outbox = %s\nsound = no\n" % c.t.path("outbox").replace("\\", "/"))
        self.t.program = os.path.join(build, "weaveros", os.path.basename(PROGRAM))
        self.t.env.update({k: c.env[k] for k in ("GIT_CONFIG_GLOBAL", "GIT_CONFIG_NOSYSTEM")})

    def page(self):
        return next((x["words"] for x in self.t.shows().get("places", []) if x["what"] == "shown"), "")

    def opens(self, line="update"):
        self.t.gives(line)
        self.t.until(lambda: self.page() and "ooking" not in self.page().replace("looked", ""), 30)
        time.sleep(0.5)      # an Enter that was on its way is none
        return self.page()

    def asked(self):
        try:
            with open(self.c.t.path("clone", "build", "asked.txt")) as f:
                return f.read().splitlines()
        except OSError:
            return []

    def may_go_on(self, wrong=False):
        for name in ["go"] + ["wrong"] * wrong:
            self.c.t.write("clone/build/" + name, "")


def had(p):
    c = p.c
    new = c.goes_on("A key brings it up", {"weaveros.py": BUILDS, "terminal/a.cpp": "2\n"})
    t = p.begin()
    t.type("update")
    p.that("the row under the line says what it does, and that nothing comes before an Enter", t.until(lambda: "what there is that is newer" in t.row()), t.row())
    t.clear()
    said = p.opens()
    p.that("what an agent laid ready stands first, and is chosen", "A newer WeaverOS" in said and "> from vision" in said and "A key brings the terminal up  \u00b7  Letters look as they were meant" in said, said)
    p.that("and which one is here", "you have " + c.start[:7] in said and "on your branch mine" in said, said)
    p.that("whose code it is, and by whose rights it runs", "written by an agent. It runs with your own rights" in said, said)
    p.that("nothing came here yet", c.head() == c.start and not p.asked())
    t.send(1, " ")
    p.that("Space shows all that is new in it", t.until(lambda: "This evening" in p.page() and "Less" in p.page()), p.page())
    c.goes_on("Another, while one looks")
    t.key(apart.ENTER)
    p.that("Enter has it: the one that stood there, and one is at the line again", t.until(lambda: c.head() == new and not p.page(), 20), (c.head(), new, p.page()))
    p.that("how far it is stands in one row", t.until(lambda: t.shows().get("under_way") == "building WeaverOS: 3 s, and the last time it took 2 min", 20) and "::now" not in t.said(), t.said()[-400:])
    p.that("it is built by its own rules, with a reason that says what it is", p.asked() and "update --as joshua --why from vision, %s --rows" % new[:7] in p.asked()[0], p.asked())
    p.that("and one goes on working meanwhile", t.enter("status", "Here now"), t.said()[-300:])
    p.may_go_on()
    p.that("the newer terminal opens by itself, with what was said", t.became_another(40) and t.until(t.let_in, 20) and "the new core runs" in t.said(), t.said()[-400:])
    said = p.opens()
    p.that("then there is something newer again, and the way back", "Another, while one looks" in c.t.git("agent", "log", "-1", "--format=%s") and "> from vision" in said and "  back" in said, said)


def by_itself(p):
    """What says by itself that there is something newer: one word at the top, until one has looked."""
    c, t = p.c, p.t
    word = lambda: t.shows().get("newer", "")  # noqa: E731
    c.goes_on()
    refs = c.t.git("clone", "for-each-ref")
    p.begin()
    p.that("beside one's name stands that there is something newer, and by which word", t.until(lambda: word() == "a newer WeaverOS: `update`", 30), t.shows())
    p.that("and nothing was brought here for it", c.t.git("clone", "for-each-ref") == refs and c.head() == c.start, c.t.git("clone", "for-each-ref"))
    t.resize(1400, 900)
    said = p.opens()
    p.that("where there is room for it, all that is new stands there at once", t.until(lambda: "headings, 'lists'." in p.page()) and "Less" in p.page(), said)
    t.send(1, " ")
    p.that("and Space puts it away", t.until(lambda: "This evening" not in p.page()), p.page())
    t.key(ESC)
    t.until(lambda: not p.page())
    p.that("once one has looked it is gone", own.stays(lambda: not word(), 2), word())
    c.goes_on("And another")
    p.that("something newer still is said again", t.until(word, 30), t.shows().get("newer"))
    # What stands at the top can be clicked, and takes no key: those are the line's again as soon as one is back from a program.
    t.gives("run cmd /k prompt $G" if system.WINDOWS else "run sh")
    t.until(lambda: t.shows()["front"], 20), t.key(apart.TAB, apart.CTRL), t.until(lambda: not t.shows()["front"])
    p.that("back from a program in a tab, what one types is on the line, and Enter enters that", t.enter("status", "Here now") and not p.page(), (t.shows()["line"], p.page(), t.said()[-300:]))
    t.key(ESC) if p.page() else None
    p.opens(), t.key(ESC), t.until(lambda: not p.page())
    c.t.commit("agent", "On the web", {"terminal/c.cpp": "1\n"}), c.t.git("agent", "push", "-q", c.t.path("web.git"), "main")
    p.that("the web is not asked by itself", own.stays(lambda: not word(), 2), word())
    with open(os.path.join(p.data, "config.txt"), "a", encoding="utf-8") as f:
        f.write("newer_from_web = yes\n")
    p.that("unless the person's file says so", t.until(word, 30), t.shows().get("newer"))


def nothing(p):
    t, c = p.begin(), p.c
    said = p.opens()
    p.that("with nothing newer it says so, and when it looked", "There is nothing newer." in said and "looked today, " in said and "nothing lies there" in said, said)
    c.goes_on(), c.run("take", "agent"), c.is_built()
    t.key(ESC)
    t.until(lambda: not p.page())
    said = p.opens()
    p.that("the way back is there, and nobody goes it by an Enter that means the next one", "> There is nothing newer." in said and "  back" in said, said)
    t.key(apart.ENTER)
    p.that("that Enter looks again", t.until(lambda: "ooking" in p.page().replace("looked", ""), 3) or "There is nothing newer" in p.page(), p.page())
    p.that("and nothing was changed", own.stays(lambda: c.head() != c.start and not p.asked(), 1), p.asked())
    t.until(lambda: "There is nothing newer" in p.page(), 20)
    while "> back" not in p.page() and t.running():
        was = p.page()
        t.key(DOWN)
        if not t.until(lambda: p.page() != was, 3):
            break
    p.that("chosen by hand, it says what one would not have any more", "> back" in p.page() and "Your clone goes back to " + c.start[:7] in p.page(), p.page())
    time.sleep(0.5)
    t.key(ESC)
    p.that("Escape leaves it", t.until(lambda: not p.page()) and c.head() != c.start, p.page())


def not_yet(p):
    t, c = p.begin(), p.c
    c.goes_on(files={"weaveros.py": BUILDS})
    c.t.write("clone/kit/where.py", "# mine\n" + open(c.t.path("clone/kit/where.py"), encoding="utf-8").read())
    said = p.opens()
    p.that("what cannot go in says why, there where one looks", "Not yet: 1 file is changed here and in no commit: kit/where.py" in said, said)
    t.key(apart.ENTER)
    p.that("and Enter does nothing but say it", own.stays(lambda: c.head() == c.start and p.page(), 0.6) and "not yet" in t.shows()["notice"], t.shows()["notice"])
    c.t.git("clone", "checkout", "-q", "kit/where.py")
    p.may_go_on(wrong=True)
    t.send(1, "r")
    t.until(lambda: "Not yet" not in p.page() and "> from vision" in p.page(), 20)
    time.sleep(0.6)
    t.key(apart.ENTER)
    p.that("one that does not build says what is wrong, and how one gets back", t.until(lambda: "`update back` takes your clone back" in t.said(), 30) and "error C2065" in t.said() and "what ran goes on" in t.said(), t.said()[-700:])
    p.that("and what ran goes on", t.running() and t.enter("status", "Here now"), t.said()[-300:])


def typed(p):
    t, c = p.begin(), p.c
    new = c.goes_on(files={"weaveros.py": BUILDS, "terminal/a.cpp": "2\n"})
    p.that("a place that is none says which there are", t.enter("update from grace", "There is no place called 'grace'") and "`update from vision`" in t.said() and c.head() == c.start, t.said()[-300:])
    p.may_go_on()
    t.gives("update from Vision")
    p.that("who names the place has what lies there, and it says what that is", t.until(lambda: c.head() == new and "Letters look as they were meant" in t.said(), 30), t.said()[-500:])
    p.that("and is in the newer one then", t.became_another(40) and t.until(t.let_in, 20), t.said()[-400:])
    # What builds there now is the stand-in: the way back is taken by the program that was there before.
    p.that("words of one's own build what lies here, as ever", t.enter("update my own words", "began") and t.until(lambda: any("--why my own words" in l for l in p.asked())), p.asked())
    p.may_go_on()


PARTS = {n: (globals()[n], {}) for n in CHECK["parts"]}

if __name__ == "__main__":
    sys.exit(own.tried(lambda name, **_: Update(name), PARTS))
