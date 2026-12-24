"""tried: `try_piece.py`, by which somebody tries a piece of their own, says that a good one holds, and what is wrong with one
that shows something else, or that is not there.
"""
CHECK = {"seconds": 20, "parts": {"native": {}, "boxed": {"needs": ["box"]}}}

import os
import subprocess
import sys

import trial
from trial import PIECE, own

TRY = os.path.join(trial.REPO, "kit", "checks", "try_piece.py")
BOXED = os.path.join(trial.REPO, "build", "pieces", "check-piece.wasm")


def tried(*args):
    r = subprocess.run([sys.executable, "-B", TRY, "counter", *args], capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=200)
    return r.returncode, r.stdout + r.stderr


COUNTS = ("--says", "Count: 0", "--do", "click:Count one more", "--then", "Count: 1")


def native(c):
    code, said = tried(PIECE, *COUNTS)
    c.that("one that is good holds, through new code and a restart", code == 0 and "FAILED" not in said and "held    it comes back after a restart as it was" in said, said)
    code, said = tried(PIECE, "--says", "Count: 7")
    c.that("one that shows something else is red, with what it shows", code == 1 and "FAILED  it shows \"Count: 7\"" in said and "Count: 0" in said, said)
    code, said = tried(PIECE + ".gone")
    c.that("where there is none, that is said, and nothing is tried", code == 2 and "there is nothing at" in said and "home:" not in said, said)


def boxed(c):
    code, said = tried(BOXED, "--native", PIECE, *COUNTS)
    c.that("a boxed one is good, and its native build goes on where it was", code == 0 and "FAILED" not in said and "held    its native build goes on" in said, said)


def main():
    c = trial.Check()
    own.part({"native": native, "boxed": boxed})[1](c)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
