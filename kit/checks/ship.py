"""ship: the folder that is handed out, as a stranger has it: put where there is a space and an accent in the
path, with no Python and no compiler to be found, no home yet, and nothing said about where WeaverOS's source
is. It is set up by its own first questions, used, and followed by a newer one.

    cmake --build build --config Release --target weaveros-ship
    python kit/checks/ship.py

For cmake/ship.cmake, keeper/ and terminal/chore.cpp. Its windows are on a desktop that is not shown. The
session it starts is made headless by `session.args`, as Windows starts the keeper where the person is.
"""
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import apart  # noqa: E402
import trial  # noqa: E402
from root import Shown  # noqa: E402
from trial import REPO, until  # noqa: E402

SHIPPED = os.path.join(REPO, "build", "ship", "weaveros")
WINDOWS = os.environ["SystemRoot"]


def ours(folder):
    """What runs from this folder: (process, program, its command line)."""
    r = subprocess.run(["powershell", "-NoProfile", "-Command", "[Console]::OutputEncoding = [Text.Encoding]::UTF8; Get-CimInstance Win32_Process | Where-Object ExecutablePath | ForEach-Object { '{0}|{1}' -f $_.ProcessId, $_.ExecutablePath }"],
                       capture_output=True, text=True, encoding="utf-8")
    rows = [line.split("|", 1) for line in r.stdout.splitlines() if "|" in line]
    return [(int(p), f) for p, f in rows if os.path.normcase(f).startswith(os.path.normcase(folder))]


def main():
    c = trial.Check()
    if not os.path.exists(os.path.join(SHIPPED, "weaveros.exe")):
        print("there is no %s: build the target weaveros-ship first" % SHIPPED)
        return 1
    top = os.path.realpath(tempfile.mkdtemp(prefix="weaveros-ship-"))
    first, newer, profile = (os.path.join(top, n) for n in ("Programme d'\u00e9t\u00e9", "newer", "a person"))
    shutil.copytree(SHIPPED, first)
    home = os.path.join(profile, ".weaveros", "session")
    for d in (os.path.join(profile, "tmp"), home):
        os.makedirs(d)
    with open(os.path.join(home, "guests.json"), "w") as f:  # a port of its own, so that nobody's is taken; no guest yet
        json.dump({"listen": "7751", "guests": []}, f)
    with open(os.path.join(home, "session.args"), "w") as f:
        f.write("--headless\n--developer\n")
    env = {"USERPROFILE": profile, "LOCALAPPDATA": profile, "APPDATA": profile, "TEMP": os.path.join(profile, "tmp"), "TMP": os.path.join(profile, "tmp"),
           "PATH": ";".join((os.path.join(WINDOWS, "System32"), WINDOWS)), "WEAVEROS_DATA": "", "WEAVEROS_HOME": "", "PYTHONPATH": "", "PYTHONHOME": ""}
    desktop = apart.Desktop("weaveros-ship-%d" % os.getpid())

    def terminal(folder, name):
        t = apart.Seat(os.path.join(folder, "weaveros.exe"), profile, home, desktop, name)
        t.env.update({**env, "WEAVEROS_TERMINAL_TOLD": t.told})
        return t

    def tool(folder, *args, who="vision"):
        r = subprocess.run([sys.executable, "-B", os.path.join(folder, "kit", "guest", "guest.py"), "--home", home, "--as", who, *args], capture_output=True, text=True, encoding="utf-8", cwd=top,
                           env={k: v for k, v in os.environ.items() if not k.startswith(("WEAVEROS", "PYTHON"))}, timeout=60)
        return r.stdout + r.stderr
    t, card = terminal(first, "first"), lambda says: t.until(lambda: says in t.shows().get("card", "") and "(waits)" not in t.shows()["card"], 8)  # noqa: E731
    seats = [t]
    try:
        said = open(os.path.join(first, "SOURCE.txt")).read()
        c.that("it says where its source is, to the commit", said.count("commit ") == 3 and "not known" not in said, said)
        pages = [os.path.join(d, n) for d, _, names in os.walk(first) for n in names if n.endswith((".md", ".txt", ".py", ".json", ".cmake"))]
        c.that("there is one program to open", [f for f in os.listdir(first) if f.endswith(".exe")] == ["weaveros.exe"], os.listdir(first))
        c.that("and nothing in it knows where it was built", not [p for p in pages if REPO.replace("\\", "/").lower() in open(p, encoding="utf-8", errors="replace").read().replace("\\", "/").lower()])
        t.start()
        c.that("it starts, and asks who one is", card("What is your name?"), t.shows())
        t.send(1, "maria")
        t.until(lambda: "you are maria" in t.shows()["card"])
        t.key(apart.ENTER), card("Which agent"), t.send(1, "vision"), t.until(lambda: "vision" in t.shows()["card"])
        t.key(apart.ENTER), card("one is started"), t.key(apart.ENTER)
        c.that("it sets the session up, starts it and is let in", t.until(t.let_in, 30), t.said())
        c.that("the keeper runs from the home, and the session too", {os.path.basename(f) for _, f in ours(home)} == {"weaveros-keeper.exe", "living-session.exe"}, ours(home))
        c.that("`help` says which version it is", t.enter("help", "This is WeaverOS 0.1.0."), t.said()[-200:])
        about = subprocess.run(["powershell", "-NoProfile", "-Command", "Get-ChildItem -LiteralPath $env:SHIPPED -Recurse -Filter *.exe | ForEach-Object { '{0}: {1} {2}' -f $_.Name, $_.VersionInfo.FileDescription, $_.VersionInfo.ProductVersion }"],
                               capture_output=True, text=True, env={**os.environ, "SHIPPED": first}).stdout
        c.that("and so does each program to Windows", about.count("0.1.0") == 4 and "weaveros-root.exe: WeaverOS root 0.1.0" in about, about)
        c.that("`status` answers", t.enter("status", "guests connected: maria"), t.said()[-300:])
        c.that("a letter goes to the agent", t.enter("Good morning, Vision", "letter 1 kept"), t.said()[-300:])
        t.type("logs")
        c.that("what takes Python says so, and what does not", t.until(lambda: "take Python, and there is none here" in t.row()), t.row())
        t.clear()
        t.type("run cmd /k prompt $G"), t.until(lambda: "runs in a tab" in t.row()), t.key(apart.ENTER)
        c.that("a program runs in a tab", t.until(lambda: ">" in t.shows().get("screen", ""), 10), t.shows().get("screen"))
        t.key(26, apart.CTRL, apart.SHIFT), t.until(lambda: not t.shows()["front"])
        # Root's window comes up; with no prompt from Windows it is turned away, as it has to be.
        r = Shown(desktop, t.told + ".root")
        t.enter("root", "ROOT ")
        c.that("root's window comes up, and is turned away without Windows' prompt", until(r.find, 8) and until(lambda: "would not let this in" in r.shows().get("trouble", ""), 8), r.shows())
        r.key(0x1B), until(lambda: not r.there(), 3)
        c.that("an agent comes in with the tools of the same folder", "Good morning, Vision" in tool(first, "mail") and "session " in tool(first, "status"), tool(first, "mail"))
        c.that("and one may be let in from the terminal", t.enter("add grace", "grace may come in", 15), t.said()[-300:])
        mods = subprocess.run(["powershell", "-NoProfile", "-Command", "[Console]::OutputEncoding = [Text.Encoding]::UTF8; (Get-Process -Id %d).Modules | ForEach-Object FileName" % t.pid], capture_output=True, text=True, encoding="utf-8").stdout.splitlines()
        strange = [m for m in mods if m.strip() and not os.path.normcase(m).startswith((os.path.normcase(WINDOWS), os.path.normcase(first)))]
        c.that("it takes no library from anywhere but Windows and its own folder", len(mods) > 20 and not strange, strange)

        # A piece that somebody built, as they hand it over.
        zipped = os.path.join(profile, "Downloads", "check-piece.zip")
        os.makedirs(os.path.dirname(zipped))
        shutil.copy(os.path.join(REPO, "build", "pieces", "check-piece.zip"), zipped)
        c.that("`take` puts a built piece in, from its .zip", t.enter('take "%s"' % zipped, "is installed, and open", 30) and "check-piece" in tool(first, "status"), t.said()[-500:])
        c.that("which draws", ".png" in tool(first, "picture", "check-piece"), tool(first, "picture", "check-piece"))
        c.that("which is there from then on", t.enter('take "%s"' % zipped, "is installed already", 30) and t.enter("apps", "check-piece  0.1.0", 10), t.said()[-400:])
        shutil.copy(os.path.join(REPO, "build", "pieces", "boxed-piece.zip"), os.path.join(profile, "Downloads", "boxed-piece.zip"))
        c.that("and one for the box, which says that it is", t.enter('take "%s"' % os.path.join(profile, "Downloads", "boxed-piece.zip"), "is installed, and open; it is boxed", 30) and until(lambda: "piece, boxed" in tool(first, "who", "boxed-piece"), 10), t.said()[-400:])
        with open(zipped, "wb") as f:
            f.write(b"no zip at all")
        c.that("what is no .zip is not taken, and what was there stays", t.enter('take "%s"' % zipped, "it is no .zip, or a broken one", 20) and "check-piece" in tool(first, "status"), t.said()[-300:])
        import zipfile
        with zipfile.ZipFile(zipped, "w") as z:
            z.writestr("../../../outside.txt", "x"), z.writestr("bad/bad.dll", "x")
        t.enter('take "%s"' % zipped, "a place outside of its folder", 20)
        c.that("nor does one put anything outside its folder", not [f for d, _, names in os.walk(top) for f in names if f == "outside.txt"] and not os.path.exists(os.path.join(os.path.dirname(top), "outside.txt")), t.said()[-300:])
        t.type('load x "%s"' % zipped)
        c.that("`load` with a .zip says which word does that", t.until(lambda: "put in by `take`" in t.row()), t.row())
        t.clear()

        # A newer one beside it.
        t.enter("quit", "nothing says this", 0.1)
        t.until(lambda: not t.running(), 8)
        shutil.copytree(SHIPPED, newer)
        trial.rebuild(os.path.join(newer, "session", "living-core.dll"))
        build = trial.build_of(os.path.join(newer, "session", "living-core.dll"))
        t = terminal(newer, "newer").start()
        seats.append(t)
        c.that("the newer one knows who one is, and is let in", t.until(t.let_in, 15), t.shows())
        c.that("`update` puts its core into the running session", t.enter("update a newer build", "the new core runs", 60), t.said()[-700:])
        c.that("that build and no other", "core-" + build in tool(newer, "status"), tool(newer, "status"))
        c.that("with the letters that were there", "Good morning, Vision" in tool(newer, "mail"))
        t.until(lambda: "update: done" in t.said(), 10), t.until(t.let_in, 10)
        shutil.rmtree(first, ignore_errors=True)
        c.that("the older folder can be deleted", not os.path.exists(first), os.listdir(first) if os.path.exists(first) else "")
        # `restart`: all of it anew, with nothing to stop or to open by hand.
        up = lambda: sorted(p for p, _ in ours(home))  # noqa: E731 the session and its keeper
        before, pid = up(), t.pid
        t.type("run cmd /k prompt $G"), t.until(lambda: "runs in a tab" in t.row()), t.key(apart.ENTER)
        t.until(lambda: ">" in t.shows().get("screen", ""), 10), t.key(apart.TAB, apart.CTRL), t.until(lambda: not t.shows()["front"])
        c.that("`restart` names what runs in a tab, and ends nothing", t.enter("restart", "would end with the terminal: ") and up() == before and t.running(), t.said()[-300:])
        t.key(apart.TAB, apart.CTRL), t.until(lambda: t.shows()["front"]), t.key(26, apart.CTRL, apart.SHIFT), t.until(lambda: not t.shows()["front"])
        program, aside = os.path.join(newer, "weaveros.exe"), os.path.join(top, "aside.exe")
        t.enter("restart", "began"), time.sleep(0.2)
        os.rename(program, aside), shutil.copy(os.path.join(WINDOWS, "System32", "whoami.exe"), program)  # one that does not come up
        c.that("a terminal that does not open leaves the one that is there", t.until(lambda: "did not open: it ended with 1" in t.said(), 60) and t.running() and t.pid == pid and t.until(t.let_in, 15) and t.enter("status", "guests connected"), t.said()[-500:])
        c.that("the session and its keeper are others", up() and not set(up()) & set(before), (before, up()))
        os.remove(program), shutil.copy(aside, program)
        t.type("run cmd /k prompt $G"), t.until(lambda: "runs in a tab" in t.row()), t.key(apart.ENTER)
        t.until(lambda: ">" in t.shows().get("screen", ""), 10), t.key(apart.TAB, apart.CTRL), t.until(lambda: not t.shows()["front"])
        began = time.monotonic()
        t.enter("restart now", "began"), t.type("half a line")
        c.that("one that opens takes its place, and the one before ends", t.became_another() and t.pid != pid, t.shows())
        print("        (the session and the terminal were anew after %.1f s)" % (time.monotonic() - began - 0.5))
        c.that("`restart now` ends what ran in tabs", not t.shows()["tabs"], t.shows()["tabs"])
        c.that("with all that was on it, the line too", t.until(t.let_in, 15) and "the new core runs" in t.said() and t.shows()["line"] == "half a line", (t.shows()["line"], t.said()[-300:]))
        c.that("and nothing left of how it went over", not os.path.exists(os.path.join(profile, ".weaveros", "terminal", "again.json")))
        t.clear()
        # A session that stands still, as one does in which something does not come to an end.
        still, pid, before = next(p for p, name in ours(home) if "living-session" in name.lower()), t.pid, len(t.said())
        trial.suspend(still, True)
        t.enter("restart", "`restart now` ends it", 30)
        c.that("`restart` says that a session stands still, and which it is", "the session runs (process %d), and does not answer" % still in t.said()[before:] and still in up(), t.said()[before:])
        t.enter("restart now", "began")
        c.that("`restart now` ends it, and begins it anew", t.became_another() and t.until(t.let_in, 15) and still not in up() and len(up()) == 2, (still, up(), t.said()[-300:]))
        c.that("it is put away, and comes up again", t.shown() and (t.key(apart.ESCAPE), t.until(lambda: not t.shown(), 4))[1] and (t.hotkey(), t.until(t.shown, 4))[1], t.window())
        time.sleep(0.5)
        pid = t.pid
        os.remove(aside), os.rename(program, aside), shutil.copy(aside, program), os.utime(program)
        t.enter("update with a newer terminal", "began", 30)
        c.that("`update` opens a newer terminal by itself", t.became_another() and t.pid != pid and t.until(t.let_in, 15), t.said()[-400:])
        c.that("after a restart the newer program runs", until(lambda: t.let_in(), 30) and
               "a new session program is in place" in open(os.path.join(home, "keeper.log"), encoding="utf-8").read() and trial.build_of(os.path.join(home, "program", "living-core.dll")) == build, tool(newer, "status"))
        c.that("and is not put in twice", t.enter("update once more", "this build runs already", 30), t.said()[-300:])
        c.that("`stop` ends all of it", t.enter("stop", "stop: done", 20) and until(lambda: not ours(home), 15), (t.said()[-300:], ours(home)))
        t.enter("quit", "nothing says this", 0.1)
        c.that("and `quit` the terminal: nothing is left running", until(lambda: not ours(top), 8), ours(top))
    finally:
        for each in seats:
            each.end()
        for p, _ in ours(top):
            subprocess.run(["taskkill", "/F", "/PID", str(p)], capture_output=True)
        desktop.close()
        time.sleep(0.5)
        shutil.rmtree(top, ignore_errors=True)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
