"""What is kept stays kept: put down every fifteen seconds, never written over unread, each guest's and
each piece's its own, and whatever does not come back is remembered. And a home is a session's alone.
Run it after changing core/held, core/mail, core/store, or how the session starts.
"""
CHECK = {"seconds": 90}

import ctypes
import glob
import json
import os
import shutil
import subprocess
import time

from trial import PIECE, PROGRAM, Check, Trial, client, no_library, own, system, until, where


def kept_from_all(path):
    """The file at `path`, such that nobody can open it until what this gives is called. On Windows another program holds
    it, as one may; Linux knows no such hold, and there its mode says so."""
    if not system.WINDOWS:
        os.chmod(path, 0)
        return lambda: [os.chmod(f, 0o600) for f in glob.glob(path + "*")]  # it may have been moved aside, as it was
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.CreateFileW.restype = ctypes.c_void_p
    file = ctypes.c_void_p(k.CreateFileW(path, 0x80000000, 0, None, 3, 0, None))
    return lambda: k.CloseHandle(file)


class Full:
    """A disk that takes no more, for one file. On Windows its bytes are locked by this program, and each write into it fails
    as on a full disk. It can still be opened, cut short and moved, as there. Linux has a file that is always full, and this
    one leads to that: until it is taken away, as what could not be written is."""

    def __init__(self, path):
        self.path = path
        if not system.WINDOWS:
            return os.symlink("/dev/full", path)
        self.k = ctypes.WinDLL("kernel32", use_last_error=True)
        self.k.CreateFileW.restype = ctypes.c_void_p
        self.h = ctypes.c_void_p(self.k.CreateFileW(path, 0xC0000000, 7, None, 4, 0, None))
        if not self.k.LockFile(self.h, 0, 0, 0, 1):
            raise ctypes.WinError(ctypes.get_last_error())

    def close(self):
        if system.WINDOWS:
            self.k.CloseHandle(self.h)
        elif os.path.islink(self.path):
            os.unlink(self.path)


def main():
    c = Check()
    s = Trial("kept")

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
        said = time.time()
        down = lambda f: os.path.exists(os.path.join(s.home, f)) and os.path.getmtime(os.path.join(s.home, f)) > said  # noqa: E731
        until(lambda: down("held/counter.held"), 17)
        time.sleep(1)  # and the rest, which is put down with it
        s.kill()  # as the power would
        s.start()
        c.that("killed, it comes back with what was put down", until(lambda: count("counter") == "Count: 3"), count("counter"))
        got = [s.guest("store-get", "Plan"), s.guest("store-get", "plan"), s.guest("store-get", "plan", who="grace")]
        c.that("keys that differ in case, and two guests' keys of one name, are each their own",
               "big plan" in got[0] and "small plan" in got[1] and "grace's" in got[2], got)
        c.that("and are listed as they were given", s.guest("store-keys").split() == ["Plan", "plan"], s.guest("store-keys"))
        s.stop()

        # ---- told to end by the system, as when the machine goes down ----
        if not system.WINDOWS:  # which ends one like this without a word
            s.start()
            until(lambda: count("counter") == "Count: 3")
            s.guest("do", "counter", "press:Space")
            s.proc.terminate()
            until(lambda: s.proc.poll() is not None, 10)
            code = s.proc.poll()
            s.kill()  # when it heard nothing
            s.start()
            c.that("told to end by the system, it puts down what is kept first", code == 0 and until(lambda: count("counter") == "Count: 4"), (code, count("counter")))
            s.guest("drive", "counter", "again")
            s.guest("do", "counter", "press:Space", "press:Space", "press:Space")
            s.stop()

        # ---- new code, while it is written ----
        s.start()
        slow, whole = s.lib(PIECE, "slow" + os.path.splitext(PIECE)[1]), open(PIECE, "rb").read() + b"another build"
        s.guest("load", "slow", slow, "--watch")
        with open(slow, "wb") as f:
            for n in range(3):
                f.write(whole[len(whole) * n // 3:len(whole) * (n + 1) // 3])
                f.flush()
                time.sleep(2.5)  # as whoever writes it is held up on a busy PC, for longer than from one look to the next
        said = lambda: s.guest("notes", "slow")  # noqa: E731
        c.that("a library that is still being written is left be until it is whole", until(lambda: "new code is running" in said(), 5) and "TROUBLE" not in said(), said())
        s.guest("unload", "slow")
        s.stop()

        # ---- closed to it as the session starts ----
        let_go = kept_from_all(os.path.join(s.home, "held", "counter.held"))
        s.start()
        c.that("what cannot be read is said", until(lambda: "could not be read" in s.guest("notes", "counter"), 5), s.guest("notes", "counter"))
        time.sleep(17)
        let_go()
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
        no_library(bad)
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

        # ---- whoever reads what it prints goes away ----
        s.stop()
        os.remove(os.path.join(s.home, "door.json"))
        s.proc = subprocess.Popen([PROGRAM, "--home", s.home, "--headless", "--developer"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        until(lambda: os.path.exists(os.path.join(s.home, "door.json")), 20)
        s.proc.stdout.close()
        for n in range(3):
            s.guest("load", "nolib", bad)  # which is written down
        c.that("it goes on when nobody reads any more what it prints", s.proc.poll() is None and "session " in s.guest("status"), s.proc.poll())

        # ---- whom one holds and what one denied, when it cannot be read ----
        s.stop()
        beside = s.home + ".decisions.json"
        with open(beside, encoding="utf-8") as f:
            whole = f.read()
        with open(beside, "w", encoding="utf-8") as f:
            f.write(whole[:len(whole) // 2])
        c.that("a session that cannot read whom its person holds does not begin as if there were nobody", not s.start() and "says whom you hold" in s.read("said.txt"), s.read("said.txt")[-300:])
        with open(beside, "w", encoding="utf-8") as f:
            f.write(whole)
        s.start()

        # ---- one session a home, and no home of somebody else's ----
        r = subprocess.run([PROGRAM, "--home", s.home, "--headless"], capture_output=True, text=True, timeout=120)
        c.that("a second session in the same home is refused", r.returncode == 1 and "runs in" in r.stderr, r.stderr)
        s.stop()
        theirs = own.folder("theirs")
        with open(os.path.join(theirs, "thesis.txt"), "w") as f:
            f.write("mine")
        r = subprocess.run([PROGRAM, "--home", theirs, "--headless"], capture_output=True, text=True, timeout=120)
        c.that("a folder with something in it is no home", r.returncode == 1 and "is no session's home" in r.stderr
               and os.listdir(theirs) == ["thesis.txt"], r.stderr + str(os.listdir(theirs)))

        # ---- one home, however it is said ----
        s.write("guests.json", {"listen": s.port, "guests": [{"name": n, "credential": "secret-of-" + n, "person": n == "ada"} for n in ("ada", "grace")]})
        s.start()
        s.guest("hold", "grace", "a try")
        s.stop()
        ways = [s.home + os.sep, os.path.join(s.home, "libs", "..")]
        if not system.WINDOWS:
            os.symlink(s.home, s.home + "-link")
            ways.append(s.home + "-link")
        real, came = s.home, []
        for s.home in ways:
            s.start()
            came.append((s.home, s.guest("status", who="grace")))
            s.stop()
        s.home = real
        c.that("who is held stays held, however the home is said", all("you are held" in said for _, said in came), came)

        # ---- a home under any name ----
        u = Trial("kept", port=s.port, home=os.path.join(own.folder("kept"), "Zo\u00eb \u0141ukasz \u65e5\u672c", "session"))
        s = u
        c.that("a session starts in a home whose name has any letters", u.start(), u.read("said.txt"))
        u.guest("load", "counter", u.lib(PIECE, "counter.dll"))
        u.guest("do", "counter", "press:Space")
        c.that("and a piece runs there", until(lambda: count("counter") == "Count: 1"), u.guest("status"))
        u.stop()

        # ---- the port ----
        for listen, ok in ((int(s.port), True), ("70000", False), ("abc", False)):
            u.write("guests.json", {"listen": listen, "guests": [{"name": "ada", "credential": "secret-of-ada"}]})
            up = u.start()
            if ok:
                c.that("a port may be a number", up and ":%s" % s.port in u.read("door.json"), u.read("door.json"))
            else:
                c.that("a port that is none is said: %s" % listen, not up and "from 1 to 65535" in u.read("said.txt"),
                       u.read("said.txt")[-300:])
            u.stop()
    finally:
        s.stop()
    return c.done()


if __name__ == "__main__":
    raise SystemExit(main())
