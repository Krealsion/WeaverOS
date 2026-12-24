"""named: whatever way a weave brings the session down, it is named, and the session comes back without waiting for
anybody. The session's launcher writes its library down as the process goes (session/launch_windows.cpp,
session/launch_linux.cpp), and the next start reads it.
"""
CHECK = {"seconds": 40}

import os
import sys

from trial import REPO, Check, Trial, own, system, until, where

sys.path.insert(0, os.path.join(REPO, "kit", "mcp"))
import agent  # noqa: E402 - the MCP's own client, for telling a role

FAULTY = os.path.join(where.checks(), system.library("check-faulty"))
WAYS = ((1, "a write to nowhere"), (2, "a call to nowhere"), (3, "a write to nowhere by the C library, which it asked"),
        (4, "a stack that is used up"), (5, "an abort"), (6, "an exception on a thread of its own that nobody catches"),
        (8, "std::terminate"))
if system.WINDOWS:  # on Linux the one on a thread has no room to be named in, and the C library ends nothing so
    WAYS += ((7, "a stack that is used up on a thread of its own"), (9, "an argument that the C library refuses"),
             (10, "an end past every handler, asked of Windows by itself"), (11, "a heap that Windows finds broken"))
#: What Windows ends without a word to anything in the process: nobody is named there.
UNNAMED = (10, 11)


def again(c, s):
    """A second time within the hour, and it is left out, so that the session stays up; and one that ended as it was asked to blames nobody."""
    tell(s, 5)
    s.start()
    c.that("the second time it is left out, and the session goes on without it", not s.runs("faulty") and "twice within an hour" in s.guest("status"), s.guest("status"))
    with open(os.path.join(s.home, "crashed"), "w") as f:
        f.write(os.path.join(s.home, "running", system.library("weave-faulty-1")))
    s.stop()
    c.that("a name from before is not there after an end that was asked for", not os.path.exists(os.path.join(s.home, "crashed")))


def tell(s, way):
    loom = agent.Loom(s.home, "ada", credential="secret-of-ada")
    try:
        loom.call("Tell", {"by": way}, "check.faulty", timeout=2)
    except Exception:  # noqa: BLE001 - it goes down as it is asked
        pass
    until(lambda: s.proc.poll() is not None, 20)


def small(c, port):
    """What is kept back of a stack for the naming is not taken from a thread that has little: a graphics driver starts such, and uses them up."""
    s = Trial("named", port=port)
    try:
        s.start()
        s.guest("load-weave", "faulty", s.lib(FAULTY, system.library("faulty")), "check.faulty")
        try:
            agent.Loom(s.home, "ada", credential="secret-of-ada").call("Tell", {"by": 12}, "check.faulty", timeout=2)
        except Exception:  # noqa: BLE001 - whether it went down is what is looked at
            pass
        try:
            goes_on = s.runs("faulty")  # what is asked after it is answered after it
        except Exception:  # noqa: BLE001
            goes_on = False
        c.that("a thread with a small stack may use most of it, and the session goes on", goes_on, s.proc.poll())
    finally:
        s.stop()
        if s.proc.poll() is None:
            s.kill()


def main():
    port = own.port()
    c = Check()
    if system.WINDOWS:
        small(c, port)
    for way, what in WAYS:
        s = Trial("named", port=port)
        try:
            s.start()
            s.guest("load-weave", "faulty", s.lib(FAULTY, system.library("faulty")), "check.faulty")
            if way == 1:
                c.that("nobody is blamed for being loaded", until(lambda: s.runs("faulty"), 5) and not os.path.exists(os.path.join(s.home, "crashed")))
            tell(s, way)
            c.that("%s ends the session" % what, s.proc.poll() not in (None, 0), s.proc.poll())
            s.start()
            said = s.guest("notes", "faulty")
            if way in UNNAMED:
                c.that("(nobody is named for that)", "it brought the session down" not in said, said)
            else:
                c.that("and the weave that did it is named at the next start", "it brought the session down" in said, said)
            c.that("where it is back, this once", until(lambda: s.runs("faulty"), 5), s.guest("status"))
            if way == 5:
                again(c, s)
        finally:
            s.stop()
            if s.proc.poll() is None:
                s.kill()
    return c.done()


if __name__ == "__main__":
    raise SystemExit(main())
