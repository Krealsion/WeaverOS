"""update: `update`, with real keys: what there is that is newer stands on a page over the window, one Enter has it, and nothing comes here
without that; how far it is stands in one row, and the newer terminal opens by itself. The clone, the agent and the web are made for it
(kit/newer/test_newer.py), and what builds there is a stand-in. For terminal/newer and newer_place. On a desktop that is not shown.
"""
CHECK = {"seconds": 60, "needs": ["desk", "git"], "parts": {"had": {}, "by_itself": {}, "nothing": {}, "not_yet": {}, "typed": {}, "installed": {"needs": ["desk", "windows"], "seconds": 100}}}

import hashlib
import json
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "newer")]
from terminal import PROGRAM, REPO, Part, apart, own, system  # noqa: E402
from clicks import ESC  # noqa: E402
import places  # noqa: E402
import test_newer  # noqa: E402

DOWN = 81
WHO = "krealsion"        # whose page WeaverOS's own is; the stand-in has the number of that account from WeaverOS's list
# What the newer one builds with: it says how far it is, waits until it may go on, and puts another terminal in the place of this one.
BUILDS = '''import os, shutil, sys, time
here = os.path.dirname(os.path.abspath(__file__))
with open(os.path.join(here, "build", "asked.txt"), "a") as f: f.write(" ".join(sys.argv[1:]) + "\\n")
while not os.path.exists(os.path.join(here, "build", "go")):
    print("::now building WeaverOS: 3 s, and the last time it took 2 min", flush=True); time.sleep(0.2)
os.remove(os.path.join(here, "build", "go"))
if os.path.exists(os.path.join(here, "build", "wrong")): print("a.cpp(3): error C2065: no such thing"); sys.exit(1)
it = os.path.join(here, "build", "weaveros", "%s"); shutil.copy(it, it + ".new"); os.replace(it, it + ".was"); os.replace(it + ".new", it)
print("the new core runs", flush=True)
''' % system.program("weaveros")


class Update(Part):
    def __init__(self, name):
        super().__init__(name)
        self.c = c = test_newer.Clone(name)
        build = c.t.path("clone", "build")
        shutil.rmtree(os.path.join(build, "weaveros"))
        shutil.copytree(os.path.dirname(PROGRAM), os.path.join(build, "weaveros"))
        if not system.WINDOWS:  # there it lies beside the program, and here beside the session, which this clone has not
            shutil.copy(os.path.join(REPO, "build", "session", "libwasmtime.so"), os.path.join(build, "weaveros"))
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
    p.that("Space shows all that is new in it", t.until(lambda: "Mended" in p.page() and "Wherever your keyboard is." in p.page() and "Less" in p.page()), p.page())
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
    t.until(lambda: t.shows()["tall"] > 800)
    time.sleep(0.5)
    t.click(*t.shows()["newer_at"])
    p.that("a click on that word is the word itself", t.until(lambda: "from vision" in p.page(), 30), p.page())
    t.key(ESC)
    t.until(lambda: not p.page())
    said = p.opens()
    p.that("where there is room for it, all that is new stands there at once", t.until(lambda: "Headings, 'lists'." in p.page()) and "Less" in p.page(), said)
    t.send(1, " ")
    p.that("and Space puts it away", t.until(lambda: "This evening" not in p.page()), p.page())
    t.key(ESC)
    t.until(lambda: not p.page())
    p.that("once one has looked it is gone", own.stays(lambda: not word(), 2), word())
    t.end(), t.start(), t.until(t.let_in, 20)
    p.that("and it is not said anew each time that the terminal is opened", own.stays(lambda: not word(), 4), word())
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


# What stands for an installer: it writes down how it was called, waits until it may go on, and puts another terminal in the place of the one
# that runs, as the real one does (release/windows/weaveros.iss). Tried with that one by release/windows/try_installer.py.
INSTALLER = """
using System; using System.IO; using System.Threading;
class It { static int Main(string[] a) {
  string to = Environment.GetEnvironmentVariable("CHECK_INSTALLED"), exe = Path.Combine(to, "weaveros.exe");
  File.WriteAllLines(Path.Combine(to, "called.txt"), a);
  for (int i = 0; !File.Exists(Path.Combine(to, "go")); ++i) { if (i > 1200) return 6; Thread.Sleep(50); }
  File.Delete(Path.Combine(to, "go"));
  if (File.Exists(Path.Combine(to, "wrong"))) return 5;
  File.Move(exe, exe + "." + Environment.TickCount); File.Copy(Directory.GetFiles(to, "weaveros.exe.*")[0], exe); return 0; } }
"""


class Installed(Part):
    """WeaverOS as an installer put it there, with no clone beside it; and a server of this PC in GitHub's place."""

    def __init__(self, name):
        super().__init__(name)
        self.at = os.path.join(self.data, "installed")
        shutil.copytree(os.path.dirname(PROGRAM), self.at)
        shutil.copytree(os.path.join(REPO, "build", "session", "Release"), os.path.join(self.at, "session"), ignore=shutil.ignore_patterns("*.pdb", "*.lib", "test-*"))
        self.put("unins000.exe", "")
        self.hub = places.GitHub()
        with open(os.path.join(self.data, "it.cs"), "w") as f:
            f.write(INSTALLER)
        made = os.path.join(self.data, "it.exe")
        r = subprocess.run(["powershell", "-NoProfile", "-Command", "Add-Type -Path '%s' -OutputAssembly '%s' -OutputType ConsoleApplication" % (os.path.join(self.data, "it.cs"), made)], capture_output=True, text=True)
        if not os.path.exists(made):
            raise RuntimeError("the stand-in was not made: " + r.stderr)
        with open(made, "rb") as f:
            self.code = f.read()
        self.t.program = os.path.join(self.at, os.path.basename(PROGRAM))
        self.t.env.update({"WEAVEROS_CHECK_GITHUB": self.hub.at, "CHECK_INSTALLED": self.at})

    def put(self, name, words):
        with open(os.path.join(self.at, name), "w") as f:
            f.write(words)

    def release(self, version, code=None, changes="## 9.0.0, 1 January 2030\n\n### Mended\n\n- **Mends.** Three of them.\n\n## 0.0.1, 1 January 2020\n\n### New\n\n- **Long there.**\n", sums=None):
        name = "weaveros-%s-windows-x64-setup.exe" % version
        rows = "%s  %s\n" % (sums or hashlib.sha256(code or self.code).hexdigest(), name) + "".join("%s  weaveros-%s-%s\n" % ("0" * 64, version, each) for each in ("windows-x64-builder-setup.exe", "windows-x64.zip", "source.zip"))
        self.hub.number(WHO)
        self.hub.repos[WHO + "/weaveros"] = {"releases": [("v" + version, {"SHA256SUMS": rows.encode(), "CHANGELOG.md": changes.encode(), name: code or self.code})]}

    def fetched(self):
        return [x[1] for x in self.hub.heard if "setup.exe" in x[1]]

    def called(self):
        try:
            with open(os.path.join(self.at, "called.txt")) as f:
                return f.read().split()
        except OSError:
            return []

    page, opens = Update.page, Update.opens


def whose_page(p):
    """It comes from the account that WeaverOS is from, by whatever name that goes, and from no other."""
    t, hub = p.t, p.hub
    leaves = lambda: (t.key(ESC), t.until(lambda: not p.page()))  # noqa: E731
    hub.heard.clear()
    p.release("9.0.1")
    hub.faults = {"/api.github.com/": lambda h: h.says(502, b"<html>")}
    said = p.opens()
    p.that("where it cannot be found out whose page that is, it says so and why, and asks", "WeaverOS could not find out whose page that is now. GitHub has trouble of its own now" in said and "own page at GitHub, and goes" not in said and "Have it all the same" in said, said)
    t.key(apart.ENTER)
    p.that("Enter is no yes to that: it looks again", t.until(lambda: hub.asked_whose() == 2) and t.until(lambda: "could not find out" in p.page()) and not p.fetched() and not p.called(), (hub.asked_whose(), p.page()))
    leaves()
    t.gives("update from github")
    p.that("who types the place without having seen it is told where it is asked", t.until(lambda: "Nothing was changed: WeaverOS could not find out whose page that is now." in t.said() and "`update` shows what lies there, and asks you" in t.said(), 20) and not p.fetched(), t.said()[-500:])
    p.opens()
    hub.rename(WHO, "weaver"), p.release("9.0.1")
    hub.faults = {}
    t.send(1, "y")
    p.that("a yes to that is none to another account", t.until(lambda: "Nothing was changed: github.com/krealsion/weaveros is another account's now" in t.said(), 20) and not p.fetched(), t.said()[-500:])
    said = p.opens()
    p.that("what lies there in another account's hands is not to be had, and nothing of its words is shown", "is another account's now, and not the one's that WeaverOS is from" in said and "Mends" not in said and "Have it" not in said, said)
    t.key(apart.ENTER), t.until(lambda: "ooking" not in p.page().replace("looked", "")), leaves()
    p.that("nor by an Enter", not p.fetched() and not p.called(), p.fetched())
    n = t.said().count("another account's now")
    t.gives("update from github")
    p.that("nor by the place's name", t.until(lambda: t.said().count("another account's now") > n, 20) and not p.fetched() and not p.called(), t.said()[-400:])
    hub.give(WHO + "/weaveros", "weaver/weaveros")  # its own account under that name, to which the old address leads on
    p.put("wrong", ""), p.put("go", "")
    said = p.opens()
    n = t.said().count("(it says 5)")
    p.that("the account that WeaverOS is from may be called otherwise by now", "> from GitHub" in said and "Mends" in said and "could not find out" not in said, said)
    t.key(apart.ENTER)
    p.that("and it is had from there", t.until(lambda: t.said().count("(it says 5)") > n, 30) and any("/weaver/weaveros" in x for x in p.fetched()), t.said()[-400:])
    os.remove(os.path.join(p.at, "wrong")), os.remove(os.path.join(p.at, "called.txt"))
    hub.repos.clear(), hub.accounts.update({WHO: hub.accounts.pop("weaver")})
    p.release("9.0.1")
    hub.faults = {"/api.github.com/": lambda h: h.says(403, b"{}", Retry_After="600")}
    p.put("wrong", ""), p.put("go", "")
    said = p.opens()
    p.that("so it is when GitHub has answered too many", "could not find out whose page that is now. GitHub has had many questions from this network" in said, said)
    n = t.said().count("(it says 5)")
    t.send(1, "y")
    p.that("with a yes to just that, it is had", t.until(lambda: t.said().count("(it says 5)") > n, 30) and len(p.fetched()) >= 2, t.said()[-400:])
    os.remove(os.path.join(p.at, "wrong")), os.remove(os.path.join(p.at, "called.txt"))
    hub.faults = {}
    leaves() if p.page() else None


def installed(p):
    t = p.begin()
    p.that("nobody is asked before somebody types it", own.stays(lambda: not p.hub.heard, 2), p.hub.heard)
    said = p.opens()
    p.that("where there is no release yet, that is said", "It could not be" in said or "is not to be had yet" in said, said)
    t.key(ESC), t.until(lambda: not p.page())
    p.release("0.0.1")
    said = p.opens()
    p.that("one that is older is none", "There is nothing newer." in said and "you have the newest there is" in said, said)
    t.key(ESC), t.until(lambda: not p.page())
    p.release("9.0.0")
    said = p.opens()
    p.that("a newer one stands there with its version and what is new", "A newer WeaverOS" in said and "> from GitHub" in said and "Mended" in said and "Mends" in said and "Long there" not in said and "9.0.0" in said, said)
    p.that("and nothing was fetched for that but what it says of itself, and by one question whose page it is", not p.fetched() and p.hub.asked_whose() == 1, [x[1] for x in p.hub.heard])
    os.rename(os.path.join(p.at, "unins000.exe"), os.path.join(p.at, "aside.exe"))
    t.key(ESC), t.until(lambda: not p.page())
    said = p.opens()
    t.key(apart.ENTER)
    p.that("one that came out of a .zip hears where the newer one is, and Enter puts nothing in", "Not yet: this WeaverOS came out of a .zip" in said and "github.com/krealsion/weaveros/releases" in said and own.stays(lambda: p.page() and not p.called(), 1), said)
    os.rename(os.path.join(p.at, "aside.exe"), os.path.join(p.at, "unins000.exe"))
    t.key(ESC), t.until(lambda: not p.page()), p.opens()
    p.release("9.0.1")
    t.key(apart.ENTER)
    p.that("one that lies there only since is not taken for the one that was shown", t.until(lambda: "is another than you saw" in t.said(), 30) and not p.called(), t.said()[-300:])
    p.release("9.0.1", sums="1" * 64)
    p.opens(), t.key(apart.ENTER)
    p.that("one whose sum is another is not run", t.until(lambda: "its sum (sha256) is another" in t.said(), 30) and not p.called() and not os.path.exists(os.path.join(p.data, "newer")), t.said()[-400:])
    p.release("9.0.1")
    p.put("wrong", ""), p.put("go", "")
    p.opens(), t.key(apart.ENTER)
    p.that("where the installer does not come to its end, what one has goes on", t.until(lambda: "The installer did not come to its end (it says 5)" in t.said(), 30) and t.enter("status", "Here now"), t.said()[-400:])
    os.remove(os.path.join(p.at, "wrong")), os.remove(os.path.join(p.at, "called.txt"))
    whose_page(p)
    t.gives("run cmd /k prompt $G"), t.until(lambda: t.shows()["front"], 20), t.key(apart.TAB, apart.CTRL), t.until(lambda: not t.shows()["front"])
    p.put("go", ""), p.opens(), t.key(apart.ENTER)
    p.that("while something runs in a tab the newer one is put in, and nothing is ended for it", t.until(lambda: "opens when nothing runs in tabs any more: prompt" in t.said(), 30) and "restart: began" not in t.said() and t.running(), t.said()[-400:])
    t.key(apart.TAB, apart.CTRL), t.until(lambda: t.shows()["front"]), t.key(26, apart.CTRL, apart.SHIFT), t.until(lambda: not t.shows()["tabs"])
    os.remove(os.path.join(p.at, "called.txt"))
    p.opens(), t.key(apart.ENTER)
    p.that("else it is run with no window of its own, and asks nothing", t.until(lambda: "/VERYSILENT" in p.called() and "/SUPPRESSMSGBOXES" in p.called(), 30), p.called())
    p.that("a row says what it is at", t.until(lambda: t.shows().get("under_way") == "putting WeaverOS 9.0.1 into its place"), t.shows().get("under_way"))
    p.put("go", "")
    p.that("then it is in its place, nothing is left of what was fetched, and all of it begins anew", t.until(lambda: "WeaverOS 9.0.1 is in its place." in t.said() and "restart: began" in t.said(), 30) and not os.path.exists(os.path.join(p.data, "newer")), t.said()[-500:])


PARTS = {n: (globals()[n], {}) for n in CHECK["parts"]}

if __name__ == "__main__":
    sys.exit(own.tried(lambda name, **_: (Installed if name == "installed" else Update)(name), PARTS))
