"""A new core put into a running session: a session of its own in a fresh home, headless, on a port of
its own, with a piece and a weave that have counted. Given a new core, each comes back in the same
process with what it kept; given one that cannot be loaded, the core before is back, and so are they.
Run it after changing session/main.cpp, core.cpp or how the session ends:

    python kit/checks/new_core.py [--program <living-session>] [--port 7792]

It prints each check and ends with how many held; the exit code is 0 only when all did. The home
is made under %TEMP% and left there for a look afterwards.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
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

sys.path.insert(0, os.path.join(REPO, "kit", "mcp"))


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


def build_of(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()[:32]


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--program", default=os.path.join(where.built(), where.SESSION))
    p.add_argument("--port", default="7792")
    a = p.parse_args()
    home = tempfile.mkdtemp(prefix="weaveros-new-core-check-")
    with open(os.path.join(home, "guests.json"), "w") as f:
        json.dump({"listen": a.port, "guests": [{"name": "check", "credential": "check"}]}, f)

    def guest(*args):
        r = subprocess.run([sys.executable, "-B", GUEST, "--home", home, "--as", "check", *args],
                           capture_output=True, text=True)
        return r.stdout + r.stderr

    def until(test, seconds=20):
        end = time.monotonic() + seconds
        while time.monotonic() < end and not test():
            time.sleep(0.25)
        return test()

    def since():
        """When the core that runs began, and the process it runs in."""
        said = guest("status")
        m = re.search(r"pid (\d+).*running since ([-0-9: ]+)", said)
        return (m.group(1), m.group(2)) if m else ("", "")

    import agent  # the MCP's own client, for asking a role

    def tally():
        loom = agent.Loom(home, "check", credential="check")
        try:
            return loom.call("Tell", {"by": 0}, "check.tally", timeout=10).fields.get("n")
        finally:
            loom.close()

    c = Check()
    print("home: " + home)
    session = subprocess.Popen([a.program, "--home", home, "--headless", "--developer"],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        until(lambda: since()[0])
        said = guest("load", "counter", os.path.join(where.checks(), where.system.library("check-piece")))
        said += guest("load-weave", "tally", os.path.join(where.checks(), where.system.library("check-weave")), "check.tally")
        c.that("a piece and a weave are loaded", said.count("is loaded") == 2, said)
        guest("do", "counter", "click:Count one more", "press:Space")
        loom = agent.Loom(home, "check", credential="check")
        loom.call("Tell", {"by": 7}, "check.tally", timeout=10)
        loom.close()
        c.that("they have counted", "Count: 2" in guest("read", "counter") and tally() == 7,
               guest("read", "counter"))

        first = since()
        time.sleep(1.1)  # the clock its start is told by has whole seconds
        core = os.path.join(home, "a new core.dll")
        shutil.copyfile(os.path.join(os.path.dirname(a.program), where.CORE), core)
        said = guest("hand-over", core, "the check asks for a new core")
        c.that("a new core takes over, in the same process",
               until(lambda: since()[1] not in ("", first[1])) and since()[0] == first[0],
               said + str((first, since())))
        c.that("and the status names it, by its build", where.system.library("core-%s") % build_of(core) in guest("status"), guest("status"))
        c.that("the piece is back with what it kept", until(lambda: "Count: 2" in guest("read", "counter")),
               guest("read", "counter"))
        c.that("and so is the weave", tally() == 7, tally())

        second = since()
        time.sleep(1.1)
        bad = os.path.join(home, "no core.dll")
        with open(bad, "wb") as f:
            f.write(b"this is no library")
        said = guest("hand-over", bad, "the check asks for what is no core")
        c.that("what is no core is refused, and nothing is taken down for it", "is no session core" in said and since() == second, said)
        with open(bad, "wb") as f:
            f.write(b"MZ, and living_core_run is all there is of it")
        said = guest("hand-over", bad, "the check asks for one that cannot be loaded")
        c.that("one that cannot be loaded gives way to the core before, in the same process",
               until(lambda: since()[1] not in ("", second[1])) and since()[0] == first[0]
               and where.system.library("core-%s") % build_of(core) in guest("status"), said + guest("status"))
        c.that("with the piece and the weave as they were",
               until(lambda: "Count: 2" in guest("read", "counter")) and tally() == 7,
               guest("read", "counter"))
        said = guest("shutdown", "the check is done")
        c.that("it ends when it is asked", session.wait(timeout=15) == 0, said)
    finally:
        if session.poll() is None:
            session.kill()
            session.wait()
    print("%d of %d held" % (c.held, c.held + c.failed))
    return 0 if c.failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
