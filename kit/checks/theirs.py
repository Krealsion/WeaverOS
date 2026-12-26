"""theirs: what a person makes themselves, and the box holds, is asked about nobody: neither as they first load it nor at any new build of it. What an agent
loads, what is native, and what comes from somebody else in a .zip is asked about as ever; and a person goes back without a question to a
version that they had allowed.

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
from trial import Check, Trial, own, system, until  # noqa: E402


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

        # ---- what somebody else made, and going back ----
        for v, asked in (("1.0", 4), ("1.1", 5)):
            s.guest("take", apps.make(zips, v), who="joshua")
            c.that("a .zip is asked about, %s too, though they put it in themselves" % v, until(lambda: n() == asked, 10), s.asked())  # noqa: B023
            s.answer("garden", "allow")
            until(lambda: "garden " + v in s.guest("apps", "garden") and s.runs("garden"), 10)  # noqa: B023
        said = s.guest("back", "garden", who="joshua")
        c.that("back to the one that they had allowed, nobody is asked", until(lambda: "garden 1.0" in s.guest("apps", "garden"), 8) and n() == 5, (said, s.asked()))
        said = s.guest("back", "garden", who="ada")
        c.that("an agent that goes there is asked about, as for any other build", "waits for the person's answer" in said and until(lambda: n() == 6, 5), (said, s.asked()))
        s.answer("garden", "deny")
        c.that("a no to the agent leaves the one there is", until(lambda: "waits" not in s.guest("apps", "garden"), 6) and "garden 1.0" in s.guest("apps", "garden"), s.guest("apps", "garden"))
        s.stop()
        os.remove(s.answers)  # a session that begins would read them from the first one again
        s.start(asking=True)
        c.that("after a restart all of it is there, and nobody is asked but about what was put off", until(lambda: s.runs("counter") and s.runs("garden"), 10) and s.asked()[6:] == ["agents"], (s.guest("status"), s.asked()))
        said = s.guest("back", "garden", who="joshua")
        c.that("and they go back and forth as before", until(lambda: "garden 1.1" in s.guest("apps", "garden"), 8), (said, s.guest("apps", "garden")))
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
