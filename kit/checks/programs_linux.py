"""programs_linux: text programs in the terminal's tabs and in windows of their own, on Linux: what programs.py is on Windows.
Each part has a session, a data folder and a display that no screen shows (apart_linux.py).

    python3 kit/checks/programs_linux.py [--on x11|wayland] [<part> ...]

`alike` runs programs in `tmux` too, and compares the screens cell by cell. It wants htop, vim, less, nano and tmux.
"""
import json
import os
import shutil
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import apart_linux as apart  # noqa: E402
import trial  # noqa: E402
from apart_linux import C, CTRL, END, ENTER, ESCAPE, SHIFT, TAB, V, W  # noqa: E402
from terminal import PROGRAM, Part  # noqa: E402
from trial import REPO, system, until  # noqa: E402

TRY = os.path.join(REPO, "build", "terminal", "try-program")


def with_words(words):
    """The processes, but for this one, whose command line has this in it."""
    out = []
    for n in os.listdir("/proc"):
        if n.isdigit() and int(n) != os.getpid():
            try:
                with open("/proc/%s/cmdline" % n, "rb") as f:
                    line = f.read().replace(b"\0", b" ").decode("utf-8", "replace")
                with open("/proc/%s/stat" % n) as f:
                    ended = f.read().rpartition(")")[2].split()[0] in "ZX"
            except OSError:
                continue
            if words in line and not ended:
                out.append(int(n))
    return out


def memory(pid):
    with open("/proc/%d/status" % pid) as f:
        return next(int(line.split()[1]) // 1024 for line in f if line.startswith("VmRSS"))


def screen(t):
    return t.shows().get("screen", "")


def front(t, words, seconds=8):
    return t.until(lambda: words in screen(t), seconds)


def run(t, command, shows=None):
    t.type("run " + command)
    t.until(lambda: t.row().startswith("runs in a tab: "))
    t.key(ENTER)
    return front(t, shows) if shows else t.until(lambda: t.shows().get("front"))


def to_you(t):
    t.key(TAB, CTRL)
    return t.until(lambda: not t.shows().get("front"))


def do(t, keys):
    for k in keys:
        t.letters(k[1:]) if k.startswith("=") else t.key(*k.split("+")[::-1]) if "+" in k else t.key(k)
        time.sleep(0.12)


def in_tab(p, command, shows, use, then, end):
    """One program in a tab: it comes to the front, is used, and ends by its own keys. `=` before what is typed."""
    t, name = p.t, command.split()[0]
    p.that("%s comes up in a tab" % name, run(t, command, shows), t.shows())
    do(t, use)
    p.that("%s is used there" % name, then is None or front(t, then), screen(t)[-600:])
    do(t, end)
    p.that("%s ends by its own key" % name, t.until(lambda: "(ended)" in t.shows().get("tabs", "") or not t.shows().get("front")), t.shows().get("tabs"))
    if t.shows().get("front"):
        t.key(ENTER)
    p.that("and You are in front again", t.until(lambda: not t.shows().get("front") and "ended with 0" in t.said()), t.said()[-200:])


def programs(p):
    t = p.begin()
    in_tab(p, "bash --norc", "$", ["=echo caf\u00e9 \u65e5\u672c \U0001f600", ENTER], "\ncaf\u00e9 \u65e5\u672c \U0001f600", ["=exit", ENTER])
    in_tab(p, "htop", "PID USER", ["=/", "=zz-nothing", ESCAPE], "F10Quit", ["=q"])
    in_tab(p, "vim -u NONE -N", "~", ["=ihello there", ENTER, "=hello again", ESCAPE, "=0", CTRL + "+v", "=kex", ESCAPE], " there\n again", ["=:q!", ENTER])
    in_tab(p, "less /etc/services", "Network services", ["=/telnet", ENTER], "telnet", ["=q"])
    in_tab(p, "nano -I", "GNU nano", ["=some words"], "some words", [CTRL + "+x", "=n"])
    p.that("what only says something is said as an answer, and no tab is left", t.enter("run sh -c 'echo just this'", "\njust this") or "just this" in t.said().split("runs in a tab")[-1], t.said()[-200:])
    p.that("none is", t.until(lambda: not t.shows()["tabs"]), t.shows()["tabs"])
    for line, says in (("run no-such-thing --at all", "no program called 'no-such-thing'"), ("run ls | wc -l", "`|` is for a shell to do"), ("run /etc/passwd", "may not be run")):
        t.type(line)
        p.that("`%s` is said to be nothing that runs, before Enter" % line, t.until(lambda: says in t.row()), t.row())
        t.clear()
    for mark in "ab":
        run(t, "sh -c 'echo this is %s; cat'" % mark, "this is " + mark)
        to_you(t)
    seen = []
    for with_ in ((), (), (), (SHIFT,), (SHIFT,), (SHIFT,)):
        t.key(TAB, CTRL, *with_)
        time.sleep(0.2)
        seen.append(screen(t).strip()[-1:])
    p.that("Ctrl+Tab goes round the tabs and You, and with Shift the other way", seen == ["a", "b", "", "b", "a", ""], seen)
    for _ in range(2):
        t.key(TAB, CTRL)
        t.until(lambda: t.shows().get("front"))
        t.key(W, CTRL, SHIFT)
        t.until(lambda: not t.shows().get("front"))
    p.that("Ctrl+Shift+W ends one, and all of it", not t.shows()["tabs"] and until(lambda: not with_words("echo this is"), 5), (t.shows()["tabs"], with_words("echo this is")))


ASKS = r"""
import os, select, sys, termios, tty
old = termios.tcgetattr(0)
tty.setraw(0)
w = lambda s: os.write(1, s.encode())
def heard(wait=0.6):
    got = b""
    while select.select([0], [], [], wait)[0]:
        got += os.read(0, 4096)
    return got
w("\x1b]0;evil title\nrm -rf\x07\x1b]2;evil\x1b\\")
w("\x1b[6n\x1b[5n\x1b[c\x1b[>c\x1b[?6n")
answers = heard()
for ask in ("\x1b[21t", "\x1b[20t", "\x1b[>q", "\x1b]10;?\x07", "\x1b]4;1;?\x07", "\x1b]52;c;?\x07", "\x1b]52;c;ZXZpbA==\x07", "\x1bP$qm\x1b\\", "\x1bP+q544e\x1b\\", "\x1b[?u", "\x1b[?2004$p", "\x05", "\x1b]50;?\x07", "\x1b[14t", "\x1b[18t", "\x1bZ"):
    w(ask)
rest = heard()
w("\x1b[2004;1000;1006l\x1b[H\x1b[2J")
w("ANSWERS " + repr(answers) + "\r\n")
w("REST " + repr(rest) + "\r\n")
w("ready\r\n")
pasted = b""
while b"END" not in pasted:
    pasted += os.read(0, 4096)
w("PLAIN " + repr(pasted) + "\r\n")
w("\x1b[?2004hmarked\r\n")
pasted = b""
while not pasted.endswith(b"~") or b"END" not in pasted:
    pasted += os.read(0, 4096)
w("MARKED " + repr(pasted) + "\r\n")
w("\x1b[?2004l\x1b[?1002h\x1b[?1006hmouse\r\n")
got = b""
while got.count(b"M") + got.count(b"m") < 2:
    got += os.read(0, 4096)
w("\x1b[?1002l\x1b[?1006lMOUSE " + repr(got) + "\r\n")
w("keys\r\n")
got = b""
while b"q" not in got:
    got += os.read(0, 4096)
w("KEYS " + repr(got) + "\r\n")
os.read(0, 1)
"""


def steers(p):
    """What a program writes steers nothing but its tab, and none of it comes back as if it had been typed. A paste is what
    was copied, marked where the program asks for that."""
    t = p.begin()
    script = os.path.join(p.data, "asks.py")
    with open(script, "w") as f:
        f.write(ASKS)
    t.copy("what the person copied")
    top = t.shows()["standing"]
    p.that("the program that asks is up", run(t, "python3 %s" % script, "ready"), t.shows())
    s = screen(t)
    p.that("it is answered where the cursor is and what this is, and with nothing of its own", "ANSWERS b'\\x1b[" in s and s.count("ANSWERS b'\\x1b[3;1R\\x1b[0n\\x1b[?62;22c\\x1b[>0;10;1c\\x1b[?3;1R'") + s.count("ANSWERS b'\\x1b[1;1R\\x1b[0n\\x1b[?62;22c\\x1b[>0;10;1c\\x1b[?1;1R'") == 1, s)
    p.that("what would come back to it as typed is not answered at all", "REST b''" in s and "evil" not in s, s)
    p.that("nor has it reached the clipboard, the window's name or the row on top", t.pasted() == "what the person copied" and t.window() and t.shows()["standing"] == top and "evil" not in t.shows()["tabs"],
           (t.pasted(), t.shows()["tabs"]))
    t.copy("one\ntwo\x1b[201~three\x03\n caf\u00e9\tEND")
    t.key(V, CTRL, SHIFT)
    p.that("what is pasted is words: a line's end is Enter, and nothing in it is another key", front(t, "PLAIN b'one\\rtwo[201~three\\r caf\\xc3\\xa9\\tEND'"), screen(t))
    front(t, "marked")
    t.key(V, CTRL, SHIFT)
    p.that("where the program asks for it the paste is marked, and cannot end its mark itself", front(t, "MARKED b'\\x1b[200~one\\rtwo[201~three\\r caf\\xc3\\xa9\\tEND\\x1b[201~'"), screen(t))
    front(t, "mouse")
    x, y, wide, tall = t.window()[3]
    t.d.click("^WeaverOS$" if t.desktop.kind == "x11" else "WeaverOS", 200, 100)
    p.that("a click is told to a program that asks for the mouse", front(t, "MOUSE b'\\x1b[<0;"), screen(t))
    front(t, "keys")
    do(t, [CTRL + "+v", CTRL + "+c", "Up", "F1", "alt+e", "=q"])
    p.that("Ctrl+V, Ctrl+C, an arrow, F1 and Alt with a letter are its keys", front(t, "KEYS b'\\x16\\x03\\x1b[A\\x1bOP\\x1beq'"), screen(t))
    t.key(W, CTRL, SHIFT)
    t.until(lambda: not t.shows().get("front"))
    if t.desktop.kind == "x11":  # another keyboard, by its keys' numbers: AltGr with Q and with E, a dead ' and e, and Alt with q
        t.d.ask("setxkbmap", "-layout", "de")
        run(t, "sh -c 'stty raw -echo; echo keys; od -An -tx1 -v -w10 -N 10'", "keys")
        for hold, code in ((108, 24), (108, 26), (0, 21), (0, 26), (64, 24)):
            t.d.ask("xdotool", *(["keydown", str(hold)] if hold else ["mousemove_relative", "0", "0"]))
            time.sleep(0.05)
            t.d.ask("xdotool", "key", str(code))
            t.d.ask("xdotool", *(["keyup", str(hold)] if hold else ["mousemove_relative", "0", "0"]))
            time.sleep(0.05)
        t.letters("xx")
        p.that("a German keyboard writes @, \u20ac and \u00e9, and Alt with a letter is one", front(t, "40 e2 82 ac c3 a9 1b 71 78 78"), screen(t))
        t.key(W, CTRL, SHIFT)
        t.d.ask("setxkbmap", "-layout", "us")
        t.until(lambda: not t.shows().get("front"))
    else:
        p.that("the screen may go dark while it is open", not t.window()[0]["idle_inhibitors"]["application"] == "enabled" and not t.window()[0]["inhibit_idle"], t.window()[0]["idle_inhibitors"])

    # ---- lines that come faster than a step ----
    for word in ("status", "who", "status"):
        t.enter(word)  # what each comes to is asked of the session once, and until it is known no Enter does it
    t.enter("clear", "nothing says this", 0.3)
    t.burst("status\nwho\nstatus\n")
    p.that("three lines typed in no time are three lines, and each is done", t.until(lambda: t.said().count("joshua: status\n") == 2 and t.said().count("joshua: who\n") == 1) and
           "letter" not in t.said(), (t.said()[-300:], t.shows()["line"]))
    t.clear()
    run(t, "sh -c 'echo reads; cat > %s/typed.txt'" % p.data, "reads")
    many = "".join("line %d of what is typed\n" % i for i in range(30))
    t.burst(many)
    typed = lambda: open(os.path.join(p.data, "typed.txt")).read()  # noqa: E731
    p.that("and in a tab every letter of thirty comes where it was typed", t.until(lambda: typed() == many), typed()[-200:])
    t.key(W, CTRL, SHIFT)
    t.until(lambda: not t.shows().get("front"))

    # ---- words that are chosen, and what went off the top ----
    run(t, "sh -c 'seq -f \"line %04.0f of many\" 1 300; echo the end; cat'", "the end")
    rows = screen(t).split("\n")
    n = next(i for i, row in enumerate(rows) if row == "line 0300 of many")
    tall, wide = t.cell()
    name = "^WeaverOS$" if t.desktop.kind == "x11" else "WeaverOS"
    t.drag(name, 8 + wide * 5.5, 34 + tall * (n + 0.5), 8 + wide * 8.5, 34 + tall * (n + 0.5))
    p.that("what is chosen with the mouse is there for the middle button of others", t.until(lambda: t.picked() == "0300"), t.picked())
    t.key(C, CTRL, SHIFT)
    p.that("and is copied by Ctrl+Shift+C", t.until(lambda: t.pasted() == "0300"), t.pasted())
    t.middle(name, 300, 100)
    p.that("the middle button puts it in", front(t, "\n0300"), screen(t))
    t.key("Prior", SHIFT)
    p.that("Shift+PageUp goes back through what it wrote", t.until(lambda: t.shows().get("up", 0) > 5), t.shows().get("up"))
    if t.desktop.kind == "x11":
        up = t.shows()["up"]
        t.d.click(name, 300, 100, button=4)
        p.that("and so does the wheel", t.until(lambda: t.shows().get("up") == up + 3), (up, t.shows().get("up")))
    t.letters("x")
    p.that("and what is typed comes back to its end", t.until(lambda: t.shows().get("up") == 0), t.shows().get("up"))
    t.key(W, CTRL, SHIFT)


def own_window(p):
    """`open`: a window of its own, in another process that is there when the terminal is not."""
    t = p.begin()
    word = "own%d" % os.getpid()
    t.enter("open sh -c 'echo %s; cat'" % word, "opens in a window of its own")
    title = "WeaverOS: sh -c 'echo %s; cat'" % word
    found = lambda: t.d.window(title)  # noqa: E731
    p.that("`open` brings up a window called by its command", t.until(found, 10), found())
    p.that("and puts the terminal away", t.until(lambda: not t.shown()), t.window())
    t.again("--silent")
    t.until(t.shown), time.sleep(0.6)
    t.enter("quit", "nothing says this", 0.1)
    p.that("it is there when the terminal has gone", t.until(lambda: not t.running()) and bool(found()) and with_words("cat"), (t.running(), found()))
    for pid in with_words("--run sh -c 'echo %s" % word):
        os.kill(pid, 9)
    p.that("and what it ran goes with it, however it goes", until(lambda: not with_words(word), 6), with_words(word))
    w = apart.Seat(PROGRAM, p.data, p.home, p.desktop, "w", more=["--run", "bash", "--norc"])
    w.start_program()
    p.that("bash runs in a window of its own", w.until(lambda: "$" in screen(w)), w.shows())
    size = len(screen(w).splitlines())
    do(w, ["=echo in a window", ENTER])
    p.that("and is used there", w.until(lambda: "\nin a window" in screen(w)), screen(w))
    w.resize(700, 300)
    p.that("it is told when its window is another size", w.until(lambda: 0 < len(screen(w).splitlines()) < size), (size, len(screen(w).splitlines())))
    do(w, ["=stty size", ENTER])
    p.that("as the program sees it too", w.until(lambda: any(row == "%d %s" % (len(screen(w).splitlines()), row.split()[-1]) for row in screen(w).splitlines() if row[:1].isdigit())), screen(w))
    do(w, ["=exit", ENTER])
    w.until(lambda: w.shows().get("ended", -1) == 0)
    w.key(ENTER)
    p.that("it ends, and its window with Enter", w.until(lambda: not w.running()), w.window())
    w.end()


def flood(p):
    t = p.begin()
    p.that("a program that floods comes to the front", run(t, "yes a flood that never ends and never slows", "a flood that never ends"), t.shows().get("tabs"))
    time.sleep(1.5)
    before = memory(t.pid)
    p.that("Ctrl+Tab leaves it", to_you(t), t.shows().get("front"))
    began = time.monotonic()
    p.that("and the line answers under it", t.enter("status", "guests connected: joshua", 5), t.said()[-200:])
    p.that("at once", time.monotonic() - began < 4, "%.1f s" % (time.monotonic() - began))
    time.sleep(3)
    after = memory(t.pid)
    p.that("it takes no more memory as it goes on", after < 500 and after - before < 60, "%d MB, then %d MB" % (before, after))
    t.key(TAB, CTRL)
    p.that("Ctrl+Tab comes back to it", t.until(lambda: t.shows().get("front") == "yes"), t.shows().get("front"))
    t.key(W, CTRL, SHIFT)
    p.that("Ctrl+Shift+W ends it", t.until(lambda: not t.shows().get("tabs") and "ended with its tab" in t.said()), t.shows().get("tabs"))
    p.that("whole", until(lambda: not with_words("a flood that never ends and never"), 8), with_words("a flood that never ends and never"))


def children(p):
    """What a program starts is its tab's too, whatever becomes of the terminal; and a tab goes on without the session."""
    t = p.begin()
    word = "child-of-" + os.path.basename(p.data)
    script = os.path.join(p.data, "parent.sh")
    with open(script, "w") as f:
        f.write("#!/bin/sh\nsetsid sh -c 'trap \"\" HUP; : %s; sleep 600' &\nn=0\nwhile :; do n=$((n+1)); echo beat $n; sleep 0.3; done\n" % word)
    os.chmod(script, 0o755)
    p.that("a program with a child runs", run(t, script, "beat 3") and until(lambda: with_words(word), 5), screen(t)[-100:])
    p.s.stop()
    p.s.start()
    p.that("a tab goes on while the session is put down and comes back", front(t, "beat 25", 14) and t.until(t.let_in), t.shows().get("standing"))
    to_you(t)
    p.that("`quit` names what still runs, and ends nothing", t.enter("quit", "would end with the terminal: parent.sh") and t.running(), t.said()[-200:])
    t.close_window()
    time.sleep(0.4)
    p.that("closing the window puts it away, and ends nothing", t.until(lambda: not t.shown()) and t.running() and with_words(word), (t.shown(), t.running()))
    t.hotkey()
    p.that("`weaveros --show` brings it up again", t.until(t.shown), t.window())
    t.until(lambda: False, 0.5)
    t.hotkey()
    p.that("and puts it away when it is in front", t.until(lambda: not t.shown()), t.window())
    t.again("--silent")
    t.until(t.shown), time.sleep(0.6)
    t.enter("quit now", "nothing says this", 0.1)
    p.that("`quit now` ends the terminal", t.until(lambda: not t.running(), 8), t.running())
    p.that("the program, and its child", until(lambda: not with_words(word), 6), with_words(word))
    for how, name in ((9, "one that is killed"), (15, "one that is asked to end")):
        t.start()
        t.until(t.let_in)
        up = run(t, script, "beat 3") and until(lambda: with_words(word), 5)
        os.kill(t.pid, how)
        p.that("%s takes them with it too" % name, up and t.until(lambda: not t.running(), 6) and until(lambda: not with_words(word), 6), (up, t.running(), with_words(word)))


def anew(p):
    """`start`, `restart` and `stop`, a terminal that takes this one's place, and one that was built while it runs."""
    built = os.path.join(p.data, "built")
    shutil.copytree(os.path.dirname(PROGRAM), os.path.join(built, "weaveros"), ignore=shutil.ignore_patterns("licences"))
    shutil.copy(os.path.join(REPO, "build", "where-Release.json"), built)
    os.symlink(os.path.join(REPO, "build", "session"), os.path.join(built, "session"))
    ours = p.t.program = os.path.join(built, "weaveros", "weaveros")

    def put(what):
        """As a linker does it: another file by the same name, under a program that runs."""
        shutil.copy(what, ours + ".new")
        os.replace(ours + ".new", ours)
    t = p.t.start()
    try:
        p.that("with no session up it says so, and `start` starts one", t.until(lambda: "No session is up here" in t.said()) and t.enter("start", "start: done", 30) and t.until(t.let_in, 15), t.said()[-400:])
        up = lambda: json.loads(p.s.read("door.json")).get("pid")  # noqa: E731
        session, pid = up(), t.pid
        run(t, "sh -c 'echo in a tab; cat'", "in a tab")
        to_you(t)
        p.that("`restart` names what runs in a tab, and ends nothing", t.enter("restart", "would end with the terminal: sh") and up() == session and t.running(), t.said()[-300:])
        t.enter("restart now", "began")
        t.type("half a line")
        p.that("`restart now` begins both anew, and the one before ends", t.became_another() and t.pid != pid and t.until(t.let_in, 20) and up() != session, (t.said()[-300:], t.pid, pid))
        p.that("what was on it is on it still, the line too, and no tab", t.shows()["line"] == "half a line" and "in a tab" in t.said() and not t.shows()["tabs"], t.shows())
        t.clear()
        p.that("and a second start shows this one", t.again("--silent") == 0 and t.shown() and t.running(), t.shown())
        time.sleep(1.2)  # another second, as files count them
        put(PROGRAM)
        p.that("a newer terminal is told of, and this one goes on", t.until(lambda: "A newer terminal is built" in t.said()) and t.enter("status", "guests connected"), t.said()[-300:])
        pid = t.pid
        t.enter("restart", "began")
        p.that("`restart` opens it in this one's place", t.became_another() and t.pid != pid and "deleted" not in os.readlink("/proc/%d/exe" % t.pid), t.said()[-300:])
        t.until(t.let_in, 20)
        with open(ours + ".bad", "w") as f:
            f.write("#!/bin/sh\nexit 3\n")
        os.chmod(ours + ".bad", 0o755)
        t.enter("restart", "began")
        time.sleep(0.3)  # what does it runs by now, and is this same program
        put(ours + ".bad")
        p.that("one that does not open is said, and this one goes on", t.until(lambda: "did not open: it ended with 3" in t.said(), 40) and t.running() and t.enter("status", "guests connected"), t.said()[-400:])
        put(PROGRAM)
        p.that("`stop` ends the session", t.enter("stop", "stop: done", 20), t.said()[-300:])
    finally:
        env = dict(os.environ, WEAVEROS_DATA=p.data, WEAVEROS_HOME=p.home)
        subprocess.run([sys.executable, "-B", os.path.join(REPO, "weaveros.py"), "stop"], env=env, capture_output=True, timeout=60)


def alike(p):
    """The same program in ours and in tmux: every letter in the same cell, and the cursor too."""
    text = os.path.join(p.data, "text.txt")
    with open(text, "w", encoding="utf-8") as f:
        f.write("".join("%03d  some words, tabs\tand\tmore, caf\u00e9 \u65e5\u672c %s\n" % (i, "x" * (i % 60)) for i in range(120)))
    colours = os.path.join(p.data, "colours.sh")
    with open(colours, "w") as f:
        f.write("for b in 0 1 2 3 4 5 6 7; do for f in 0 1 2 3 4 5 6 7; do printf '\\033[3%d;4%dm %d%d ' $f $b $f $b; done; printf '\\033[m\\n'; done\n"
                "printf '\\033[7mswapped\\033[m \\033[1;31mbold red\\033[m\\n\\033[3;40Hthere\\033[8;1H\\033[2Kgone\\033[10;5Hend'; sleep 4\n")
    cases = [("bash", "80x24", ["1.0", "!", "=printf '%s\\n' one two three | column", ENTER, "0.6", "!", CTRL + "+l", "0.4", "!"], "env 'PS1=> ' bash --norc --noprofile"),
             ("vim", "90x24", ["1.5", "!", "=Gixyz", ESCAPE, "0.6", "!", "=gg3dd", "=:sp", ENTER, "0.6", "!"], "vim -n -u NONE " + text),
             ("less", "76x22", ["1.2", "!", "=/077", ENTER, "0.6", "!", "= ", "0.4", "!"], "less " + text),
             ("nano", "90x24", ["1.2", "!", "=words", CTRL + "+k", "0.5", "!"], "nano -I " + text),
             ("man", "80x24", ["2.0", "!", "= ", "0.6", "!"], "man ls"),
             ("colours", "80x20", ["1.2", "!"], "sh " + colours)]
    if shutil.which("mc"):
        cases.append(("mc", "100x30", ["2.5", "!", "F1", "1.0", "!"], "mc -u -d /usr /etc"))
    as_bytes = {ENTER: "\\r", ESCAPE: "\\x1b", CTRL + "+l": "\\x0c", CTRL + "+k": "\\x0b", "F1": "\\x1bOP"}
    as_tmux = {ENTER: "Enter", ESCAPE: "Escape", CTRL + "+l": "C-l", CTRL + "+k": "C-k", "F1": "F1"}

    def both(case):
        name, size, steps, command = case
        ours = os.path.join(p.data, "%s.json" % name)
        words = ",".join("!" if s == "!" else "=" + s[1:].replace("\\", "\\x5c").replace(",", "\\x2c") if s.startswith("=") else "=" + as_bytes[s] if s in as_bytes else str(int(float(s) * 1000)) for s in steps)
        env = dict(os.environ, LANG="C.UTF-8", HISTFILE="/dev/null")
        env.pop("LESS", None)
        r = subprocess.run([TRY, size, ours, words, command], cwd=p.data, env=env, capture_output=True, text=True, timeout=60)
        if r.returncode:
            return [(False, "%s ran in ours" % name, r.stderr)]
        with open(ours, encoding="utf-8") as f:
            a = json.load(f)["shots"]
        tmux = ["tmux", "-L", "check-%d-%s" % (os.getpid(), name), "-f", "/dev/null"]
        columns, rows = size.split("x")
        subprocess.run(tmux + ["new-session", "-d", "-x", columns, "-y", rows, ";", "set", "-g", "status", "off", ";", "set", "-g", "default-terminal", "xterm-256color", ";", "set", "-s", "escape-time", "0",
                               ";", "new-window", "exec " + command, ";", "kill-window", "-t", ":0"], env=env, cwd=p.data, capture_output=True)
        b = []
        try:
            for s in steps:
                if s == "!":
                    letters = subprocess.run(tmux + ["capture-pane", "-p"], capture_output=True, text=True).stdout.split("\n")[:int(rows)]
                    at = subprocess.run(tmux + ["display-message", "-p", "#{cursor_x} #{cursor_y}"], capture_output=True, text=True).stdout.split()
                    b.append(([line.expandtabs(8).rstrip() for line in letters], [int(n) for n in at]))
                elif s.startswith("="):
                    subprocess.run(tmux + ["send-keys", "-l", s[1:]])
                elif s in as_tmux:
                    subprocess.run(tmux + ["send-keys", as_tmux[s]])
                else:
                    time.sleep(float(s))
        finally:
            subprocess.run(tmux + ["kill-server"], capture_output=True)
        found = []
        for n, (x, (letters, at)) in enumerate(zip(a, b)):
            mine = ["".join(c[0] or "" for c in r).rstrip() for r in x["rows"]]
            differ = [(i, one, other) for i, (one, other) in enumerate(zip(mine, letters)) if one != other]
            found.append((not differ and any(mine), "%s, screen %d: every letter stands where tmux has it" % (name, n + 1), differ[:3] or mine[:3]))
            found.append(([x["x"], x["y"]] == at, "%s, screen %d: and so does the cursor" % (name, n + 1), ([x["x"], x["y"]], at)))
        return found
    with ThreadPoolExecutor(4) as pool:
        for found in pool.map(both, cases):
            for ok, what, seen in found:
                p.lines.append((ok, what, str(seen)))


def double(p):
    """At double size, which X11 and Wayland say each in its own way."""
    d = apart.Desktop("double", scale=2, size="2560x1600")
    t = apart.Seat(PROGRAM, p.data, p.home, d, "double")
    w = apart.Seat(PROGRAM, p.data, p.home, d, "own", more=["--run", "sh -c 'stty size; cat'"])
    points = 2 if d.kind == "x11" else 1  # X11 counts pixels, and Wayland its own points, two pixels each
    try:
        t.start()
        t.until(t.let_in)
        run(t, "sh -c 'stty size; cat'")
        t.until(lambda: screen(t).strip())
        tall, wide = t.shows()["cell"]
        rows, columns = map(int, screen(t).split()[:2])
        x, y, across, down = t.window()[3]
        p.that("letters are as large as they are elsewhere", 18 * points <= tall <= 20 * points and 9 * points <= wide <= 10.5 * points, (tall, wide))
        p.that("and the program is told how many fit", abs(columns * wide - across) < 40 * points and rows * tall < down, (rows, columns, t.window()[3]))
        w.start_program()
        w.until(lambda: screen(w).strip())
        rows, columns = map(int, screen(w).split()[:2])
        p.that("a window of its own has as much room as at usual size", 95 <= columns <= 108 and 28 <= rows <= 34, (rows, columns))
    finally:
        w.end()
        t.end()
        d.close()


def the_logs(p):
    import programs as windows  # the part is the same there
    windows.the_logs(p)


PARTS = {"programs": (programs, 7731, {}), "steers": (steers, 7732, {}), "window": (own_window, 7733, {}), "flood": (flood, 7734, {}), "children": (children, 7735, {}),
         "alike": (alike, 7737, {"up": False}), "logs": (the_logs, 7738, {}), "anew": (anew, 7739, {"up": False}), "double": (double, 7736, {})}


def one(name):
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


def main():
    names = sys.argv[1:]
    if "--on" in names:
        at = names.index("--on")
        os.environ["WEAVEROS_CHECK_ON"] = names[at + 1]
        del names[at:at + 2]
    check = trial.Check()
    names = names or list(PARTS)
    with ThreadPoolExecutor(3) as pool:
        for name, found in zip(names, pool.map(one, names)):
            print("-- " + name, flush=True)
            for ok, what, seen in found:
                check.that(what, ok, seen)
    return check.done()


if __name__ == "__main__":
    if system.WINDOWS:
        sys.exit("programs_linux: this is Linux' own; Windows has programs.py")
    sys.exit(main())
