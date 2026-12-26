"""dialog: the session's own dialog, the real one, on a desktop that is not shown (apart.py). Enter, which
the person may have been pressing for something else as it came up, decides nothing; its buttons decide what
they say, on the page of few words that a friend sees first and on the whole of it. For session/asker.cpp, approvals.cpp,
first_look.cpp and dialog_windows.cpp.
"""
CHECK = {"seconds": 45, "needs": ["windows"]}

import ctypes
import os
import shutil
import sys
import time

import trial
from trial import PIECE, PROGRAM, until

import apart
import apps
import root
import guest

CLICK = 0x0400 + 102  # TDM_CLICK_BUTTON
ALLOW, REBUILDS, DENY, NO = 101, 102, 103, 111  # approvals.hpp


class Focus(ctypes.Structure):  # GUITHREADINFO
    _fields_ = [("size", ctypes.c_uint32), ("flags", ctypes.c_uint32), ("active", ctypes.c_void_p), ("focus", ctypes.c_void_p), ("rest", ctypes.c_void_p * 4), ("caret", ctypes.c_long * 4)]


def main():
    c, desk = trial.Check(), apart.Desktop("weaveros-dialog-%d" % os.getpid())
    s = trial.Trial("dialog", guests=("joshua", "ada"))
    s.write("guests.json", {"listen": s.port, "guests": [{"name": "joshua", "credential": "secret-of-joshua", "person": True}, {"name": "ada", "credential": "secret-of-ada"}]})
    process, pid, _ = desk.start([PROGRAM, "--home", s.home, "--headless", "--root-level", "medium"], out=os.path.join(s.home, "said.txt"))

    def dialog():
        """The dialog that is up, or nothing."""
        found = desk.there.submit(lambda: [w[0] for w in desk.windows(pid) if w[1] == "WeaverOS asks you" and w[2]]).result()
        return found[0] if found else None

    def post(what, w, l=0):
        d = dialog()
        desk.there.submit(lambda: apart.u.PostMessageW(d, what, w, l)).result()

    def asks():
        """It is up, and has been for long enough to be read: before that it takes no yes and no no."""
        return until(lambda: dialog() is not None, 10) and time.sleep(0.9) is None

    def turn():
        """To `More about it` or `Less`, as somebody does who has no mouse: from Cancel to the link beside it, and a space."""
        def key(k):
            now = Focus(size=ctypes.sizeof(Focus))
            apart.u.GetGUIThreadInfo(apart.u.GetWindowThreadProcessId(apart.W.HWND(dialog_now), None), ctypes.byref(now))
            for what, how in ((0x100, 1), (0x101, 0xC0000001)):
                apart.u.PostMessageW(apart.W.HWND(now.focus), what, k, how)
        dialog_now, before = dialog(), high()
        for k in (0x09, 0x20):
            desk.there.submit(lambda: key(k)).result()
            time.sleep(0.15)
        return until(lambda: high() != before, 3, every=0.02)

    def high():
        """How high it is: the whole of a question is a good deal higher than its first look."""
        r = [w[3] for w in desk.there.submit(lambda: desk.windows(pid)).result() if w[0] == dialog()]
        return r[0][3] - r[0][1] if r else 0

    def take(name, version="1.0", who="joshua"):
        return s.guest("take", apps.make(os.path.join(s.home, "zips"), version, name=name, kind="native"), who=who)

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
        until(lambda: dialog() is not None, 10, every=0.01)
        post(CLICK, ALLOW), post(CLICK, DENY)
        time.sleep(0.4)
        c.that("a press that was on its way as it came up is no answer", dialog() is not None and "third" not in s.rules() and not s.runs("third"), (s.rules(), s.guest("status")))
        asks()
        post(CLICK, ALLOW)
        c.that("the dialog's first button allows", until(lambda: s.runs("third")), s.guest("status"))

        # ---- the few words that a friend sees first ----
        take("garden")
        c.that("what a person puts in brings it up", asks())
        for other in (REBUILDS, DENY, 7):
            post(CLICK, other)
        time.sleep(0.5)
        c.that("a button that does not stand on its first page does nothing", dialog() is not None and "garden" not in s.rules(), s.rules())
        post(0x100, 0x0D, 1 | 0x1C << 16)
        c.that("Enter decides nothing there either", until(lambda: dialog() is None) and "garden" not in s.rules() and "put off" in s.guest("approvals", "list"), s.guest("approvals", "list"))
        s.guest("launch", "garden", who="joshua")
        asks()
        c.that("More about it turns the page, by the keyboard too", turn() and "garden" not in s.rules(), (high(), s.rules()))
        post(CLICK, ALLOW)
        time.sleep(0.3)
        c.that("a click in the moment it turns, which was meant for what stood there, is not taken", dialog() is not None and "garden" not in s.rules(), s.rules())
        c.that("and Less turns it back", turn(), high())
        time.sleep(0.8)
        post(CLICK, NO)
        said = until(lambda: "no, for now, and asked again when a person asks for it: garden" in s.guest("approvals", "list"), 5)
        c.that("its no is one for now: nothing is held against it, and nothing of it is left", said and dialog() is None and "garden" not in s.rules() and "garden" not in s.guest("apps") and
               not os.path.exists(os.path.join(s.home, "apps", "garden")), (s.rules(), s.guest("approvals", "list"), s.guest("apps")))
        said = take("garden", who="ada")
        c.that("nobody else brings it up again", until(lambda: "the person said no to 'garden' when they had asked for it themselves" in (said + s.guest("notes")), 5) and dialog() is None, said)
        said = s.guest("load", "garden", s.lib(PIECE, "garden.dll"))
        c.that("nor by a load of something that is called so", "the person said no to 'garden'" in said and dialog() is None, said)
        take("garden")
        c.that("the person is asked again when they ask for it", asks())
        turn()
        time.sleep(0.8)
        post(CLICK, DENY)
        c.that("the no under More about it is for good", until(lambda: s.rules().get("garden", {}).get("may_run") is False) and "is denied by the person" in take("garden") and dialog() is None, s.rules())
        take("shed")
        asks()
        post(CLICK, ALLOW)
        c.that("its yes allows that build, and no other", until(lambda: s.runs("shed"), 8) and s.rules()["shed"]["content_id"] and not s.rules()["shed"].get("trust_rebuilds") and "shed, any build" not in s.guest("approvals", "list"), s.rules())
        take("shed", "2.0")
        asks()
        post(CLICK, NO)
        c.that("a no to a newer one keeps the one there is", until(lambda: "the person said no to 'shed' 2.0: 1.0 stays" in s.guest("notes", "shed"), 5) and s.runs("shed") and s.rules()["shed"]["may_run"], s.guest("notes", "shed"))
        take("hut", who="ada")
        asks()
        post(CLICK, NO)
        time.sleep(0.3)
        c.that("what an agent asked for has no such no", dialog() is not None and "hut" not in s.rules(), s.rules())
        post(CLICK, DENY)
        c.that("but the one that keeps it out", until(lambda: s.rules().get("hut", {}).get("may_run") is False), s.rules())

        # ---- out of its box ----
        def both(version):
            return apps.make(os.path.join(s.home, "zips"), version, name="nest", files={"nest/nest.dll": apps.another("native", version)})
        s.guest("take", both("1.0"), who="joshua"), asks(), post(CLICK, ALLOW)
        until(lambda: s.runs("nest"), 8)
        boxed = lambda: "piece, boxed" in s.guest("who", "nest")  # noqa: E731
        s.guest("trust", "nest", who="ada")
        time.sleep(0.5)
        c.that("an agent does not bring up the question whether one is let out of its box", dialog() is None and boxed(), s.guest("who", "nest"))
        s.guest("trust", "nest", who="joshua")
        c.that("its person does", asks())
        post(0x100, 0x0D, 1 | 0x1C << 16)
        c.that("Enter leaves it in its box, and nothing goes on waiting", until(lambda: dialog() is None) and "'nest' stays in its box, as it was" in s.guest("notes", "nest") and boxed(), s.guest("notes", "nest"))
        s.guest("trust", "nest", who="joshua"), asks()
        post(CLICK, REBUILDS), post(CLICK, DENY)
        time.sleep(0.5)
        c.that("no other button of the session's is on its first page", dialog() is not None and boxed())
        post(CLICK, ALLOW)
        c.that("and its yes lets it out", until(lambda: s.runs("nest") and not boxed(), 8), s.guest("who", "nest"))

        # ---- a newer WeaverOS ----
        cores = [os.path.join(s.home, "libs", n) for n in ("one-core.dll", "two-core.dll")]
        for core in cores:
            shutil.copyfile(os.path.join(os.path.dirname(PROGRAM), "living-core.dll"), core)
            trial.rebuild(core)
        pid_was = pid
        s.guest("hand-over", cores[0], "a newer one", who="joshua")
        asks()
        post(CLICK, NO)
        said = until(lambda: "the person said no to the new core, and this one goes on" in s.guest("notes", "core"), 5)
        c.that("a no to a newer WeaverOS keeps the one there is, and denies nothing", said and "living.core" not in s.rules() and "pid %d" % pid_was in s.guest("status"), (s.guest("notes", "core"), s.rules()))
        said = s.guest("hand-over", cores[0], "once more")
        c.that("nobody else brings that one up again", "the person said no to this build of the core" in said and dialog() is None, said)
        s.guest("hand-over", cores[1], "another")
        c.that("another build of an agent's is asked about, and shown whole", asks() and high() > 420, high())
        post(CLICK, NO)
        time.sleep(0.3)
        c.that("with the no that is for good, and no other", dialog() is not None)
        post(0x100, 0x0D, 1 | 0x1C << 16)
        until(lambda: dialog() is None)
    finally:
        s.guest("shutdown", "the check is done with this run", who="joshua")
        if apart.k.WaitForSingleObject(apart.W.HANDLE(process), 10000) != 0:
            apart.k.TerminateProcess(apart.W.HANDLE(process), 0)
            apart.k.WaitForSingleObject(apart.W.HANDLE(process), 5000)
        desk.close()
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
