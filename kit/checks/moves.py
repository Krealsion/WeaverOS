"""moves: the folder of an application that is worked on goes elsewhere while it runs, and whoever has to know it knows it.

For session/move.cpp, and what `status` says of a folder that is gone.
"""
CHECK = {"seconds": 40, "parts": {"gone": {}, "native": {}, "boxed": {"needs": ["box"]}, "seen": {}, "claude": {}, "refused": {}, "dragged": {}, "power": {"seconds": 90}}}

import hashlib
import json
import os
import re
import shutil
import subprocess
import sys

import trial
from trial import PIECE, REPO, WEAVE, Check, own, until

BOXED, READS = (os.path.join(REPO, "build", "pieces", n + ".wasm") for n in ("check-piece", "boxed-piece"))


class Part(Check):
    """A session with an application in a folder of its own, as one that is worked on has it."""

    def __init__(self, name, asking=False, person=False):
        super().__init__()
        self.s, self.data, self.asking = trial.Trial("moves-" + name), own.folder("moves-files"), asking
        if person:
            self.s.write("guests.json", {"listen": self.s.port, "guests": [{"name": "joshua", "credential": "secret-of-joshua", "person": True}, {"name": "ada", "credential": "secret-of-ada"},
                                                                              {"name": "grace", "credential_sha256": hashlib.sha256(b"secret-of-grace").hexdigest()}]})  # by a pass, from another account
        self.that("the session starts", self.s.start(asking=asking), self.s.last_words())

    def end(self):
        self.s.stop()

    def at(self, *names):
        return os.path.join(self.data, *names)

    def made(self, name="garden", library=PIECE):
        """Its folder, with its library where a build puts it, and a file that it brings."""
        folder = self.at(name)
        os.makedirs(os.path.join(folder, "assets")), os.makedirs(os.path.join(folder, "build-native", "pieces"))
        shutil.copyfile(library, os.path.join(folder, "build-native", "pieces", name + os.path.splitext(library)[1]))
        for file in (("assets", "note.txt"), ("CMakeLists.txt",), (name + ".cpp",)):
            with open(os.path.join(folder, *file), "w") as f:
                f.write("living_add_piece(%s %s.cpp)" % (name, name) if file == ("CMakeLists.txt",) else "of " + name)
        return folder

    def library(self, folder, name="garden"):
        inside = os.path.join(folder, "build-native", "pieces")
        return os.path.join(inside, os.listdir(inside)[0])


def gone(p):
    """One whose folder somebody moved by hand runs on, and it is said that it is not there."""
    s, folder = p.s, p.made()
    s.guest("load", "garden", p.library(folder), "--watch")
    s.guest("load-weave", "tally", s.lib(WEAVE, "tally" + os.path.splitext(WEAVE)[1]), "check.tally")
    p.that("of one whose folder is there nothing is said", "not there" not in s.guest("status"), s.guest("status"))
    os.rename(folder, p.at("elsewhere"))
    said = s.guest("status")
    p.that("one whose folder is gone runs on, and `status` says so", s.runs("garden") and "its folder is not there any more" in said, said)
    os.rename(os.path.join(s.home, "libs"), os.path.join(s.home, "more"))
    p.that("and of a weave as well", "check.tally" in s.guest("status") and s.guest("status").count("not there any more") == 2, s.guest("status"))
    os.rename(p.at("elsewhere"), folder)
    p.that("and no more once it is there again", until(lambda: s.guest("status").count("not there any more") == 1), s.guest("status"))


def files_that_name(old, *tops):
    """Every file below that has the folder's path in it, however it is written; logs and what is kept of the move apart, and what was
    set aside as it was then: whoever is given that is told anew where its files are."""
    want = re.compile(b"(?:" + b"|".join(re.escape(w.lower().encode()) for w in (old, old.replace("\\", "/"), old.replace("\\", "\\\\"))) + rb")(?![a-z0-9_-])")
    ours = {"session.log", "session.out", "said.txt", "moves.json", "answers.txt", "answers.txt.question"}
    out = []
    for top in tops:
        for d, dirs, names in os.walk(top):
            dirs[:] = [x for x in dirs if x not in ("core", "cores", "running", "copies")]  # programs, and what was then
            for n in names:
                if n in ours or n.endswith(".log"):
                    continue
                try:
                    with open(os.path.join(d, n), "rb") as f:
                        b = f.read().lower()
                except PermissionError:  # the lock, which nobody opens while the session runs
                    continue
                if want.search(b):
                    out.append(os.path.relpath(os.path.join(d, n), top))
    return out


NOW = "Nothing is done yet: the same line with `now` at its end does it."


def whole(p, kind, library):
    """There and back, while it runs: what is said, what is done, and who knows it."""
    s, data = p.s, own.folder("moves-data")
    s.stop()
    s.env = {**os.environ, "WEAVEROS_DATA": data, "USERPROFILE": data, "HOME": data}  # nobody's own
    s.start(asking=p.asking)
    p.made("garden", library), os.makedirs(p.at("tools")), os.makedirs(os.path.join(data, "git"), exist_ok=True)
    old, new = p.at("garden"), p.at("tools", "garden")
    with open(os.path.join(data, "git", "repositories.json"), "w") as f:
        json.dump({"folders": [p.at("tools")], "repositories": [old, p.at("gardens")]}, f)
    with open(os.path.join(old, "start.cmd"), "w") as f:
        f.write("@echo off\ncd %s\n" % old)
    s.guest("load", "garden", p.library(old), "--watch", "--assets", os.path.join(old, "assets"))
    if s.proc and p.asking:
        until(lambda: s.asked() == ["garden"])
        s.answer("garden", "allow")
        until(lambda: s.runs("garden"))
    s.guest("do", "garden", "press:Space", "press:Space")
    pid = s.proc.pid
    os.makedirs(os.path.join(data, ".claude", "projects", "".join(c if c.isalnum() else "-" for c in p.at("gardens"))))  # of another folder

    plan = s.guest("move", "garden", p.at("tools"))
    p.that("%s: the plan says from where to where, and that nothing is done" % kind, "garden goes from %s to %s: " % (old, new) in plan and NOW in plan and os.path.isdir(old), plan)
    p.that("whom it tells, and what is the person's own to tell", "told       the session" in plan and "told       push" in plan and "start.cmd in it names the old folder, in row 2" in plan and "not known" in plan, plan)
    p.that("what a native one opened by itself is said to be not known", ("what it opened by itself" in plan) == (kind == "native"), plan)
    p.that("and of Claude Code nothing, where there is nothing of it", "Claude" not in plan, plan)
    p.that("the yes for its files is told where there is one", ("the yes that you gave" in plan) == p.asking, plan)
    said = s.guest("move", "garden", p.at("tools"), "now")
    p.that("%s: `now` does it, and nobody is left untold" % kind, "garden is at %s now, and its window stayed open" % new in said and "the session, " in said and "push." in said and "NOT TOLD" not in said and os.path.isdir(new) and not os.path.exists(old), said)
    p.that("it ran on in the same session, and was not begun anew", "Count: 2" in s.guest("read", "garden") and s.proc.pid == pid and s.guest("notes", "garden").count("loaded for") == 1, s.guest("notes", "garden"))
    p.that("no file names the old folder but the person's own", files_that_name(old, s.home, data, new) == ["start.cmd"], files_that_name(old, s.home, data, new))
    with open(os.path.join(data, "git", "repositories.json")) as f:
        p.that("push has it there, and all else as it was", json.load(f) == {"folders": [p.at("tools")], "repositories": [new, p.at("gardens")]})
    p.that("nobody is asked for it", len(s.asked()) == (1 if p.asking else 0), s.asked())
    trial.rebuild(p.library(new)) if kind == "native" else None
    if kind == "native":
        p.that("new code in the new folder is taken by itself", until(lambda: "new code is running" in s.guest("notes", "garden"), 10), s.guest("notes", "garden"))
    s.stop(), s.start(asking=p.asking)
    p.that("%s: after a restart it comes back from there" % kind, until(lambda: s.runs("garden")) and "Count: 2" in s.guest("read", "garden") and new in s.guest("who", "garden"), s.guest("notes", "garden"))
    plan = s.guest("move", "garden", "back")
    said = s.guest("move", "garden", "back", "now")
    p.that("and `back` takes it back", "garden goes from %s to %s: " % (new, old) in plan and "garden is at %s now" % old in said and os.path.isdir(old) and not os.path.exists(new) and s.runs("garden"), (plan, said))
    p.that("with nothing left that names where it was", files_that_name(new, s.home, data, old) == [], files_that_name(new, s.home, data, old))


def native(p):
    whole(p, "native", PIECE)


def boxed(p):
    whole(p, "boxed", BOXED)
    # Its files are watched where they are now: this one reads one of them aloud.
    s, folder = p.s, p.made("reader", READS)
    secret = lambda at, words: open(os.path.join(at, "assets", "secret.txt"), "w").write(words)  # noqa: E731
    reads = lambda words: until(lambda: (s.guest("do", "reader", "press:R"), words in s.guest("read", "reader"))[1], 6)  # noqa: E731
    secret(folder, "said there")
    s.guest("load", "reader", p.library(folder), "--watch", "--assets", os.path.join(folder, "assets"))
    until(lambda: s.asked()[-1:] == ["reader"])
    s.answer("reader", "allow")
    p.that("one that reads a file aloud has it", until(lambda: s.runs("reader")) and reads("said there"), s.guest("read", "reader"))
    s.guest("move", "reader", p.at("tools"))
    if trial.system.WINDOWS:
        with open(os.path.join(folder, "CMakeLists.txt")):
            said = s.guest("move", "reader", p.at("tools"), "now")
        secret(folder, "said again")
        p.that("where it could not go it is watched as before", "open in another program" in said and reads("said again"), (said, s.guest("read", "reader")))
        s.guest("move", "reader", p.at("tools"))
    s.guest("move", "reader", p.at("tools"), "now")
    secret(p.at("tools", "reader"), "said here")
    p.that("and hears it when that is another in the new folder", reads("said here"), s.guest("read", "reader") + s.guest("notes", "reader"))


def seen(p):
    """`now` counts for a plan that was just seen, and for no other; and who may say it."""
    s, folder = p.s, p.made()
    s.guest("load", "garden", p.library(folder))
    said = s.guest("move", "garden", p.at("one"), "now", who="joshua")
    p.that("`now` for what nobody looked at does nothing, and shows it", "you had not seen this just now: the same line once more does it" in said and os.path.isdir(folder), said)
    said = s.guest("move", "garden", p.at("two"), "now", who="joshua")
    p.that("nor for another place than the one that was shown", "you had not seen this" in said and os.path.isdir(folder), said)
    with open(os.path.join(folder, "run.sh"), "w") as f:
        f.write(folder)
    said = s.guest("move", "garden", p.at("two"), "now", who="joshua")
    p.that("nor when something is different since", "you had not seen this" in said and "run.sh in it names the old folder" in said and os.path.isdir(folder), said)
    said = s.guest("move", "garden", p.at("two"), "now", who="ada")
    p.that("an agent hears what would be done, and that a person says it", "garden goes from" in said and "that is a person's to say" in said and os.path.isdir(folder), said)
    said = s.guest("move", "garden", p.at("two"), who="grace", more=("--credential", "secret-of-grace"))
    p.that("a guest from another account does not hear which folders there are", "is not for a guest from another account" in said and folder not in said, said)
    said = s.guest("move", "garden", p.at("two"), "now", who="joshua")
    p.that("and the same line once more does it", "garden is at %s now" % p.at("two") in said and os.path.isdir(p.at("two")), said)


def claude(p):
    """What Claude Code keeps by the folder's place is shown to the person with the whole line to type, and touched by nobody."""
    s, home = p.s, own.folder("moves-person")
    s.stop()
    s.env = {**os.environ, "USERPROFILE": home, "HOME": home}
    s.env.pop("CLAUDE_CONFIG_DIR", None)
    s.start()
    folder, new = p.made(), p.at("tools", "garden")
    os.makedirs(p.at("tools"))
    named = lambda f: os.path.join(home, ".claude", "projects", re.sub("[^A-Za-z0-9]", "-", f))  # noqa: E731
    os.makedirs(os.path.join(named(folder), "memory"))
    with open(os.path.join(named(folder), "memory", "MEMORY.md"), "w") as f:
        f.write("the plants want water")
    tool, it, ahead = os.path.join(folder, "serve it.py"), folder.replace("\\", "/"), p.at("ahead").replace("\\", "/")
    card = {"projects": {it: {"hasTrustDialogAccepted": True, "mcpServers": {"weaveros": {"type": "stdio", "command": "python", "args": [tool, "--as", "ada"], "env": {"TOKEN": "s3cret"}}}},
                         ahead: {"mcpServers": {"plants": {"type": "stdio", "command": "python", "args": [tool]}, "other": {"type": "http", "url": "https://example.org/mcp"}}}},
            "mcpServers": {"all": {"type": "stdio", "command": tool, "args": [], "env": {}}}}
    s.write(os.path.join(home, ".claude.json"), json.dumps(card))
    s.write(os.path.join(home, ".claude", "settings.json"), json.dumps({"hooks": {"Stop": [{"hooks": [{"type": "command", "command": tool}]}]}}))
    before = {os.path.join(d, n): open(os.path.join(d, n), "rb").read() for d, _, names in os.walk(home) for n in names}
    s.guest("load", "garden", p.library(folder))

    there = os.path.join(new, "serve it.py")
    line = "Move-Item -LiteralPath %s %s" if trial.system.WINDOWS else "mv %s %s"
    line %= (named(folder), named(new))
    plan = s.guest("move", "garden", p.at("tools"), who="joshua")
    rows = [r.strip() for r in plan.splitlines() if r.startswith("  yours")]
    p.that("what it remembers of the folder, with the line that takes it along", any("what Claude Code remembers of this folder" in r and r.endswith(line) for r in rows), rows)
    p.that("its server there, whole, but for what may be a secret", any("server 'weaveros'. In " + new in r and r.endswith("claude mcp add --scope local -e TOKEN=... weaveros -- python '%s' --as ada" % there) for r in rows) and "s3cret" not in plan, rows)
    p.that("one of another folder that runs from this one", any("In " + p.at("ahead") in r and r.endswith("claude mcp remove --scope local plants; claude mcp add --scope local plants -- python '%s'" % there) for r in rows), rows)
    p.that("one of every folder", any("In any folder: claude mcp remove --scope user all; claude mcp add --scope user all -- '%s'" % there in r for r in rows), rows)
    p.that("and a file of its own that names the folder; nothing of what has nothing to do with it", any("settings.json, row 1: " in r for r in rows) and "example.org" not in plan and len(rows) == 5, rows)
    said = s.guest("move", "garden", p.at("tools"), who="ada")
    p.that("an agent hears that there is something, and nothing of what", "a person who asks is shown what to type" in said and "serve it" not in said and "TOKEN" not in said, said)
    said = s.guest("move", "garden", p.at("tools"), "now", who="joshua")
    p.that("once it is done, what is the person's to do is said again", "garden is at %s now" % new in said and all(r in said for r in rows), said)
    p.that("and nothing of Claude's was touched", before == {os.path.join(d, n): open(os.path.join(d, n), "rb").read() for d, _, names in os.walk(home) for n in names})
    subprocess.run(["powershell", "-NoProfile", "-Command", line] if trial.system.WINDOWS else ["sh", "-c", line], capture_output=True)
    p.that("the line does what it says, as it stands", os.path.isfile(os.path.join(named(new), "memory", "MEMORY.md")) and not os.path.exists(named(folder)), os.listdir(os.path.join(home, ".claude", "projects")))


def refused(p):
    """What does not go changes nothing, and is said in words."""
    s, folder = p.s, p.made()
    loose = p.at("loose")
    os.makedirs(loose), os.makedirs(p.at("full", "garden"))
    shutil.copyfile(PIECE, os.path.join(loose, "field" + os.path.splitext(PIECE)[1]))
    s.guest("load", "garden", p.library(folder), "--watch"), s.guest("load", "field", os.path.join(loose, "field" + os.path.splitext(PIECE)[1]))

    def no(name, to, words):
        s.guest("move", name, to), s.guest("move", name, to, "now")
        said = s.guest("move", name, to)
        p.that("%s to %s: %s" % (name, os.path.basename(to), words), words in said and os.path.isdir(folder) and os.path.isdir(loose), said)
    no("gardn", p.at("x"), "there is nothing called 'gardn' here")
    no("garden", p.at("full"), "is there already")
    no("garden", os.path.join(folder, "assets", "deep"), "lies in the folder that is to go there")
    no("garden", p.at("none", "garden"), "there is no folder")
    no("garden", os.path.join(s.home, "garden"), "the session's own folder")
    no("garden", folder, "is there already")
    no("garden", "back", "was not moved yet")
    no("field", p.at("x"), "its library lies among other things")
    before = s.read("pieces.json")
    s.guest("move", "garden", p.at("x"))
    with open(os.path.join(folder, "garden.cpp")):  # as an editor or a compiler has one open
        said = s.guest("move", "garden", p.at("x"), "now") if trial.system.WINDOWS else "a file in it is open in another program"
    p.that("a file that is open elsewhere holds all of it where it is", "a file in it is open in another program" in said and os.path.isdir(folder) and not os.path.exists(p.at("x")) and s.read("pieces.json") == before, said)
    p.that("and nothing of it is left to be finished", not os.path.exists(os.path.join(s.home, "moving.json")) and s.runs("garden"), os.listdir(s.home))


def dragged(p):
    """One that somebody moved by hand: only whoever has to know is told."""
    s, folder = p.s, p.made()
    s.guest("load", "garden", p.library(folder)), s.guest("do", "garden", "press:Space")
    os.makedirs(p.at("things")), os.rename(folder, p.at("things", "garden"))
    p.that("`status` names the word for it", "`move garden <where it is now>`" in s.guest("status"), s.guest("status"))
    said = s.guest("move", "garden", p.at("nowhere"))
    p.that("where it is not is not believed", "is not at" in said, said)
    plan = s.guest("move", "garden", p.at("things"))
    said = s.guest("move", "garden", p.at("things"), "now")
    p.that("it is found where it is, also by the folder that it lies in", "garden is at %s already, and nobody was told" % p.at("things", "garden") in plan and "garden is at %s now" % p.at("things", "garden") in said, (plan, said))
    p.that("and all is well with it", "not there" not in s.guest("status") and s.runs("garden") and not files_that_name(folder, s.home), s.guest("status"))
    # and when the session was begun anew in between
    os.rename(p.at("things", "garden"), folder), s.stop(), s.start()
    p.that("after a restart it is not there", not s.runs("garden"), s.guest("status"))
    s.guest("move", "garden", folder)
    said = s.guest("move", "garden", folder, "now")
    p.that("and is opened again, with what it kept, once it is said where it is", until(lambda: s.runs("garden"), 5) and "Count: 1" in s.guest("read", "garden"), said)


def power(p):
    """The power goes at each of the points between two changes: the folder is at one place, and all say that one."""
    s = p.s
    s.stop()
    folder, new = p.made(), p.at("tools")
    s.start(), s.guest("load", "garden", p.library(folder), "--watch"), s.guest("do", "garden", "press:Space"), s.stop()
    ends = set()
    for n in range(1, 30):
        s.start("--cut-at", str(n))
        s.guest("move", "garden", new)
        s.guest("move", "garden", new, "now")
        if s.proc.poll() is None:
            p.that("without a cut it is done, at the %d. time" % n, os.path.isdir(new) and not os.path.exists(folder) and n > 5, n)
            break
        s.start(), s.guest("keep")  # what it keeps is told as it is put down the next time, within a quarter of a minute
        at = folder if os.path.isdir(folder) else new
        other = new if at == folder else folder
        ends.add(at)
        good = os.path.isdir(at) and not os.path.exists(other) and until(lambda: s.runs("garden"), 8) and "Count: 1" in s.guest("read", "garden") and not files_that_name(other, s.home) and not os.path.exists(os.path.join(s.home, "moving.json"))
        p.that("cut before change %d it is whole at one place, and comes back" % n, good, (at, files_that_name(other, s.home), s.guest("status"), s.guest("notes", "garden")))
        s.stop()
        if at == new:  # back by hand, for the next
            s.start(), s.guest("move", "garden", "back"), s.guest("move", "garden", folder), s.guest("move", "garden", folder, "now"), s.stop()
        if not good or not os.path.isdir(folder):
            break
    p.that("both ends were seen", len(ends) == 2, ends)


PARTS = {"gone": (gone, {}), "native": (native, {}), "boxed": (boxed, {"asking": True}), "seen": (seen, {"person": True}), "claude": (claude, {"person": True}), "refused": (refused, {}), "dragged": (dragged, {}), "power": (power, {})}

if __name__ == "__main__":
    sys.exit(own.tried(Part, PARTS))
