"""The person's approvals, tried end to end: a session of its own in a fresh home, headless, on a
port of its own, its dialog answered by the test seam (`--approvals-answer-file`), which a test
session alone honours. Run it after changing session/approvals.cpp, asker.cpp or the desk:

    python kit/checks/approvals.py [--program <living-session>]
                                   [--core <living-core.dll to run instead>] [--port 7795]
                                   [--on x11|wayland]

With `--on`, on Linux, the answers are pressed in the session's real dialog, on a display that no screen shows
(unseen.py), and not read from a file.

In developer mode nothing asks, and the seed records everything running after one answer. Without
it: a load with no decision waits and its guest is told; no guest can answer for the person;
Allow loads it, and the decision is in the file and holds across a restart; a rebuild asks again,
unless "rebuilds until" was chosen; Deny refuses and stays refused; a new core asks
too. It prints each check and ends with how many held; the exit code is 0 only when all did.
The homes are made under %TEMP% and left there for a look afterwards.
"""
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
GUEST = os.path.join(REPO, "kit", "guest", "guest.py")
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(REPO, "kit"))
import where  # noqa: E402

where.use_loom_client()

from loom_session import client  # noqa: E402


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


def build_of(path):
    """The build's name as Loom gives it: SHA-256 of the file, its first 128 bits in hex."""
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()[:32]


def rebuild(path):
    """A new build of the same code: bytes after the image's end, which Windows does not load."""
    with open(path, "ab") as f:
        f.write(os.urandom(16))


class Session:
    def __init__(self, a, home, port, person=None):
        self.a, self.home, self.port, self.person = a, home, port, person
        self.answers = os.path.join(home, "answers.txt")
        self.proc, self.questions = None, []  # those seen in the dialog, as (session's process, number, name)
        if person:
            threading.Thread(target=self.watch, daemon=True).start()

    def watch(self):
        """Writes down each question as it comes up in the real dialog."""
        while True:
            told = self.person.sees()
            if told and self.proc and (self.proc.pid, told["question"], told["key"]) not in self.questions:
                self.questions.append((self.proc.pid, told["question"], told["key"]))
            time.sleep(0.03)

    def start(self, ask, extra=()):
        with open(os.path.join(self.home, "guests.json"), "w") as f:
            json.dump({"listen": self.port, "guests": [{"name": "check", "credential": "c"},
                                                        {"name": "other", "credential": "o"}]}, f)
        door = os.path.join(self.home, "door.json")
        if os.path.exists(door):
            os.remove(door)
        how = ["--dialog-takes-programs"] if self.person else ["--approvals-answer-file", self.answers]
        cmd = [self.a.program, "--home", self.home, "--headless", *how] + ([] if ask else ["--developer"]) + list(extra)
        if self.a.core:
            cmd += ["--core", self.a.core]
        self.proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=self.person.env if self.person else None)
        for _ in range(80):
            time.sleep(0.25)
            if os.path.exists(door) and "pid" in self.guest("status"):
                return True
        return False

    def stop(self):
        if self.proc is None:
            return
        try:
            self.guest("shutdown", "the approvals check is done with this run")
            self.proc.wait(timeout=20)
        except Exception:
            self.proc.kill()  # this check's own session, by its handle
        self.proc = None

    def guest(self, *args, who="check", timeout=None):
        cmd = [sys.executable, "-B", GUEST, "--home", self.home, "--as", who]
        if timeout is not None:
            cmd += ["--timeout", str(timeout)]
        r = subprocess.run(cmd + list(args), capture_output=True, text=True)
        return r.stdout + r.stderr

    def guest_later(self, *args, timeout=20):
        cmd = [sys.executable, "-B", GUEST, "--home", self.home, "--as", "check", "--timeout",
               str(timeout)] + list(args)
        return subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)

    def asked(self):
        """The questions the person was asked, by name, in order."""
        if self.person:
            return [name for _, _, name in self.questions]
        try:
            with open(self.answers + ".asked", encoding="utf-8") as f:
                return [line.split()[1] for line in f if line.strip()]
        except OSError:
            return []

    def answer(self, name, choice):
        if self.person:
            return self.person.answers(name, choice) or print("        (nothing was pressed for %s: %s)" % (name, self.person.sees()))
        with open(self.answers, "a", encoding="utf-8") as f:
            f.write("%s %s\n" % (name, choice))

    def wait_asked(self, name, count, seconds=8):
        for _ in range(int(seconds * 20)):
            if self.asked().count(name) >= count:
                return True
            time.sleep(0.05)
        return False

    def rules(self):
        try:
            with open(os.path.join(self.home, "loom-authority.json"), encoding="utf-8") as f:
                # Loom's gated form: the document's fields under "fields" (loom-host writes it so).
                return {r["artifact"]: r for r in json.load(f)["fields"].get("rules", [])}
        except (OSError, ValueError, KeyError):
            return {}

    def running(self):
        s = self.guest("status")
        names = set()
        for line in s.splitlines():
            line = line.strip()
            if line.startswith("weave "):
                names.add("weave." + line.split()[1])
            elif line and not line.startswith(("session", "guests")):
                names.add(line.split()[0])
        return names

    def until(self, test, seconds=10):
        for _ in range(int(seconds * 10)):
            if test():
                return True
            time.sleep(0.1)
        return False

    def raw(self, who, credential, shape, fields, role="living.desk", timeout=3):
        """Say a shape to the session as a guest, by Loom's own client: what came back, in words."""
        with open(os.path.join(self.home, "door.json"), encoding="utf-8") as f:
            endpoint = json.load(f)["listen"]
        c = client.Connection(endpoint, credential, claimed=who + "+compat", admit_timeout=2.5)
        try:
            return "answered: %r" % (c.call(shape, fields, role=role, timeout=timeout),)
        except Exception as e:
            return "%s: %s" % (type(e).__name__, e)
        finally:
            c.close()


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--program",
                   default=os.path.join(where.built(), where.SESSION))
    p.add_argument("--core", default="",
                   help="a living-core.dll to run instead of the one beside it")
    p.add_argument("--piece",
                   default=os.path.join(where.checks(), where.system.library("check-piece")))
    p.add_argument("--weave",
                   default=os.path.join(where.checks(), where.system.library("check-weave")))
    p.add_argument("--port", default="7795")
    p.add_argument("--on", choices=("x11", "wayland"), help="Linux: answer in the real dialog, on such a display")
    a = p.parse_args()
    c = Check()
    home = tempfile.mkdtemp(prefix="weaveros-approvals-check-")
    display = person = None
    if a.on:
        import unseen
        display = unseen.KINDS[a.on]()
        person = unseen.Person(display, home)
    print("home: " + home)
    core = a.core or os.path.join(os.path.dirname(a.program), where.CORE)
    print("core: %s, built %s" % (core, time.strftime("%Y-%m-%d %H:%M:%S",
                                                       time.localtime(os.path.getmtime(core)))))
    libs = os.path.join(home, "libs")
    os.makedirs(libs)
    hello, hello2 = os.path.join(libs, "hello.dll"), os.path.join(libs, "hello2.dll")
    inbox, inbox2 = os.path.join(libs, "inbox.dll"), os.path.join(libs, "inbox2.dll")
    for src, to in ((a.piece, hello), (a.piece, hello2), (a.weave, inbox), (a.weave, inbox2)):
        shutil.copyfile(src, to)
    s = Session(a, home, a.port, person)
    try:
        # ---- developer mode: nothing asks; the seed asks once and records everything running ----
        c.that("a session in developer mode starts", s.start(ask=False))
        said = s.guest("load", "hello", hello)
        said += s.guest("load-weave", "inbox", inbox, "check.first")
        c.that("developer mode: a piece and a weave with no decision load, and nothing asks",
               "is loaded" in said and "'inbox' is loaded" in said and s.asked() == [],
               said + str(s.asked()))
        c.that("developer mode: what was let in is not recorded as decided", s.rules() == {},
               s.rules())
        seed = s.guest_later("approvals", "seed-running", "the check turns developer mode off")
        c.that("the seed asks the person once", s.wait_asked("seed", 1), s.asked())
        s.answer("seed", "allow")
        out = seed.communicate(timeout=30)[0]
        rules = s.rules()
        c.that("the seed's one answer records every piece and weave running, by its build",
               rules.get("hello", {}).get("content_id") == build_of(hello)
               and rules.get("weave.inbox", {}).get("content_id") == build_of(inbox)
               and all(r.get("may_run") for r in rules.values()) and "2 decision(s)" in out,
               out + json.dumps(rules))
        s.stop()

        # ---- developer mode off: what was seeded comes back without a question ----
        c.that("the session starts again without developer mode", s.start(ask=True))
        running = s.running()
        c.that("asking: what the seed allowed is brought back, asking nothing",
               {"hello", "weave.inbox"} <= running and s.asked() == ["seed"], (running, s.asked()))
        c.that("asking: a piece allowed by a decision speaks (its window has words)",
               s.until(lambda: "Count" in s.guest("read", "hello")), s.guest("read", "hello"))

        # ---- a load with no decision waits, and the guest is told ----
        said = s.guest("load", "hello2", hello2)
        c.that("asking: a load with no decision is told it waits for the person, who is asked",
               "waits for the person's decision" in said and s.wait_asked("hello2", 1),
               said + str(s.asked()))
        c.that("asking: it is not running while it waits", "hello2" not in s.running(), s.running())
        listed = s.guest("approvals", "list")
        c.that("approvals list shows the request, new, with its build",
               "the piece 'hello2'" in listed and build_of(hello2)[:8] in listed
               and "new" in listed,
               listed)

        # ---- no guest can answer for the person ----
        waiting = s.guest_later("approvals", "wait", "hello2", timeout=4)
        time.sleep(0.5)
        tries = [s.raw("other", "o", "living.Answered", {"name": "hello2", "ok": True,
                                                         "words": "allowed, says a guest"}),
                 s.raw("other", "o", "living.Approve", {"name": "hello2", "choice": "allow"}),
                 s.raw("other", "o", "zen.host.AuthoritySync", {"artifact": "hello2"}),
                 s.raw("check", "c", "living.Answered", {"name": "hello2", "ok": True,
                                                         "words": "me too"})]
        print("        (what the guests' tries got: %s)" % "; ".join(t[:90] for t in tries))
        out = waiting.communicate(timeout=15)[0]
        c.that("a guest's word of an answer is refused; a waiting guest is not told it was allowed",
               "CapabilityDenied" in tries[0] and "allowed, says a guest" not in out
               and "me too" not in out, str(tries) + " / " + out)
        c.that("no shape a guest sends decides: hello2 has no decision and is not running",
               "hello2" not in s.rules() and "hello2" not in s.running()
               and s.asked().count("hello2") == 1, (tries, s.rules().keys(), s.running()))

        # ---- Allow: it loads, and the decision is in the file ----
        waiting = s.guest_later("approvals", "wait", "hello2", timeout=20)
        time.sleep(0.5)
        s.answer("hello2", "allow")
        out = waiting.communicate(timeout=30)[0]
        r = s.rules().get("hello2", {})
        c.that("Allow: the waiting guest hears it, it loads, its build is in loom-authority.json",
               "allowed this build" in out and "hello2" in s.running() and r.get("may_run")
               and r.get("content_id") == build_of(hello2), out + json.dumps(r))
        c.that("Allow: the allowed piece speaks",
               s.until(lambda: "Count" in s.guest("read", "hello2")), s.guest("read", "hello2"))

        # ---- a rebuild of an allowed build asks again; the old code goes on ----
        rebuild(hello2)
        said = s.guest("reload", "hello2")
        c.that("a rebuild of an allowed build asks again, and the old code goes on",
               "waits for the person's decision" in said and "a rebuild" in said
               and s.wait_asked("hello2", 2) and "hello2" in s.running(), said + str(s.asked()))
        s.answer("hello2", "allow")
        c.that("allowed, the rebuild runs and its build is the one pinned",
               s.until(lambda: s.rules().get("hello2", {}).get("content_id") == build_of(hello2)),
               s.rules().get("hello2"))

        # ---- "rebuilds until": a day of rebuilds asks once ----
        rebuild(hello2)
        said = s.guest("reload", "hello2")
        c.that("the next rebuild asks again", s.wait_asked("hello2", 3), said + str(s.asked()))
        s.answer("hello2", "rebuilds")
        c.that("answered \"rebuilds until\", it runs; the allowance is kept beside the decisions",
               s.until(lambda: s.rules().get("hello2", {}).get("content_id") == build_of(hello2))
               and os.path.exists(os.path.join(home, "approvals.json")), s.rules().get("hello2"))
        rebuild(hello2)
        said = s.guest("reload", "hello2")
        time.sleep(0.5)
        c.that("under \"rebuilds until\", a rebuild runs without asking, and its build is recorded",
               "new code is running" in said and s.asked().count("hello2") == 3
               and s.rules().get("hello2", {}).get("content_id") == build_of(hello2),
               said + str(s.asked()) + json.dumps(s.rules().get("hello2")))

        # ---- Deny: refused, and it stays refused ----
        said = s.guest("load-weave", "inbox2", inbox2, "check.second")
        c.that("a weave with no decision waits too", "waits for the person's decision" in said
               and s.wait_asked("inbox2", 1), said + str(s.asked()))
        waiting = s.guest_later("approvals", "wait", "inbox2", timeout=20)
        time.sleep(0.5)
        s.answer("inbox2", "deny")
        out = waiting.communicate(timeout=30)[0]
        r = s.rules().get("weave.inbox2", {})
        c.that("Deny: it is refused, and the denial is in loom-authority.json",
               "denied" in out and "inbox2" not in s.guest("status") and r and not r.get("may_run"),
               out + json.dumps(r))
        said = s.guest("load-weave", "inbox2", inbox2, "check.second")
        time.sleep(0.5)
        c.that("denied, a load again is refused at once and asks nothing",
               "denied" in said and s.asked().count("inbox2") == 1, said + str(s.asked()))

        # ---- a new core asks too ----
        copy = os.path.join(home, "core-copy.dll")
        shutil.copyfile(core, copy)

        def core_since():
            st = s.guest("status")
            return st.split("running since")[1][:20] if "running since" in st else ""

        before = core_since()
        said = s.guest("hand-over", copy, "the check asks for a new core")
        c.that("a hand-over to a new core waits for the person",
               "waits for the person's decision" in said and s.wait_asked("core", 1),
               said + str(s.asked()))
        s.answer("core", "allow")
        c.that("allowed, the new core takes over, and what ran goes on",
               s.until(lambda: core_since() not in ("", before), 20)
               and {"hello", "hello2", "weave.inbox"} <= s.running(), s.guest("status"))
        s.stop()

        # ---- restarted: what was allowed loads with no question; what was denied stays out ----
        asked = len(s.asked())
        c.that("the session starts again", s.start(ask=True))
        running = s.running()
        c.that("restarted: what was allowed loads with no question, what was denied stays out",
               {"hello", "hello2", "weave.inbox"} <= running and "weave.inbox2" not in running
               and len(s.asked()) == asked, (running, s.asked()))
        s.stop()

        # ---- the seam is for a test session alone ----
        other = tempfile.mkdtemp(prefix="weaveros-approvals-seam-")
        with open(os.path.join(other, "guests.json"), "w") as f:
            json.dump({"listen": str(int(a.port) + 1), "guests": []}, f)
        answers = os.path.join(other, "a.txt")
        for args, what in (([], "without --headless"),
                           (["--headless"], "in a home a keeper keeps")):
            if "keeper" in what:
                with open(os.path.join(other, "keeper.json"), "w") as f:
                    f.write("{}")
            cmd = [a.program, "--home", other, "--approvals-answer-file", answers] + args
            if a.core:
                cmd += ["--core", a.core]
            # It is refused before it opens a window; on Linux it looks for a display all the same, and is given none.
            started = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                       env=None if where.system.WINDOWS else dict(os.environ, SDL_VIDEO_DRIVER="dummy"))
            try:
                text = started.communicate(timeout=20)[0]
                code = started.returncode
            except subprocess.TimeoutExpired:
                started.kill()  # this check's own start, by its handle
                text, code = started.communicate()[0], "still running"
            c.that("the answer file is refused " + what, code == 1 and "test session" in text,
                   "%s %s" % (code, text))
    finally:
        s.stop()
        if display:
            display.end()
    print("%d of %d held" % (c.held, c.held + c.failed))
    return 0 if c.failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
