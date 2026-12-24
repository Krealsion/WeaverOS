"""The session's lock, `living.lock`, tried end to end through `kit/lock.py`: a session of its own
in a fresh home, headless, on a port of its own, two guests. Run it after changing session/turns.cpp
or kit/lock.py.
"""
CHECK = {"seconds": 150}

import json
import os
import subprocess
import sys
import time

from trial import PROGRAM, REPO, Check, client, own, until

LOCK = os.path.join(REPO, "kit", "lock.py")


def main():
    home = own.folder("lock")
    with open(os.path.join(home, "guests.json"), "w") as f:
        json.dump({"listen": str(own.port()), "guests": [{"name": "ada", "credential": "k"}, {"name": "grace", "credential": "g"}]}, f)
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

    # With no session up: the file alone, as it always was.
    code, said = lock("take", "--as", "ada", "--why", "before the session")
    check.that("with the session down, the lock is the file's", code == 0 and "taken" in said and
               (kept() or {}).get("by") is None, said)
    lock("release", "--as", "ada")

    session = subprocess.Popen([PROGRAM, "--home", home, "--headless"],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        until(lambda: os.path.exists(os.path.join(home, "door.json")), 15)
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
        freed = until(lambda: kept() is None and "time ran out" in log(), 75)  # the lock goes first, and then it is written down
        check.that("and frees itself when its time runs out, said as a give",
                   freed and "grace gave it back after" in log() and "time ran out" in log(), log())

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
        freed = until(lambda: kept() is None and "connection went" in log(), 25)  # the lock goes first, and then it is written down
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
        session.wait(60)
    return check.done()


if __name__ == "__main__":
    sys.exit(main())
