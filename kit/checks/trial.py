"""What a check needs to try a session of its own: started headless in a fresh home on a port of its own,
asked as any guest, its person's answers given through the test seam (`--approvals-answer-file`)."""
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
GUEST = os.path.join(REPO, "kit", "guest", "guest.py")
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(REPO, "kit"))
import system  # noqa: E402,F401
import where  # noqa: E402

where.use_loom_client()
from loom_session import client  # noqa: E402

PROGRAM = os.path.join(where.built(), where.SESSION)
PIECE = os.path.join(where.checks(), where.system.library("check-piece"))
WEAVE = os.path.join(where.checks(), where.system.library("check-weave"))


class Check:
    def __init__(self):
        self.held = self.failed = 0

    def that(self, what, ok, seen=""):
        words = what if ok else "%s   (saw: %s)" % (what, str(seen).strip())
        print(("held    " if ok else "FAILED  ") + words, flush=True)
        self.held, self.failed = self.held + bool(ok), self.failed + (not ok)

    def done(self):
        print("%d of %d held" % (self.held, self.held + self.failed))
        return 0 if self.failed == 0 else 1


def build_of(path):
    """A library's build as Loom names it: the first 128 bits of its SHA-256."""
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()[:32]


def rebuild(path):
    """Another build of the same code: bytes after the image's end, which no system loads."""
    with open(path, "ab") as f:
        f.write(os.urandom(16))


def until(test, seconds=10):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if test():
            return True
        time.sleep(0.1)
    return bool(test())


def suspend(pid, on):
    """A process that stands still, as one does in which something does not come to an end (Windows')."""
    import ctypes
    h = ctypes.WinDLL("kernel32").OpenProcess(0x0800, False, int(pid))
    getattr(ctypes.WinDLL("ntdll"), "NtSuspendProcess" if on else "NtResumeProcess")(ctypes.c_void_p(h))
    ctypes.WinDLL("kernel32").CloseHandle(ctypes.c_void_p(h))


class Trial:
    def __init__(self, port, name, guests=("ada", "grace"), home=None):
        self.port, self.proc = str(port), None
        self.home = home or tempfile.mkdtemp(prefix="weaveros-%s-check-" % name)
        self.answers = os.path.join(self.home, "answers.txt")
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
        how = ["--approvals-answer-file", self.answers] if asking else ["--developer"]
        with open(os.path.join(self.home, "said.txt"), "ab") as said:
            self.proc = subprocess.Popen([PROGRAM, "--home", self.home, "--headless", *how, *more],
                                         stdout=said, stderr=subprocess.STDOUT)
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
                self.proc.wait(timeout=15)
            except subprocess.TimeoutExpired:
                self.kill()

    def person(self):
        """Who may end it: a person, where the guests file names one."""
        rows = json.loads(self.read("guests.json"))["guests"]
        return next((g["name"] for g in rows if g.get("person")), rows[0]["name"])

    def kill(self):
        self.proc.kill()
        self.proc.wait()

    def guest(self, *args, who="ada", more=(), seconds=120):
        """What the guest tool said. One that goes on for longer is ended, and that is said: a check that
        waits for ever is no red one."""
        try:
            r = subprocess.run([sys.executable, "-B", GUEST, "--home", self.home, "--as", who, *more, *args],
                               capture_output=True, text=True, encoding="utf-8", timeout=seconds)
        except subprocess.TimeoutExpired as e:
            said = e.stdout or ""
            return (said if isinstance(said, str) else said.decode("utf-8", "replace")) + "\n(it went on for %d s, and was ended)" % seconds
        return r.stdout + r.stderr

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
