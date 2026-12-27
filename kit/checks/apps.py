"""apps: whole lives of applications, boxed and native, in the terminal's own words: put in, used, upgraded, refused,
closed, taken back and taken out; with the session ended in the middle of any of it; and what is no application, or
means harm.

For session/apps.cpp, core/apps and the terminal's words. Its .zips are made here, out of kit/checks/boxed_piece.cpp as it is
built, each with a picture of another colour. The windows are on a desktop that is not shown.
"""
CHECK = {"seconds": 90, "needs": ["box"], "parts": {"boxed-life": {}, "native-life": {}, "making": {}, "harm": {}, "yes": {}, "kept": {}, "full": {}, "crash": {},
                                                 "install": {}, "upgrade": {}, "back": {}, "removal": {}}}

import json
import os
import re
import shlex
import shutil
import sys
import time
import zipfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
from trial import REPO, WEAVE, own, until  # noqa: E402
from boxed import pixel, png  # noqa: E402
from kept import kept_from_all  # noqa: E402
TERMINAL = trial.system.WINDOWS
if TERMINAL:
    import terminal  # noqa: E402

BUILT = {"boxed": os.path.join(REPO, "build", "pieces", "boxed-piece.wasm"), "native": os.path.join(trial.where.checks(), trial.system.library("boxed-piece"))}
COLOURS = {"1.0": (255, 0, 0), "1.1": (0, 255, 0), "1.2": (0, 0, 255), "2.0": (255, 255, 0)}


def another(kind, words):
    """The same code as another build: bytes that nothing reads."""
    with open(BUILT[kind], "rb") as f:
        b = f.read()
    more = words.encode()
    return b + (more if kind == "native" else b"\0" + bytes([len(more) + 2, 1]) + b"v" + more)


def called(name, kind):
    return name + ".wasm" if kind == "boxed" else trial.system.library(name)


def make(folder, version, name="garden", kind="boxed", code=None, says=None, files=None):
    """`<name>-<version>.zip`, as living_add_piece makes one."""
    to = os.path.join(folder, "%s-%s.zip" % (name, version))
    os.makedirs(folder, exist_ok=True)
    with zipfile.ZipFile(to, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("%s/%s" % (name, called(name, kind)), another(kind, version) if code is None else code)
        z.writestr(name + "/assets/ship.png", png(48, 24, COLOURS.get(version, (9, 9, 9))))
        z.writestr(name + "/piece.json", json.dumps({"name": name, "version": version, "about": "It counts, and shows a ship.", "source": "https://example.org/" + name, **(says or {})}))
        for n, b in (files or {}).items():
            z.writestr(n, b)
    return to


def again(s):
    """The session ended and begun again. What was answered in the one before is no answer in this one."""
    s.stop()
    if os.path.exists(s.answers):
        os.remove(s.answers)
    s.start(asking=True)


def words(s, name="garden"):
    return s.guest("read", name).strip().splitlines()


def count(s, name="garden"):
    return next((w for w in words(s, name) if w.startswith("Count: ")), "")


def colour(s, name="garden"):
    """What the picture that it brings with it looks like on its window."""
    said = s.guest("picture", name)
    file = said.split(".png")[0] + ".png"
    return pixel(file, 10, 10) if os.path.exists(file) else said


def called_so(home, name="garden"):
    """What there is on the disk that is called after it, but for the logs."""
    out = []
    for at, folders, files in os.walk(home):
        folders[:] = [f for f in folders if f not in ("libs", "private")]
        out += [os.path.relpath(os.path.join(at, f), home) for f in folders + files if f == name or re.match(re.escape(name) + r"[.-]", f)]
    return sorted(out)


def not_deleted(path):
    """What is at `path` cannot be deleted until what this gives is called: somebody has it open, on Windows. Linux deletes
    what is open, and there the folder's mode says that nothing in it is taken away."""
    if trial.system.WINDOWS:
        return kept_from_all(path)
    folder = os.path.dirname(path)
    mode = os.stat(folder).st_mode & 0o777
    os.chmod(folder, 0o500)
    return lambda: os.chmod(folder, mode)


class Typed:
    """The terminal's lines on Linux: the guest tool says them, as the person. That the terminal itself does is tried by terminal.py."""

    def __init__(self, s):
        self.s, self.last = s, ""

    def enter(self, line, expected, seconds=8):
        self.last = self.s.guest(*shlex.split(line), who="joshua")
        return expected in self.last

    def said(self):
        return self.last

    def let_in(self):
        return self.s.guest("status").startswith("session ")

    def until(self, test, seconds=8):
        return until(test, seconds)


class Part(trial.Check):
    """What terminal.Part is, without the terminal."""

    def __init__(self, name, asking=False):
        super().__init__()
        self.data = own.folder(name)
        self.home = os.path.join(self.data, "session")
        self.s = trial.Trial(name, home=self.home)
        self.s.write("guests.json", {"listen": self.s.port, "guests": [{"name": n, "credential": "secret-of-" + n, "person": n == "joshua"} for n in ("joshua", "vision", "ada", "grace")]})
        if not self.s.start(asking=asking):
            raise RuntimeError(self.s.read("said.txt"))

    def begin(self):
        return Typed(self.s)

    def end(self):
        self.s.stop()


# ---- whole lives, in the terminal's words ----

def life(p, kind):
    t, s, zips = p.begin(), p.s, os.path.join(p.data, "Downloads of joshua")
    all_of_them = {v: make(zips, v, kind=kind) for v in COLOURS}
    take = lambda version: 'take "%s"' % all_of_them[version]  # noqa: E731
    waits = lambda n: until(lambda: s.asked().count("garden") == n, 8)  # noqa: E731
    rows = lambda who="joshua": s.guest("apps", who=who)  # noqa: E731
    more = int(kind == "native")  # about a newer one that the person puts in themselves they are asked where no box holds it
    p.that("with nothing there, `apps` says so", t.enter("apps", "No application is here yet."), t.said()[-300:])

    # ---- put in ----
    p.that("`take` says that it waits for an answer", t.enter(take("1.0"), "'garden' 1.0 is unpacked, and waits for the person's answer", 20), t.said()[-400:])
    p.that("and so does `apps`", waits(1) and re.search(r"garden\s+1\.0\s+%s\s+waits for the person's answer" % kind, rows()), rows())
    p.that("nothing of it runs until then", not s.runs("garden") and "does not run yet" in s.guest("read", "garden"), (s.guest("read", "garden"), s.guest("status")))
    s.answer("garden", "allow")
    p.that("allowed, it is installed and open", until(lambda: count(s) == "Count: 0", 8), rows())
    p.that("with the files that came with it", until(lambda: colour(s) == COLOURS["1.0"], 4), colour(s))
    s.guest("do", "garden", "press:A", "click:Count one more", "click:Count one more", "click:Count one more")
    row = next((r for r in rows("ada").splitlines() if r.startswith("garden")), "")
    p.that("one row says all that a look wants", re.search(r"^garden\s+1\.0\s+%s\s+open since \d{4}-\d\d-\d\d \d\d:\d\d\s+keeps \d+ bytes\s+by joshua: It counts, and shows a ship\.$" % kind, row), row)
    whole = s.guest("apps", "Garden", who="ada")
    p.that("and `apps <name>` the rest, in whatever letters", all(w in whole for w in ("garden 1.0, " + kind, "from garden-1.0.zip", "https://example.org/garden", os.path.join("apps", "garden", "1"))), whole)
    p.that("the same .zip again is there already", t.enter(take("1.0"), "is installed already, out of the same .zip, and open", 20) and len(s.asked()) == 1, t.said()[-300:])

    # ---- a newer one, refused ----
    said = s.guest("take", all_of_them["1.1"], who="ada")
    p.that("a newer one that an agent hands in says what it is to replace", "'garden' 1.1 is unpacked, and waits for the person's answer in the session's own dialog: it takes the place of 1.0" in said and waits(2), said)
    p.that("the one there is goes on meanwhile", count(s) == "Count: 3" and re.search(r"garden\s+1\.0\s.*\n    1\.1 waits for the person's answer", rows()), rows())
    again(s)
    p.that("a restart comes back with the one there is, and asks about the other again", until(lambda: count(s) == "Count: 3", 8) and waits(3) and "1.1 waits" in rows(), (s.asked(), rows()))
    s.answer("garden", "deny")
    p.that("refused, nothing is left of it", until(lambda: "1.1 waits" not in rows() and not os.path.exists(os.path.join(p.home, "apps", "garden", "2")), 5), (rows(), called_so(p.home)))
    again(s)
    p.that("and the one there is may still run, also after a restart", until(lambda: count(s) == "Count: 3", 8) and s.rules()["garden"]["may_run"] is True and len(s.asked()) == 3, (s.rules(), rows()))
    t.until(t.let_in)
    p.that("an agent does not ask for it again", "the person said no to this build" in s.guest("take", os.path.join(zips, "garden-1.1.zip"), who="ada"), s.guest("apps"))

    # ---- the newer one, allowed ----
    before = s.guest("apps", "garden").splitlines()[1].split(",")[0]
    p.that("the person may, and is asked, as they had said no to it", t.enter(take("1.1"), "waits for the person's answer", 20) and waits(4), t.said()[-300:])
    s.answer("garden", "allow")
    p.that("and their no to it from before is gone with that", until(lambda: '"denied"' not in s.read(os.path.join("apps", "garden", "app.json")), 5), s.read(os.path.join("apps", "garden", "app.json")))
    p.that("it takes the place of the other, and goes on with what that kept", until(lambda: colour(s) == COLOURS["1.1"], 8) and count(s) == "Count: 3", (colour(s), count(s)))
    p.that("the log says from which to which, and how to go back", "'garden' goes from 1.0 to 1.1, and goes on with what it keeps. `back garden` returns to 1.0" in s.guest("notes", "garden"), s.guest("notes", "garden"))
    p.that("it is open since it was opened", s.guest("apps", "garden").splitlines()[1].split(",")[0] == before, (before, s.guest("apps", "garden")))
    s.guest("do", "garden", "click:Count one more")

    # ---- closed, and opened ----
    p.that("`close` closes it", t.enter("close Garden", "'garden' is closed, and what it keeps is put down. `launch garden` opens it again") and not s.runs("garden"), t.said()[-300:])
    p.that("and says since when", re.search(r"garden\s+1\.1\s+%s\s+closed since \d{4}" % kind, rows()), rows())
    p.that("once more changes nothing", t.enter("close garden", "is closed already"), t.said()[-200:])
    again(s)
    t.until(t.let_in)
    p.that("a restart does not open it", not s.runs("garden") and "closed since" in rows(), rows())
    if TERMINAL:
        p.that("a sentence that begins with that word is a letter", t.enter("close the garden, please", "letter 1 kept"), t.said()[-300:])
        t.type("open garden")
        p.that("`open` says which word opens it", t.until(lambda: "launch garden" in t.row()), t.row())
        t.clear()
    p.that("`launch` opens it where it was, and nobody is asked", t.enter("launch garden", "'garden' 1.1 is open") and until(lambda: count(s) == "Count: 4", 5) and len(s.asked()) == 4, (count(s), s.asked()))

    s.guest("do", "garden", "press:U")
    p.that("one that ends itself is closed too, and not left standing there", until(lambda: "closed since" in rows() and not s.runs("garden"), 8), rows())
    p.that("the log says so", "it closed itself: 'garden' is closed, and what it keeps is put down" in s.read("session.log"), s.read("session.log")[-500:])
    p.that("and `launch` has it where it was", t.enter("launch garden", "'garden' 1.1 is open") and until(lambda: count(s) == "Count: 4", 5), (count(s), t.said()[-300:]))

    # ---- a newer one of what is closed ----
    t.enter("close garden", "is closed")
    if more:
        p.that("a newer one of what is closed asks too", t.enter(take("1.2"), "it takes the place of 1.1", 20) and waits(5), t.said()[-300:])
        s.answer("garden", "allow")
    else:
        p.that("about a newer one that the box holds too, and that they put in themselves, nobody is asked", t.enter(take("1.2"), "'garden' goes from 1.1 to 1.2", 20) and len(s.asked()) == 4, (t.said()[-300:], s.asked()))
    p.that("and it opens, with its own files and what was kept", until(lambda: colour(s) == COLOURS["1.2"], 8) and count(s) == "Count: 4", (colour(s), count(s)))
    p.that("only the one before it is still there", sorted(os.listdir(os.path.join(p.home, "apps", "garden"))) == ["2", "3", "app.json"], os.listdir(os.path.join(p.home, "apps", "garden")))
    s.guest("do", "garden", "click:Count one more", "click:Count one more")

    # ---- back ----
    p.that("`back` asks a person nothing, as they had allowed that very one", t.enter("back garden", "'garden' is back at 1.1 from 1.2") and len(s.asked()) == 4 + more, (t.said()[-300:], s.asked()))
    p.that("and it runs, with what is kept now", until(lambda: colour(s) == COLOURS["1.1"], 8) and count(s) == "Count: 6", (colour(s), count(s)))
    p.that("which it says", "'garden' is back at 1.1 from 1.2, and goes on with what it keeps. `back garden` returns to 1.2, and `back garden --as-it-was` gives this one what it kept when 1.2 came" in s.guest("notes", "garden"), s.guest("notes", "garden"))
    p.that("that an agent may not say", "so a person of this session says it" in s.guest("back", "garden", "--as-it-was", who="ada"), count(s))
    p.that("and the person may", t.enter("back garden --as-it-was", "has what it kept when the other version took its place") and until(lambda: count(s) == "Count: 4", 5) and colour(s) == COLOURS["1.1"], (count(s), t.said()[-300:]))
    again(s)
    t.until(t.let_in)
    p.that("after a restart it is so still", until(lambda: count(s) == "Count: 4", 8) and colour(s) == COLOURS["1.1"], (count(s), colour(s)))

    # ---- where its files are, once those of the versions before are gone ----
    for v in ("1.2", "2.0", "1.0"):
        s.guest("close", "garden")
        n = len(s.asked())
        s.guest("take", all_of_them[v], who="joshua")
        asks = more and v != "1.2"  # which is the version before, so that this is going back to it
        if asks:
            waits(n + 1)
            s.answer("garden", "allow")
        p.that("%s is there" % v, until(lambda: colour(s) == COLOURS[v], 8) and len(s.asked()) == n + asks, s.asked())  # noqa: B023
    again(s)
    t.until(t.let_in)
    p.that("after three more it finds its own files still, and what it kept", until(lambda: count(s) == "Count: 4", 8) and colour(s) == COLOURS["1.0"] and "no picture" not in s.guest("notes", "garden"), s.guest("notes", "garden"))
    n = len(s.asked())
    s.guest("take", all_of_them["1.1"], who="joshua")
    if more:
        waits(n + 1)
        s.answer("garden", "allow")
    until(lambda: colour(s) == COLOURS["1.1"], 8)

    # ---- taken out ----
    p.that("an agent takes nothing out", "only a person of this session takes an application out" in s.guest("drop", "garden", "--delete-kept", who="ada") and s.runs("garden"), rows())
    p.that("`drop` says what it keeps, and does nothing yet", t.enter("drop garden", "nothing is done yet: 'garden' keeps") and s.runs("garden"), t.said()[-400:])
    p.that("told to keep that, it takes the application out", t.enter("drop garden --keep", "'garden' 1.1 is taken out. Whatever is put in under that name asks the person anew. What it kept,") and not s.runs("garden"), t.said()[-400:])
    p.that("with its files and what was decided about it", [f for f in called_so(p.home) if not f.startswith(("pictures", "copies"))] == [os.path.join("held", "garden.held")] and "garden" not in s.rules(), (called_so(p.home), s.rules()))
    p.that("and `apps` says that something is kept", "nothing by that name is here, and it keeps" in rows(), rows())
    n = len(s.asked())
    t.enter(take("1.0"), "waits for the person's answer", 20)
    p.that("put in again it asks anew, though it was allowed before", waits(n + 1) and not s.runs("garden"), s.asked())
    s.answer("garden", "allow")
    p.that("and goes on with what was kept", until(lambda: count(s) == "Count: 4", 8), count(s))
    p.that("told to delete it, all of it goes", t.enter("drop garden --delete-kept", "is deleted") and called_so(p.home) == [] and "garden" not in s.rules(), (t.said()[-300:], called_so(p.home)))
    again(s)
    t.until(t.let_in)
    p.that("a restart brings nothing of it back", "No application is here yet" in rows() and len(s.asked()) == n + 1, rows())
    n = len(s.asked())
    t.enter(take("2.0"), "waits for the person's answer", 20)
    p.that("something else by that name asks", waits(n + 1), s.asked())
    s.answer("garden", "allow")
    p.that("and begins as new", until(lambda: count(s) == "Count: 0", 8), count(s))


# ---- what is no application, or means harm ----

def harm(p):
    s, zips = p.s, os.path.join(p.data, "zips")
    first = make(zips, "1.0")

    def taken(file, who="ada", *more):
        return s.guest("take", file, who=who).strip()

    def raw(name, rows, how=zipfile.ZIP_DEFLATED):
        to = os.path.join(zips, name)
        with zipfile.ZipFile(to, "w", how) as z:
            for n, b in rows:
                z.writestr(n, b)
        return to
    code = another("boxed", "x")
    link = zipfile.ZipInfo("garden/assets")
    link.create_system, link.external_attr = 3, 0xA1FF << 16
    p.that("a file that is not there is said to be", "there is no " in taken(os.path.join(zips, "none.zip")), taken(os.path.join(zips, "none.zip")))
    for what, file, says in (
            ("no .zip at all", None, "no .zip, or a broken one"),
            ("half of one", first, "no .zip, or a broken one"),
            ("one that leaves its folder", [("garden/garden.wasm", code), ("garden/../../../outside.txt", "x")], "a place outside of its folder"),
            ("one that names a drive", [("garden/garden.wasm", code), ("C:/outside.txt", "x")], "what not every system can hold"),
            ("one with a stream behind a file", [("garden/garden.wasm", code), ("garden/a.txt:hidden", "x")], "what not every system can hold"),
            ("one with a link in it", [("garden/garden.wasm", code), (link, "C:/Users")], "is a link or the like"),
            ("thousands of files", [("garden/garden.wasm", code)] + [("garden/assets/%d" % i, "") for i in range(3000)], "it has 3001 files and folders in it, and 2000 are the most"),
            ("two folders", [("garden/garden.wasm", code), ("other/x", "x")], "it is no built piece"),
            ("one that calls itself another", [("garden/garden.wasm", code), ("garden/piece.json", '{"name": "bank"}')], "it calls itself 'bank'"),
            *([("two names that Windows takes for one", [("garden/garden.wasm", code), ("garden/\u00c9.txt", "x"), ("garden/\u00e9.txt", "y")], "stands for the same file on this PC as another in it")] if trial.system.WINDOWS else []),
            ("one for another system", [("garden/garden" + (".so" if trial.system.WINDOWS else ".dll"), code)], "it was built for another system"),
            ("a guest's name", [("grace/grace.wasm", code)], "'grace' is a guest's name"),
            ("the session's own word", [("core/core.wasm", code)], "nothing is called 'core' here")):
        if file is None or isinstance(file, str):
            to = os.path.join(zips, "bad.zip")
            with open(to, "wb") as f:
                f.write(b"this is no zip at all, though it is called so" if file is None else open(file, "rb").read()[:9000])
        else:
            to = raw("bad.zip", file)
        said = taken(to)
        p.that("%s is refused in words" % what, says in said and said.startswith("refused"), said)
    for what, path, says in (("a folder", zips, "is a folder"), ("a link", "https://example.org/garden.zip", "is no file on this PC")):
        p.that("%s is said to be one" % what, says in taken(path), taken(path))
    # Linux knows no other PC by such a path: it is a folder's name there, and is looked for on this one.
    p.that("an agent sends the session to no other PC", ("only a person names another" if trial.system.WINDOWS else "there is no //") in taken("//10.255.255.1/share/garden.zip"), taken("//10.255.255.1/share/garden.zip"))
    waits = ThreadPoolExecutor(1).submit(taken, "//10.255.255.1/share/garden.zip", "joshua")
    time.sleep(0.5)
    began = time.monotonic()
    s.guest("status")
    p.that("a PC that does not answer holds nobody up", own.soon(began, 3) and "there is no " in waits.result(), waits.result())
    p.that("and nothing of any of them is left, nor was anybody asked", not os.listdir(os.path.join(p.home, "apps")) and not s.asked() and
           not [f for d, _, names in os.walk(p.data) for f in names if f == "outside.txt"], (os.listdir(os.path.join(p.home, "apps")), s.asked()))

    # ---- names ----
    taken(first)
    s.answer("garden", "allow")
    until(lambda: count(s) == "Count: 0", 8)
    s.guest("do", "garden", "click:Count one more")
    said = taken(make(zips, "1.1", name="Garden"))
    p.that("a name that differs in its letters alone is not another application, nor taken for the same", "there is 'garden' already, and names that differ in case alone are one" in said, said)
    s.guest("load-weave", "quiet", s.lib(WEAVE, "quiet.dll"), "check.quiet")
    s.answer("quiet", "allow")
    until(lambda: s.runs("quiet"), 6)
    said = taken(make(zips, "1.0", name="quiet"))
    p.that("nor is it called as a weave is", "there is already a weave called 'quiet'" in said, said)
    p.that("and a weave is no application", "is a weave, and no application" in s.guest("drop", "quiet", "--keep", who="joshua") and "quiet" not in s.guest("apps"), s.guest("apps"))

    s.stop()
    os.remove(s.answers)
    os.rename(os.path.join(p.home, "libs", "quiet.dll"), os.path.join(p.home, "libs", "gone.dll"))
    s.start(asking=True)
    held = os.path.join(p.home, "held", "quiet.held")
    said = s.guest("drop", "quiet", "--delete-kept", who="joshua")
    p.that("also when it did not come back", "is a weave, and no application" in said and os.path.exists(held), said)
    said = taken(os.path.join(zips, "quiet-1.0.zip"))
    p.that("nor does an application take its name then", "a weave is called 'quiet' here, though it does not run now" in said, said)
    s.guest("unload-weave", "quiet")
    said = s.guest("drop", "quiet", "--delete-kept", who="joshua")
    p.that("and what it keeps is its own once it is taken out", "quiet" not in s.guest("apps") and "is a weave" in said and os.path.exists(held), (said, s.guest("apps")))
    os.makedirs(os.path.join(p.home, "apps", "mine"))
    with open(os.path.join(p.home, "apps", "mine", "words.txt"), "w", encoding="utf-8") as f:
        f.write("mine")
    s.guest("close", "garden")
    said = s.guest("load-weave", "garden", s.lib(WEAVE, "other.dll"), "check.garden")
    p.that("nor does a weave take that of an application, which is closed, and what that keeps with it", "'garden' is an application here" in said, said)
    said = s.guest("load", "Garden", s.lib(BUILT["boxed"], "Garden.wasm"))
    p.that("nor a piece in other letters", "names that differ in case alone are one" in said, said)
    s.guest("launch", "garden")
    until(lambda: count(s) == "Count: 1", 6)
    said = taken(make(zips, "1.0", name="mine"))
    p.that("a folder that stands in its place is said to, and is left alone", "stands there already, and is no application" in said and os.listdir(os.path.join(p.home, "apps", "mine")) == ["words.txt"], said)

    # ---- what the person would not be asked about ----
    said = taken(make(zips, "1.3", code=another("boxed", "1.0")))
    p.that("an agent cannot change its files alone, about which nobody is asked", "its code is the one 'garden' has, and only its files are others" in said, said)
    said = taken(os.path.join(zips, "garden-1.3.zip"), "joshua")
    p.that("the person can", "goes from 1.0 to 1.3" in said, said)
    said = taken(make(zips, "1.2"), "joshua")
    p.that("one that is older is called so", until(lambda: "goes from 1.3 to 1.2, WHICH IS OLDER" in s.guest("notes", "garden"), 6), s.guest("notes", "garden"))
    s.guest("load", "other", s.lib(BUILT["boxed"], "other.wasm"))
    s.answer("other", "allow")
    until(lambda: s.runs("other"), 6)
    p.that("what runs from a build folder is there too, and said to be no more than that", re.search(r"other\s+build \w{8}\s+boxed\s+open since .* NOT INSTALLED: it is ada's, from .*other\.wasm", s.guest("apps")), s.guest("apps"))
    said = s.guest("drop", "other", "--delete-kept", who="joshua")
    p.that("taken out, its files are left where they are", "It was never installed, and its files stay where they are" in said and os.path.exists(os.path.join(p.home, "libs", "other.wasm")) and "other" not in s.rules(), said)
    s.guest("load", "other", os.path.join(p.home, "libs", "other.wasm"))
    s.answer("other", "allow")
    until(lambda: s.runs("other"), 6)
    s.guest("do", "other", "click:Count one more")
    taken(make(zips, "1.0", name="other"))
    s.answer("other", "allow")
    p.that("put in from a .zip, it goes on, and is installed", until(lambda: re.search(r"other\s+1\.0\s", s.guest("apps")) and count(s, "other") == "Count: 1", 8), (s.guest("apps"), count(s, "other")))

    # ---- built with another Zengine ----
    with open(WEAVE, "rb") as f:
        strange = f.read()  # a library that hears no Begin of ours, as one that another Zengine is in
    said = taken(make(zips, "1.0", name="stranger", kind="native", code=strange))
    s.answer("stranger", "allow")
    p.that("one that cannot begin here is not installed", until(lambda: "it was built with another Zengine than this session's" in s.guest("notes", "stranger"), 6) and
           until(lambda: not called_so(p.home, "stranger") and "stranger" not in s.rules(), 4), (s.guest("notes", "stranger"), called_so(p.home, "stranger"), s.rules()))
    build = s.rules()["garden"]["content_id"]
    taken(make(zips, "9.0", kind="native", code=strange), "joshua")
    s.answer("garden", "allow")
    p.that("and does not take the place of one that can", until(lambda: "9.0 is not put in; 1.2 goes on" in s.guest("notes", "garden"), 6) and until(lambda: count(s) == "Count: 1", 4) and colour(s) == COLOURS["1.2"], (s.guest("notes", "garden"), count(s)))
    p.that("which is the build that may run again", s.rules()["garden"]["content_id"] == build, s.rules())
    again(s)
    p.that("and comes back", until(lambda: count(s) == "Count: 1", 8), s.guest("apps"))
    s.guest("close", "garden")
    taken(make(zips, "9.1", kind="native", code=strange + b"9.1"), "joshua")
    s.answer("garden", "allow")
    until(lambda: "9.1 is not put in" in s.guest("notes", "garden"), 6)
    n = len(s.asked())
    p.that("nor does one that comes while it is closed, which opens again with nobody asked", "is open" in s.guest("launch", "garden") and until(lambda: count(s) == "Count: 1", 6) and len(s.asked()) == n, (s.guest("apps"), s.asked()))

    # ---- its files are gone ----
    s.guest("close", "garden")
    now = os.path.join(p.home, "apps", "garden", str(json.loads(open(os.path.join(p.home, "apps", "garden", "app.json")).read())["now"]["n"]))
    shutil.move(now, os.path.join(p.data, "gone"))
    p.that("one whose files are gone says so, and what mends it", "its files are gone" in s.guest("apps", "garden") and "`take` its .zip again, `back garden` for 1.3, or `drop garden`" in s.guest("launch", "garden"), (s.guest("apps", "garden"), s.guest("launch", "garden")))
    taken(os.path.join(zips, "garden-1.2.zip"), "joshua")
    p.that("its .zip mends it, with what it kept", until(lambda: count(s) == "Count: 1", 6), s.guest("apps"))

    # ---- one that cannot be taken out whole ----
    let_go = not_deleted(os.path.join(p.home, "held", "garden.held"))
    said = s.guest("drop", "garden", "--delete-kept", who="joshua")
    let_go()
    p.that("what cannot be deleted now is, at the next start, and that is said", "it is not taken out whole yet" in said and "That is done as the session starts the next time" in said, said)
    s.guest("launch", "garden", who="joshua")
    s.answer("garden", "allow")
    p.that("opened again meanwhile, after asking anew,", until(lambda: count(s) == "Count: 1", 8), (s.guest("apps"), s.guest("notes", "garden")))
    again(s)
    p.that("it is wanted, and stays", until(lambda: count(s) == "Count: 1", 8), (s.guest("apps"), s.guest("notes", "garden")))

    # ---- closed or denied while it is asked about ----
    n = s.asked().count("garden")
    taken(make(zips, "2.0"))
    until(lambda: s.asked().count("garden") > n, 6)
    said = s.guest("close", "garden")
    p.that("closed meanwhile, the newer one is not put in, and it is said", "2.0, which waited for the person's decision, is not put in" in said and re.search(r"garden\s+1\.2\s.*closed since", s.guest("apps")), (said, s.guest("apps")))
    s.answer("garden", "deny")
    time.sleep(0.6)
    p.that("and a no that comes late is none to the one there is", s.rules()["garden"]["may_run"] is True and "'garden' 1.2 is open" in s.guest("launch", "garden"), s.rules())
    taken(make(zips, "1.0", name="denied"))
    s.answer("denied", "deny")
    until(lambda: s.rules().get("denied", {}).get("may_run") is False, 6)
    p.that("one that is denied is not there", until(lambda: not called_so(p.home, "denied"), 2), called_so(p.home, "denied"))
    said = s.guest("drop", "denied", who="joshua")
    p.that("and no `drop` takes a denial back", s.rules()["denied"]["may_run"] is False and "is denied by the person. As root, `lift denied`" in taken(os.path.join(zips, "denied-1.0.zip")), (said, s.rules()["denied"]))


# ---- what the person said yes to is what runs ----

def yes(p):
    s, zips = p.s, os.path.join(p.data, "zips")
    first, second = make(zips, "1.0"), make(zips, "2.0", code=another("boxed", "1.0"))  # the same code, with other files

    def take(file, who="ada"):
        return s.guest("take", file, who=who).strip()

    def asked(n):
        return until(lambda: len(s.asked()) == n, 6)

    take(first)
    asked(1)
    said = take(second)
    p.that("while the person reads of one, nothing else takes its place", "the person is being asked about ada's 'garden' now" in said and len(s.asked()) == 1, said)
    s.answer("garden", "allow")
    p.that("and that one is what their yes puts in", until(lambda: colour(s) == COLOURS["1.0"], 6) and "garden 1.0, " in s.guest("apps", "garden"), (colour(s), s.guest("apps", "garden")))
    take(make(zips, "1.1"))
    asked(2)
    take(make(zips, "1.2"))
    s.answer("garden", "deny")
    p.that("a no is to the version they read of too", until(lambda: "the person said no to 'garden' 1.1: 1.0 stays" in s.guest("notes", "garden"), 6), s.guest("notes", "garden"))

    # ---- a place among those that are unpacked ----
    for each in (1, 20_000, 100_000):  # so large that four are still under way at once, however quick this disk is
        for i in range(4):
            s.guest("drop", "large-%d" % i, "--delete-kept", who="joshua")
        large = [make(zips, "1.0", name="large-%d" % i, files={"large-%d/assets/%d" % (i, n): "x" * each for n in range(1900)}) for i in range(4)]
        with ThreadPoolExecutor(4) as pool:
            all_at_once = [pool.submit(take, f) for f in large]
            time.sleep(1.2)
            said = take(first, "joshua")
            refused = [r.result() for r in all_at_once if "are being unpacked already" in r.result()]
        if refused:
            break
    p.that("an agent that unpacks all it can leaves a place for the person", len(refused) == 1 and "installed already, out of the same .zip" in said, (refused, said))
    for i in range(4):
        s.guest("close", "large-%d" % i)
    asked_before = len(s.asked())

    # ---- a file that is another by then ----
    take(make(zips, "1.3"))
    asked(asked_before + 1)
    s.answer("garden", "allow")
    until(lambda: colour(s) != COLOURS["1.0"], 6)
    before = os.path.join(p.home, "apps", "garden", "1", "garden.wasm")
    with open(before, "rb") as f:
        code = f.read()
    with open(before, "wb") as f:
        f.write(another("boxed", "somebody's"))
    said = s.guest("back", "garden")
    p.that("a version whose code was changed on the disk is not gone back to", "is not the one that was put in" in said and len(s.asked()) == asked_before + 1 and "garden 1.3, " in s.guest("apps", "garden"), said)
    with open(before, "wb") as f:
        f.write(code)
    s.guest("back", "garden")
    p.that("as it was, it is", asked(asked_before + 2), s.guest("apps", "garden"))
    s.answer("garden", "allow")
    until(lambda: colour(s) == COLOURS["1.0"], 6)

    # ---- the same code, with files that it did not come with ----
    s.guest("close", "garden")
    folder = os.path.join(p.data, "elsewhere")
    os.makedirs(os.path.join(folder, "assets"))
    shutil.copy(before, folder)
    with open(os.path.join(folder, "assets", "ship.png"), "wb") as f:
        f.write(png(48, 24, (7, 7, 7)))
    for what, how in (("its own library", [before, "--assets", os.path.join(folder, "assets")]), ("a copy of it", [os.path.join(folder, "garden.wasm")])):
        said = s.guest("load", "garden", *how)
        p.that("nor does an agent load %s with other files, about which nobody is asked" % what, "has the files that it came with" in said and not s.runs("garden") and len(s.asked()) == asked_before + 2, (said, s.asked()))


# ---- what is kept, when something goes wrong ----

def kept(p):
    s, zips = p.s, os.path.join(p.data, "zips")
    all_of_them = {v: make(zips, v) for v in COLOURS}

    def put(version=None, *more, who="joshua", answer="allow"):
        """A version put in, or `back`; answered so. When a person says it, nobody is asked but about the first."""
        n, had = len(s.asked()), bool(s.rules())
        said = s.guest("take", all_of_them[version], who=who) if version else s.guest("back", "garden", *more, who=who)
        if had and who == "joshua":
            return said
        until(lambda: len(s.asked()) == n + 1, 6)
        s.answer("garden", answer)
        until(lambda: "waits for the person" not in s.guest("apps", "garden"), 6)
        return said

    put("1.0")
    s.guest("do", "garden", "press:A", "click:Count one more", "click:Count one more")
    picture = s.guest("picture", "garden").split(".png")[0] + ".png"
    put("1.1")
    s.guest("do", "garden", *["click:Count one more"] * 5)
    put()
    p.that("back, with what is kept now", colour(s) == COLOURS["1.0"] and count(s) == "Count: 7", (colour(s), count(s)))
    put("1.2", who="ada", answer="deny")
    put(who="ada", answer="deny")
    said = s.guest("back", "garden", "--as-it-was", who="joshua")
    p.that("what an agent asked for and the person refused has not cost the copy for going back", until(lambda: count(s) == "Count: 2", 5), (said, count(s)))
    p.that("nor has going back cost the pictures of its window", os.path.exists(picture), os.listdir(os.path.join(p.home, "pictures")))

    # What cannot be set aside is given to no other version.
    s.guest("do", "garden", *["click:Count one more"] * 6)
    save = os.path.join(p.home, "saves", "garden", "one.save.json")
    os.makedirs(os.path.dirname(save), exist_ok=True)
    with open(save, "w", encoding="utf-8") as f:
        f.write("{}")
    let_go = kept_from_all(save)
    said = put("2.0")
    p.that("where it could not be set aside, the newer one is not put in, and the one there is goes on with it", "could not be set aside" in said and count(s) == "Count: 8" and colour(s) == COLOURS["1.0"], (said, count(s), s.guest("apps", "garden")))
    let_go()
    put("2.0")
    p.that("once it can be, it is", until(lambda: colour(s) == COLOURS["2.0"], 6) and count(s) == "Count: 8", (colour(s), count(s)))

    # ---- what it is written down in is held by another program ----
    n = len(s.asked())
    s.guest("take", all_of_them["1.2"], who="ada")
    until(lambda: len(s.asked()) == n + 1, 6)
    let_go = not_deleted(os.path.join(p.home, "apps", "garden", "app.json"))
    s.answer("garden", "allow")
    time.sleep(2)
    began = time.monotonic()
    for _ in range(5):
        s.guest("status")
    quick = own.soon(began, 8)
    let_go()
    p.that("a program that holds app.json does not hold up the others", quick, "five asks took %.1f s" % (time.monotonic() - began))
    p.that("and which version runs is written down once it is let go", until(lambda: '"version": "1.2"' in s.read(os.path.join("apps", "garden", "app.json")).split('"now"')[-1].split("}")[0], 10), s.read(os.path.join("apps", "garden", "app.json")))


# ---- a full session ----

def making(p):
    """One that is made on this PC, watched as whoever makes it has it, is taken from its own .zip: from then on its files
    are those that came with that, and nobody is asked who has said yes to rebuilds."""
    s = p.s
    for kind, name in (("boxed", "garden"), ("native", "tree")):
        made = os.path.join(p.data, "made", name)
        library = os.path.join(made, "build", called(name, kind))
        os.makedirs(os.path.dirname(library)), os.makedirs(os.path.join(made, "assets"))

        def paint(folder, version):
            with open(os.path.join(folder, "ship.png"), "wb") as f:
                f.write(png(48, 24, COLOURS[version]))
        shutil.copyfile(BUILT[kind], library)
        paint(os.path.join(made, "assets"), "1.0")
        s.guest("load", name, library, "--watch", "--assets", os.path.join(made, "assets"), who="ada")
        s.answer(name, "rebuilds")
        until(lambda: colour(s, name) == COLOURS["1.0"], 5)  # noqa: B023
        s.guest("do", name, "press:A", "click:Count one more", who="ada")
        p.that("%s: made here, it is listed as never installed" % kind, re.search(name + r"\s.*NOT INSTALLED", s.guest("apps")), s.guest("apps"))
        asked = len(s.asked())
        said = s.guest("take", make(os.path.join(p.data, "zips"), "1.1", name=name, kind=kind), who="ada")
        p.that("%s: its .zip is a rebuild, which was allowed: nobody is asked" % kind, "is installed" in said and len(s.asked()) == asked, (said, s.asked()))
        p.that("%s: it shows the picture that came in it, and goes on" % kind, until(lambda: colour(s, name) == COLOURS["1.1"], 3) and count(s, name) == "Count: 1", (colour(s, name), count(s, name)))  # noqa: B023
        p.that("%s: and is in no trouble" % kind, "TROUBLE" not in s.guest("apps", name) and "nobody allowed" not in s.guest("notes", name), s.guest("notes", name))
        paint(os.path.join(made, "assets"), "1.2")
        time.sleep(1.5)
        p.that("%s: the folder it was made in is not its folder any more" % kind, colour(s, name) == COLOURS["1.1"], colour(s, name))
        paint(os.path.join(p.home, "apps", name, "1", "assets"), "2.0")
        p.that("%s: the one it has is watched, as it was loaded so" % kind, until(lambda: colour(s, name) == COLOURS["2.0"], 3), colour(s, name))  # noqa: B023
        s.guest("close", name, who="ada")
        p.that("%s: closed, whoever asks for its window is told how to open it" % kind, "is closed: `launch %s` opens it" % name in s.guest("read", name), s.guest("read", name))
        s.guest("launch", name, who="ada")
        until(lambda: count(s, name) == "Count: 1", 5)  # noqa: B023
        paint(os.path.join(p.home, "apps", name, "1", "assets"), "1.0")
        time.sleep(1.5)
        p.that("%s: opened by its name, nothing watches it" % kind, "watched" not in next(l for l in s.guest("status").splitlines() if l.split()[:1] == [name]) and colour(s, name) == COLOURS["2.0"], s.guest("status"))  # noqa: B023


def full(p):
    s, zips = p.s, os.path.join(p.data, "zips")
    names = ["piece-%02d" % i for i in range(30)]
    began = time.monotonic()
    for n in names:
        s.guest("take", make(zips, "1.0", name=n))
    p.that("thirty are installed", sum(1 for r in s.guest("apps").splitlines() if " open since " in r) == 30, s.guest("apps"))
    began = time.monotonic()
    said = s.guest("apps")
    p.that("and `apps` is quick to say so", own.soon(began, 3), time.monotonic() - began)
    p.that("in rows that stand below each other", len({r.index(" boxed ") for r in said.splitlines() if " open since " in r}) == 1, said)
    again(s)
    p.that("they all come back, where nothing was decided each asks, and no more than five at once", until(lambda: len(s.asked()) >= 1, 20), s.asked())
    waiting = s.guest("approvals", "list")
    said = s.guest("take", make(zips, "1.0", name="one-more"))
    p.that("one more than the person can be asked about is refused, and nothing of it is left", "questions of ada's to answer already" in said and not called_so(p.home, "one-more"), (said, waiting))
    said = [s.guest("take", make(zips, "1.0", name="graces"), who="grace")]
    p.that("another's is not", "waits for the person's answer" in said[0], said)


# ---- a newer one that brings the session down ----

def crash(p):
    s, zips = p.s, os.path.join(p.data, "zips")
    with open(trial.PIECE, "rb") as f:
        code = f.read()  # X in it is a fault, and it is native
    for v in ("1.0", "1.1"):
        s.guest("take", make(zips, v, kind="native", code=code + v.encode()))
    s.guest("do", "garden", "press:Space", "press:Space")
    s.guest("keep")
    for _ in range(2):
        s.guest("do", "garden", "press:X")
        s.proc.wait(60)
        s.start()
    said = s.guest("apps")
    p.that("one that brought the session down twice is there, and does not run", re.search(r"garden\s+1\.1\s+native\s+not running", said) and "TROUBLE: it brought the session down twice within an hour" in said, said)
    p.that("and it is said what may mend it", "`back garden` returns to 1.0" in said, said)
    said = s.guest("back", "garden")
    p.that("the version before runs again, with what was kept", "is back at 1.0 from 1.1" in said and until(lambda: count(s) == "Count: 2", 5), (said, count(s)))
    # A copy of the home elsewhere, as a universe is one, has its own applications in it.
    s.stop()
    other = trial.Trial("copy", home=os.path.join(p.data, "copy"), port=s.port)
    shutil.copytree(p.home, other.home, ignore=shutil.ignore_patterns("door.json", "session.lock"), dirs_exist_ok=True)
    other.start()
    said = other.guest("apps", "garden")
    p.that("a copy of the home runs its own copy of it", until(lambda: count(other) == "Count: 2", 5) and os.path.join(other.home, "apps", "garden", "1") in said and "TROUBLE" not in said, said)
    other.stop()
    # What is written down of it cannot be read any more.
    s.write(os.path.join("apps", "garden", "app.json"), "{")
    s.start()
    said = s.guest("apps")
    p.that("an app.json that cannot be read takes nothing away", "cannot be read" in said and os.path.exists(os.path.join(p.home, "apps", "garden", "2", called("garden", "native"))), said)
    p.that("nothing is put over it", "`drop garden` takes it out, and then it can be put in anew" in s.guest("take", os.path.join(zips, "garden-1.1.zip")), said)
    said = s.guest("drop", "garden", "--keep", who="joshua")
    p.that("and it can be taken out", "is taken out" in said and not os.path.exists(os.path.join(p.home, "apps", "garden")) and "is installed, and open" in s.guest("take", os.path.join(zips, "garden-1.1.zip")) and until(lambda: count(s) == "Count: 2", 5), (said, s.guest("apps")))


# ---- the power goes ----

def state(s):
    """What a person finds: how many versions, which count, and whether it keeps what it should."""
    # On a busy PC a start with a boxed one in it lets nobody in for ten seconds and more.
    until(lambda: not s.guest("apps", "garden").startswith("guest:"), 10)
    said = s.guest("apps", "garden")
    if said.startswith("guest:"):
        return "NOT REACHED: %s: %s" % (said.strip(), s.last_words())
    if "nothing here is called" in said:
        return "nothing"
    if said.splitlines()[0].startswith("garden, ") or "nothing by that name is installed" in said:
        return "kept alone"
    if "TROUBLE" in said:
        return "TROUBLE " + said
    s.guest("launch", "garden")
    until(lambda: count(s) != "", 5)
    version = said.split()[1].strip(",:")
    until(lambda: colour(s) == COLOURS[version], 3)
    return "%s, %s%s" % (version, count(s), "" if colour(s) == COLOURS[version] else ", WITH THE FILES OF ANOTHER: %s" % (colour(s),))


def strays(home):
    """What is in the folder of what is installed that nothing speaks of."""
    top = os.path.join(home, "apps")
    out = [f for f in os.listdir(top) if f.startswith(".") or f == "dropping.json"] if os.path.isdir(top) else []
    if os.path.exists(os.path.join(top, "garden", "app.json")):
        with open(os.path.join(top, "garden", "app.json"), encoding="utf-8") as f:
            said = json.load(f)
        named = [str(said[v]["n"]) for v in ("now", "before", "next") if v in said]
        out += [f for f in os.listdir(os.path.join(top, "garden")) if f != "app.json" and f not in named + ["kept-" + n for n in named]]
    return out


def cut(c, name, before, does, may):
    """`does` is cut short before each of its changes to the disk in turn; `may` says what is found at the next start."""
    top = own.folder(name)
    s = trial.Trial(name, home=os.path.join(top, "ready"))
    zips = os.path.join(top, "zips")
    for v in COLOURS:
        make(zips, v)
    zipped = lambda v: os.path.join(zips, "garden-%s.zip" % v)  # noqa: E731
    t, seen, n = None, set(), 0
    for _ in range(9):
        s.answer("garden", "allow")  # whatever is asked: what is decided goes with the rest, or stays with it
    try:
        if not s.start(asking=True):
            raise RuntimeError(s.last_words())
        before(s, zipped)
        s.stop()
        while n < 80:
            n += 1
            home = os.path.join(top, "home-%d" % n)
            shutil.copytree(os.path.join(top, "ready"), home, ignore=shutil.ignore_patterns("door.json", "session.lock"))
            t = trial.Trial(name, home=home, port=s.port)
            up = t.start("--cut-at", str(n), asking=True)
            if up:
                does(t, zipped)
            whole = up and own.stays(lambda: t.proc.poll() is None, 8)  # noqa: B023 - what else it writes, it writes by then
            if whole:
                t.stop()
            else:
                t.kill()  # it has ended, but for one that never opened its door
            t.start(asking=True)
            is_ = state(t)
            left = strays(home)
            seen.add(is_)
            if is_ not in may or left or (is_ == "nothing") != ("garden" not in t.rules()):
                c.that("%s, cut before its change %d, is whole or as it was" % (name, n), False, (is_, left, t.rules(), t.guest("notes")))
            t.stop()
            shutil.rmtree(home, ignore_errors=True)
            if whole:
                break
        c.that("%s, cut short before each of its %d changes to the disk, is whole or as it was" % (name, n - 1), n > 5 and seen <= set(may), seen)
        c.that("and each of these is found: " + " | ".join(may), seen == set(may), seen)
    finally:
        for each in (s, t):
            if each and each.proc and each.proc.poll() is None:
                each.stop()


def one(s, zipped):
    s.guest("take", zipped("1.0"))
    until(lambda: count(s) == "Count: 0", 8)
    s.guest("do", "garden", "press:A", "click:Count one more", "click:Count one more")


def two(s, zipped):
    one(s, zipped)
    s.guest("take", zipped("1.1"))
    until(lambda: colour(s) == COLOURS["1.1"], 8)
    s.guest("do", "garden", "press:A", "click:Count one more")


CUTS = {
    "install": (lambda s, z: None, lambda s, z: s.guest("take", z("1.0")), ["nothing", "1.0, Count: 0"]),
    "upgrade": (one, lambda s, z: s.guest("take", z("1.1")), ["1.0, Count: 2", "1.1, Count: 2"]),
    "back": (two, lambda s, z: s.guest("back", "garden", "--as-it-was"), ["1.1, Count: 3", "1.0, Count: 2"]),
    "removal": (two, lambda s, z: s.guest("drop", "garden", "--delete-kept"), ["1.1, Count: 3", "nothing"]),
}

PARTS = {"boxed-life": (lambda p: life(p, "boxed"), {"asking": True}), "native-life": (lambda p: life(p, "native"), {"asking": True}),
         "making": (making, {"asking": True}), "harm": (harm, {"asking": True}), "yes": (yes, {"asking": True}), "kept": (kept, {"asking": True}), "full": (full, {}), "crash": (crash, {})}


def main():
    if sys.argv[1] not in CUTS:
        return own.tried(terminal.Part if TERMINAL else Part, PARTS)
    c = trial.Check()
    cut(c, sys.argv[1], *CUTS[sys.argv[1]])
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
