"""paths: what a guest learns by naming one, and where it cannot make the session go. The session looks at a path with its
person's eyes and in its person's name, and a guest with an account of its own can see less than that.

    python kit/checks/paths.py [--port 7784]

For load, reload and hand-over in session/session.cpp, and session/system_windows.cpp. It prints each check and ends with
how many held; the exit code is 0 only when all did.
"""
import argparse
import ctypes
import ctypes.util
import hashlib
import os
import shutil
import threading
import time

from trial import PIECE, WEAVE, Check, Trial, client, json, system, until

DESK = "living.desk"


class Pipe:
    """A pipe of this check's own on this PC. Whoever is told its name and goes there is seen, and is answered nothing."""

    def __init__(self, name):
        self.k = ctypes.WinDLL("kernel32", use_last_error=True)
        self.k.CreateNamedPipeW.restype = ctypes.c_void_p
        self.name, self.came = name, 0
        self.pipes = [ctypes.c_void_p(self.k.CreateNamedPipeW("\\\\.\\pipe\\" + name, 3, 0, 8, 4096, 4096, 0, None)) for _ in range(4)]
        for p in self.pipes:
            threading.Thread(target=self.wait, args=(p,), daemon=True).start()

    def wait(self, pipe):
        if self.k.ConnectNamedPipe(pipe, None) or ctypes.get_last_error() == 535:
            self.came += 1


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--port", default="7784")
    a = p.parse_args()
    c = Check()
    s = Trial(a.port, "paths", guests=("ada", "grace"))
    guests = json.loads(s.read("guests.json"))
    guests["guests"].append({"name": "joshua", "credential": "secret-of-joshua", "person": True})
    guests["guests"][1] = {"name": "grace", "credential_sha256": hashlib.sha256(b"secret-of-grace").hexdigest()}  # by a pass, from another account
    s.write("guests.json", guests)
    try:
        s.start(asking=True)
        come = lambda who: client.Connection(json.loads(s.read("door.json"))["listen"], "secret-of-" + who, claimed=who + "+compat")  # noqa: E731
        grace, ada, joshua = come("grace"), come("ada"), come("joshua")

        def say(shape, who=None, **fields):
            try:
                return repr((who or grace).call("living." + shape, fields, role=DESK, timeout=6))
            except Exception as e:  # noqa: BLE001
                return "%s: %s" % (type(e).__name__, e)

        # ---- what is there, and what is in it ----
        theirs = os.path.join(s.home, "theirs")
        os.makedirs(theirs)
        diary, held = os.path.join(theirs, "diary.txt"), os.path.join(theirs, "held.txt")
        for f in (diary, held):
            with open(f, "w") as to:
                to.write("my pin is 4711\n")
        s.guest("load", "runs", s.lib(PIECE, system.library("runs")))
        s.answer("runs", "allow")
        until(lambda: s.runs("runs"), 6)
        with open(diary, "rb") as f:
            digest = hashlib.sha256(f.read()).hexdigest()[:8]
        ways = {"load": lambda path: say("Load", name="a", path=path, assets="", watch=False),
                "load-weave": lambda path: say("LoadWeave", name="b", path=path, role="check.b", watch=False),
                "reload": lambda path: say("Reload", name="runs", path=path),
                "hand-over": lambda path: say("HandOver", why="", core=path)}
        for way, does in ways.items():
            said = {what: does(path).replace(path.replace("\\", "\\\\"), "<it>").replace(path, "<it>") for what, path in
                    (("nothing", os.path.join(theirs, "nothing.txt")), ("a diary", diary), ("a folder", theirs), ("a diary, said the other way round", diary.replace("\\", "/")))}
            c.that("to one from another account `%s` says the same of a file that is no library, of a folder and of nothing" % way, len(set(said.values())) == 1 and "there is no " in said["nothing"], said)
            c.that("and nothing of what is in it", not any(digest in x for x in said.values()), said)
        said = [say("Load", ada, name="a", path=path, assets=assets, watch=False) for path, assets in ((theirs, ""), (diary, ""), (s.lib(PIECE, "e.dll"), os.path.join(theirs, "none")))]
        c.that("who can look for themselves is told what is wrong", "is a folder" in said[0] and "is no library" in said[1] and "there is no folder at" in said[2] and digest not in said[1], said)
        said = say("Load", name="a", path=s.lib(PIECE, "e.dll"), assets=os.path.join(theirs, "none"), watch=False)
        c.that("and the other not that there is no such folder", "there is no folder" not in said, said)
        s.answer("a", "notnow")
        s.guest("unload", "a")
        c.that("and the person is asked about none of the files", [q for q in s.asked() if q != "a"] == ["runs"] and "'a'" not in s.guest("approvals", "list"), s.asked())
        c.that("nor is one that runs disturbed", s.runs("runs"), s.guest("status"))

        # ---- where it goes ----
        if system.WINDOWS:
            spelled = ("\\\\127.0.0.1\\pipe\\", "//127.0.0.1/pipe/", "\\\\?\\UNC\\127.0.0.1\\pipe\\", "\\??\\UNC\\127.0.0.1\\pipe\\", "\\/127.0.0.1\\pipe\\", "\\\\.\\pipe\\", "\\\\?\\pipe\\")
            to_files = list(ways.values())
            ways["load --assets"] = lambda path: say("Load", name="c", path=s.lib(PIECE, "c.dll"), assets=path, watch=False)
            for n, (way, does) in enumerate(ways.items()):
                pipe = Pipe("weaveros-check-%d-%d" % (os.getpid(), n))
                said = [does(each + pipe.name) for each in spelled]
                time.sleep(0.3)
                c.that("`%s` takes the session to no other machine and into no pipe, however that is spelled" % way, pipe.came == 0, (pipe.came, said))
                c.that("and says that a path is on this PC", all("on a disk of this PC" in x for x in said), said)
            began = time.monotonic()
            for device in ("NUL", "CON", "CONIN$", "COM1", "C:\\NUL", "C:\\CON"):
                for does in to_files:
                    does(device)
            c.that("a device is no library either, and holds nobody up", say("AskStatus", ada).startswith("Answer(living.Status") and time.monotonic() - began < 10, time.monotonic() - began)
            pipe = Pipe("weaveros-check-%d-person" % os.getpid())
            for n in range(4):  # it lets nobody in for long: that is the person's own to wait for
                threading.Thread(target=lambda: (time.sleep(1.5), pipe.k.DisconnectNamedPipe(pipe.pipes[0]), pipe.k.CloseHandle(pipe.pipes[0])), daemon=True).start()
            said = say("Load", joshua, name="d", path="\\\\127.0.0.1\\pipe\\" + pipe.name, assets="", watch=False)
            c.that("a person names what they like", "on a disk of this PC" not in said, said)
        else:
            silent = os.path.join(theirs, "silent")
            os.mkfifo(silent)
            for does in ways.values():
                does(silent)
        c.that("and the session answers", say("AskStatus", ada).startswith("Answer(living.Status"))

        # ---- what is a library is loaded as before ----
        c.that("nothing of all this waits for the person", "waiting for the person:\n  nothing" in s.guest("approvals", "list"), s.guest("approvals", "list"))
        said = say("LoadWeave", name="fine", path=s.lib(WEAVE, system.library("fine")).replace("\\", "/"), role="check.fine", watch=False)
        c.that("a library is asked about", "waits for the person" in said and until(lambda: "fine" in s.asked(), 5), said)
    finally:
        s.kill()
        shutil.rmtree(s.home, ignore_errors=True)
    return c.done()


if __name__ == "__main__":
    raise SystemExit(main())
