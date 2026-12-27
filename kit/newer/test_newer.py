"""test_newer: what `update` finds that is newer, and how it comes into a clone: from an agent's folder, from the web, and back; what it
refuses, and that nothing was changed then. On repositories made for it, with nobody asked outside of their folder.
"""
CHECK = {"seconds": 60, "needs": ["git"], "parts": {"found": {}, "whose": {}, "peeked": {}, "taken": {}, "refused": {}, "harm": {}, "back": {}, "built": {}, "changes": {}}}

import contextlib
import datetime
import io
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
sys.path[:0] = [os.path.join(REPO, "kit", "git"), os.path.join(REPO, "kit", "checks")]
import own  # noqa: E402
import toys  # noqa: E402

PAGE = """# Changelog

What is new.

## Not released yet

### Mended

- **Letters look as they were meant.** Headings, `lists`.

### New

- **A key brings the terminal up.** Wherever your keyboard is.
"""


class Clone(own.Check):
    """A WeaverOS in little that somebody cloned, an agent that has gone on from it, and the web, which stands beside them."""

    def __init__(self, name):
        super().__init__()
        self.t = t = toys.Toys(own.folder("newer-" + name))
        for k in [k for k in os.environ if k.startswith("GIT_")]:
            del os.environ[k]
        self.env = {**t.env, "WEAVEROS_DATA": t.path("data"), "PYTHONDONTWRITEBYTECODE": "1"}
        self.first = self.a_part("loom")
        t.git("", "init", "-q", "agent")
        for f in ("weaveros.py", "core/places/places.hpp", "kit/where.py", "kit/system.py", "kit/newer/newer.py", "kit/newer/changes.py", "kit/checks/built.py"):
            os.makedirs(os.path.dirname(t.path("agent", f)), exist_ok=True)
            shutil.copyfile(os.path.join(REPO, *f.split("/")), t.path("agent", f))
        self.start = t.commit("agent", "The one that somebody has", {"CMakeLists.txt": "project(weaveros VERSION 0.1.0)\n", "terminal/a.cpp": "1\n", ".gitignore": "/build/\n/weaveros.local.json\n", "weaveros.json": self.made_with(self.first)})
        t.git("", "init", "-q", "--bare", "web.git")
        t.git("agent", "push", "-q", t.path("web.git"), "main")
        t.git("", "clone", "-q", "-o", "web", t.path("web.git"), "clone")
        t.git("clone", "switch", "-q", "-c", "mine")
        t.write("clone/weaveros.local.json", json.dumps({"loom": {"from": "path", "path": "../loom"}}))
        t.write("data/config.txt", "# mine\noutbox = %s\n" % t.path("outbox").replace("\\", "/"))
        os.makedirs(t.path("outbox/next"))
        self.is_built()

    def a_part(self, name):
        self.t.git("", "init", "-q", name)
        return self.t.commit(name, "It", {"x.cpp": "1\n"})

    @staticmethod
    def made_with(loom):
        return json.dumps({"loom": {"from": "fetch", "repo": "https://example.invalid/loom", "ref": loom}, "zengine": {"from": "fetch", "repo": "https://example.invalid/zengine", "ref": "0" * 40}})

    def is_built(self):
        exe = self.t.path("clone", "build", "weaveros", "weaveros.exe" if own.WINDOWS else "weaveros")
        if not os.path.exists(exe):
            self.t.write("clone/build/weaveros/" + os.path.basename(exe), "it")
        os.utime(exe, (time.time(), time.time()))

    def goes_on(self, title="A key brings it up", files=None, page=PAGE):
        """The agent does something more, and lays it ready."""
        new = self.t.commit("agent", title, {**(files or {"terminal/a.cpp": title}), **({"CHANGELOG.md": page} if page else {})})
        self.lays(new)
        return new

    def lays(self, new):
        self.t.git("agent", "branch", "-f", "ready", new)
        self.t.git("agent", "bundle", "create", "-q", self.t.path("outbox/next/ready.bundle"), "ready")

    def run(self, *words, tool="kit/newer/newer.py"):
        r = subprocess.run([sys.executable, "-B", self.t.path("clone", *tool.split("/")), *words], capture_output=True, text=True, encoding="utf-8", errors="replace", env=self.env, stdin=subprocess.DEVNULL)
        return r.returncode, r.stdout + r.stderr

    def look(self, *more):
        """{a place: its row}, and the order in which they came."""
        code, said = self.run("look", "--agent", "Ada", *more)
        rows = [json.loads(l) for l in said.splitlines()] if code == 0 else []
        self.said = said
        return {r["place"]: r for r in rows}

    def head(self):
        return self.t.git("clone", "rev-parse", "HEAD")

    def end(self):
        pass


def found(c):
    rows = c.look()
    c.that("which one is here, and since when", rows["here"]["commit"] == c.start and rows["here"]["branch"] == "mine" and rows["here"]["at"] > 1e9, rows)
    c.that("where nothing lies yet, that is said, and no way back is offered", rows["agent"]["state"] == "none" and "back" not in rows and "folder" not in rows, rows)
    c.that("the web has the same", rows["web"]["state"] == "same" and rows["web"]["words"] == "you have it", rows)
    new = c.goes_on(files={"CMakeLists.txt": "project(weaveros VERSION 0.1.1)\n"})
    rows = c.look()
    it = rows["agent"]
    c.that("what an agent laid ready is newer, and has the agent's name", it["state"] == "newer" and it["commit"] == new and it["name"] == "Ada" and it["commits"] == 1 and it["version"] == "0.1.1" and it["why_not"] == "", it)
    c.that("what is new in it are the rows of its changelog, by their kind", it["new"] == [["head", "New"], ["", "A key brings the terminal up", "A key brings the terminal up. Wherever your keyboard is."], ["head", "Mended"], ["", "Letters look as they were meant", "Letters look as they were meant. Headings, 'lists'."]], it["new"])
    c.that("looking changes nothing here", c.head() == c.start and c.t.git("clone", "status", "--porcelain") == "" and c.t.git("clone", "branch", "--format=%(refname:short)").split() == ["main", "mine"], c.t.git("clone", "status"))
    two = c.t.commit("agent", "Three mends", {"terminal/b.cpp": "1\n"})
    c.t.git("agent", "push", "-q", c.t.path("web.git"), "main")
    rows = c.look()
    c.that("each place says what it has itself", rows["web"]["commit"] == two and rows["web"]["commits"] == 2 and rows["agent"]["commit"] == new, rows)
    with open(c.t.path("clone/terminal/a.cpp"), "a") as f:
        f.write("mine\n")
    os.utime(c.t.path("clone/terminal/a.cpp"), (time.time() + 9, time.time() + 9))
    rows = c.look()
    c.that("what was changed here and is in nothing that was built is a place as well", rows["folder"]["state"] == "newer" and rows["folder"]["new"][0][1] == "1 file changed since it was built, by you and in no commit" and rows["folder"]["new"][1][1] == "terminal/a.cpp", rows.get("folder"))
    c.that("and then the others say why they cannot go in", all("1 file is changed here and in no commit: terminal/a.cpp" in rows[p]["why_not"] for p in ("agent", "web")), rows)
    c.t.git("clone", "remote", "set-url", "web", c.t.path("gone.git"))
    c.t.write("outbox/next/ready.bundle", "no bundle")
    rows = c.look()
    c.that("a place that cannot be looked at says so, and holds up no other", rows["web"]["state"] == rows["agent"]["state"] == "trouble" and "could not be looked at" in rows["web"]["words"] and rows["folder"]["state"] == "newer", rows)
    c.t.git("clone", "remote", "remove", "web"), c.t.write("data/config.txt", "")
    rows = c.look()
    c.that("one that is nowhere is no row, and how the web would be one is said", set(rows) == {"here", "folder"} and "remote add origin https://github.com/" in rows["here"]["words"], c.said)


def whose(c):
    """Whose page that is by now, where the clone is from WeaverOS's own: said, and nothing is held by it, as the remote is theirs to choose."""
    from http.server import BaseHTTPRequestHandler, HTTPServer
    ours = int(re.search(r"weaveros_account = (\d+);", open(os.path.join(REPO, "core", "places", "places.hpp"), encoding="utf-8").read())[1])
    says, heard = {"owner": ours}, []

    class Answers(BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def do_GET(self):
            heard.append(self.path)
            body = json.dumps({"id": 7, "owner": {"id": says["owner"]}}).encode() if says["owner"] else b"{}"
            self.send_response(200 if says["owner"] else 403), self.send_header("Content-Length", str(len(body))), self.end_headers(), self.wfile.write(body)
    server = HTTPServer(("127.0.0.1", own.port()), Answers)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    c.env.update(WEAVEROS_CHECK="1", WEAVEROS_CHECK_GITHUB="http://127.0.0.1:%d" % server.server_port)
    page = "https://github.com/Krealsion/WeaverOS.git"
    c.t.git("clone", "config", "url.%s.insteadOf" % c.t.path("web.git").replace("\\", "/"), page)
    c.t.git("clone", "remote", "set-url", "web", page)
    row = lambda: c.look()["web"]  # noqa: E731
    c.that("with nothing newer nobody is asked whose page it is", row()["state"] == "same" and not heard, (c.said, heard))
    new = c.t.commit("agent", "On the web", {"terminal/c.cpp": "1\n"})
    c.t.git("agent", "push", "-q", c.t.path("web.git"), "main")
    it = row()
    c.that("while it is the account that WeaverOS is from, nothing is said, after one question", it["state"] == "newer" and it["whose"] == "" and heard == ["/api.github.com/repos/Krealsion/WeaverOS"], (it, heard))
    says["owner"] = 0
    it = row()
    c.that("where that cannot be found out, it says so", it["state"] == "newer" and it["whose"].startswith("It could not be found out whose page that is now: "), it)
    says["owner"] = 5
    it = row()
    c.that("when it is another's, it says so, and one may have it all the same", it["state"] == "newer" and it["whose"].startswith("That page is another account's now, and not the one's that WeaverOS is from.") and it["why_not"] == "", it)
    code, said = c.run("take", "web")
    c.that("so it does to who names the place", code == 0 and c.head() == new and "That page is another account's now" in said, said)
    c.t.commit("agent", "More", {"terminal/c.cpp": "2\n"}), c.t.git("agent", "push", "-q", c.t.path("web.git"), "main"), heard.clear()
    c.t.git("clone", "config", "url.%s.insteadOf" % c.t.path("web.git").replace("\\", "/"), "https://github.com/ada/WeaverOS.git")
    c.t.git("clone", "remote", "set-url", "web", "https://github.com/ada/WeaverOS.git")
    it = row()
    c.that("of a page that somebody chose themselves nobody is asked", it["state"] == "newer" and it["whose"] == "" and not heard, (it, heard))
    server.shutdown(), server.server_close()


def peeked(c):
    """What says by itself that there is something newer: it changes nothing at all, and asks nobody but the folder."""
    everything = lambda: (c.t.git("clone", "for-each-ref"), c.t.git("clone", "count-objects", "-v"), c.t.git("clone", "status", "--porcelain"))  # noqa: E731
    c.t.git("clone", "remote", "set-url", "web", c.t.path("gone.git"))
    c.that("where nothing lies it says nothing", c.run("peek") == (0, ""), c.run("peek"))
    c.lays(c.start)
    c.that("nor where the same lies", c.run("peek") == (0, ""), c.run("peek"))
    new, was = c.goes_on(), everything()
    code, said = c.run("peek", "--agent", "Ada")
    c.that("something newer is told by its number and by whose it is", code == 0 and json.loads(said or "{}") == {"place": "agent", "name": "Ada", "state": "newer", "commit": new}, said)
    c.that("and nothing was brought here for that", everything() == was, everything())
    c.run("take", "agent")
    c.that("once it is here, it is none", c.run("peek") == (0, ""), c.run("peek"))
    c.t.git("clone", "remote", "set-url", "web", c.t.path("web.git"))
    c.that("the web is asked where that is said, and only there", c.run("peek") == (0, "") and c.run("peek", "agent", "web") == (0, ""), c.run("peek", "web"))
    two, was = c.t.commit("agent", "On the web", {"terminal/c.cpp": "1\n"}), everything()
    c.t.git("agent", "push", "-q", c.t.path("web.git"), "main")
    c.that("and what it has is told by its number, and not brought here", '"place": "web"' in c.run("peek", "agent", "web")[1] and two in c.run("peek", "web")[1] and c.run("peek") == (0, "") and everything() == was, c.run("peek", "web"))
    c.t.write("outbox/next/ready.bundle", "no bundle")
    c.that("what is no bundle is nothing, and holds up no other place", c.run("peek")[1] == "" and two in c.run("peek", "agent", "web")[1], c.run("peek", "agent", "web"))


def taken(c):
    new = c.goes_on()
    c.look()
    later = c.goes_on("Another, a moment later")
    c.look()      # by another window, or by the row that says that there is something
    code, said = c.run("take", "agent", new)
    c.that("the one that was shown goes in, and none that lies there by now", code == 0 and c.head() == new != later and "From %s to %s, on your branch mine" % (c.start[:7], new[:7]) in said, said)
    c.that("its files are there", c.t.git("clone", "status", "--porcelain") == "" and open(c.t.path("clone/terminal/a.cpp")).read() == "A key brings it up", said)
    c.that("the one before is written down", c.t.git("clone", "rev-parse", "refs/weaveros/before") == c.start)
    rows = c.look()
    c.that("it is not built yet, and there is a way back", rows["folder"]["state"] == "newer" and rows["back"]["commit"] == c.start and rows["back"]["new"] == [["head", "What you would not have any more"], ["", "A key brings it up"]], rows)
    code, said = c.run("take", "agent")
    c.that("without a look before, it says what comes: where no row of the changelog is new, what the commits are called", code == 0 and c.head() == later and "- Another, a moment later" in said and "Letters look" not in said, said)
    code, said = c.run("take", "agent")
    c.that("and that there is nothing more", code == 1 and "There is nothing newer: you have it" in said, said)
    code, said = c.run("take", "web", later)
    c.that("what the web does not have is not taken from there", code == 1 and "is another than you saw" in said, said)
    c.t.git("agent", "push", "-q", c.t.path("web.git"), "main")
    c.t.commit("agent", "On the web", {"terminal/c.cpp": "1\n"}), c.t.git("agent", "push", "-q", c.t.path("web.git"), "main")
    code, said = c.run("take", "web")
    c.that("from the web as well", code == 0 and c.t.git("clone", "log", "-1", "--format=%s") == "On the web", said)


def refused(c):
    new = c.goes_on()
    c.look()

    def held(what, words, place="agent", commit=new):
        was = c.head(), c.t.git("clone", "status", "--porcelain"), c.t.git("clone", "for-each-ref", "refs/heads")
        code, said = c.run("take", place, *([commit] if commit else []))
        c.that(what, code == 1 and words in said and (c.head(), c.t.git("clone", "status", "--porcelain"), c.t.git("clone", "for-each-ref", "refs/heads")) == was, said)
    c.t.write("clone/terminal/a.cpp", "mine\n")
    held("never over what is in no commit", "1 file is changed here and in no commit: terminal/a.cpp")
    c.t.git("clone", "checkout", "-q", "terminal/a.cpp"), c.t.write("clone/notes.txt", "mine\n")
    other = c.t.commit("loom", "Another", {"x.cpp": "2\n"})
    held("never onto another Loom than it is made with", "it is made with Loom %s, and yours in %s is at %s" % (c.first[:7], c.t.path("loom"), other[:7]))
    c.t.git("loom", "switch", "-q", "--detach", c.first)
    c.t.git("clone", "switch", "-q", "--detach")
    held("never where no branch would go along", "this clone is on no branch")
    c.t.git("clone", "switch", "-q", "mine")
    held("one that was never shown", "is another than you saw", commit="f" * 40)
    held("nor what is no commit", "is another than you saw", commit="ready")
    os.remove(c.t.path("clone/notes.txt"))
    c.t.commit("clone", "Of my own", {"mine.txt": "1\n"})
    held("never when there is a commit that it does not know", "you have a commit that it does not know")
    c.t.git("clone", "reset", "-q", "--hard", c.start)
    c.t.write("clone/new.txt", "mine\n")
    news = c.goes_on("With a file of that name", {"new.txt": "theirs\n"})
    c.look()
    held("a file of one's own that git knows nothing of is not written over", "new.txt", commit=news) if "new.txt" in c.run("take", "agent", news)[1] else c.that("a file of one's own that git knows nothing of is not written over", open(c.t.path("clone/new.txt")).read() == "mine\n" and c.head() == c.start, c.t.git("clone", "status"))


def harm(c):
    """What somebody wrote who would like more than to be read."""
    new = c.goes_on("Nice\x1b]0;x\x07 `rm -rf` \u202eevil", page="## Not released yet\n### New\n- **`update back`\x07 " + "long " * 200 + "**\n" + "".join("- **One more %d**\n" % i for i in range(500)))
    it = c.look()["agent"]
    c.that("its words are rows, and no more than one can look at", all(len(w) <= 241 and w.isprintable() and "`" not in w for _, *all_ in it["new"] for w in all_) and len(it["new"]) <= 40, it["new"][:3])
    c.that("and the last of them says how many more there are", it["new"][-1][1] == "and 463 more", it["new"][-2:])
    import newer
    rows = [("head", "New")] + [("", "a")] * 37 + [("head", "Mended"), ("", "b"), ("", "c")]
    c.that("a heading never stands there with nothing under it", newer.so_many(rows) == rows[:38] + [("", "and 2 more")] and newer.so_many(rows[:40]) == rows[:40], newer.so_many(rows)[-3:])
    c.that("a page that is written otherwise says nothing, and holds nothing up", c.look()["agent"]["state"] == "newer" and not c.goes_on("Nice\x1b]0;x\x07 `rm -rf` \u202eevil", page="## Head\x1b[2J `x`\n- half **") == new)
    words = c.look()["agent"]["new"]
    c.that("and so is what a commit is called", all(w.isprintable() and "`" not in w for _, w in words), words)
    was = c.t.git("clone", "config", "--list", "--local")
    c.run("take", "agent", new)
    c.that("nothing of it is set here", c.t.git("clone", "config", "--list", "--local") == was, c.t.git("clone", "config", "--list", "--local"))


def back(c):
    code, said = c.run("take", "back")
    c.that("where there was no step, there is none to undo", code == 1 and "There is no step to undo" in said, said)
    one = c.goes_on()
    c.run("take", "agent"), c.is_built()
    code, said = c.run("take", "back", c.start)
    c.that("back to the one before, with its files", code == 0 and c.head() == c.start and open(c.t.path("clone/terminal/a.cpp")).read() == "1\n" and "Back from %s to %s" % (one[:7], c.start[:7]) in said, said)
    rows = c.look()
    c.that("then what one went back from is newer again", rows["agent"]["state"] == "newer" and rows["agent"]["commit"] == one and "back" not in rows, rows)
    c.t.git("clone", "update-ref", "-d", "refs/weaveros/before"), c.run("take", "agent"), c.t.git("clone", "update-ref", "-d", "refs/weaveros/before")
    c.t.git("clone", "update-ref", "refs/vision/before", c.start)
    c.that("the name that it had is understood as well", c.look()["back"]["commit"] == c.start, c.said)
    c.t.git("clone", "update-ref", "refs/weaveros/before", c.start)
    two = c.goes_on("Two")
    c.run("take", "agent"), c.t.git("clone", "update-ref", "refs/weaveros/before", c.start), c.t.git("clone", "update-ref", "refs/vision/before", one)
    c.that("of two that are written down it is the nearer", c.look()["back"]["commit"] == one, c.said)
    c.t.write("clone/terminal/a.cpp", "mine\n")
    code, said = c.run("take", "back")
    c.that("never over what is in no commit", code == 1 and "in no commit" in said and c.head() == two and open(c.t.path("clone/terminal/a.cpp")).read() == "mine\n", said)


def built(c):
    """How a build is told: in one row, with what is wrong when it did not go."""
    sys.path.insert(0, c.t.path("clone"))
    import weaveros

    def goes(does):
        with contextlib.redirect_stdout(io.StringIO()) as out:
            code = weaveros.built_quietly([sys.executable, "-c", does], {**os.environ}, time.time() - 75, True)
        return code, out.getvalue()
    code, said = goes("print('  a.cpp'); print('  b.cpp')")
    c.that("what the compiler says is in a file, and a row says how long it has been", code == 0 and re.fullmatch(r"::now building WeaverOS: 7[5-9] s\n", said) and open(c.t.path("clone/build/update.txt")).read() == "  a.cpp\n  b.cpp\n", said)
    code, said = goes("print('  a.cpp'); print('a.cpp(3,1): error C2065: no such thing'); print('a.cpp(3,1): error C2065: no such thing'); raise SystemExit(1)")
    c.that("what is wrong is said once, and where the rest is", code == 1 and said.count("error C2065") == 1 and "All that the compiler said: " in said and "\n  a.cpp" not in said, said)
    began = time.time() - 200
    weaveros.newer().is_built(began)
    c.that("the next time it says how long the last one took", ", and the last time it took 3 min" in goes("print()")[1], goes("print()"))
    for at, _, files in os.walk(c.t.path("clone")):
        for f in files if ".git" not in at.split(os.sep) and "build" not in at.split(os.sep) else ():
            os.utime(os.path.join(at, f), (began - 50, began - 50))
    c.that("what is older than that is built", "folder" not in c.look(), c.said)
    os.utime(c.t.path("clone/terminal/a.cpp"), (began + 50, began + 50))
    rows = c.look()
    c.that("what was changed while it was built is in nothing that was built", rows["folder"]["new"][0][1] == "1 file changed since it was built", rows.get("folder"))


def changes(c):
    """CHANGELOG.md: that ours can be read, what of it somebody has not seen, and how it becomes a version's."""
    sys.path.insert(0, HERE)
    import changes as says
    with open(os.path.join(REPO, says.FILE), encoding="utf-8") as f:
        ours = f.read()
    try:
        parts, wrong = says.read(ours), ""
    except says.Wrong as e:
        parts, wrong = [], str(e)
    c.that("WeaverOS's own is written as it is read", parts and not wrong, wrong)
    c.that("each of its sentences in bold can stand alone", not [lead for *_, kinds in parts for rows in kinds.values() for lead, _ in rows if len(lead) > 90], [lead for *_, kinds in parts for rows in kinds.values() for lead, _ in rows if len(lead) > 90])
    one = "# Changelog\n\n## 0.1.0, 26 December 2026\n\n### New\n\n- **The first one.** All of it.\n"
    two = one.replace("## 0.1.0", "## Not released yet\n\n### Mended\n\n- **A mend.** It fell.\n\n## 0.1.0")
    c.that("what one has not seen are the rows that one's own page does not have", says.since(one, two) == [("head", "Mended"), ("", "A mend", "A mend. It fell.")] and says.since(two, two) == [], says.since(one, two))
    day = datetime.date(2026, 12, 28)
    three = says.closed(two, "0.1.1", day)
    c.that("released, it is the same rows under a version, and nothing new to who had them", "## Not released yet\n\n## 0.1.1, 28 December 2026\n" in three and says.since(two, three) == [] and says.part_of(three, "0.1.1") == "### Mended\n\n- **A mend.** It fell.", three)
    four = says.closed(three.replace("## Not released yet\n", "## Not released yet\n\n### New\n- **A river.** It flows.\n", 1), "0.1.2", day)
    c.that("who passed one by sees the rows of both, by their kind", [r[1] for r in says.since(one, four)] == ["New", "A river", "Mended", "A mend"], says.since(one, four))
    c.that("and who has no page yet those of the newest", [r[1] for r in says.since("", four)] == ["New", "A river"], says.since("", four))

    def refused(what):
        try:
            return what() and ""
        except says.Wrong as e:
            return str(e)
    c.that("what is written otherwise is said with its row", [refused(lambda t=t: says.read(t)).split(":")[0] for t in ("## 0.1\n", "## 0.1.0, 1 May 2026\n### Other\n", "## 0.1.0, 1 May 2026\n### New\n- no bold\n", "## 0.1.0, 1 May 2026\n### New\nplain\n")] == ["row 1", "row 2", "row 3", "row 3"])
    c.that("the versions go down, and none is released twice", refused(lambda: says.read(one + "## 0.2.0, 1 May 2026\n")) and refused(lambda: says.closed(two, "0.1.0", day)) and refused(lambda: says.closed(one, "0.1.1", day)))


PARTS = {n: (globals()[n], {}) for n in CHECK["parts"]}

if __name__ == "__main__":
    sys.exit(own.tried(Clone, PARTS))
