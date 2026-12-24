"""A new core put into a running session: a session of its own in a fresh home, headless, on a port of
its own, with a piece and a weave that have counted. Given a new core, each comes back in the same
process with what it kept; given one that cannot be loaded, the core before is back, and so are they.
Run it after changing session/main.cpp, core.cpp or how the session ends.
"""
CHECK = {"seconds": 30}

import json
import os
import re
import shutil
import subprocess
import sys
import time

from trial import GUEST, PIECE, PROGRAM, REPO, WEAVE, Check, build_of, own, until, where

sys.path.insert(0, os.path.join(REPO, "kit", "mcp"))
import agent  # noqa: E402 - the MCP's own client, for asking a role


def main():
    home = own.folder("new-core")
    with open(os.path.join(home, "guests.json"), "w") as f:
        json.dump({"listen": str(own.port()), "guests": [{"name": "check", "credential": "check"}]}, f)

    def guest(*args):
        r = subprocess.run([sys.executable, "-B", GUEST, "--home", home, "--as", "check", *args],
                           capture_output=True, text=True)
        return r.stdout + r.stderr

    def since():
        """When the core that runs began, and the process it runs in."""
        said = guest("status")
        m = re.search(r"pid (\d+).*running since ([-0-9: ]+)", said)
        return (m.group(1), m.group(2)) if m else ("", "")

    def tally():
        loom = agent.Loom(home, "check", credential="check")
        try:
            return loom.call("Tell", {"by": 0}, "check.tally", timeout=10).fields.get("n")
        finally:
            loom.close()

    c = Check()
    session = subprocess.Popen([PROGRAM, "--home", home, "--headless", "--developer"],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        until(lambda: since()[0])
        said = guest("load", "counter", PIECE)
        said += guest("load-weave", "tally", WEAVE, "check.tally")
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
        shutil.copyfile(os.path.join(os.path.dirname(PROGRAM), where.CORE), core)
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
        c.that("it ends when it is asked", session.wait(timeout=60) == 0, said)
    finally:
        if session.poll() is None:
            session.kill()
            session.wait()
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
