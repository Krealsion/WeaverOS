"""boxed: a piece in Loom's box, in a session of its own: what it can do, what it cannot, and what comes of it
when it does what it should not. The same file runs on every system.

For session/speech.cpp, decide.cpp, approvals.cpp and session.cpp, and cmake/LivingBox.cmake, which takes a wasi-sdk
(-DLIVING_WASI_SDK). Where there is no root, on Linux until now, the person answers by the test seam alone, and what root
would have shown or taken back is not tried.
"""
CHECK = {"seconds": 60, "needs": ["box"], "parts": {
    "life": {"seconds": 120}, "kinds": {}, "seed": {}, "words": {"needs": ["box", "windows"]}, "files": {}, "watched": {}, "own": {}, "clock": {"seconds": 90}, "crowded": {"seconds": 150}, "asleep": {"seconds": 120}, "old": {"needs": ["box", "windows"]}}}

import json
import os
import shutil
import struct
import subprocess
import sys
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
import where  # noqa: E402
from trial import PIECE, REPO, WEAVE, own, until  # noqa: E402
ROOT = where.system.WINDOWS
if ROOT:
    import root  # noqa: E402

BUILT = os.path.join(REPO, "build", "pieces")


def png(wide, tall, colour=(255, 128, 32)):
    def part(tag, body):
        return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body))
    return b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", wide, tall, 8, 2, 0, 0, 0)) + part(b"IDAT", zlib.compress((b"\0" + bytes(colour) * wide) * tall)) + part(b"IEND", b"")


def pixel(file, x, y):
    """One pixel of a picture the session took: a .png as Zengine writes it, each row as it is or as it differs from the one above."""
    with open(file, "rb") as f:
        b = f.read()
    wide, at, packed = struct.unpack(">I", b[16:20])[0], 8, b""
    while at < len(b):
        n = struct.unpack(">I", b[at:at + 4])[0]
        packed += b[at + 8:at + 8 + n] if b[at + 4:at + 8] == b"IDAT" else b""
        at += n + 12
    raw, row, above = zlib.decompress(packed), wide * 4 + 1, bytes(wide * 4)
    for i in range(y + 1):
        line = raw[i * row:(i + 1) * row]
        above = line[1:] if line[0] == 0 else bytes((p + q) & 255 for p, q in zip(line[1:], above))
    return tuple(above[x * 4:x * 4 + 3])


def module_that_wants(name):
    """A module that does nothing but ask for one call of the system's, as WASI names it."""
    def part(kind, body):
        return bytes([kind, len(body)]) + body
    text = lambda t: bytes([len(t)]) + t.encode()  # noqa: E731
    return b"\0asm\x01\0\0\0" + part(1, b"\x01\x60\x00\x01\x7f") + part(2, b"\x01" + text("wasi_snapshot_preview1") + text(name) + b"\x00\x00")


def another(path):
    """Another build of the same module: a part of its own that says nothing, as what stands after a module's end is no module."""
    body = b"\x03try" + os.urandom(16)
    with open(path, "ab") as f:
        f.write(b"\0" + bytes([len(body)]) + body)


def put(source, path):
    """Those bytes in that file's place, whatever it is called: a module is told by its first bytes, and never by its name."""
    shutil.copyfile(source, path + ".next")
    os.replace(path + ".next", path)


def leads(at, to):
    """`at` is a link by now, and leads to that folder."""
    if where.system.WINDOWS:
        subprocess.run(["cmd", "/c", "mklink", "/J", at, to], capture_output=True, check=True)
    else:
        os.symlink(to, at, target_is_directory=True)


def unlink(at):
    """That link away again, and nothing of what it leads to."""
    (os.rmdir if where.system.WINDOWS else os.unlink)(at)


class Answered:
    """A session such as root.Part makes, for where there is no root: `do("allow box", ...)` is the person's answer to
    the question that is up."""

    def __init__(self, name):
        self.s = trial.Trial(name)
        self.data = os.path.join(self.s.home, "libs", "data")
        self.s.write("guests.json", {"listen": self.s.port, "guests": [
            {"name": "joshua", "credential": "secret-of-joshua", "person": True}, {"name": "ada", "credential": "secret-of-ada"}, {"name": "grace", "credential": "secret-of-grace"}]})
        self.start()

    def start(self):
        if not self.s.start(asking=True):
            raise RuntimeError(self.s.read("said.txt")[-800:])

    def root(self):
        return self

    def do(self, line, _done=""):
        said, name = line.split()
        self.s.answer(name, said)
        return self.s.guest("approvals", "wait", name)

    def words(self):
        return self.s.guest("approvals", "list")

    def close(self):
        pass

    def end(self):
        self.s.stop()


def part(name):
    return root.Part(name, asking=True) if ROOT else Answered(name)


def kinds(c, boxed_from):
    """The person reads whether it is boxed or native, and their answer is about that and nothing else, whatever lies in the file by then."""
    s = trial.Trial("kinds")
    ANY = "any shape"
    says = lambda n: s.guest("who", n)  # noqa: E731
    asked = lambda n, times: until(lambda: s.asked().count(n) == times, 8)  # noqa: E731

    def put_off(n):
        return until(lambda: any("'%s'" % n in l and "put off" in l for l in s.guest("approvals", "list").splitlines()), 3)

    def waits_native(n):
        """It does not run, and a second question is up, which says what it is."""
        return asked(n, 2) and not s.runs(n) and any("'%s'" % n in l and "; native" in l or "'%s'" % n in l and "a rebuild" in l for l in s.guest("approvals", "list").splitlines())

    try:
        s.start(asking=True)
        for how, change in (("asked for again as a native one", lambda n, f: s.guest("load", n, s.lib(PIECE, n + "-native.dll"))), ("made native on the disk", lambda n, f: put(PIECE, f))):
            for answer in ("rebuilds", "allow"):
                n = "%s-%s" % (answer, "again" if "again" in how else "disk")
                file = s.lib(boxed_from, n + ".wasm")
                s.guest("load", n, file)
                asked(n, 1)
                change(n, file)
                s.answer(n, answer)
                c.that("%s while the person reads that it is boxed: \"%s\" lets no native one in" % (how, answer), waits_native(n), (s.asked(), s.guest("approvals", "list")))
                c.that("and what is written down is what a window needs", s.rules()[n]["send"] and not any(ANY in r for r in s.rules()[n]["send"]) and s.rules()[n]["content_id"] == trial.build_of(boxed_from), s.rules()[n])
                s.answer(n, "notnow")
                put_off(n)
                put(boxed_from, file)
                s.guest("load", n, file)
                c.that("the boxed one that was allowed runs, and says no more than that", until(lambda: s.runs(n), 6) and "piece, boxed" in says(n) and "zengine.Picture" in says(n) and ANY not in says(n), says(n))
        s.stop()
        s.write("answers.txt", "")  # it is read from its beginning again
        s.start(asking=True)
        n = "rebuilds-disk"
        until(lambda: s.runs(n), 8)
        times = s.asked().count(n)
        said = s.guest("reload", n, s.lib(PIECE, n + "-late.dll"))
        c.that("after a restart those rebuilds are of a boxed one still", "waits for the person" in said and "piece, boxed" in says(n), said)
        s.answer(n, "notnow"), asked(n, times + 1)
        another(os.path.join(s.home, "libs", n + ".wasm"))
        said = s.guest("reload", n)
        c.that("and a boxed rebuild is let in by them, unasked", "new code is running" in said and s.asked().count(n) == times + 1 and ANY not in says(n), said)

        # ---- new code for what runs, and what it was on the disk ----
        file = s.lib(boxed_from, "runs.wasm")
        s.guest("load", "runs", file, "--watch")
        s.answer("runs", "allow")
        until(lambda: s.runs("runs"), 6)
        another(file)
        asked("runs", 2)
        put(PIECE, file)
        until(lambda: any("'runs'" in l and trial.build_of(PIECE)[:8] in l for l in s.guest("approvals", "list").splitlines()), 5)
        s.answer("runs", "rebuilds")
        c.that("new code for a boxed one that runs, made native while the person reads: it goes on boxed", asked("runs", 3) and until(lambda: "piece, boxed" in says("runs"), 3) and ANY not in says("runs"), (s.asked(), says("runs")))
        s.answer("runs", "notnow")

        # ---- the other way ----
        for answer in ("allow", "rebuilds"):
            n = "native-" + answer
            file = s.lib(PIECE, n + ".dll")
            s.guest("load", n, file)
            asked(n, 1)
            put(boxed_from, file)
            s.answer(n, answer)
            until(lambda: s.rules().get(n), 5)
            if answer == "allow":
                asked(n, 2), s.answer(n, "notnow")
                put(PIECE, file)
                put_off(n)
                s.guest("load", n, file)
                c.that("a native one that was read about says what was read, whatever the file was as the person answered", until(lambda: s.runs(n), 5) and ANY in says(n), says(n))
            else:
                c.that("\"rebuilds\" of a native one lets a boxed one in, which says what a window needs", until(lambda: s.runs(n), 5) and "piece, boxed" in says(n) and ANY not in says(n), says(n))

        # ---- weaves ----
        for answer in ("rebuilds", "allow"):
            n = "weave-" + answer
            file = s.lib(boxed_from, n + ".wasm")
            s.guest("load-weave", n, file, "check." + n)
            asked(n, 1)
            put(WEAVE, file)
            s.answer(n, answer)
            c.that("a weave made native while the person reads that it is boxed: \"%s\" lets no native one in" % answer, waits_native(n), (s.asked(), s.guest("approvals", "list")))
            c.that("and the boxed one may say nothing", s.rules().get("weave." + n, {}).get("send") == [], s.rules().get("weave." + n))
            s.answer(n, "notnow")

        # ---- the dialog says what was read into the session, and not what is in the file a moment later ----
        n = "quick"
        file, running = os.path.join(s.home, "libs", n + ".dll"), os.path.join(s.home, "running")
        shutil.copyfile(PIECE, file)
        with open(file, "ab") as f:
            f.write(bytes(200 << 20))
        whole, build = os.path.getsize(file), trial.build_of(file)
        os.replace(file, file + ".native")
        s.guest("status")
        copied = lambda: [f for f in os.listdir(running) if f.startswith("piece-" + n) and os.path.getsize(os.path.join(running, f)) == whole]  # noqa: E731
        for sooner in range(10):
            os.path.exists(file) and os.remove(file)
            os.link(file + ".native", file)
            shutil.copyfile(boxed_from, file + ".boxed")
            asks = subprocess.Popen([sys.executable, "-B", trial.GUEST, "--home", s.home, "--as", "ada", "load", n, file], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            end = time.monotonic() + 60
            while not copied() and time.monotonic() < end:
                pass
            time.sleep(0.02 * sooner)
            while time.monotonic() < end:  # once the session is through with the file, and reads its copy
                try:
                    os.replace(file + ".boxed", file)
                    break
                except OSError:
                    pass
            said = asks.communicate(timeout=120)[0]
            if "still being written" not in said:
                break  # else it was too soon, on Linux, where nobody keeps a file from being replaced: seen, and refused. So a little later
        until(lambda: "'%s'" % n in s.guest("approvals", "list"), 30)
        listed = [l for l in s.guest("approvals", "list").splitlines() if "'%s'" % n in l]
        c.that("a native one whose file is a boxed one a moment later is asked about as native", listed and build[:8] in listed[0] and "; native" in listed[0], (listed, said))
        s.answer(n, "allow")
        asked(n, 2)
    finally:
        s.stop()


def seed(c, boxed_from):
    """"Allow everything running", when a boxed one was given new code while that was read."""
    ANY = "any shape"
    s = trial.Trial("seed")
    try:
        s.start("--approvals-answer-file", s.answers)
        file = s.lib(boxed_from, "seeded.wasm")
        s.guest("load", "seeded", file)
        wait = trial.client.Connection(json.loads(s.read("door.json"))["listen"], "secret-of-ada", claimed="ada+compat")
        wait.ask("living.AskSeed", {"why": "the check"}, role="living.desk", fire=True)
        until(lambda: "seed" in s.asked())
        another(file)
        s.guest("reload", "seeded")
        s.answer("seed", "allow")
        until(lambda: "seeded" in s.rules(), 5)
        may = s.rules().get("seeded", {}).get("send", [ANY])
        c.that("everything running is allowed: a boxed one says what a window needs", any("zengine.Picture" in r for r in may) and not any(ANY in r for r in may), may)
        wait.close()
    finally:
        s.stop()


def words_of_a_kind(c, boxed_from):
    """What one may say goes by whether it is boxed or native as it runs, whatever was written down for another build under its name."""
    ANY = "any shape"
    p = root.Part("words", asking=True)
    s = p.s
    says = lambda n: s.guest("who", n)  # noqa: E731
    wants = os.path.join(s.home, "libs", "wants.wasm")
    try:
        w = p.root()
        for n, source in (("old", boxed_from), ("mine", PIECE), ("turned", boxed_from)):
            s.guest("load", n, s.lib(source, n + ".lib"))
            w.do("allow " + n, "is loaded")
        s.guest("load-weave", "helper", s.lib(WEAVE, "helper.lib"), "check.helper")
        w.do("allow helper", "is loaded")
        with open(wants, "wb") as f:
            f.write(module_that_wants("path_open"))

        # ---- new code of the other kind, allowed, that cannot be loaded ----
        for n in ("mine", "helper"):
            s.guest("reload", n, wants)
            said = w.do("allow " + n, "could not be loaded")
            c.that("%s, native, goes on when a boxed build in its place cannot be loaded, and may say what it could" % n, "the old code goes on" in said and "boxed" not in says(n).splitlines()[0] and ANY in says(n), (said, says(n)))
        bad = os.path.join(s.home, "libs", "bad.dll")
        trial.no_library(bad)
        s.guest("reload", "turned", bad)
        s.answer("turned", "deny")
        until(lambda: not s.rules()["turned"]["may_run"])
        w.do("lift turned", "taken back")
        s.guest("reload", "turned", bad)
        said = w.do("allow turned", "could not be loaded")
        c.that("a boxed one goes on when a native build in its place cannot be loaded, and may say no more than it could", "the old code goes on" in said and "piece, boxed" in says("turned") and ANY not in says("turned") and "zengine.Picture" in says("turned"), (said, says("turned")))

        # ---- a home from before a boxed one's words were its own ----
        w.close()
        s.guest("shutdown", "to put an older file back", who="joshua")
        s.proc.wait(60)
        file = json.loads(s.read("loom-authority.json"))
        for r in file["fields"]["rules"]:
            if r["artifact"] == "old":
                r["send"] = [ANY + " -> any target"]
        s.write("loom-authority.json", file), s.write("answers.txt", "")
        p.start()
        until(lambda: s.runs("old"), 8)
        c.that("a boxed one whose decision lets it say anything, which root never said, says what a window needs", "piece, boxed" in says("old") and ANY not in says("old") and "zengine.Picture" in says("old"), says("old"))
        w = p.root()
        row = w.line("revoke old zengine.Copy v1 -> role zengine.screen")
        c.that("and root is shown that", row[1] and "may not say `zengine.Copy" in row[2] and ANY not in row[2], row)
        w.enter(row)
        until(lambda: "zengine.Copy" not in says("old"), 4)
        c.that("and takes one word of it back, and gives none", "zengine.Copy" not in says("old") and "zengine.Picture" in says("old") and ANY not in says("old"), says("old"))
        w.do("allow old any shape -> any target", "from now on")
        c.that("what root itself lets a boxed one say, it may say", until(lambda: ANY in says("old"), 4), says("old"))
    finally:
        p.end()


def files_of_a_kind(c, boxed_from):
    """A boxed piece can read no file, and is handed those of one folder. Which, the person is told and says yes to, as whoever loads it names it."""
    p = part("files")
    s = p.s

    def folder(*at):
        f = os.path.join(p.data, *at)
        os.makedirs(f)
        with open(os.path.join(f, "secret.txt"), "w") as to:
            to.write("what is in " + at[-1])
        return f

    def reads(n, who=""):
        s.guest("do", n, "press:R", who=who)
        time.sleep(0.4)
        return (s.guest("read", n, who=who or "ada").splitlines() + ["", ""])[1]

    def has(n, words):
        """Whether that is what it reads, once it has read."""
        s.guest("do", n, "press:R")
        return until(lambda: (s.guest("read", n).splitlines() + ["", ""])[1] == words, 3)
    real = lambda f: os.path.realpath(f)  # noqa: E731
    try:
        theirs, more = folder("theirs"), folder("more")
        w = p.root()

        # ---- what is beside it is its own ----
        own = folder("made", "nice", "assets")
        nice = os.path.join(os.path.dirname(own), "nice.wasm")
        shutil.copyfile(boxed_from, nice)
        s.guest("load", "nice", nice, who="grace")
        if ROOT:
            row = w.line("allow nice")
            c.that("root is shown which files it is handed", real(own) in row[2], row)
        s.answer("nice", "allow")
        until(lambda: s.runs("nice"), 6)
        c.that("it is handed what is in `assets` beside it", has("nice", "what is in assets"), s.guest("read", "nice"))

        # ---- another folder is another question ----
        s.guest("unload", "nice", who="grace")
        said = s.guest("load", "nice", nice, "--assets", theirs, who="grace")
        c.that("the same build with another folder is asked about", "waits for the person" in said and until(lambda: s.asked().count("nice") == 2, 4) and not s.runs("nice"), (said, s.asked()))
        c.that("and it is said which", real(theirs) in said and (not ROOT or real(theirs) in w.line("allow nice")[2]), said)
        s.answer("nice", "allow")
        until(lambda: s.runs("nice"), 6)
        c.that("allowed, it has that one", has("nice", "what is in theirs"), s.guest("read", "nice"))
        s.guest("unload", "nice", who="grace")
        said = s.guest("load", "nice", nice, "--assets", theirs, who="grace")
        c.that("and is asked about no more", "is loaded" in said and s.asked().count("nice") == 2, said)
        s.guest("unload", "nice", who="grace")
        said = s.guest("load", "nice", nice, "--assets", more, who="grace")
        c.that("a third is", "waits for the person" in said, said)
        s.answer("nice", "notnow")
        s.guest("unload", "nice", who="grace")

        # ---- a folder that leads elsewhere is that other one ----
        os.rename(own, own + ".was")
        leads(own, more)
        said = s.guest("load", "nice", nice, who="grace")
        c.that("`assets` that leads elsewhere is what it leads to", "waits for the person" in said and real(more) in said, said)
        unlink(own)
        leads(own, folder("fourth"))
        n = s.asked().count("nice")
        s.answer("nice", "allow")
        c.that("and the yes is to that, and not to where it leads by then", until(lambda: s.asked().count("nice") == n + 1, 6) and not s.runs("nice"), s.guest("approvals", "list"))
        s.answer("nice", "notnow")
        s.guest("unload", "nice", who="grace")
        unlink(own)
        os.rename(own + ".was", own)
        s.guest("load", "nice", nice, who="grace")
        until(lambda: s.runs("nice"), 6)
        os.rename(own, own + ".was")
        leads(own, folder("late"))
        s.guest("do", "nice", "press:T")  # it is made anew, and handed its files again
        until(lambda: "goes on from what it last kept" in s.guest("notes", "nice"), 5)
        c.that("nor is it handed what is there once it runs", "late" not in reads("nice") and "its files" in s.guest("notes", "nice"), (s.guest("read", "nice"), s.guest("notes", "nice")))
        unlink(own)
        os.rename(own + ".was", own)
        inside = os.path.join(own, "deeper")
        leads(inside, theirs)
        with open(os.path.join(own, "secret.txt"), "w") as f:
            f.write("own again")
        s.guest("reload", "nice")
        until(lambda: reads("nice") == "own again", 6)
        s.guest("do", "nice", "press:B")
        c.that("nor what a link in it leads to", until(lambda: "there is no deeper/secret.txt" in s.guest("read", "nice"), 3), s.guest("read", "nice"))
        unlink(inside)

        # ---- a native one's folder is no boxed one's ----
        turn = s.lib(PIECE, "turn.dll")
        s.guest("load", "turn", turn, "--assets", theirs)
        s.answer("turn", "rebuilds")
        until(lambda: s.runs("turn"), 6)
        said = s.guest("reload", "turn", nice)
        c.that("a boxed build in a native one's place is handed that folder once it is asked about", "waits for the person" in said and real(theirs) in said, said)
        s.answer("turn", "rebuilds")
        until(lambda: "piece, boxed" in s.guest("who", "turn"), 6)
        trial.rebuild(turn)
        said = s.guest("reload", "turn", turn)
        c.that("\"rebuilds\" of the boxed one ends those of the native one that were allowed before", "waits for the person" in said and "piece, boxed" in s.guest("who", "turn"), said)
        s.answer("turn", "notnow")

        # ---- "rebuilds", and a restart ----
        s.guest("load", "days", s.lib(boxed_from, "days.wasm"), "--assets", theirs)
        s.answer("days", "rebuilds")
        until(lambda: s.runs("days"), 6)
        another(os.path.join(s.home, "libs", "days.wasm"))
        said = s.guest("reload", "days")
        c.that("\"rebuilds\" are with the folder that was read about", "new code is running" in said and has("days", "what is in theirs"), said)
        s.guest("unload", "days")
        said = s.guest("load", "days", os.path.join(s.home, "libs", "days.wasm"), "--assets", more)
        c.that("and with no other", "waits for the person" in said, said)
        s.answer("days", "notnow")
        s.guest("load", "days", os.path.join(s.home, "libs", "days.wasm"), "--assets", theirs)
        w.close()
        s.guest("shutdown", "to see it come back", who="joshua")
        s.proc.wait(60)
        s.write("answers.txt", "")
        n = len(s.asked())
        p.start()
        c.that("after a restart it is handed them still, and nobody is asked", until(lambda: s.runs("days"), 8) and has("days", "what is in theirs") and len(s.asked()) == n, (s.guest("status"), s.asked()[n:]))
    finally:
        p.end()


def watched_files(c, boxed_from):
    """What it is handed is read again when it changes, and its pictures are read by the session, which could read any: both from the folder
    that the person allowed and from no other, whatever stands in its place by then."""
    s = trial.Trial("watched")
    orange, blue, green = (255, 128, 32), (32, 64, 255), (32, 200, 64)

    def folder(*at, colour=None):
        f = os.path.join(s.home, *at)
        os.makedirs(f)
        with open(os.path.join(f, "secret.txt"), "w") as to:
            to.write("what is in " + at[-1])
        if colour:
            put(f, colour)
        return f

    def put(f, colour):
        with open(os.path.join(f, "ship.png"), "wb") as to:
            to.write(png(48, 24, colour))

    def turned(at, to):
        """`at` is a link by now, and leads there; what was there is beside it."""
        os.rename(at, at + ".was")
        leads(at, to)

    def back(at):
        unlink(at)
        os.rename(at + ".was", at)

    def shown(n, x=10, y=10):
        said = s.guest("picture", n)
        return pixel(said.split("  ")[0], x, y) if ".png  " in said else said

    def reads(n):
        """What it reads, after a moment in which it may."""
        s.guest("do", n, "press:R")
        time.sleep(1)
        return s.guest("read", n)
    try:
        s.start(asking=True)
        theirs = folder("theirs", colour=blue)
        own = folder("made", "assets", colour=orange)
        nice = os.path.join(os.path.dirname(own), "nice.wasm")
        shutil.copyfile(boxed_from, nice)
        s.guest("load", "nice", nice, "--watch")
        s.answer("nice", "allow")
        c.that("one that is watched shows its picture", until(lambda: shown("nice") == orange, 8), shown("nice"))
        put(own, green)
        c.that("and the picture that is saved over it", until(lambda: shown("nice") == green, 5), shown("nice"))
        with open(os.path.join(own, "secret.txt"), "w") as f:
            f.write("what is in it by now")
        c.that("and is handed the words that are", until(lambda: "it by now" in reads("nice"), 5), s.guest("read", "nice"))
        turned(own, theirs)
        time.sleep(2)
        c.that("a folder that leads elsewhere by then shows it no picture", shown("nice") != blue, shown("nice"))
        c.that("and hands it nothing", "theirs" not in reads("nice"), s.guest("read", "nice"))
        c.that("which `status` says", "TROUBLE" in s.guest("status") and "which nobody allowed" in s.guest("notes", "nice"), (s.guest("status"), s.guest("notes", "nice")))
        s.guest("drive", "nice", "again")
        s.guest("reload", "nice")
        time.sleep(1)
        c.that("nor does `again`, or a `reload`", shown("nice") != blue and "theirs" not in reads("nice"), (shown("nice"), s.guest("read", "nice")))
        for n in s.asked()[1:]:
            s.answer(n, "notnow")
        back(own)
        c.that("its own again, it has it again, and is in no trouble", until(lambda: shown("nice") == green and "TROUBLE" not in s.guest("status"), 6), (shown("nice"), s.guest("status")))

        # ---- one that is not watched, and asks for a picture only later ----
        bare = folder("bare", "assets")
        shutil.copyfile(boxed_from, os.path.join(os.path.dirname(bare), "bare.wasm"))
        s.guest("load", "bare", os.path.join(os.path.dirname(bare), "bare.wasm"))
        s.answer("bare", "allow")
        until(lambda: s.runs("bare"), 6)
        turned(bare, theirs)
        s.guest("do", "bare", "press:G")
        time.sleep(0.5)
        c.that("nor is a picture shown that it first asks for once its folder leads elsewhere", shown("bare", 30, 130) != blue, shown("bare", 30, 130))
        back(bare)

        # ---- a folder that was named, through a link that is turned round later ----
        third, way = folder("third", colour=orange), os.path.join(s.home, "way")
        leads(way, third)
        s.guest("load", "named", s.lib(boxed_from, "named.wasm"), "--watch", "--assets", way)
        s.answer("named", "allow")
        c.that("a folder that a link leads to is asked about as what it is, and read", until(lambda: shown("named") == orange, 8), s.guest("status"))
        unlink(way)
        leads(way, theirs)
        put(theirs, blue)
        time.sleep(2)
        c.that("and once the link leads to another, that one is not", shown("named") != blue and "theirs" not in reads("named"), (shown("named"), s.guest("read", "named")))
    finally:
        s.stop()


def life(c, boxed_from):
    """One from its first load on, with all that it does and should not do."""
    p = part("life")
    s = p.s
    words = lambda n: s.guest("read", n).strip().splitlines()  # noqa: E731
    count = lambda n: int((words(n) or ["Count: -1"])[0].split(": ")[-1])  # noqa: E731
    try:
        folder = os.path.join(s.home, "libs")
        os.makedirs(os.path.join(folder, "assets"))
        for each in (os.path.join("assets", "ship.png"), "outside.png"):
            with open(os.path.join(folder, each), "wb") as f:
                f.write(png(48, 24))
        boxed, other = os.path.join(folder, "box.wasm"), os.path.join(folder, "other.wasm")
        shutil.copyfile(boxed_from, boxed)
        shutil.copyfile(os.path.join(BUILT, "check-piece.wasm"), other)
        w = p.root()

        # ---- what the person is told, and what it may say ----
        said = s.guest("load", "box", boxed)
        c.that("it waits for the person, as anything new does", "waits for the person" in said and "; boxed" in said, said)
        if ROOT:
            row = w.line("allow box")
            c.that("who is asked is told that it is boxed", row[1] and row[2].startswith("BOXED: ") and "any shape" not in row[2] and "zengine.Picture" in row[2], row)
            w.enter(row)
        else:
            w.do("allow box")
        c.that("it is loaded", until(lambda: s.runs("box"), 8), w.words())
        who = s.guest("who", "box")
        c.that("`who` says so", "piece, boxed" in who and "zengine.WindowWays" not in who and "any shape" not in who, who)
        s.guest("load", "other", other)
        w.do("allow other", "is loaded")

        # ---- it is a piece like another ----
        c.that("it draws, and is given its picture's size", until(lambda: words("box")[:2] == ["Count: 0", "well"], 4) and not s.guest("notes", "box").count("ship.png"), (words("box"), s.guest("notes", "box")))
        s.guest("do", "box", "click:Count one more")
        s.guest("do", "box", "click:Count one more")
        c.that("its button is pressed", until(lambda: count("box") == 2, 3), words("box"))

        # ---- what it should not do ----
        for key, what in (("T", "a fault"), ("L", "a loop with no end"), ("D", "a call with no end")):
            began = time.monotonic()
            s.guest("do", "box", "press:" + key)
            quick = words("other")
            c.that("%s ends nothing but itself: the other piece answers" % what, quick[:1] == ["Count: 0"] and own.soon(began, 6) and s.proc.poll() is None, (quick, time.monotonic() - began))
            c.that("and it goes on with what it kept", until(lambda: words("box")[:2] == ["Count: 2", "well"], 5), words("box"))
        notes = s.guest("notes", "box")
        c.that("and each time that is said", notes.count("it stopped on a fault, and goes on from what it last kept") == 3 and "3 of 4 times" in notes, notes)
        s.guest("do", "box", "press:M")
        c.that("it gets no more memory than its own", until(lambda: "no more room" in words("box"), 5), words("box"))
        s.guest("do", "box", "press:O")
        c.that("it gets no window that could pass for another", until(lambda: "refused the piece box's zengine.WindowWays" in s.guest("log", "60"), 5), s.guest("log", "10"))
        s.guest("do", "box", "press:T")
        time.sleep(0.6)
        said = s.guest("do", "box", "press:T")
        c.that("one that faults again and again is stopped, and the session is not", "too often" in s.guest("notes", "box") and words("other")[:1] == ["Count: 0"], s.guest("notes", "box"))
        c.that("whoever waits for it is told", "is stopped" in said or "is stopped" in s.guest("do", "box", "press:A"), said)
        c.that("and its pictures were never missed, however often it was made anew", "no picture" not in s.guest("notes", "box"), s.guest("notes", "box"))
        s.guest("reload", "box")
        c.that("`reload` begins it anew, with what it kept", until(lambda: "Count: 2" in words("box"), 6), (words("box"), s.guest("status")))

        # ---- what it asks of the session, which is in no box ----
        def shown():
            said = s.guest("picture", "box").split()
            file = next((w.strip("',()") for w in said if w.strip("',()").endswith(".png")), "")
            return pixel(file, 30, 130) if file else said
        s.guest("do", "box", "press:G")
        c.that("it shows a picture of its own", until(lambda: shown() == (255, 128, 32), 4), shown())
        s.guest("do", "box", "press:W")
        c.that("and none from outside of its folder", until(lambda: shown() != (255, 128, 32), 4), shown())
        s.guest("do", "box", "press:C")
        c.that("it puts nothing on the clipboard by itself", until(lambda: "nobody had pressed anything" in s.guest("notes", "box"), 4), s.guest("notes", "box"))
        s.guest("do", "box", "press:S")
        c.that("it does not fill the disk", until(lambda: "it may keep 4 MB in all" in s.guest("notes", "box"), 8), s.guest("notes", "box"))
        saves = os.path.join(s.home, "saves", "box")
        c.that("what it saved until then is there", 0 < sum(os.path.getsize(os.path.join(saves, n)) for n in os.listdir(saves)) <= 4 << 20, os.listdir(saves))
        time.sleep(10)  # of notes, so many in ten seconds
        s.guest("do", "box", "press:N")
        c.that("nor the log", until(lambda: "it writes more than 20 notes in 10 seconds" in s.guest("notes", "box"), 4) and "another: 19" in s.guest("notes", "box") and "another: 25" not in s.guest("notes", "box"), s.guest("notes", "box"))
        time.sleep(10)
        s.guest("do", "box", "press:F")
        c.that("a thousand sounds in one step are not a thousand", until(lambda: "more than 300 things in one step" in s.guest("notes", "box"), 4), s.guest("notes", "box"))
        s.guest("do", "box", "press:P")
        time.sleep(1)
        began = time.monotonic()
        c.that("what cannot be drawn takes nobody with it", words("other")[:1] == ["Count: 0"] and own.soon(began, 6) and s.proc.poll() is None, time.monotonic() - began)
        s.guest("do", "box", "press:P")
        s.guest("reload", "box")
        faults = s.guest("notes", "box").count("stopped")
        s.guest("do", "box", "press:Q")
        time.sleep(4)
        c.that("one that has much to do, and is always behind, goes on", s.guest("notes", "box").count("stopped") == faults and "stopped" not in s.guest("status"), s.guest("notes", "box"))
        s.guest("do", "box", "press:Q")
        s.guest("do", "box", "press:H")
        again, lost = "it goes on from before that step", s.guest("notes", "box").count("it goes on from before that step")

        def held_up():
            """On a busy PC its step may count as one that the clock is to blame for: then the press is gone with it, and it is pressed again."""
            nonlocal lost
            now = s.guest("notes", "box")
            if now.count(again) > lost:
                lost = now.count(again)
                s.guest("do", "box", "press:H")
            return "it held up all the others" in now
        c.that("one that leaves nobody any time is stopped", until(held_up, 45), s.guest("notes", "box"))
        c.that("and all is quick again", (lambda t: words("other")[:1] == ["Count: 0"] and own.soon(t, 2))(time.monotonic()), s.guest("status"))
        said = [s.guest("drive", "box", what) for what in ("play", "step", "again")]
        c.that("nobody sets it going again but by `reload`, and that is said", all("`reload box` begins it anew" in x for x in said), said)
        s.guest("reload", "box")
        until(lambda: "Count: 2" in words("box"), 6)

        # ---- boxed is what was allowed, and no native build gets in under that ----
        shutil.copyfile(PIECE, os.path.join(folder, "box.dll"))
        said = s.guest("reload", "box", os.path.join(folder, "box.dll"))
        c.that("a native build in its place is asked about", "waits for the person" in said, said)
        if ROOT:
            row = w.line("allow box")
            c.that("and it is said what that means", row[2].startswith("NATIVE, and it was boxed until now: "), row)
        c.that("and the boxed one goes on meanwhile", "piece, boxed" in s.guest("who", "box"), s.guest("who", "box"))
        s.answer("box", "notnow")  # one question at a time
        s.guest("load", "third", os.path.join(folder, "other.wasm"))
        s.answer("third", "rebuilds")
        until(lambda: s.runs("third"), 6)
        shutil.copyfile(PIECE, os.path.join(folder, "third.dll"))
        said = s.guest("reload", "third", os.path.join(folder, "third.dll"))
        c.that("\"allow its rebuilds\", given to a boxed piece, lets no native one in", "waits for the person" in said and "piece, boxed" in s.guest("who", "third"), said)
        if not ROOT:
            s.answer("third", "notnow")  # one question at a time, and no root to go past it

        s.guest("load", "fourth", s.lib(PIECE, "fourth.dll"))
        w.do("allow fourth", "is loaded")
        native = s.guest("who", "fourth")
        s.guest("reload", "fourth", os.path.join(folder, "other.wasm"))
        w.do("allow fourth", "new code is running")
        now = s.guest("who", "fourth")
        c.that("a boxed build in a native one's place may say what a window needs, and not anything", "any shape" in native and "piece, boxed" in now and "any shape" not in now and "zengine.Picture" in now, (native, now))

        # ---- what is no piece of ours ----
        for call in ("path_open", "sock_accept"):
            wants = os.path.join(folder, call + ".wasm")
            with open(wants, "wb") as f:
                f.write(module_that_wants(call))
            s.guest("load", call, wants)
            w.do("allow " + call, "")
            c.that("a module that asks for %s is not opened, though it was allowed" % call, until(lambda: call in s.guest("notes", call) and "wasi_snapshot_preview1" in s.guest("notes", call), 5) and not s.runs(call), (s.guest("notes", call), s.guest("log", "5")))
        large = os.path.join(folder, "large.wasm")
        with open(large, "wb") as f:
            f.write(b"\0asm\x01\0\0\0" + bytes(17 << 20))
        said = s.guest("load", "large", large)
        c.that("one that is far too large is not looked at", "at most 16 MB" in said and "at most 16 MB" in s.guest("load-weave", "large", large, "check.large"), said)
        s.guest("load-weave", "quiet", os.path.join(folder, "other.wasm"), "check.quiet")
        if ROOT:
            row = w.line("allow quiet")
            c.that("a boxed weave may say nothing, until root gives it a word", row[1] and row[2].startswith("BOXED: ") and "may say nothing" in row[2], row)

        # ---- a restart ----
        s.guest("shutdown", "to see it come back", who="joshua")
        s.proc.wait(60)
        with open(os.path.join(s.home, "held", "box.held"), "rb") as f:
            c.that("it was not told where on this PC it is", b"libs" not in f.read())
        p.start()
        c.that("it comes back after a restart, with its count", until(lambda: "Count: 2" in words("box"), 8), words("box"))
    finally:
        p.end()


def of_an_agent(c, boxed_from):
    """A session of an agent's own asks nobody, and boxed is boxed there too."""
    s = trial.Trial("own")
    try:
        s.start()
        os.makedirs(os.path.join(s.home, "libs", "assets"))
        with open(os.path.join(s.home, "libs", "assets", "world.bin"), "wb") as f:
            f.write(bytes(9 * 1024 * 1024))
        with open(os.path.join(s.home, "libs", "assets", "as much as it is given.bin"), "wb") as f:
            f.write(bytes(8 * 1024 * 1024 - 100))
        s.guest("load", "box", s.lib(boxed_from, "box.wasm"))
        who = s.guest("who", "box")
        c.that("in developer mode a boxed piece may say no more than in another", "piece, boxed" in who and "zengine.Picture" in who and "any shape" not in who and "zengine.WindowWays" not in who, who)
        c.that("a file that is too much to hand over is named", "world.bin" in s.guest("notes", "box") and "8 MB" in s.guest("notes", "box") and "as much" not in s.guest("notes", "box"), s.guest("notes", "box"))
        s.guest("do", "box", "press:S")
        until(lambda: "it may keep 4 MB in all" in s.guest("notes", "box"), 8)
        s.stop()
        s.start()
        c.that("one with all the files and all the saves it may have begins again", until(lambda: s.guest("read", "box").splitlines()[:2] == ["Count: 0", "well"], 6), s.guest("notes", "box"))
        s.stop()
        for i in range(16):  # as another WeaverOS might have let it
            with open(os.path.join(s.home, "saves", "box", "%d.save.json" % i), "w") as f:
                f.write('{"much": "%s"}' % ("x" * (1 << 20)))
        s.start()
        c.that("one that cannot hold what it is given says so, and that is called no fault", until(lambda: "something it did failed" in s.guest("notes", "box"), 6) and "stopped on a fault" not in s.guest("notes", "box") and s.proc.poll() is None, s.guest("notes", "box"))
    finally:
        s.stop()


def what_day(c, boxed_from):
    """What day it is, in a box that has no clock."""
    s = trial.Trial("clock")
    words = lambda n: s.guest("read", n).strip().splitlines()  # noqa: E731
    try:
        s.start()
        box = s.lib(boxed_from, "box.wasm")
        s.guest("load", "now", box)
        c.that("a boxed piece is told the day and the time here", until(lambda: time.strftime("%Y-%m-%d %H:%M") in words("now"), 10), words("now"))
        s.stop()
        s.start("--clock", "2026-12-31 23:59:20+01:00")  # what comes before midnight takes a while on a busy machine
        s.guest("load", "box", box)  # and not copied anew: the session reads it now, as it brings `now` back
        c.that("and knows it as it starts", until(lambda: {"since 23:59", "2026-12-31 23:59"} <= set(words("box")), 4), words("box"))
        s.guest("load", "falls", s.lib(boxed_from, "falls.wasm"))
        s.guest("do", "falls", "press:Z")
        s.guest("do", "box", "press:I")
        c.that("one that rests is told as the next day begins", until(lambda: "2027-01-01 00:00" in words("box"), 50), words("box"))
        at = next(w for w in words("box") if w.startswith("rested"))
        time.sleep(2)
        c.that("and rests on", at in words("box") and int(at.split()[1]) < 60, (at, words("box")))
        c.that("one that fell in the very step that told it, and was made anew, is told again", until(lambda: "2027-01-01 00:00" in words("falls") and "stopped on a fault" in s.guest("notes", "falls"), 8) and "stopped on a fault" in s.guest("notes", "falls"), (words("falls"), s.guest("notes", "falls")))
        s.stop()
        s.start("--clock", "2027-03-28 03:00+02:00")
        c.that("and one that comes back on another day is told that one", until(lambda: {"since 23:59", "2027-03-28 03:00"} <= set(words("box")), 20), words("box"))
    finally:
        s.stop()


class Crowd:
    """Programs that want the processor all the time, on one core, and the session on that core alone: it has a quarter of what
    a PC with nothing else to do would give it, and nobody else on this one is kept from anything."""

    def __init__(self, pid, others=3):
        self.pid, core = pid, [os.cpu_count() - 1]
        self.all = [subprocess.Popen([sys.executable, "-c", "while True: pass"]) for _ in range(others)]
        for each in [pid] + [p.pid for p in self.all]:
            trial.on_cores(each, core)

    def __enter__(self):
        return self

    def thin(self, to):
        while len(self.all) > to:
            p = self.all.pop()
            p.kill(), p.wait()

    def __exit__(self, *_):
        self.thin(0)
        trial.on_cores(self.pid, range(os.cpu_count()))


def beside_others(c, boxed_from):
    """On a PC that is busy with other programs: a game is not blamed for them, and one that never ends is stopped all the same."""
    p = part("crowded")
    s = p.s
    held, overtaken = "it held up all the others", "took more than two seconds by the clock"
    step = lambda: int(next((line.split()[2] for line in s.guest("status").splitlines() if line.split()[:2] == ["box", "step"]), -1))  # noqa: E731
    try:
        w = p.root()
        for name, file in (("box", boxed_from), ("other", os.path.join(BUILT, "check-piece.wasm"))):
            s.guest("load", name, s.lib(file, name + ".wasm"))
            w.do("allow " + name, "is loaded")
        c.that("two run", until(lambda: s.runs("box") and s.runs("other"), 8), s.guest("status"))
        s.guest("do", "box", "press:Y")
        with Crowd(s.proc.pid) as crowd:
            c.that("a game that has some to do goes on, however little of the processor it gets", own.stays(lambda: held not in s.guest("notes", "box"), 40, 2), s.guest("notes", "box"))
            before = step()
            c.that("and it moves", until(lambda: step() > before + 5 > 5, 5), (before, step(), s.guest("status")))
            c.that("and the others have their turn", s.guest("read", "other").startswith("Count: 0"), s.guest("read", "other"))
            s.guest("do", "box", "press:Y")
            crowd.thin(1)  # the less it has of the processor the longer it takes, and that is no part of this
            ends = lambda: [w for w in (held, overtaken) for _ in range(s.guest("notes", "box").count(w))]  # noqa: E731
            so_far, began = len(ends()), time.monotonic()
            s.guest("do", "box", "press:H")
            # Where others are at it as well, a step may take so long that the box ends it: then it is free of what it did.
            c.that("one that leaves nobody any time is stopped there too", until(lambda: len(ends()) > so_far, 20), "after %.0f s, %d steps on:\n%s" % (time.monotonic() - began, step() - before, s.guest("notes", "box")))
            print("(it was stopped after %.0f s, as %s)" % (time.monotonic() - began, ends()[so_far:]))
        s.guest("reload", "box")
        s.guest("do", "box", "press:L")
        c.that("one that never ends stops on a fault, and goes on from what it kept", until(lambda: "it stopped on a fault" in s.guest("notes", "box"), 5) and until(lambda: s.runs("box"), 5), s.guest("notes", "box"))
    finally:
        p.end()


def while_the_pc_sleeps(c, boxed_from):
    """The clock goes on while a laptop is asleep, and a game may be in the middle of a step then: that is no fault of it."""
    p = part("asleep")
    s = p.s
    notes = lambda: s.guest("notes", "box")  # noqa: E731
    step = lambda: int(next((line.split()[2] for line in s.guest("status").splitlines() if line.split()[:2] == ["box", "step"]), -1))  # noqa: E731
    fell = lambda: notes().count("goes on from")  # noqa: E731

    def asleep(seconds):
        """In the middle of a step, as nearly all of the time is one. What was not kept is gone where the step was ended, and so is what makes it long."""
        before = fell()
        trial.suspend(s.proc.pid, True)
        time.sleep(seconds)
        trial.suspend(s.proc.pid, False)
        time.sleep(1)
        if fell() > before:
            s.guest("do", "box", "press:Q")
        return fell()
    try:
        w = p.root()
        s.guest("load", "box", s.lib(boxed_from, "box.wasm"))
        w.do("allow box", "is loaded")
        until(lambda: s.runs("box"), 8)
        s.guest("do", "box", "press:Q")
        asleep(24)
        before = step()
        c.that("a game that was in a step as the PC went to sleep goes on when it wakes", until(lambda: step() > before + 5 > 5, 5), (before, step(), notes()))
        tries = next((n for n in range(1, 25) if asleep(2.3) >= 6), 0)
        before = step()
        c.that("also after many times", tries and until(lambda: step() > before + 5 > 5, 5) and "stopped on a fault" not in notes(), (tries, step(), notes()))
    finally:
        p.end()


def without_the_box(c, boxed_from):
    """A session whose program is from before the box, with a newer core in it. On Linux the box is in the core, so that none
    is without it."""
    s = trial.Trial("old")
    program, built = os.path.join(s.home, "program"), os.path.dirname(trial.PROGRAM)
    os.makedirs(program)
    for n in ("living-session.exe", "living-core.dll", "SDL3.dll"):
        shutil.copyfile(os.path.join(built, n), os.path.join(program, n))
    now, trial.PROGRAM = trial.PROGRAM, os.path.join(program, where.SESSION)
    try:
        s.start()
        box = s.lib(boxed_from, "box.wasm")
        said = [s.guest("load", "box", box), s.guest("load-weave", "quiet", box, "check.quiet")]
        c.that("without the box one is refused in words, and the session goes on", all("the box is not with this session yet" in x for x in said) and s.proc.poll() is None, said)
        put = subprocess.run([where.keeper(), "install", "--home", s.home, "--from", built], capture_output=True, text=True)
        c.that("an update brings what is missing at once", os.path.exists(os.path.join(program, "wasmtime.dll")), put)
        c.that("and then it runs, in the same session", "is loaded" in s.guest("load", "box", box) and until(lambda: s.guest("read", "box").startswith("Count: 0"), 5) and s.proc.poll() is None, s.guest("status"))
        c.that("what is put in is the session and nothing else that was built", sorted(os.listdir(os.path.join(s.home, "next"))) == ["SDL3.dll", "living-core.dll", "living-session.exe", "wasmtime.dll"], os.listdir(os.path.join(s.home, "next")))
    finally:
        trial.PROGRAM = now
        s.stop()


#: `words` is Windows' alone as root is, which lifts, and takes a word back.
PARTS = {"life": life, "kinds": kinds, "seed": seed, "words": words_of_a_kind, "files": files_of_a_kind, "watched": watched_files, "own": of_an_agent, "clock": what_day, "crowded": beside_others, "asleep": while_the_pc_sleeps, "old": without_the_box}


def main():
    c = trial.Check()
    own.part(PARTS)[1](c, os.path.join(BUILT, "boxed-piece.wasm"))
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
