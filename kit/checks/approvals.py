"""The person's approvals, tried end to end: a session of its own in a fresh home, headless, on a
port of its own, its dialog answered by the test seam (`--approvals-answer-file`), which a test
session alone honours. Run it after changing session/approvals.cpp, asker.cpp or the desk.

In `x11` and `wayland` the answers are pressed in the session's real dialog on Linux, on a display that no screen shows
(unseen.py), and not read from a file.

In developer mode nothing asks, and the seed records everything running after one answer. Without
it: a load with no decision waits and its guest is told; no guest can answer for the person;
Allow loads it, and the decision is in the file and holds across a restart; a rebuild asks again,
unless "rebuilds until" was chosen; Deny refuses and stays refused; a new core asks
too.
"""
CHECK = {"seconds": 40, "parts": {"file": {}, "x11": {"needs": ["linux", "x11"]}, "wayland": {"needs": ["linux", "wayland"]}}}

import json
import os
import shutil
import subprocess
import sys
import threading
import time

from trial import GUEST, PIECE, PROGRAM, WEAVE, Check, Trial, build_of, client, own, rebuild, until, where


class Session(Trial):
    """One whose guests are `check` and `other`, and which it is `check` that speaks to."""

    def __init__(self, display=None):
        super().__init__("approvals", guests=("check", "other"))
        self.dialog, self.questions = None, []  # those seen in the dialog, as (session's process, number, name)
        if display:
            import unseen
            self.dialog = unseen.Person(display, self.home)
            self.env, self.asks = self.dialog.env, []
            threading.Thread(target=self.watch, daemon=True).start()

    def watch(self):
        """Writes down each question as it comes up in the real dialog."""
        while True:
            told = self.dialog.sees()
            if told and self.proc and (self.proc.pid, told["question"], told["key"]) not in self.questions:
                self.questions.append((self.proc.pid, told["question"], told["key"]))
            time.sleep(0.03)

    def asked(self):
        return [name for _, _, name in self.questions] if self.dialog else super().asked()

    def answer(self, name, choice):
        if not self.dialog:
            super().answer(name, choice)
        elif not self.dialog.answers(name, choice):
            print("        (nothing was pressed for %s: %s)" % (name, self.dialog.sees()))

    def guest(self, *args, who="check", **how):
        return super().guest(*args, who=who, **how)

    def guest_later(self, *args, timeout=20):
        return subprocess.Popen([sys.executable, "-B", GUEST, "--home", self.home, "--as", "check", "--timeout", str(timeout), *args],
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)

    def wait_asked(self, name, count, seconds=8):
        return until(lambda: self.asked().count(name) >= count, seconds)

    def come_in(self, who):
        return client.Connection(json.loads(self.read("door.json"))["listen"], "secret-of-" + who, claimed=who + "+compat", admit_timeout=20)

    def waits(self, name):
        """A guest that waits for the person's answer about it, from now on. What this gives says what it was told; and, when
        it is asked for `nothing`, whether it was told nothing for a moment."""
        c = self.come_in("check")
        mine = c.ask("living.AwaitApproval", {"name": name}, role="living.desk")
        c.call("living.AskStatus", {}, role="living.desk")  # what one says is heard in its order, so it waits by now

        def told(nothing=False):
            try:
                if nothing:
                    return own.stays(lambda: (c.poll(0.05), not c.done(mine))[1], 1)
                until(lambda: (c.poll(0.05), c.done(mine))[1], 10, 0)
                a = c.wait(mine, 0.1)
                return a.get("reason") if a.shape == "zen.Refused" else a["value"]
            finally:
                c.close()
        return told

    def running(self):
        names = set()
        for line in map(str.strip, self.guest("status").splitlines()):
            if line.startswith("weave "):
                names.add("weave." + line.split()[1])
            elif line and not line.startswith(("session", "guests")):
                names.add(line.split()[0])
        return names

    def raw(self, who, shape, fields):
        """Say a shape to the session's desk as a guest, by Loom's own client: what came back, in words."""
        c = self.come_in(who)
        try:
            return "answered: %r" % (c.call(shape, fields, role="living.desk", timeout=3),)
        except Exception as e:  # noqa: BLE001 - what it is told is what is asked here
            return "%s: %s" % (type(e).__name__, e)
        finally:
            c.close()


def main():
    kind, display = own.part({"file": None, "x11": "x11", "wayland": "wayland"})[1], None
    if kind:
        import unseen
        display = unseen.KINDS[kind]()
    c, s = Check(), Session(display)
    home, core = s.home, os.path.join(os.path.dirname(PROGRAM), where.CORE)
    hello, hello2 = s.lib(PIECE, "hello.dll"), s.lib(PIECE, "hello2.dll")
    inbox, inbox2 = s.lib(WEAVE, "inbox.dll"), s.lib(WEAVE, "inbox2.dll")
    try:
        # ---- developer mode: nothing asks; the seed asks once and records everything running ----
        c.that("a session in developer mode starts", s.start(*s.asks))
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
        out = seed.communicate(timeout=60)[0]
        rules = s.rules()
        c.that("the seed's one answer records every piece and weave running, by its build",
               rules.get("hello", {}).get("content_id") == build_of(hello)
               and rules.get("weave.inbox", {}).get("content_id") == build_of(inbox)
               and all(r.get("may_run") for r in rules.values()) and "2 decision(s)" in out,
               out + json.dumps(rules))

        # ---- a program's press in the dialog: asking.py has what comes of it where it is told from a person's ----
        said = [s.guest("presses", "allow"), "since" in s.guest("approvals", "list").split("waiting for")[0]]
        c.that("that programs may press in the dialog is said by a person, and on Windows it cannot be said at all",
               ("nothing here tells a program's press from yours" if os.name == "nt" else "only a person") in said[0] and not said[1], said)
        s.stop()

        # ---- developer mode off: what was seeded comes back without a question ----
        c.that("the session starts again without developer mode", s.start(asking=True))
        running = s.running()
        c.that("asking: what the seed allowed is brought back, asking nothing",
               {"hello", "weave.inbox"} <= running and s.asked() == ["seed"], (running, s.asked()))
        c.that("asking: a piece allowed by a decision speaks (its window has words)",
               until(lambda: "Count" in s.guest("read", "hello")), s.guest("read", "hello"))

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
        waiting = s.waits("hello2")
        tries = [s.raw("other", "living.Answered", {"name": "hello2", "ok": True,
                                                         "words": "allowed, says a guest"}),
                 s.raw("other", "living.Approve", {"name": "hello2", "choice": "allow"}),
                 s.raw("other", "zen.host.AuthoritySync", {"artifact": "hello2"}),
                 s.raw("check", "living.Answered", {"name": "hello2", "ok": True,
                                                         "words": "me too"})]
        print("        (what the guests' tries got: %s)" % "; ".join(t[:90] for t in tries))
        silent = waiting(nothing=True)
        c.that("a guest's word of an answer is refused; a waiting guest is not told it was allowed",
               "CapabilityDenied" in tries[0] and silent, tries)
        c.that("no shape a guest sends decides: hello2 has no decision and is not running",
               "hello2" not in s.rules() and "hello2" not in s.running()
               and s.asked().count("hello2") == 1, (tries, s.rules().keys(), s.running()))

        # ---- Allow: it loads, and the decision is in the file ----
        waiting = s.waits("hello2")
        s.answer("hello2", "allow")
        out = str(waiting())
        r = s.rules().get("hello2", {})
        c.that("Allow: the waiting guest hears it, it loads, its build is in loom-authority.json",
               "allowed this build" in out and "hello2" in s.running() and r.get("may_run")
               and r.get("content_id") == build_of(hello2), out + json.dumps(r))
        c.that("Allow: the allowed piece speaks",
               until(lambda: "Count" in s.guest("read", "hello2")), s.guest("read", "hello2"))

        # ---- a rebuild of an allowed build asks again; the old code goes on ----
        rebuild(hello2)
        said = s.guest("reload", "hello2")
        c.that("a rebuild of an allowed build asks again, and the old code goes on",
               "waits for the person's decision" in said and "a rebuild" in said
               and s.wait_asked("hello2", 2) and "hello2" in s.running(), said + str(s.asked()))
        s.answer("hello2", "allow")
        c.that("allowed, the rebuild runs and its build is the one pinned",
               until(lambda: s.rules().get("hello2", {}).get("content_id") == build_of(hello2)),
               s.rules().get("hello2"))

        # ---- "rebuilds until": a day of rebuilds asks once ----
        rebuild(hello2)
        said = s.guest("reload", "hello2")
        c.that("the next rebuild asks again", s.wait_asked("hello2", 3), said + str(s.asked()))
        s.answer("hello2", "rebuilds")
        c.that("answered \"rebuilds until\", it runs; the allowance is kept beside the decisions",
               until(lambda: s.rules().get("hello2", {}).get("content_id") == build_of(hello2))
               and os.path.exists(os.path.join(home, "approvals.json")), s.rules().get("hello2"))
        rebuild(hello2)
        said = s.guest("reload", "hello2")
        c.that("under \"rebuilds until\", a rebuild runs without asking, and its build is recorded",
               "new code is running" in said and s.asked().count("hello2") == 3
               and s.rules().get("hello2", {}).get("content_id") == build_of(hello2),
               said + str(s.asked()) + json.dumps(s.rules().get("hello2")))

        # ---- Deny: refused, and it stays refused ----
        said = s.guest("load-weave", "inbox2", inbox2, "check.second")
        c.that("a weave with no decision waits too", "waits for the person's decision" in said
               and s.wait_asked("inbox2", 1), said + str(s.asked()))
        waiting = s.waits("inbox2")
        s.answer("inbox2", "deny")
        out = str(waiting())
        r = s.rules().get("weave.inbox2", {})
        c.that("Deny: it is refused, and the denial is in loom-authority.json",
               "denied" in out and "inbox2" not in s.guest("status") and r and not r.get("may_run"),
               out + json.dumps(r))
        said = s.guest("load-weave", "inbox2", inbox2, "check.second")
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
               until(lambda: core_since() not in ("", before), 20)
               and {"hello", "hello2", "weave.inbox"} <= s.running(), s.guest("status"))
        s.stop()

        # ---- restarted: what was allowed loads with no question; what was denied stays out ----
        asked = len(s.asked())
        c.that("the session starts again", s.start(asking=True))
        running = s.running()
        c.that("restarted: what was allowed loads with no question, what was denied stays out",
               {"hello", "hello2", "weave.inbox"} <= running and "weave.inbox2" not in running
               and len(s.asked()) == asked, (running, s.asked()))
        s.stop()

        # ---- the seam is for a test session alone ----
        other = own.folder("seam")
        with open(os.path.join(other, "guests.json"), "w") as f:
            json.dump({"listen": str(own.port()), "guests": []}, f)
        answers = os.path.join(other, "a.txt")
        for args, what in (([], "without --headless"),
                           (["--headless"], "in a home a keeper keeps")):
            if "keeper" in what:
                with open(os.path.join(other, "keeper.json"), "w") as f:
                    f.write("{}")
            started = subprocess.Popen([PROGRAM, "--home", other, "--approvals-answer-file", answers] + args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                       text=True, env={**os.environ, "SDL_VIDEO_DRIVER": "dummy"})  # it comes to that also where there is no display
            try:
                text = started.communicate(timeout=60)[0]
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
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
