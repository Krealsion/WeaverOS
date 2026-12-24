"""setup: the wizard, against homes that are empty, half set up and broken, each in a way of its own. For each: the
check-up says what is wrong and changes nothing; the wizard mends it with nothing but what a person types, and a session
runs that lets them in. And the folder that is handed out, with Python and with none to be found.

For kit/setup/ and setup.cmd. Homes and data folders are its own; the sessions are headless and end with it.
`kit/setup/test_setup.py` has the looks at compilers and sources, with stand-ins.
"""
CHECK = {"seconds": 90, "needs": ["windows"], "parts": {"begun": {}, "cut-off": {}, "broken": {}, "odd": {}, "handed-out": {"needs": ["windows", "ship"]}}}

import ctypes
import json
import os
import shutil
import socket
import subprocess
import sys

import apart
from trial import PIECE, REPO, Check, Trial, own, until

SETUP = os.path.join(REPO, "kit", "setup", "setup.py")
SHIPPED = os.path.join(REPO, "build", "ship", "weaveros")
WINDOWS = os.environ["SystemRoot"]
LIVE = ("session.log", "session.lock", "keeper.log", "session.out", "store", "mail", "private", "held", "saves", "running", "core", "log")  # what a session that runs writes by itself


class Person:
    """One person's WeaverOS: a data folder with a session's home in it, and what they type."""

    def __init__(self, top, name, port, setup=SETUP):
        self.data, self.port, self.setup = os.path.join(top, name), str(port), setup
        self.home = os.path.join(self.data, "session")
        self.env = {**{k: v for k, v in os.environ.items() if not k.startswith(("WEAVEROS", "GUEST", "PYTHON"))},
                    "WEAVEROS_DATA": self.data, "WEAVEROS_HOME": self.home, "PYTHONIOENCODING": "utf-8"}

    def write(self, name, text, folder=None):
        file = os.path.join(folder or self.home, name)
        os.makedirs(os.path.dirname(file), exist_ok=True)
        with open(file, "w", encoding="utf-8") as f:
            f.write(text if isinstance(text, str) else json.dumps(text))

    def read(self, name):
        try:
            with open(os.path.join(self.home, name), encoding="utf-8") as f:
                return f.read()
        except OSError:
            return ""

    def headless(self):
        self.write("session.args", "--headless\n--developer\n")

    def types(self, *lines, more=()):
        """The wizard, with these lines typed; when they are used up, nobody is there any more. (exit code, what it said)"""
        r = subprocess.run([sys.executable, "-B", self.setup, "--listen", self.port, *more], input="".join(line + "\n" for line in lines),
                           capture_output=True, text=True, encoding="utf-8", env=self.env, timeout=600)
        return r.returncode, r.stdout + r.stderr

    def looks(self):
        return self.types(more=["--check"])

    def pid(self):
        try:
            return int(json.loads(self.read("door.json"))["pid"])
        except (ValueError, KeyError):
            return 0

    def asks(self, *args):
        r = subprocess.run([sys.executable, "-B", os.path.join(REPO, "kit", "guest", "guest.py"), "--home", self.home, "--as", "ada", *args], capture_output=True, text=True, encoding="utf-8", env=self.env, timeout=120)
        return r.stdout + r.stderr

    def is_in(self):
        return "guests connected: ada" in self.asks("status")

    def ends(self):
        subprocess.run([sys.executable, "-B", os.path.join(REPO, "weaveros.py"), "--home", self.home, "stop"], capture_output=True, env=self.env, timeout=120)
        for card in ("door.json", "keeper.json"):  # one that this could not ask, by its own number and only when it is ours
            try:
                pid = json.loads(self.read(card))["pid"]
            except (ValueError, KeyError):
                continue
            if not until(lambda: not runs_from(pid, self.home), 10):
                subprocess.run(["taskkill", "/F", "/PID", str(pid)], capture_output=True)

    def files(self):
        """What is in it, but for what a session that runs writes by itself."""
        out = {}
        for d, folders, names in os.walk(self.data):
            if d == self.home:
                folders[:] = [f for f in folders if f not in LIVE]
            for n in names:
                if n not in LIVE:
                    f = os.path.join(d, n)
                    out[os.path.relpath(f, self.data)] = (os.path.getsize(f), os.path.getmtime(f))
        return out


def runs_from(pid, folder):
    k = ctypes.WinDLL("kernel32")
    k.OpenProcess.restype = ctypes.c_void_p
    h = k.OpenProcess(0x1000 | 0x100000, False, int(pid))
    if not h:
        return False
    out, size = ctypes.create_unicode_buffer(2000), ctypes.c_uint32(2000)
    ok = k.WaitForSingleObject(ctypes.c_void_p(h), 0) != 0 and k.QueryFullProcessImageNameW(ctypes.c_void_p(h), 0, out, ctypes.byref(size))
    k.CloseHandle(ctypes.c_void_p(h))
    return bool(ok) and os.path.normcase(out.value).startswith(os.path.normcase(os.path.realpath(folder)))


def suspend(pid, on):
    h = ctypes.WinDLL("kernel32").OpenProcess(0x0800, False, int(pid))
    getattr(ctypes.WinDLL("ntdll"), "NtSuspendProcess" if on else "NtResumeProcess")(ctypes.c_void_p(h))
    ctypes.WinDLL("kernel32").CloseHandle(ctypes.c_void_p(h))


def begun(c, whole):
    """Nothing at all, ended half way and taken up, until all of it is there."""
    code, said = whole.looks()
    c.that("the look says that nothing is there yet", code == 1 and "Session home: not made yet" in said, said)
    c.that("and does not so much as make a folder", not os.path.exists(whole.data))
    code, said = whole.types("s", "q")
    c.that("what is passed by is not done", not os.path.exists(whole.data), whole.files())
    code, said = whole.types("")
    c.that("one Enter does one thing: the home is there, and nobody is asked twice", os.path.isfile(os.path.join(whole.home, "weaveros-keeper.exe")) and code == 1 and "Your name (not said yet)" in said, said)
    whole.headless()
    code, said = whole.types("Ada Lovelace", "ada", "", "")
    c.that("a name that cannot be one is asked for again", "a name is letters, digits" in said, said)
    c.that("taken up, it goes on to a session that runs", code == 0 and "you are ada" in said and "it runs" in said, said)
    c.that("which lets them in", whole.is_in(), whole.asks("status"))
    c.that("and nothing of it is on the person's screen, not what keeps it up either", not apart.on_screen(whole.home), apart.on_screen(whole.home))
    c.that("and the terminal asks nothing any more", json.load(open(os.path.join(whole.data, "terminal", "settings.json"))) == {"hotkey": "Ctrl+Alt+backtick", "prose_to": "", "name": "ada"})
    pid, before = whole.pid(), whole.files()
    code, said = whole.types("")
    c.that("run again on what is whole, it does nothing", code == 0 and whole.pid() == pid and whole.files() == before, said)
    code, said = whole.types("grace")
    c.that("an agent is let in by its name, with the line for Claude Code", "grace may come in" in said and "claude mcp add --scope local weaveros -- " in said and "--as grace" in said, said)
    c.that("and what the person writes goes to it", json.load(open(os.path.join(whole.data, "terminal", "settings.json")))["prose_to"] == "grace")
    whole.ends()
    os.path.exists(os.path.join(whole.home, "keeper.stop")) and os.remove(os.path.join(whole.home, "keeper.stop"))


#: What each part breaks, by the names below; `begun` is what the others begin with, and has it all looked at.
PARTS = {"begun": (), "odd": ("will not start", "somebody's documents", "it runs, and more"), "handed-out": ("handed out",),
         "cut-off": ("guests cut off", "decisions cut off", "allowed cut off", "pieces cut off", "settings cut off", "name not let in"),
         "broken": ("not started after the PC was off", "stopped by hand", "no port", "port taken", "core gone", "a number that is another's now", "a number that is another home's session's now")}


def main():
    part, mine = own.part(PARTS)
    c = Check()
    top, port, another = own.folder("setup"), own.port(), own.port()
    people = []

    def person(name, setup=SETUP):
        people.append(Person(top, name, port, setup))
        return people[-1]

    named = []

    def begin(name):
        print("-- " + name)

    def broken(name, how, says, types, then=None):
        """`how` breaks a home that was whole; the look has to say `says` and change nothing, and the wizard, with `types`
        typed, has to bring up a session that lets them in."""
        named.append(name)
        if name not in mine:
            return
        begin(name)
        p = person(name.replace(" ", "-"))
        shutil.copytree(whole.data, p.data)
        undo = how(p)
        try:
            before = p.files()
            code, said = p.looks()
            c.that("the look says what is wrong: \"%s\"" % says, code == 1 and says in said, said)
            c.that("and changes nothing", p.files() == before, {f: v for f, v in p.files().items() if before.get(f) != v})
            code, said = p.types(*types)
            c.that("the wizard mends it", code == 0 and "All is there." in said, said)
            c.that("and the session lets them in", p.is_in(), p.asks("status"))
            if then:
                then(p, said)
        finally:
            if undo:
                undo()
            p.ends()

    try:
        whole = person("whole")
        if part != "handed-out":  # which begins with nothing at all, once more
            begun(c, whole)

        broken("not started after the PC was off", lambda p: None, "The session: not running", [""])
        broken("stopped by hand", lambda p: p.write("keeper.stop", "asked"), "The session: stopped", [""])
        broken("guests cut off", lambda p: p.write("guests.json", p.read("guests.json")[:40]), "guests.json cannot be read", ["", "", ""],
               lambda p, said: c.that("the old file is still there", any(f.startswith("guests.json.before-") for f in os.listdir(p.home))))
        broken("decisions cut off", lambda p: p.write("session.decisions.json", "{\"held\": [", p.data), "session.decisions.json cannot be read", ["", ""],
               lambda p, said: c.that("it was said that nobody is held after that", "NOBODY IS HELD" in said, said))
        broken("allowed cut off", lambda p: p.write("loom-authority.json", "{"), "loom-authority.json cannot be read", ["", ""])
        broken("pieces cut off", lambda p: p.write("pieces.json", "{\"pieces\": ["), "pieces.json cannot be read", ["", ""])
        broken("no port", lambda p: p.write("guests.json", {**json.loads(p.read("guests.json")), "listen": "door"}), "guests.json names no port", ["", ""])

        def take_port(p):
            s = socket.socket()
            s.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
            s.bind(("127.0.0.1", port)), s.listen()
            p.port = str(another)
            return s.close
        broken("port taken", take_port, "its port, %d, is taken by python" % port, [""],
               lambda p, said: c.that("it has the other port", json.loads(p.read("guests.json"))["listen"] == p.port))

        def cut_program(p):
            os.remove(os.path.join(p.home, "program", "living-core.dll"))
        broken("core gone", cut_program, "living-core.dll is missing", ["", ""])
        broken("settings cut off", lambda p: p.write("terminal/settings.json", "{\"name\": \"a", p.data), "the terminal's settings cannot be read", ["", "", ""],
               lambda p, said: c.that("it offered the name that the session knows", "Your name, or only Enter for ada" in said, said))
        broken("name not let in", lambda p: p.write("guests.json", {"listen": p.port, "guests": []}), "ada is not let in", ["", ""])

        def stale(p):  # a Python's, which the keeper takes for one of its own kind from before
            for card in ("door.json", "keeper.json"):
                p.write(card, {"pid": os.getpid(), "started": "2026-01-01 00:00:00", "listen": "127.0.0.1:" + p.port})
        broken("a number that is another's now", stale, "The session: not running", [""])

        def another_session(p):  # as Windows gives a number anew, and in a moment on a busy PC
            other = Trial("other")
            other.start()
            card = json.loads(other.read("door.json"))
            p.write("door.json", {**card, "listen": "127.0.0.1:" + p.port})
            return other.stop
        broken("a number that is another home's session's now", another_session, "The session: not running", [""])

        def will_not_start(p):
            for part in ("program", "next"):
                if os.path.isdir(os.path.join(p.home, part)):
                    shutil.copyfile(os.path.join(WINDOWS, "System32", "whoami.exe"), os.path.join(p.home, part, "living-session.exe"))
        if "will not start" in mine:
            begin("will not start")
            p = person("will-not-start")
            shutil.copytree(whole.data, p.data)
            will_not_start(p)
            code, said = p.types("", "q")
            c.that("one that does not get going is said to be so, within half a minute", code == 1 and "it did not get going within" in said and "keeper.log" in said, said)
            p.ends()

        if "somebody's documents" in mine:
            begin("somebody's documents")
            p = person("documents")
            p.write("thesis.txt", "years of work")
            before = p.files()
            code, said = p.types("", "s", "s", "s", "s")
            c.that("a folder with something else in it is not taken for a home", code == 1 and "it holds something else" in said and p.files() == before, said)

        if "it runs, and more" in mine:
            begin("it runs, and more")
            p = person("runs")
            shutil.copytree(whole.data, p.data)
            code, said = p.types("")
            c.that("it runs", code == 0, said)
            p.write("libs/x", ""), shutil.copyfile(PIECE, os.path.join(p.home, "libs", "good.dll"))
            c.that("(a piece is loaded)", "is loaded" in p.asks("load", "good", os.path.join(p.home, "libs", "good.dll")))
            code, said = p.looks()
            c.that("the look counts what is loaded", code == 0 and "1 application" in said, said)
            shutil.copyfile(os.path.join(WINDOWS, "System32", "winmm.dll"), os.path.join(p.home, "libs", "bad.dll"))
            p.asks("reload", "good", os.path.join(p.home, "libs", "bad.dll"))
            code, said = p.looks()
            c.that("and names one that has trouble, with the line that says more", code == 1 and "good has trouble" in said and "`notes good`" in said, said)
            pid = p.pid()
            suspend(pid, True)
            try:
                code, said = p.looks()
                c.that("one that hangs is said to run and not to answer, with its number", code == 1 and "it runs (process %d), and does not answer" % pid in said, said)
            finally:
                suspend(pid, False)
            c.that("and it was left alone", until(p.is_in, 15) and p.pid() == pid)
            p.ends()

        # ---- the folder that is handed out ----
        if "handed out" in mine:
            begin("handed out")
            folder = os.path.join(top, "Programme d'\u00e9t\u00e9 (1) & more")
            shutil.copytree(SHIPPED, folder)
            p = person("handed-out", os.path.join(folder, "kit", "setup", "setup.py"))
            code, said = p.types("")
            c.that("it asks for no compiler, and makes the home", code == 1 and "Compiler" not in said and "This folder   whole" in said and os.path.isfile(os.path.join(p.home, "program", "living-core.dll")), said)
            p.headless()
            code, said = p.types("ada", "", "")
            c.that("and a session that lets them in", code == 0 and p.is_in(), said)
            if os.path.isfile(os.path.join(folder, "pieces", "first-steps.zip")):
                c.that("it says how the tutorial is taken in", "take \"%s\"" % os.path.join(folder, "pieces", "first-steps.zip") in said, said)

            def door(*args, python=False, typed="n\n"):
                """setup.cmd, as a double-click has it: with the Python of this check, or with none to be found."""
                path = [os.path.join(WINDOWS, "System32")] + ([os.path.dirname(sys.executable)] if python else [])  # Python's launcher may be in Windows' own folder
                r = subprocess.run('cmd /d /c ""%s"%s"' % (os.path.join(folder, "setup.cmd"), "".join(" " + x for x in args)), input=typed, capture_output=True, text=True, encoding="utf-8", errors="replace",
                                   env={**p.env, "PATH": ";".join(path)}, cwd=top, timeout=300)
                return r.returncode, r.stdout + r.stderr
            code, said = door("--check", python=True)
            c.that("setup.cmd finds Python, and hands on what it is told and how it ended", code == 0 and "All is there." in said, said)
            code, said = door()
            c.that("without Python, it says that it runs", code == 0 and "ok  This folder    whole" in said and "it runs (process %s)" % p.pid() in said, said)
            p.ends()
            code, said = door()
            c.that("and that it does not, and what to type", code == 1 and "not running" in said and "type: start" in said, said)
            shutil.move(p.home, p.home + "-away")
            code, said = door()
            c.that("and, the first time, that the terminal does the rest", code == 1 and "not started yet" in said and "asks your name" in said and not os.path.exists(p.home), said)
            shutil.move(p.home + "-away", p.home)
            os.remove(os.path.join(folder, "session", "wasmtime.dll"))
            code, said = door()
            c.that("and which file is gone", code == 1 and "session\\wasmtime.dll is missing" in said and "Unpack the whole .zip" in said, said)
            code, said = p.looks()
            c.that("with Python too", code == 1 and "wasmtime.dll is missing" in said and "unpack the whole .zip" in said, said)
    finally:
        for p in people:
            if os.path.isdir(p.home):
                p.ends()
    missed = {n for its in PARTS.values() for n in its} ^ {*named, *PARTS["odd"], *PARTS["handed-out"]}
    if missed:
        c.that("each case is in a part", False, missed)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
