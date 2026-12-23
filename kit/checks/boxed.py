"""boxed: a piece in Loom's box, in a session of its own: what it can do, what it cannot, and what comes of it
when it does what it should not. The same file runs on every system.

    cmake --build build --config Release --target boxed-piece-box check-piece-box
    python kit/checks/boxed.py

For session/speech.cpp, decide.cpp, approvals.cpp and session.cpp, and cmake/LivingBox.cmake, which takes a wasi-sdk
(-DLIVING_WASI_SDK).
"""
import os
import shutil
import struct
import sys
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
from trial import PIECE, REPO, until  # noqa: E402
import root  # noqa: E402

BUILT = os.path.join(REPO, "build", "pieces")


def png(wide, tall):
    def part(tag, body):
        return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body))
    return b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", wide, tall, 8, 2, 0, 0, 0)) + part(b"IDAT", zlib.compress((b"\0" + b"\xff\x80\x20" * wide) * tall)) + part(b"IEND", b"")


def main():
    c = trial.Check()
    missing = [n for n in ("boxed-piece.wasm", "check-piece.wasm") if not os.path.exists(os.path.join(BUILT, n))]
    if missing:
        print("there is no %s in %s: build the targets boxed-piece-box and check-piece-box, with -DLIVING_WASI_SDK" % (" and no ".join(missing), BUILT))
        return 1
    p = root.Part("boxed", 7757, asking=True)
    s = p.s
    words = lambda n: s.guest("read", n).strip().splitlines()  # noqa: E731
    count = lambda n: int((words(n) or ["Count: -1"])[0].split(": ")[-1])  # noqa: E731
    try:
        folder = os.path.join(s.home, "libs")
        os.makedirs(os.path.join(folder, "assets"))
        with open(os.path.join(folder, "assets", "ship.png"), "wb") as f:
            f.write(png(48, 24))
        boxed, other = os.path.join(folder, "box.wasm"), os.path.join(folder, "other.wasm")
        shutil.copyfile(os.path.join(BUILT, "boxed-piece.wasm"), boxed)
        shutil.copyfile(os.path.join(BUILT, "check-piece.wasm"), other)
        w = p.root()

        # ---- what the person is told, and what it may say ----
        said = s.guest("load", "box", boxed)
        c.that("it waits for the person, as anything new does", "waits for the person" in said and "; boxed" in said, said)
        row = w.line("allow box")
        c.that("who is asked is told that it is boxed", row[1] and row[2].startswith("BOXED: ") and "any shape" not in row[2] and "zengine.Picture" in row[2], row)
        w.enter(row)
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
            c.that("%s ends nothing but itself: the other piece answers" % what, quick[:1] == ["Count: 0"] and time.monotonic() - began < 6 and s.proc.poll() is None, (quick, time.monotonic() - began))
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

        # ---- boxed is what was allowed, and no native build gets in under that ----
        shutil.copyfile(PIECE, os.path.join(folder, "box.dll"))
        said = s.guest("reload", "box", os.path.join(folder, "box.dll"))
        row = w.line("allow box")
        c.that("a native build in its place is asked about, and it is said what that means", "waits for the person" in said and row[2].startswith("NATIVE, and it was boxed until now: "), (said, row))
        c.that("and the boxed one goes on meanwhile", "piece, boxed" in s.guest("who", "box"), s.guest("who", "box"))
        s.answer("box", "notnow")  # one question at a time
        s.guest("load", "third", os.path.join(folder, "other.wasm"))
        s.answer("third", "rebuilds")
        until(lambda: s.runs("third"), 6)
        shutil.copyfile(PIECE, os.path.join(folder, "third.dll"))
        said = s.guest("reload", "third", os.path.join(folder, "third.dll"))
        c.that("\"allow its rebuilds\", given to a boxed piece, lets no native one in", "waits for the person" in said and "piece, boxed" in s.guest("who", "third"), said)

        # ---- a restart ----
        s.guest("shutdown", "to see it come back", who="joshua")
        s.proc.wait(10)
        p.start()
        c.that("it comes back after a restart, with its count", until(lambda: "Count: 2" in words("box"), 8), words("box"))
    finally:
        p.end()
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
