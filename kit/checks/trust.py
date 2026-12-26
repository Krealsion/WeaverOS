"""trust: an application that came with a second build, one without a box, is let out of its box by a person's word alone, given in the session's
own window; that is for this version and no other; and one word puts it back, with all that it keeps, and asks nothing.

For session/trust.cpp, core/apps/folder.cpp and the row `trust` of core/who.
"""
CHECK = {"seconds": 70, "needs": ["box"]}

import json
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import apps  # noqa: E402 - its .zips
from trial import Check, Trial, own, system, until  # noqa: E402

LIBRARY = system.library("garden")


def both(folder, version, name="garden", native=None):
    """A .zip with both builds in it, as living_add_piece makes one that says NATIVE."""
    return apps.make(folder, version, name=name, files={"%s/%s" % (name, system.library(name)): apps.another("native", version) if native is None else native})


def main():
    c, zips = Check(), own.folder("zips")
    s = Trial("trust", guests=("ada", "joshua"))
    guests = json.loads(s.read("guests.json"))
    guests["guests"][1]["person"] = True
    s.write("guests.json", guests)
    n = lambda: len(s.asked())  # noqa: E731
    me = lambda *a: s.guest(*a, who="joshua").strip()  # noqa: E731
    boxed = lambda: "piece, boxed" in s.guest("who", "garden")  # noqa: E731
    native = lambda: s.runs("garden") and not boxed()  # noqa: E731
    page = lambda: s.read("answers.txt.question").partition("\n\nMore about it:\n\n")  # noqa: E731
    count = lambda: apps.count(s)  # noqa: E731

    def takes(file, who="joshua"):
        return s.guest("take", file, who=who).strip()
    try:
        c.that("the session is up, and asks", s.start(asking=True), s.read("said.txt"))
        takes(both(zips, "1.0"))
        until(lambda: n() == 1, 8), s.answer("garden", "allow"), until(lambda: s.runs("garden"), 8)
        c.that("one that brought both is put in with its box", boxed() and "garden 1.0, boxed" in me("apps", "garden"), me("apps", "garden"))
        c.that("and `apps` says that there is a way out of it", "`trust garden`" in me("apps", "garden"), me("apps", "garden"))
        s.guest("do", "garden", "click:Count one more", "click:Count one more")

        # ---- whose word it is ----
        there = os.path.join(s.home, "apps", "garden", "1", LIBRARY)
        said = [s.guest("trust", "garden"), s.guest("trust", "garden", "back")]
        c.that("an agent that says it is refused, and nobody is asked", all("only a person of this session" in x for x in said) and n() == 1 and boxed(), (said, s.asked()))
        said = s.guest("reload", "garden", there)
        c.that("nor does it bring that window up by the file itself", "`trust garden`" in said and "refused" in said and n() == 1 and boxed(), (said, s.asked()))
        copy = os.path.join(own.folder("copy"), LIBRARY)
        shutil.copy(there, copy)
        said = s.guest("reload", "garden", copy)
        c.that("or by a copy of it", "`trust garden`" in said and n() == 1 and boxed(), (said, s.asked()))
        s.guest("close", "garden")
        said = s.guest("load", "garden", there)
        c.that("also not while it is closed", "`trust garden`" in said and n() == 1 and not s.runs("garden"), (said, s.asked()))
        c.that("and what is closed is opened first", "`launch garden`" in me("trust", "garden") and n() == 1, me("trust", "garden"))
        me("launch", "garden"), until(boxed, 8)

        # ---- the window ----
        said = me("trust", "garden")
        c.that("a person that says it is asked in the session's window, and it goes on in its box meanwhile", "asked in the session's own dialog" in said and until(lambda: n() == 2, 5) and boxed(), (said, s.asked()))
        first, _, whole = page()
        c.that("it says what changes, for which version, where that is from and how it is taken back", first.startswith("Let 'garden' out of its box?") and all(w in first for w in (
            "It can do everything on this PC that you can: read and delete your files, use the internet, start other programs, and use what else is open here.",
            "From the file \"garden-1.0.zip\". Nobody here knows who made it.", "This is about version 1.0 alone", "`trust garden back`",
            "[Yes, I trust who made it]\n[No\nIt goes on in its box]")), first)
        c.that("and on the page behind it no yes is offered that is for more than that", "rebuilds" not in whole and "NATIVE now and was boxed" in whole, whole)
        s.answer("garden", "notnow")
        c.that("Enter changes nothing, and nothing goes on waiting", until(lambda: "  nothing\n" in s.guest("approvals", "list"), 6) and boxed() and s.rules()["garden"]["may_run"], s.guest("approvals", "list"))
        for no in ("no", "deny"):
            before = n()
            me("trust", "garden"), until(lambda: n() == before + 1, 5), s.answer("garden", no)  # noqa: B023
            c.that("`%s` leaves it in its box, and holds nothing against it" % no, until(lambda: "  nothing\n" in s.guest("approvals", "list"), 6) and boxed() and s.rules()["garden"]["may_run"], (s.guest("approvals", "list"), s.rules()))

        # ---- out of it ----
        before = n()
        me("trust", "garden"), until(lambda: n() == before + 1, 5), s.answer("garden", "allow")
        c.that("a yes lets it out, with what it kept", until(native, 8) and count() == "Count: 2", (s.guest("who", "garden"), count()))
        c.that("and `apps` says so, and the way back", "garden 1.0, native" in me("apps", "garden") and "out of its box" in me("apps", "garden") and "`trust garden back`" in me("apps", "garden"), me("apps", "garden"))
        c.that("said again it says that it is so", "out of its box already" in me("trust", "garden") and n() == before + 1, me("trust", "garden"))
        apps.again(s)
        stood = n()
        c.that("after a restart it is so still, and nobody is asked", until(native, 10) and count() == "Count: 2" and n() == before + 1, (s.guest("who", "garden"), s.asked()))

        # ---- for that version, and no other ----
        said = takes(both(zips, "1.1"))
        c.that("a newer one of it is asked about, though they put it in themselves", "waits for the person's answer" in said and until(lambda: n() == stood + 1, 8) and native(), (said, s.asked()))
        c.that("and the window says that it begins in a box", "This one begins in its box." in page()[0], page()[0])
        s.answer("garden", "allow")
        c.that("allowed, it is in its box, with what the other kept", until(boxed, 8) and count() == "Count: 2" and "garden 1.1, boxed" in me("apps", "garden"), me("apps", "garden"))
        said = me("trust", "garden")
        c.that("the word was for the one before, so this one is asked about by itself", "asked in the session's own dialog" in said and until(lambda: n() == stood + 2, 5), (said, s.asked()))
        s.answer("garden", "allow")
        until(native, 8)

        # ---- and back into it ----
        s.guest("do", "garden", "click:Count one more")
        said = me("trust", "garden", "back")
        c.that("one word puts it back, with all that it kept, and asks nothing", until(boxed, 8) and count() == "Count: 3" and n() == stood + 2, (said, count(), s.asked()))
        c.that("`apps` has it as it was", "garden 1.1, boxed" in me("apps", "garden") and "out of its box" not in me("apps", "garden").replace("lets it out of its box", ""), me("apps", "garden"))
        c.that("said again it says that it is so", "is in its box" in me("trust", "garden", "back"), me("trust", "garden", "back"))
        apps.again(s)
        stood = n()
        c.that("after a restart it is so still", until(boxed, 10) and count() == "Count: 3" and n() == stood, s.guest("who", "garden"))
        newest = both(zips, "1.2")
        said = takes(newest)
        c.that("from then on a newer one comes without a question again, and in its box", until(lambda: "garden 1.2, boxed" in me("apps", "garden"), 8) and boxed() and n() == stood, (said, s.asked()))

        # ---- one that was put in before WeaverOS wrote down what came with it ----
        s.stop()
        if os.path.exists(s.answers):  # a session that begins would read them from the first one again
            os.remove(s.answers)
        file = os.path.join(s.home, "apps", "garden", "app.json")
        with open(file, encoding="utf-8") as f:
            says = json.load(f)
        c.that("the second build is written down", says["now"].pop("other") == LIBRARY and says["now"].pop("other_build"), says)
        with open(file, "w", encoding="utf-8") as f:
            json.dump(says, f)
        s.start(asking=True), until(boxed, 10)
        stood = n()
        said = me("trust", "garden")
        c.that("without that it says what helps, and nobody is asked", "no build without a box is written down" in said and "`take` that .zip once more" in said and n() == stood, said)
        said = takes(newest)
        c.that("its .zip once more is there already, and helps", "installed already" in said and "lets it out" in me("apps", "garden") and n() == stood, (said, me("apps", "garden")))

        # ---- what is not the one that came ----
        here = os.path.join(s.home, "apps", "garden", "3", LIBRARY)
        with open(here, "ab") as f:
            f.write(b"somebody's")
        said = me("trust", "garden")
        c.that("one that was changed on the disk is not let out", "somebody changed it" in said and n() == stood and boxed(), said)
        takes(apps.make(zips, "1.0", name="pond"))
        until(lambda: n() == stood + 1, 8), s.answer("pond", "allow"), until(lambda: s.runs("pond"), 8)
        c.that("one that brought no other build stays in its box", "no build without a box is written down" in me("trust", "pond"), me("trust", "pond"))
        takes(apps.make(zips, "1.0", name="shed", kind="native"))
        until(lambda: n() == stood + 2, 8), s.answer("shed", "allow"), until(lambda: s.runs("shed"), 8)
        c.that("and one that never had a box as well", "has no box" in me("trust", "shed") and "has no box" in me("trust", "shed", "back"), me("trust", "shed"))
    finally:
        s.stop()
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
