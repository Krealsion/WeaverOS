"""The session with nothing in it, tried end to end: started headless in a fresh home, on a port
of its own, with no guests file and no weave or piece loaded. It says how a guest is added; with
one added as it says, it answers `status`, the mail, the lock and `approvals list`, and ends when it
is asked. Run it after changing what the session holds or how it starts:

    python kit/checks/minimal.py [--program <living-session>]
                                 [--port 7796]

It prints each check and ends with how many held; the exit code is 0 only when all did. The home
is made under %TEMP% and left there for a look afterwards.
"""
import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
GUEST = os.path.join(REPO, "kit", "guest", "guest.py")
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(REPO, "kit"))
import where  # noqa: E402
LOCK = os.path.join(REPO, "kit", "lock.py")


class Check:
    def __init__(self):
        self.held = self.failed = 0

    def that(self, what, ok, seen=""):
        words = what if ok else "%s   (saw: %s)" % (what, str(seen).strip())
        print(("held    " if ok else "FAILED  ") + words, flush=True)
        if ok:
            self.held += 1
        else:
            self.failed += 1


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--program",
                   default=os.path.join(where.built(), where.SESSION))
    p.add_argument("--port", default="7796")
    a = p.parse_args()
    home = tempfile.mkdtemp(prefix="weaveros-minimal-check-")
    c = Check()
    print("home: " + home)

    def guest(*args, tool=GUEST):
        r = subprocess.run([sys.executable, "-B", tool, "--home", home, "--as", "someone", *args],
                           capture_output=True, text=True)
        return r.returncode, r.stdout + r.stderr

    def start(*more):
        """A start, and the door it wrote for this process; none when it ended first."""
        s = subprocess.Popen([os.path.abspath(a.program), "--home", home, "--headless", *more],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(60):
            time.sleep(0.25)
            try:
                with open(os.path.join(home, "door.json"), encoding="utf-8") as f:
                    if json.load(f)["pid"] == str(s.pid) or s.poll() is not None:
                        break
            except (OSError, ValueError, KeyError):
                if s.poll() is not None:
                    break
        return s

    if not where.system.WINDOWS:
        os.chmod(home, 0o755)
    session = start("--listen", a.port)
    try:
        c.that("with no guests file, it starts", session.poll() is None, session.poll())
        with open(os.path.join(home, "guests.json"), encoding="utf-8") as f:
            guests = json.load(f)
        c.that("it writes one that names no guest", guests["guests"] == [], guests)
        with open(os.path.join(home, "session.log"), encoding="utf-8") as f:
            log = f.read()
        c.that("the file, and the log, say how to add one",
               "credential" in guests.get("how", "") and guests["how"] in log, guests)
        code, said = guest("--credential", "guessed", "status")
        c.that("until then no one comes in", code == 3 and "knows no guest" in said, said)
        if not where.system.WINDOWS:  # where a file is made for everybody to read, and a folder says nothing of it
            open_ones = [f for f in [home] + [os.path.join(at, n) for at, a, b in os.walk(home) for n in a + b] if os.stat(f).st_mode & 0o077 and
                         not where.system.is_library(f)]  # a copy of what was built is as open as that was, in a folder that is not
            c.that("no other account can read what it makes, nor its home, which was open", not open_ones, open_ones)
    finally:
        session.kill()
        session.wait()

    # As the file says: its example, its two words filled in.
    row = json.loads(re.search(r"\{.*\}", guests.get("how", "{}")).group(0)
                     .replace("<its name>", "someone"))
    guests["guests"] = [row]
    with open(os.path.join(home, "guests.json"), "w", encoding="utf-8") as f:
        json.dump(guests, f)
    os.remove(os.path.join(home, "door.json"))
    session = start()
    try:
        code, said = guest("status")
        c.that("a guest added as it says comes in, and hears its status",
               code == 0 and "guests connected: someone" in said, said)
        c.that("nothing is loaded", len(said.strip().splitlines()) == 2, said)
        code, said = guest("post", "someone,other", "a letter")
        c.that("the mail keeps a letter", code == 0 and "letter 1 kept" in said, said)
        code, said = guest("mail")
        c.that("and hands it over", code == 0 and "a letter" in said, said)
        code, said = guest("take", "--why", "the check", tool=LOCK)
        c.that("the lock is taken", code == 0, said)
        with open(os.path.join(home, "lock.log"), encoding="utf-8") as f:
            log = f.read()
        c.that("from the session itself", "someone" in log, log)
        code, said = guest("release", tool=LOCK)
        c.that("and given back", code == 0, said)
        code, said = guest("approvals", "list")
        c.that("the approvals are listed", code == 0 and said.strip(), said)
        second = tempfile.mkdtemp(prefix="weaveros-minimal-check-")
        r = subprocess.run([os.path.abspath(a.program), "--home", second, "--headless", "--listen", a.port],
                           capture_output=True, text=True, timeout=20)
        c.that("another session on the same port is refused, and told who has it", r.returncode == 1 and
               "%d listens there already" % session.pid in r.stderr, r.stdout + r.stderr)
        code, said = guest("status")
        c.that("and this one goes on", code == 0, said)
        code, said = guest("shutdown", "the check is done")
        c.that("it ends when it is asked", code == 0 and session.wait(timeout=15) == 0, said)
    finally:
        if session.poll() is None:
            session.kill()
            session.wait()
    print("%d of %d held" % (c.held, c.held + c.failed))
    return 0 if c.failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
