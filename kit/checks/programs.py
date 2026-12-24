"""programs: text programs in the terminal's tabs and in windows of their own, side by side, each with a
session, a data folder and a desktop that is not shown (apart.py).

    python kit/checks/programs.py [<part> ...]

For terminal/cells, program, pane, program_window and the tabs. `alike` runs programs in a real console of
Windows' too, and compares the screens cell by cell. What is Linux's is tried where WSL has it.
"""
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import apart  # noqa: E402
import trial  # noqa: E402
from terminal import PROGRAM, Part  # noqa: E402
from trial import REPO, until  # noqa: E402

TRY = os.path.join(REPO, "build", "terminal", "Release", "try-program.exe")
LINUX = subprocess.run(["wsl", "-e", "sh", "-c", "command -v htop vim less"], capture_output=True).returncode == 0 if shutil.which("wsl") else False
F10, HOME, END = 67, 74, 77


def pids(name):
    """The processes whose command line holds this."""
    r = subprocess.run(["powershell", "-NoProfile", "-Command", "Get-CimInstance Win32_Process | Where-Object { $_.CommandLine -like '*%s*' -and $_.ProcessId -ne $PID } | ForEach-Object ProcessId" % name],
                       capture_output=True, text=True)
    return [int(x) for x in r.stdout.split()]


def memory(pid):
    r = subprocess.run(["tasklist", "/FI", "PID eq %d" % pid, "/FO", "CSV", "/NH"], capture_output=True, text=True).stdout
    return int("".join(ch for ch in r.strip().split('","')[-1] if ch.isdigit()) or 0) // 1024


def front(t, words, seconds=12):
    return t.until(lambda: words in t.shows().get("screen", ""), seconds)


def in_tab(p, command, shows, use, then, end, name):
    """One program in a tab: it comes to the front, is used, and ends by its own keys."""
    t = p.t
    t.type("run " + command)
    t.until(lambda: t.row().startswith("runs in a tab: "))
    t.key(apart.ENTER)
    p.that("%s comes up in a tab" % name, front(t, shows), t.shows())
    for keys in use:
        t.send(1, keys) if isinstance(keys, str) else t.key(keys)
        time.sleep(0.15)
    p.that("%s is used there" % name, then is None or front(t, then), t.shows().get("screen", "")[-400:])
    for keys in end:
        t.send(1, keys) if isinstance(keys, str) else t.key(keys)
        time.sleep(0.15)
    p.that("%s ends by its own key" % name, t.until(lambda: "(ended)" in t.shows().get("tabs", "") or not t.shows().get("front"), 8), t.shows().get("tabs"))
    if t.shows().get("front"):
        t.key(apart.ENTER)
    p.that("and You are in front again", t.until(lambda: not t.shows().get("front") and "ended with 0" in t.said()), t.said()[-200:])


ENTER, ESC = apart.ENTER, apart.ESCAPE


def windows_ones(p):
    t = p.begin()
    in_tab(p, "cmd", "Microsoft Windows", ["echo caf\u00e9 \u65e5\u672c", ENTER], "\ncaf\u00e9 \u65e5\u672c", ["exit", ENTER], "cmd")
    in_tab(p, "python", ">>>", ["6*7", ENTER], "\n42", ["exit()", ENTER], "python")
    p.that("what only says something is said as an answer, and no tab is left", t.enter("run cmd /c echo just this", "\njust this") or "just this" in t.said().split("runs in a tab")[-1], t.said()[-200:])
    p.that("none is", t.until(lambda: not t.shows()["tabs"]), t.shows()["tabs"])
    t.type("run no-such-thing --at all")
    p.that("one that is not there is said before Enter", t.until(lambda: "finds no program called 'no-such-thing'" in t.row()), t.row())
    t.clear()
    for name in ("prompt $G", "prompt $L"):
        t.type("run cmd /k " + name)
        t.until(lambda: "runs in a tab" in t.row())
        t.key(ENTER)
        front(t, ">" if name[-1] == "G" else "<")
        t.key(apart.TAB, apart.CTRL)
        t.until(lambda: not t.shows().get("front"))
    seen = []
    for with_ in ((), (), (), (apart.SHIFT,), (apart.SHIFT,), (apart.SHIFT,)):
        t.key(apart.TAB, apart.CTRL, *with_)
        time.sleep(0.2)
        seen.append(t.shows().get("screen", "").strip()[:1])
    p.that("Ctrl+Tab goes round the tabs and You, and with Shift the other way", seen == [">", "<", "", "<", ">", ""], seen)
    for _ in range(2):
        t.key(apart.TAB, apart.CTRL)
        t.until(lambda: t.shows().get("front"))
        t.key(W_KEY, apart.CTRL, apart.SHIFT)
        t.until(lambda: not t.shows().get("front"))
    script = os.path.join(p.data, "runs.py")
    with open(script, "w") as f:
        f.write("import sys\nprint('1  a run,', *sys.argv[1:])\n")
    with open(os.path.join(p.data, "terminal", "commands", "kits.txt"), "w") as f:
        f.write('kl {rest...} = run python "%s" {rest...}\n' % script)
    time.sleep(0.7)
    p.that("a tool's own word runs its program from the line", t.enter("kl all", "1  a run, all"), t.said()[-300:])


def linux_ones(p):
    p.begin()
    in_tab(p, "wsl -e htop", "PID USER", [], None, ["q"], "htop")
    in_tab(p, "wsl -e vim -u NONE", "~", ["ihello caf\u00e9", ESC], "hello caf\u00e9", [":q!", ENTER], "vim")
    in_tab(p, "wsl -e less /etc/services", "Network services", ["/telnet", ENTER], "telnet", ["q"], "less")


def own_window(p):
    """`open`: a window of its own, told apart by its name, in another process that outlives the terminal's."""
    t = p.begin()
    t.enter("open cmd /k prompt $G", "opens in a window of its own")
    mine = lambda: [w for pid in pids("--run cmd /k prompt $G") for w in p.desktop.windows(pid) if w[1].startswith("WeaverOS: ")]
    p.that("`open` brings up a window called by its command", until(mine, 10), mine())
    p.that("and puts the terminal away", t.until(lambda: not t.shown()), t.window())
    for pid in pids("--run cmd /k prompt $G"):
        subprocess.run(["taskkill", "/F", "/PID", str(pid)], capture_output=True)
    # One of our own, so that what it shows is written down and keys reach it.
    for command, shows, keys, then, end in ((["cmd", "/k", "prompt", "$G"], ">", ["echo in a window", ENTER], "\nin a window", ["exit", ENTER]),) + (
            ((["wsl", "-e", "htop"], "PID USER", [], None, [F10]),) if LINUX else ()):
        w = apart.Seat(PROGRAM, p.data, p.home, p.desktop, "w-" + command[0], more=["--run", *command])
        w.start_program()
        what = command[-1] if command[0] == "wsl" else command[0]
        p.that("%s runs in a window of its own" % what, w.until(lambda: shows in w.shows().get("screen", ""), 12), w.shows())
        size = len(w.shows().get("screen", "").splitlines())
        for k in keys:
            w.send(1, k) if isinstance(k, str) else w.key(k)
        p.that("%s is used there" % what, then is None or w.until(lambda: then in w.shows()["screen"]), w.shows().get("screen"))
        w.resize(700, 300)
        p.that("%s is told when its window is another size" % what, w.until(lambda: 0 < len(w.shows()["screen"].splitlines()) < size), (size, len(w.shows()["screen"].splitlines())))
        time.sleep(0.4)
        for k in end:
            w.send(1, k) if isinstance(k, str) else w.key(k)
        p.that("%s ends by its own key, also with F10" % what, w.until(lambda: w.shows().get("ended", -1) == 0), w.shows())
        w.key(ENTER)
        p.that("and its window with Enter", w.until(lambda: not w.running()), w.window())
        w.end()


def flood(p):
    t = p.begin()
    t.type('run cmd /v:on /c "for /l %i in (0,0,1) do @echo %random% a flood that never ends, and never slows, and never ends"')
    t.until(lambda: "runs in a tab" in t.row())
    t.key(ENTER)
    p.that("a program that floods comes to the front", front(t, "a flood that never ends"), t.shows().get("tabs"))
    time.sleep(1.5)
    before = memory(t.pid)
    t.key(apart.TAB, apart.CTRL)
    p.that("Ctrl+Tab leaves it", t.until(lambda: not t.shows().get("front")), t.shows().get("front"))
    began = time.monotonic()
    p.that("and the line answers under it", t.enter("status", "guests connected: joshua", 5), t.said()[-200:])
    p.that("at once", time.monotonic() - began < 3, "%.1f s" % (time.monotonic() - began))
    time.sleep(3)
    after = memory(t.pid)
    p.that("it takes no more memory as it goes on", after < 400 and after - before < 60, "%d MB, then %d MB" % (before, after))
    t.key(apart.TAB, apart.CTRL)
    p.that("Ctrl+Tab comes back to it", t.until(lambda: t.shows().get("front") == "for"), t.shows().get("front"))
    t.key(W_KEY, apart.CTRL, apart.SHIFT)
    p.that("Ctrl+Shift+W ends it", t.until(lambda: not t.shows().get("tabs") and "ended with its tab" in t.said()), t.shows().get("tabs"))
    p.that("whole", until(lambda: not pids("a flood that never ends, and"), 8), pids("a flood that never ends, and"))


W_KEY = 26


def children(p):
    """What a program starts is its tab's too; and a tab goes on while the session is put down and comes back."""
    t = p.begin()
    script = os.path.join(p.data, "parent.py")
    with open(script, "w") as f:
        f.write("import subprocess, sys, time\nsubprocess.Popen([sys.executable, '-c', 'import time; time.sleep(600)  # child of %s'])\nn = 0\nwhile True:\n    n += 1; print('beat', n, flush=True); time.sleep(0.2)\n" % os.path.basename(p.data))
    t.type('run python "%s"' % script)
    t.until(lambda: "runs in a tab" in t.row())
    t.key(ENTER)
    front(t, "beat 3")
    p.that("a program with a child runs", until(lambda: pids("child of " + os.path.basename(p.data)), 5), t.shows().get("screen", "")[-100:])
    process = t.pid
    p.s.stop()
    n = t.shows()["screen"].count("beat")
    p.s.start()
    p.that("a tab goes on while the session is put down and comes back", front(t, "beat 25", 12) and t.until(t.let_in), (n, t.shows().get("standing")))
    t.key(apart.TAB, apart.CTRL)
    t.until(lambda: not t.shows().get("front"))
    p.that("`quit` names what still runs, and ends nothing", t.enter("quit", "would end with the terminal: parent.py") and t.running(), t.said()[-200:])
    t.enter("quit now", "nothing says this", 0.1)
    p.that("`quit now` ends the terminal", t.until(lambda: not t.running(), 8), t.running())
    p.that("the program, and its child", until(lambda: not pids("child of " + os.path.basename(p.data)), 8), (process, pids("child of " + os.path.basename(p.data))))


def the_logs(p):
    """`logs`: the shared log and the person's own, looked through, followed, searched, flooded."""
    sys.path.insert(0, os.path.join(REPO, "kit", "guest"))
    import guest
    t = p.begin()
    shows = lambda: t.shows().get("screen", "")  # noqa: E731
    ada = guest.come_in("ada", p.home)

    def write(words):
        return ada.call("living.log.Write", {"of": "", "words": words, "tag": 0}, role="living.log", timeout=20)["entries"][0]["n"]
    t.enter("The lantern is blue tonight", "letter 1 kept")
    n = write("the report\nits second line\nand \x1b[31mits last")
    t.type("logs")
    p.that("`logs` says what it starts", t.until(lambda: "runs in a tab: " in t.row() and "logs.py" in t.row() and "--as joshua" in t.row()), t.row())
    t.key(ENTER)
    p.that("it opens on the shared log, and says so", front(t, "THE SHARED LOG") and front(t, "ada: the report  (+2 lines)"), shows())
    write("said while it is open")
    p.that("it follows", front(t, "ada: said while it is open", 5), shows())
    t.key(apart.UP), time.sleep(0.15), t.key(apart.UP), time.sleep(0.15), t.key(ENTER)
    p.that("one entry is opened whole", front(t, "its second line") and "#%d " % n in shows() and "by ada" in shows() and "while it is open" not in shows(), shows())
    t.key(ESC)
    front(t, "said while it is open")
    t.send(1, "/"), t.send(1, "SECOND line"), t.key(ENTER)
    p.that("words are found, whatever their case", t.until(lambda: "ada: the report" in shows() and "while it is open" not in shows() and "with \u201cSECOND line\u201d" in shows()), shows())
    t.key(ESC)
    front(t, "said while it is open")
    t.send(1, "n"), t.send(1, "a line of my own"), t.key(ENTER)
    p.that("a line is written into it", front(t, "joshua: a line of my own", 5), shows())
    # A flood: 2000 while nobody could read them.
    at = write("before the flood")
    front(t, "before the flood")
    for i in range(2000):
        last = write("flood %d" % i)
    p.that("in a flood what is passed over is said", front(t, "passed over, more than could be read", 6) or front(t, "flood 1999", 1), shows()[-500:])
    p.that("and the last of it is there", front(t, "#%d" % last) and front(t, "ada: flood 1999"), shows()[-300:])
    t.key(HOME)
    p.that("the first entry is reached", front(t, "    #1 "), shows()[:400])
    t.send(1, "/"), t.send(1, "#%d" % (at + 1200)), t.key(ENTER)
    p.that("and one by its number", front(t, "flood 1199") and "by ada" in shows(), shows())
    t.key(ESC), t.key(END)
    front(t, "flood 1999")
    # Another log: nothing of this one stays, not even for a moment.
    seen = []
    t.key(apart.TAB)
    t.until(lambda: seen.append(shows()) or "lantern" in shows())
    own = [x for x in seen if "JOSHUA'S OWN LOG" in x]
    p.that("Tab goes to their own, which says so", own and "lantern" in own[-1] and "THE SHARED LOG" not in own[-1], shows())
    p.that("nothing of the shared one stays on the screen", not any("flood" in x for x in own), len(own))
    t.key(apart.TAB)
    p.that("and Tab again to root's, which says so too", front(t, "ROOT'S LOG") and "lantern" not in shows(), shows())
    seen.clear()
    t.key(apart.TAB)
    t.until(lambda: seen.append(shows()) or "flood 1999" in shows())
    shared = [x for x in seen if "THE SHARED LOG" in x]
    p.that("nor of their own on the shared one", shared and not any("lantern" in x for x in shared), len(shared))
    p.s.stop()
    p.that("it says that the session is away", front(t, "is not there now", 8) or front(t, "no door is open", 4), shows())
    p.s.start()
    p.that("and goes on when it is back", front(t, "flood 1999", 15), shows())
    t.send(1, "q")
    p.that("q ends it", t.until(lambda: "(ended)" in t.shows()["tabs"] or not t.shows()["front"]), t.shows()["tabs"])
    t.key(ENTER)
    t.until(lambda: not t.shows()["front"])
    script = os.path.join(REPO, "kit", "log", "logs.py")
    t.type('run python -B "%s" --home "%s" --as ada --of joshua' % (script, p.home))
    t.until(lambda: "runs in a tab" in t.row()), t.key(ENTER), front(t, "THE SHARED LOG"), t.key(apart.TAB)
    p.that("another's log is not there for an agent", front(t, "there is no log of 'joshua' for you here") and "lantern" not in shows(), shows())
    t.send(1, "q")


def newer(p):
    """A terminal built while one runs: it goes on, and says so."""
    folder = os.path.join(p.data, "program")
    shutil.copytree(os.path.dirname(PROGRAM), folder, ignore=shutil.ignore_patterns("licences", "weaveros-*.exe", "weaveros.before-*"))
    shutil.copy(os.path.join(REPO, "build", "where-Release.json"), p.data)  # which says that it is a clone
    p.t.program = os.path.join(folder, "weaveros.exe")
    t = p.begin()
    aside = ["cmake", "-DPROGRAM=" + p.t.program.replace("\\", "/"), "-P", os.path.join(REPO, "terminal", "aside.cmake")]
    for _ in range(2):  # built twice while it runs
        subprocess.run(aside, capture_output=True)
        shutil.copyfile(PROGRAM, p.t.program)
        time.sleep(1.1)
    os.utime(p.t.program)
    left = os.listdir(os.path.join(p.data, "aside"))
    p.that("it is put aside, and only the one that runs is kept", len(left) == 1, left)
    alone = lambda: [f for f in os.listdir(folder) if f.endswith(".exe")] == ["weaveros.exe"]  # noqa: E731
    p.that("and there is one program to open", alone(), os.listdir(folder))
    p.that("a newer terminal is told of, and this one goes on", t.until(lambda: "A newer terminal is built" in t.said()) and t.enter("status", "guests connected"), t.said()[-200:])
    shutil.copyfile(TRY, os.path.join(folder, "weaveros-root.exe"))  # as an older build left one there
    t.type("quit"), t.until(lambda: t.row()), t.key(ENTER)
    p.that("`quit` ends it", t.until(lambda: not t.running()))
    p.begin()
    p.that("and the newer one, once it is open, has deleted those before it", until(lambda: not os.listdir(os.path.join(p.data, "aside")) and alone(), 5), (os.listdir(os.path.join(p.data, "aside")), os.listdir(folder)))


def alike(p):
    """The same program in ours and in a real console: every letter in the same cell, and the cursor too."""
    text = os.path.join(p.data, "text.txt")
    with open(text, "w", encoding="utf-8", newline="\n") as f:
        f.write("".join("%03d  some words, tabs\tand\tmore, caf\u00e9 %s\n" % (i, "x" * (i % 60)) for i in range(120)))
    colours = os.path.join(p.data, "colours.py")
    with open(colours, "w", encoding="utf-8") as f:
        f.write("import sys, os, time\nos.system('')\nw = sys.stdout.write\nfor b in range(8):\n    w(''.join('\\x1b[%d;%dm %d%d ' % (30 + f, 40 + b, f, b) for f in range(8)) + '\\x1b[m\\n')\n"
                "w('\\x1b[7mswapped\\x1b[m \\x1b[1;31mbold red\\x1b[m\\n\\x1b[3;40Hthere\\x1b[8;1H\\x1b[2Kgone\\x1b[10;5Hend'); sys.stdout.flush(); time.sleep(3)\n")
    linux = "/mnt/" + text[0].lower() + text[2:].replace("\\", "/")
    cases = [("cmd", "80x25", "2000,=cd /d %windir%\\r,600,=dir /b /w Media\\r,3500,!,=exit\\r,300", ["cmd", "/d", "/k", "prompt $G"]),
             ("more", "70x20", "900,!,= ,500,!,=q,300", ["cmd", "/d", "/c", "more", '"%s"' % text]),
             ("colours", "80x20", "1500,!,2000", ["python", '"%s"' % colours])]
    if LINUX:
        cases += [("vim", "90x24", "3000,!,=Gixyz\\x1b,800,!,=:q!\\r,900", ["wsl", "-e", "vim", "-n", "-u", "NONE", '"%s"' % linux]),
                  ("less", "76x22", "3000,!,=/077\\r,900,!,=q,900", ["wsl", "-e", "less", '"%s"' % linux]),
                  ("nano", "90x24", "3000,!,=\\x18,900", ["wsl", "-e", "nano", "-I", '"%s"' % linux])]

    def both(case):
        """What differs is looked at once more, with twice the time: who was not through yet differs once, and a fault of ours again."""
        for slower in (1, 2):
            found = once(case, slower)
            if all(held for held, *_ in found):
                break
        return found

    def once(case, slower):
        name, size, steps, command = case
        steps = ",".join(str(int(s) * slower) if s.isdigit() else s for s in steps.split(","))
        ours, real = (os.path.join(p.data, "%s-%s.json" % (name, w)) for w in ("ours", "real"))
        run = [sys.executable, "-B", os.path.join(HERE, "a_console.py"), size, real, steps, *command]
        process, _, _ = p.desktop.start(run, console=True)
        subprocess.run([TRY, size, ours, steps, *command], cwd=p.data, timeout=40, capture_output=True)
        apart.k.WaitForSingleObject(apart.W.HANDLE(process), 30000)
        found = []
        try:
            with open(ours, encoding="utf-8") as f, open(real, encoding="utf-8") as g:
                a, b = json.load(f)["shots"], json.load(g)["shots"]
        except OSError as e:
            return [(False, "%s ran in both" % name, e)]
        for n, (x, y) in enumerate(zip(a, b)):
            text = [["".join(c[0] or "" for c in r).rstrip() for r in s["rows"]] for s in (x, y)]
            differ = [(i, l, m) for i, (l, m) in enumerate(zip(*text)) if l != m]
            found.append((not differ and any(text[0]), "%s, screen %d: every letter stands where a real console has it" % (name, n + 1), differ[:3] or text[0][:3]))
            found.append(((x["x"], x["y"]) == (y["x"], y["y"]), "%s, screen %d: and so does the cursor" % (name, n + 1), ((x["x"], x["y"]), (y["x"], y["y"]))))
            if name == "colours":
                order = [0, 4, 2, 6, 1, 5, 3, 7]  # Windows counts blue first; and a space's ink is nobody's business
                seen = [[(c[0] != " " and c[1], c[2]) for c in r[:32]] for r in x["rows"][:2] + x["rows"][3:7]]
                real_ones = [[(c[0] != " " and str(order[c[1] & 7]), str(order[c[1] >> 4 & 7])) for c in r[:32]] for r in y["rows"][:2] + y["rows"][3:7]]
                found.append((seen == real_ones, "and in the same colours", (seen[1][:8], real_ones[1][:8])))
        return found
    with ThreadPoolExecutor(3) as pool:
        for found in pool.map(both, cases):
            for ok, what, seen in found:
                p.lines.append((ok, what, str(seen)))


PARTS = {"windows": (windows_ones, 7731, {}), "window": (own_window, 7733, {}), "flood": (flood, 7734, {}), "children": (children, 7735, {}),
         "logs": (the_logs, 7738, {}), "newer": (newer, 7736, {}), "alike": (alike, 7737, {"up": False})}
if LINUX:
    PARTS["linux"] = (linux_ones, 7732, {})


def run(name):
    what, port, how = PARTS[name]
    p, began = None, time.monotonic()
    try:
        p = Part("programs-" + name, port, **how)
        what(p)
        p.lines.append((True, "(it took %.0f s)" % (time.monotonic() - began), ""))
        return p.lines
    except Exception as e:  # noqa: BLE001
        return (p.lines if p else []) + [(False, "%s went through" % name, "%s: %s" % (type(e).__name__, e))]
    finally:
        if p:
            p.end()


LIMIT = 75  # seconds for a part, and then it is red and what it started is ended


def main():
    names = sys.argv[1:] or list(PARTS)
    check = trial.Check()
    if len(names) == 1 and names[0].startswith("="):  # one part, by itself: what it found, for the one below
        print(json.dumps(run(names[0][1:])))
        return 0
    if not LINUX:
        print("(WSL has no htop, vim and less here: what is Linux's is not tried)")

    def apart_from_others(name):
        # In a process of its own, so that one that hangs is ended and holds up nobody.
        p = subprocess.Popen([sys.executable, "-B", os.path.abspath(__file__), "=" + name], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, encoding="utf-8")
        try:
            out, err = p.communicate(timeout=LIMIT)
            return json.loads(out.strip().splitlines()[-1]) if out.strip() else [(False, "%s ran" % name, err[-600:])]
        except subprocess.TimeoutExpired:
            subprocess.run(["taskkill", "/F", "/T", "/PID", str(p.pid)], capture_output=True)
            return [(False, "%s was done within %d s" % (name, LIMIT), "")]
    with ThreadPoolExecutor(4) as pool:
        for name, found in zip(names, pool.map(apart_from_others, names)):
            print("-- " + name, flush=True)
            for ok, what, seen in found:
                check.that(what, ok, seen)
    return check.done()


if __name__ == "__main__":
    sys.exit(main())
