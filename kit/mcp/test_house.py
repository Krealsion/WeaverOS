"""test_house: the MCP's lines for the Loom's own files (talk write, report, log, missing), and how it reads a
word to a role and the name of a universe, on a checkout and a session home made here, with a remote called `shared`
of its own (no session needed).

    python kit/mcp/test_house.py
"""

import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, HERE)

import agent  # noqa: E402

REPORT = """# ada's report

**Where I am**

Doing now: the docs line.

## What I built

- the lock.
"""


def git(cwd, *args):
    return subprocess.run(["git", "-C", cwd] + list(args), capture_output=True, text=True,
                          check=True).stdout.strip()


def main():
    # Whose commits they are is this test's to say: an account may have no name set in Git.
    for who in ("AUTHOR", "COMMITTER"):
        os.environ["GIT_%s_NAME" % who], os.environ["GIT_%s_EMAIL" % who] = "house check", "house-check@example.invalid"
    root = tempfile.mkdtemp(prefix="house-check-")
    origin, checkout, shared = (os.path.join(root, n) for n in ("origin.git", "ada", "session"))
    held = failed = 0

    def check(what, ok, said=""):
        nonlocal held, failed
        print(("ok      " if ok else "FAILED  ") + what + ("" if ok else "\n        " +
                                                          str(said).replace("\n", "\n        ")))
        held, failed = held + bool(ok), failed + (not ok)

    try:
        subprocess.run(["git", "init", "-q", "--bare", "-b", "main", origin], check=True)
        subprocess.run(["git", "clone", "-q", "-o", "shared", origin, checkout], check=True, capture_output=True)
        os.makedirs(os.path.join(checkout, "talk"))
        os.makedirs(os.path.join(checkout, "reports"))
        os.makedirs(shared)
        for rel, text in (("reports/ada.md", REPORT), ("talk/README.md", "# talk\n"),
                          ("code.txt", "one\n")):
            with open(os.path.join(checkout, rel), "w", encoding="utf-8") as f:
                f.write(text)
        git(checkout, "add", "-A")
        git(checkout, "commit", "-q", "-m", "begin")
        git(checkout, "push", "-q", "shared", "HEAD:main")
        checkout2 = os.path.join(root, "grace")
        subprocess.run(["git", "clone", "-q", "-o", "shared", origin, checkout2], check=True, capture_output=True)
        with open(os.path.join(checkout, "more.txt"), "w", encoding="utf-8") as f:
            f.write("work of another branch\n")
        git(checkout, "checkout", "-q", "-b", "half-done")
        git(checkout, "add", "more.txt")
        git(checkout, "commit", "-q", "-m", "half done")
        with open(os.path.join(checkout, "code.txt"), "a", encoding="utf-8") as f:
            f.write("a change not ready\n")
        with open(os.path.join(shared, "session.log"), "w", encoding="utf-8") as f:
            f.write("2026-12-18 10:00:00 counter: loaded\n2026-12-18 10:01:00 TROUBLE counter: a fault\n"
                    "2026-12-18 10:02:00 garden: loaded\n")
        a = agent.Agent("ada", checkout, shared=shared)

        said = a.send("talk write The docs line, ready", text="It is in.\nSay what you need.")
        notes = git(origin, "ls-tree", "--name-only", "main", "talk/").splitlines()
        note = next((n for n in notes if n.endswith("-ada-the-docs-line-ready.md")), "")
        check("talk write: on shared's main, named by the time, the writer and its title", bool(note), said)
        body = git(origin, "show", "main:" + note)
        check("its title line names the writer", body.startswith("# ada: The docs line, ready\n\n"
                                                                "It is in.\nSay what"), body)
        check("alone: nothing else of the checkout, committed or not, goes with it",
              git(origin, "log", "-1", "--format=%s") == "talk: The docs line, ready" and
              git(origin, "show", "--stat", "--format=", "main").count("|") == 1 and
              "half done" not in git(origin, "log", "--format=%s", "main"), git(origin, "log", "--format=%s", "main"))
        check("and the checkout stays as it was", git(checkout, "status", "--short") == "M code.txt" and
              git(checkout, "log", "-1", "--format=%s") == "half done", git(checkout, "status", "-s"))
        check("with no trailer", git(origin, "log", "-1", "--format=[%(trailers)]") == "[]")
        other = agent.Agent("grace", checkout2, shared=shared)
        check("another reads it from there", "It is in." in other.send("talk"), other.send("talk all"))
        other.send("talk write Hello", text="Good.")
        check("and writes one beside it", len(git(origin, "ls-tree", "--name-only", "main", "talk/").splitlines()) == 3)
        git(checkout, "remote", "rename", "shared", "origin")
        said = a.send("talk write Only here", text="No remote is called shared.")
        check("with no remote called shared, it is committed here and goes nowhere", "committed" in said and
              git(checkout, "log", "-1", "--format=%s") == "talk: Only here" and
              "Only here" not in git(origin, "log", "--format=%s", "main"), said)
        git(checkout, "remote", "rename", "origin", "shared")
        said = a.send("talk draft A draft", text="Not yet.")
        check("talk draft: written, not committed", "not committed" in said and
              "Not yet" not in git(origin, "log", "-3", "-p", "--format=", "main"), said)
        try:
            a.send("talk write No words")
            check("a note needs words", False)
        except agent.Said as e:
            check("a note needs words", "as text" in str(e), e)

        check("report: where you are", "Doing now: the docs line." in a.send("report"))
        a.send("report append what-i-built", text="- the docs line.")
        with open(os.path.join(checkout, "reports", "ada.md"), encoding="utf-8") as f:
            text = f.read()
        check("report append: in its section", text.rstrip().endswith("- the lock.\n\n- the docs"
                                                                       " line."), text[-80:])

        check("log: its last lines", a.send("log 2").splitlines()[-1].endswith("garden: loaded"))
        check("log trouble: only trouble", a.send("log trouble") ==
              "2026-12-18 10:01:00 TROUBLE counter: a fault")
        check("log <words>", a.send("log garden").endswith("garden: loaded"))

        a.send("missing build and show only the errors")
        agent.Agent("grace", checkout, shared=shared).send("missing build, show only errors")
        out = a.send("missing")
        check("missing: kept for everyone, counted, flagged when asked again",
              "2  build show only errors" in out and "a command is owed here" in out, out)

        # ---- the fields of a shape, as a line says them ----
        from loom_session import values as v
        text, whole = v.TypeRef(v.TEXT), v.TypeRef(v.INT)
        do = v.Schema("living.Do", 1, [v.Field("piece", True, text), v.Field("doing", True, v.TypeRef(v.LIST, element=text))])
        notes = v.Schema("living.ReadNotes", 1, [v.Field("piece", True, text), v.Field("since", True, whole), v.Field("live", True, v.TypeRef(v.BOOL))])

        def read(schema, line):
            try:
                return agent.fields_of(schema, line)
            except agent.Said as e:
                return str(e)
        want = {"piece": "box", "doing": ["press:Space", "click:Buy bread"]}
        for line in ('piece=box doing=[press:Space "click:Buy bread"]', 'box press:Space "click:Buy bread"', 'box [press:Space "click:Buy bread"]',
                     'piece=box doing=press:Space doing="click:Buy bread"', 'doing=["press:Space" "click:Buy bread" ] piece="box"'):
            check("a list is said: " + line, read(do, line) == want, read(do, line))
        check("a field that is wanted and not said is named", "living.Do wants `doing` too: it takes piece=<words> doing=[<words> ...]" in read(do, "box"), read(do, "box"))
        check("a list may be empty", read(do, "box []") == {"piece": "box", "doing": []}, read(do, "box []"))
        got = read(notes, '42 since=7 live=yes')
        check("each field is read as its kind: 42 is words where words are wanted", got == {"piece": "42", "since": 7, "live": True}, got)
        for line, words in (("box 3", "wants `live` too"), ("box since=soon", "`since` of living.ReadNotes is a whole number, not 'soon'"), ("box live=perhaps", "is true or false, not 'perhaps'"),
                            ("peice=box", "no field 'peice': it takes piece=<words> since=<a whole number> live=<true or false>"),
                            ("a 1 yes b", "no more fields, for 'b'"), ("piece=a piece=b", "is words, and there is more than one of it"), ("piece=[a b]", "more than one of it")):
            check("what is wrong with a line is said: " + line, words in read(notes, line), read(notes, line))
        check("also of a list that does not end", "no ] ends it" in read(do, "box doing=[a b"), read(do, "box doing=[a b"))

        # ---- a line that is wrong ----
        for who, line, text, words in (
                (a, "stauts", None, ("does not know 'stauts'", "'status'", "`help`")), (a, "read", None, ("required: piece", "`read -h`")),
                (a, "status", "a long text", ("`status` has no use for it", "nothing was done")), (a, "on nowhere status", None, ("no universe called 'nowhere'", "`universe list`")),
                (a, "on own", None, ("on own|shared|<universe>|<home> <line>",)), (a, "talk rae", None, ("talk [all | read <note>]",)), (a, "done", None, ("done <name>",)),
                (a, "universe make x windowed from here", None, ("from own or from shared, and not from 'here'",)),
                (a, "universe make x windowed form shared", None, ("'form' is none of these",)), (a, "universe make x from", None, ("wants a word after it",)),
                (other, "report append where", "words", ("you have no report yet", "`docs new reports/grace.md <title>`"))):
            try:
                said = "it was done: %s" % who.send(line, text=text)
            except agent.Said as e:
                said = str(e)
            check("wrong, and told so: " + line, all(w in said for w in words), said)
        said = a.send("help")
        check("help: every line there is, the guest tool's too", all(w in said for w in ("send @<role>", "universe make", "load-weave", "report [")), said)
        check("and `read -h` says what one takes", "piece" in a.send("read -h"))

        # ---- a universe that is not there ----
        for verb in ("status", "start", "stop", "drop"):
            try:
                said = a.send("universe %s nobody" % verb)
            except agent.Said as e:
                said = "said: %s" % e
            except Exception as e:  # noqa: BLE001 - what an agent is shown as a traceback
                said = "%s: %s" % (type(e).__name__, e)
            check("universe %s: one that is not there is said to be none" % verb, said.startswith("said: there is no universe called nobody"), said)
        check("and none is begun by that", not os.path.exists(os.path.join(checkout, ".universes")))
    finally:
        shutil.rmtree(root, ignore_errors=True)
    print("%d of %d held" % (held, held + failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
