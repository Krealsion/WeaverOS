"""test_learn: what an agent is told that has never been here, by the server's first words, its tools and nothing else: in a
clone, in the folder that is handed out, and before it is let in. Each line and each page that it is sent to is there.
"""
CHECK = {"seconds": 60}

import json
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "checks"))
import own  # noqa: E402
import trial  # noqa: E402
from trial import REPO, system, where  # noqa: E402


class Newcomer:
    """The server in a WeaverOS's folder, asked by somebody who knows nothing."""

    def __init__(self, folder, home, who, data, port):
        self.args = [sys.executable, "-B", os.path.join(folder, "kit", "mcp", "loom_mcp.py"), "--as", who, "--shared", home, "--port", str(port),
                     *(["--own", os.path.join(data, "in-the-clone", who)] if folder == REPO else [])]
        self.env = dict(os.environ, WEAVEROS_DATA=data)

    def ask(self, *asked):
        """What is answered, each in turn: to `(tool, arguments)`, or to a line."""
        asks = [{"jsonrpc": "2.0", "id": 0, "method": "initialize", "params": {}}, {"jsonrpc": "2.0", "id": 1, "method": "tools/list"}]
        for one in asked:
            name, args = one if isinstance(one, tuple) else ("send", {"line": one})
            asks.append({"jsonrpc": "2.0", "id": len(asks), "method": "tools/call", "params": {"name": name, "arguments": args}})
        r = subprocess.run(self.args, input="".join(json.dumps(a) + "\n" for a in asks), env=self.env, capture_output=True, text=True, encoding="utf-8", timeout=120)
        said = {m["id"]: m["result"] for m in map(json.loads, r.stdout.splitlines())}
        self.first, self.tools = said[0]["instructions"], said[1]["tools"]
        got = [(said[n]["content"][0]["text"], said[n]["isError"]) for n in range(2, len(asks))]
        return got if len(got) != 1 else got[0]


def handed_out(top):
    """As cmake/ship.cmake lays it out: built, with the pages and the kit, and with no source."""
    folder = os.path.join(top, "handed out")
    for name in ("kit", "docs", "help"):
        shutil.copytree(os.path.join(REPO, name), os.path.join(folder, name), ignore=shutil.ignore_patterns("checks", "mutate", "test_*.py", "pictures", "handed-out*.md", "__pycache__", "new"))
    shutil.copytree(where.loom_client(), os.path.join(folder, "loom_python"))
    os.makedirs(os.path.join(folder, "session"))
    shutil.copy(os.path.join(REPO, "AGENTS.md"), folder), shutil.copy(os.path.join(REPO, "docs", "handed-out.md"), os.path.join(folder, "README.md"))
    return folder


def main():
    c, s, top = own.Check(), trial.Trial("learn"), own.folder("newcomer")
    data, port = os.path.join(top, "data"), own.port()  # that of a session of the newcomer's own
    if not s.start():
        raise RuntimeError(s.read("said.txt"))
    try:
        s.guest("load", "garden", trial.PIECE)
        # ---- in a clone ----
        new = Newcomer(REPO, s.home, "grace", data, port)
        (first, _), (again, _), (page, bad) = new.ask(("context", {}), "learn", "`send learn`")
        c.that("the first words lead to the tool `context` and to `learn`, within the 512 letters that every client reads",
               len(new.first) <= 512 and "`context`" in new.first and "`learn`" in new.first and "grace" in new.first, (len(new.first), new.first))
        size = len(json.dumps(new.tools))
        c.that("so do the tools, and all of them together are short enough for a small model", size < 3500 and "`learn`" in new.tools[0]["description"] and "Call this first" in new.tools[1]["description"], size)
        c.that("nobody is asked who they are where that is known", not any("as" in t["inputSchema"]["properties"] for t in new.tools))
        c.that("a client may call what only looks without asking", [t["annotations"].get("readOnlyHint") for t in new.tools] == [None, True, False])
        c.that("who has never been here is told by `context` what this is, what is open, and where `weaveros.py` is",
               "WeaverOS runs a person's own small applications" in first and "Open now: garden." in first and "`weaveros.py` is in %s." % REPO in first and "weaveros.py\" new score" in first, first)
        c.that("and by `learn` too, also as somebody says it who mistook the marks and the tool's name for the line", again.splitlines()[:9] == page.splitlines()[:9] == first.splitlines()[:9] and not bad, page[:300])
        c.that("no more than a small model can hold", len(first) < 4600, len(first))
        whole = "%s \"%s/weaveros.py\"" % ("python" if system.WINDOWS else "python3", REPO.replace("\\", "/"))
        said = [x for x in first.splitlines() if "weaveros.py" in x and not x.startswith("`weaveros.py` is in")]
        c.that("each of its commands can be said as it stands, from any folder: a small model does not put a path and a command together", len(said) >= 3 and all(whole + " " in x for x in said), said)

        rows = "\n".join(row for row in first.splitlines() if row.startswith(("| `", "- `docs")))
        lines = [x for x in re.findall(r"`([a-z][^`]*)`", rows) if x not in ("launch garden", "inbox", "garden", "read", "type:rose", "press:Enter")]  # an application is not installed here
        lines = [x.replace("click:Water", "click:10,10") for x in lines] + ["keep note first: seen", "help read"]
        got = new.ask(*lines)
        c.that("each line that the page names is one", len(lines) > 10 and not [x for x, (text, bad) in zip(lines, got) if bad], [(x, text[:200]) for x, (text, bad) in zip(lines, got) if bad])
        c.that("Zengine's pages and an example are read by it", "ScrollView" in got[lines.index("docs read zengine/docs/reference/components.md")][0] and "ZEN_GAME" in got[lines.index("docs read zengine/examples/settings.cpp")][0])
        (text, _), (plain, _) = new.ask(("context", {}), "learn")
        c.that("once it keeps something, `context` is about that, and says where to learn", "note first: seen" in text and "`learn`" in text and "## Look around" not in text, text)
        new.ask("loom stop")

        asked = {"How do I make an application?": "weaveros.py\" new", "how can i build a small game": "weaveros.py\" new", "what is this?": "You are a guest", "What can I do here?": "`status`",
                 "where are the examples?": "zengine/examples", "learn make": "weaveros.py\" make", "learn sound": "docs/", "how does one let an agent in?": "docs/agents.md"}
        got = new.ask(*asked)
        for (q, wants), (text, _) in zip(asked.items(), got):
            c.that("`%s` gets an answer that helps" % q, wants in text and "Traceback" not in text, text[:400])
        # ---- as a model of 4 billion, which made an application by this, said it ----
        (page, bad), (many, _), (press, _) = new.ask("read AGENTS.md", "docs search buttons", "docs/start.md")
        c.that("a page that is asked for as a window is read all the same", not bad and "For an agent" in page and "Building applications" in press, page[:200])
        c.that("`buttons` finds what the pages say of a button", "What it is made of" in many and "no section says" not in many, many[:400])
        text, bad = new.ask('python "C:/x/weaveros.py" new score')
        c.that("a command for a shell is told where it belongs", bad and "command for a shell" in text and "Of the pages" not in text, text)
        text, bad = new.ask("read nothing")
        c.that("what the session refuses is an error to the client too", bad and "there is no piece called 'nothing'" in text, text)
        text, _ = new.ask("tell ada one"), new.ask("tell ada two")
        text, _ = new.ask("status")
        c.that("letters that it wrote are not taken for letters to it", re.search(r"\d letters that you sent have not been read by whom they are for", text) and "of yours" not in text, text[-200:])

        text, bad = new.ask("reed garden")
        c.that("a line nobody knows is told what may be meant", bad and "'read', maybe" in text, text)

        # ---- in the folder that is handed out ----
        folder = handed_out(top)
        nowhere = os.path.join(os.environ["SystemRoot"], "System32") if system.WINDOWS else os.path.join(top, "nothing")
        c.that("(there is a PATH without Git, as most people's PCs have it)", not shutil.which("git", path=nowhere), nowhere)
        for called, at in (("the folder that is handed out", folder), ("a clone", REPO)):
            new = Newcomer(at, s.home, "grace", data, port)
            new.env["PATH"] = nowhere
            got = new.ask("status", ("inbox", {}), ("context", {}), "talk", "read garden", "lock")
            c.that("without Git on the PC all of it does what it does, in " + called, not [x for x in got if x[1] or "trouble" in x[0]], [x[0][:200] for x in got])
        new = Newcomer(folder, s.home, "grace", data, port)
        (first, _), (made, _), (zengine, bad), (kept, _) = new.ask(("context", {}), "how do i make an application", "docs list zengine", "docs list")
        c.that("without the source it is said that no application can be made yet, and how the person gets it", all("builder-setup.exe" in x and "no application can be made" in x for x in (first, made)), first[:600])
        c.that("and where Zengine's pages are then", "https://github.com/Krealsion/Zengine/tree/main/docs" in zengine, zengine)
        lines = [x for x in re.findall(r"`(docs read [^`]*)`", first) if "zengine" not in x]
        got = new.ask("docs read AGENTS.md", *lines)
        c.that("each page that it is sent to is there", len(lines) >= 2 and not [x for x in got if x[1]], got)
        c.that("nothing is written into that folder, which the next version takes the place of", not os.path.exists(os.path.join(folder, ".own")), os.listdir(folder))
        lines = ["apps", "apps nothing", "launch nothing", "read nothing", "do nothing press:Space", "tell nobody hello", "mail all", "mail on x", "talk all", "talk read x", "lock take trying", "lock release", "log", "log 3 trouble", "log find x",
                 "log keeper", "log lock", "report", "report toc", "docs toc start", "docs missed", "missing a line that sings", "missing", "who", "alias greet = status", "greet", "loom", "universe list", "universe make u branch main",
                 "universe make u from shared", "load x C:/nothing.wasm", "get nothing", "take C:/nothing.zip", "live", "approvals list", "store-put a b", "ask @living.desk living.AskStatus", "frobnicate", "what is a weave", "on nowhere status"]
        texts = [("send", {"line": x, "text": "words"}) for x in ("talk write A note", "talk draft A note", "report append x", "docs new docs/mine Mine", "docs append docs/start#summary")]
        new = Newcomer(folder, s.home, "grace", data, port)
        new.env["PATH"] = nowhere
        before = sorted(os.listdir(folder)) + sorted(os.listdir(os.path.join(folder, "docs")))
        got = new.ask(*lines, *texts)
        odd = [(x, t[-300:]) for x, (t, _) in zip([*lines, *texts], got) if re.search(r"Traceback|trouble: |Errno|WinError", t)]
        c.that("with Python and that folder alone each line does it, or says in words why not", not odd, odd)
        kept = [t for t, bad in got[-5:]] + [got[lines.index("report")][0], got[lines.index("universe make u branch main")][0]]
        c.that("and what is written in a clone is not written there: it says so, and what does instead", all("as it was handed out" in t and "`" in t for t in kept) and
               before == sorted(os.listdir(folder)) + sorted(os.listdir(os.path.join(folder, "docs"))), kept)
        shutil.rmtree(os.path.join(data, "own"), ignore_errors=True)
        os.makedirs(os.path.join(data, "own", "grace")), os.makedirs(os.path.join(folder, "source", "WeaverOS", "docs")), os.makedirs(os.path.join(folder, "source", "zengine", "docs"))
        for name in ("source/WeaverOS/weaveros.py", "source/WeaverOS/docs/agents.md", "source/zengine/docs/input.md"):
            with open(os.path.join(folder, name), "w") as f:
                f.write("# Input\n\nkeys\n")
        (text, _), (page, _), (zengine, bad), (read, _) = new.ask(("context", {}), "learn", "docs list zengine", "docs read docs/agents.md")
        c.that("to who has been here, it names no page that is not there", "AGENTS.md" in text and not [x for x in re.findall(r"[\w/]+\.md", text) if not os.path.isfile(os.path.join(folder, x))], text)
        c.that("with the installer for builders, `weaveros.py` is found in it", "`weaveros.py` is in %s." % os.path.join(folder, "source", "WeaverOS") in page, page[:300])
        c.that("and Zengine's pages beside that; WeaverOS's own are not there twice", not bad and "input.md" in zengine and "Agents" in read, (zengine, read[:200]))

        # ---- who is not let in, and when nothing runs ----
        text, _ = Newcomer(REPO, s.home, "linus", data, port).ask(("context", {}))
        c.that("who is not let in yet is told what the person types", "`add linus`" in text and "credential" not in text, text[:300])
        text, _ = Newcomer(REPO, top, "grace", data, port).ask("learn")
        c.that("and that WeaverOS does not run is said in words", "Your person opens it" in text and "Errno" not in text, text[:300])
    finally:
        s.stop()
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
