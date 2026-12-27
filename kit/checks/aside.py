"""aside: what a person made is not lost by another build. Whatever is kept is set aside, whole, before another build is given it: one that
its maker changed, the version before, or another program under the same name. And it is said when something is missing after that, and never else.

For core/apps/copies.cpp, core/apps/missing.cpp, session/aside.cpp, and where session/pieces.cpp and session/apps.cpp use them. kit/checks/jar is
the application: a jar with stones, in builds that differ in one thing each.
"""
CHECK = {"seconds": 60, "needs": ["box"], "parts": {"boxed": {}, "native": {}, "dropped": {}, "maker": {}, "quiet": {}, "held": {}, "before": {}, "text": {}, "weaves": {}}}

import json
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
from trial import REPO, Check, own, until  # noqa: E402
from apps import make  # noqa: E402
from boxed import pixel  # noqa: E402
from kept import kept_from_all  # noqa: E402

BUILDS = ("jar", "names", "carried", "more", "order", "poems")
TWO = "2 in the jar: stone 1 is sad, stone 2 is sad"


def built(which, kind):
    name = "check-jar" + ("" if which == "jar" else "-" + which)
    return os.path.join(REPO, "build", "pieces", name + ".wasm") if kind == "boxed" else os.path.join(trial.where.checks(), trial.system.library(name))


def code(which, kind):
    with open(built(which, kind), "rb") as f:
        return f.read()


class Part(Check):
    """A session with nothing in it, and .zips of a jar, each of another build."""

    def __init__(self, name):
        super().__init__()
        self.s = trial.Trial("aside-" + name)
        self.zips = own.folder("aside-zips")
        self.that("the session starts", self.s.start(), self.s.last_words())

    def end(self):
        self.s.stop()

    def zip(self, version, which, kind="boxed"):
        return make(self.zips, version, "jar", kind, code(which, kind))

    def take(self, version, which, kind="boxed"):
        """What was answered, once that version is there and has taken up what is kept."""
        said = self.s.guest("take", self.zip(version, which, kind))
        until(lambda: re.search(r"^jar %s," % re.escape(version), self.s.guest("apps", "jar")) and self.says() != "", 8)
        return said.strip()

    def says(self):
        said = self.s.guest("read", "jar")
        return "" if "refused" in said else " ".join(said.split())

    def has(self, words, seconds=8):
        return until(lambda: words in self.says(), seconds)

    def two_stones(self):
        self.has("0 in the jar")
        self.s.guest("do", "jar", "click:Put one in", "click:Put one in")
        return self.has(TWO)

    def row(self):
        """What was set aside of it, the oldest first: for each what stands in its copy.json, and the bytes of the state in it."""
        at, out = os.path.join(self.s.home, "copies", "jar"), []
        for each in sorted(os.listdir(at)) if os.path.isdir(at) else []:
            if os.path.isdir(os.path.join(at, each)):
                with open(os.path.join(at, each, "copy.json"), encoding="utf-8") as f, open(os.path.join(at, each, "kept", "held", "jar.held"), "rb") as state:
                    out.append((json.load(f), state.read()))
        return out

    def aside(self, *words):
        """Whether one of those has all of this in its state."""
        return any(all(w.encode() in state for w in words) for _, state in self.row())

    def kept(self):
        with open(os.path.join(self.s.home, "held", "jar.held"), "rb") as f:
            return f.read()

    def trouble(self):
        return next((line.strip() for line in self.s.guest("apps", "jar").splitlines() if "TROUBLE" in line), "")


# ---- an application that its maker changed ----

def upgraded(p, kind):
    p.take("1.0", "jar", kind)
    p.that("two stones are in it", p.two_stones(), p.says())
    said = p.take("2.0", "names", kind)
    p.that("the newer one knows nothing of them: so this look can say that something is lost", p.has("0 in the jar: one without a name is sad, one without a name is sad"), p.says())
    p.s.guest("keep")
    p.that("nor does what is kept now", b"stone 1" not in p.kept() and b"tally" in p.kept(), p.kept()[:400])
    # The one half: it is there, whole.
    p.that("what was kept is set aside, whole, with the build that it came from", len(p.row()) == 1 and p.aside("stone 1", "stone 2", "count") and p.row()[0][0].get("called") == "1.0", [r[0] for r in p.row()])
    # The other: somebody hears of it.
    for where, words in (("in the answer", said), ("in `apps jar`", p.trouble()), ("in `apps`", p.s.guest("apps"))):
        p.that("%s it says what is missing, by name, and the line that brings it back" % where, "`count`" in words and "`title` in `things`" in words and "`back jar`" in words, words)
    p.that("and nothing of what stood in it", "stone 1" not in said + p.s.guest("apps", "jar") + p.s.guest("notes", "jar"), p.s.guest("notes", "jar"))
    picture = p.s.guest("picture", "jar").split(".png")[0] + ".png"
    p.that("and the window has that at its foot", os.path.exists(picture) and tuple(pixel(picture, 5, 316)[:3]) != tuple(pixel(picture, 5, 20)[:3]), picture)
    # The way back.
    p.s.guest("do", "jar", "click:Put one in")
    p.has("1 in the jar")
    said = p.s.guest("back", "jar").strip()
    p.that("`back jar` has the older one, with all that it kept", p.has(TWO), (said, p.says()))
    p.that("and says so", "with what it last kept itself" in said and "set aside" in said, said)
    p.that("nothing is missing then, and nothing is said to be", p.trouble() == "", p.trouble())
    p.that("what the newer one kept is set aside in the same way", p.aside("tally", "stone 1"), [r[0] for r in p.row()])
    held = []
    for n in range(10):
        p.s.guest("back", "jar")
        held.append(p.has("1 in the jar: one without a name is sad, one without a name is sad, stone 1 is sad" if n % 2 == 0 else TWO))
    p.that("ten times back and forth, each has what it kept", held == [True] * 10, (held, p.says()))
    p.s.stop()
    p.that("also after a restart", p.s.start() and p.has(TWO) and p.trouble() == "", (p.says(), p.trouble()))
    # What the older one can go on with, it does: what somebody did belongs to them, and not to a version.
    p.take("3.0", "more", kind)
    p.s.guest("do", "jar", "click:Put one in")
    p.has("3 in the jar")
    said = p.s.guest("back", "jar")
    p.that("where nothing that the older one goes by is missing, `back` goes on with what is there now", p.has(TWO.replace("2 in", "3 in") + ", stone 3 is sad") and "goes on with what it keeps" in said, (said, p.says()))
    said = p.s.guest("back", "jar", "--as-it-was")
    p.that("and `--as-it-was` has what it kept as the other one came", p.has(TWO), (said, p.says()))
    p.that("which takes nothing away: what was there until then is set aside", p.aside("stone 3"), [r[0] for r in p.row()])
    p.s.guest("back", "jar", "--as-it-was")
    p.that("and is there again by the same word", p.has("3 in the jar"), p.says())


# ---- another program under its name ----

def dropped(p):
    p.take("1.0", "jar")
    p.two_stones()
    p.s.guest("drop", "jar", "--keep")
    said = p.take("7", "poems")
    p.that("something else is there now", p.has("0 poems"), p.says())
    p.s.stop(), p.s.start(), p.has("0 poems")
    p.that("what is missing in it is still said after a restart", "can read nothing of what 1.0 kept" in p.trouble(), p.trouble())
    p.s.guest("keep")
    p.that("and has written over what was kept", b"stone 1" not in p.kept(), p.kept()[:300])
    p.that("what the jar kept is set aside, whole", p.aside("stone 1", "stone 2"), [r[0] for r in p.row()])
    p.that("and that is said, with what brings it back", all("7 can read nothing of what 1.0 kept" in w and "1.0 is put in again" in w for w in (said, p.trouble())), (said, p.trouble()))
    p.s.guest("do", "jar", "click:Write one")
    p.has("1 poems")
    said = p.take("1.0", "jar")
    p.that("put in again, the jar has its stones", p.has(TWO), (said, p.says()))
    p.that("and the poems are not lost either", p.aside("written"), [r[0] for r in p.row()])
    p.s.guest("back", "jar")
    p.that("`back` has them", p.has("1 poems"), p.says())
    p.s.guest("drop", "jar", "--delete-kept")
    p.that("deleted for good, nothing of it is left", not os.path.exists(os.path.join(p.s.home, "copies", "jar")) and "nothing here is called" in p.s.guest("apps", "jar"), p.s.guest("apps", "jar"))


# ---- by whoever makes it: not installed, loaded from where it is built ----

def maker(p):
    def lib(which, name=None):
        return p.s.lib(built(which, "boxed"), (name or which) + ".wasm")
    p.s.guest("load", "jar", lib("jar"))
    p.two_stones()
    said = p.s.guest("reload", "jar", lib("names"))
    p.that("changed while it runs, what it kept is set aside", p.has("0 in the jar") and p.aside("stone 1", "stone 2"), (said, p.says()))
    p.that("and the answer says what is missing, and what brings it back", "`count`" in said and "`back jar --as-it-was`" in said, said)
    fresh = lib("jar", "again")
    with open(fresh, "ab") as f:  # the text is as it was, and the build another: a section that nothing reads
        f.write(b"\0\x06\x01vmore")
    p.s.guest("reload", "jar", fresh)
    p.that("the text as it was before makes another build, which cannot know", p.has("0 in the jar"), p.says())
    said = p.s.guest("back", "jar", "--as-it-was")
    p.that("the word has what was missed, where this one can read it whole", p.has(TWO), (said, p.says()))
    p.s.guest("back", "jar", "--as-it-was")
    p.that("and once more what was there until then", p.has("0 in the jar"), p.says())
    p.s.guest("back", "jar", "--as-it-was")
    p.that("and the stones again", p.has(TWO), p.says())
    p.s.guest("unload", "jar")
    p.s.guest("load", "jar", lib("poems"))
    p.that("closed, and another one opened under the name", p.has("0 poems") and p.aside("stone 2"), (p.says(), [r[0] for r in p.row()]))
    p.s.guest("unload", "jar")
    p.s.guest("load", "jar", fresh)
    p.that("the very build that was there has by itself what it kept", p.has(TWO), p.says())
    p.s.guest("reload", "jar", lib("carried"))
    p.that("one that takes the old names along has all of it, under the new ones", p.has(TWO) and p.trouble() == "", (p.says(), p.trouble()))
    p.s.guest("do", "jar", "click:Put one in")
    p.s.guest("reload", "jar", lib("carried", "carried-2"))
    p.that("and goes on with it", p.has("3 in the jar"), p.says())


# ---- where nothing is missing nothing is said ----

def quiet(p):
    p.take("1.0", "jar")
    p.two_stones()
    said = [p.take("1.1", "order"), p.trouble()]
    p.that("that a number means another thing now nobody can see, and nobody claims to", p.has("stone 1 is glad") and not any("nothing of" in w or "TROUBLE" in w for w in said), (p.says(), said))
    p.that("what was kept is set aside all the same", len(p.row()) == 1 and p.aside("stone 1", "stone 2"), [r[0] for r in p.row()])
    said = [p.take("1.2", "more"), p.trouble(), p.s.guest("notes", "jar")]
    p.that("one that keeps more, and no longer what was empty, takes nothing away, and nothing is said", p.has(TWO) and not any("nothing of" in w or "TROUBLE" in w for w in said), said)
    said = p.s.guest("back", "jar")
    p.that("one that somebody goes back to never knew what is new, which the answer says, and no alarm", "knows nothing of `label`, which 1.2 kept" in said and p.trouble() == "" and "TROUBLE" not in p.s.guest("notes", "jar"), (said, p.trouble()))
    lively = {v: make(p.zips, v, "lively", "boxed", code_of_lively() + b"\0" + bytes([len(v) + 2, 1]) + b"v" + v.encode()) for v in ("1", "2")}
    p.s.guest("take", lively["1"])
    until(lambda: p.s.runs("lively"))
    p.s.guest("take", lively["2"])
    until(lambda: "lively 2" in p.s.guest("apps", "lively"))
    p.that("nor is anything said of one in which all goes on by itself", "TROUBLE" not in p.s.guest("apps", "lively") + p.s.guest("notes", "lively"), p.s.guest("notes", "lively"))
    n = len(p.row())
    p.s.stop()
    p.s.start()
    p.has("in the jar")
    p.that("and the same build, after a restart, is given it with nothing set aside", len(p.row()) == n, [r[0] for r in p.row()])


def code_of_lively():
    with open(os.path.join(REPO, "build", "pieces", "check-lively.wasm"), "rb") as f:
        return f.read()


# ---- where it cannot be set aside ----

def not_written_over(path):
    """What is at `path` can be read, and nothing takes its place until what this gives is called: on Windows somebody reads it. Linux knows no
    such hold, and there the folder's mode says so."""
    if not trial.system.WINDOWS:
        folder = os.path.dirname(path)
        mode = os.stat(folder).st_mode & 0o777
        os.chmod(folder, 0o500)
        return lambda: os.chmod(folder, mode)
    import ctypes
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.CreateFileW.restype = ctypes.c_void_p
    file = ctypes.c_void_p(k.CreateFileW(path, 0x80000000, 1, None, 3, 0, None))
    return lambda: k.CloseHandle(file)


def held(p):
    p.take("1.0", "jar")
    p.two_stones()
    save = os.path.join(p.s.home, "saves", "jar", "one.save.json")
    os.makedirs(os.path.dirname(save), exist_ok=True)
    with open(save, "w", encoding="utf-8") as f:
        f.write("{}")
    let_go = kept_from_all(save)
    said = p.s.guest("take", p.zip("2.0", "names"))
    p.that("what cannot be set aside is given to no other build: it is not put in, and why is said", "could not be set aside" in said and "jar 1.0" in p.s.guest("apps", "jar"), said)
    p.that("and the one there is goes on, with all of it", p.has(TWO), p.says())
    let_go()
    p.s.guest("take", p.zip("2.0", "names"))
    p.that("once it can be, it is", p.has("0 in the jar") and p.aside("stone 1"), (p.says(), [r[0] for r in p.row()]))
    # What it did last is not on the disk yet, and cannot get there: a copy of the file would be one of a moment before.
    p.s.guest("back", "jar")
    p.has(TWO)
    p.s.guest("keep")
    let_go = not_written_over(os.path.join(p.s.home, "held", "jar.held"))
    p.s.guest("do", "jar", "click:Put one in")
    p.has("3 in the jar")
    said = p.s.guest("take", p.zip("3.0", "poems"))
    p.that("nor is it given to another where what it did last cannot be written down", "could not be set aside" in said and p.has("3 in the jar"), (said, p.says()))
    let_go()
    p.s.guest("take", p.zip("3.0", "poems"))
    p.that("and then with that, too", p.has("0 poems") and p.aside("stone 3"), (p.says(), [r[0] for r in p.row()]))


# ---- what a WeaverOS from before this left behind ----

def before(p):
    p.take("1.0", "jar")
    p.two_stones()
    p.take("1.1", "more")
    p.s.guest("do", "jar", "click:Put one in")
    p.has("3 in the jar")
    p.s.stop()
    # As 0.1.0 had it: a copy beside the version, and nobody who wrote down whose what is kept is.
    at, app = os.path.join(p.s.home, "copies"), os.path.join(p.s.home, "apps", "jar")
    rows = [e for e in os.listdir(os.path.join(at, "jar")) if os.path.isdir(os.path.join(at, "jar", e))] if os.path.isdir(at) else []
    if rows:
        shutil.copytree(os.path.join(at, "jar", rows[0], "kept"), os.path.join(app, "kept-1"))
        shutil.rmtree(at)
    p.s.start()
    p.that("it goes on as it was", p.has("3 in the jar") and p.trouble() == "", (p.says(), p.trouble()))
    p.s.guest("back", "jar", "--as-it-was")
    p.that("the copy from then is what it goes back to", p.has(TWO), p.says())
    p.that("and what was there until then is set aside", p.aside("stone 3"), [r[0] for r in p.row()])


# ---- an application that is a text, which is changed while it runs ----

def text(p):
    import texts
    says = lambda **fields: texts.Part.says(p, "ChangeText", who="ada", **fields)  # noqa: E731
    p.s.guest("take", texts.make(p.zips, "answers", texts.FIRST))
    until(lambda: "Called: Answers today" in p.s.guest("read", "answers"))
    p.s.guest("do", "answers", "press:Space", "press:Space")
    until(lambda: "Count: 2" in p.s.guest("read", "answers"))
    rows = lambda: [e for e in sorted(os.listdir(os.path.join(p.s.home, "copies", "answers"))) if e != "now.json"]  # noqa: E731
    p.that("nothing is set aside before anybody changes it", rows() == [], rows())
    for n in range(5):
        says(name="answers", text="Answers %d\nstep 1\n" % n)
    p.that("what it had counted is set aside before its text is another, and once for all that somebody types in a minute", len(rows()) == 1, rows())
    with open(os.path.join(p.s.home, "copies", "answers", rows()[0], "kept", "held", "answers.held"), "rb") as f:
        state = f.read()
    p.that("with the text that it was counted by", b"Answers today" in state and b"Answers 0" not in state, state[:300])


# ---- a weave, which has no window ----

def weaves(p):
    from trial import WEAVE
    first, second = p.s.lib(WEAVE, "one" + os.path.splitext(WEAVE)[1]), p.s.lib(WEAVE, "two" + os.path.splitext(WEAVE)[1])
    trial.rebuild(second)
    p.s.guest("load-weave", "keeper", first, "check.keeper")
    p.s.guest("keep")
    kept = os.path.join(p.s.home, "held", "keeper.held")
    p.that("a weave keeps something", until(lambda: os.path.exists(kept)), p.s.guest("notes", "keeper"))
    with open(kept, "rb") as f:
        was = f.read()
    p.s.guest("reload", "keeper", second)
    at = os.path.join(p.s.home, "copies", "keeper")
    rows = [e for e in os.listdir(at) if os.path.isdir(os.path.join(at, e))] if os.path.isdir(at) else []
    p.that("what it kept is set aside before other code is given it", len(rows) == 1 and open(os.path.join(at, rows[0], "kept", "held", "keeper.held"), "rb").read() == was, rows)


PARTS = {"boxed": (lambda p: upgraded(p, "boxed"), {}), "native": (lambda p: upgraded(p, "native"), {}), "dropped": (dropped, {}), "maker": (maker, {}), "quiet": (quiet, {}), "held": (held, {}), "before": (before, {}),
         "text": (text, {}), "weaves": (weaves, {})}


if __name__ == "__main__":
    sys.exit(own.tried(Part, PARTS))
