"""Who may read a letter, tried end to end: a session of its own in a fresh home, headless, on a
port of its own, whose guests are `check` and `ada`, with a weave loaded that hears of every letter
and asks for one when told to (core/mail/mail_listener.cpp). A letter is for its readers: the
weave hears that one was kept and never its words, and is handed one only when it names someone
the session has no reader for. Run it after changing session/mail.cpp or core/mail, with the
listener built (`cmake --build build --config Release --target mail-listener`):

    python kit/checks/letters.py [--program <living-session>]
                                 [--listener <mail-listener>]
                                 [--port 7794]

It prints each check and ends with how many held; the exit code is 0 only when all did. The home
is made under %TEMP% and left there for a look afterwards.
"""
import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
GUEST = os.path.join(REPO, "kit", "guest", "guest.py")
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(REPO, "kit"))
import where  # noqa: E402

sys.path.insert(0, os.path.join(REPO, "kit", "mcp"))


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


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--program",
                   default=os.path.join(where.built(), where.SESSION))
    p.add_argument("--listener", default=where.mail_listener())
    p.add_argument("--port", default="7794")
    a = p.parse_args()
    for need, target in ((a.program, "living-session"), (a.listener, "mail-listener")):
        if not os.path.exists(need):
            print("letters: %s is not there; build it: cmake --build build --config Release "
                  "--target %s" % (need, target), file=sys.stderr)
            return 2
    home = tempfile.mkdtemp(prefix="weaveros-letters-check-")
    with open(os.path.join(home, "guests.json"), "w") as f:
        json.dump({"listen": a.port, "guests": [{"name": "check", "credential": "check"},
                                                {"name": "ada", "credential": "ada"}]}, f)

    def guest(*args, who="check"):
        r = subprocess.run([sys.executable, "-B", GUEST, "--home", home, "--as", who, *args],
                           capture_output=True, text=True)
        return r.stdout + r.stderr

    import agent  # the MCP's own client, for asking a role

    def heard():
        a = loom.call("check.mail.Say", {}, "check.listener", timeout=10).fields
        return a["kept"], a["handed"]

    def post(to, words):
        """A letter posted: its number, and what its writer was told."""
        said = guest("post", to, words)
        return int(re.search(r"letter (\d+) kept", said).group(1)), said

    def hand(n):
        """What the weave is given when it asks for letter n."""
        loom.call("check.mail.AskFor", {"n": n}, "check.listener", fire=True)
        time.sleep(0.5)
        return heard()[1][-1]

    c = Check()
    print("home: " + home)
    session = subprocess.Popen([a.program, "--home", home, "--headless", "--developer"],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        for _ in range(60):
            time.sleep(0.25)
            if os.path.exists(os.path.join(home, "door.json")) and "pid" in guest("status"):
                break
        said = guest("load-weave", "listener", a.listener, "check.listener")
        c.that("a weave that hears of letters is loaded", "is loaded at" in said, said)
        loom = agent.Loom(home, "check", credential="check")

        n, _ = post("ada", "secret-one")
        kept = heard()[0]
        c.that("it hears that a letter to ada was kept", len(kept) == 1 and "ada" in kept[0], kept)
        c.that("and never its words", "secret-one" not in json.dumps(heard()), kept)
        got = hand(n)
        c.that("asking for it is refused, in words",
               "is for its readers" in got and "secret-one" not in got, got)
        n, _ = post("all", "secret-two")
        got = hand(n)
        c.that("so is one to all", "is for its readers" in got and "secret-two" not in got, got)
        n, _ = post("listener", "secret-three")
        got = hand(n)
        c.that("so is one to a weave", "is for its readers" in got and "secret-three" not in got,
               got)
        n, _ = post("edsger", "for-him-one")
        got = hand(n)
        c.that("one to edsger, who is no reader here, is handed", "for-him-one" in got, got)
        n, _ = post("ada,edsger", "for-him-two")
        got = hand(n)
        c.that("one to ada and edsger is handed: it names one who is none",
               "for-him-two" in got, got)
        got = hand(999)
        c.that("one that is not there is refused", "there is no letter 999" in got, got)
        got = loom.call("living.mail.Hand", {"n": n}, "living.mail", timeout=10).fields
        c.that("a guest is handed none", not got["ok"] and "for-him" not in str(got), got)
        c.that("no words of any came in what was published",
               not re.search("secret|for-him", json.dumps(heard()[0])), heard()[0])
        c.that("ada reads its own", "secret-one" in guest("mail", who="ada"))
        guest("mail", "--wait", who="ada")  # what there is until now
        guest("post", "all", "from-ada-herself", who="ada")
        waits = subprocess.Popen([sys.executable, "-B", GUEST, "--home", home, "--as", "ada", "mail", "--wait"], stdout=subprocess.PIPE, text=True)
        time.sleep(1.5)
        c.that("a letter one wrote oneself ends no wait", waits.poll() is None, waits.poll())
        post("ada", "for-ada-now")
        try:
            got = waits.communicate(timeout=15)[0]
        except subprocess.TimeoutExpired:
            waits.kill()
            got = "it went on waiting"
        c.that("another's does, and is all that is shown", "for-ada-now" in got and "from-ada-herself" not in got, got)


        # ---- how much of it ----
        def says(role, shape, **fields):
            try:
                return repr(loom.call(shape, fields, role, timeout=30).fields)[:300]
            except Exception as e:  # noqa: BLE001
                return "%s: %s" % (type(e).__name__, str(e)[:300])
        size = lambda *at: os.path.getsize(os.path.join(home, *at)) if os.path.exists(os.path.join(home, *at)) else 0  # noqa: E731
        much = "x" * 3_000_000
        before = size("mail", "letters.json")
        said = [says("living.mail", "living.mail.Post", **{"to": "ada", "about": "", "text": "short", "tag": 0, **f}) for f in ({"text": much}, {"about": much}, {"to": "ada " * 700_000})]
        c.that("a letter is not made long by what is around its words", all("at most" in x for x in said) and size("mail", "letters.json") == before, (said, size("mail", "letters.json")))
        before = size("session.log")
        said = says("living.log", "living.log.Write", of="", words=much, tag=0)
        c.that("nor does a note fill the log", "at most" in said and size("session.log") - before < 2000, (said, size("session.log") - before))
        says("living.lock", "living.lock.Take", why=much, minutes=1, while_connected=False, take_over=False, tag=0)
        guest("load", "busy", os.path.join(where.checks(), where.system.library("check-piece")))
        said = says("living.desk", "living.Do", piece="busy", doing=["press:Space"] * 6000)
        c.that("nor is a piece given more to do than it does within minutes", "is the most" in said, said)
        # The core that runs, once more: nobody here is a person, so anybody may ask for that.
        says("living.desk", "living.HandOver", why=much, core=os.path.join(os.path.dirname(a.program), where.CORE))
        time.sleep(3)
        c.that("nor why somebody does something", size("session.log") - before < 40_000 and size("lock.json") < 2000, (size("session.log") - before, size("lock.json")))
    finally:
        session.kill()
        session.wait()
    print("%d of %d held" % (c.held, c.held + c.failed))
    return 0 if c.failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
