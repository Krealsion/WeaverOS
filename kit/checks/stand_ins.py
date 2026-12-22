"""What the session does for its weaves (session/weaves.hpp), and that one weave cannot use what is
another's: a session of its own in a fresh home, headless, on a port of its own, with two of the same
weave (kit/checks/prober.cpp). One stands where it is told; the other tries to stand there too, to
take that stand-in away, to speak through it, and to say to its weave what only the session may. Run
it after changing session/stand_ins.cpp or session/weaves.hpp:

    python kit/checks/stand_ins.py [--program build/session/Release/living-session.exe]
                                   [--prober <check-prober.dll>] [--port 7793]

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


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--program", default=os.path.join(where.built(), "living-session.exe"))
    p.add_argument("--prober", default=os.path.join(where.checks(), "check-prober.dll"))
    p.add_argument("--port", default="7793")
    a = p.parse_args()
    home = tempfile.mkdtemp(prefix="weaveros-stand-ins-check-")
    with open(os.path.join(home, "guests.json"), "w") as f:
        json.dump({"listen": a.port, "guests": [{"name": "check", "credential": "check"}]}, f)

    def guest(*args):
        r = subprocess.run([sys.executable, "-B", GUEST, "--home", home, "--as", "check", *args],
                           capture_output=True, text=True)
        return r.stdout + r.stderr

    import agent  # the MCP's own client, for asking a role

    def tries(who, what, at="", to=""):
        """The prober at `who` tries it; what the session has told that one since it was loaded."""
        loom.call("check.prober.Try", {"what": what, "as": at, "to": to}, who, timeout=10)
        time.sleep(0.4)
        return told(who)

    def told(who):
        return loom.call("check.prober.Try", {"what": "", "as": "", "to": ""}, who, timeout=10).fields

    c = Check()
    print("home: " + home)
    session = subprocess.Popen([a.program, "--home", home, "--headless", "--developer"],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        for _ in range(60):
            time.sleep(0.25)
            if os.path.exists(os.path.join(home, "door.json")) and "pid" in guest("status"):
                break
        said = guest("load-weave", "one", a.prober, "check.one")
        said += guest("load-weave", "two", a.prober, "check.two")
        c.that("two weaves are loaded", said.count("is loaded at") == 2, said)
        loom = agent.Loom(home, "check", credential="check")
        c.that("each is told that it begins, once", told("check.one")["begun"] == 1 and
               told("check.two")["begun"] == 1, told("check.one"))
        before = told("check.one")["seconds"]
        time.sleep(1)
        c.that("and that time goes by", 0.5 < told("check.one")["seconds"] - before < 3,
               told("check.one"))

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
        said = guest("load-weave", "three", a.prober, "place.two")
        c.that("its stand-ins go with it: their roles are free", "is loaded at" in said, said)
        c.that("and the other goes on", tries("check.one", "stand", "place.four")["stood"][-1:] ==
               ["place.four: stands"], told("check.one"))
    finally:
        session.kill()
        session.wait()
    print("%d of %d held" % (c.held, c.held + c.failed))
    return 0 if c.failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
