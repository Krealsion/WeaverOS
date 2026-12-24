"""named: whatever way a weave brings the session down, it is named, and the session comes back without waiting for
anybody. The session's launcher writes its library down as the process goes (session/launch_windows.cpp,
session/launch_linux.cpp), and the next start reads it.

    python kit/checks/named.py [--port 7785]

It prints each check and ends with how many held; the exit code is 0 only when all did.
"""
import argparse
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from trial import REPO, Check, Trial, system, until, where  # noqa: E402

sys.path.insert(0, os.path.join(REPO, "kit", "mcp"))
import agent  # noqa: E402 - the MCP's own client, for telling a role

FAULTY = os.path.join(where.checks(), system.library("check-faulty"))
WAYS = ((1, "a write to nowhere"), (2, "a call to nowhere"), (3, "a write to nowhere by the C library, which it asked"),
        (4, "a stack that is used up"), (5, "an abort"), (6, "an exception on a thread of its own that nobody catches"))
#: What Windows ends without asking the launcher's handler: nobody is named there.
UNNAMED = (4, 5, 6) if system.WINDOWS else ()


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--port", default="7785")
    a = p.parse_args()
    c = Check()
    for way, what in WAYS:
        s = Trial(a.port, "named")
        try:
            s.start()
            s.guest("load-weave", "faulty", s.lib(FAULTY, system.library("faulty")), "check.faulty")
            loom = agent.Loom(s.home, "ada", credential="secret-of-ada")
            try:
                loom.call("Tell", {"by": way}, "check.faulty", timeout=2)
            except Exception:  # noqa: BLE001 - it goes down as it is asked
                pass
            try:
                s.proc.wait(20)
            except subprocess.TimeoutExpired:
                pass
            c.that("%s ends the session" % what, s.proc.poll() not in (None, 0), s.proc.poll())
            s.start()
            said = s.guest("notes", "faulty")
            if way in UNNAMED:
                c.that("(Windows names nobody for that: its handler is not asked)", "it brought the session down" not in said, said)
            else:
                c.that("and the weave that did it is named at the next start", "it brought the session down" in said, said)
            c.that("where it is back, this once", until(lambda: s.runs("faulty"), 5), s.guest("status"))
        finally:
            s.stop()
            if s.proc.poll() is None:
                s.kill()
    return c.done()


if __name__ == "__main__":
    raise SystemExit(main())
