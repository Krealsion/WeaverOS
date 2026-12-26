"""test_git: what the git windows find in a repository, what they look for before something is sent, and that they send that and
nothing else. With toy repositories, whose other side is a folder beside them; no terminal.
"""
CHECK = {"seconds": 60, "needs": ["git"], "parts": {"review": {}, "commit": {}, "pulls": {}, "says": {}, "way": {}, "chain": {}, "reads": {}, "looks": {}, "sends": {}, "window": {}, "hostile": {}}}

import os
import queue
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "checks"))
import own  # noqa: E402

sys.path.insert(0, HERE)
import looks  # noqa: E402
import pages  # noqa: E402
import pullpages  # noqa: E402
import pulls  # noqa: E402
import repos  # noqa: E402
import repository as repo  # noqa: E402
import reviewing  # noqa: E402
import saying  # noqa: E402
import sending  # noqa: E402
import toys  # noqa: E402
import window as window_  # noqa: E402
from screen import clip  # noqa: E402

ME = {"krealsion@example.org"}


class Git(own.Check):
    def __init__(self, name):
        super().__init__()
        self.t = toys.Toys(own.folder("git-" + name))
        for k in [k for k in os.environ if k.startswith("GIT_")]:
            del os.environ[k]
        os.environ.update({"GIT_CONFIG_GLOBAL": self.t.env["GIT_CONFIG_GLOBAL"], "GIT_CONFIG_NOSYSTEM": "1", "WEAVEROS_DATA": self.t.path("data")})
        self.copies = []
        clip.copied = lambda words: self.copies.append(words) or ""      # nobody's clipboard is touched

    def look(self, name, ask=True):
        r = repo.Repository(self.t.path(name)).look()
        return r.ask(time.time()) if ask else r

    def steps(self, *names):
        """What would be done for these, as the window puts it together."""
        all_ = [self.look(n) for n in names]
        first = {r: looks.named(r, all_, all_)[0] for r in all_}
        return [sending.Step(r, first[r]) for r in looks.in_order(all_, first)]

    def go(self, steps):
        return sending.go(steps, time.time)

    def end(self):
        pass


def reads(c):
    t = c.t
    first = t.repository("loom")
    r = c.look("loom")
    c.that("all of it is there: nothing to send", not r.commits and sending.cannot(r) == "all of it is there already" and r.now == first, (sending.cannot(r), r.now))
    a = t.commit("loom", "One\n\nWith words under it.", {"a.txt": "1\n2\n", "caf\u00e9 \u65e5\u672c.txt": "x\n", "with space/b.txt": "y\n"})
    t.commit("loom", "Two", {"a.txt": "1\n3\n4\n"})
    r = c.look("loom")
    c.that("what is here and not there, the newest first", [x.title for x in r.commits] == ["Two", "One"] and r.commits[1].words == "With words under it." and r.commits[1].sha == a, [x.title for x in r.commits])
    c.that("the files that differ, by their names", {(f.path, f.more, f.less) for f in r.files} == {("a.txt", 3, 0), ("caf\u00e9 \u65e5\u672c.txt", 1, 0), ("with space/b.txt", 1, 0)}, [(f.path, f.more, f.less) for f in r.files])
    c.that("it can go, to the branch that it came from", not sending.cannot(r) and (r.remote, r.to, r.fresh) == ("origin", "main", False), sending.cannot(r))
    t.write("loom/a.txt", "5\n"), t.write("loom/new.txt", "6\n"), t.git("loom", "mv", "with space/b.txt", "c.txt")
    r = c.look("loom")
    c.that("what is not committed is told by its name", {p for _, p in r.loose} == {"a.txt", "new.txt", "c.txt"}, r.loose)
    c.that("and what changed in it", "+5" in r.loose_change("a.txt") and "+6" in r.loose_change("new.txt"), r.loose_change("new.txt"))
    c.that("and when it was last sent from here", 0 <= time.time() - r.sent_last < 12 * 3600, r.sent_last)      # a toy is ten hours old
    # a branch that is new there
    t.git("loom", "stash", "-u", "-q"), t.git("loom", "switch", "-q", "-c", "night/new one".replace(" ", "-"))
    t.commit("loom", "Three", {"three.txt": "3\n"})
    r = c.look("loom")
    c.that("of a branch that is new there goes what no branch there has", r.fresh and [x.title for x in r.commits] == ["Three", "Two", "One"] and [f.path for f in r.files if f.path == "three.txt"], [x.title for x in r.commits])
    # merges
    t.git("loom", "switch", "-q", "main"), t.commit("loom", "On main", {"m.txt": "m\n"}), t.merge("loom", "night/new-one", "Merge night/new-one: three of them")
    line = repo.folded(c.look("loom").commits)
    c.that("a merge holds what it brought, and each commit stands once", [(x.title, [u.title for u in x.under]) for x in line] == [("Merge night/new-one: three of them", ["Three"]), ("On main", []), ("Two", []), ("One", [])], [(x.title, [u.title for u in x.under]) for x in line])
    # something newer is there
    t.repository("recipes"), t.commit("recipes", "Bread", {"bread.md": "b\n"}), t.by_somebody_else("recipes", {"soup.md": "s\n"})
    here = c.look("recipes", ask=False)
    c.that("before it was asked, it is as it was seen last", not here.behind and here.heads is None, here.behind)
    r = c.look("recipes")
    c.that("one that is behind is not sent, and it is said what helps", "1 newer commit is there" in sending.cannot(r) and sending.mend(r).endswith("pull --rebase"), (sending.cannot(r), sending.mend(r)))
    c.that("and to ask changed nothing of the person's", t.git("recipes", "log", "--format=%s") == "Bread\nIt begins" and t.git("recipes", "status", "--porcelain") == "", t.git("recipes", "log", "--format=%s"))
    # what else there may be
    t.repository("notes", remote=False)
    c.that("one with no remote", "no remote is named" in sending.cannot(c.look("notes")) and "remote add origin" in sending.mend(c.look("notes")))
    t.remote("notes", "one"), t.remote("notes", "two")
    r = c.look("notes")
    c.that("one with two of them, and none said", "`t` chooses" in sending.cannot(r) and sending.homeless(r) and sending.making(r)[0][1].endswith(" --remote origin"), sending.cannot(r))
    r.aim("two")
    r.count()
    c.that("and the one that is chosen", not sending.cannot(r) and r.address.endswith("notes-two.git") and r.fresh, sending.cannot(r))
    t.git("notes", "switch", "-q", "--detach")
    c.that("one that stands on no branch", "not on a branch" in sending.cannot(c.look("notes")), sending.cannot(c.look("notes")))
    t.git("", "init", "-q", "empty")
    c.that("one with nothing in it", "no commit in it" in sending.cannot(c.look("empty")), sending.cannot(c.look("empty")))
    os.makedirs(t.path("no repository"))
    c.that("a folder that is none", "not a git repository" in c.look("no repository").wrong, c.look("no repository").wrong)
    t.git("recipes", "fetch", "-q"), t.commit("recipes", "Soup of mine", {"soup.md": "mine\n"}), t.git("recipes", "merge", "origin/main", well=False)
    c.that("one in the middle of a merge", "a merge is not finished" in sending.cannot(c.look("recipes")), sending.cannot(c.look("recipes")))
    # where they are
    os.makedirs(t.path("deep", "a", "b")), os.makedirs(t.path("deep", "build", "x"))
    t.git("", "init", "-q", "deep/a/b/c"), t.git("", "init", "-q", "deep/build/x/y")
    c.that("they are found in the folders under one, and not in what was built", [os.path.basename(f) for f in repo.found_in(t.path("deep"))] == ["c"], repo.found_in(t.path("deep")))
    for address, shown in (("https://github.com/Krealsion/Loom.git", "github.com/Krealsion/Loom"), ("git@github.com:Krealsion/Loom.git", "github.com/Krealsion/Loom"), ("https://me:secret@example.org/x/y", "example.org/x/y"), ("ssh://git@example.org:22/x.git", "example.org/x"),
                           ("file:///C:/exchange/a.git", "C:/exchange/a.git"), ("C:\\src\\a.git", "C:\\src\\a.git"), ("https://token@localhost/x", "https://localhost/x")):
        c.that("an address is shown with no secret in it: " + shown, repo.shown_address(address) == shown, repo.shown_address(address))
    # since when
    r = c.look("loom")
    r.count_since(a)
    c.that("since a commit", {x.title for x in r.commits} == {"Two", "Three", "On main", "Merge night/new-one: three of them"} and "m.txt" in [f.path for f in r.files], [x.title for x in r.commits])
    at = next(x.at for x in r.commits if x.title == "Two")
    r.count_since(time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(at)))
    c.that("since a time", {x.title for x in r.commits} == {"Two", "Three", "On main", "Merge night/new-one: three of them"} and r.since_when == at, ([x.title for x in r.commits], r.since_when, at))
    try:
        repo.meant_by(t.path("loom"), "the day before the flood")
        c.that("words that are no time are not taken for now", False)
    except repo.Wrong as e:
        c.that("words that are no time are not taken for now", "no time that git knows" in str(e), e)


TOKEN = "ghp_" + "a1B2c3D4e5F6g7H8i9J0" * 2
FOUND = {      # a row, and what is found in it; split, so that this file has none in it
    "-----BEGIN OPENSSH PRIVATE " + "KEY-----": "a private key", "key = AKIA" + "IOSFODNN7EXAMPL3": "a key of Amazon's", "x " + TOKEN: "a token of GitHub's", "github_pat_" + "a1B2c3D4e5" * 7: "a token of GitHub's",
    "glpat-" + "x9Y8z7W6v5U4t3S2r1Q0": "a token of GitLab's", "AIza" + "SyA1b2C3d4E5f6G7h8I9j0K1l2M3n4O5p6Q": "a key of Google's", "sk-ant-" + "api03-a1B2c3D4e5F6g7H8i9": "a key of Anthropic's",
    "https://me:" + "Zk3jd82hF9@example.org/x": "a name and a password in an address", "password = \"" + "kd83jf-Kd92jfl2Lq\"": "what looks like a secret", "\"api_key\": \"" + "9f86d081884c7d659a2feaa0c55ad015\"": "what looks like a secret"}
NOTHING = ["the password is asked for", "password = \"secret-of-joshua-12\"", "token = \"your-token-goes-here-1\"", "credential: \"${CREDENTIAL_OF_THE_DAY1}\"", "https://user:password@example.org", "sk-short", "AKIA", "a = \"9f86d081884c7d659a2feaa0c55ad015\"",
           "api_key = get(\"KEY_OF_THE_SERVICE_1\")", "\"ref\": \"c39cd6132867bfb044f70edca5843ce1eeb28af3\"", "token=\"aaaaaaaaaaaaaaaaaaaaaaa1\"",
           "(?:https?://|git://)?(?:[\\w.-]+@)?([\\w.-]+)", "credential = \"the-first-of-the-two-names-r1\"", "\"secret\": \"a.name.with.points.12\""]


def the_looks(c):
    t = c.t
    for row, kind in FOUND.items():
        got = looks.secret_in(row)
        c.that("found: %s" % kind, got and got[0] == kind, (row[:12], got and got[0]))
    for row in NOTHING:
        c.that("not taken for one: %s" % row[:40], looks.secret_in(row) is None, looks.secret_in(row))
    t.repository("garden")
    bad = t.commit("garden", "It waters itself\n\nCo-Authored-By: Claude <noreply@anthropic.com>", {"settings.py": "a = 1\n\nTOKEN = '%s'\n" % TOKEN, "home/id_ed25519": "x\n", ".env": "A=1\n", ".env.example": "A=\n"})
    t.commit("garden", "The token is out again", {"settings.py": "a = 1\n"})
    t.commit("garden", "By another", {"b.txt": "b\n"}, author="Somebody <somebody@example.org>")
    t.commit("garden", "wip: half of it", {"big.bin": b"\0" * (looks.LARGE + 10), "half.cpp": "<<<<<<< HEAD\nint a;\n=======\nint b;\n>>>>>>> other\n"})
    t.commit("garden", "A path", {"docs/a.md": "Look in %s for it, or in C:/src/yours/x and C:/Windows/System32/x\n" % (t.top.replace("\\", "/") if own.WINDOWS else os.path.expanduser("~") + "/x")})
    r = c.look("garden")
    got = looks.through(r, ME)
    by = {}
    for l in got:
        by.setdefault(l.kind, []).append(l)
    c.that("a secret is found that a later commit took out, with its file and row", [(l.where, l.commit) for l in by.get("a token of GitHub's", [])] == [("settings.py:3", bad)], [(l.kind, l.where) for l in got])
    c.that("and it is not shown", all(TOKEN[:12] not in l.words for l in got) and by["a token of GitHub's"][0].words.startswith("ghp_\u2026"), [l.words for l in got])
    c.that("files that are called like one of keys, and no example of one", {l.where for l in by.get("a file that is called like one of keys", [])} == {"home/id_ed25519", ".env"}, [l.where for l in by.get("a file that is called like one of keys", [])])
    c.that("a line that credits an AI", [l.commit for l in by.get("a line that credits an AI", [])] == [bad], by.get("a line that credits an AI"))
    c.that("another author", ["somebody@example.org" in l.words for l in by.get("another author than you", [])] == [True, True], [l.words for l in by.get("another author than you", [])])
    c.that("a large file", ["big.bin" in l.words for l in by.get("a large file", [])] == [True], [l.words for l in got])
    c.that("a merge that is not done, and a commit that says so of itself", "a merge that is not done" in by and "a commit that says it is not done" in by, list(by))
    if own.WINDOWS or os.path.expanduser("~").startswith("/home/"):
        c.that("a folder that is really on this PC, and none that every PC has", [l.where for l in by.get("a path or the name of this PC", [])] == ["docs/a.md:1"], [(l.words, l.where) for l in by.get("a path or the name of this PC", [])])
    c.that("the gravest first", [l.grave for l in got] == sorted((l.grave for l in got), reverse=True), [l.grave for l in got])
    for words, is_one in (("Co-authored-by: Copilot <x@users.noreply.github.com>", True), ("\U0001f916 Generated with [Claude Code](https://claude.com/claude-code)", True), ("Assisted-by: ChatGPT", True), ("Claude-Session: https://claude.ai/code/session_013Jb", True), ("Copilot-Session: 12", True), ("https://claude.ai/code/session_013Jb", True),
                          ("Cursor: over new code it stays where it was", False), ("The session ends as it began", False), ("Co-Authored-By: Ada <ada@example.org>", False),
                          ("The agents' prompt for Claude says more", False), ("What was made with care", False), ("<!-- CURSOR_AGENT_PR_BODY_BEGIN -->", True), ("<a href=\"https://cursor.com/agents/bc-0\">open</a>", True), ("This names CURSOR_AGENT_PR_BODY_BEGIN, the marker", False),
                          ("This message discusses Claude and co-authorship in prose", False), ("The pages that are written by Claude are read by a person", False), ("Written by hand, again", False)):
        c.that("a credit to an AI" + ("" if is_one else ", or not") + ": " + words[:36], bool(looks.CREDIT.search("A title\n\n" + words)) == is_one)
    t.repository("sly")
    t.commit("sly", "Rows that look like git's own", {"a.txt": "++ /dev/null\n%s\n++ b/other.txt\n%s\n-- a/x\n" % (TOKEN, "glpat-" + "x9Y8z7W6v5U4t3S2r1Q0")})
    got = [(l.kind, l.where) for l in looks.through(c.look("sly"), ME)]
    c.that("a row that looks like the head of a file hides nothing", got == [("a token of GitHub's", "a.txt:2"), ("a token of GitLab's", "a.txt:4")], got)
    for mail, mine in (("12345+krealsion@users.noreply.github.com", True), ("Krealsion@users.noreply.github.com", True), ("9+somebody@users.noreply.github.com", False), ("krealsion@example.org", True)):
        c.that("%s is %s" % (mail, "the person, as GitHub writes them" if mine else "another"), looks.is_me(mail, "Krealsion", ME) == mine)
    # a commit that nobody else can get
    t.repository("loom"), t.repository("weaveros")
    sha = t.commit("loom", "Not sent yet", {"x.txt": "x\n"})
    t.commit("weaveros", "It names Loom's", {"weaveros.json": "{\n \"loom\": {\"ref\": \"%s\"}\n}\n" % sha})
    loom, weaver = c.look("loom"), c.look("weaveros")
    first, found = looks.named(weaver, [loom, weaver], [weaver])
    c.that("a commit that is named and is not there is said, with its row", not first and len(found) == 1 and found[0].grave and sha[:9] in found[0].words and found[0].where == "weaveros.json:2", [(l.words, l.where) for l in found])
    first, found = looks.named(weaver, [loom, weaver], [weaver, loom])
    c.that("and not when it goes along: then that one goes first", first == [loom] and not found and looks.in_order([weaver, loom], {weaver: first}) == [loom, weaver], [(l.words, l.where) for l in found])
    t.git("loom", "push", "-q", "origin", "main")
    c.that("nor once it is there", looks.named(weaver, [c.look("loom"), weaver], [weaver]) == ([], []))


def sends(c):
    t = toys.an_evening(c.t.path("evening"))
    c.t = t
    os.environ["GIT_CONFIG_GLOBAL"] = t.path("gitconfig")
    was = {n: t.there(n) for n in ("loom", "zengine", "weaveros")}
    here = {n: t.git(n, "rev-parse", "main") for n in was}
    # what a person's own settings could make of it: tags that follow, and everything by force
    t.git("weaveros", "tag", "-a", "v1", "-m", "a tag"), t.git("weaveros", "config", "push.followTags", "true"), t.git("weaveros", "config", "--add", "remote.origin.push", "+refs/*:refs/*")
    steps = c.steps("weaveros", "zengine", "loom")
    c.that("each after what it names", [s.name() for s in steps] == ["loom", "zengine", "weaveros"], [s.name() for s in steps])
    c.that("the line has the commit by its whole number, and the branch by its whole name", all(s.line[-1] == "%s:refs/heads/main" % here[s.name()] for s in steps), [s.line for s in steps])
    c.that("nothing was sent by looking", {n: t.there(n) for n in was} == was)
    changed = c.go(steps)
    c.that("all three are there", not changed and [s.state for s in steps] == ["sent"] * 3 and {n: t.there(n) for n in was} == here, [(s.state, s.said) for s in steps])
    c.that("no tag and no other branch went along", t.git("there/weaveros-origin.git", "for-each-ref", "--format=%(refname)") == "refs/heads/main", t.git("there/weaveros-origin.git", "for-each-ref"))
    c.that("a second time there is nothing to send", all(sending.cannot(c.look(n)) == "all of it is there already" for n in was))
    # the first that fails holds up those that need it, and nobody else
    loom = t.commit("loom", "More", {"more.txt": "1\n"})
    t.commit("zengine", "It names it", {"zengine.json": "{\"loom\": {\"ref\": \"%s\"}}\n" % loom})
    t.commit("weaveros", "It names that", {"weaveros.json": "{\"zengine\": {\"ref\": \"%s\"}}\n" % t.git("zengine", "rev-parse", "main")})
    t.git("garden", "reset", "-q", "--hard", "HEAD~2"), t.commit("garden", "Something of its own", {"g.txt": "g\n"})
    hook = t.write("there/loom-origin.git/hooks/pre-receive", "#!/bin/sh\necho 'not today'\nexit 1\n")
    os.chmod(hook, 0o755)
    before = {n: t.there(n) for n in was}
    steps = c.steps("weaveros", "garden", "zengine", "loom")
    c.go(steps)
    states = {s.name(): s.state for s in steps}
    c.that("one that is refused holds up those that need it, and no other", states == {"loom": "failed", "zengine": "not tried", "weaveros": "not tried", "garden": "sent"} and {n: t.there(n) for n in was} == before, states)
    loom_step = next(s for s in steps if s.name() == "loom")
    c.that("what the other side said is there", "not today" in loom_step.said and sending.in_words(loom_step.said) in ("A hook refused it.", "The other side refused it."), loom_step.said)
    c.that("and why the next was not tried", "loom has to be there before it" in next(s for s in steps if s.name() == "zengine").said)
    os.remove(hook)
    # another name there, as for one that is sent for the first time
    t.git("garden", "switch", "-q", "-c", "release/all"), t.commit("garden", "On its own branch", {"r.txt": "r\n"})
    r = c.look("garden")
    r.name_there("main")
    step = sending.Step(r)
    c.that("a branch goes to another name there, when that is said", step.line[-1].endswith(":refs/heads/main") and [x.title for x in r.commits] == ["On its own branch"] and not c.go([step]) and t.there("garden") == r.sha and not t.there("garden", "release/all"), (step.line, step.said))
    try:
        r.name_there("no name")
        c.that("and not to one that git does not take", False)
    except repo.Wrong as e:
        c.that("and not to one that git does not take", "no name for a branch" in str(e) and r.to == "main", e)
    t.git("garden", "switch", "-q", "main"), t.git("garden", "merge", "-q", "--ff-only", "release/all")
    # what moves between the look and the yes
    steps = c.steps("loom")
    after = t.commit("loom", "Made right after the look", {"late.txt": "1\n"})
    changed = c.go(steps)
    c.that("a commit that came after the look does not go, and that is said", "the last commit" in changed.get(steps[0], "") and t.there("loom") == before["loom"] and steps[0].state == "waits", list(changed.values()))
    steps = c.steps("loom")
    t.by_somebody_else("loom", {"theirs.txt": "x\n"})
    newer = t.there("loom")
    changed = c.go(steps)
    c.that("nor does anything where something newer came there", "what is there" in changed.get(steps[0], "") and t.there("loom") == newer, list(changed.values()))
    # a race that no look can see: git itself refuses
    sending.send(steps[0])
    c.that("and when it comes at the very last moment, git refuses, and it is said in plain words", steps[0].state == "failed" and t.there("loom") == newer and "Something newer is there now" in sending.in_words(steps[0].said), (steps[0].state, steps[0].said))
    # what was sent and is written anew
    t.commit("garden", "Once"), t.git("garden", "push", "-q", "origin", "main")
    t.git("garden", "commit", "-q", "--amend", "--allow-empty", "-m", "Written anew")
    r = c.look("garden")
    c.that("what was written anew after it was sent does not go over it", "newer commit is there" in sending.cannot(r), sending.cannot(r))
    step = sending.Step(r)
    sending.send(step)
    c.that("not even where the line is run", step.state == "failed" and t.there("garden") != r.sha, step.said)
    for word in ("--force", "-f", "--mirror", "--delete", "--tags", "+main", "--force-with-lease=main"):
        r.remote, was_ = word, r.remote
        try:
            sending.line_of(r)
            c.that("no line has %s in it" % word, False)
        except AssertionError:
            c.that("no line has %s in it" % word, True)
        r.remote = was_
    t.git("garden", "config", "remote.origin.mirror", "true")
    t.git("garden", "reset", "-q", "--hard", "origin/main"), t.commit("garden", "Next", {"n.txt": "n\n"})
    c.that("a remote that is a mirror is not sent to, as git does that by force", "by force" in sending.cannot(c.look("garden")), sending.cannot(c.look("garden")))
    # a new branch learns where it goes
    t.git("recipes", "reset", "-q", "--hard", "origin/main"), t.git("recipes", "switch", "-q", "-c", "a/new-one"), t.commit("recipes", "New", {"n.md": "n\n"})
    steps = c.steps("recipes")
    c.that("for a branch that is new there, a second line is shown", steps[0].fresh and "--set-upstream-to=origin/a/new-one" in sending.as_typed(steps[0].then), steps[0].then)
    c.go(steps)
    c.that("it is there, and git knows it from now on", t.there("recipes", "a/new-one") == steps[0].repository.sha and t.git("recipes", "rev-parse", "--abbrev-ref", "@{upstream}") == "origin/a/new-one", steps[0].said)
    # who has to sign in
    refuser = toys.refuser(own.port())
    try:
        t.repository("private", remote=False)
        t.git("private", "remote", "add", "origin", "http://127.0.0.1:%d/x.git" % refuser.server_port)
        began = time.monotonic()
        r = c.look("private")
        env = repo.environment()
        c.that("git is told to ask nobody: not in the terminal, not in a window, not for a key", (env["GIT_TERMINAL_PROMPT"], env["GCM_INTERACTIVE"], env["GIT_SSH_COMMAND"]) == ("0", "never", "ssh -oBatchMode=yes"), env.get("GIT_SSH_COMMAND"))
        c.that("and with whatever ssh the person has", repo.quiet_ssh({}, "ssh -i key") == {"GIT_SSH_COMMAND": "ssh -i key -oBatchMode=yes"} and repo.quiet_ssh({"GIT_SSH_COMMAND": "C:/x/plink.exe"}) == {"GIT_SSH_COMMAND": "C:/x/plink.exe -batch"} and repo.quiet_ssh({"GIT_SSH": "x"}) == {})
        c.that("where a sign-in is wanted, that is said, and nobody is asked", r.sign_in and time.monotonic() - began < 20, (r.not_asked, r.sign_in))
        step = sending.Step(r)
        c.that("it can still be sent, as git asks then; and that is said", step.unasked and not sending.cannot(r), sending.cannot(r))
        c.go([step])
        c.that("it ends with that, and not as a failure", step.state == "sign-in", (step.state, step.said))
        os.environ.update({"GIT_TERMINAL_PROMPT": "0", "GCM_INTERACTIVE": "never"})      # as somebody's own surroundings may say, and those of a check do
        line, env = sending.by_hand(step)
        for k in ("GIT_TERMINAL_PROMPT", "GCM_INTERACTIVE"):
            del os.environ[k]
        c.that("and in the terminal it is the same line, with git free to ask", line[1:] == step.line[1:] and "GIT_TERMINAL_PROMPT" not in env and "GCM_INTERACTIVE" not in env, line)
    finally:
        refuser.shutdown()


class Hands:
    """The window, with somebody at its keys and no terminal."""

    def __init__(self, name, *folders, size=(120, 36)):
        self.hub, self.size, self.at = repos.Hub(name, list(folders), kept=repos.Kept()), size, time.monotonic() + 100
        self.hub.begin()
        self.settle()
        self.draw()

    def settle(self, seconds=60):
        end = time.monotonic() + seconds
        while time.monotonic() < end and not (self.hub.jobs.empty() and self.hub.events.empty()):
            try:
                do, then, busy = self.hub.jobs.get_nowait()
                try:
                    what = do()
                except Exception as e:
                    what = e
                self.hub.hears(("came", then, what, busy))
            except queue.Empty:
                pass
            while not self.hub.events.empty():
                self.hub.hears(self.hub.events.get())

    def draw(self):
        page = self.hub.draw(*self.size)
        assert all(len(r) == page.width for r in page.rows)
        return page.text()

    def press(self, *keys, gap=3.0):
        for k in keys:
            self.at += gap
            self.hub.hears(("key", k), self.at)
            self.settle()
            shown = self.draw()
            self.settle()
        return self.draw() if keys else shown

    def letter(self, name):
        return next(l for r, l in self.hub.letters.items() if r.name == name)


def window(c):
    t = toys.an_evening(c.t.path("evening"))
    c.t = t
    os.environ["GIT_CONFIG_GLOBAL"] = t.path("gitconfig")
    was = {n: t.there(n) for n in ("loom", "zengine", "weaveros", "garden")}
    here = {n: t.git(n, "rev-parse", "main") for n in was}
    h = Hands("push", t.top)
    text = h.draw()
    for words in ("nothing is sent before your yes", "weaveros", "4 commits to send", "2 things to look at first", "something is in the way", "1 newer commit is there", "no remote is named in it", "2 files are changed and not committed"):
        c.that("the list says: " + words, words in text, text)
    def under(text):
        """{the heading: the repositories below it} of the list."""
        out, at = {}, "to send"
        for l in text.split("\n"):
            m = re.match(r" \u2500\u2500 (.+?)\s*$", l)
            at = m[1] if m else at
            m = re.match(r" (\w)  (?:\[.\] |    )?([\w-]+) ", l)
            if m:
                out.setdefault(at, []).append(m[2])
        return out
    got = under(text)
    c.that("each stands under a heading that is so: one that turned out to be behind parts nothing", got == {"to send": ["garden", "loom", "weaveros", "zengine"], "something is in the way": ["recipes"], "nothing to send": ["elsewhere-recipes", "notes"]}, got)
    c.that("and none of them slips out of the list", sum(map(len, got.values())) == len(h.hub.shown), got)
    c.that("p with none picked asks for one", "Pick one first" in h.press("p"))
    text = h.press(h.letter("recipes"))
    c.that("one that cannot go is not picked, and it is said why", not h.hub.picked and "bring that in first" in text.splitlines()[-1] + text.splitlines()[-2], text[-300:])
    text = h.press(h.letter("weaveros"), h.letter("loom"), h.letter("zengine"))
    c.that("three are picked by their letters", "3 picked" in text and text.count("[x]") == 3, text)
    text = h.press("p") + h.press(" ") + h.press(" ")
    for words in ("Send these 3?", "push --no-follow-tags --recurse-submodules=no origin", here["loom"] + ":refs/heads/main", "after loom: it names", "after loom and zengine", "sends all 3"):
        c.that("before the yes it says: " + words, words in " ".join(text.split()), text)
    h.press("home")
    # whose finger is on y already
    h.hub.pages[-1].since = None
    h.draw()
    h.hub.hears(("key", "y"), time.monotonic() + 0.1)
    c.that("a y that comes with the question is none", {n: t.there(n) for n in was} == was and "too soon" in h.draw(), h.draw()[-200:])
    c.that("n goes back, and nothing is sent", "Nothing was sent" in h.press("n") and {n: t.there(n) for n in was} == was)
    # a commit is made between the look and the yes
    h.press("p")
    late = t.commit("loom", "Made in the meantime", {"late.txt": "x\n"})
    text = h.press("y")
    c.that("what moved is shown again, and asked again", "Something moved since you looked" in text and {n: t.there(n) for n in was} == was, text)
    text = h.press("y")
    c.that("then it goes: all three are there", "All of it is there" in text and t.there("loom") == late and t.there("weaveros") == here["weaveros"] and t.there("zengine") == here["zengine"], text)
    text = h.press("r")
    c.that("and the list says so", h.hub.pages[1:] == [] and "all of it is there" in text and not h.hub.picked, text)
    # `r` while it still looks: what changed after that look began is seen, too
    h.hub.look_again()
    t.write("notes/late.txt", "x\n")
    late = h.hub.jobs.queue[0][0]
    late()      # it has looked already, and nobody heard of it yet
    h.hub.hears(("key", "r"), h.at + 1)
    seen = [0]
    was_look, repos.repo.found_in = repos.repo.found_in, lambda *a, **k: seen.__setitem__(0, seen[0] + 1) or was_look(*a, **k)
    h.settle()
    repos.repo.found_in = was_look
    c.that("`r` that is pressed while it looks is not lost: it looks once more", seen[0] == 2, seen)
    # a field that a key opened: what is typed next is typed, and a key that is still down is not
    typed = []
    h.hub.pages[-1].press, was_press = (lambda key: (setattr(h.hub, "writing", window_.Typing(h.hub, "words", "", window_.Line("", many=False), typed.append)), True)[1] if key == "m" else False), h.hub.pages[-1].press
    h.press("m"), h.press("m", gap=0.3), h.press("e", gap=0.1), h.press("m", gap=0.1), h.press("m", gap=0.12), h.press("enter")
    c.that("a word may begin with the letter that opened its field, and soon", typed == ["memm"], typed)
    h.hub.writing = None
    h.press("m"), h.press("m", gap=0.5), [h.press("m", gap=0.033) for _ in range(9)], h.press("a"), h.press("enter")
    c.that("and one that is held down writes nothing there", typed[1:] == ["a"], typed)
    h.hub.writing, h.hub.pages[-1].press = None, was_press
    # what went wrong stays to be read
    h.hub.say("That went wrong", "bad", 60), h.press("x", gap=1), h.hub.say("and this is by the way", "ask"), h.press("x", gap=1)
    c.that("what went wrong is not wiped away by the next key, nor by something lesser", "That went wrong" in h.draw(), h.draw()[-300:])
    was_size, h.size = h.size, (80, 24)
    h.press("home"), h.press(*["down"] * 9), h.hub.say("\n".join("row %d of what is said" % n for n in range(9)), "bad", 60)
    text, chosen = h.draw().split("\n"), h.hub.pages[-1].chosen()
    c.that("what is said in many rows lies over nothing: what is chosen is in sight above it", chosen is not None and any(all(x[2] == "chosen" for x in row[:3]) for row in h.hub.page.rows[1:15]) and text[15:] == [text[15]] + text[16:] and "row 0 of" in text[15] and "row 8 of" in text[23], "\n".join(text))
    h.size = was_size
    h.press("x", gap=5)
    c.that("and later it is", "That went wrong" not in h.draw(), h.draw()[-300:])
    # a page with a fault in it
    bad = pages.Help(h.hub)
    bad.lines = lambda width, now: 1 / 0
    h.hub.push(bad)
    c.that("a page that cannot be drawn is closed, and that is said; the window goes on", h.hub.safely(h.hub.draw, *h.size) is None and "ZeroDivisionError" in h.draw() and len(h.hub.pages) == 1, h.draw()[-300:])
    # what comes in above what is chosen moves the rows, and not the choice
    page = h.hub.pages[-1]
    page.at = next(i for i, x in enumerate(page.kept[1]) if x[1] and x[1][0] == "repository" and x[1][1].name == "notes")
    page.mine = True      # as Down, a letter or a click have it
    h.draw()
    first, spot = next(x[1][1] for x in page.kept[1] if x[1]), page.at - page.top
    h.hub.looks[first] = [] if h.hub.looks.get(first) else [looks.Look("a secret", "x")]
    h.hub.version += 1
    h.draw()
    c.that("what is chosen stays chosen, whatever comes in above it", page.chosen()[1].name == "notes", page.chosen()[1].name)
    c.that("and it moves on the screen no more than it has to", page.at - page.top == spot or page.top == 0, (page.at, page.top, spot))
    h.hub.look_again(), h.settle(), h.draw()
    c.that("also when all of them were looked at anew", page.chosen()[1].name == "notes" and page.chosen()[1] in h.hub.shown, page.chosen()[1].name)
    # one with something in it to look at first
    text = h.press(h.letter("garden"), "p")
    c.that("a warning stands on top, with its file and row", "Look at these 2 things first" in text and "settings.py:1" in text and "ghp_\u2026" in text and "a1B2c3" not in text, text)
    text = h.press("y")
    c.that("y alone does not pass it", t.there("garden") == was["garden"] and "`s`, and then a word" in text, text[-300:])
    c.that("nor does another word", "another word" in h.press("s", *"yes", "enter") and t.there("garden") == was["garden"])
    text = h.press("s", *"send", "enter")
    c.that("the word does", t.there("garden") == here["garden"] and "is there" in text, text)
    # going into one
    h = Hands("push", t.top)
    h.press(*["down"] * 9)
    h = Hands("commits", t.top)
    h.hub.since = "2 days ago"
    h.hub.look_again(), h.settle()
    text = h.draw()
    c.that("the commits, since a time", "commits in" in text and "Merge night/terminal-door" in text and "PUSH" not in text, text)
    text = h.press(h.letter("weaveros"))
    c.that("one of them, its commits under the merge that brought them", "\u2514" in text and "Commits" in text and "To look at" not in text, text)
    c.that("its files", "terminal" in h.press("tab") and "desk_door.cpp" in h.draw())
    text = h.press("enter")
    c.that("and what changed in one", "@@" in text and "+// the door" in text or "+# a check" in text or "+" in text, text)
    h.press("c")
    c.that("c copies all of it", c.copies and "+# WeaverOS" in c.copies[-1] and "\u2514" not in c.copies[-1], c.copies[-1][:300])
    text = h.press("escape", "escape", "s", "ctrl-u", *"the flood", "enter")
    c.that("words that are no time are said to be none", "no time that git knows" in " ".join(text.split()), text[-300:])
    for name in ("push", "commits", "commit"):
        h = Hands(name, t.top)
        for size in ((20, 5), (40, 10), (80, 24), (213, 60)):
            h.size = size
            h.draw()
            for keys in (("enter",), ("tab", "tab"), ("escape",), ("*", "p"), ("escape",), ("?",), ("escape",)):
                h.press(*keys)
                if h.hub.over:
                    break
        c.that("%s can be drawn at every size" % name, True)
    for name in ("push", "commits", "commit"):
        h = Hands(name, t.top)
        h.press("enter")
        went = len(h.hub.pages)
        h.press("back"), h.press("back"), h.press("back")
        c.that("in %s Backspace is one step back, and never leaves" % name, went > 1 and len(h.hub.pages) == 1 and not h.hub.over, (went, len(h.hub.pages), h.hub.over))
        h.press("escape")
        c.that("which Escape does", h.hub.over)
    # a folder that is named is kept
    # as the program itself, where nothing is a repository
    out = subprocess.run([sys.executable, "-B", os.path.join(HERE, "repos.py"), "commits", "--since", "2 days ago", "--plain", "--in", t.top], cwd=os.path.dirname(t.top), capture_output=True, text=True, encoding="utf-8", **toys.system.NO_WINDOW)
    c.that("`--since` is understood wherever it is started", out.returncode == 0 and "Merge night/terminal-door" in out.stdout and not out.stderr, out.stdout + out.stderr)
    out = subprocess.run([sys.executable, "-B", os.path.join(HERE, "repos.py"), "commits", "--since", "the flood", "--plain"], cwd=os.path.dirname(t.top), capture_output=True, text=True, encoding="utf-8", **toys.system.NO_WINDOW)
    c.that("and words that are no time are named", out.returncode == 1 and "no time that git knows" in out.stderr, out.stdout + out.stderr)
    was = {n: t.there(n) for n in was}
    out = subprocess.run([sys.executable, "-B", os.path.join(HERE, "repos.py"), "push", "--plain"], cwd=os.path.dirname(t.top), capture_output=True, text=True, encoding="utf-8", **toys.system.NO_WINDOW)
    c.that("`--plain` says it, and does nothing", out.returncode == 0 and "recipes: " in out.stdout and {n: t.there(n) for n in was} == was, out.stdout + out.stderr)
    os.remove(t.path("..", "data", "git", "repositories.json"))
    h = Hands("push")
    c.that("with none known it says how to name them", "names a folder" in h.draw(), h.draw())
    text = h.press("+", *t.path("nowhere"), "enter")
    c.that("one that is not there is said, and the line stays to be mended", "is not there" in " ".join(text.split()) and h.hub.writing is not None, " ".join(text.split())[-300:])
    h.press("escape")
    was_scan, os.scandir = os.scandir, lambda f=".": (_ for _ in ()).throw(PermissionError(13, "no")) if str(f) == t.path("shut") else was_scan(f)
    os.makedirs(t.path("shut"))
    try:
        text = h.press("+", *t.path("shut"), "enter")
        c.that("one that this account may not look into is not called empty", "may not look into" in " ".join(text.split()), text[-300:])
        h.press("escape")
    finally:
        os.scandir = was_scan
    text = h.press("+", *t.top, "enter")
    c.that("a folder that is named is looked in, and kept", "loom" in text and repos.Kept().folders == [os.path.abspath(t.top)], (text[:300], repos.Kept().folders))


def hostile(c):
    """Repositories that somebody else made: names and words that steer a terminal, and settings that start programs."""
    t = c.t
    t.repository("odd")
    mark = t.path("it-ran")
    script = t.write("run.sh", "#!/bin/sh\necho x > '%s'\n" % mark.replace("\\", "/"))
    os.chmod(script, 0o755)
    sh = script.replace("\\", "/")
    for key in ("core.fsmonitor", "diff.external", "diff.x.textconv", "core.pager", "core.editor", "core.askpass"):
        t.git("odd", "config", key, sh)
    t.write("odd/.gitattributes", "* diff=x\n")
    t.commit("odd", "\x1b[2J\x1b]0;title\x07 it steers\u202e\n\n\x1b[31mred", {"a\u202eb.txt": "\x1b[2J\x1b[H\n" * 3, "b.txt": "x\r\ny\rz\n"})
    if os.path.exists(mark):      # git itself ran one of them as the commit was made
        os.remove(mark)
    h = Hands("push", t.top)
    seen = h.draw() + h.press("enter") + h.press("enter") + h.press("end") + h.press("escape", "tab", "enter") + h.press("escape", "tab", "enter") + h.press("escape", "tab")
    c.that("nothing that steers a terminal comes onto a page", not any(x in seen for x in ("\x1b", "\x07", "\u202e", "\r")), repr(seen[:200]))
    c.that("a look starts none of the programs that a repository names", not os.path.exists(mark))
    r = c.look("odd")
    r.commit_change(r.commits[0]), r.change(r.held_to, r.sha), looks.through(r, ME)
    c.that("nor does anything that is shown", not os.path.exists(mark))
    os.makedirs(t.path("data", "git"), exist_ok=True)
    for words in ("", "[]", "null", "{", '{"folders": 5}', '{"folders": [5, null, "%s"]}' % sh, "[" * 100000):
        t.write("data/git/repositories.json", words)
        k = repos.Kept()
        c.that("a file of folders that somebody spoiled: %s" % words[:20], isinstance(k.folders, list) and all(isinstance(f, str) for f in k.folders))
        k.add(t.top)
        if k.wrong:
            c.that("and it is left as it is", open(t.path("data", "git", "repositories.json"), encoding="utf-8").read() == words)


def chain(c):
    """A game names a library, that names an engine, that names the bus: each at a commit, in a small file. And one that has no place there yet."""
    t = c.t
    for name in ("bus", "engine", "library", "game", "tools"):
        t.repository(name)

    def names(name, other, sha, message=None):
        return t.commit(name, message or "It names %s at %s" % (other, sha[:7]), {name + ".json": '{\n  "form": 1,\n  "%s": {"repo": "https://github.com/x/%s", "ref": "%s"}\n}\n' % (other, other, sha)})
    bus = t.commit("bus", "A lane", {"lane.txt": "1\n"})
    engine = names("engine", "bus", bus)
    library = names("library", "engine", engine)
    names("game", "library", library)
    all_ = {n: c.look(n) for n in ("game", "library", "engine", "bus", "tools")}
    first, found = looks.named(all_["game"], list(all_.values()), [all_["game"]])
    c.that("alone, each link that leads nowhere is said", not first and [(l.words.split(" is not")[0], l.where) for l in found] == [
        ("%s of library" % library[:9], "game.json:3"), ("%s of engine, which library names," % engine[:9], "library: library.json:3"), ("%s of bus, which engine names," % bus[:9], "engine: engine.json:3")], [(l.words, l.where) for l in found])
    steps = c.steps("game", "bus", "library", "engine")
    c.that("together, the order is from what each names, and no list", [s.name() for s in steps] == ["bus", "engine", "library", "game"], [s.name() for s in steps])
    t.git("library", "push", "-q", "origin", "main")      # somebody sent the one in the middle by hand
    all_ = {n: c.look(n) for n in all_}
    first, found = looks.named(all_["game"], list(all_.values()), [all_["game"], all_["engine"], all_["bus"]])
    c.that("one in the middle that is there already hides nothing behind it", [r.name for r in first] == ["engine", "bus"] and not found, ([r.name for r in first], [l.words for l in found]))
    order = looks.in_order([all_["game"], all_["engine"], all_["bus"]], {all_[n]: looks.named(all_[n], list(all_.values()), [all_["game"], all_["engine"], all_["bus"]])[0] for n in ("game", "engine", "bus")})
    c.that("nor from the order", [r.name for r in order] == ["bus", "engine", "game"], [r.name for r in order])
    c.go([s for s in c.steps("game", "engine", "bus")])
    c.that("then all of it is there", all(t.there(n) == t.git(n, "rev-parse", "main") for n in ("bus", "engine", "library", "game")))
    # two that name each other end somewhere
    a = names("bus", "game", t.git("game", "rev-parse", "main"))
    names("game", "bus", a, "It names what names it")
    all_ = [c.look(n) for n in ("game", "bus")]
    first = {r: looks.named(r, all_, all_)[0] for r in all_}
    c.that("a circle is gone round once", sorted(r.name for r in looks.in_order(all_, first)) == ["bus", "game"])
    # a place that is not made yet
    t.repository("realm", remote=False)
    place = t.path("there", "realm-origin.git")
    t.git("realm", "remote", "add", "origin", place)
    h = Hands("push", t.path("realm"))
    text = " ".join(h.draw().split()).lower()
    c.that("one whose place is not there says so, and is not picked", h.hub.shown[0].missing and "there is no repository at" in text and "goes on by itself once it is there" in text and not h.hub.picked, text[:600])
    h.press(h.letter("realm"))
    c.that("not by its letter either", not h.hub.picked)
    text = " ".join(h.press("m").split())
    c.that("`m` says how one is made, both ways, and chooses neither", "--private" in text and "--public" in text and "yours alone to choose" in text, text[:900])
    h.press("escape")
    t.git("", "init", "-q", "--bare", "there/realm-origin.git")
    h.hub.asked_last = 0
    h.hub.tick(), h.settle()
    text = h.draw()
    c.that("once it is there, it goes on by itself", "has a place now" in text and "1 commit to send" in text and "a new branch" in text, text[:500])
    text = h.press(h.letter("realm"), "p", "y")
    c.that("and is sent, as the first that is there", t.there("realm") == t.git("realm", "rev-parse", "main") and "All of it is there" in text, text[:500])
    r = repo.Repository(t.path("realm"))
    for address, name in (("https://github.com/Krealsion/realm.git", "gh repo create Krealsion/realm --private"), ("git@github.com:Krealsion/realm.git", "gh repo create Krealsion/realm --private")):
        r.address = address
        c.that("the line has the name that the address has", sending.making(r)[0][1] == name, sending.making(r))
    r.address, r.name = "", "The Realm"
    c.that("and for one with no address, the folder that it is in", sending.making(r)[1][1].startswith("gh repo create The-Realm --public --source ") and sending.making(r)[1][1].endswith(" --remote origin"), sending.making(r))
    for said, is_so in (("remote: Repository not found.\nfatal: repository 'https://github.com/x/y/' not found", True), ("fatal: 'C:/x' does not appear to be a git repository", True), ("fatal: unable to access 'https://x/': Could not resolve host: x", False), ("fatal: could not read Username", False)):
        c.that("not there, or only not reached: %s" % said[-34:], bool(repo.NOT_THERE.search(said)) == is_so)


def the_pulls(c):
    """A pull request for a branch of its own: by gh, and by GitHub's own page where gh is not there or nobody is signed in."""
    t, seen = c.t, []
    pullpages.browse = lambda address: seen.append(address) or True
    t.github()
    t.repository("loom", remote=False), t.at_github("loom", "Krealsion/Loom")
    main = t.git("loom", "rev-parse", "main")
    t.git("loom", "switch", "-q", "-c", "night/ports")
    t.commit("loom", "A port in use is refused", {"a.txt": "1\n"}), t.commit("loom", "And said", {"a.txt": "2\n"})
    t.git("loom", "switch", "-q", "main"), t.commit("loom", "A lane", {"b.txt": "1\n"}), t.merge("loom", "night/ports", "Merge night/ports: on Windows a port in use is refused")
    here = t.git("loom", "rev-parse", "main")
    there = lambda branch: t.git("github/Krealsion/Loom.git", "rev-parse", "-q", "--verify", "refs/heads/" + branch, well=False)  # noqa: E731
    h = Hands("push", t.path("loom"), size=(130, 60))
    h.press("home")
    text = h.press("o")
    for words in ("Open a pull request for loom?", "what gets better, and", "what stays as it was", "how it was seen to", "It says nothing yet to who looks at it", "4 commits, ", "main of github.com/Krealsion/Loom", "gh pr create --repo Krealsion/Loom --base main"):
        c.that("before the yes it shows: " + words, words in text, text)
    c.that("the commits are no text, and stand folded below", "A lane" not in text and here[:9] not in text.replace("git -C", "").split("what will be done")[0], text)
    text = h.press("f")
    c.that("and `f` unfolds them", all(w in text for w in ("A lane", "Merge night/ports", "A port in use is refused")), text)
    h.press("f")
    c.that("with no title there is no yes", "It has no title yet: `1` writes it" in h.press("y") and there("a-change") == "", h.draw())
    h.press("escape"), h.press("home", "o")
    # who writes is led from one question to the next, and each letter is kept
    text = h.press("1", *"On Windows a port in use is refused", "enter")
    c.that("after the title it asks what gets better", h.hub.writing is not None and "what gets better, and for whom" in h.hub.writing.label, text)
    c.that("and the branch is called by the title", "on-windows-a-port-in-use, which is new there" in text and "--head on-windows-a-port-in-use" in text, text)
    h.press(*"Two programs on one port do not fight.", "enter", "enter", *"- the second says so", "escape")
    c.that("then what stays", "what stays as it was" in h.hub.writing.label, h.hub.writing.label)
    h.press("escape")
    c.that("and nothing more, where nothing was written", h.hub.writing is None and "It does not say what stays as it was" in h.draw(), h.draw())
    text = h.press("4", *"by a test on both", "escape")
    said = h.hub.pages[-1].words
    c.that("all of it is one text, in the order in which it is read", said == "Two programs on one port do not fight.\n\n- the second says so\n\n**How it was seen to hold:** by a test on both\n", said)
    c.that("it is kept, also when the window is closed", "On Windows a port in use is refused" in Hands("push", t.path("loom"), size=(130, 60)).press("home", "o"), "")
    h.press("t", "ctrl-u", *"A lane", "enter")
    text = h.press("y")
    c.that("a title that is one commit's is asked about before the yes", "The title is that of one commit, and 4 go in" in text and "once more opens it as it is" in " ".join(text.split()) and there("a-lane") == "", text)
    h.press("t", "ctrl-u", *"On Windows a port in use is refused", "enter")
    h.press("w", "ctrl-end", "ctrl-home"), h.press("escape")
    h.hub.pages[-1].words = "4 commits:\n\n- A lane\n- Merge night/ports: on Windows a port in use is refused\n"
    h.hub.pages[-1].keep()
    c.that("and so is a text that is a list of the commits", "The text is a list of the commits" in h.press("y") and there("on-windows-a-port-in-use") == "", h.draw())
    h.hub.pages[-1].words = "Two programs on one port do not fight.\n\n- A lane\n\n**How it was seen to hold:** by a test on both\n"
    h.hub.pages[-1].keep()
    h.draw()
    c.that("nothing was sent by looking", there("on-windows-a-port-in-use") == "" and not [x for x in t.gh_state()["calls"] if x["words"][:2] == ["pr", "create"]])
    h.press("t", "ctrl-u", *"A port that is taken is refused", "enter")
    text = h.press("w", *"What a maker met.", "enter", "enter", "escape")
    c.that("title and text are written over", "A port that is taken is refused" in text and "What a maker met." in text and "- A lane" in text, text)
    h.press("b", "ctrl-u", *"no name", "enter")
    c.that("a branch has a name that git takes", "no name for a branch" in h.draw())
    text = h.press("ctrl-u", *"day/ports", "enter")
    c.that("and another one, when that is said", "day/ports, which is new there" in text and "--head day/ports" in text, text)
    h.press("e", "ctrl-u", *"nowhere", "enter")
    c.that("it goes only into a branch that is there", "There is no branch nowhere there" in " ".join(h.draw().split()))
    h.press("escape", "d")
    c.that("n sends nothing", "Nothing was sent" in h.press("n") and there("day/ports") == "")
    h.press("home", "o"), h.press("t", "ctrl-u", *"A port that is taken is refused", "enter"), h.press("w", *"What a maker met: \u65e5\u672c", "enter", "escape")
    text = h.press("y")
    call = next((x for x in t.gh_state()["calls"] if x["words"][:2] == ["pr", "create"]), {"words": [], "given": ""})
    c.that("after the yes the branch is there, and main as it was", there("a-port-that-is-taken-is") == here and there("main") == main, text)
    c.that("and gh was given the title and the text", call["words"][call["words"].index("--title") + 1] == "A port that is taken is refused" and call["given"].startswith("What a maker met: \u65e5\u672c\n") and "--draft" not in call["words"], call)
    c.that("its address is there, to open and to copy", "https://github.com/Krealsion/Loom/pull/64" in text and h.press("c") and c.copies[-1] == "https://github.com/Krealsion/Loom/pull/64", (text, c.copies[-1:]))
    h.press("enter")
    c.that("it opens in the browser, when that is asked for", seen == ["https://github.com/Krealsion/Loom/pull/64"], seen)
    # a second time for the same branch
    h.press("escape"), h.press("home", "o")
    text = h.draw()
    c.that("where one is open for these very commits, that one is shown, and no other is opened", "#64" in text and "A port that is taken is refused" in text and "is open for just these commits" in text, text)
    h.press("escape")
    t.commit("loom", "And one more", {"e.txt": "1\n"}), h.press("r")
    text = h.press("home", "o")
    c.that("with a commit more, that goes on top of the one that is open", "Send what is new to #64 of loom?" in text and "And one more" in text and "gh pr create" not in text and "A lane" not in text, text)
    n = len([x for x in t.gh_state()["calls"] if x["words"][:2] == ["pr", "create"]])
    text = h.press("y")
    here = t.git("loom", "rev-parse", "main")
    c.that("and its branch has it then, by the yes alone", there("a-port-that-is-taken-is") == here and "pull/64" in text and "It is open: A port that is taken is refused" in text and n == len([x for x in t.gh_state()["calls"] if x["words"][:2] == ["pr", "create"]]), text)
    # another one, as if there were none
    t.gh_state(pulls=[]), t.git("github/Krealsion/Loom.git", "update-ref", "-d", "refs/heads/a-port-that-is-taken-is")
    # a line that no history here takes
    def says(title, words):
        page = h.hub.pages[-1]
        page.write("title", title)
        page.words = words
        page.keep()
        return h.draw()
    whole = "They do not fight any more.\n\n**What stays as it was:** all else\n\n**How it was seen to hold:** by a test\n"
    h.press("escape"), h.press("r"), h.press("home", "o"), says("Ports are told from each other", whole)
    text = h.press("w", "end", "enter", "enter", *"Co-Authored-By: Claude <noreply@anthropic.com>", "escape")
    c.that("a line that credits an AI is held, as the merge writes the text into the history", "It credits an AI" in text and "a word is asked for" in text and "It has a co-author line" not in text, text)
    n = len([x for x in t.gh_state()["calls"] if x["words"][:2] == ["pr", "create"]])
    h.press("y")
    c.that("and y does not pass it", n == len([x for x in t.gh_state()["calls"] if x["words"][:2] == ["pr", "create"]]))
    h.press("n")
    # gh says no
    t.gh_state(pulls=[], refuses="pull request create failed: GraphQL: something (createPullRequest)\n")
    h.press("home", "o"), says("Ports are told from each other", whole)
    text = h.press("y")
    c.that("when gh refuses, that is said, with GitHub's own page for it", "was not opened" in text and "something (createPullRequest)" in " ".join(text.split()) and "compare/main...ports-are-told-from-each-other?expand=1" in "".join(text.split()), text)
    # nobody is signed in: it works all the same
    t.gh_state(signed_in=False, refuses="")
    t.commit("loom", "One more", {"c.txt": "1\n"}), seen.clear()
    h.press("escape"), h.press("home", "o")
    text = " ".join(h.draw().split())
    c.that("with nobody signed in it says so, and what it does instead", "obody is signed in to gh" in text and "GitHub's own page opens in your browser" in text and "gh pr create" not in text, text[-1500:])
    h.press("b", "ctrl-u", *"day/more", "enter"), h.press("t", "ctrl-u", *"One & more", "enter")
    h.press("y")
    c.that("the branch is sent, and the page opened with title and text in it", there("day/more") == t.git("loom", "rev-parse", "main") and seen and seen[0].startswith("https://github.com/Krealsion/Loom/compare/main...day/more?expand=1&title=One%20%26%20more&body="), seen)
    long = pulls.page_of("a/b", "main", "x", "T", "w" * 9000)
    c.that("a text that is too long for an address is left out of it", long == "https://github.com/a/b/compare/main...x?expand=1&title=T", long[:90])
    os.environ["WEAVEROS_CHECK_GH"] = ""
    was, os.environ["PATH"] = os.environ["PATH"], t.path("nothing")
    try:
        c.that("and with no gh at all", "is not here" in pulls.ready() or own.WINDOWS and os.path.isfile(os.path.expandvars(r"%ProgramFiles%\GitHub CLI\gh.exe")), "")
    finally:
        os.environ["PATH"] = was
        os.environ["WEAVEROS_CHECK_GH"] = t.env["WEAVEROS_CHECK_GH"]
    # what moves between the look and the yes
    t.gh_state(signed_in=True, pulls=[])
    h.press("escape"), h.press("r"), h.press("home", "o"), says("My own title", whole)
    later = t.commit("loom", "In the meantime", {"d.txt": "1\n"})
    text = h.press("y")
    c.that("what moved is shown again, with the words that were written", "Something moved since you looked" in text and "My own title" in text and "What stays" not in text and "all else" in text and not t.gh_state()["pulls"], text)
    c.that("with the commit that came", later[:9] in h.press("f"), h.draw())
    h.press("y")
    c.that("and then it goes", [p["title"] for p in t.gh_state()["pulls"]] == ["My own title"])
    # one commit; and what the project wants them to begin with
    t.repository("garden", {".github/pull_request_template.md": "## What changed\n\n## How it was seen\n"}, remote=False), t.at_github("garden", "Krealsion/garden")
    t.git("garden", "switch", "-q", "-c", "day/water"), t.commit("garden", "It waters itself\n\nTwice a day.", {"w.txt": "1\n"})
    r = c.look("garden")
    c.that("of one commit it is that one's own words, after what the project begins with", pulls.begun(r, r.commits) == ("It waters itself", "## What changed\n\n## How it was seen\n\nTwice a day."), pulls.begun(r, r.commits))
    # a text that an agent laid ready, for this very commit
    box = t.path("box")
    t.write("data/config.txt", "# outbox = elsewhere\noutbox = %s\n" % box)
    lay = lambda sha, name="garden": t.write("box/pull-requests/%s.md" % name, "# The garden waters itself\r\n\r\nfor %s\r\n\r\nNobody has to be at home.\r\n\r\n- caf\u00e9\r\n" % sha)
    lay("0123456789")
    c.that("a text for another commit is not taken", pulls.laid(r) is None and pulls.begun(r, r.commits)[0] == "It waters itself", pulls.begun(r, r.commits))
    lay(r.sha[:9], "other")
    c.that("nor one for another repository", pulls.laid(r) is None, pulls.laid(r))
    lay(r.sha[:9])
    c.that("the one for this commit is what it begins with", pulls.begun(r, r.commits) == ("The garden waters itself", "Nobody has to be at home.\n\n- caf\u00e9\n"), pulls.begun(r, r.commits))
    h = Hands("push", t.path("garden"))
    text = h.press("home", "o")
    c.that("and the window shows it whole, and says that an agent wrote it", "The garden waters itself" in text and "Nobody has to be at home." in text and "An agent of yours wrote this, and laid it ready for just this commit" in " ".join(text.split()), text)
    text = h.press("t", "ctrl-u", *"My own title", "enter")
    c.that("what was changed is one's own, and no agent's", "My own title" in text and "An agent of yours wrote this" not in text and "You wrote this" in text, text)
    c.that("and the agent's can be had again", "The garden waters itself" in h.press("a") and "An agent of yours wrote this" in h.draw(), h.draw())
    h.press("n")
    lay("0123456789")
    text = " ".join(h.press("home", "o").split())
    c.that("one that lies there for another commit is not taken, and that is said", "laid words ready, and for the commit 012345678: you stand on %s" % r.sha[:9] in text and "Nobody has to be at home" not in text, text)
    text = " ".join(h.press("a").split())
    c.that("but by who asks for it", "Nobody has to be at home." in text and "does it say what came since?" in text, text)
    h.press("n"), os.remove(t.path("data/config.txt")), os.remove(t.path("data/git/pull-requests.json"))
    h = Hands("push", t.path("garden"))
    c.that("a branch of its own keeps its name", "day/water, which is new there" in h.press("home", "o"), h.draw())
    t.repository("elsewhere")
    h = Hands("push", t.path("elsewhere"))
    t.commit("elsewhere", "x"), h.press("r")
    c.that("one that does not go to GitHub is told so", "opened at GitHub from here" in h.press("home", "o"), h.draw()[-300:])


def says(c):
    """The text of a pull request: its parts, whoever wrote it, and what of it is asked about."""
    by_hand = "Loom keeps its word.\n\n**What gets better**\n\n- more\n\n**What stays as it was:** no message is another.\n\n**How it was seen to hold:** by tests, on both.\n\nThe commits tell the rest. Please merge with a merge commit.\n"
    c.that("a text that somebody wrote is found in its parts", [saying.part(by_hand, n) for n in ("stays", "held")] == ["no message is another.", "by tests, on both."] and saying.part(by_hand, "better").endswith("- more"), saying.parts(by_hand))
    c.that("a part that is put back is no change", saying.put(by_hand, "stays", saying.part(by_hand, "stays")) == by_hand, saying.put(by_hand, "stays", saying.part(by_hand, "stays")))
    c.that("another one changes that part alone", saying.put(by_hand, "stays", "all of it") == by_hand.replace("no message is another.", "all of it"), saying.put(by_hand, "stays", "all of it"))
    c.that("one that goes takes its heading along, and nothing else", saying.put(by_hand, "stays", "") == by_hand.replace("**What stays as it was:** no message is another.\n\n", ""), saying.put(by_hand, "stays", ""))
    text = saying.put(saying.put(saying.put("", "held", "seen"), "better", "Good"), "stays", "- a\n- b")
    c.that("written in any order it reads in the one", text == "Good\n\n**What stays as it was:**\n\n- a\n- b\n\n**How it was seen to hold:** seen\n", text)
    text = saying.put("Good\n\nPlease merge with a merge commit.\n", "held", "seen")
    c.that("what is said to who merges stays at the end", text == "Good\n\n**How it was seen to hold:** seen\n\nPlease merge with a merge commit.\n", text)
    template = "## What changed\n\n## How it was tested\n"
    c.that("a heading of the project's own is one, too", "## How it was tested\nby eye\n" in saying.put(template, "held", "by eye").replace("\n\n", "\n"), saying.put(template, "held", "by eye"))
    c.that("words in a sentence are no heading", "held" not in saying.parts("It says how it was seen to hold.\nHow it was seen: well.\n"))
    titles = ["A port is told", "A lane keeps its order", "Merge x: y"]
    asks = lambda title, text, begins="": [(name, much) for _, name, much in saying.wants(title, text, titles, begins)]  # noqa: E731
    c.that("nothing said is asked about", asks("Ports", "") == [("better", True)] and asks("Ports", template, template) == [("better", True)], asks("Ports", ""))
    c.that("so is a list of the commits, however it is written", all(asks("Ports", text)[:1] == [("better", True)] for text in ("- A port is told\n- A lane keeps its order\n", "3 commits:\n\n- x\n", "* 0123456789 A port is told.\n* 9876543210 a lane keeps its order\n")), "")
    c.that("and a title that is one of theirs", ("title", True) in asks("A port is told", by_hand), asks("A port is told", by_hand))
    c.that("one that says all of it is asked nothing", asks("Ports are told", by_hand) == [], asks("Ports are told", by_hand))
    c.that("and one that names a commit is no list of them", ("better", True) not in asks("Ports", "Everybody hears which port is taken.\n\n- A port is told\n- and the second program says so\n- which took an hour before\n"))
    kept = saying.Kept()
    os.makedirs(os.path.dirname(kept.path), exist_ok=True)
    for bad in ("", "[1]", "{\"a/b\": 3}", "{\"a/b\": {\"title\": 1, \"text\": []}}", "[" * 5000):
        with open(kept.path, "w", encoding="utf-8") as f:
            f.write(bad)
        c.that("a file that is not as it should be is none", kept.of("a/b") is None, bad[:20])
    kept.keep("a/b", "T", "caf\u00e9", 5)
    c.that("what is kept is there again", saying.Kept().of("a/b") == ("T", "caf\u00e9", 5), saying.Kept().of("a/b"))
    kept.keep("a/b", "", "", 0)
    c.that("and gone when nothing is left of it", saying.Kept().all() == {}, saying.Kept().all())

    def pull(**more):
        return reviewing.Pull("a/b", {"number": 1, "headRefOid": "a" * 40, "baseRefName": "main", "createdAt": "2026-12-24T08:00:00Z", "mergeable": "MERGEABLE", **more})
    check = lambda name, end="", state="COMPLETED": {"name": name, "status": state, "conclusion": end}  # noqa: E731
    for what, more, says_, how in (("nothing", {}, "", None), ("what changed the same places", {"mergeable": "CONFLICTING"}, "changed the same places", reviewing.STOPS), ("a check that is red, by its name", {"statusCheckRollup": [check("linux", "FAILURE"), check("windows", "SUCCESS")]}, "A check is red: linux", reviewing.STOPS),
                                   ("checks that still run, how many", {"statusCheckRollup": [check("linux", "", "IN_PROGRESS"), check("windows", "SUCCESS")]}, "1 of 2 checks have not ended", reviewing.WAITS), ("changes that somebody asked for", {"reviewDecision": "CHANGES_REQUESTED"}, "asked for changes", reviewing.STOPS),
                                   ("a yes that is missing", {"reviewDecision": "REVIEW_REQUIRED"}, "without somebody's yes", reviewing.STOPS), ("a draft", {"isDraft": True}, "It is a draft", reviewing.STOPS), ("rules that nobody tells", {"mergeStateStatus": "BLOCKED"}, "The rules of main", reviewing.STOPS),
                                   ("what GitHub does not know yet", {"mergeable": "UNKNOWN"}, "still works out", reviewing.WAITS)):
        way = reviewing.in_the_way(pull(**more), time.time())
        c.that("what is in the way of a merge is said: " + what, way == [] if not says_ else len(way) == 1 and says_ in way[0][0] and way[0][1] == how, way)
    fresh = pull(createdAt=time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()))
    c.that("one that was opened this minute waits for its checks", "has not begun" in str(reviewing.in_the_way(fresh, time.time())), reviewing.in_the_way(fresh, time.time()))


def the_way(c):
    """Three that need each other, from the list to the last merge, as somebody goes it who was never there."""
    t = c.t = toys.a_morning(c.t.path("morning"))
    os.environ["GIT_CONFIG_GLOBAL"] = t.path("gitconfig")
    h = Hands("push", t.top, size=(150, 45))
    main = lambda where: t.git("github/Krealsion/%s.git" % where, "rev-parse", "main")  # noqa: E731
    looked = []

    def checks(end):
        """What GitHub's checks say from now on; and the window looks once more, as it does by itself after some seconds."""
        s = t.gh_state()
        for p in s["pulls"]:
            p["statusCheckRollup"] = [{"name": "windows", "status": "COMPLETED", "conclusion": "SUCCESS"}, {"name": "linux", "status": "COMPLETED" if end else "IN_PROGRESS", "conclusion": end}]
        t.gh_state(pulls=s["pulls"])
        looked.append(1)
        h.hub.pages[-1].look_on(time.monotonic() + 1000 * len(looked))
        h.settle()
        return h.draw()

    def write(title):
        return h.press("1", *title, "enter", *"Everybody has it better", "escape", *"All else", "escape", *"by a test", "escape")
    text = h.draw()
    c.that("the list says what the two ways are", "`p` then sends it straight to its branch" in text and "`o` opens a pull request instead" in text and "To send 4" in text and "Pull requests" in text, text)
    for name in ("weaveros", "loom", "zengine"):
        h.press(h.letter(name))
    text = h.press("o")
    names = [w for w in re.findall(r"^ \d  \S+\s+(\w+)", text, re.M)]
    c.that("several go one after the other, in the order in which they need each other", names == ["loom", "zengine", "weaveros"] and "after loom, as it names a commit of that" in text and "0 of 3 are in" in text, text)
    c.that("and what comes next is chosen, and said", "Enter  opens the pull request for loom" in text, text[-300:])
    h.press("enter")
    before = main("Loom")
    write("Loom keeps its word")
    text = h.press("y")
    c.that("once it is open, it says what comes now", all(w in text for w in ("It is open: Loom keeps its word", "What comes now", "GitHub has not begun to try it yet", "Then `g` merges it, with a merge commit", "zengine is next: `n` opens its pull request")), text)
    text = checks("")
    c.that("how far the checks are", "1 of 2 checks have not ended" in text and "about ten" in text, text)
    text = checks("FAILURE")
    c.that("one that is red, by its name", "A check is red: linux" in text and "\u25b6" not in text, text)
    text = checks("SUCCESS")
    c.that("and that nothing is in the way any more, with the key that merges", "GitHub tried it, and nothing is in the way" in text and " g  merges it" in text, text)
    text = h.press("g")
    c.that("the merge is asked about, and it is a merge commit unless one says otherwise", "Merge #64 into main" in text and "(\u25cf) a merge commit" in text and main("Loom") == before, text)
    text = h.press("y")
    c.that("then it is in, by a merge commit", "It is in main now, by a merge commit" in text and t.git("github/Krealsion/Loom.git", "rev-list", "--parents", "-1", "main").count(" ") == 2, text)
    c.that("the next one is the usual step", " n  opens the one for zengine" in h.draw() or "zengine is next: `n`" in text, h.draw())
    text = h.press("n")
    c.that("which is not told that the one before were missing: that went there a minute ago", "Open a pull request for zengine?" in text and "nobody else can get" not in text, text)
    write("Zengine knows the way"), h.press("y")
    text = h.press("escape")
    c.that("back on the list of them the first is ticked off", "1 of 3 is in" in text and "\u221a  loom      is in main, by #64" in text and "#65 is open" in text, text)
    s = t.gh_state()      # somebody merges that one in the browser
    s["pulls"][1]["state"] = "MERGED"
    t.gh_state(pulls=s["pulls"])
    text = checks("SUCCESS")
    c.that("one that was merged elsewhere is ticked off, too", "2 of 3 are in" in text and "Enter  opens the pull request for weaveros" in text, text)
    text = h.press("escape")
    c.that("in the list one that only has something newer there is in nobody's way", "nothing to send" in text and "Nothing of yours waits here" in text and "something is in the way" not in text, text)
    # the other list, by one key
    s["pulls"][1]["state"] = "OPEN"
    t.gh_state(pulls=s["pulls"])
    h.press("r")
    text = h.draw()
    c.that("the list says of a repository which one is open, and what is in its way", "pull request #65 is open: " in text and "Pull requests 1" in text, text)
    text = h.press("tab")
    c.that("one key goes over to those that are open", "PULLS" in text and "#65" in text and "GitHub has not begun to try it yet" in text, text)
    c.that("and back", "PUSH" in h.press("tab"), h.draw())
    y = next(i for i, row in enumerate(h.draw().split("\n")) if "Pull requests" in row)
    h.hub.hears(("mouse", "click", h.draw().split("\n")[y].index("Pull requests"), y))
    c.that("so does the mouse", "PULLS" in h.draw(), h.draw())


def the_commit(c):
    """What goes into a commit: files, parts of files, the message; and that it is that, and nothing else."""
    t = c.t
    rows = ["row %d" % n for n in range(1, 41)]
    t.repository("garden", {"a.txt": "\n".join(rows) + "\n", "crlf.txt": b"one\r\ntwo\r\nthree\r\n", "old.txt": "x\n", "CONTRIBUTING.md": "# Contributing\n\n## Commits\n\nA commit's message says what holds.\n\n## Other\n\nNothing of it, but for the commits that it is built with.\n"})
    changed = list(rows)
    changed[2], changed[30] = "row 3 is another", "row 31 is another"
    t.write("garden/a.txt", "\n".join(changed) + "\n"), t.write("garden/crlf.txt", b"one\r\nTWO caf\xe9\r\nthree\r\n"), t.write("garden/new/n.txt", "n\n"), t.write("garden/new/m.txt", "m\n")
    os.remove(t.path("garden", "old.txt"))
    staged = lambda: t.git("garden", "diff", "--cached", "--name-only").split("\n")  # noqa: E731
    before = t.git("garden", "rev-parse", "HEAD")
    h = Hands("commit", t.top)
    text = h.draw()
    c.that("the list says what is in no commit yet", "what is changed, and in no commit yet" in text and "4 files" in text, text)      # a new folder is one row there
    text = h.press(h.letter("garden"))
    for words in ("a  [ ] a.txt", "new, and unknown to git", "taken out", "0 of 5 files go into it", "There is none yet.", "From CONTRIBUTING.md", "A commit's message says what holds."):
        c.that("the window has: " + words, words in text, text)
    c.that("and nothing of the rules that is about something else", "Nothing of it" not in text)
    files = [p for _, p in h.hub.pages[-1].r.loose]
    letter = lambda path: pages.LETTERS[files.index(path)]  # noqa: E731
    text = h.press(letter("new/n.txt"))
    c.that("a letter takes a file, and git itself knows it", staged() == ["new/n.txt"] and "1 of 5 files go into it" in text, (staged(), text))
    h.press(letter("new/n.txt"))
    c.that("and leaves it again; the file stays", staged() == [""] and os.path.isfile(t.path("garden", "new", "n.txt")), staged())
    # parts of a file
    h.hub.pages[-1].at = next(i for i, row in enumerate(h.hub.pages[-1].kept[1]) if row[1] == ("file", "a.txt"))
    text = h.press("enter")
    c.that("a file opens in the places that changed", text.count("stays out of it") == 2 and "row 3 is another" in text and "row 31 is another" in text, text)
    text = h.press("s")
    c.that("one of them is taken", text.count("   goes into the commit") == 1 and "row 31 is another" in t.git("garden", "diff", "--cached") and "row 3 is another" not in t.git("garden", "diff", "--cached"), t.git("garden", "diff", "--cached"))
    text = h.press("escape")
    c.that("and that is said of the file", "[~] a.txt" in text and "a part of it goes" in text, text)
    h.press("enter", "s")
    text = h.press("a")
    c.that("each keeps its letter there, too", "a  [x] row" in text and "s  [ ] row" in text, text)
    h.press("a")
    c.that("and left again by its letter", t.git("garden", "diff", "--cached") == "", t.git("garden", "diff", "--cached"))
    h.press("s", "escape")
    # one with other ends of rows and other letters: byte by byte
    c.that("rows that end as Windows ends them are shown without a sign for it, and where that is all, it is said", "\u00b7" not in "".join(w for row in window_.change_rows("@@ -1 +1 @@\n-one\r\n+two\r\n", 80) for w, _ in row[0]) and "only the ends" in str(window_.change_rows("@@ -1 +1 @@\n-one\r\n+one\n", 80)))
    h.hub.pages[-1].at = next(i for i, row in enumerate(h.hub.pages[-1].kept[1]) if row[1] == ("file", "crlf.txt"))
    h.press("enter", "a", "escape")
    got = subprocess.run(["git", "show", ":crlf.txt"], cwd=t.path("garden"), env=t.env, capture_output=True).stdout
    c.that("a part is taken byte by byte, whatever letters it has", got == b"one\r\nTWO caf\xe9\r\nthree\r\n", got)
    h.press(letter("old.txt"))
    c.that("a file that was taken out goes, too", "old.txt" in staged(), staged())
    # the message
    text = h.press("p")
    c.that("with no message there is no question, but the line to write it in", h.hub.writing is not None and "no message yet" in text, text[-300:])
    text = h.press(*"Tidy.", "enter", *"why", "escape")
    c.that("what of it is not as it should be is said", "After the title comes an empty row" in text and "ends without a point" in text, text)
    h2 = Hands("commit", t.top)
    c.that("it is kept, also for the next time", "Tidy." in h2.press(h2.letter("garden")), h2.draw())
    h.press("m", "ctrl-u", "back", "back", "enter", "enter", *"It was too long.", "escape")
    text = h.press("p")
    c.that("before the yes: the line, who, the words, the files", all(w in " ".join(text.split()) for w in ("commit -F -", "on the branch main, by Krealsion <krealsion@example.org>", "It was too long.", "3 files", "crlf.txt", "old.txt")) and "n.txt" not in text, text)
    c.that("nothing is committed yet", t.git("garden", "rev-parse", "HEAD") == before)
    c.that("a file opens as it goes into the commit", "+row 31 is another" in h.press("enter") and "row 3 is another" not in h.draw(), h.draw())
    h.press("escape")
    # what is added meanwhile does not go along
    t.git("garden", "add", "new/m.txt")
    text = h.press("y")
    c.that("what was added meanwhile is noticed, and nothing committed", "another than you saw" in " ".join(text.split()) and t.git("garden", "rev-parse", "HEAD") == before, text[-400:])
    h.press("escape", "r", "p")
    t.git("garden", "reset", "-q", "HEAD", "--", "new/m.txt"), h.press("escape", "r", "p")
    text = h.press("y")
    now = t.git("garden", "rev-parse", "HEAD")
    c.that("after the yes it is there, with just that in it", now != before and t.git("garden", "show", "--format=%B", "--name-only").split() == "Tidy It was too long. a.txt crlf.txt old.txt".split() and "committed: %s" % now[:9] in text, (t.git("garden", "show", "--format=%B", "--name-only"), text[-300:]))
    c.that("the other part is as it was, in the file alone", "row 3 is another" in t.git("garden", "diff") and "row 31" not in t.git("garden", "diff").replace(" row 31 is another", ""), t.git("garden", "diff"))
    c.that("the message is used up", repos.Kept().folders == [] and "Tidy" not in h.press("escape"), h.draw())
    # a secret, and a line that no history here takes
    t.write("garden/key.txt", "%s\n" % TOKEN)
    h.press("r")
    files[:] = [p for _, p in h.hub.pages[-1].r.loose]
    h.press(letter("key.txt"), "m", *"A key", "enter", "enter", *"Co-Authored-By: Claude <noreply@anthropic.com>", "escape")
    text = h.press("p")
    c.that("a secret is found before it is in a commit, and so is a credit to an AI", "A token of GitHub's" in text and "key.txt:1" in text and "credits an AI" in text and TOKEN not in text, text)
    h.press("y")
    c.that("and y does not pass them", t.git("garden", "rev-parse", "HEAD") == now)
    h.press("escape", letter("key.txt"))
    c.that("each file keeps its letter, whatever is taken", [p for _, p in h.hub.pages[-1].r.loose] == files, [p for _, p in h.hub.pages[-1].r.loose])
    # a hook that says no
    hook = t.write("garden/.git/hooks/pre-commit", "#!/bin/sh\necho 'not like this' >&2\nexit 1\n")
    os.chmod(hook, 0o755)
    h.press(letter("a.txt"), "m", "ctrl-u", *["back"] * 60, *"Again", "escape", "p")
    text = h.press("y")
    c.that("a hook of the person's own is heard, and what it says is there", "not like this" in text and t.git("garden", "rev-parse", "HEAD") == now, text[-300:])
    os.remove(hook)
    # the first commit of all, and somebody whom git does not know
    t.git("", "init", "-q", "first"), t.write("first/x.txt", "x\n")
    h = Hands("commit", t.path("first"))
    h.press(h.letter("first"), "*"), h.press("*"), h.press("*", "m", *"It begins", "escape", "p")
    h.press("y")
    c.that("the first commit of a repository", t.git("first", "log", "--format=%s") == "It begins" and t.git("first", "show", "--name-only", "--format=") == "x.txt", h.draw())
    t.write("first/y.txt", "y\n")
    with open(t.path("nobody"), "w") as f:
        f.write("[safe]\n\tdirectory = *\n")
    was, os.environ["GIT_CONFIG_GLOBAL"] = os.environ["GIT_CONFIG_GLOBAL"], t.path("nobody")
    try:
        h = Hands("commit", t.path("first"))
        text = h.press(h.letter("first"), "*", "m", *"Next", "escape", "p")
        c.that("who is not known to git yet is told how that is mended", "does not know yet who you are" in text and "git config --global user.name" in text, text)
        h.press("y")
        c.that("and nothing is committed until then", t.git("first", "log", "--format=%s") == "It begins")
    finally:
        os.environ["GIT_CONFIG_GLOBAL"] = was
    # a merge that is not done
    t.repository("recipes"), t.commit("recipes", "Bread", {"b.txt": "mine\n"}), t.git("recipes", "switch", "-q", "-c", "other", "HEAD~1"), t.commit("recipes", "Other bread", {"b.txt": "theirs\n"}), t.git("recipes", "merge", "-q", "main", well=False)
    h = Hands("commit", t.path("recipes"))
    text = h.press(h.letter("recipes"), "a")
    c.that("a file with a merge in it that is not done is not taken", "Mend it first" in text and "AA" in t.git("recipes", "status", "--porcelain"), text)
    c.that("nor is anything committed over it", "not done in every file" in h.press("p"))
    # from `push`, where such files are seen
    h = Hands("push", t.path("garden"))
    c.that("`push` leads there from the files that are not committed", "COMMIT  garden" in h.press("home", "enter", "tab", "tab", "w"), h.draw())


DIFF = """diff --git a/src/port.cpp b/src/port.cpp
index 1111111..2222222 100644
--- a/src/port.cpp
+++ b/src/port.cpp
@@ -10,4 +10,5 @@ int open() {
 // row ten
-  bind(0);
+  bind(loopback);
+  return 1;
 // row thirteen
 }
diff --git a/old.txt b/old.txt
deleted file mode 100644
index 1111111..0000000
--- a/old.txt
+++ /dev/null
@@ -1,2 +0,0 @@
--- a row that looks like a head
-gone
"""


def the_review(c):
    """Reading a pull request, answering at its rows, and merging it: with a stand-in for gh, which writes down what it was told."""
    t, seen = c.t, []
    pullpages.browse = lambda address: seen.append(address) or True
    t.github()
    t.repository("loom", remote=False), t.at_github("loom", "Krealsion/Loom")
    t.git("loom", "switch", "-q", "-c", "ports")
    sha = t.commit("loom", "A port in use is refused", {"a.txt": "1\n"})
    t.git("loom", "switch", "-q", "main")
    t.repository("weaveros", {"weaveros.json": "{\"loom\": {\"ref\": \"%s\"}}\n" % sha}, remote=False), t.at_github("weaveros", "Krealsion/WeaverOS")
    t.repository("elsewhere")
    check = lambda name, end, status="COMPLETED": {"__typename": "CheckRun", "name": name, "status": status, "conclusion": end, "detailsUrl": "https://github.com/x/%s" % name}  # noqa: E731
    one = {"where": "Krealsion/Loom", "number": 64, "title": "A port in use is refused", "author": {"login": "ada"}, "headRefName": "ports", "headRefOid": sha, "url": "https://github.com/Krealsion/Loom/pull/64", "body": "What a maker met.\r\n\x1b[2JIt \u202esteers.",
           "statusCheckRollup": [check("linux", "SUCCESS"), check("windows", "FAILURE"), check("slow", "", "IN_PROGRESS")], "diff": DIFF, "comments": [{"id": 5, "path": "src/port.cpp", "line": 11, "side": "RIGHT", "body": "Why not zero?", "user": {"login": "grace"}, "created_at": "2026-12-24T09:00:00Z"}],
           "commits": [{"oid": sha, "messageHeadline": "A port in use is refused", "messageBody": "Two could listen.", "authors": [{"name": "Ada"}]}]}
    mine = {**one, "number": 65, "title": "My own", "author": {"login": "Krealsion"}, "isDraft": True, "statusCheckRollup": [], "commits": [], "comments": []}
    t.gh_state(pulls=[one, mine])
    pull = lambda n=64: next(p for p in t.gh_state()["pulls"] if p["number"] == n)  # noqa: E731
    h = Hands("pulls", t.top, size=(130, 44))
    text = h.draw()
    for words in ("2 open", "Krealsion/Loom", "#64", "A port in use is refused", "1 red, 1 still running, 1 green", "ada", "Krealsion/WeaverOS", "Nothing is open.", "a draft", "no checks"):
        c.that("the list has: " + words, words in text, text)
    c.that("and nothing that does not go to GitHub", "elsewhere" not in text)
    text = h.press("a")
    c.that("one of them: who, from where, the checks, its words", all(w in text for w in ("ada", "from ports into main", "\u25b2 windows", "What a maker met.")) and "\x1b" not in text and "\u202e" not in text, text)
    text = h.press("tab")
    c.that("what it changes, with the number of each row", "11  +  bind(loopback);" in " ".join(text.split(" ")) or "   11  +  bind(loopback);" in text, text)
    c.that("and what was said at a row, beneath it", text.index("bind(loopback)") < text.index("Why not zero?") < text.index("return 1;") and "grace" in text, text)
    rows = reviewing.rows_of(DIFF)
    c.that("each row has its place: those that go on the left, the others on the right", [(p, n, s) for _, p, n, s in rows if p] == [("src/port.cpp", 10, "RIGHT"), ("src/port.cpp", 11, "LEFT"), ("src/port.cpp", 11, "RIGHT"), ("src/port.cpp", 12, "RIGHT"), ("src/port.cpp", 13, "RIGHT"), ("src/port.cpp", 14, "RIGHT"),
                                                                                                                                 ("old.txt", 1, "LEFT"), ("old.txt", 2, "LEFT")], [(p, n, s) for _, p, n, s in rows if p])
    # something is said at two rows
    page = h.hub.pages[-1]

    def at(row):
        page.at = next(i for i, x in enumerate(page.kept[1]) if x[1] == ("row", *row))
    at(("src/port.cpp", 12, "RIGHT"))
    text = h.press("enter", *"Say why 1.", "escape")
    c.that("a remark stands under its row, and says that it is not sent", "you, not sent yet" in text and "Say why 1." in text, text)
    at(("old.txt", 2, "LEFT"))
    h.press("enter", *"Good.", "enter", *"Gone.", "escape")
    c.that("nothing was sent by that", not pull().get("reviews"))
    h2 = Hands("pulls", t.top, size=(130, 44))
    c.that("they are there again after the window was closed", "Your remarks 2" in h2.press("a"), h2.draw())
    text = h.press("v")
    c.that("the answer shows them all, and nothing is chosen yet", "src/port.cpp, row 12" in text and "Say why 1." in text and "(\u25cf)" not in text and "pulls/64/reviews" in text, text)
    c.that("y wants to know first what it is", "Say first what it is" in h.press("y") and not pull().get("reviews"))
    h.press("2", "w", *"Nearly.", "escape")
    text = h.press("y")
    got = (pull().get("reviews") or [{}])[0]
    c.that("the review is about the commit that was looked at, with each remark at its row", got == {"commit_id": sha, "event": "REQUEST_CHANGES", "body": "Nearly.", "comments": [
        {"path": "old.txt", "line": 2, "side": "LEFT", "body": "Good.\nGone."}, {"path": "src/port.cpp", "line": 12, "side": "RIGHT", "body": "Say why 1."}]}, got)
    c.that("and they are used up", "sent to #64: asks for changes" in text and "Your remarks" in text and "Your remarks 2" not in text and not h.hub.pages[-1].remarks, text)
    # somebody adds to it meanwhile
    h.press("v", "1")
    state = t.gh_state()
    state["pulls"][0]["headRefOid"] = "b" * 40
    t.gh_state(pulls=state["pulls"])
    text = " ".join(h.press("y").split())
    c.that("what was added since the look is not taken unseen", len(pull()["reviews"]) == 1 and "Something was added to it since you looked" in text and h.hub.pages[-1].p.sha == "b" * 40, text[-400:])
    # merging
    text = h.press("g")
    c.that("before a merge it says what is red, and what still runs", "A check that is red" in text and "windows" in text and "A check that still runs" in text and "a word is asked for" in text, text)
    c.that("and the very line", "gh pr merge 64 --repo Krealsion/Loom --merge --match-head-commit %s" % ("b" * 40) in " ".join(text.split()), text)
    h.press("y")
    c.that("y alone does not pass that", pull().get("state") is None)
    h.press("n")
    state = t.gh_state()
    state["pulls"][0].update(headRefOid=sha, statusCheckRollup=[check("linux", "SUCCESS")])
    t.gh_state(pulls=state["pulls"])
    h.press("r"), h.press("g")
    c.that("with everything green one y is enough", "Look at" not in h.draw() and " y " in h.draw(), h.draw())
    text = h.press("2")
    c.that("a way that would lose a commit that is named elsewhere is held", "weaveros" in text and "only a merge commit keeps it" in " ".join(text.split()) and "--squash" in text, text)
    h.press("1", "d")
    text = h.press("y")
    c.that("it is merged, by a merge commit", pull().get("merged") == "--merge" and "#64 is in main now" in text and "pull --ff-only" in text and "--delete-branch" in t.gh_state()["calls"][-2]["words"] + [w for x in t.gh_state()["calls"][-6:] for w in x["words"]], text)
    c.that("and is not in the list any more", "#64" not in "\n".join(l for l in h.draw().split("\n") if "is in main" not in l), h.draw())
    # one's own
    c.that("one that is left keeps its letter when the other is gone: a key for it may be on its way", " s  #65" in h.draw() and " a  #" not in h.draw(), h.draw())
    text = h.press("s", "v")
    c.that("one's own can be talked about, and not taken: GitHub does not let one", text.count("not for one of your own") == 2, text)
    t.gh_state(refuses="gh: Can not approve your own pull request (HTTP 422)\n")
    text = " ".join(h.press("1", "y").split())
    c.that("and what GitHub says to it is said in plain words", "lets nobody take, or refuse, a pull request of their own" in text, text[-300:])
    t.gh_state(refuses="")
    # a line that the merge would write into the history
    state = t.gh_state()
    state["pulls"][1].update(isDraft=False, body="It is done.\n\n\U0001f916 Generated with [Claude Code](https://claude.com/claude-code)")
    t.gh_state(pulls=state["pulls"])
    h.press("escape", "r")
    text = h.press("g")
    c.that("a credit to an AI in its text is held, as the merge writes that down", "the merge writes it into the history" in " ".join(text.split()), text)
    # what gh says is of any shape
    for said in ([], {}, [5, None], [{"number": "x"}], [{"number": 1, "headRefOid": "zz"}]):
        try:
            got = [reviewing.Pull("a/b", p) for p in said if isinstance(p, dict)] if isinstance(said, list) else []
        except repo.Wrong:
            got = "said"
        c.that("what has not its shape is none: %s" % str(said)[:30], got in ([], "said"), got)
    odd = reviewing.Pull("a/b", {"number": 1, "headRefOid": "a" * 40, "title": 5, "author": "x", "statusCheckRollup": [None, {}, {"state": "ERROR", "context": 7}], "createdAt": 5, "body": None})
    c.that("and what has other things in it is read as far as it goes", (odd.title, odd.author, [x.state for x in odd.checks]) == ("", "somebody", ["runs", "red"]), (odd.title, odd.author, [x.state for x in odd.checks]))
    t.gh_state(signed_in=False)
    h = Hands("pulls", t.top)
    c.that("with nobody signed in, that is said, with the line that does it", "gh auth login" in h.draw(), h.draw())
    t.gh_state(signed_in=True, closed_to=["Krealsion/WeaverOS"])
    h = Hands("pulls", t.top)
    c.that("one that cannot be asked holds up no other", "Could not resolve to a Repository" in h.draw() and "#65" in h.draw(), h.draw())
    for size in ((20, 5), (40, 10), (80, 24), (213, 60)):
        h.size = size
        h.draw(), h.press("a", "tab", "tab", "tab", "v", "escape", "g", "escape", "escape", "escape")
        if h.hub.over:
            h = Hands("pulls", t.top, size=size)
    c.that("the review can be drawn at every size", True)


PARTS = {"review": (the_review, {}), "commit": (the_commit, {}), "pulls": (the_pulls, {}), "says": (says, {}), "way": (the_way, {}), "chain": (chain, {}), "reads": (reads, {}), "looks": (the_looks, {}), "sends": (sends, {}), "window": (window, {}), "hostile": (hostile, {})}

if __name__ == "__main__":
    sys.exit(own.tried(Git, PARTS))
