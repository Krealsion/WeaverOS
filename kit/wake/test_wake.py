"""test_wake: the waker's rules, in a home of its own, with what would go into an inbox recorded.
"""
CHECK = {"seconds": 20, "needs": ["nothing"]}

import json
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "checks"))
import own  # noqa: E402

sys.path.insert(0, HERE)
import wake  # noqa: E402


def main():
    home, c = own.folder("wake"), own.Check()
    check = c.that
    wake.HOME, wake.SESSIONS = home, os.path.join(home, "sessions")
    wake.NAMES, wake.SENT = os.path.join(home, "names"), os.path.join(home, "sent.json")
    delivered, spawned = [], []
    wake.deliver = lambda session, text: delivered.append((session["pid"], text))
    wake.spawn_deliverer = lambda who: spawned.append(who)
    me = os.getpid()  # a process that is alive, as a session's Claude process would be
    wake.claude_above = lambda pid=None: me

    def waiting(who):
        return wake._read(wake._pending_path(who), []) or []

    for name in ("../../x", "a/b", "", "x" * 80):
        try:
            wake.post(name, "hello", "ada")
            check("nobody is called %r" % name[:10], False)
        except ValueError:
            check("nobody is called %r" % name[:10], True)
    # One name, however its capitals are written: also where files' names are not one.
    wake._write(os.path.join(wake.NAMES, "Barbara.json"), {"name": "Barbara", "pid": me})
    wake._write(os.path.join(wake.SESSIONS, "%d.json" % me), {"pid": me, "socket": "s", "token": "t", "since": "", "cwd": home})
    said = wake.post("barbara", "one", "Joshua"), wake.post("BARBARA", "two", "joshua")
    check("whoever is meant is woken, by the name that it has", "kept for Barbara (2 waiting)" in said[1] and spawned == ["Barbara"] and [i["words"] for i in waiting("barbara")] == ["one", "two"], (said, spawned))
    check("and what waits is one heap", sorted(os.listdir(os.path.join(home, "pending"))) == ["Barbara.due", "Barbara.json"], os.listdir(os.path.join(home, "pending")))
    said = wake.deliver_due("barbara", wait=False)
    check("which is handed over once", "woke Barbara with 2" in said and len(delivered) == 1 and not waiting("Barbara"), said)
    check("nobody wakes itself by another spelling", "does not wake itself" in wake.post("Barbara", "me", "barbara"))
    os.remove(os.path.join(wake.NAMES, "Barbara.json")), os.remove(os.path.join(wake.SESSIONS, "%d.json" % me))
    delivered.clear(), spawned.clear()
    wake._write(os.path.join(home, "history.json"), [])
    import fresh
    if not fresh.system.WINDOWS:  # where a folder says of itself who may look into it
        before, data = os.umask(0o022), wake.HOME
        try:
            wake.HOME = os.path.join(home, "data", "wake")
            wake._ran("a try")
            wake._write(os.path.join(home, "other", "wake", "sessions", "1.json"), {"token": "x"})
            modes = [oct(os.stat(os.path.join(home, *f)).st_mode & 0o777) for f in (("data",), ("data", "wake"), ("other",), ("other", "wake"), ("other", "wake", "sessions"))]
        finally:
            wake.HOME = data
            os.umask(before)
        check("what is kept for the wakes is closed to other accounts, and all that is above it", modes == ["0o700"] * 5, modes)
    allow, _, _ = fresh.tools({"checkout": home, "state": "reports/x-state.md"})
    shell = [a for a in allow if a.startswith("Bash(")]
    check("a fresh wake's git writes no file, reaches nothing and runs nothing: each command is whole, but for "
          "a commit's words", all(a.endswith(")") and ("*" not in a or a == "Bash(git commit -m:*)") for a in shell)
          and not any(w in " ".join(shell) for w in ("fetch", "rebase", "diff", "push")), shell)
    check("and it reads its checkout alone", "Read(./**)" in allow and "Read" not in allow, allow)
    # Claude's desktop app deletes its older copies as it updates: what a setup names goes stale. Elsewhere the one
    # on the PATH is all there is.
    import fresh
    app, there, path = os.path.join(home, "app"), os.environ.get("LOCALAPPDATA", ""), os.environ["PATH"]
    exes = [os.path.join(app, "Claude-Data", "one", "claude-code", v, "ab12", "claude.exe") for v in ("2.1.99", "2.1.355", "2.1.100")]
    if not fresh.system.WINDOWS:
        exes = [os.path.join(app, at, "claude") for at in ("named", "on-the-path")]
    for exe in exes:
        os.makedirs(os.path.dirname(exe))
        open(exe, "w").close()
        os.chmod(exe, 0o755)
    gone = exes[0] + ".gone"
    fresh.HOME, setup = home, os.path.join(home, "agents", "hopper.json")
    wake._write(setup, {"fresh": True, "claude": gone, "checkout": home, "state": "s.md"})
    try:
        os.environ["LOCALAPPDATA"] = app
        if not fresh.system.WINDOWS:
            os.environ["PATH"] = os.path.dirname(exes[1])
        check("one that is named and there is taken", fresh.find_claude(exes[0]) == exes[0], fresh.find_claude(exes[0]))
        check("one that is gone, or not named, gives way to the newest there is",
              fresh.setup_of("hopper")["claude"] == fresh.find_claude() == exes[1], fresh.setup_of("hopper"))
        os.environ["LOCALAPPDATA"], os.environ["PATH"] = os.path.join(home, "no-app"), home
        said, ok = fresh.check("hopper")
        check("and with none at all it says which was named", not ok and gone in said and "none was found" in said, said)
    finally:
        os.environ["LOCALAPPDATA"], os.environ["PATH"] = there, path
        os.remove(setup)
    said = wake.post("grace", "hello", "ada")
    check("a name never linked is not woken, and its words are kept",
          "has not spoken" in said and not delivered and len(waiting("grace")) == 1, said)
    wake._write(os.path.join(wake.NAMES, "grace.json"), {"name": "grace", "pid": me})
    said = wake.post("grace", "again", "ada")
    check("linked, but its session began before the hook: kept", "began before" in said, said)
    wake._write(os.path.join(wake.SESSIONS, "%d.json" % me),
                {"pid": me, "socket": "x", "token": "t", "since": "now", "cwd": "."})

    # Asleep: gathered, then one wake.
    said = wake.post("grace", "a test of yours went red", "barbara")
    check("asleep: kept for a wake after the gather, and one deliverer started",
          "woken in 20 s" in said and spawned == ["grace"] and not delivered, said)
    said = wake.post("grace", "a letter", "edsger")
    check("a second post within the gather goes with the same wake, no second deliverer",
          "goes with the wake due" in said and spawned == ["grace"], said)
    said = wake.deliver_due("grace", wait=False)
    check("the gather over: one wake with all four", said == "woke grace with 4 item(s)" and
          len(delivered) == 1 and delivered[0][1].count("\n- ") == 4, said)
    check("the message says it is the Loom's, not the user's, and who each is from",
          "not the user's words" in delivered[0][1] and "from barbara:" in delivered[0][1]
          and "from edsger:" in delivered[0][1])
    said = wake.post("grace", "urgent", "ada", force=True)
    check("asked now: woken at once, no gather", said == "woke grace with 1 item(s)" and
          len(delivered) == 2, said)

    # Busy: handed over as the turn ends, never mid-turn.
    wake.turn("start")
    check("a turn started marks the session busy", wake.busy(me))
    stale = wake._read(wake._turn_path(me))
    wake._write(wake._turn_path(me), dict(stale, since="2026-01-01 00:00:00"))
    check("a busy mark older than %g hours is taken as asleep" % wake.BUSY_HOURS,
          not wake.busy(me))
    wake._write(wake._turn_path(me), stale)
    said = wake.post("grace", "while it works", "ada")
    check("busy: kept, to be handed over as its turn ends; no wake, no deliverer",
          "handed over as its turn ends" in said and len(delivered) == 2 and
          spawned == ["grace"], said)
    check("a deliverer due while it is busy leaves it for the handover",
          "Stop hook hands it over" in wake.deliver_due("grace", wait=False) and
          len(waiting("grace")) == 1)
    out = wake.turn("end", json.dumps({"stop_hook_active": False}))
    answer = json.loads(out) if out else {}
    check("its turn's end hands it over: the Stop hook blocks with the words, and the turn "
          "goes on", answer.get("decision") == "block" and "while it works" in
          answer.get("reason", "") and not waiting("grace") and wake.busy(me), out)
    out = wake.turn("end", json.dumps({"stop_hook_active": True}))
    check("with nothing more waiting the turn ends, and the session is asleep",
          out == "" and not wake.busy(me), out)
    wake.turn("start")
    for n in range(wake.MOST_HANDOVERS):
        wake.post("grace", "more %d" % n, "ada")
        wake.turn("end", json.dumps({"stop_hook_active": n > 0}))
    wake.post("grace", "one too many", "ada")
    out = wake.turn("end", json.dumps({"stop_hook_active": True}))
    check("after %d handovers in a row the turn is let end; what waits stays for the next"
          % wake.MOST_HANDOVERS, out == "" and len(waiting("grace")) == 1 and
          not wake.busy(me), out)
    wake._take_pending("grace")

    check("an agent does not wake itself", "does not wake itself" in
          wake.post("grace", "me", "grace"))
    wake._write(os.path.join(wake.NAMES, "linus.json"), {"name": "linus", "pid": 999999})
    check("a session that has ended is said so", "has ended" in wake.post("linus", "x", "ada"))
    check("listed, with no token", "can be woken" in wake.listing() and
          '"t"' not in wake.listing())

    # Runaways: caught, not blocked.
    wake._write(os.path.join(wake.NAMES, "ada.json"), {"name": "ada", "pid": me})
    os.remove(os.path.join(wake.HOME, "history.json"))  # the cases above woke grace from ada
    for n in range(wake.RUNAWAY):
        a, b = ("ada", "grace") if n % 2 else ("grace", "ada")
        wake.post(b, "round %d" % n, a, force=True)
    before = len(delivered)
    said = wake.post("grace", "round again", "ada", force=True)
    check("two agents waking each other %d times in %g minutes are held, not woken"
          % (wake.RUNAWAY, wake.RUNAWAY_MINUTES), said.startswith("held:") and
          "ada+grace" in wake.held() and wake.held()["ada+grace"]["items"][0]["words"] ==
          "round again", said)
    asks = [t for _, t in delivered[before:]]
    check("both are asked what they are working on", len(asks) == 2 and
          all("what you are working on" in t for t in asks), asks)
    said = wake.post("ada", "and back", "grace", force=True)
    check("more between them is kept with the pair", said.startswith("held:") and
          len(wake.held()["ada+grace"]["items"]) == 2, said)
    said = wake.post("grace", "from someone else", "barbara", force=True)
    check("a third agent's wake of either goes as ever", said.startswith("woke grace"), said)
    said = wake.release("ada", "grace", "deliver")
    check("let go: the kept wakes are delivered, the pair no longer held",
          said.startswith("let go: 2") and "ada+grace" not in wake.held(), said)
    said = wake.post("grace", "after the release", "ada", force=True)
    check("after the release they wake each other as ever", said.startswith("woke grace"), said)

    # The reviewer: a stronger model reads a held pair and advises both.
    reviews = []
    wake.spawn_reviewer = lambda a, b: reviews.append((a, b))
    wake._write(os.path.join(wake.HOME, "agents", "reviewer.json"),
                {"fresh": True, "claude": "claude.exe", "checkout": ".", "state": "-",
                 "model": "opus"})
    os.remove(os.path.join(wake.HOME, "history.json"))
    for n in range(wake.RUNAWAY + 1):
        a, b = ("ada", "grace") if n % 2 else ("grace", "ada")
        wake.post(b, "loop %d" % n, a, force=True)
    check("with a reviewer set up, a caught pair is given to it", reviews == [("grace", "ada")]
          or reviews == [("ada", "grace")], reviews)
    wake._fresh_review = lambda a, b, items: "A loop over one check.\nRELEASE: hold"
    before = len(delivered)
    said = wake.review("ada", "grace")
    check("its advice goes to both, and RELEASE: hold keeps them held",
          said == "reviewed: the pair stays held" and "ada+grace" in wake.held() and
          wake.held()["ada+grace"]["review"]["advice"].startswith("A loop") and
          sum("from the reviewer: A loop" in t for _, t in delivered[before:]) +
          len(waiting("ada")) + len(waiting("grace")) >= 2, said)
    wake._fresh_review = lambda a, b, items: "Real work: go on.\nRELEASE: deliver"
    said = wake.review("ada", "grace")
    check("RELEASE: deliver lets the held wakes go", said.startswith("reviewed: let go") and
          "ada+grace" not in wake.held(), said)
    os.remove(os.path.join(wake.HOME, "agents", "reviewer.json"))
    wake._take_pending("ada"), wake._take_pending("grace")

    # Fresh: an agent with a fresh setup is woken in a session of its own, from its state.
    runs = []

    def fake_run(who, text):
        runs.append((who, text))
        if len(runs) == 1:  # a post that comes in while the first fresh session runs
            check("while a fresh session runs, a post for it waits for the next",
                  "under way takes it next" in wake.post("edsger", "meanwhile", "grace"))
        return "fresh wake of %s: exit 0; state committed" % who
    wake._fresh_run = fake_run
    wake._fresh_ready = lambda who: (True, "")
    wake._write(os.path.join(wake.HOME, "agents", "edsger.json"),
                {"fresh": True, "claude": "claude.exe", "checkout": ".", "state": "s.md"})
    wake._write(os.path.join(wake.NAMES, "edsger.json"), {"name": "edsger", "pid": me})
    spawned.clear()
    said = wake.post("edsger", "a theme to look at", "ada", force=True)
    check("fresh: even asked now, a deliverer is started, never a session in the poster's "
          "process", "woken in 20 s" in said and spawned == ["edsger"] and not runs, said)
    said = wake.deliver_due("edsger", wait=False)
    check("the deliverer starts a fresh session with what waits, and another for what came "
          "in meanwhile", len(runs) == 2 and "a theme to look at" in runs[0][1] and
          "meanwhile" in runs[1][1] and "not the user's words" in runs[0][1], runs)
    check("with no fresh session under way, the next post starts a deliverer again",
          not wake.fresh_running("edsger") and "woken in 20 s" in
          wake.post("edsger", "later", "ada"))
    wake._fresh_ready = lambda who: (False, "claude.exe is not signed in")
    before, runs_before = len(delivered), len(runs)
    said = wake.deliver_due("edsger", wait=False)
    check("a fresh session that cannot start (not signed in): its own session is woken, "
          "nothing lost", said == "woke edsger with 1 item(s)" and len(runs) == runs_before
          and "later" in delivered[before][1], said)
    wake._fresh_ready = lambda who: (True, "")
    wake._fresh_run = lambda who, text: "fresh wake of graphics: exit 1; NOT DONE"
    wake._keep("edsger", {"from": "ada", "words": "kept through a failure", "at": wake.now()})
    wake.deliver_due("edsger", wait=False)
    check("a fresh session that fails leaves what it was given waiting, not lost",
          [i["words"] for i in waiting("edsger")] == ["kept through a failure"])
    wake._take_pending("edsger")
    wake._fresh_run = fake_run
    wake._write(os.path.join(wake.HOME, "pending", "graphics.due"), 0)
    wake.turn("start")
    runs.clear()
    said = wake.post("edsger", "while its own session works", "ada")
    check("an agent with a fresh setup whose own session is in a turn is handed it there",
          "handed over as its turn ends" in said and not runs, said)
    wake.turn("end", json.dumps({"stop_hook_active": False}))
    wake.turn("end", json.dumps({"stop_hook_active": True}))

    wake.deliver = lambda s, t: (_ for _ in ()).throw(OSError("pipe gone"))
    said = wake.post("grace", "while the pipe is gone", "ada", force=True)
    check("an inbox that does not take it: kept, not lost", "did not take it" in said and
          len(waiting("grace")) == 1, said)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
