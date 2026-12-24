"""push: `push` and `commits` in WeaverOS's own terminal, with real keys, on repositories that are toys. kit/git/test_git.py has what
they find, look for and refuse. Run it after a change to how a program is opened by its word, or to the window in kit/git.
"""
CHECK = {"seconds": 60, "needs": ["desk", "git"]}

import json
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from terminal import Part, apart  # noqa: E402
from trial import own  # noqa: E402

sys.path.insert(0, os.path.join(HERE, "..", "git"))
import toys  # noqa: E402



def main():
    top = own.folder("push-evening")
    t = toys.an_evening(top)
    os.environ.update({"GIT_CONFIG_GLOBAL": t.env["GIT_CONFIG_GLOBAL"], "GIT_CONFIG_NOSYSTEM": "1"})      # the terminal, and what it starts, has these too
    refuser = toys.refuser(own.port())
    p = Part("push")
    try:
        os.makedirs(os.path.join(p.data, "git"))
        with open(os.path.join(p.data, "git", "repositories.json"), "w", encoding="utf-8") as f:
            json.dump({"folders": [top]}, f)
        term = p.begin()
        shows = lambda: term.shows().get("screen", "")  # noqa: E731
        sees = lambda words, seconds=15: term.until(lambda: words in shows(), seconds)  # noqa: E731
        term.type("push")
        p.that("`push` says what it starts", term.until(lambda: "runs in a tab: " in term.row() and "repos.py" in term.row()), term.row())
        time.sleep(0.5)
        term.resize(1200, 800)  # as tall as the list, which goes on below the edge of a lower one
        term.key(apart.ENTER)
        p.that("it opens on the repositories, each with what it has to send", sees("nothing is sent before your yes") and sees("4 commits to send") and sees("things to look at first") and all(sees("] " + n) for n in ("loom", "zengine", "weaveros")), shows())
        by_name = {name: letter for letter, name in re.findall(r"^ (\w)  \[.\] (\w+)", shows(), re.M)}
        for name in ("loom", "zengine", "weaveros"):
            term.send(1, by_name[name])
            time.sleep(0.2)
        p.that("three are picked by their letters", sees("3 picked"), shows()[:400])
        before = {n: t.there(n) for n in by_name}
        term.send(1, "p")
        p.that("all that will be done is shown before the yes", sees("Send these 3?") and sees("push --no-follow-tags"), shows())
        time.sleep(1.2)
        p.that("and nothing is done of it", {n: t.there(n) for n in by_name} == before)
        term.send(1, "y")
        p.that("after the yes all three are there", sees("All of it is there") and all(t.there(n) == t.git(n, "rev-parse", "main") for n in ("loom", "zengine", "weaveros")) and t.there("garden") == before["garden"], shows())
        term.key(apart.ESCAPE)
        p.that("Escape goes back to the list", sees("nothing is sent before your yes"), shows())
        term.resize(700, 420)
        p.that("it follows the window's size", term.until(lambda: "PUSH" in shows() and max(map(len, shows().split("\n"))) < 100, 5), shows())
        # a place that wants a sign-in: git itself asks, in this very tab, and the window is there again afterwards
        term.resize(1100, 640)
        t.git("notes", "remote", "add", "origin", "http://127.0.0.1:%d/notes.git" % refuser.server_port)
        term.send(1, "r")
        p.that("one that wants a sign-in says so, and nobody was asked", sees("wants you to sign in") and "Username" not in shows(), shows())
        term.send(1, re.search(r"^ (\w)  +(?:\[.\] )?notes", shows(), re.M)[1])
        time.sleep(0.3)
        term.send(1, "l")
        p.that("`l` hands the terminal to git, which asks for the name", sees("Username for 'http://127.0.0.1:") and "fatal" not in shows(), shows())
        term.send(1, "somebody")
        term.key(apart.ENTER)
        p.that("and for the password, which is not shown", sees("Password for 'http://somebody@127.0.0.1:"), shows())
        term.send(1, "no-real-one")
        term.key(apart.ENTER)
        p.that("why git did not take them stays there to be read", sees("Authentication failed") and sees("Enter goes back to the window") and "no-real-one" not in shows(), shows())
        term.key(apart.ENTER)
        p.that("then the window is there again, with nothing of that in it", sees("PUSH  nothing is sent before your yes") and sees("wants you to sign in") and "no-real-one" not in shows() and "Username" not in shows(), shows())
        term.send(1, "?")      # keys go to the window again, and not to git
        p.that("and hears the keys", sees("All keys"), shows())
        term.key(apart.ESCAPE)
        sees("nothing is sent before your yes")
        term.send(1, "q")
        p.that("q leaves", term.until(lambda: "(ended)" in term.shows().get("tabs", "") or not term.shows().get("front"), 5), term.shows().get("tabs"))

        def to_you():
            if term.shows().get("front"):
                term.key(apart.TAB, apart.CTRL)
            return term.until(lambda: not term.shows().get("front"), 5)
        to_you()
        term.type("commits --since \"2 days ago\"")
        time.sleep(0.5)
        term.key(apart.ENTER)
        p.that("`commits` opens with what is new since then", sees("COMMITS") and sees("commits in"), shows())
        for _ in range(3):      # past what has ended
            if to_you():
                break
        term.type("push the branch when it is done")
        p.that("a sentence that begins with that word is a sentence", term.until(lambda: "living.mail.Post" in term.row()), term.row())
        term.clear()
    finally:
        refuser.shutdown()
        p.end()
    return p.done()


if __name__ == "__main__":
    sys.exit(main())
