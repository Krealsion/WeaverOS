"""What a check needs to try a session of its own: started headless in a fresh home on a port of its own,
asked as any guest, its person's answers given through the test seam (`--approvals-answer-file`)."""
import hashlib
import json
import os
import shutil
import signal
import subprocess
import sys

import own
from own import REPO, Check, until  # noqa: F401

import system  # noqa: F401 - own has made the kit's folder known
import where

where.use_loom_client()
from loom_session import client  # noqa: E402

GUEST = os.path.join(REPO, "kit", "guest", "guest.py")
PROGRAM = os.path.join(where.built(), where.SESSION)
PIECE = os.path.join(where.checks(), where.system.library("check-piece"))
WEAVE = os.path.join(where.checks(), where.system.library("check-weave"))


def build_of(path):
    """A library's build as Loom names it: the first 128 bits of its SHA-256."""
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()[:32]


def rebuild(path):
    """Another build of the same code: bytes after the image's end, which no system loads."""
    with open(path, "ab") as f:
        f.write(os.urandom(16))


def hold_as_a_session(home):
    """This home held, as the session that runs in it holds it, until what this gives is called."""
    file = os.path.join(home, "session.lock")
    if system.WINDOWS:
        import ctypes
        k = ctypes.WinDLL("kernel32", use_last_error=True)
        k.CreateFileW.restype = ctypes.c_void_p
        h = ctypes.c_void_p(k.CreateFileW(file, 0x40000000, 0, None, 4, 0x04000000, None))
        return lambda: k.CloseHandle(h)
    import fcntl
    f = open(file, "w")
    fcntl.flock(f, fcntl.LOCK_EX)
    return f.close


def settled(c, shape, fields, role, seconds=10):
    """Say it on that connection, and wait until all that it set in motion is done: the session says when. What comes of
    it is there then, and what is not there does not come."""
    said = c.ask(shape, fields, role=role, settle=True)
    until(lambda: (c.poll(0.05), c.settled(said))[1], seconds, 0)
    c.forget(said)


def suspend(pid, on):
    """A process that stands still, as one does in which something does not come to an end, or as all do on a PC that is asleep."""
    if not system.WINDOWS:
        return os.kill(int(pid), signal.SIGSTOP if on else signal.SIGCONT)
    import ctypes
    h = ctypes.WinDLL("kernel32").OpenProcess(0x0800, False, int(pid))
    getattr(ctypes.WinDLL("ntdll"), "NtSuspendProcess" if on else "NtResumeProcess")(ctypes.c_void_p(h))
    ctypes.WinDLL("kernel32").CloseHandle(ctypes.c_void_p(h))


def on_cores(pid, cores):
    """That process on these cores of the processor alone."""
    if not system.WINDOWS:
        return os.sched_setaffinity(pid, cores)
    import ctypes
    k = ctypes.WinDLL("kernel32")
    k.OpenProcess.restype = ctypes.c_void_p
    h = ctypes.c_void_p(k.OpenProcess(0x1200, False, int(pid)))
    ok = k.SetProcessAffinityMask(h, ctypes.c_size_t(sum(1 << n for n in cores)))
    k.CloseHandle(h)
    if not ok:
        raise OSError("the cores of process %d could not be set" % pid)


def no_library(path):
    """A file that begins as a library does and is none: a session looks no further before the person is asked, and it cannot be loaded."""
    with open(path, "wb") as f:
        f.write((b"MZ" if system.WINDOWS else b"\x7fELF") + b" and this is no library")
    return path


def version():
    """Which WeaverOS this source is, as CMakeLists.txt has it. No check has that written into it: the next release would make it red."""
    with open(os.path.join(REPO, "CMakeLists.txt"), encoding="utf-8") as f:
        return f.read().split("project(weaveros VERSION ", 1)[1].split()[0]


class Trial:
    def __init__(self, name, guests=("ada", "grace"), home=None, port=None):
        """`port`: that of one before it, which has ended."""
        self.port, self.proc = str(port or own.port()), None
        self.home = home or own.folder(name)
        self.answers = os.path.join(self.home, "answers.txt")
        self.env, self.asks = None, ["--approvals-answer-file", self.answers]  # what it is started with, and how the person answers
        self.write("guests.json", {"listen": self.port, "guests": [
            {"name": n, "credential": "secret-of-" + n} for n in guests]})

    def write(self, name, value):
        os.makedirs(self.home, exist_ok=True)
        with open(os.path.join(self.home, name), "w", encoding="utf-8") as f:
            f.write(value if isinstance(value, str) else json.dumps(value))

    def read(self, name):
        try:
            with open(os.path.join(self.home, name), encoding="utf-8") as f:
                return f.read()
        except OSError:
            return ""

    def lib(self, source, name):
        to = os.path.join(self.home, "libs", name)
        os.makedirs(os.path.dirname(to), exist_ok=True)
        shutil.copyfile(source, to)
        return to

    def start(self, *more, asking=False):
        door = os.path.join(self.home, "door.json")
        if os.path.exists(door):
            os.remove(door)
        how = self.asks if asking else ["--developer"]
        with open(os.path.join(self.home, "said.txt"), "ab") as said:
            self.proc = subprocess.Popen([PROGRAM, "--home", self.home, "--headless", *how, *more],
                                         stdout=said, stderr=subprocess.STDOUT, env=self.env)
        until(lambda: os.path.exists(door) or self.proc.poll() is not None, 20)
        return self.proc.poll() is None and os.path.exists(door)

    def last_words(self):
        """Why nobody comes in, as far as the session says it itself."""
        how = "it runs" if self.proc.poll() is None else "it ended with %s" % self.proc.poll()
        return " / ".join([how] + self.read("said.txt").strip().splitlines()[-2:] + self.read("session.log").strip().splitlines()[-2:])

    def stop(self):
        if self.proc and self.proc.poll() is None:
            self.guest("shutdown", "the check is done with this run", who=self.person())
            try:
                self.proc.wait(timeout=90)  # what it keeps is put down first
            except subprocess.TimeoutExpired:
                self.kill()

    def person(self):
        """Who may end it: a person, where the guests file names one."""
        rows = json.loads(self.read("guests.json"))["guests"]
        return next((g["name"] for g in rows if g.get("person")), rows[0]["name"])

    def kill(self):
        self.proc.kill()
        self.proc.wait()

    def guest(self, *args, who="", more=(), seconds=120):
        """What the guest tool said. By ada, where nobody says by whom; but what a check does in an application, it does as the person there would. One that goes on for longer is ended, and that is said: a check that
        waits for ever is no red one. One that the door never answered, as it does not for a while where a session on a busy
        PC brings back what it had, has done nothing: it is said once more."""
        said, who = [""], who or (self.person() if args and args[0] in ("do", "drive") else "ada")

        def heard():
            try:
                r = subprocess.run([sys.executable, "-B", GUEST, "--home", self.home, "--as", who, *more, *args],
                                   capture_output=True, text=True, encoding="utf-8", timeout=seconds)
                said[0] = r.stdout + r.stderr
            except subprocess.TimeoutExpired as e:
                some = e.stdout or ""
                said[0] = (some if isinstance(some, str) else some.decode("utf-8", "replace")) + "\n(it went on for %d s, and was ended)" % seconds
            return not ("did not admit" in said[0] and " within " in said[0])
        until(heard, 15, 0)
        return said[0]

    def asked(self):
        """The names of what the person was asked about, in order."""
        return [line.split()[1] for line in self.read("answers.txt.asked").splitlines() if line.strip()]

    def answer(self, name, choice):
        with open(self.answers, "a", encoding="utf-8") as f:
            f.write("%s %s\n" % (name, choice))

    def rules(self):
        try:
            return {r["artifact"]: r for r in json.loads(self.read("loom-authority.json"))["fields"].get("rules", [])}
        except (ValueError, KeyError):
            return {}

    def runs(self, name):
        return any(line.split()[:1] == [name] and "not running" not in line or
                   line.split()[:2] == ["weave", name] and "NOT RUNNING" not in line
                   for line in self.guest("status").splitlines() if line.startswith("  "))
