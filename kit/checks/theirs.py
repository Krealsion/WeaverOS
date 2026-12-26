"""theirs: what a person makes themselves, and the box holds, is asked about nobody: neither as they first load it nor at any new build of it. What an agent
loads and what is native is asked about as ever. What comes from somebody else in a .zip is asked about once: a newer one that they put in
themselves, and that the box holds as it did the one before, is not; and they go back without a question to a version that they had.

For session/approvals.cpp and session/apps.cpp.
"""
CHECK = {"seconds": 60, "needs": ["box"]}

import json
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import apps  # noqa: E402 - its .zips, and other builds of the same code
from trial import REPO, Check, Trial, own, system, until  # noqa: E402


def main():
    c, zips = Check(), own.folder("zips")
    s = Trial("theirs", guests=("ada", "joshua"))
    guests = json.loads(s.read("guests.json"))
    guests["guests"][1]["person"] = True
    s.write("guests.json", guests)
    work = os.path.join(own.folder("work"), "counter")
    library = os.path.join(work, "counter.wasm")

    def build(words, at=library):
        os.makedirs(os.path.dirname(at), exist_ok=True)
        with open(at + ".next", "wb") as f:
            f.write(apps.another("boxed", words))
        os.replace(at + ".next", at)
        return at

    def runs(name="counter"):
        return s.guest("who", name)

    n = lambda: len(s.asked())  # noqa: E731
    try:
        c.that("the session is up, and asks", s.start(asking=True), s.read("said.txt"))
        build("one")
        said = s.guest("load", "counter", library, "--watch", who="joshua")
        c.that("what a person loads of their own, boxed, runs at once", until(lambda: s.runs("counter"), 8) and n() == 0, (said, s.asked()))
        c.that("and the log has why nobody was asked", "loaded by joshua" in s.read("session.log") and "nobody is asked" in s.read("session.log"), s.read("session.log")[-600:])
        first = runs()
        build("two")
        c.that("so does each new build of it, as it is made", until(lambda: s.runs("counter") and runs() != first, 10) and n() == 0, (runs(), s.asked()))
        other = os.path.join(own.folder("pictures"), "assets")
        os.makedirs(other)
        s.guest("unload", "counter")
        said = s.guest("load", "counter", library, "--assets", other, who="joshua")
        c.that("and with files in a folder that they name", until(lambda: s.runs("counter"), 8) and n() == 0, (said, s.asked()))

        # ---- what is not that ----
        said = s.guest("reload", "counter", build("an agent's", os.path.join(own.folder("theirs"), "counter.wasm")), who="ada")
        was = runs()
        c.that("an agent that puts another file in its place is asked about", "waits for the person's decision" in said and until(lambda: n() == 1, 5) and runs() == was, (said, s.asked()))
        s.answer("counter", "notnow")
        said = s.guest("load", "agents", build("an agent's", os.path.join(own.folder("theirs"), "agents.wasm")), who="ada")
        c.that("so is what an agent loads", "waits for the person's decision" in said and until(lambda: n() == 2, 5) and not s.runs("agents"), (said, s.asked()))
        s.answer("agents", "notnow")
        native = os.path.join(own.folder("native"), system.library("native"))
        shutil.copy(apps.BUILT["native"], native)
        said = s.guest("load", "native", native, who="joshua")
        c.that("so is a native one of their own", "waits for the person's decision" in said and until(lambda: n() == 3, 5) and not s.runs("native"), (said, s.asked()))
        s.answer("native", "deny")
        until(lambda: s.rules().get("native", {}).get("may_run") is False, 6)
        said = s.guest("load", "native", build("boxed now", os.path.join(own.folder("native"), "native.wasm")), who="joshua")
        c.that("and what they denied stays denied, boxed or not", not s.runs("native") and n() == 3, (said, s.rules().get("native")))

        # ---- what somebody else made: once for each application ----
        def takes(version, who="joshua", kind="boxed"):
            return s.guest("take", apps.make(zips, version, kind=kind), who=who)

        def is_there(version):
            return until(lambda: "garden " + version in s.guest("apps", "garden") and s.runs("garden"), 10)
        said = takes("1.0")
        c.that("a .zip is asked about, though they put it in themselves", until(lambda: n() == 4, 10), (said, s.asked()))
        s.answer("garden", "allow")
        c.that("allowed, it is there", is_there("1.0"), s.guest("apps", "garden"))
        said = takes("1.1")
        c.that("a newer one that they put in themselves is asked about no more", is_there("1.1") and n() == 4 and "goes from 1.0 to 1.1" in said, (said, s.asked()))
        c.that("and the log has why", "a newer version of what was allowed, put in by joshua, boxed as that was" in s.read("session.log"), s.read("session.log")[-500:])
        said = s.guest("back", "garden", who="joshua")
        c.that("back to the one before, nobody is asked", is_there("1.0") and n() == 4, (said, s.asked()))
        said = s.guest("back", "garden", who="ada")
        c.that("an agent that goes there is asked about, as for any other build", "waits for the person's answer" in said and until(lambda: n() == 5, 5), (said, s.asked()))
        s.answer("garden", "deny")
        c.that("a no to the agent leaves the one there is", until(lambda: "waits" not in s.guest("apps", "garden"), 6) and "garden 1.0" in s.guest("apps", "garden"), s.guest("apps", "garden"))
        said = takes("1.2", who="ada")
        c.that("a newer .zip that an agent hands in is asked about", "waits for the person's answer" in said and until(lambda: n() == 6, 10) and is_there("1.0"), (said, s.asked()))
        s.answer("garden", "deny")
        until(lambda: "waits" not in s.guest("apps", "garden"), 6)
        said = takes("1.2")
        c.that("one that they said no to is asked about, also when they put it in themselves", until(lambda: n() == 7, 10) and is_there("1.0"), (said, s.asked()))
        s.answer("garden", "notnow"), until(lambda: "put off" in s.guest("approvals", "list"), 6)
        s.guest("close", "garden", who="joshua"), s.guest("launch", "garden", who="joshua")
        said = takes("2.0", kind="native")
        c.that("one that comes without the box is asked about", until(lambda: n() == 8, 10) and is_there("1.0"), (said, s.asked()))
        s.answer("garden", "deny")
        until(lambda: "waits" not in s.guest("apps", "garden"), 6)

        # ---- one that wants more than the one before ----
        def pond(version, code=None):
            before = n()
            said = s.guest("take", apps.make(zips, version, name="pond", code=code), who="joshua")
            return said, "waits for the person's answer" in said and until(lambda: n() == before + 1, 3)
        is_now = lambda version: until(lambda: "pond " + version in s.guest("apps", "pond") and s.runs("pond"), 10)  # noqa: E731
        pond("1.0"), s.answer("pond", "allow"), is_now("1.0")
        with open(os.path.join(REPO, "build", "pieces", "check-wants.wasm"), "rb") as f:
            wants = f.read()
        first = s.rules()["pond"]["content_id"]
        said, asked = pond("1.1", wants)
        c.that("a newer one that wants more is asked about, though all else is as it was", asked and is_now("1.0"), (said, s.asked()))
        words = s.read("answers.txt.question")
        c.that("and what it wants stands there, on both pages", words.count("It says that it wants to use the network, speak to living.mail. ") == 2 and "gives it none of that" in words, words)
        c.that("the one before is what may run, and nothing says that nobody was asked", s.rules()["pond"]["content_id"] == first and "pond: build" not in s.read("session.log"), (s.rules()["pond"], s.read("session.log")[-400:]))
        s.answer("pond", "allow")
        c.that("allowed, it runs, and may say no more than the others", is_now("1.1") and not any("living.mail" in x for x in s.rules()["pond"]["send"]), s.rules()["pond"])
        said, asked = pond("1.2")
        stood = n()
        c.that("and one that wants nothing comes without a question again", is_now("1.2") and not asked and s.asked()[-1] == "pond" and s.asked().count("pond") == 2, (said, s.asked()))
        s.stop()
        os.remove(s.answers)  # a session that begins would read them from the first one again
        with open(s.home + ".decisions.json", encoding="utf-8") as f:
            decided = json.load(f)
        decided["speech"] = {"pond": [*s.rules()["pond"]["send"], "living.mail.Post v1 -> role living.mail"]}
        with open(s.home + ".decisions.json", "w", encoding="utf-8") as f:
            json.dump(decided, f)
        s.start(asking=True)
        c.that("after a restart all of it is there, and nobody is asked but about what was put off", until(lambda: s.runs("counter") and s.runs("garden"), 10) and s.asked()[stood:] == ["agents"], (s.guest("status"), s.asked()))
        said = s.guest("back", "garden", who="joshua")
        c.that("and they go back and forth as before", is_there("1.1"), (said, s.guest("apps", "garden")))
        s.answer("agents", "notnow")  # which was put off, and stands before any other now
        said, asked = pond("1.3")
        c.that("a newer one of what root lets say more than others may is asked about", asked and is_now("1.2"), (said, s.asked()))
        s.answer("pond", "notnow")
        code = os.path.join(s.home, "apps", "garden", "1", "garden.wasm")
        with open(code, "wb") as f:
            f.write(apps.another("boxed", "somebody's"))
        said = s.guest("back", "garden", who="joshua")
        c.that("but to none whose code was changed since on the disk", "is not the one that was put in" in said and "garden 1.1" in s.guest("apps", "garden"), said)
    finally:
        s.stop()
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
