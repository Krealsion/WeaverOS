"""One piece of your own, tried in a session of its own before anybody takes it in: does it begin, show something, take back
what it kept elsewhere, and keep it through new code and a restart?

    python kit/checks/try_piece.py <name> <library> [--assets <folder>]
                                   [--held <name.held>] [--saves <folder>]
                                   [--weave <name>=<library>@<role>]...
                                   [--says <words>]... [--do <act>]... [--then <words>]...
                                   [--native <library>] [--port <port>]

`--held` and `--saves` are what the piece kept in the session it comes from; copies of them are used, so
the originals stay as they are. `--says` is what its window must show as it begins, `--then` after the acts
of `--do` (as the guest tool's `do` spells them). `--weave` loads what the piece asks, first. The library may be
a boxed one, `<name>.wasm`; `--native` is then the native build of the same piece, which takes its place at the end
and has to go on where the boxed one was.

The session is headless and in a fresh home, and yours goes on beside it. It prints each thing that it tried; the exit
code is 0 only when all held.
"""
import argparse
import os
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
from trial import until  # noqa: E402


def rebuild(path):
    """Another build of the same code. What stands after a module's end is no module, so a boxed one gets a part
    of its own that says nothing."""
    if not path.endswith(".wasm"):
        return trial.rebuild(path)
    body = b"\x03try" + os.urandom(16)
    with open(path, "ab") as f:
        f.write(b"\0" + bytes([len(body)]) + body)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("name")
    p.add_argument("library")
    p.add_argument("--assets", default="")
    p.add_argument("--held", default="")
    p.add_argument("--saves", default="")
    p.add_argument("--weave", action="append", default=[])
    p.add_argument("--says", action="append", default=[])
    p.add_argument("--do", action="append", default=[])
    p.add_argument("--then", action="append", default=[])
    p.add_argument("--native", default="")
    p.add_argument("--port", default=None)
    a = p.parse_args()
    for file in [a.library, a.assets, a.held, a.saves, a.native] + [w.partition("=")[2].rpartition("@")[0] for w in a.weave]:
        if file and not os.path.exists(file):
            p.error("there is nothing at %s" % os.path.abspath(file))
    c, s = trial.Check(), trial.Trial("try-piece", port=a.port)
    print("home: " + s.home)

    def shown():
        return s.guest("read", a.name)

    def trouble():
        return [l for l in s.guest("notes", a.name).splitlines() if "TROUBLE" in l]

    def runs():
        return any(l.split()[:1] == [a.name] for l in s.guest("status").splitlines())

    def is_boxed():
        """By the line that says what it is, and not by a path that may have the word in it."""
        return "piece, boxed" in (s.guest("who", a.name).splitlines() or [""])[0]

    def settled():
        """What its window shows, once two looks in a row agree, or after five seconds."""
        before, end = None, time.monotonic() + 5
        while time.monotonic() < end:
            now = shown()
            if now == before:
                break
            before = now
            time.sleep(0.4)
        return before or ""

    def as_it_was(now):
        return runs() and bool(now.strip()) and all(w in now for w in a.then or a.says or last.splitlines()[:1])

    last = ""
    try:
        if not s.start():
            c.that("a session of its own starts", False, s.read("said.txt")[-400:])
            return c.done()
        if a.held:
            shutil.copyfile(a.held, os.path.join(s.home, "held", os.path.basename(a.held)))
        if a.saves:
            shutil.copytree(a.saves, os.path.join(s.home, "saves", os.path.basename(os.path.normpath(a.saves))))
        for one in a.weave:
            name, _, rest = one.partition("=")
            library, _, role = rest.rpartition("@")
            said = s.guest("load-weave", name, os.path.abspath(library), role)
            c.that("the weave '%s' is loaded at '%s'" % (name, role), "is loaded" in said, said)
        library = s.lib(os.path.abspath(a.library), os.path.basename(a.library))
        load = ["load", a.name, library] + (["--assets", os.path.abspath(a.assets)] if a.assets else [])
        said = s.guest(*load)
        c.that("it is loaded", "is loaded from" in said, said)
        first = settled()
        c.that("it begins, and its window shows words", runs() and bool(first.strip()) and not first.startswith("refused"), first)
        c.that("nothing went wrong as it began", not trouble(), "; ".join(trouble()))
        if a.held:
            notes = s.guest("notes", a.name)
            c.that("it takes back what it kept", "picked up" in notes, notes)
        for words in a.says:
            c.that("it shows \"%s\"" % words, words in first, first)
        if a.do:
            said = s.guest("do", a.name, *a.do)
            c.that("it takes what a player does", said.startswith("done"), said)
        last = settled()
        for words in a.then:
            c.that("after that it shows \"%s\"" % words, words in last, last)
        rebuild(library)
        said = s.guest("reload", a.name)
        after = settled()
        c.that("new code goes on where the old was", as_it_was(after), said + after)
        s.guest("keep")
        s.stop()
        c.that("the session starts again", s.start())
        until(runs)
        after = settled()
        c.that("it comes back after a restart as it was", as_it_was(after), after)
        if a.native:
            c.that("until now it runs boxed", is_boxed(), s.guest("who", a.name))
            said = s.guest("reload", a.name, s.lib(os.path.abspath(a.native), os.path.basename(a.native)))
            after = settled()
            c.that("its native build goes on where the boxed one was",
                   as_it_was(after) and not is_boxed(), said + after)
        c.that("and nothing went wrong on the way", not trouble(), "; ".join(trouble()))
    finally:
        s.stop()
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
