"""The session's lock, `living.lock`, tried end to end through `kit/lock.py`: a session of its own
in a fresh home, headless, on a port of its own, two guests. Run it after changing session/turns.cpp
or kit/lock.py:

    python kit/checks/lock.py [--program build/session/Release/living-session.exe] [--port 7797]

It prints each check and ends with how many held; the exit code is 0 only when all did. The home
is made under %TEMP% and left there for a look afterwards.
"""
import argparse
import json
import os
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
LOCK = os.path.join(REPO, "kit", "lock.py")
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(REPO, "kit"))
import where  # noqa: E402

where.use_loom_client()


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
                   default=os.path.join(where.built(), "living-session.exe"))
    p.add_argument("--port", default="7797")
    a = p.parse_args()
    home = tempfile.mkdtemp(prefix="weaveros-lock-check-")
    with open(os.path.join(home, "guests.json"), "w") as f:
        json.dump({"listen": a.port, "guests": [{"name": "ada", "credential": "k"},
                                                 {"name": "grace", "credential": "g"}]}, f)
    check = Check()

    def lock(*args):
        p = subprocess.run([sys.executable, "-B", LOCK] + list(args) + ["--home", home],
                           capture_output=True, text=True)
        return p.returncode, (p.stdout + p.stderr).strip()

    def kept():
        try:
            with open(os.path.join(home, "lock.json"), encoding="utf-8") as f:
                return json.load(f)
        except (OSError, ValueError):
            return None

    def log():
        try:
            with open(os.path.join(home, "lock.log"), encoding="utf-8") as f:
                return f.read()
        except OSError:
            return ""

    def wait_for(test, seconds):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if test():
                return True
            time.sleep(0.5)
        return test()

    # With no session up: the file alone, as it always was.
    code, said = lock("take", "--as", "ada", "--why", "before the session")
    check.that("with the session down, the lock is the file's", code == 0 and "taken" in said and
               (kept() or {}).get("by") is None, said)
    lock("release", "--as", "ada")

    session = subprocess.Popen([a.program, "--home", home, "--headless"],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        wait_for(lambda: os.path.exists(os.path.join(home, "door.json")), 20)
        time.sleep(1)
        code, said = lock("take", "--as", "ada", "--why", "a merge")
        check.that("taken by the session for the guest that asked",
                   code == 0 and "taken: ada, a merge" in said and
                   (kept() or {}).get("by") == "living.lock", said)
        check.that("kept in lock.json and written down in lock.log in lock.py's words",
                   (kept() or {}).get("who") == "ada" and "ada took it: a merge" in log(), log())
        code, said = lock("take", "--as", "grace", "--why", "a load")
        check.that("another is told who holds it", code == 1 and "held by ada" in said, said)
        code, said = lock("release", "--as", "grace")
        check.that("and cannot give it back", code == 1 and "not yours" in said and
                   (kept() or {}).get("who") == "ada", said)
        code, said = lock("show")
        check.that("show says who and why", "held by ada" in said and "a merge" in said, said)
        code, said = lock("take", "--as", "ada", "--why", "again", "--minutes", "40")
        check.that("taken again by its holder, its time starts again",
                   code == 0 and "you hold it already" in said, said)
        code, said = lock("release", "--as", "ada")
        check.that("its holder gives it back", code == 0 and "given back" in said and
                   kept() is None and "ada gave it back after" in log(), said)

        code, said = lock("take", "--as", "grace", "--why", "a short one", "--minutes", "1")
        check.that("a lock for a minute is taken", code == 0, said)
        freed = wait_for(lambda: kept() is None, 75)
        check.that("and frees itself when its time runs out, said as a give",
                   freed and "grace gave it back after" in log() and "time ran out" in log(), log())

        from loom_session import client
        endpoint = json.load(open(os.path.join(home, "door.json")))["listen"]
        c = client.Connection(endpoint, "g", claimed="grace+compat")
        a = c.call("living.lock.Take", {"why": "while here", "minutes": 0,
                                        "while_connected": True, "take_over": False, "tag": 3},
                   role="living.lock", timeout=10)
        check.that("taken while connected, answered to the asker",
                   a["ok"] and a["who"] == "grace" and a["tag"] == 3, a.fields)
        time.sleep(17)
        check.that("held while its holder is connected", (kept() or {}).get("who") == "grace",
                   kept())
        c.close()
        freed = wait_for(lambda: kept() is None, 25)
        check.that("and freed once its holder's connection has gone",
                   freed and "connection went" in log(), log()[-300:])

        # A lock taken by the file alone (as while the session was down), 31 minutes old.
        with open(os.path.join(home, "lock.json"), "w", encoding="utf-8") as f:
            then = time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(time.time() - 31 * 60))
            json.dump({"who": "grace", "since": then, "why": "left behind"}, f)
        code, said = lock("take", "--as", "ada", "--why", "after it")
        check.that("a file's lock is held as before", code == 1 and "stale" in said, said)
        code, said = lock("take", "--as", "ada", "--why", "after it", "--take-over")
        check.that("and a stale one taken over, written so", code == 0 and
                   "took over the stale lock of grace" in log(), said)
        lock("release", "--as", "ada")
    finally:
        session.terminate()
        session.wait(15)
    print("%d of %d held  (home: %s)" % (check.held, check.held + check.failed, home))
    return 1 if check.failed else 0


if __name__ == "__main__":
    sys.exit(main())
