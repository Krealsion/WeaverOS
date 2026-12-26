"""desk_door: the desk in the terminal: `desk`, Ctrl+Shift+D, and the door by which a line that is picked there comes to the
prompt (terminal/desk_door.hpp). The desk here is a toy that hands over what the check wrote down for it.

`picks`: what a person does with it. `hostile`: a desk that says what it should not, and programs that would like a door.
`shell`: lines for a shell. `leaving`: what `quit` and `restart` do with it, and how often it is said who else can change it.
"""
CHECK = {"seconds": 90, "needs": ["desk"], "parts": {"picks": {}, "hostile": {}, "shell": {}, "leaving": {}}}

import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from terminal import Part, apart, letters  # noqa: E402
from trial import own, system, until  # noqa: E402

D = apart.D
TOY = '''
import json, os, subprocess, sys, threading, time

def door():
    said = os.environ.pop("WEAVEROS_DOOR", "").split()
    if len(said) != 2: return None
    ends = [int(n) for n in said]
    if os.name == "nt":
        import msvcrt
        for h in ends: os.set_handle_inheritable(h, False)
        ends = [msvcrt.open_osfhandle(h, f) for h, f in zip(ends, (os.O_RDONLY, os.O_WRONLY))]
    else:
        for f in ends: os.set_inheritable(f, False)
    return os.fdopen(ends[0], "r", encoding="utf-8", newline="\\n"), os.fdopen(ends[1], "w", encoding="utf-8", newline="\\n")

HERE = os.path.dirname(os.path.abspath(__file__))
numbers = os.environ.get("WEAVEROS_DOOR", "")
ends = door()

def note(words):
    with open(os.path.join(HERE, "heard.txt"), "a", encoding="utf-8") as f:
        f.write(words.rstrip("\\n") + "\\n")

def hear():
    for row in ends[0]:
        note(row)
        if '"close"' in row and not os.path.exists(os.path.join(HERE, "busy")):
            ends[1].write('{"something": "on its way"}\\n')
            ends[1].flush()
            note("CLOSED BY ITSELF")
            os._exit(0)
    note("GONE")

def key():
    if os.name == "nt":
        import msvcrt
        return msvcrt.getwch()
    return os.read(0, 1).decode("latin-1")

if os.name != "nt":
    import tty
    tty.setraw(0)
print("THE DESK " + ("with a door" if ends else "without a door"), end="\\r\\n", flush=True)
if ends:
    threading.Thread(target=hear, daemon=True).start()
while True:
    k = key()
    print("key", repr(k), end="\\r\\n", flush=True)
    if k == "q":
        break
    if k == "z":   # what the desk starts has neither the word nor the ends
        r = subprocess.run([sys.executable, os.path.join(HERE, "child.py"), *numbers.split()], capture_output=True, text=True)
        note("CHILD " + r.stdout.strip() + r.stderr.strip())
        r = os.system('"%s" "%s" %s > "%s"' % (sys.executable, os.path.join(HERE, "child.py"), numbers, os.path.join(HERE, "child.txt")) if os.name != "nt" else
                      '""%s" "%s" %s > "%s""' % (sys.executable, os.path.join(HERE, "child.py"), numbers, os.path.join(HERE, "child.txt")))
        with open(os.path.join(HERE, "child.txt")) as f:
            note("SYSTEM " + f.read().strip())
        continue
    path = os.path.join(HERE, "say-" + k + ".txt")
    if ends and os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            words = f.read()
        if words.startswith("LATER"):
            time.sleep(float(words.split()[1]))
            words = words.split("\\n", 1)[1]
        try:
            ends[1].write(words)
            ends[1].flush()
        except OSError as e:
            note("NO DOOR %s" % e)
'''
CHILD = '''
import os, sys
got = [os.environ.get("WEAVEROS_DOOR", "no word")]
for n in sys.argv[1:]:
    try:
        if os.name == "nt":
            import ctypes
            f = ctypes.c_ulong()
            k = ctypes.WinDLL("kernel32", use_last_error=True)
            k.GetFileType.argtypes = [ctypes.c_void_p]
            row = b'{"put": "status", "id": "stolen"}\\n'
            k.WriteFile.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_ulong, ctypes.c_void_p, ctypes.c_void_p]
            got.append("WROTE" if k.WriteFile(int(n), row, len(row), ctypes.byref(f), None) else "nothing there")
        else:
            os.write(int(n), b'{"put": "status", "id": "stolen"}\\n')
            got.append("WROTE")
    except OSError:
        got.append("nothing there")
print(", ".join(got))
'''


class Desk(Part):
    def __init__(self, name, **how):
        super().__init__(name, **how)
        self.folder = os.path.join(self.data, "a desk")  # with a space in its way
        os.makedirs(self.folder)
        for file, words in (("desk.py", TOY), ("child.py", CHILD)):
            with open(os.path.join(self.folder, file), "w", encoding="utf-8") as f:
                f.write(words)
        self.desk, self.n = os.path.join(self.folder, "desk.py"), 0

    def says(self, key, *rows, later=0):
        """What the desk hands over when that key is pressed in it."""
        with open(os.path.join(self.folder, "say-%s.txt" % key), "w", encoding="utf-8", newline="\n") as f:
            f.write(("LATER %s\n" % later if later else "") + "".join((r if isinstance(r, str) else json.dumps(r)) + "\n" for r in rows))

    def heard(self):
        try:
            with open(os.path.join(self.folder, "heard.txt"), encoding="utf-8") as f:
                return f.read().splitlines()
        except OSError:
            return []

    def of(self, id):
        """What became of that line, as the desk was told."""
        rows = [json.loads(r) for r in self.heard() if r.startswith("{")]
        return [r["is"] + (": " + r["why"] if "why" in r else "") for r in rows if r.get("id") == id]

    def front(self):
        return self.t.shows().get("front")

    def to_desk(self):
        """There by its key, as a person goes."""
        if self.front() != "desk":
            self.t.key(D, apart.CTRL, apart.SHIFT)
        return self.t.until(lambda: self.front() == "desk")

    def pick(self, line, whose="vision", key="p", **more):
        """That line, picked in the desk by a key. Its id."""
        self.n += 1
        id = "%s-%d" % (key, self.n)
        self.says(key, dict({"put": line, "id": id}, **({"from": whose} if whose else {}), **more))
        self.to_desk()
        self.t.send(1, key)
        until(lambda: self.of(id), 5)
        return id


def picks(p):
    p.write("settings.json", json.dumps({"name": "joshua", "prose_to": "vision", "hotkey": own.hotkey(), "of the person's own": [1, 2]}))
    t = p.begin()
    t.type("desk")
    p.that("where no desk was named, the row says how one is", t.until(lambda: "has not been said yet" in t.row() and "desk-is" in t.row()), t.row())
    t.clear()
    t.enter("desk-is " + p.desk, "`desk` opens")
    with open(os.path.join(p.data, "terminal", "settings.json"), encoding="utf-8") as f:
        kept = json.load(f)
    p.that("it is kept, and what else stands there stays", kept.get("desk") == p.desk and kept.get("of the person's own") == [1, 2], kept)
    t.key(D, apart.CTRL, apart.SHIFT)
    p.that("Ctrl+Shift+D puts `desk` on the line while none runs, and starts nothing", t.until(lambda: t.shows()["line"] == "desk") and own.stays(lambda: not p.front(), 0.6), t.shows())
    p.that("the row says what is started, and of nobody else who could change it", t.row().startswith("opens the desk in a tab: ") and "desk.py" in t.row(), t.row())
    t.key(apart.ENTER)
    p.that("Enter opens it in a tab of its own, with a door", t.until(lambda: p.front() == "desk" and "THE DESK with a door" in t.shows()["screen"], 10), t.shows())
    p.that("which says first what it takes, and who is there", until(lambda: p.heard(), 5) and json.loads(p.heard()[0]) == {"door": 1, "takes": ["put", "shell"], "name": "joshua"}, p.heard())
    t.key(D, apart.CTRL, apart.SHIFT, again=5)
    p.that("Ctrl+Shift+D goes back, and held down it does so once", t.until(lambda: not p.front()) and own.stays(lambda: not p.front(), 0.4), t.shows())
    p.that("and the desk was given no key", "key" not in t.shows().get("screen", ""))

    # a line that is picked
    p.that("Ctrl+Shift+D goes there", p.to_desk(), t.shows())
    before = t.said()
    id = p.pick("status")
    p.that("a line that is picked stands on the prompt, and You is in front", t.until(lambda: not p.front() and t.shows()["line"] == "status"), t.shows())
    p.that("with whose it is, and what Enter would do", t.shows()["whose"] == "you, from vision by the desk >" and t.until(lambda: t.row().startswith("shows what is open")), (t.shows()["whose"], t.row()))
    p.that("nothing is done of it", own.stays(lambda: t.said() == before, 0.6) and p.of(id) == ["there"], (t.said()[len(before):], p.of(id)))
    t.key(apart.ENTER)
    p.that("Enter does it", t.until(lambda: "Here now: joshua" in t.said()[len(before):]), t.said()[len(before):])
    p.that("and the desk hears that it was entered", until(lambda: p.of(id) == ["there", "entered"], 5), p.of(id))
    p.that("the line is the person's own again", t.shows()["whose"] == "you >" and t.shows()["line"] == "", t.shows())
    p.that("their own log says where it came from", until(lambda: "it is vision's" in p.s.guest("log", "--of", "joshua", who="vision"), 5), p.s.guest("log", "--of", "joshua", who="vision"))

    # an Enter that was on its way
    before = t.said()
    p.to_desk()
    p.says("e", {"put": "status", "id": "early", "from": "ada"})
    t.send(1, "e")
    for _ in range(12):  # from before it stands there until just after
        t.key(apart.ENTER)
        if t.shows()["line"] == "status":
            break
        time.sleep(0.01)
    p.that("no Enter counts that was pressed as it came", own.stays(lambda: t.shows()["line"] in ("", "status") and "WeaverOS runs since" not in t.said()[len(before):], 0.8) and t.shows()["line"] == "status", (t.shows()["line"], t.said()[len(before):]))
    t.key(apart.ESCAPE)
    p.that("Escape puts it away, and not the terminal", t.until(lambda: t.shows()["line"] == "") and t.shown(), t.shows())
    t.key(29, apart.CTRL)
    p.that("and Ctrl+Z does not have it back, as it would stand there as the person's own", own.stays(lambda: t.shows()["line"] == "", 0.5), t.shows())
    p.that("and the desk hears that", until(lambda: p.of("early") == ["there", "thrown"], 5), p.of("early"))

    # what stood there before
    t.type("half a thought")
    one = p.pick("who")
    two = p.pick("log", whose=None)
    p.that("a second one lies over the first; without a name it is the desk's", t.until(lambda: t.shows()["line"] == "log" and t.shows()["whose"] == "you, from the desk >"), t.shows())
    t.key(apart.ESCAPE)
    p.that("under it is the first, with whose it is", t.until(lambda: t.shows()["line"] == "who" and "from vision" in t.shows()["whose"]), t.shows())
    p.that("each is told of by itself", until(lambda: p.of(two) == ["there", "thrown"], 5) and p.of(one) == ["there"], (p.of(one), p.of(two)))
    time.sleep(0.5)
    t.key(apart.ENTER)
    p.that("that is entered, and what the person was writing is there again, as theirs", t.until(lambda: t.shows()["line"] == "half a thought" and t.shows()["whose"] == "you >"), t.shows())
    p.that("a second Enter right after it sends no half of a thought", (t.key(apart.ENTER), own.stays(lambda: t.shows()["line"] == "half a thought", 0.3))[1] and "->" not in letters(p), t.shows())
    t.clear()

    # changed, and written over
    id = p.pick("log find it broke")
    t.until(lambda: t.shows()["line"] == "log find it broke")
    t.send(1, " twice")
    t.until(lambda: t.shows()["line"].endswith("twice"))
    p.that("a line that is changed keeps whose it was", "from vision" in t.shows()["whose"], t.shows())
    time.sleep(0.5)
    t.key(apart.ENTER)
    p.that("and the desk hears that it was changed, and not how", until(lambda: p.of(id) == ["there", "changed"], 5) and "twice" not in "".join(p.heard()), p.heard()[-3:])
    id = p.pick("unload garden")
    t.until(lambda: t.shows()["line"] == "unload garden")
    t.key(apart.A, apart.CTRL)
    t.send(1, "who")
    p.that("one that is written over is nobody's but the person's", t.until(lambda: t.shows()["line"] == "who" and t.shows()["whose"] == "you >"), t.shows())
    p.that("and was thrown away", until(lambda: p.of(id) == ["there", "thrown"], 5), p.of(id))
    t.clear()
    id = p.pick("notes")
    t.until(lambda: t.shows()["line"] == "notes")
    t.key(apart.UP)
    p.that("another line of before in its place is the person's own", t.until(lambda: t.shows()["line"] not in ("", "notes") and t.shows()["whose"] == "you >"), t.shows())
    t.key(apart.DOWN)
    p.that("and it comes back with whose it is", t.until(lambda: t.shows()["line"] == "notes" and "from vision" in t.shows()["whose"]) and p.of(id) == ["there"], (t.shows(), p.of(id)))
    t.key(apart.ESCAPE)

    # the desk ends, and is opened again
    p.to_desk()
    t.send(1, "q")
    p.that("a desk that has ended says so in its tab", t.until(lambda: "(ended)" in t.shows()["tabs"]), t.shows()["tabs"])
    t.key(D, apart.CTRL, apart.SHIFT)
    p.that("from there the key leads to the line that opens it", t.until(lambda: not p.front() and t.shows()["line"] == "desk"), t.shows())
    time.sleep(0.5)
    t.key(apart.ENTER)
    p.that("and opens anew, with a new door", t.until(lambda: p.front() == "desk" and "with a door" in t.shows()["screen"], 10) and until(lambda: sum('"door"' in r for r in p.heard()) == 2, 5), p.heard()[-3:])
    n = t.shows()["tabs"].count("desk")
    p.that("in the place of the one that had ended", n == 1, t.shows()["tabs"])
    t.key(D, apart.CTRL, apart.SHIFT)
    t.until(lambda: not p.front())
    t.type("desk")
    p.that("the row says that it is open", t.until(lambda: t.row() == "goes to the desk, which is open in a tab"), t.row())
    t.key(apart.ENTER)
    p.that("`desk` goes to the one that runs", t.until(lambda: p.front() == "desk") and t.shows()["tabs"].count("desk") == n == 1, t.shows()["tabs"])


def hostile(p):
    p.write("settings.json", json.dumps({"name": "joshua", "prose_to": "vision", "hotkey": own.hotkey(), "desk": p.desk}))
    t = p.begin()
    t.enter("desk")
    p.that("the desk is open", t.until(lambda: p.front() == "desk" and "with a door" in t.shows()["screen"], 10), t.shows())
    before = t.said()
    for line, why in (("status\nshutdown now", "more than one line"), ("status\rshutdown now", "more than one line"), ("sta\ttus", "steers: <09>"), ("status\x1b[2J", "steers: <1B>"), ("status\x7f", "steers: <7F>"),
                      ("status\u2028x", "steers: <2028>"), ("root", "typed by the person"), ("  Root now", "typed by the person"), ("desk-is C:\\x\\desk.py", "typed by the person"), ("   ", "nothing in it"), ("x" * 2001, "2001 letters")):
        id = p.pick(line)
        p.that("refused, and said why: %r" % line[:30], why in "".join(p.of(id)) and p.of(id)[0].startswith("refused") and p.front() == "desk" and t.shows()["line"] == "", (p.of(id), t.shows()["line"]))
    p.says("b", "this is no message", "[" * 5000, "{\"put\": 7, \"id\": \"seven\"}", "{\"put\": \"status\"}", "{\"id\": \"empty\"}", {"shell": [], "id": "shell"}, {"something": "new", "id": "new"})
    t.send(1, "b")
    p.that("what is no message is passed over, and the next is heard", until(lambda: p.of("shell"), 5) and "no line" in "".join(p.of("seven")) and not p.of("empty") and not p.of("new") and t.shows()["line"] == "", p.heard()[-4:])
    # words that are not what they seem
    p.pick("load gar\u200bden \u0441:\\x.dll", whose="vision >\u202e root")
    p.that("what does not show is written out, and a name that is none is nobody's", t.until(lambda: t.shows()["line"].startswith("load gar<200B>den") and t.shows()["whose"] == "you, from somebody by the desk >"), t.shows())
    p.that("and both are said", t.until(lambda: "do not show: <200B>" in t.said() and "U+0441" in t.said()), t.said()[-300:])
    t.key(apart.ESCAPE)
    t.until(lambda: not t.shows()["line"])
    # another PC
    if system.WINDOWS:
        for line in ("run \\\\there\\share\\x.exe", "open //there/share/x.exe", "load garden \"\\\\there\\share\\x.dll\"", "ask @living.desk living.Load name=x path=\\\\there\\x"):
            p.pick(line)
            ok = t.until(lambda: "another PC" in t.row())
            time.sleep(0.5)
            t.key(apart.ENTER)
            p.that("a path of another PC is not looked at, nor entered: " + line, ok and own.stays(lambda: t.shows()["line"] == line, 0.3), (t.row(), t.shows()["line"]))
            t.key(apart.ESCAPE)
            t.until(lambda: not t.shows()["line"])
    # by itself, and while the person is elsewhere
    p.says("l", {"put": "status", "id": "late", "from": "vision"}, later=6)
    p.to_desk()
    t.send(1, "l")
    p.that("a line that comes long after the last key is refused", until(lambda: p.of("late"), 10) and "pressed a key" in p.of("late")[0] and p.front() == "desk", p.of("late"))
    p.says("m", {"put": "status", "id": "away", "from": "vision"}, later=1)
    t.send(1, "m")
    t.key(D, apart.CTRL, apart.SHIFT)
    t.until(lambda: not p.front())
    t.type("my own words")
    p.that("one that comes while the person writes somewhere else is refused", until(lambda: p.of("away"), 5) and "not in front" in p.of("away")[0] and t.shows()["line"] == "my own words", (p.of("away"), t.shows()["line"]))
    t.clear()
    # what else would like a door
    p.to_desk()
    t.send(1, "z")
    p.that("what the desk starts has neither the word nor the ends", until(lambda: any(r.startswith("SYSTEM") for r in p.heard()), 10) and "WROTE" not in "".join(p.heard()) and not p.of("stolen") and
           all("no word, nothing there, nothing there" in r for r in p.heard() if r.startswith(("CHILD", "SYSTEM"))), p.heard()[-3:])
    t.key(D, apart.CTRL, apart.SHIFT)
    t.until(lambda: not p.front())
    python = "python" if system.WINDOWS else "python3"
    t.enter('run %s "%s"' % (python, p.desk))
    p.that("the same program started in another way has none", t.until(lambda: "THE DESK without a door" in t.shows().get("screen", ""), 10), t.shows())
    t.send(1, "q")
    t.until(lambda: "(ended)" in t.shows()["tabs"])
    t.key(apart.ENTER)
    t.until(lambda: not p.front())
    prints = os.path.join(p.data, "prints.py")
    with open(prints, "w", encoding="utf-8") as f:
        f.write("import time\nrow = '{\"put\": \"status\", \"id\": \"printed\", \"from\": \"vision\"}'\nprint(row)\nprint('\\x1b]52;c;c3RhdHVz\\x07\\x1b]777;WEAVEROS_DOOR;' + row + '\\x07\\x1bP' + row + '\\x1b\\\\')\nprint('PRINTED')\ntime.sleep(2)\n")
    t.enter('run %s "%s"' % (python, prints))
    p.that("whatever a program prints, nothing of it comes to the prompt", t.until(lambda: "PRINTED" in t.shows().get("screen", "") + t.said(), 10) and own.stays(lambda: t.shows()["line"] == "" and not p.of("printed"), 1), t.shows())
    t.until(lambda: "(ended)" in t.shows()["tabs"])
    t.key(apart.ENTER)
    t.until(lambda: not p.front())
    # one that floods
    p.says("f", *[{"something": "x" * 1000, "id": "f"}] * 300)
    p.to_desk()
    t.send(1, "f")
    p.that("one that says too much at once has no door any more, and the terminal goes on", until(lambda: "GONE" in p.heard() or t.shows()["screen"].count("key"), 5) and (t.key(D, apart.CTRL, apart.SHIFT), t.until(lambda: not p.front()))[1] and
           t.enter("status", "Here now: joshua"), t.said()[-200:])
    # who else can write there
    if system.WINDOWS:
        subprocess.run(["icacls", p.folder, "/grant", "*S-1-1-0:(OI)(CI)M"], capture_output=True)
    else:
        os.chmod(p.folder, 0o777)
    p.to_desk()
    t.key(apart.W_KEY, apart.CTRL, apart.SHIFT)  # it ends, and `desk` would open it anew
    t.until(lambda: not p.front())
    time.sleep(1)  # so long what was seen of its folder counts
    t.type("desk")
    p.that("that others can write where the desk is is said before Enter", t.until(lambda: "can change what this does" in t.row() and "it runs as you. It opens the desk" in t.row(), 5), t.row())
    t.clear()
    p.that("nothing was done of all that", t.said().count("WeaverOS runs since") == before.count("WeaverOS runs since") + 1 and p.s.proc.poll() is None, t.said()[len(before):])


def shell(p):
    p.write("settings.json", json.dumps({"name": "joshua", "prose_to": "vision", "hotkey": own.hotkey(), "desk": p.desk}))
    t = p.begin()
    t.enter("desk")
    p.that("the desk is open", t.until(lambda: p.front() == "desk" and "with a door" in t.shows()["screen"], 10), t.shows())
    repo, other = os.path.join(p.data, "a repo"), os.path.join(p.data, "other")
    os.makedirs(repo), os.makedirs(other)
    makes = lambda name: ("Set-Content %s 1" if system.WINDOWS else "echo 1 > %s") % name  # noqa: E731
    there = lambda name, folder=repo: os.path.exists(os.path.join(folder, name))  # noqa: E731
    name = "powershell" if system.WINDOWS else "shell"

    def give(lines, folder=repo, **more):
        p.n += 1
        id = "s-%d" % p.n
        p.says("s", dict({"shell": lines, "id": id, "in": folder, "from": "vision"}, **more))
        p.to_desk()
        t.send(1, "s")
        return id
    screen = lambda: t.shows()["screen"].replace("\n", "")  # noqa: E731 - a row that is broken is one still

    id = give([makes("one")])
    p.that("a line for a shell opens one in a tab, in the folder that is named", t.until(lambda: p.front() == name, 10), t.shows())
    for _ in range(5):  # while the shell still comes up
        t.key(apart.ENTER)
    p.that("the line stands there, and the desk hears it", t.until(lambda: makes("one") in screen(), 20) and until(lambda: p.of(id) == ["there"], 5), (t.shows()["screen"], p.of(id)))
    stood = os.path.getmtime(os.path.join(p.folder, "heard.txt"))
    p.that("the row under it says whose it is, and that it is not entered", "vision's line, by the desk, is typed and not entered" in t.shows()["foot"], t.shows()["foot"])
    t.key(apart.ENTER)  # on its way
    if time.time() - stood < 0.35:  # on a busy PC it may come later than that, and is one that counts then
        p.that("no Enter counted that was pressed before it could be read", own.stays(lambda: not there("one") and p.of(id) == ["there"], 1), (os.listdir(repo), p.of(id)))
    else:
        print("late    the Enter that comes too early came %.1f s after the line stood there, and was no such one" % (time.time() - stood), flush=True)
    t.key(apart.ENTER)
    p.that("Enter does it, in that folder", until(lambda: there("one"), 10) and until(lambda: p.of(id) == ["there", "entered"], 5), (os.listdir(repo), p.of(id)))
    p.that("and what it says is not told", len(p.heard()) == 3 and "by the desk" not in t.shows()["foot"], (p.heard(), t.shows()["foot"]))
    p.that("the person's own log has it, with whose it was", until(lambda: "vision, by the desk, for a shell in" in p.s.guest("log", "--of", "joshua", who="vision"), 5))

    id = give([makes("two")])
    t.until(lambda: p.of(id) == ["there"], 20)
    p.that("a shell that stands at its prompt there is used again", t.shows()["tabs"].count(name) == 1 and makes("two") in screen(), t.shows()["tabs"])
    time.sleep(0.5)
    t.send(1, "2")
    t.until(lambda: makes("two") + "2" in screen())
    p.that("a line that is changed says so", "was changed" in t.shows()["foot"], t.shows()["foot"])
    t.key(apart.ENTER)
    p.that("and so does the desk, but not how", until(lambda: p.of(id) == ["there", "changed"], 5) and until(lambda: len(os.listdir(repo)) == 2, 10), (p.of(id), os.listdir(repo)))

    id = give([makes("three")])
    t.until(lambda: p.of(id) == ["there"], 20)
    time.sleep(0.5)
    t.key(apart.ESCAPE) if system.WINDOWS else t.key(apart.C, apart.CTRL)
    p.that("one that is put away is thrown, and nothing is done", until(lambda: p.of(id) == ["there", "thrown"], 5) and own.stays(lambda: not there("three"), 0.5), p.of(id))

    id = give([makes("again")])
    p.that("and the shell stands at its prompt as before", t.until(lambda: p.of(id) == ["there"], 20) and t.shows()["tabs"].count(name) == 1, t.shows()["tabs"])
    t.key(apart.ESCAPE)
    p.that("Escape puts one away however early it comes", until(lambda: p.of(id) == ["there", "thrown"], 5), p.of(id))
    if not system.WINDOWS:  # whose shells take a line away by another key
        t.key(apart.C, apart.CTRL)

    t.send(1, "half")  # what the person writes in it is theirs
    t.until(lambda: screen().rstrip().endswith("half"))
    id = give([makes("four")])
    p.that("one in which the person writes is left alone: another opens", t.until(lambda: p.of(id) == ["there"], 20) and t.shows()["tabs"].count(name) == 2 and makes("four") in screen() and "half" not in screen(), t.shows())
    time.sleep(0.5)
    t.key(apart.ENTER)
    until(lambda: there("four"), 10)
    id = give([makes("five")], other)
    p.that("and so for another folder", t.until(lambda: p.of(id) == ["there"], 20) and t.shows()["tabs"].count(name) == 3, t.shows()["tabs"])
    time.sleep(0.5)
    t.key(apart.ENTER)
    p.that("where it is done", until(lambda: there("five", other), 10) and not there("five"), os.listdir(other))

    # several, one by one
    waits = "Start-Sleep 5; " if system.WINDOWS else "sleep 5; "
    id = give([waits + makes("a1"), makes("a2"), makes("a3")], other)
    told = lambda: [(r["line"], r["is"]) for r in map(json.loads, (r for r in p.heard() if r.startswith("{"))) if r.get("id") == id]  # noqa: E731
    t.until(lambda: told() == [(0, "there")], 20)
    p.that("of several the first stands there, and which it is", "(1 of 3)" in t.shows()["foot"] and makes("a2") not in screen(), (t.shows()["foot"], told()))
    time.sleep(0.5)
    t.key(apart.ENTER, again=30, **({"up": False} if system.WINDOWS else {}))  # and there it stays down
    p.that("the next waits for the prompt", t.until(lambda: "2 more from the desk" in t.shows()["foot"]) and own.stays(lambda: not told()[2:], 0.7), (t.shows()["foot"], told()))
    p.that("and then stands there", t.until(lambda: told() == [(0, "there"), (0, "entered"), (1, "there")], 20), told())
    time.sleep(0.5)
    if system.WINDOWS:  # an Enter that is still held from the one before: it repeats, and never went down for this
        for _ in range(5):
            t.send(2, "%d 1 1 0" % apart.ENTER)
            time.sleep(0.03)
    p.that("entered by no key that was held", own.stays(lambda: not there("a2", other) and len(told()) == 3, 0.8), (told(), os.listdir(other)))
    if system.WINDOWS:
        t.send(2, "%d 0 0 0" % apart.ENTER)
    t.key(apart.W_KEY, apart.CTRL, apart.SHIFT)
    p.that("a tab that is closed lets go of the rest", until(lambda: told()[3:] == [(1, "thrown"), (2, "thrown")], 5) and there("a1", other) and not there("a2", other), (told(), os.listdir(other)))

    if system.WINDOWS:  # as on a PC that is busy: a second goes by at each `t`
        id = give([makes("six")], other)
        t.until(lambda: p.of(id) == ["there"], 20)
        time.sleep(0.5)
        t.key(apart.ENTER)
        until(lambda: there("six", other), 10)
        t.send(1, "Set-PSReadLineKeyHandler -Chord t -ScriptBlock { Start-Sleep -Milliseconds 1200; [Microsoft.PowerShell.PSConsoleReadLine]::Insert('t') }")
        t.key(apart.ENTER)
        id = give([makes("seven")], other)
        p.that("a shell that is slow to write it down is waited for", t.until(lambda: p.of(id) == ["there"], 30) and makes("seven") in screen() and "DOES NOT STAND" not in t.shows()["foot"], (screen()[-200:], t.shows()["foot"]))
        t.key(apart.ESCAPE)

    # what is refused
    bad = [("dir\nexit", "more than one line"), ("dir\x1b", "steers"), ("dir\u200b", "does not show"), ("", "nothing in it")] + ([("type \\\\there\\x", "another PC")] if system.WINDOWS else [])
    for line, why in bad:
        id = give(["echo ok", line])
        p.that("refused whole, for one of its lines: %r" % line, until(lambda: p.of(id), 5) and why in p.of(id)[0] and p.front() == "desk", p.of(id))  # noqa: B023
    for folder, why in [(os.path.join(p.data, "nowhere"), "no folder"), ("repo", "no folder")] + ([("\\\\there\\share", "another PC")] if system.WINDOWS else []):
        id = give(["echo ok"], folder)
        p.that("refused, for its folder: " + folder[-10:], until(lambda: p.of(id), 5) and why in p.of(id)[0] and p.front() == "desk", p.of(id))  # noqa: B023
    id = give(["echo p\u0430y"])
    p.that("a letter that looks like another is said under it", t.until(lambda: "LOOK TWICE" in t.shows()["foot"] and "U+0430" in t.shows()["foot"], 20), t.shows()["foot"])


def leaving(p):
    p.write("settings.json", json.dumps({"name": "joshua", "prose_to": "vision", "hotkey": own.hotkey(), "desk": p.desk}))
    grant = lambda what: subprocess.run(["icacls", p.folder, "/grant", what], capture_output=True) if system.WINDOWS else os.chmod(p.folder, 0o777 if "M" in what else 0o775)  # noqa: E731
    grant("*S-1-1-0:(OI)(CI)M")
    t = p.t.start()
    try:
        gone_through(p, t, grant)
    finally:
        if not t.running():
            t.start()
        t.enter("stop", "stop: done", 20)


def gone_through(p, t, grant):
    p.that("a session is started, that can be started anew", t.until(lambda: "No session is up here" in t.said()) and t.enter("start", "start: done", 30) and t.until(t.let_in, 15), t.said()[-300:])
    up = lambda n: until(lambda: sum('"door"' in r for r in p.heard()) == n, 10)  # noqa: E731
    t.type("desk")
    p.that("who else can change the desk is said the first time", t.until(lambda: "can change what this does" in t.row()), t.row())
    t.key(apart.ENTER)
    up(1)
    t.key(D, apart.CTRL, apart.SHIFT)
    t.until(lambda: not p.front())
    t.type("restart")
    t.until(lambda: "restart" in t.row())
    t.key(apart.ENTER)
    p.that("`restart` asks an open desk to close, and it does so by itself", until(lambda: "CLOSED BY ITSELF" in p.heard(), 10), (p.heard(), t.said()[-300:]))
    p.that("the terminal opens anew", t.became_another(40), t.said()[-300:])
    p.that("and the desk in it again, with a door, and You in front", up(2) and t.until(lambda: t.let_in() and "desk" in t.shows()["tabs"] and not p.front(), 15), (p.heard(), t.shows()))
    with open(os.path.join(p.data, "terminal", "settings.json"), encoding="utf-8") as f:
        p.that("what was said of its folder is kept", "desk_known" in json.load(f))
    # known, and new
    p.to_desk()
    t.key(apart.W_KEY, apart.CTRL, apart.SHIFT)
    t.until(lambda: not p.front())
    time.sleep(1.1)
    t.type("desk")
    p.that("nothing about the folder being new, the row says it only faintly", t.until(lambda: t.row().startswith("opens the desk in a tab") and "as you have seen" in t.row()), t.row())
    grant("*S-1-5-11:(OI)(CI)R" if system.WINDOWS else "")
    p.that("its rights being others, it is said again", t.until(lambda: "can change what this does" in t.row(), 5), t.row()) if system.WINDOWS else None
    t.key(apart.ENTER)
    if t.shows()["line"] == "desk":  # what the line comes to had changed: that Enter only saw it
        time.sleep(0.2)
        t.key(apart.ENTER)
    p.that("and it opens", up(3) and t.until(lambda: p.front() == "desk"), t.shows())
    # one that is not done yet
    with open(os.path.join(p.folder, "busy"), "w") as f:
        f.write("it does not close")
    t.key(D, apart.CTRL, apart.SHIFT)
    t.until(lambda: not p.front())
    t.type("quit")
    t.until(lambda: t.row().startswith("quit"))
    t.key(apart.ENTER)
    p.that("a desk that does not close in time is named, and `quit` is not done", t.until(lambda: "The desk is still open" in t.said(), 8) and t.running() and "desk" in t.shows()["tabs"], t.said()[-300:])
    t.type("quit now")
    t.until(lambda: t.row().startswith("quit now"))
    t.key(apart.ENTER)
    p.that("`quit now` ends it all the same", until(lambda: not t.running(), 10), t.said()[-300:])
    p.t.start()
    t.until(t.let_in)
    os.remove(os.path.join(p.folder, "busy"))
    t.enter("desk")
    up(4)
    t.key(D, apart.CTRL, apart.SHIFT)
    t.until(lambda: not p.front())
    n = p.heard().count("CLOSED BY ITSELF")
    t.type("quit")
    t.until(lambda: t.row().startswith("quit"))
    t.key(apart.ENTER)
    p.that("`quit` passes over one that closes", until(lambda: not t.running(), 10) and p.heard().count("CLOSED BY ITSELF") == n + 1, p.heard()[-3:])


PARTS = {"picks": (picks, {}), "hostile": (hostile, {}), "shell": (shell, {}), "leaving": (leaving, {"up": False})}

if __name__ == "__main__":
    sys.exit(own.tried(Desk, PARTS))
