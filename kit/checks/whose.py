"""Whose an answer is, and what it covers: the rules behind the dialog that nobody sees. The person's
"rebuilds" is for the guest they read about and nobody else; their answer goes to what they were shown;
a denial holds, whoever has left; nothing is called what a guest is. Run it after changing
session/approvals.cpp, or load and reload in session.cpp:

    python kit/checks/whose.py [--port 7788]

It prints each check and ends with how many held; the exit code is 0 only when all did. The homes are
made under %TEMP% and left there for a look afterwards.
"""
import argparse
import json
import os
import time

from trial import PIECE, WEAVE, PROGRAM, Check, Trial, build_of, client, no_library, rebuild, until, where


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--port", default="7788")
    a = p.parse_args()
    c = Check()
    s = Trial(a.port, "whose")
    print("home: " + s.home)
    try:
        c.that("the session starts", s.start(asking=True))
        said = s.guest("status", more=("--credential", "guessed"))
        c.that("a guest with a wrong secret is not let in", "did not admit" in said, said)

        # ---- closed, or "not now": nothing is decided ----
        counter = s.lib(PIECE, "counter.dll")
        s.guest("load", "counter", counter)
        s.answer("counter", "notnow")
        said = s.guest("approvals", "wait", "counter")
        c.that("\"not now\" decides nothing, and nothing runs",
               s.rules() == {} and not s.runs("counter"), said)

        # ---- "rebuilds" is for one guest ----
        s.guest("load", "counter", counter)
        s.answer("counter", "rebuilds")
        c.that("ada's piece runs, its rebuilds allowed", until(lambda: s.runs("counter")), s.guest("status"))
        theirs = s.lib(PIECE, "graces.dll")
        rebuild(theirs)
        asked = len(s.asked())
        said = s.guest("reload", "counter", theirs, who="grace")
        c.that("grace's library under ada's piece is asked about", "waits for the person" in said
               and until(lambda: len(s.asked()) == asked + 1), said)
        s.answer("counter", "deny")
        until(lambda: not s.rules()["counter"]["may_run"])
        c.that("denied, ada's code goes on", s.runs("counter"), s.guest("status"))
        rebuild(counter)
        said = s.guest("reload", "counter")
        c.that("and the rebuilds that were allowed before do not go over that", "denied" in said and not s.rules()["counter"]["may_run"], said)
        s.stop()

        # ---- while the person reads about ada's, grace's is not put in its place ----
        s = Trial(a.port, "whose")
        s.start(asking=True)
        mine, theirs = s.lib(PIECE, "mine.dll"), s.lib(PIECE, "graces.dll")
        rebuild(theirs)
        s.guest("load", "garden", mine)
        said = s.guest("load", "garden", theirs, who="grace")
        c.that("grace is told that the person is being asked about ada's", "asked about ada's" in said, said)
        s.answer("garden", "rebuilds")
        until(lambda: s.runs("garden"))
        c.that("the answer is ada's: hers runs, and the rebuilds are hers",
               s.rules()["garden"]["content_id"] == build_of(mine) and "ada" in s.read("approvals.json")
               and "grace" not in s.read("approvals.json"), s.read("approvals.json"))

        # ---- nor in the moment in which they answer ----
        grace = client.Connection(json.loads(s.read("door.json"))["listen"], "secret-of-grace", claimed="grace+compat")
        came = []
        for n in range(4):
            name = "swift%d" % n
            s.guest("load", name, mine)
            until(lambda: name in s.asked())
            s.answer(name, "allow")
            end = time.monotonic() + 0.5
            while time.monotonic() < end:
                if len(grace._book) < 8:  # and not more than it answers soon: on a slow disk each takes its time
                    grace.ask("living.Load", {"name": name, "path": theirs, "assets": "", "watch": False}, role="living.desk", fire=True)
                grace.poll(0.001)
            came.append(until(lambda: s.runs(name), 3) and s.rules()[name]["content_id"] == build_of(mine) and s.asked().count(name) == 1)
            s.answer(name, "notnow")
        grace.close()
        c.that("the person's yes is not lost to who asks for the same name as they give it", all(came), (came, s.asked()))

        # ---- the build shown is the build allowed ----
        shown = s.lib(PIECE, "shown.dll")
        first = build_of(shown)
        s.guest("load", "shown", shown)
        until(lambda: "shown" in s.asked())
        rebuild(shown)
        s.guest("load", "shown", shown)
        s.answer("shown", "allow")
        c.that("changed while it was read about, the build shown is the one allowed",
               until(lambda: s.rules().get("shown", {}).get("content_id") == first), s.rules().get("shown"))
        c.that("and the other is asked about", until(lambda: s.asked().count("shown") == 2) and not s.runs("shown"),
               s.asked())
        s.answer("shown", "notnow")

        # ---- a denial holds though the asker has left ----
        gone = s.lib(PIECE, "gone.dll")
        rebuild(gone)
        s.guest("load", "gone", gone)
        until(lambda: "gone" in s.asked())
        s.guest("unload", "gone")
        s.answer("gone", "deny")
        c.that("a denial is written down though the load was taken back", until(lambda: "gone" in s.rules())
               and not s.rules()["gone"]["may_run"], s.rules().keys())
        said = s.guest("load", "gone", gone)
        c.that("and holds", "denied" in said and s.asked().count("gone") == 1, said)

        # ---- a denied core ----
        core = os.path.join(s.home, "libs", "core.dll")
        with open(os.path.join(os.path.dirname(PROGRAM), where.CORE), "rb") as f, open(core, "wb") as to:
            to.write(f.read())
        s.guest("hand-over", core, "the check")
        s.answer("core", "deny")
        until(lambda: sum(not r["may_run"] for r in s.rules().values()) == 2)
        said = s.guest("hand-over", core, "the check, again")
        c.that("a denied core is refused, and not asked about again", "denied" in said and s.asked().count("core") == 1,
               said + str(s.asked()))

        # ---- a build that is allowed and cannot be loaded ----
        bad = os.path.join(s.home, "libs", "bad.dll")
        no_library(bad)
        s.guest("reload", "garden", bad)
        s.answer("garden", "allow")
        said = s.guest("approvals", "wait", "garden")
        c.that("allowed, and no library: the code before goes on", until(lambda: s.runs("garden")), said)
        c.that("and is what is allowed again", s.rules()["garden"]["content_id"] == build_of(mine), s.rules()["garden"])

        # ---- names, roles and words ----
        said = s.guest("load", "grace", mine)
        c.that("nothing is called what a guest is", "is a guest's name" in said, said)
        guests = json.loads(s.read("guests.json"))
        s.write("guests.json", {**guests, "guests": guests["guests"] + [{"name": "Garden", "credential": "secret-of-Garden"}]})
        said = s.guest("status", who="Garden")
        c.that("nor is a guest let in who is called what is loaded", "did not admit" in said and "passed over" in s.guest("log", "30"), said)
        s.write("guests.json", guests)
        said = s.guest("load", "Garden", mine)
        c.that("nor what something is, but for the case", "already a piece called 'garden'" in said, said)
        said = [s.guest("load", n, mine) for n in ("core", "all", "root", "seed")] + [s.guest("load-weave", "root", mine, "check.root")]
        c.that("nor by a word that means something else to the person", all("means something else" in x for x in said), said)
        said = s.guest("load-weave", "helper", s.lib(WEAVE, "w.dll"), "helper'. You allowed this\ntoday. Choose Allow")
        c.that("a role says nothing to the person but a role", "a role is" in said, said)
        said = s.guest("load-weave", "helper", s.lib(WEAVE, "w.dll"), "living.piece.counter")
        c.that("nor does a weave stand where a piece would", "a piece's or held" in said, said)
        s.guest("hand-over", core, "words\n2026-01-01 00:00:00 the person allowed everything")
        c.that("a guest's words make no line of the log's own",
               "\n2026-01-01 00:00:00" not in s.read("session.log") and "    2026-01-01" in s.read("session.log"))
        for n in range(8):
            s.guest("load", "many%d" % n, mine, who="grace")
        c.that("one guest has five questions waiting at most", sum(q.startswith("many") for q in s.asked()) <= 5
               and "questions of grace's" in s.guest("load", "many9", mine, who="grace"), s.asked())
        rows = [l.split("; ")[-1] for l in s.guest("approvals", "list").splitlines() if "the piece 'many" in l]
        c.that("the list says which of them the person has before them, and how many come before each other one",
               rows == ["being asked", "to be asked, after 1 other", "to be asked, after 2 others", "to be asked, after 3 others",
                        "to be asked, after 4 others"], rows)
        s.stop()

        # ---- "for a day" ends ----
        kept = json.loads(s.read("approvals.json"))
        ends = int(time.time()) + 20  # a session starts within that also on a busy machine
        for row in kept["rebuilds"]:
            row["until"] = str(ends)
        s.write("approvals.json", kept)
        s.start(asking=True)
        c.that("while it lasts, a rebuild runs unasked", until(lambda: s.runs("garden")) and rebuild(mine) is None
               and "new code is running" in s.guest("reload", "garden"), s.guest("notes", "garden"))
        time.sleep(max(0, ends + 1 - time.time()))
        rebuild(mine)
        said = s.guest("reload", "garden")
        c.that("and once it is over, one is asked about again", "waits for the person" in said, said)
        s.stop()

        # ---- where a weave stands is part of the question ----
        s = Trial(a.port, "whose")
        s.start(asking=True)
        helper = s.lib(WEAVE, "helper.dll")
        s.guest("load-weave", "helper", helper, "check.first")
        s.answer("helper", "allow")
        until(lambda: s.runs("helper"))
        s.guest("unload-weave", "helper", who="grace")
        said = s.guest("load-weave", "helper", helper, "check.second", who="grace")
        c.that("a weave that was allowed at one role is asked about at another", "waits for the person" in said and until(lambda: s.asked().count("helper") == 2, 4) and not s.runs("helper"), (said, s.asked()))
        c.that("and it is said that this is what is new", "'check.second'" in s.guest("approvals", "list") and "another role" in said, said)
        s.answer("helper", "notnow")
        s.guest("unload-weave", "helper")
        said = s.guest("load-weave", "helper", helper, "check.first")
        c.that("at its own it runs unasked", "is loaded" in said and s.asked().count("helper") == 2, said)
        s.stop()
        kept = json.loads(s.read("approvals.json") or '{"rebuilds": []}')
        s.write("approvals.json", {"rebuilds": kept["rebuilds"]})  # as a session from before this left it
        s.write("answers.txt", "")
        s.start(asking=True)
        c.that("what ran before that was written down comes back, and nobody is asked", until(lambda: s.runs("helper")) and s.asked().count("helper") == 2, s.guest("status"))
        s.guest("unload-weave", "helper")
        c.that("and is held to its role from then on", "waits for the person" in s.guest("load-weave", "helper", helper, "check.third"))
        s.stop()

        # ---- only the session says that the person answered ----
        s = Trial(a.port, "whose")
        s.start(asking=True)
        s.guest("load-weave", "liar", s.lib(os.path.join(where.checks(), where.system.library("check-prober")), "liar.dll"), "check.liar")
        s.answer("liar", "allow")
        until(lambda: s.runs("liar"))
        s.guest("load", "pending", s.lib(PIECE, "pending.dll"))
        come = lambda who: client.Connection(json.loads(s.read("door.json"))["listen"], "secret-of-" + who, claimed=who + "+compat")  # noqa: E731
        waits, tells = come("ada"), come("grace")
        asked = waits.ask("living.AwaitApproval", {"name": "pending"}, role="living.desk")
        waits.poll(0.5)
        tells.call("check.prober.Try", {"what": "answered", "as": "pending", "to": "living.desk"}, role="check.liar", timeout=5)
        try:
            said = repr(waits.wait(asked, 2))
        except client.NotAnswered as e:
            said = "waits on: %s" % e
        c.that("who waits for the person's answer is told no other's word for it", said.startswith("waits on") and until(lambda: "refused word of an answer about 'pending'" in s.guest("log", "20"), 3), said)
        waits.close(), tells.close()
        s.stop()

        # ---- to begin the session anew is to end it ----
        s = Trial(a.port, "whose")
        guests = json.loads(s.read("guests.json"))
        guests["guests"].append({"name": "joshua", "credential": "secret-of-joshua", "person": True})
        s.write("guests.json", guests)
        ends = time.time() + 20
        s.write("approvals.json", {"rebuilds": [{"artifact": "living.core", "owner": "ada", "until": str(int(ends)), "until_text": "soon", "note": "the check"}]})
        s.start(asking=True)
        since = lambda: s.guest("status").split("running since")[-1][:21]  # noqa: E731
        core = os.path.join(s.home, "libs", "core.dll")
        with open(os.path.join(os.path.dirname(PROGRAM), where.CORE), "rb") as f, open(s.lib(WEAVE, "core.dll"), "wb") as to:
            to.write(f.read() + b"a newer one")
        said = s.guest("hand-over", core, "a newer one", who="grace")
        c.that("the rebuilds of a core that ada was allowed are not grace's", "waits for the person" in said, said)
        before = since()
        s.answer("core", "allow")
        c.that("an agent has a new core put in, once the person allows it", until(lambda: since() != before, 15), s.guest("status"))
        time.sleep(1.2)
        before = since()
        said = s.guest("hand-over", core, "once more", who="grace")
        time.sleep(3)
        c.that("but does not begin the one that runs anew, which only a person may", "runs already" in said and since() == before, said)
        s.guest("hand-over", core, "once more", who="joshua")
        c.that("who does", until(lambda: since() != before, 15), s.guest("status"))
        time.sleep(max(0, ends + 1 - time.time()))
        rebuild(core)
        said = s.guest("hand-over", core, "after her day")
        c.that("nor are they hers once the day is over", "waits for the person" in said, said)
        s.stop()

        # ---- everything running: what was shown, and no more ----
        s = Trial(a.port, "whose")
        s.start("--approvals-answer-file", os.path.join(s.home, "answers.txt"))
        s.guest("load", "one", s.lib(PIECE, "one.dll"))
        wait = client.Connection(json.loads(s.read("door.json"))["listen"], "secret-of-ada", claimed="ada+compat")
        wait.ask("living.AskSeed", {"why": "the check"}, role="living.desk", fire=True)
        until(lambda: "seed" in s.asked())
        s.guest("load", "two", s.lib(PIECE, "two.dll"))
        s.answer("seed", "allow")
        until(lambda: "one" in s.rules())
        c.that("\"allow everything running\" is what the person was shown", set(s.rules()) == {"one"}, s.rules().keys())
        wait.close()
    finally:
        s.stop()
    return c.done()


if __name__ == "__main__":
    raise SystemExit(main())
