"""door: a guest says its secret to its session and to no other program that listens where that session was. A program of
this check's own sits on the port once the session has gone, and writes down what it hears: from the guest tool, the lock,
the logs, the harness and `weaveros.py`, for a guest of the home and for one with a pass.

    python kit/checks/door.py [--port 7709]

For core/door, kit/where.py (its_door), kit/system.py, `pass` (keeper/) and door.json (session/session.cpp). With real
accounts Linux has accounts.py; on Windows this tries it from one, with what the other could see.
"""
import argparse
import getpass
import json
import os
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
sys.path.insert(0, os.path.join(trial.REPO, "kit", "guest"))
import guest  # noqa: E402
from trial import GUEST, REPO, system, until  # noqa: E402


class Sits:
    """A program that is no session, on this port: `heard` is what was said to it."""

    def __init__(self, port):
        self.heard, self.s = b"", socket.socket()
        if system.WINDOWS:
            self.s.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        else:
            self.s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.s.bind(("127.0.0.1", int(port)))
        self.s.listen()
        self.t = threading.Thread(target=self.sits, daemon=True)
        self.t.start()

    def sits(self):
        while True:
            try:
                c, _ = self.s.accept()
            except OSError:
                return
            c.settimeout(0.5)
            try:
                while some := c.recv(4096):
                    self.heard += some
            except OSError:
                pass
            c.close()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        try:
            self.s.shutdown(socket.SHUT_RDWR)  # Linux lets one that waits in accept wait on, and the port with it
        except OSError:
            pass
        self.s.close()
        self.t.join(2)


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--port", default="7709")
    a = p.parse_args()
    c = trial.Check()
    s = trial.Trial(a.port, "door", guests=("joshua", "ada", "vision"))
    rows = json.loads(s.read("guests.json"))
    rows["guests"][0]["person"] = True
    s.write("guests.json", rows)
    theirs = tempfile.mkdtemp(prefix="weaveros-other-account-")
    env = {k: v for k, v in os.environ.items() if k not in ("WEAVEROS_HOME", "GUEST_HOME", "GUEST_AS", "WEAVEROS_ANY_DOOR", "CLAUDE_CODE_MESSAGING_SOCKET", "CLAUDE_CODE_MESSAGING_TOKEN")}
    env.update(WEAVEROS_DATA=theirs, PYTHONIOENCODING="utf-8")

    def runs(script, *args, more=None, text=None):
        r = subprocess.run([sys.executable, "-B", os.path.join(REPO, *script.split("/")), *args], env=dict(env, **(more or {})), capture_output=True, text=True, encoding="utf-8", timeout=90, input=text)
        return r.stdout + r.stderr

    def harness(who, *more):
        asks = [{"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}}, {"jsonrpc": "2.0", "id": 2, "method": "tools/call", "params": {"name": "send", "arguments": {"line": "status"}}}]
        return runs("kit/mcp/loom_mcp.py", "--as", who, "--shared-only", *more, text="".join(json.dumps(m) + "\n" for m in asks))

    def door():
        return json.loads(s.read("door.json"))

    def kept():
        with open(os.path.join(theirs, "passes", "vision.json"), encoding="utf-8") as f:
            return json.load(f)

    def keep(**changed):
        other = {k: v for k, v in dict(kept(), **changed).items() if v is not None}
        with open(os.path.join(theirs, "passes", "vision.json"), "w", encoding="utf-8") as f:
            json.dump(other, f)
    home = ["--home", s.home]
    ways = {"the guest tool": lambda: runs("kit/guest/guest.py", *home, "--as", "ada", "status"),
            "the lock": lambda: runs("kit/lock.py", "show", *home, "--as", "ada"),
            "the harness": lambda: harness("ada", "--shared", s.home),
            "`weaveros.py stop`": lambda: runs("weaveros.py", *home, "stop")}
    try:
        c.that("the session is up, and lets its guests in", s.start() and "guests connected: ada" in s.guest("status"), s.read("said.txt"))
        c.that("its door says which process it is, and on Windows when that began", str(s.proc.pid) == door()["pid"] and (not system.WINDOWS or door()["began"] == system.began(s.proc.pid)), door())
        said = runs("weaveros.py", *home, "pass", "vision", getpass.getuser())
        file = os.path.join(s.home, "passes", "vision.json")
        taken = runs("kit/guest/guest.py", "take-pass", file)
        c.that("a guest with a pass knows the door too, and is in", "guests connected: vision" in taken, (said, taken))
        c.that("so do the harness and the lock", "guests connected: vision" in harness("vision") and "free" in runs("kit/lock.py", "show", "--as", "vision"), harness("vision"))
        if system.WINDOWS:
            seen = os.path.join(s.home, "passes", "vision")
            rights = subprocess.run(["icacls", seen], capture_output=True, text=True).stdout + subprocess.run(["icacls", os.path.join(seen, "door.json")], capture_output=True, text=True).stdout
            c.that("what tells it the door is the person's to write alone, and says no secret", "Users:" not in rights and "Everyone:" not in rights and "credential" not in open(os.path.join(seen, "door.json"), encoding="utf-8").read(), rights)

        # ---- a session from before it wrote down when it began ----
        whole = s.read("door.json")
        if system.WINDOWS:
            s.write("door.json", {k: v for k, v in door().items() if k != "began"})
            c.that("a session from before that was written down lets its person's guests in, for `update`", "guests connected: ada" in ways["the guest tool"]() and "free" in ways["the lock"](), ways["the guest tool"]())
            s.write("door.json", whole)

        # ---- the session is gone, and something else sits there ----
        s.kill()
        c.that("where nobody listens it is said that no session runs", "is not running now" in ways["the guest tool"](), ways["the guest tool"]())
        old = kept()
        if not system.WINDOWS:  # which tells whose a program is, and all here are this account's: so the pass is of another's
            keep(of=os.getuid() + 1)
        for what, way in ways.items() if system.WINDOWS else ():
            with Sits(a.port) as it:
                said = way()
            c.that("%s says nothing to a program that sits where the session was" % what, not it.heard, (it.heard, said))
            if "stop" not in what:
                c.that("and says so", "nothing was said to it" in said or "nothing was said to it" in said.replace("\\n", " "), said[-600:])
        for what, way in {"the guest tool": lambda: runs("kit/guest/guest.py", "--as", "vision", "status"), "the harness": lambda: harness("vision"), "the lock": lambda: runs("kit/lock.py", "show", "--as", "vision")}.items():
            with Sits(a.port) as it:
                said = way()
            c.that("nor does %s by a pass" % what, not it.heard and "nothing was said to it" in said, (it.heard, said[-600:]))
        # Someone who started programs until one was given the session's number, and sits there with it.
        if system.WINDOWS:
            me = dict(json.loads(whole), pid=str(os.getpid()))
            s.write("door.json", me)
            with open(os.path.join(seen, "door.json"), "w", encoding="utf-8") as f:
                json.dump(me, f)
            with Sits(a.port) as it:
                said = ways["the guest tool"](), runs("kit/guest/guest.py", "--as", "vision", "status")
            c.that("nor to one that has the session's number, and began at another time", not it.heard and all("began at another time" in x for x in said), (it.heard, said))
            s.write("door.json", dict(me, began=system.began(os.getpid())))
            with Sits(a.port) as it:
                ways["the guest tool"]()
            c.that("(and what sits there would have heard it: named as the session, it does)", b"secret-of-ada" in it.heard, it.heard)
            keep(door=None)
        else:
            keep(of=None)
        with Sits(a.port) as it:
            said = runs("kit/guest/guest.py", "--as", "vision", "status")
        c.that("a pass from before says what to do, and no secret", not it.heard and "have the person make another, `pass vision`" in said, (it.heard, said))
        with Sits(a.port) as it:
            runs("kit/guest/guest.py", "--as", "vision", "status", more={"WEAVEROS_ANY_DOOR": "1"})
        c.that("but for who says WEAVEROS_ANY_DOOR=1", kept()["credential"].encode() in it.heard, it.heard)

        # ---- the next session ----
        with open(os.path.join(theirs, "passes", "vision.json"), "w", encoding="utf-8") as f:
            json.dump(old, f)
        c.that("the next session is known by both again", s.start() and "guests connected: ada" in s.guest("status") and "guests connected: vision" in runs("kit/guest/guest.py", "--as", "vision", "status"),
               runs("kit/guest/guest.py", "--as", "vision", "status"))

        # ---- another took the port between the question and the connection ----
        asked, told = system.who_listens, []
        sits = []

        def then_it_goes(port):
            """The session is there as it is asked about; it ends, and another has its port before the connection is made."""
            there = asked(port)
            if there is not None and not sits:
                s.kill()
                sits.append(Sits(port))
            return there
        system.who_listens = then_it_goes
        if not system.WINDOWS:  # both are this account's here: the one that sits there is said to be another's
            took, system.who_took = system.who_took, lambda connection: took(connection) + 1
        try:
            guest.come_in("ada", s.home).close()
        except guest.NoWay as e:
            told.append(str(e))
        finally:
            system.who_listens = asked
        c.that("nor to one that took the port between the question and the connection", sits and not sits[0].heard and told and "nothing was said to it" in told[0], (sits and sits[0].heard, told))
        for each in sits:
            each.__exit__()
        # And one that listens for moments alone, while a guest comes again and again.
        over, moments = threading.Event(), []

        def for_moments():
            while not over.is_set():
                try:
                    with Sits(a.port) as it:
                        moments.append(it)
                        time.sleep(0.004)
                except OSError:
                    pass
                time.sleep(0.004)
        threading.Thread(target=for_moments, daemon=True).start()
        end, tries = time.monotonic() + 8, 0
        while time.monotonic() < end:
            tries += 1
            try:
                guest.come_in("ada", s.home).close()
            except guest.NoWay:
                pass
        over.set()
        time.sleep(0.6)
        if not system.WINDOWS:
            system.who_took = took
        c.that("nor to one that listens for moments alone, however often one comes", len(moments) > 10 and tries > 10 and not any(it.heard for it in moments), (len(moments), tries, [it.heard for it in moments if it.heard][:1]))
        s.start()

        # ---- the inbox of a Claude Code session, to which a wake says a token ----
        inbox = r"\\.\pipe\weaveros-door-%d" % os.getpid() if system.WINDOWS else os.path.join(theirs, "inbox")
        from multiprocessing import connection
        got = []
        listener = connection.Listener(inbox)

        def hears():
            try:
                with listener.accept() as one:
                    got.append(os.read(one.fileno(), 100) if not system.WINDOWS else one.recv_bytes())
            except (OSError, EOFError):
                pass
        for mine in (False, True):
            t = threading.Thread(target=hears, daemon=True)
            t.start()
            # Another account's is stood in for: what the system says of this one is changed for a moment.
            of, name = (system, "ours") if system.WINDOWS else (os, "getuid")
            before = getattr(of, name)
            if not mine:
                setattr(of, name, lambda *_: False if system.WINDOWS else before() + 1)
            try:
                system.say_into(inbox, b"a-token")
                went = True
            except PermissionError:
                went = False
            finally:
                setattr(of, name, before)
            t.join(3)
            c.that("a wake says its token %s" % ("to a program of this account" if mine else "to no other account's program that has the inbox"), went is mine and (b"a-token" in got) is mine, (went, got))
        listener.close()
    finally:
        s.stop()
        shutil.rmtree(theirs, ignore_errors=True)
    return c.done()


if __name__ == "__main__":
    raise SystemExit(main())
