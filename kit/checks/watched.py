"""watched: `make --watch`, with a clock. A word is changed in an application that is open, and saved, and the window shows it; as
long as that takes is what this holds. It is tried on the application that `new` begins, on the garden, and on first-steps where that
lies beside this clone, so that it holds for something larger than sixty rows. And no window is older than what was saved last: two
saves right after each other, one while it is compiled, a slip in the text, which is said in the window itself while what ran goes on,
and the slip mended. `make` without --watch then gives the whole one.

For kit/setup/watched.py and made.py, cmake/LivingBox.cmake, kit/setup/quick and session/watched.cpp. The seconds are for a PC that has
nothing else to do. How much slower a busy one is just then is measured beside it, and allowed for.
"""
CHECK = {"seconds": 240, "heavy": True, "parts": {"clock": {"needs": ["box"]}, "last": {"needs": ["box"]}, "whole": {"needs": ["box"]}}}

import json
import os
import re
import shutil
import statistics
import subprocess
import sys
import time

import built
import trial
from trial import own, system, until, where

sys.path.insert(0, os.path.join(own.REPO, "kit", "guest"))
import guest  # noqa: E402

WITH_THE_BOX = {**os.environ, "LIVING_WASI_SDK": built.box_compiler()}
if system.WINDOWS:
    import ctypes
else:
    import resource

MEANT = 2.0  # seconds from the save to the window; how many make it red is said of each application
LONG = 20    # and where it is not the clock that is tried, but which text comes in the end


class Watched:
    """An application in a folder of its own, a `make --watch` for it, and a session in which it is open."""

    def __init__(self, c, name, folder, source, words):
        self.c, self.name, self.folder, self.source, self.words = c, name, folder, os.path.join(folder, source), words
        self.library = os.path.join(folder, "build-boxed", "pieces", name + ".wasm")
        with open(self.source, encoding="utf-8", newline="") as f:
            self.text = f.read()
        assert self.text.count(words) >= 1, words
        self.said = os.path.join(own.folder("said"), "said.txt")
        self.s = trial.Trial("watched")
        self.make, self.them = None, None

    def begin(self):
        with open(self.said, "wb") as out:
            began = time.monotonic()
            self.make = subprocess.Popen([sys.executable, "-B", os.path.join(own.REPO, "weaveros.py"), "make", self.folder, "--watch"], stdin=subprocess.DEVNULL, stdout=out, stderr=out, env=WITH_THE_BOX, **system.NO_WINDOW)
        up = until(lambda: "are watched until" in self.heard() or self.make.poll() is not None, 200)
        self.c.that("%s: `make --watch` builds it, says how it is opened, and goes on" % self.name, up and self.make.poll() is None and "load " + self.name in self.heard(), self.heard())
        print("        it was there after %.1f s" % (time.monotonic() - began), flush=True)
        self.c.that("%s: a session opens it" % self.name, self.s.start() and "is loaded" in self.s.guest("load", self.name, self.library, "--watch", *(["--assets", os.path.join(self.folder, "assets")] if os.path.isdir(os.path.join(self.folder, "assets")) else [])), self.s.last_words())
        self.them = guest.come_in("ada", self.s.home)
        return self

    def heard(self):
        with open(self.said, encoding="utf-8", errors="replace") as f:
            return f.read()

    def ask(self, shape, **fields):
        return self.them.call(shape, fields, role=guest.DESK, timeout=60)

    def shows(self):
        return " / ".join(w["text"] for w in self.ask("living.Read", piece=self.name)["words"])

    def save(self, text):
        """As an editor does: into the file that is there."""
        with open(self.source, "w", encoding="utf-8", newline="") as f:
            f.write(text)
        return time.monotonic()

    def other(self, word):
        return self.text.replace(self.words, word, 1)

    def seen(self, word, seconds):
        return until(lambda: word in self.shows(), seconds, 0.01)

    def trouble(self):
        """What Status says of it."""
        said = self.s.guest("status").splitlines()
        at = next((i for i, l in enumerate(said) if l.split()[:1] == [self.name]), None)
        return " ".join(said[at:at + 2]) if at is not None else ""

    def end(self):
        if self.them:
            self.them.channel.close()
        if self.make and self.make.poll() is None:
            self.make.kill()
            self.make.wait()
        self.s.stop()


class Work:
    """What the processor works for a program and for all that it starts, in seconds."""

    def __init__(self):
        if system.WINDOWS:
            self.k = ctypes.WinDLL("kernel32")
            self.k.CreateJobObjectW.restype = ctypes.c_void_p
            self.job = ctypes.c_void_p(self.k.CreateJobObjectW(None, None))
        else:
            self.before = sum(resource.getrusage(resource.RUSAGE_CHILDREN)[:2])

    def of(self, p):
        if system.WINDOWS:
            self.k.AssignProcessToJobObject(self.job, ctypes.c_void_p(int(p._handle)))
        return p

    def seconds(self):
        if not system.WINDOWS:
            return sum(resource.getrusage(resource.RUSAGE_CHILDREN)[:2]) - self.before
        said = (ctypes.c_int64 * 6)()  # JOBOBJECT_BASIC_ACCOUNTING_INFORMATION begins with the time in programs, and that in the system
        self.k.QueryInformationJobObject(self.job, 1, said, ctypes.sizeof(said), None)
        self.k.CloseHandle(self.job)
        return (said[0] + said[1]) / 1e7


def slowness(w):
    """How many times as long the compiler takes for this application now as on a PC with nothing else to do: by the clock, for each
    second that the processor works for it. It is asked in the same way as the watch asks it, so it waits for its turn as that does."""
    sdk, work, began = WITH_THE_BOX["LIVING_WASI_SDK"], Work(), time.monotonic()
    p = work.of(subprocess.Popen([os.path.join(sdk, "bin", system.program("clang++")), "--target=wasm32-wasip1", "--sysroot=" + sdk + "/share/wasi-sysroot", "-std=c++23", "-O0", "-g0", "-fwasm-exceptions", "-mllvm",
                          "-wasm-use-legacy-eh=false", "-DZENGINE_AS_WEAVE", "-I" + os.path.join(where.zengine(own.REPO), "include"), "-include-pch", os.path.join(own.REPO, "build", "quick", "common.pch"),
                          "-c", w.source, "-o", os.path.join(w.folder, "build-boxed", "slowness.o")], **system.NO_WINDOW))
    assert p.wait() == 0
    took = time.monotonic() - began
    return max(1.0, took / work.seconds())


def begun(name="score"):
    top = own.folder("made")
    r = subprocess.run([sys.executable, "-B", os.path.join(own.REPO, "weaveros.py"), "new", name, "--in", top], capture_output=True, text=True, encoding="utf-8")
    assert r.returncode == 0, r.stdout + r.stderr
    return os.path.join(top, name)


def copied(folder):
    to = os.path.join(own.folder("made"), os.path.basename(folder))
    shutil.copytree(folder, to, ignore=shutil.ignore_patterns("build*", ".git", "*.wasm", "*.zip", "pictures"))
    return to


def clock(c):
    first_steps = os.path.join(own.REPO, "..", "first-steps")
    for name, folder, source, words, red in (("score", begun, "score.cpp", "in all", 3), ("garden-1", lambda: copied(os.path.join(own.REPO, "help", "rooms", "garden")), "garden-1.cpp", "The garden, by day", 3),
                                        ("first-steps", lambda: copied(first_steps), "first_steps.cpp", "first steps", 4)):  # which has ten times the rows of the first
        if name == "first-steps" and not os.path.isfile(os.path.join(first_steps, "CMakeLists.txt")):
            print("        first-steps does not lie beside this clone, so it is not tried", flush=True)
            continue
        w = Watched(c, name, folder(), source, words)
        try:
            w.begin()
            took, busy = [], [slowness(w)]
            for n in range(5):
                word = "seen %d" % (n + 41)
                began = w.save(w.other(word))
                if not w.seen(word, 20):
                    break
                took.append(time.monotonic() - began)
                busy.append(slowness(w))
            rows = w.text.count("\n")
            print("        %s, %d rows: from the save to the window %s s" % (name, rows, ", ".join("%.1f" % t for t in took)), flush=True)
            slower = statistics.median(busy)
            middle, least = (statistics.median(took), min(took)) if len(took) == 5 else (99 * slower, 99 * slower)
            if middle > MEANT:
                print("late    %s: %.1f s, and %.0f were meant, on a PC that is %.1f times as slow just now" % (name, middle, MEANT, slower), flush=True)
            c.that("%s: a word that was changed can be in the window %g s after it was saved" % (name, red), least <= red * slower, (took, slower))
            c.that("%s: and it does not take three times as long each second time" % name, middle <= 3 * red * slower, (took, slower))
        finally:
            w.end()


def last(c):
    w = Watched(c, "score", begun(), "score.cpp", "in all")
    try:
        w.begin()
        w.save(w.other("the first")), time.sleep(0.05)
        w.save(w.other("the second"))
        c.that("of two saves right after each other the window shows the second", w.seen("the second", LONG) and own.stays(lambda: "the second" in w.shows(), 1.5), w.shows())
        for wait in (0.2, 0.5, 0.8, 1.1):  # while it is compiled, linked and put there
            w.save(w.other("a word %g" % wait)), time.sleep(wait)
            w.save(w.other("saved after %g" % wait))
            c.that("one that is saved %g s after another is what the window shows in the end" % wait, w.seen("saved after %g" % wait, LONG) and own.stays(lambda: "saved after %g" % wait in w.shows(), 1.5), w.shows())

        rows = w.text.count("\n", 0, w.text.index("++rows[i].count;")) + 1
        w.save(w.other("a slip").replace("++rows[i].count;", "++rows[i].cuont;", 1))
        c.that("a slip is said where `make` runs, with its file and row", until(lambda: "cuont" in w.heard(), LONG) and "score.cpp:%d" % rows in w.heard(), w.heard()[-600:])
        c.that("and at the application, in few words", until(lambda: "cuont" in w.trouble(), 3) and "score.cpp, row %d" % rows in w.trouble(), w.trouble())
        c.that("what ran goes on", "saved after 1.1" in w.shows(), w.shows())
        picture = re.match(r"(.*\.png)  ", w.s.guest("picture", "score"))
        from boxed import pixel
        c.that("and its window has a sign at the foot, over the picture", picture and tuple(pixel(picture.group(1), 5, 530)[:3]) != tuple(pixel(picture.group(1), 5, 20)[:3]), picture)
        many = "\n".join("static std::string slow_%d(int x) { return std::format(\"{} of {}\", std::max(x, %d), std::string(\"a\") + std::to_string(x)); }" % (n, n) for n in range(6000))
        w.save(w.other("made slowly").replace("class ", many + "\nclass ", 1))

        def state():
            with open(w.library + ".watched", encoding="utf-8") as f:
                return json.load(f)["builds"]
        c.that("where it takes long, it is written down since when it is being built", until(state, LONG), w.heard()[-300:])
        there = re.match(r"(.*\.png)  ", w.s.guest("picture", "score"))
        c.that("and the window has that at its foot, too", there and state() and tuple(pixel(there.group(1), 5, 535)[:3]) != tuple(pixel(there.group(1), 5, 20)[:3]), there)
        c.that("until it is there", w.seen("made slowly", LONG) and not state(), w.heard()[-300:])
        w.save(w.other("it is mended"))
        c.that("once it is mended the window shows that, and nothing is wrong any more", w.seen("it is mended", LONG) and until(lambda: "cuont" not in w.trouble(), 3), w.trouble())
        c.that("and says that it is watched", w.trouble().endswith("watched"), w.trouble())

        with open(os.path.join(w.folder, "word.hpp"), "w", encoding="utf-8") as f:
            f.write("#pragma once\ninline const char* its_word = \"from a file\";\n")
        w.save(w.text.replace("#include <zengine.hpp>", "#include <zengine.hpp>\n#include \"word.hpp\"", 1).replace('"{} in all"', 'its_word + std::string(" {}")', 1))
        c.that("a file that is new in it is taken in", w.seen("from a file", LONG), w.shows() + w.heard()[-500:])
        with open(os.path.join(w.folder, "word.hpp"), "w", encoding="utf-8") as f:
            f.write("#pragma once\ninline const char* its_word = \"another word\";\n")
        c.that("and is watched as the others are", w.seen("another word", LONG), w.shows())
        r = subprocess.run([sys.executable, "-B", os.path.join(own.REPO, "weaveros.py"), "make", w.folder, "--watch"], capture_output=True, text=True, encoding="utf-8", stdin=subprocess.DEVNULL, env=WITH_THE_BOX)
        c.that("a second watch beside it is refused in words", r.returncode == 1 and "watched already" in r.stdout + r.stderr, r.stdout + r.stderr)
    finally:
        w.end()


def whole(c):
    w = Watched(c, "score", begun(), "score.cpp", "in all")

    def build():
        r = subprocess.run([sys.executable, "-B", os.path.join(own.REPO, "weaveros.py"), "make", w.folder], capture_output=True, text=True, encoding="utf-8", stdin=subprocess.DEVNULL, env=WITH_THE_BOX)
        with open(w.library, "rb") as f:
            return r.returncode, r.stdout + r.stderr, f.read()
    try:
        w.begin()
        with open(w.library, "rb") as f:
            quick = f.read()
        c.that("what lies there says that it is the quick one", json.load(open(w.library + ".watched", encoding="utf-8"))["quick"])
        w.save(w.other("whole soon")), w.seen("whole soon", LONG)
        code, said, first = build()
        c.that("`make` without --watch puts the whole one in its place, also while it is watched", code == 0 and first != quick and not os.path.exists(w.library + ".watched"), said)
        c.that("and the window goes on with that", until(lambda: "whole soon" in w.shows() and w.trouble().endswith("watched"), 10), w.shows())
        zipped = os.path.join(os.path.dirname(w.library), "score.zip")
        import zipfile
        c.that("what is handed out has the whole one in it", any(zipfile.ZipFile(zipped).read(n) == first for n in zipfile.ZipFile(zipped).namelist()))
        w.save(w.other("quick again"))
        c.that("the watch goes on after it", w.seen("quick again", LONG), w.shows())
        w.make.kill(), w.make.wait()
        w.save(w.text)
        c.that("nothing is built once nobody watches", own.stays(lambda: "quick again" in w.shows(), 1.5), w.shows())
        w.save(w.text.replace("++rows[i].count;", "++rows[i].cuont;", 1))
        code, said, there = build()
        c.that("a `make` that does not go leaves the quick one there", code == 1 and there and os.path.exists(w.library + ".watched"), said)
        w.save(w.text)
        code, said, again = build()
        w.save(w.other("whole soon"))
        code, said, second = build()
        c.that("and the whole one is the same as it was, bit for bit", code == 0 and second == first, said)
    finally:
        w.end()


PARTS = {"clock": clock, "last": last, "whole": whole}
if __name__ == "__main__":
    c = trial.Check()
    own.part(PARTS)[1](c)
    sys.exit(c.done())
