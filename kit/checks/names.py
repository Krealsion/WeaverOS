"""names: a guest is one, however its name is written: `vision`, `Vision` and `VISION`. A letter that is sent to the one is
the other's, is said to be, and wakes them; so is one that was sent before that was so. The lock, a hold, a person's log and
an agent's tools know them by any of these. And a letter to a name that nobody has is said to be one, before all else.

For session/mail.cpp, core/mail, and what else of the session and the kit is asked by a guest's name.
"""
CHECK = {"seconds": 60}

import json
import os
import subprocess
import sys

import trial
from trial import GUEST, REPO, client, own, until, where

THEN = [("Joshua", "vision", "the first answer"), ("Joshua", "vision", "the second answer"), ("ada", "Vision", "read long ago"), ("Joshua", "ada,VISION", "to both"),
        ("Vision", "joshua", "a question")]


def main():
    c = trial.Check()
    s = trial.Trial("names", guests=("Vision", "ada", "Joshua"))
    rows = json.loads(s.read("guests.json"))
    rows["guests"][2].update(person=True, readers=["vision"])
    s.write("guests.json", rows)
    # As the sessions of before left it: each took `vision` for somebody else, and moved Vision past it.
    os.makedirs(os.path.join(s.home, "mail"))
    s.write(os.path.join("mail", "letters.json"), {"last": 5, "cursors": {"Vision": 5, "ada": 5, "Joshua": 5}, "letters": [
        {"n": n, "from": a, "to": to, "about": "Timeline" if n == 5 else "", "text": words, "at": "2026-12-24 09:0%d:00" % n} for n, (a, to, words) in enumerate(THEN, 1)]})

    def lock(*args):
        r = subprocess.run([sys.executable, "-B", os.path.join(REPO, "kit", "lock.py"), *args, "--home", s.home], capture_output=True, text=True, encoding="utf-8", timeout=60)
        return r.stdout + r.stderr

    def kept(name):
        try:
            return json.loads(s.read(name))
        except ValueError:
            return {}

    def tool(who, name, **args):
        """What the agents' own server says to one line."""
        asks = [{"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}}, {"jsonrpc": "2.0", "id": 2, "method": "tools/call", "params": {"name": name, "arguments": args}}]
        r = subprocess.run([sys.executable, "-B", os.path.join(REPO, "kit", "mcp", "loom_mcp.py"), "--as", who, "--shared", s.home, "--shared-only", "--own", os.path.join(s.home, "own")],
                           input="".join(json.dumps(a) + "\n" for a in asks), capture_output=True, text=True, encoding="utf-8", timeout=90)
        answers = [json.loads(line) for line in r.stdout.splitlines()]
        return next((a["result"]["content"][0]["text"] for a in answers if a.get("id") == 2), r.stdout + r.stderr)

    # ---- before the session is up ----
    lock("take", "--as", "VISION", "--why", "while it is down")
    c.that("while the session is down the lock is taken by the name that the guests file has", kept("lock.json").get("who") == "Vision", kept("lock.json"))
    s.write("lock.json", {**kept("lock.json"), "who": "vision"})  # as it was written before that
    if not s.start():
        raise RuntimeError(s.read("said.txt"))
    door = json.loads(s.read("door.json"))["listen"]
    try:
        # ---- what lies there from before ----
        waits = lambda who: client.Connection(door, "secret-of-" + who, claimed=who + "+compat")  # noqa: E731
        asked = waits("Joshua")
        said = asked.call("living.mail.Unread", {"tag": 0}, role="living.mail")["words"]
        c.that("whoever wrote to another spelling of a name hears that it is not read", "#1 by vision" in said and "#2 by vision" in said and "#4 by VISION" in said, said)
        hears = waits("Vision")
        got = hears.call("living.mail.Listen", {"wakes": True, "tag": 0}, role="living.mail")
        c.that("who is meant is told how many wait for them", got["unread"] == 3, got.fields)
        look = lambda who: s.guest("mail", "--wait", who=who, seconds=30)  # noqa: E731
        got = look("Vision")
        c.that("and is handed each of them, and nothing else", all(words in got for words in ("the first answer", "the second answer", "to both")) and "long ago" not in got and "a question" not in got, got)
        got = hears.call("living.mail.Take", {"since": -1, "about": "", "tag": 0}, role="living.mail")
        c.that("once", got["letters"] == [] and got["next"] == 5, got.fields)
        said = asked.call("living.mail.Unread", {"tag": 0}, role="living.mail")["words"]
        c.that("and whoever wrote them hears no more that they wait", said == "", said)
        c.that("the name is written down as the guest has it", [x["to"] for x in kept(os.path.join("mail", "letters.json"))["letters"]] == ["Vision", "Vision", "Vision", "ada,Vision", "joshua"],
               kept(os.path.join("mail", "letters.json"))["letters"])
        c.that("what is a conversation is one too", "a question" in s.guest("mail", "--about", "timeline"), s.guest("mail", "--about", "timeline"))

        # ---- what is sent now ----
        said = s.guest("post", "vision", "and one that is new", who="Joshua")
        came = lambda: (hears.poll(0.05), [hears.decode(x.payload)[2] for x in hears.unsolicited])[1]  # noqa: E731
        c.that("a letter wakes who is meant, and says so by their name", "it wakes Vision" in said and "waits for them" not in said, said)
        c.that("it comes to them at once", until(lambda: "and one that is new" in repr(came()), 5), came())
        s.guest("post", "ADA, vision", "to two")
        c.that("one to two goes to both, as each is called", "ada -> ada, Vision: to two" in s.guest("mail", who="Vision"), s.guest("mail", who="Vision"))
        s.guest("post", "ALL", "to everyone")
        c.that("and one to all to everyone", "ada -> all: to everyone" in s.guest("mail", who="Joshua"), s.guest("mail", who="Joshua"))
        s.guest("load-weave", "Listener", where.mail_listener(), "check.listener")
        s.guest("post", "listener", "to a weave")
        c.that("one to a weave names it as it is loaded", "ada -> Listener: to a weave" in s.guest("mail"), s.guest("mail"))
        hears.close(), asked.close()
        gone = until(lambda: "not here now, it waits for them: Vision" in s.guest("post", "vision", "are you there?"), 8)
        c.that("who is away is said by their name too", gone, s.guest("post", "vision", "are you there?"))

        # ---- to nobody ----
        said = s.guest("post", "visoin,joshua", "hello")
        c.that("that nobody has the name is said first, and who there is", " kept, but nobody here is called 'visoin', so nobody reads that until somebody is (the guests: Joshua, Vision, ada); not here now, it waits for them: Joshua" in said, said)
        stands = waits("ada")  # and nobody comes in after this, for whom the file would be read again
        s.write("guests.json", {**rows, "guests": rows["guests"] + [{"name": "Linus", "credential": "secret-of-linus"}, {"name": "ALL", "credential": "x"}]})
        said = stands.call("living.mail.Post", {"to": "linus", "about": "", "text": "welcome", "tag": 0}, role="living.mail")["words"]
        stands.close()
        c.that("somebody who was let in since is somebody", "nobody" not in said and "it waits for them: Linus" in said, said)
        c.that("and nobody is let in by a name that means everyone", "'ALL' in guests.json is passed over" in s.guest("notes") and where.keep("add", s.home, "All")[0] == 1, where.keep("add", s.home, "All"))

        # ---- the tools of an agent that writes its own name otherwise ----
        s.guest("post", "vision", "for the house", who="Joshua")
        s.guest("post", "ada", "from me", who="Vision")
        got = tool("VISION", "inbox")
        c.that("an agent's own tools know it", "for the house" in got and "from me" not in got, got)

        # ---- the lock ----
        said = lock("take", "--as", "vision", "--why", "goes on")
        c.that("whose lock it is does not hang on that either", "you hold it already" in said and kept("lock.json").get("by") == "living.lock" and kept("lock.json").get("who") == "Vision", (said, kept("lock.json")))
        s.write("lock.json", {**kept("lock.json"), "who": "vision", "while_connected": True, "until_at": 0})
        still = waits("Vision")
        c.that("it is held for as long as they are connected", own.stays(lambda: kept("lock.json").get("who") == "vision", 18, 0.5), s.read("lock.log"))
        still.close()
        c.that("and they give it back", "given back" in lock("release", "--as", "VISION") and not s.read("lock.json"), s.read("lock.log"))

        # ---- a person's log, and a hold ----
        said = [s.guest("log", "note", "mine alone", "--of", "joshua", who="Joshua"), s.guest("log", "--of", "JOSHUA", who="Vision")]
        c.that("a person's log is theirs, and its readers may read it", all("mine alone" in x for x in said) and "no log of" in s.guest("log", "--of", "joshua"), said)
        logs = [name for _, _, names in os.walk(os.path.join(s.home, "private")) for name in names]
        c.that("it is one log", logs == ["Joshua.log"], logs)
        said = s.guest("hold", "vision", "a try", who="Joshua")
        c.that("a hold is on who is meant", "'Vision' is held" in said and "you are held" in s.guest("status", who="Vision"), said)
        said = s.guest("hold", "All", who="Joshua")
        c.that("and one on all is on every agent", "every agent is held" in said and "you are held" in s.guest("status"), said)
        said = s.guest("hold", "joshua", who="Joshua")
        c.that("and none on a person", "is a person" in said, said)
    finally:
        s.stop()
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
