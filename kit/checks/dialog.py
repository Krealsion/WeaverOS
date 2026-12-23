"""dialog: the session's own dialog, the real one, on a desktop that is not shown (apart.py). Enter, which
the person may have been pressing for something else as it came up, decides nothing; its buttons decide what
they say. For session/asker.cpp and approvals.cpp.

    python kit/checks/dialog.py [--port 7707]
"""
import argparse
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
from trial import PIECE, PROGRAM, until  # noqa: E402

import apart  # noqa: E402
import root  # noqa: E402
import guest  # noqa: E402

CLICK = 0x0400 + 102  # TDM_CLICK_BUTTON
ALLOW, DENY = 101, 103  # approvals.hpp


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--port", default="7707")
    a = p.parse_args()
    c, desk = trial.Check(), apart.Desktop("weaveros-dialog-%d" % os.getpid())
    s = trial.Trial(a.port, "dialog", guests=("joshua", "ada"))
    s.write("guests.json", {"listen": a.port, "guests": [{"name": "joshua", "credential": "secret-of-joshua", "person": True},
                                                         {"name": "ada", "credential": "secret-of-ada"}]})
    process, pid, _ = desk.start([PROGRAM, "--home", s.home, "--headless", "--root-level", "medium"], out=os.path.join(s.home, "said.txt"))

    def dialog():
        """The dialog that is up, or nothing."""
        found = desk.there.submit(lambda: [w[0] for w in desk.windows(pid) if w[1] == "The living session asks you" and w[2]]).result()
        return found[0] if found else None

    def post(what, w, l=0):
        d = dialog()
        desk.there.submit(lambda: apart.u.PostMessageW(d, what, w, l)).result()

    def asks():
        return until(lambda: dialog() is not None, 10)

    try:
        c.that("the session is up", until(lambda: os.path.exists(os.path.join(s.home, "door.json")), 20), s.read("said.txt"))
        s.guest("load", "counter", s.lib(PIECE, "check-piece.dll"))
        c.that("a load brings the dialog up", asks())
        post(0x100, 0x0D, 1 | 0x1C << 16)
        c.that("Enter closes it", until(lambda: dialog() is None))
        c.that("and decides nothing: neither allowed nor denied", not s.rules() and "put off" in s.guest("approvals", "list"), (s.rules(), s.guest("approvals", "list")))
        s.guest("load", "counter", os.path.join(s.home, "libs", "check-piece.dll"))
        c.that("its next load asks again", asks())
        post(CLICK, DENY)
        c.that("Deny denies", until(lambda: s.rules().get("counter", {}).get("may_run") is False), s.rules())
        lift = [s.guest("lift", "counter", who=w) for w in ("ada", "joshua")]
        c.that("nobody takes that back by asking for it: it is root's", all("refused: lifting is root's" in x for x in lift) and dialog() is None and s.rules()["counter"]["may_run"] is False, lift)
        # Decided as root while the dialog asks the same: the dialog goes, and has decided nothing.
        s.guest("load", "second", s.lib(PIECE, "second.dll"))
        asks()
        w = root.Window(guest.come_in("joshua", s.home).call("living.OpenRoot", {}, role="living.desk", timeout=10)["pipe"])
        w.until(lambda: w.letters)
        said = w.do("allow second", "is loaded")
        c.that("what root allows runs", "is loaded" in said and s.runs("second"), said)
        c.that("and the dialog that asked the same goes by itself", until(lambda: dialog() is None, 4))
        w.close()
        s.guest("load", "third", s.lib(PIECE, "third.dll"))
        asks()
        post(CLICK, ALLOW)
        c.that("the dialog's first button allows", until(lambda: s.runs("third")), s.guest("status"))
    finally:
        s.guest("shutdown", "the check is done with this run", who="joshua")
        if apart.k.WaitForSingleObject(apart.W.HANDLE(process), 10000) != 0:
            apart.k.TerminateProcess(apart.W.HANDLE(process), 0)
            apart.k.WaitForSingleObject(apart.W.HANDLE(process), 5000)
        desk.close()
        shutil.rmtree(s.home, ignore_errors=True)
        if os.path.exists(s.home + ".decisions.json"):
            os.remove(s.home + ".decisions.json")
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
