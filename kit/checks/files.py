"""files: a piece's pictures and sounds, changed by whoever makes it while the piece runs, in a session of its own: a
native piece and a boxed one, watched and not.

    cmake --build build --config Release --target boxed-piece boxed-piece-box
    python kit/checks/files.py [--port 7711]

For what the session does with a piece's files (session/session.cpp, boxed.cpp) and what the piece itself does with
them (Zengine's src/stage.cpp, player/watch.cpp). Without the boxed build it tries the native one alone, and says so.
"""
import argparse
import os
import re
import struct
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
import where  # noqa: E402
from boxed import BUILT, pixel, png  # noqa: E402
from trial import until  # noqa: E402

ORANGE, BLUE, GREEN = (255, 128, 32), (32, 64, 255), (32, 200, 64)


def wav(samples=480):
    body = b"\0\0" * samples
    return b"RIFF" + struct.pack("<I", 36 + len(body)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, 1, 48000, 96000, 2, 16) + b"data" + struct.pack("<I", len(body)) + body


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--port", default="7711")
    a = p.parse_args()
    c = trial.Check()
    s = trial.Trial(a.port, "files")
    made = os.path.join(s.home, "made")

    def put(name, what):
        """As a program that draws saves: into the file that is there."""
        os.makedirs(os.path.join(made, "assets"), exist_ok=True)
        with open(os.path.join(made, "assets", name), "wb") as f:
            f.write(what)

    def shown(piece, x=10, y=10):
        said = s.guest("picture", piece)
        file = re.match(r"(.*\.png)  ", said)
        return pixel(file.group(1), x, y) if file else said

    def told(piece, since=0):
        """What it said since then, and the number to go on from."""
        said = s.guest("notes", piece, "--since", str(since))
        return said, int(re.search(r"--since (\d+)\)", said).group(1))

    def row(piece):
        return next((l for l in s.guest("status").splitlines() if l.split()[:1] == [piece]), "")

    kinds = [("native", os.path.join(where.checks(), where.system.library("boxed-piece")))]
    box = os.path.join(BUILT, "boxed-piece.wasm")
    if os.path.exists(box):
        kinds.append(("boxed", box))
    else:
        print("there is no boxed-piece.wasm in %s, so the native one is tried alone" % BUILT)
    try:
        if not s.start():
            raise RuntimeError(s.read("said.txt"))
        for kind, built in kinds:
            lib = s.lib(built, "piece" + os.path.splitext(built)[1])
            assets = os.path.join(made, "assets")
            once, seen, still = kind + "-once", kind + "-seen", kind + "-still"
            put("ship.png", png(48, 24, ORANGE))
            for each in ("bell.wav",):
                if os.path.exists(os.path.join(assets, each)):
                    os.remove(os.path.join(assets, each))

            # ---- the folder it is loaded with ----
            s.guest("load", once, lib)
            c.that("%s: with no folder its picture is missed" % kind, until(lambda: "There is no picture called ship.png" in told(once)[0], 4), told(once)[0])
            c.that("%s: and it is said where it was looked for, and how to name another folder" % kind, "there is no such folder: `unload %s`" % once in told(once)[0] and "--assets" in told(once)[0], told(once)[0])
            s.guest("do", once, "click:Count one more")
            s.guest("unload", once)
            _, at = told(once)
            s.guest("load", once, lib, "--assets", assets)
            c.that("%s: loaded again with a folder named, it reads that one" % kind, until(lambda: shown(once) == ORANGE, 4), shown(once))
            c.that("%s: and misses nothing" % kind, "There is no picture" not in told(once, at)[0] and "TROUBLE" not in row(once), told(once, at)[0])
            c.that("%s: and has what it kept" % kind, "Count: 1" in s.guest("read", once), s.guest("read", once))
            s.guest("unload", once)

            # ---- saved again, while it rests ----
            s.guest("load", seen, lib, "--watch", "--assets", assets)
            s.guest("load", still, lib, "--assets", assets)
            for each in (seen, still):
                s.guest("do", each, "press:I")
            c.that("%s: both show the picture, and rest" % kind, until(lambda: shown(seen) == shown(still) == ORANGE and "resting" in row(seen) and "resting" in row(still), 5), (shown(seen), row(seen)))
            put("ship.png", png(48, 24, BLUE))
            began = time.monotonic()
            c.that("%s: a picture that is saved again is seen, in a piece that is watched" % kind, until(lambda: shown(seen) == BLUE, 4), shown(seen))
            print("        (after %.1f s, with the asking)" % (time.monotonic() - began))
            c.that("%s: one that is not watched goes on as it was" % kind, shown(still) == ORANGE, shown(still))
            s.guest("reload", still)
            c.that("%s: until it is reloaded" % kind, until(lambda: shown(still) == BLUE, 4), shown(still))
            put("ship.png", png(96, 48, GREEN))
            c.that("%s: one of another size has the room it needs" % kind, until(lambda: shown(seen, 80, 40) == GREEN, 4), shown(seen, 80, 40))
            s.guest("drive", seen, "pause")
            put("ship.png", png(48, 24, ORANGE))
            c.that("%s: also while it is paused" % kind, until(lambda: shown(seen) == ORANGE, 4) and "paused" in row(seen), (shown(seen), row(seen)))
            s.guest("drive", seen, "play")

            # ---- one that is missing, and then is there ----
            os.remove(os.path.join(assets, "ship.png"))
            c.that("%s: one that is taken away is missed, in words" % kind, until(lambda: "TROUBLE: There is no picture called ship.png" in row(seen), 4), row(seen))
            put("ship.png", png(48, 24, BLUE)[:60])  # as big as the whole one, says its beginning
            c.that("%s: one that is there and cannot be shown is said to be so" % kind, until(lambda: "TROUBLE: The picture ship.png could not be read" in row(seen), 4), row(seen))
            put("ship.png", png(48, 24, BLUE))
            until(lambda: shown(seen) == BLUE, 4)

            # ---- a sound ----
            _, at = told(seen)
            s.guest("do", seen, "press:K")
            c.that("%s: a sound that is not there is missed, in the piece's name" % kind, until(lambda: "There is no sound called bell.wav" in told(seen, at)[0], 3), (told(seen, at)[0], s.guest("notes")[-400:]))
            c.that("%s: and `status` says so" % kind, "TROUBLE: There is no sound called bell.wav" in row(seen), row(seen))
            put("bell.wav", wav())
            time.sleep(1.2)
            _, at = told(seen)
            s.guest("do", seen, "press:K")
            time.sleep(0.3)
            c.that("%s: and played once it is" % kind, "bell.wav" not in told(seen, at)[0], told(seen, at)[0])
            put("bell.wav", b"no sound at all")
            time.sleep(1.2)
            s.guest("do", seen, "press:K")
            c.that("%s: one that is saved again is read again" % kind, until(lambda: "The sound bell.wav could not be read" in told(seen, at)[0], 3), told(seen, at)[0])

            # ---- a save that cannot be kept ----
            with open(os.path.join(s.home, "saves", still), "w"):
                pass  # where its folder would be
            s.guest("do", still, "press:S")
            c.that("%s: so is a save that cannot be written" % kind, until(lambda: "The game could not be saved to" in told(still)[0], 3), told(still)[0])

            # ---- what is wrong, while it is ----
            c.that("%s: a sound that cannot be read is trouble" % kind, "TROUBLE: The sound bell.wav" in row(seen), row(seen))
            put("bell.wav", wav())
            c.that("%s: and none any more once it is mended" % kind, until(lambda: "TROUBLE" not in row(seen), 4), row(seen))
            os.remove(os.path.join(assets, "bell.wav"))
            time.sleep(1.2)
            s.guest("do", seen, "press:K")
            until(lambda: "TROUBLE" in row(seen), 3)
            s.guest("drive", seen, "again")
            c.that("%s: begun anew, it is not in trouble for what was before" % kind, until(lambda: "TROUBLE" not in row(seen), 3), row(seen))
            os.remove(os.path.join(assets, "ship.png"))
            until(lambda: "TROUBLE" in row(seen), 4)
            s.guest("drive", seen, "again")
            time.sleep(0.5)
            c.that("%s: but for what still is wrong" % kind, "TROUBLE: There is no picture called ship.png" in row(seen), row(seen))
            put("ship.png", png(48, 24, ORANGE))
            c.that("%s: and not once that is there" % kind, until(lambda: shown(seen) == ORANGE and "TROUBLE" not in row(seen), 4), (shown(seen), row(seen)))
            s.guest("do", seen, "press:E")
            c.that("%s: one that broke down is in trouble" % kind, until(lambda: "it broke" in row(seen), 3), row(seen))
            put("ship.png", png(48, 24, BLUE))
            time.sleep(1.2)
            c.that("%s: whatever becomes of its files" % kind, "it broke" in row(seen), row(seen))
            s.guest("drive", seen, "again")
            c.that("%s: until it is begun anew" % kind, until(lambda: "TROUBLE" not in row(seen) and "Count: 0" in s.guest("read", seen), 3), (row(seen), s.guest("read", seen)))
            with open(lib, "rb") as f:
                good = f.read()
            with open(lib, "wb") as f:
                f.write(b"\0asm no code" if kind == "boxed" else b"no code")
            c.that("%s: code that cannot be loaded is trouble too" % kind, until(lambda: "the new code could not be loaded" in row(seen), 6), row(seen))
            s.guest("drive", seen, "again")
            put("ship.png", png(48, 24, ORANGE))
            until(lambda: shown(seen) == ORANGE, 4)
            c.that("%s: until it is mended, and neither a picture nor `again` does that" % kind, "the new code could not be loaded" in row(seen), row(seen))
            with open(lib, "wb") as f:
                f.write(good)
            c.that("%s: as good code does" % kind, until(lambda: "TROUBLE" not in row(seen), 6), row(seen))
            for each in (seen, still):
                s.guest("unload", each)
        c.that("and the session went on through all of it", s.proc.poll() is None, s.read("said.txt")[-500:])
    finally:
        s.stop()
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
