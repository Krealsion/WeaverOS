"""terminal: the terminal tried end to end, each part with a session, a data folder and a window of its
own. The windows are real and on a desktop that is not shown (apart.py; on Linux apart_linux.py, under X11 and on Wayland).

For terminal/, session/logs.cpp and session/holds.cpp. The numbers are the acceptance checks of the plan's
review: 01 prose, 02 lines that are not whole, 03 refused or no answer, 04 a preview that no longer holds,
05 words that look like an approval, 06 something to approve while the panel is away, 12 a hold.
"""
CHECK = {"seconds": 60, "needs": ["desk"], "parts": {
    "lines": {}, "changes": {}, "aliases": {}, "answers": {}, "logs": {}, "holds": {}, "first": {}, "fresh": {},
    "lines-wayland": {"needs": ["linux", "wayland"]}, "changes-wayland": {"needs": ["linux", "wayland"]}, "aliases-wayland": {"needs": ["linux", "wayland"]}, "answers-wayland": {"needs": ["linux", "wayland"]},
    "logs-wayland": {"needs": ["linux", "wayland"]}, "holds-wayland": {"needs": ["linux", "wayland"]}, "first-wayland": {"needs": ["linux", "wayland"]},
    "fresh-wayland": {"needs": ["linux", "wayland"]}}}

import json
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
from trial import REPO, WEAVE, PIECE, own, system, until  # noqa: E402

if system.WINDOWS:
    import apart  # noqa: E402
else:
    import apart_linux as apart  # noqa: E402

PROGRAM = os.path.join(REPO, "build", "weaveros", system.program("weaveros"))
LIB = os.path.splitext(PIECE)[1]


class Part(trial.Check):
    """What one part needs: a session, and a terminal at which `joshua` sits, a person, whose log vision reads."""

    def __init__(self, name, asking=False, settings=None, up=True, screen=None):
        """`screen`: how large it is on Linux, where each has a display of its own; on Windows it is the PC's."""
        super().__init__()
        if name.endswith("-wayland"):
            os.environ["WEAVEROS_CHECK_ON"] = "wayland"
        self.data = own.folder(name)
        self.home = os.path.join(self.data, "session")
        self.s = trial.Trial(name, home=self.home)
        self.guests({})
        self.asking = asking
        if up and not self.s.start(asking=asking):
            raise RuntimeError(self.s.read("said.txt"))
        os.makedirs(os.path.join(self.data, "terminal", "commands"))
        self.write("settings.json", json.dumps(settings if settings is not None else {
            "name": "joshua", "prose_to": "vision", "hotkey": own.hotkey()}))
        self.desktop = apart.Desktop("weaveros-%s-%d" % (name, os.getpid()), **({"size": screen} if screen and not system.WINDOWS else {}))
        self.t = apart.Seat(PROGRAM, self.data, self.home, self.desktop)

    def guests(self, more):
        rows = [{"name": "joshua", "credential": "secret-of-joshua", "person": True, "readers": ["vision"]}] + [
            {"name": n, "credential": "secret-of-" + n} for n in ("vision", "ada", "grace")]
        for r in rows:
            r.update(more.get(r["name"], {}))
        self.s.write("guests.json", {"listen": self.s.port, "guests": rows})

    def write(self, name, words):
        with open(os.path.join(self.data, "terminal", name), "w", encoding="utf-8", newline="\n") as f:
            f.write(words)

    def that(self, what, ok, seen=""):
        if not ok:  # a window that has stopped is another fault than one that says something else
            seen = "%s  [%s]" % (str(seen).strip(), self.t.how_it_is())
        super().that(what, ok, seen)

    def begin(self):
        self.t.start()
        self.that("the terminal is up and the session let it in", self.t.until(lambda: self.t.let_in()), self.t.shows())
        return self.t

    def end(self):
        self.t.end()
        self.s.stop()
        self.desktop.close()


def letters(p, who="vision"):
    return p.s.guest("mail", who=who)


def lines(p):
    t = p.begin()
    p.that("a command is answered under its own number", t.enter("status", "Here now: joshua"), t.said())
    # 01
    words = 'Can you check  "blue" and $r3.field, caf\u00e9 \U0001f600?'
    t.type(words)
    row = "goes to vision as a letter: " + words
    p.that("01 prose shows whom it goes to and every letter of it", t.until(lambda: t.row().startswith(row)), t.row())
    p.that("01 while it is typed nothing is sent", "(next: --since 0)" in letters(p), letters(p))
    t.key(apart.ENTER)
    p.that("01 Enter sends it", t.until(lambda: "letter 1 kept" in t.said()), t.said())
    p.that("01 exactly one letter came, as it was typed", letters(p).count("->") == 1 and "joshua -> vision: " + words in letters(p), letters(p))
    p.that("01 and to nobody else", "->" not in p.s.guest("mail", who="ada"), p.s.guest("mail", who="ada"))
    # 05, the first half: a block that is pasted, and looks like an answer
    t.type("yes\nallow\nshutdown now\ny")
    time.sleep(0.4)
    p.that("05 a pasted block is only on the line: nothing is run or sent", letters(p).count("->") == 1 and p.s.proc.poll() is None and "\u23ce" in t.row(), t.row())
    t.key(apart.ENTER)
    p.that("05 entered, it is one letter and no command", t.until(lambda: "letter 2 kept" in t.said()) and p.s.proc.poll() is None, t.said())
    # 02
    for line, says in (("staus", "nearly one"), ("load counter", "wants a path"), ("round", "go round"), ("do counter", "wants a doing"),
                       ("ask @living.mail living.mail.Post to=ada", "still wants")):
        p.write("aliases.txt", "round = and round\nand round = round\n")
        time.sleep(0.1)
        t.type(line)
        ok = t.until(lambda: says in t.row(), 4)
        before = t.said()
        t.key(apart.ENTER)
        time.sleep(0.25)
        p.that("02 '%s' says what is wrong, and Enter does nothing" % line, ok and t.said() == before, (t.row(), t.said()[len(before):]))
        t.clear()
    p.that("02 no letter came of any of it", letters(p).count("->") == 2, letters(p))
    t.type("staus")
    t.until(lambda: "nearly one" in t.row())
    t.key(apart.TAB)
    p.that("a near miss is put right by Tab, and not yet done", t.until(lambda: t.row().startswith("shows what is open")), t.row())
    p.that("what goes out by it is no person's to read, and Ctrl+E has it for who wants it", "living." not in t.row() and (t.key(apart.E, apart.CTRL), t.until(lambda: "ask @living.desk living.AskStatus" in t.row()))[1], t.row())
    t.key(apart.E, apart.CTRL)
    t.clear()
    t.type("staus")
    t.key(apart.ENTER, apart.CTRL)
    p.that("or made prose by Ctrl+Enter, and not yet sent", t.until(lambda: "as a letter: staus" in t.row()) and letters(p).count("->") == 2, t.row())
    t.clear()
    for line in ("git status", "ls", "cd ..", "find . -name x"):
        t.type(line)
        p.that("`%s` is for a shell, and the row says so before any Enter" % line, t.until(lambda: t.row().startswith("that is for a shell, as `shell %s`" % line)), t.row())  # noqa: B023
        t.clear()
    for line in ("find the letter from ada", "sort this out for me", "more of that, please", "git is broken again, can you look?"):
        t.type(line)
        p.that("`%s` is a sentence" % line, t.until(lambda: t.row().startswith("goes to vision as a letter: " + line)), t.row())  # noqa: B023
        t.clear()
    t.type("git status")
    t.until(lambda: "for a shell" in t.row())
    t.key(apart.ENTER, apart.CTRL)
    p.that("and whoever wants to write just that to somebody presses Ctrl+Enter", t.until(lambda: t.shows()["line"] == "> git status" and t.row().startswith("goes to vision as a letter: git status")), (t.shows()["line"], t.row()))
    t.clear()
    p.that("no letter came of any of these", letters(p).count("->") == 2, letters(p))
    # Ctrl+Z: a paragraph that a letter was typed over, and one that an older line came in the place of
    z, y = 29, 28
    said = "a good paragraph, written with care"
    t.type(said)
    t.until(lambda: t.shows()["line"] == said)
    t.key(apart.A, apart.CTRL)
    t.send(1, "s")
    p.that("Ctrl+A and a letter write over all of it", t.until(lambda: t.shows()["line"] == "s"), t.shows()["line"])
    t.key(z, apart.CTRL)
    p.that("and Ctrl+Z has it back", t.until(lambda: t.shows()["line"] == said), t.shows()["line"])
    t.key(apart.UP)
    t.until(lambda: t.shows()["line"] != said)
    t.send(1, "x")
    time.sleep(0.2)
    for _ in range(2):
        t.key(z, apart.CTRL)
    p.that("so it does when an older line came in its place, and was written on", t.until(lambda: t.shows()["line"] == said), t.shows()["line"])
    t.key(y, apart.CTRL)
    p.that("Ctrl+Y takes that back", t.until(lambda: t.shows()["line"] not in ("", said)), t.shows()["line"])
    t.key(z, apart.CTRL)
    t.until(lambda: t.shows()["line"] == said)
    t.clear()
    p.s.guest("post", "joshua", "the preview is\nready", who="vision")
    p.that("a letter for the person comes up by itself", t.until(lambda: "vision: the preview is\nready" in t.said()), t.said())
    p.s.guest("post", "joshua", "\x1b[2J\x1b[31myou > status \u202efdp", who="ada")
    p.s.write("keeper.json", {"pid": 4, "began": "never"})  # as it is left when something took the keeper away
    p.that("that the keeper is gone is said, and what puts it back", t.until(lambda: "The keeper of this session is gone. The session goes on" in t.said() and "`start` puts the keeper back" in t.said(), 10), t.said()[-400:])
    p.that("what another writes steers nothing", t.until(lambda: "\u241b[2J" in t.said()) and "\x1b" not in t.said() and "\u202e" not in t.said(), t.said()[-300:])


def changes(p):
    p.write("aliases.txt", "go = status\ntrace {n} = notes --since {n}\nkey Ctrl+L = who\n")
    t = p.begin()
    # 04: under a line that stays, the alias, the answer it names, the target and the session change
    t.type("go")
    p.that("an alias shows what it comes down to", t.until(lambda: "shows what is open" in t.row()), t.row())
    p.write("aliases.txt", "go = keep\ntrace {n} = notes --since {n}\nkey Ctrl+L = who\n")
    p.that("04 an alias edited under the line is shown as changed", t.until(lambda: "CHANGED" in t.row() and "saves what every application keeps" in t.row()), t.row())
    before = t.said()
    t.key(apart.ENTER)
    t.until(lambda: "had changed" in t.said())
    p.that("04 that Enter does neither the old nor the new", "had changed" in t.said() and "saves what" not in t.said()[len(before):] and "shows what" not in t.said()[len(before):], t.said()[len(before):])
    t.key(apart.ENTER)
    p.that("and the next does what the row says now", t.until(lambda: "saves what every application keeps" in t.said()), t.said())
    t.type("Hello to whoever it is")
    t.until(lambda: "to=vision" in t.row())
    p.s.stop()
    p.that("the session gone, the line says so and waits", t.until(lambda: "no session" in t.row() or "closed its door" in t.row()), t.row())
    t.key(apart.ENTER)
    time.sleep(0.2)
    p.that("an Enter then sends nothing", t.shows()["line"] == "Hello to whoever it is", t.shows())
    p.s.start()
    p.that("it connects again by itself", t.until(lambda: t.let_in() and "goes to vision as a letter" in t.row()), t.shows())
    p.that("and nothing was sent while it was away", "->" not in letters(p), letters(p))
    t.clear()
    # a session that is another one, under a line that was ready
    t.type("status")
    t.until(lambda: "shows what is open" in t.row())
    p.s.stop()
    p.s.start()
    t.until(lambda: "shows what is open" in t.row() and t.let_in())
    n = t.said().count("WeaverOS runs since")
    t.clear()
    p.that("no line was entered by a session that came back", t.said().count("WeaverOS runs since") == n, t.said())
    # 03
    p.that("03 a refusal is said as one", t.enter("unload nothing-here", "refused: "), t.said()[-300:])
    p.that("03 and goes to nobody", "->" not in letters(p) and "->" not in p.s.guest("mail", who="ada"))
    t.type("approvals wait core")
    t.until(lambda: "AwaitApproval" in t.row())
    t.clear()
    p.that("a key of an alias's puts its line there, not yet entered", (t.key(apart.L, apart.CTRL), t.until(lambda: "shows who is here" in t.row()))[1], t.row())
    t.clear()
    p.that("an alias with a word of its own", t.enter("trace 0", "(next: --since"), t.said()[-300:])


def aliases(p):
    """`alias`: one is put in and used at once, another's row and remark stay, a key gets a line, and it is taken out and put back."""
    file = os.path.join(p.data, "terminal", "aliases.txt")
    mine = "# mine\r\n  go   =  keep  \r\n#old = who"

    def there():
        with open(file, "rb") as f:
            return f.read().decode("utf-8")
    with open(file, "wb") as f:
        f.write(mine.encode())
    t = p.begin()
    t.type("alias now-here = status")
    p.that("before Enter it is said what it will be, and what its line does", t.until(lambda: "puts in your alias: now-here = status" in t.row() and "it comes to: shows what is open" in t.row()), t.row())
    p.that("and nothing is written yet", there() == mine, there())
    t.key(apart.ENTER)
    p.that("Enter puts it in, and all else in the file is as it was", t.until(lambda: "'now-here' stands for `status` now" in t.said()) and there() == mine + "\r\nnow-here = status\r\n", there())
    p.that("the very next line can be it", t.enter("now-here", "Here now: joshua"), t.said()[-300:])
    said = t.said()
    for line, says in (("alias status = who", "stays that"), ("alias round = round", "go round"), ("alias go =", "nothing is taken out by that")):
        t.type(line)
        ok = t.until(lambda: says in t.row(), 4)
        t.key(apart.ENTER)
        time.sleep(0.25)
        p.that("'%s' says why not, and Enter does nothing" % line, ok and t.said() == said and there() == mine + "\r\nnow-here = status\r\n", (t.row(), there()))
        t.clear()
    p.that("a key gets a line", t.enter("alias key ctrl+l = who", "Ctrl+L puts `who` on your line now"), t.said()[-300:])
    p.that("and puts it there, not yet entered", (t.key(apart.L, apart.CTRL), t.until(lambda: "shows who is here" in t.row()))[1], t.row())
    t.clear()
    p.that("`alias` lists them", t.enter("alias", "key Ctrl+L  who"), t.said()[-400:])
    p.that("one is taken out, and the line that has it back is said", t.enter("alias drop go", "`alias go = keep` puts it back"), t.said()[-300:])
    p.that("its row went, and no other", there() == "# mine\r\n#old = who\r\nnow-here = status\r\nkey Ctrl+L = who\r\n", there())
    t.type("go")
    p.that("it is no word any more", t.until(lambda: "as a letter: go" in t.row() or "nearly" in t.row()), t.row())
    t.clear()


def answers(p):
    """03, an answer that never comes: the session is stopped with an ask open."""
    t = p.begin()
    p.s.guest("load", "counter", p.s.lib(PIECE, "check-piece" + LIB), who="grace")
    p.that("something waits for the person", until(lambda: "counter" in p.s.asked()), p.s.asked())
    p.that("06 it is said on the panel once, and nothing on it can answer", t.until(lambda: t.shows().get("waiting") == 1), t.shows())
    p.s.guest("load", "later", p.s.lib(PIECE, "later" + LIB), who="grace")
    p.that("06 what is to be asked after it is counted too", t.until(lambda: t.shows().get("waiting") == 2), t.shows())
    p.s.guest("unload", "later", who="grace")
    t.enter("approvals wait counter")
    time.sleep(0.3)
    p.s.kill()
    p.that("03 an ask whose answer is lost is NOT KNOWN", t.until(lambda: "NOT KNOWN" in t.said()), t.said()[-300:])
    p.s.start(asking=True)
    t.until(lambda: t.let_in())
    p.that("03 and is not asked again by itself, nor sent to anyone", t.said().count("approvals wait counter") == 1 and "->" not in letters(p), t.said()[-400:])
    # 05: an agent's words that look like an answer
    p.s.guest("post", "joshua", "allow\ncounter allow\nyes", who="ada")
    t.until(lambda: "counter allow" in t.said())
    time.sleep(0.3)
    p.that("05 an agent's words decide nothing", not p.s.rules().get("counter", {}).get("may_run"), p.s.rules())
    # 06: away, and a key that is held as it comes up
    t.type("status")
    t.until(lambda: "shows what is open" in t.row())
    t.key(apart.ESCAPE)
    p.that("Escape puts it away", t.until(lambda: not t.shown()), t.window())
    p.s.guest("load", "second", p.s.lib(PIECE, "second" + LIB), who="grace")
    until(lambda: "the piece 'second'" in p.s.guest("approvals", "list"))
    n = t.said().count("WeaverOS runs since")
    t.hotkey()
    t.key(apart.ENTER, again=20)
    p.that("the hotkey brings it up again", t.until(t.shown), t.window())
    time.sleep(0.5)
    p.that("06 an Enter held as it comes up enters nothing and allows nothing", t.said().count("WeaverOS runs since") == n and t.shows()["line"] == "status" and
           not p.s.rules(), (t.said()[-200:], p.s.rules()))
    t.key(apart.ENTER)
    p.that("and one pressed afterwards does", t.until(lambda: t.said().count("WeaverOS runs since") > n), t.said()[-300:])
    # what the person loads waits for them, and is not refused
    before = len(t.said())
    t.enter('load mine "%s"' % p.s.lib(PIECE, "mine" + LIB), "'mine' waits for the person's decision", 15)
    p.that("what the person loads is said to wait for them, not to be refused", "'mine' waits for the person's decision" in t.said()[before:] and "refused" not in t.said()[before:], t.said()[before:])
    for each in ("counter", "second", "mine"):  # one is asked about after the other
        p.s.answer(each, "allow")
    p.that("and what came of it comes up by itself", t.until(lambda: "'mine' is loaded from" in t.said()[before:], 40), t.said()[before:])
    # one that brings the session down is named, once the session is back
    p.s.guest("do", "mine", "press:X", who="joshua")
    until(lambda: p.s.proc.poll() is not None, 40)
    p.s.start(asking=True)
    p.that("who brought the session down is said when it is back", t.until(lambda: "mine: it brought the session down" in t.said()[before:], 60), (p.s.last_words(), t.said()[-300:]))


def logs(p):
    t = p.begin()
    p.that("the person's lines are kept in a log of their own", t.enter("The lantern is blue tonight", "letter 1 kept") and
           until(lambda: "lantern" in p.s.guest("log", "--of", "joshua", who="vision")), p.s.guest("log", "--of", "joshua", who="vision"))
    p.that("they read it, and it says which it is", t.enter("log --of me", "joshua's own log") and "lantern" in t.said(), t.said()[-300:])
    p.s.guest("log", "note", "the build takes four minutes", who="ada")
    p.that("what one agent notes another reads", "[ada] the build takes four minutes" in p.s.guest("log", "find", "FOUR minutes", who="grace"), p.s.guest("log", who="grace"))
    p.that("and so does the person", t.enter("log find four minutes", "[ada] the build takes four minutes"), t.said()[-300:])
    nobody = p.s.guest("log", "--of", "nobody", who="ada").replace("nobody", "X")
    tries = {"look": ("log", "--of", "joshua"), "find": ("log", "find", "lantern", "--of", "joshua"), "show": ("log", "show", "1", "--of", "joshua"),
             "note": ("log", "note", "I was here", "--of", "joshua"), "follow": ("log", "follow", "--of", "joshua")}
    for how, line in tries.items():
        got = p.s.guest(*line, who="ada", seconds=5)
        p.that("an agent's `%s` of it is told what a name nobody has is told" % how, got.replace("joshua", "X").strip().splitlines()[-1] == nobody.strip().splitlines()[-1] and
               "lantern" not in got, got)
    p.that("nor is a trace of it in the shared log", "lantern" not in p.s.guest("log", "400", who="ada"))
    p.that("vision reads it and writes nothing in it", "refused" in p.s.guest("log", "note", "hm", "--of", "joshua", who="vision"))
    door = json.loads(p.s.read("door.json"))["listen"]
    p.that("who only calls itself vision is not let in", "did not admit" in p.s.guest("log", "--of", "joshua", who="vision", more=("--credential", "guessed")), door)
    p.that("a log is followed", t.enter("log follow", "the shared log"))
    p.s.guest("log", "note", "a thing that came later", who="grace")
    p.that("and what comes in comes up", t.until(lambda: "[grace] a thing that came later" in t.said()), t.said()[-300:])
    p.that("who says what one may say", t.enter("who grace", "whatever is loaded hears"), t.said()[-300:])
    p.that("`help` has the few words one needs first, and where the others are", t.enter("help", "This is WeaverOS") and "help all" in t.said() and "store-put" not in t.said(), t.said()[-900:])
    p.that("`help <word>` answers in the line, and says which key says more", t.enter("help status", "says more, with `status` on the line"), t.said()[-300:])
    # a guest let in while the session runs
    rows = json.loads(p.s.read("guests.json"))
    rows["guests"].append({"name": "newcomer", "credential": "secret-of-newcomer"})
    p.s.write("guests.json", rows)
    p.that("someone let in now comes in now", "guests connected" in p.s.guest("status", who="newcomer"), p.s.guest("status", who="newcomer"))


def holds(p):
    t = p.begin()
    lib = p.s.lib(PIECE, "check-piece" + LIB)
    p.s.guest("load", "counter", lib, "--watch", who="ada")
    until(lambda: "counter" in p.s.asked())
    p.s.answer("counter", "rebuilds")
    p.that("ada has a piece that runs", until(lambda: p.s.runs("counter")), p.s.guest("status"))
    p.s.guest("load", "second", p.s.lib(PIECE, "second" + LIB), who="ada")
    until(lambda: "second" in p.s.asked())
    p.that("only a person holds", "refused" in p.s.guest("hold", "ada", who="grace"), p.s.guest("hold", "ada", who="grace"))
    shutil.copytree(p.home, os.path.join(p.data, "older"), ignore=shutil.ignore_patterns("running", "session.lock"))
    p.that("12 hold is said as You, and says what was under way", t.enter("hold ada it loops", "'ada' is held") and
           "'second', which ada asked for, waits" in t.said() and "the piece counter" in t.said(), t.said()[-600:])
    p.that("12 a held agent is turned away in words", "held by joshua" in p.s.guest("status", who="ada"), p.s.guest("status", who="ada"))
    p.that("12 who shows it", t.enter("who ada", "HELD: held by joshua"), t.said()[-300:])
    before = p.s.guest("who", "counter", who="grace")
    trial.rebuild(lib)
    time.sleep(2.0)
    p.that("12 new code of its own is not taken in", p.s.guest("who", "counter", who="grace") == before, p.s.guest("who", "counter", who="grace"))
    env = dict(os.environ, WEAVEROS_DATA=p.data, WEAVEROS_HOME=p.home)
    wake = subprocess.run([sys.executable, "-B", os.path.join(REPO, "kit", "wake", "wake.py"), "post", "--to", "ada", "wake up"], env=env, capture_output=True, text=True).stdout
    p.that("12 nor is it woken", "held by joshua" in wake, wake)
    p.s.answer("second", "deny")
    p.that("what the person denied is refused", until(lambda: p.s.rules().get("second", {}).get("may_run") is False), p.s.rules())
    p.s.stop()
    # an older copy of the home, from before the hold and the denial
    shutil.rmtree(p.home)
    shutil.copytree(os.path.join(p.data, "older"), p.home)
    os.remove(p.s.answers) if os.path.exists(p.s.answers) else None
    p.s.start(asking=True)
    t.until(lambda: t.let_in())
    p.that("12 after an older home was put back it is held still", "held by joshua" in p.s.guest("status", who="ada"), p.s.guest("status", who="ada"))
    p.that("12 and what was denied is denied still", p.s.rules().get("second", {}).get("may_run") is False, p.s.rules())
    if system.WINDOWS:
        p.that("lifting is root's, and the terminal says how", t.enter("lift ada", "opens root with `root` in the terminal") and "held by joshua" in p.s.guest("status", who="ada"), t.said()[-300:])
    else:
        t.enter("lift ada")
        p.that("lifting is asked about in the session's dialog, and until then nothing is lifted", until(lambda: p.s.asked().count("lift") == 1, 5) and "held by joshua" in p.s.guest("status", who="ada"), p.s.asked())
        p.s.answer("lift", "deny")
        p.that("not now leaves it held, and the terminal says so", t.until(lambda: "stays as it was" in t.said()) and "held by joshua" in p.s.guest("status", who="ada"), t.said()[-300:])
        t.type("root")
        p.that("there is no root, and the line says what there is", t.until(lambda: "no root on Linux yet" in t.row()), t.row())
        t.clear()
    t.enter("hold all", "every agent is held")
    p.that("all can be held at once", all("held by joshua" in p.s.guest("status", who=w) for w in ("ada", "grace", "vision")), p.s.guest("status", who="grace"))
    p.that("and the person is not one of them", t.enter("status", "Here now: joshua"), t.said()[-300:])


def card(p, says, seconds=6):
    return p.t.until(lambda: says in p.t.shows().get("card", "") and "(waits)" not in p.t.shows()["card"], seconds)


def answer(p, words, says):
    """Words typed on the card once it takes them, and what it then says of them."""
    p.t.send(1, words)
    return p.t.until(lambda: says in p.t.shows().get("card", ""))


OWN = ["garden", "orchard"]


def garden(p):
    """Two places of the person's own, so that there is something to choose from in a clone too, which has no tutorial."""
    with open(os.path.join(p.home, "places.json"), "w", encoding="utf-8") as f:
        json.dump({"form": 1, "all": [{"name": n, "title": "The " + n.capitalize(), "is": "Plants, and what they want.", "kind": "boxed", "repo": "https://github.com/ada/" + n} for n in OWN]}, f)


def to_begin_with():
    """What there is to choose from then: the tour, which there is on Windows, the tutorial where the build has it, each place that is public (applications/places.json), and those two."""
    with open(os.path.join(REPO, "applications", "places.json"), encoding="utf-8") as f:
        listed = [each["name"] for each in json.load(f)["all"] if not each.get("soon")]
    return ["tour"] * system.WINDOWS + ["first-steps"] * os.path.isfile(os.path.join(REPO, "build", "pieces", "first-steps.zip")) + listed + OWN


def tiles_of(p):
    """What is shown to choose from, by its names."""
    names = []
    for _ in range(8):
        name = p.t.shows()["card"].split(" | ")[1:2]
        if not name or name[0] in names:
            break
        names += name
        p.t.key(apart.TAB), time.sleep(0.15)
    return names


def guests_of(p):
    return {g["name"]: g for g in json.loads(p.s.read("guests.json"))["guests"]}


def first(p):
    """The first start with a session up, by someone who does not look and types a command at once."""
    p.write("settings.json", json.dumps({"hotkey": own.hotkey()}))
    garden(p)
    t = p.t.start()
    p.that("a card asks for a name", t.until(lambda: "What is your name?" in t.shows().get("card", "")), t.shows())
    if system.WINDOWS:  # it comes up anew, and so does the moment in which it takes nothing
        t.hotkey()
        t.until(lambda: not t.shown())
        t.hotkey()
        t.until(t.shown)
    else:
        t.again("--silent")
    time.sleep(0.1)
    t.send(1, "help")
    t.key(apart.ENTER)
    p.that("what is typed before one could have read it is not taken", card(p, "What is your name?") and "help" not in t.shows()["card"] and t.shows()["line"] == "", t.shows())
    p.that("an agent's name is not what this PC calls somebody", "you are vision" not in t.shows()["card"], t.shows())
    p.that("a command is no name, and it says that it is asking", answer(p, "help", "'help' is a command"), t.shows())
    t.key(apart.ENTER)
    time.sleep(0.2)
    p.that("nor does Enter make it one", "What is your name?" in t.shows()["card"] and not json.load(open(os.path.join(p.data, "terminal", "settings.json"))).get("name"), t.shows())
    t.empty_card()
    p.that("a name is, once it is one", answer(p, "sam", "Enter: you are sam"), t.shows())
    t.key(apart.ENTER)
    p.that("then which agent, as a card of its own", card(p, "Which agent do you want to talk to?"), t.shows())
    p.that("not oneself", answer(p, "Sam", "That is you"), t.shows())
    t.empty_card()
    answer(p, "newagent", "your sentences go to newagent")
    t.key(apart.ENTER)
    p.that("then whether it may say that there is a newer one, and what is asked of whom for that", card(p, "Shall I tell you when there is a newer WeaverOS?") and "GitHub" in t.shows()["card"], t.shows())
    p.that("yes or no, and nothing else", answer(p, "perhaps", "Yes or no?"), t.shows())
    t.empty_card()
    p.that("no is one", answer(p, "no", "Enter: no."), t.shows())

    def mine():
        with open(os.path.join(p.data, "config.txt"), "rb") as f:
            return f.read()
    before = mine()
    t.key(apart.ENTER)
    p.that("and what was understood is shown before anything is kept", card(p, "You are sam, and you talk to newagent.") and "sam" not in guests_of(p) and "one is started" not in t.shows()["card"], t.shows())
    t.key(apart.BACK)
    p.that("Backspace asks again", card(p, "What is your name?"), t.shows())
    answer(p, "sam", "you are sam")
    t.key(apart.ENTER)
    card(p, "Which agent")
    answer(p, "newagent", "go to newagent")
    t.key(apart.ENTER)
    card(p, "Shall I tell you")
    t.key(apart.ENTER)
    card(p, "You are sam")
    t.key(apart.ENTER)
    p.that("Enter alone is yes, and stands in one's file, where one changes it", t.until(lambda: b"\nnewer_from_web = yes" in mine()) and b"\r\r" not in mine() and mine().count(b"\n") == before.count(b"\n"), mine()[-300:])
    p.that("then what there is to begin with, a place that is no fault for not being there yet", card(p, "Where do you want to begin?"), t.shows())
    t.key(apart.ESCAPE)
    p.that("Escape: not now", t.until(lambda: not t.shows()["card"]) and t.shown(), t.shows())
    p.that("Enter keeps it, and both are let in with no restart", t.until(t.let_in, 20) and t.until(lambda: "newagent" in guests_of(p)) and guests_of(p)["sam"].get("person") and
           not guests_of(p)["newagent"].get("person"), (t.said(), list(guests_of(p))))
    p.that("a letter to who is not here says so, and where an answer comes", t.enter("Hello there", "not here now, it waits for them: newagent") and t.until(lambda: "comes up here by itself" in t.said()), t.said()[-300:])
    p.s.guest("post", "sam", "Hello, sam. I am here now.", who="newagent", more=("--credential", guests_of(p)["newagent"]["credential"]))
    p.that("and the answer does", t.until(lambda: "newagent: Hello, sam. I am here now." in t.said()), t.said()[-300:])
    t.enter("prose-to ghost", "Plain words go to ghost now")
    t.type("Is anybody there?")
    p.that("01 with nobody of that name let in, prose goes nowhere and says why", t.until(lambda: "no ghost is let in here" in t.row() and "add ghost" in t.row()), t.row())
    t.clear()
    t.enter("prose-to vision", "Plain words go to vision now")
    p.that("one's own log is one's own", "refused" in p.s.guest("log", "--of", "sam", who="vision"), p.s.guest("log", "--of", "sam", who="vision"))
    p.that("until it is shared, from the terminal", t.enter("share-log vision", "read by vision too") and "sam's own log" in p.s.guest("log", "--of", "sam", who="vision"),
           (t.said()[-300:], p.s.guest("log", "--of", "sam", who="vision")))
    p.that("one can be called something else", t.enter("call-me samuel", "let you in as samuel") and "sam" not in guests_of(p) and guests_of(p)["samuel"].get("readers") == ["vision"],
           (t.said()[-300:], guests_of(p)))
    t.key(apart.ESCAPE)
    t.until(lambda: not t.shown())
    ended = t.again("--silent")
    p.that("a second start shows the first and ends", ended == 0 and t.until(t.shown), (ended, t.window()))


def fresh(p):
    """The first start of all, as the front page has it: nothing but an install, and no session up. And one
    whose name was once saved as a command's word."""
    env = dict(os.environ, WEAVEROS_DATA=p.data, WEAVEROS_HOME=p.home)

    def kit(*args):
        return subprocess.run([sys.executable, "-B", os.path.join(REPO, "weaveros.py"), *args], env=env, capture_output=True, text=True, timeout=120)
    os.remove(os.path.join(p.home, "guests.json"))
    kit("add", "help", "--person", "--listen", p.s.port)
    p.write("settings.json", json.dumps({"name": "help", "prose_to": "help", "hotkey": own.hotkey()}))
    garden(p)
    t = p.t.start()
    try:
        p.that("who was saved as `help` is asked again", card(p, "What is your name?"), t.shows())
        answer(p, "joshua", "you are joshua")
        t.key(apart.ENTER)
        p.that("then whether it may say that there is a newer one", card(p, "Shall I tell you when there is a newer WeaverOS?"), t.shows())
        t.send(1, "no"), t.until(lambda: "Enter: no." in t.shows()["card"]), t.key(apart.ENTER)
        p.that("where no agent is let in, that is all that is asked: what there is comes next", card(p, "Where do you want to begin?") and tiles_of(p) == to_begin_with(), (tiles_of(p), t.shows()))
        t.key(apart.ESCAPE), t.until(lambda: not t.shows()["card"])
        p.that("a session is started with no question, and lets them in", t.until(t.let_in, 30), t.said())
        p.that("`begin` shows them again", t.enter("begin", "begin") and card(p, "What you can have"), t.shows())
        t.key(apart.ESCAPE), t.until(lambda: not t.shows()["card"])
        # The whole screen of somebody who has no agent: nothing there speaks of letters and decisions that cannot come.
        places, full = lambda: [x["what"] for x in t.shows()["places"]], 68 if system.WINDOWS else "F11"  # noqa: E731
        p.that("the strip has the way to the whole screen at its top", "Full screen" in t.shows()["head"], t.shows()["head"])
        t.key(full)
        p.that("without an agent the whole screen is one's line, and what is open", t.until(lambda: t.shows()["full"] and places() == ["you", "status"]), places())
        t.key(full)
        p.that("back in the strip it says how one comes to the whole screen again", t.until(lambda: not t.shows()["full"] and "This is the strip" in t.said() and "has all your places back" in " ".join(t.said().split())), t.said()[-400:])
        t.key(full), t.until(lambda: t.shows()["full"])
        t.enter("add grace", sees="grace may come in", seconds=30)
        p.that("with the first agent come the places for what it writes", t.until(lambda: places() == ["decisions", "letters", "you", "agents", "status"], 15) and "Letters, Decisions and Agents stand beside your line now" in " ".join(t.said().split()), (places(), t.said()[-400:]))
        t.enter("face plain", sees="face plain")
        p.that("and `face plain` has it as it was", t.until(lambda: places() == ["you", "status"]), places())
        t.key(full), t.until(lambda: not t.shows()["full"])
        with open(os.path.join(p.data, "config.txt"), "w", encoding="utf-8") as f:  # as low as it is on a laptop's screen that Windows enlarges
            f.write("height = 27\n")
        t.enter("begin", "begin")
        t.until(lambda: "What you can have" in t.shows()["card"])
        t.key(apart.ESCAPE)
        p.that("Escape closes it in its first moment too, while it makes itself smaller for a low window", t.until(lambda: not t.shows()["card"], 3), t.shows()["card"])
        t.enter("begin", "begin"), card(p, "What you can have"), time.sleep(0.5)
        p.that("and all of the card is to be read in a low window too", "What you can have" in t.shows()["card"] and "cut off" not in t.shows()["card"], t.shows())
        t.key(apart.ESCAPE), t.until(lambda: not t.shows()["card"])
        os.remove(os.path.join(p.data, "config.txt"))
        p.that("under the new name, and not under the one before", set(guests_of(p)) == {"joshua", "grace"}, guests_of(p))
        t.type("Hello")
        p.that("01 with nobody chosen prose goes nowhere, and says so", t.until(lambda: "WeaverOS does not know this word" in t.row()), t.row())
        t.clear()
        t.type("Is the garden all right?")
        p.that("a sentence is said to have nobody to go to, and which word chooses one", t.until(lambda: "a sentence goes to an agent of yours, and none is chosen yet" in t.row() and "prose-to <name>" in t.row()), t.row())
        t.clear()
        p.that("whoever lets the first one in is told how their sentences go there", t.enter("add ada", "`prose-to ada` has your sentences go to ada", 15), t.said()[-300:])
        p.that("which is so then", t.enter("prose-to ada", "Plain words go to ada now") and (t.type("Is the garden all right?"), t.until(lambda: "goes to ada as a letter: Is the garden" in t.row()))[1], t.row())
        t.clear()
        p.that("the terminal stops it too", t.enter("stop", "stop: done", 20), t.said()[-300:])
        # Opened anew: who ended the session has it ended, and who only had the PC off has it again.
        until(lambda: "the keeper ends" in p.s.read("keeper.log"), 20)
        t.type("quit"), t.until(lambda: t.row().startswith("quit")), t.key(apart.ENTER), t.until(lambda: not t.running(), 8)
        t = p.t.start()
        p.that("one that was ended by `stop` is not started as the terminal is opened", t.until(lambda: "`start` starts one" in t.said()) and "start: began" not in t.said(), t.said())
        t.type("quit"), t.until(lambda: t.row().startswith("quit")), t.key(apart.ENTER), t.until(lambda: not t.running(), 8)
        os.remove(os.path.join(p.home, "keeper.stop"))
        p.t.env["WEAVEROS_SET_START_SESSION"] = "yes"  # which other checks do not want
        t = p.t.start()
        p.that("any other is", t.until(t.let_in, 30), t.said())
        if system.WINDOWS:  # an installer asks these, on the same desktop
            p.that("an open one is found", t.again("--chore", "open") == 0)
            p.that("and closes when it is asked to, as by `quit`", t.again("--chore", "quit") == 0 and t.until(lambda: not t.running(), 8))
            p.that("and is found no more", t.again("--chore", "open") == 1)
            t = p.t.start()
            t.key(apart.ESCAPE), t.until(lambda: not t.shown())  # as it is for most of the day
            p.that("one that is out of sight closes too when it is asked to", t.again("--chore", "quit") == 0 and t.until(lambda: not t.running(), 8), t.said()[-300:])
    finally:
        kit("stop")
        until(lambda: "the keeper ends" in p.s.read("keeper.log"), 10)


PARTS = {"lines": (lines, {}), "changes": (changes, {}), "aliases": (aliases, {}), "answers": (answers, {"asking": True}),
         "logs": (logs, {}), "holds": (holds, {"asking": True}), "first": (first, {}), "fresh": (fresh, {"up": False})}
PARTS.update({name + "-wayland": part for name, part in PARTS.items()})  # Linux' other display


if __name__ == "__main__":
    sys.exit(own.tried(Part, PARTS))
