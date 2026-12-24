"""What is kept stays kept: put down every fifteen seconds, never written over unread, each guest's and
each piece's its own, and whatever does not come back is remembered. And a home is a session's alone.
Run it after changing core/held, core/mail, core/store, or how the session starts:

    python kit/checks/kept.py [--port 7787]

It prints each check and ends with how many held; the exit code is 0 only when all did. The homes are
made under %TEMP% and left there for a look afterwards.
"""
import argparse
import ctypes
import json
import os
import shutil
import subprocess
import tempfile
import time

from trial import PIECE, PROGRAM, Check, Trial, client, until, where


def held_open(path):
    """The file at `path`, held so that nobody else can open it: its handle."""
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.CreateFileW.restype = ctypes.c_void_p
    return ctypes.c_void_p(k.CreateFileW(path, 0x80000000, 0, None, 3, 0, None)), k


class Full:
    """A disk that takes no more, for one file: its bytes are locked by this program, and each write into it fails as on a
    full disk. It can still be opened, cut short and moved, as there."""

    def __init__(self, path):
        self.k = ctypes.WinDLL("kernel32", use_last_error=True)
        self.k.CreateFileW.restype = ctypes.c_void_p
        self.h = ctypes.c_void_p(self.k.CreateFileW(path, 0xC0000000, 7, None, 4, 0, None))
        if not self.k.LockFile(self.h, 0, 0, 0, 1):
            raise ctypes.WinError(ctypes.get_last_error())

    def close(self):
        self.k.CloseHandle(self.h)


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--port", default="7787")
    a = p.parse_args()
    c = Check()
    s = Trial(a.port, "kept")
    print("home: " + s.home)

    def count(piece):
        return next((line for line in s.guest("read", piece).splitlines() if line.startswith("Count: ")), "")

    try:
        # ---- every fifteen seconds, and never before it was given back ----
        s.start()
        counter = s.lib(PIECE, "counter.dll")
        s.guest("load", "counter", counter)
        s.guest("do", "counter", "press:Space", "press:Space", "press:Space")
        s.guest("store-put", "Plan", "ada's big plan")
        s.guest("store-put", "plan", "ada's small plan")
        s.guest("store-put", "plan", "grace's plan", who="grace")
        s.guest("post", "grace", "the first letter")
        time.sleep(17)
        s.kill()  # as the power would
        s.start()
        c.that("killed, it comes back with what was put down", until(lambda: count("counter") == "Count: 3"), count("counter"))
        got = [s.guest("store-get", "Plan"), s.guest("store-get", "plan"), s.guest("store-get", "plan", who="grace")]
        c.that("keys that differ in case, and two guests' keys of one name, are each their own",
               "big plan" in got[0] and "small plan" in got[1] and "grace's" in got[2], got)
        c.that("and are listed as they were given", s.guest("store-keys").split() == ["Plan", "plan"], s.guest("store-keys"))
        s.stop()

        # ---- held by another program as the session starts ----
        file, k = held_open(os.path.join(s.home, "held", "counter.held"))
        s.start()
        c.that("what cannot be read is said", "could not be read" in s.guest("notes", "counter"), s.guest("notes", "counter"))
        time.sleep(17)
        k.CloseHandle(file)
        s.stop()
        kept = os.listdir(os.path.join(s.home, "held"))
        aside = [n for n in kept if n.startswith("counter.held.unread-")]
        if aside:  # moved aside when it was let go: put it back, as a person would
            shutil.move(os.path.join(s.home, "held", aside[0]), os.path.join(s.home, "held", "counter.held"))
        s.start()
        c.that("and is not written over", until(lambda: count("counter") == "Count: 3"), (count("counter"), kept))
        s.stop()

        # ---- letters ----
        mail = os.path.join(s.home, "mail", "letters.json")
        with open(mail, encoding="utf-8") as f:
            whole = f.read()
        with open(mail, "w", encoding="utf-8") as f:
            f.write(whole[:len(whole) // 2])
        s.start()
        s.guest("post", "grace", "the second letter")
        beside = [n for n in os.listdir(os.path.dirname(mail)) if "unread" in n]
        c.that("letters that do not read are put beside, and said", len(beside) == 1 and
               "could not be read" in s.read("session.log"), beside)
        s.stop()

        # ---- a library that is not there at one start ----
        os.rename(counter, counter + ".away")
        s.start()
        said = s.guest("status")
        c.that("a piece whose library is missing is remembered, and said not to run",
               "counter" in said and not s.runs("counter") and "counter" in s.read("pieces.json"), said)
        os.rename(counter + ".away", counter)
        s.guest("reload", "counter")
        c.that("`reload` brings it back, with what it kept", until(lambda: count("counter") == "Count: 3"), s.guest("status"))
        # A load and a "put everything down" in one breath: what it kept is not written over before it has it.
        doors = [client.Connection(json.loads(s.read("door.json"))["listen"], "secret-of-" + who, claimed=who + "+compat")
                 for who in ("ada", "grace")]
        for n in range(12):
            doors[0].call("living.Unload", {"name": "counter"}, role="living.desk", timeout=10)
            doors[0].ask("living.Load", {"name": "counter", "path": counter, "assets": "", "watch": False},
                         role="living.desk", fire=True)
            doors[1].call("living.Keep", {}, role="living.desk", timeout=10)
            until(lambda: "counter" in [x["name"] for x in doors[0].call("living.AskStatus", {}, role="living.desk", timeout=10)["pieces"]])
        for door in doors:
            door.close()
        c.that("nothing is put down for a piece before it was given what it kept",
               until(lambda: count("counter") == "Count: 3"), count("counter"))
        bad = os.path.join(s.home, "libs", "bad.dll")
        with open(bad, "w") as f:
            f.write("this is no library")
        s.guest("reload", "counter", bad, who="grace")
        s.stop()
        s.start()
        c.that("a reload that did not go changes nothing at the next start", until(lambda: count("counter") == "Count: 3"),
               s.guest("status"))

        # ---- a disk that takes no more ----
        s.write("guests.json", {"listen": s.port, "guests": [{"name": n, "credential": "secret-of-" + n, "person": n == "ada"} for n in ("ada", "grace", "alan")]})
        until(lambda: "person" in s.guest("who", "ada"))
        s.guest("hold", "alan", "the first")
        s.guest("post", "grace", "before the disk was full")
        s.guest("load", "second", s.lib(PIECE, "second.dll"))
        files = {f: s.read(f) for f in ("pieces.json", os.path.join("mail", "letters.json"), "../" + os.path.basename(s.home) + ".decisions.json")}
        full = [Full(os.path.join(s.home, f + (".next" if "letters" in f else ".tmp"))) for f in files]
        said = [s.guest("hold", "grace", "while it is full"), s.guest("post", "grace", "lost")]
        s.guest("load", "third", s.lib(PIECE, "third.dll"))
        c.that("on a full disk a hold is said not to last, and a letter not to be kept", "NOT LAST" in said[0] and "could not be written" in said[1], said)
        c.that("and what the session keeps for itself is as it was before", all(v and s.read(f) == v for f, v in files.items()), {f: len(s.read(f)) for f in files})
        guests, no_room = s.read("guests.json"), Full(os.path.join(s.home, "guests.json.tmp"))
        code, words = where.keep("add", s.home, "late")
        c.that("nor does `add` lose everybody's secrets there", code == 1 and "could not be written" in words and s.read("guests.json") == guests, (code, words, len(s.read("guests.json"))))
        for f in full + [no_room]:
            f.close()
        s.kill()
        c.that("and it starts again, with whom was held and what was loaded", s.start() and "held by ada" in s.guest("who", "alan") and s.runs("second"), s.read("said.txt")[-300:])

        # ---- one session a home, and no home of somebody else's ----
        r = subprocess.run([PROGRAM, "--home", s.home, "--headless"], capture_output=True, text=True, timeout=20)
        c.that("a second session in the same home is refused", r.returncode == 1 and "runs in" in r.stderr, r.stderr)
        s.stop()
        theirs = tempfile.mkdtemp(prefix="weaveros-theirs-")
        with open(os.path.join(theirs, "thesis.txt"), "w") as f:
            f.write("mine")
        r = subprocess.run([PROGRAM, "--home", theirs, "--headless"], capture_output=True, text=True, timeout=20)
        c.that("a folder with something in it is no home", r.returncode == 1 and "is no session's home" in r.stderr
               and os.listdir(theirs) == ["thesis.txt"], r.stderr + str(os.listdir(theirs)))

        # ---- a home under any name ----
        u = Trial(a.port, "kept", home=os.path.join(tempfile.mkdtemp(prefix="weaveros-kept-check-"), "Zo\u00eb \u0141ukasz \u65e5\u672c", "session"))
        s = u
        c.that("a session starts in a home whose name has any letters", u.start(), u.read("said.txt"))
        u.guest("load", "counter", u.lib(PIECE, "counter.dll"))
        u.guest("do", "counter", "press:Space")
        c.that("and a piece runs there", until(lambda: count("counter") == "Count: 1"), u.guest("status"))
        u.stop()

        # ---- the port ----
        for listen, ok in ((int(a.port), True), ("70000", False), ("abc", False)):
            u.write("guests.json", {"listen": listen, "guests": [{"name": "ada", "credential": "secret-of-ada"}]})
            up = u.start()
            if ok:
                c.that("a port may be a number", up and ":%s" % a.port in u.read("door.json"), u.read("door.json"))
            else:
                c.that("a port that is none is said: %s" % listen, not up and "from 1 to 65535" in u.read("said.txt"),
                       u.read("said.txt")[-300:])
            u.stop()
    finally:
        s.stop()
    return c.done()


if __name__ == "__main__":
    raise SystemExit(main())
