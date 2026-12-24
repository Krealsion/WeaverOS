"""What the session does for its weaves (session/weaves.hpp), and that one weave cannot use what is
another's: a session of its own in a fresh home, headless, on a port of its own, with two of the same
weave (kit/checks/prober.cpp). One stands where it is told; the other tries to stand there too, to
take that stand-in away, to speak through it, and to say to its weave what only the session may. Run
it after changing session/stand_ins.cpp or session/weaves.hpp.
"""
CHECK = {"seconds": 20}

import json
import os
import subprocess
import sys
import time

from trial import GUEST, PROGRAM, REPO, Check, own, settled, until, where

sys.path.insert(0, os.path.join(REPO, "kit", "mcp"))
import agent  # noqa: E402 - the MCP's own client, for asking a role

PROBER = os.path.join(where.checks(), where.system.library("check-prober"))


def main():
    home = own.folder("stand-ins")
    with open(os.path.join(home, "guests.json"), "w") as f:
        json.dump({"listen": str(own.port()), "guests": [{"name": "check", "credential": "check"}]}, f)

    def guest(*args):
        r = subprocess.run([sys.executable, "-B", GUEST, "--home", home, "--as", "check", *args],
                           capture_output=True, text=True)
        return r.stdout + r.stderr

    def tries(who, what, at="", to=""):
        """The prober at `who` tries it; what the session has told that one since it was loaded."""
        settled(loom.connection(), "check.prober.Try", {"what": what, "as": at, "to": to}, who)
        return told(who)

    def told(who):
        return loom.call("check.prober.Try", {"what": "", "as": "", "to": ""}, who, timeout=10).fields

    c = Check()
    session = subprocess.Popen([PROGRAM, "--home", home, "--headless", "--developer"],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        until(lambda: os.path.exists(os.path.join(home, "door.json")) and "pid" in guest("status"), 15)
        said = guest("load-weave", "one", PROBER, "check.one")
        said += guest("load-weave", "two", PROBER, "check.two")
        c.that("two weaves are loaded", said.count("is loaded at") == 2, said)
        loom = agent.Loom(home, "check", credential="check")
        c.that("each is told that it begins, once", told("check.one")["begun"] == 1 and
               told("check.two")["begun"] == 1, told("check.one"))
        began, before = time.monotonic(), told("check.one")["seconds"]
        time.sleep(1)
        after = told("check.one")["seconds"]
        c.that("and that time goes by", 0.5 < after - before < time.monotonic() - began + 0.5, (before, after))

        kept = os.path.join(home, "held", "two.held")
        before = os.path.exists(kept)
        tries("check.two", "keep")
        c.that("asking to be kept, its own state is put down",
               not before and os.path.exists(kept), os.listdir(os.path.dirname(kept)))
        a1 = tries("check.one", "stand", "place.one")
        a2 = tries("check.two", "stand", "place.two")
        c.that("a weave stands where no one does", a1["stood"][-1:] == ["place.one: stands"]
               and a2["stood"][-1:] == ["place.two: stands"], (a1, a2))
        heard = told("check.one")["heard"]
        tries("check.two", "say", "place.two")
        c.that("what one says through its stand-in, the other's hears, and tells it",
               told("check.one")["heard"] == heard + 1, told("check.one"))

        got = tries("check.two", "stand", "place.one")
        c.that("it cannot stand where another stands", "held" in got["stood"][-1], got)
        tries("check.two", "leave", "place.one")
        tries("check.two", "say", "place.two")
        c.that("nor take the other's stand-in away", told("check.one")["heard"] == heard + 2,
               told("check.one"))
        mine = told("check.two")["heard"]
        tries("check.two", "say", "place.one")
        c.that("nor speak through it", told("check.two")["heard"] == mine
               and told("check.one")["heard"] == heard + 2, told("check.two"))
        tries("check.two", "heard", "place.one", "check.one")
        c.that("nor say to the other weave what a stand-in heard",
               told("check.one")["heard"] == heard + 2, told("check.one"))
        tries("check.two", "begins", home, "check.one")
        c.that("nor tell it that it begins", told("check.one")["begun"] == 1, told("check.one"))
        before = told("check.one")["seconds"]
        tries("check.two", "beat")
        c.that("nor that time went by", told("check.one")["seconds"] < before + 100,
               told("check.one"))

        guest("unload-weave", "two")
        said = guest("load-weave", "three", PROBER, "place.two")
        c.that("its stand-ins go with it: their roles are free", "is loaded at" in said, said)
        c.that("and the other goes on", tries("check.one", "stand", "place.four")["stood"][-1:] ==
               ["place.four: stands"], told("check.one"))
    finally:
        session.kill()
        session.wait()
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
