"""root: the host's own console, in sessions of its own: who is let in, what a line does before and after
Enter, what root decides, and every way it closes.

    python kit/checks/root.py [<part> ...]

For session/root.cpp, root_pipe.cpp, decide.cpp and speech.cpp. The window's place is taken here by this
program, which runs at Medium integrity: a session asks for High, and turns it away (`door`). The other parts
start theirs with `--root-level medium`, which only a headless test session takes. The window itself, and
Windows' prompt, are tried by a person: kit/checks/root_by_hand.py.
"""
import ctypes as C
import ctypes.wintypes as W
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
sys.path.insert(0, os.path.join(HERE, "..", "guest"))
import apart  # noqa: E402
import trial  # noqa: E402
from terminal import PROGRAM as TERMINAL  # noqa: E402
from trial import PIECE, until  # noqa: E402
import guest  # noqa: E402

k = C.WinDLL("kernel32", use_last_error=True)
k.CreateFileW.restype = W.HANDLE
k.CreateFileW.argtypes = [W.LPCWSTR, W.DWORD, W.DWORD, C.c_void_p, W.DWORD, W.DWORD, W.HANDLE]
k.PeekNamedPipe.argtypes = [W.HANDLE, C.c_void_p, W.DWORD, C.c_void_p, C.POINTER(W.DWORD), C.POINTER(W.DWORD)]
k.ReadFile.argtypes = [W.HANDLE, C.c_void_p, W.DWORD, C.POINTER(W.DWORD), C.c_void_p]
k.WriteFile.argtypes = [W.HANDLE, C.c_char_p, W.DWORD, C.POINTER(W.DWORD), C.c_void_p]
k.CloseHandle.argtypes = [W.HANDLE]
k.SetNamedPipeHandleState.argtypes = [W.HANDLE, C.POINTER(W.DWORD), C.c_void_p, C.c_void_p]
ANY = "any shape -> any target"


class Window:
    """What root's window says to the session and hears of it."""

    def __init__(self, pipe, hello=True):
        self.h = k.CreateFileW(pipe, 0xC0000000, 0, None, 3, 0x00110000, None)  # identification, and no more
        self.error = C.get_last_error()
        self.there = self.h not in (None, W.HANDLE(-1).value)
        self.said, self.rows, self.letters, self.bye, self.n = [], {}, "", None, 0
        if self.there:
            k.SetNamedPipeHandleState(self.h, C.byref(W.DWORD(2)), None, None)
            if hello:
                self.write("hello")

    def write(self, words):
        b, n = words.encode("utf-8"), W.DWORD()
        return bool(k.WriteFile(self.h, b, len(b), C.byref(n), None))

    def hear(self):
        """All that came; false once the other end is gone."""
        while True:
            n = W.DWORD()
            if not k.PeekNamedPipe(self.h, None, 0, None, None, C.byref(n)):
                return False
            if not n.value:
                return True
            b = C.create_string_buffer(1 << 16)
            if not k.ReadFile(self.h, b, len(b), C.byref(n), None):
                return False
            head, _, body = b.raw[:n.value].decode("utf-8").partition("\n")
            what = head.split()
            if what[0] == "letters":
                self.letters = what[1]
            elif what[0] == "row":
                does, _, faint = body.partition("\x1e")
                self.rows[what[1]] = self.row_now = (what[2], what[3] == "1", does, faint)
            elif what[0] == "say":
                self.said.append((what[1], body))
            elif what[0] == "bye":
                self.bye = body

    def until(self, test, seconds=6):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            there = self.hear()
            if test():
                return True
            if not there:
                return False
            time.sleep(0.02)
        return False

    def line(self, words):
        """The row a line gets: (its number, whether Enter acts, what it does, the faint part)."""
        self.n += 1
        self.write("line %d\n%s" % (self.n, words))
        self.until(lambda: str(self.n) in self.rows)
        return self.rows.get(str(self.n), ("", False, "", ""))

    def enter(self, row):
        self.said.clear()
        self.write("enter %s" % row[0])

    def do(self, words, expect="", seconds=6):
        """The line entered, and all that was said to it, once `expect` is in that."""
        row = self.line(words)
        self.enter(row)
        self.until(lambda: any(kind != "did" for kind, _ in self.said) and expect in self.words(), seconds)
        return self.words()

    def words(self):
        return "\n".join(w for _, w in self.said)

    def close(self):
        if self.there:
            k.CloseHandle(self.h)
            self.there = False


class Part:
    def __init__(self, name, port, asking=False, more=("--root-level", "medium")):
        self.name, self.asking, self.more, self.lines = name, asking, more, []
        self.data = tempfile.mkdtemp(prefix="weaveros-root-%s-" % name)
        self.s = trial.Trial(port, name, home=os.path.join(self.data, "session"))
        self.s.write("guests.json", {"listen": self.s.port, "guests": [
            {"name": "joshua", "credential": "secret-of-joshua", "person": True, "readers": ["vision"]}] + [
            {"name": n, "credential": "secret-of-" + n} for n in ("vision", "ada", "grace")]})
        self.start()

    def start(self):
        if not self.s.start(*self.more, asking=self.asking):
            raise RuntimeError(self.s.read("said.txt")[-800:])
        # It brings back what was loaded before it hears anybody: a boxed piece takes it most of a second, and more on a busy PC.
        until(self.come_in, 60)

    def come_in(self):
        try:
            self.me = guest.come_in("joshua", self.s.home)
            return True
        except guest.NoWay:
            return False

    def that(self, what, ok, seen=""):
        self.lines.append((bool(ok), what, str(seen).strip()[-700:]))

    def ask(self):
        return self.me.call("living.OpenRoot", {}, role="living.desk", timeout=10)

    def root(self):
        w = Window(self.ask()["pipe"])
        w.until(lambda: w.letters)
        return w

    def log(self):
        return self.s.guest("log", "400", "--of", "root", who="joshua")

    def raw(self, who, role, shape, fields):
        try:
            c = guest.come_in(who, self.s.home)
            return repr(c.call(shape, fields, role=role, timeout=5))
        except Exception as e:  # noqa: BLE001
            return "%s: %s" % (type(e).__name__, e)

    def end(self):
        try:
            self.me.close()
        except Exception:  # noqa: BLE001
            pass
        if self.s.proc and self.s.proc.poll() is None:
            self.s.guest("shutdown", "the check is done", who="joshua")
            try:
                self.s.proc.wait(10)
            except subprocess.TimeoutExpired:
                self.s.kill()
        shutil.rmtree(self.data, ignore_errors=True)


def door(p):
    """A session as a person's own is: only High comes in."""
    said = p.raw("ada", "living.desk", "living.OpenRoot", {})
    p.that("an agent that asks for root is refused", "root is for a person" in said, said)
    a = p.ask()
    p.that("a person gets a pipe and four letters", a["pipe"].startswith("\\\\.\\pipe\\weaveros-root-") and len(a["letters"]) == 4 and a["process"] == p.s.proc.pid, a)
    w = Window(a["pipe"])
    p.that("who runs at Medium is turned away, and told nothing", not w.until(lambda: w.letters or w.said, 3) and not w.letters, (w.letters, w.said))
    w.close()
    silent = Window(a["pipe"], hello=False)
    began = time.monotonic()
    p.that("one that connects and says nothing holds up the next for three seconds and no more", silent.there and not silent.until(lambda: False, 6) and time.monotonic() - began < 5, time.monotonic() - began)
    silent.close()
    again = Window(a["pipe"])
    p.that("and is turned away when it tries again", again.there and not again.until(lambda: again.letters, 3), again.error)
    again.close()
    log = p.log()
    p.that("root.log has each of them, denied ones too", "ada asked for root" in log and log.count("TURNED AWAY at root's door") >= 3 and "Medium integrity" in log, log)
    p.that("the reader the person named reads it", "TURNED AWAY" in p.s.guest("log", "--of", "root", who="vision"))
    p.that("and nobody else is told that there is one", "there is no log of 'root' for you" in p.s.guest("log", "--of", "root", who="ada"), p.s.guest("log", "--of", "root", who="ada"))
    p.that("a second asking takes the first's place", p.ask()["letters"] != a["letters"] and not Window(a["pipe"]).there)
    said = p.s.guest("lift", "ada", who="joshua")
    p.that("lifting is root's, and the refusal says how", "`root` in the terminal" in said, said)


def acts(p):
    """What a line does, shown and then done once."""
    counter = p.s.lib(PIECE, "counter.dll")
    w = p.root()
    p.that("who is let in is shown the letters", len(w.letters) == 4 and until(lambda: "root is open, for joshua" in p.s.guest("log"), 3), w.letters)
    p.that("a second root is not opened", "open already" in p.raw("joshua", "living.desk", "living.OpenRoot", {}))
    row = w.line("nonsense")
    p.that("a line root does not know does nothing", not row[1] and "root knows no" in row[2], row)
    w.enter(row)
    p.that("nor on Enter", not w.until(lambda: w.said, 0.6), w.said)
    row = w.line("hold ada")
    p.that("a command of You is none of root's", not row[1], row)
    # Allow, once.
    said = p.s.guest("load", "counter", counter)
    row = w.line("allow counter")
    build = trial.build_of(counter)
    p.that("`allow` shows whose, from where and which build", row[1] and build in row[2] and counter in row[2] and "ada's" in row[2], row)
    p.that("and nothing is done by showing it", not p.s.runs("counter") and "waits for the person" in said, said)
    w.enter(row)
    p.that("Enter does it", w.until(lambda: "is loaded" in w.words()) and "(build %s)" % build[:8] in w.words() and p.s.runs("counter"), w.words())
    p.that("and the dialog that asked the same is gone", p.s.asked().count("counter") == 1 and "nothing\ndecisions" in p.s.guest("approvals", "list").replace("  nothing", "nothing"), p.s.guest("approvals", "list"))
    w.enter(row)
    p.that("the same yes again does nothing", w.until(lambda: "nothing was done" in w.words()), w.words())
    p.that("a yes nobody was shown does nothing", (w.enter(("999", 1, "", "")), w.until(lambda: "nothing was done" in w.words()))[1], w.words())
    # What it comes to changes between the row and Enter.
    row = w.line("deny counter")
    p.that("`deny` says that it is taken out", row[1] and "it runs now, and is taken out" in row[2], row)
    p.s.guest("unload", "counter")
    p.that("when that changes, so does the row", w.until(lambda: w.row_now[0] != row[0] and "taken out" not in w.row_now[2], 4), w.row_now)
    w.enter(row)
    p.that("and Enter on the old one does nothing", w.until(lambda: "nothing was done" in w.words()) and "denied" not in p.s.guest("approvals", "list"), w.words())
    p.s.guest("load", "counter", counter)
    said = w.do("deny counter", "denied")
    p.that("denied while it runs, it is taken out", "is denied" in said and "piece" not in p.s.guest("who", "counter"), said)
    p.that("its next load is refused, and nobody is asked", "denied" in p.s.guest("load", "counter", counter) or "refused" in p.s.guest("load", "counter", counter), p.s.guest("load", "counter", counter))
    row = w.line("allow counter")
    p.that("what is denied is lifted first", not row[1] and "lift counter" in row[3], row)
    said = w.do("lift counter", "taken back")
    p.that("a denial is lifted as root", "taken back" in said and "counter:" not in p.s.guest("approvals", "list"), said)
    # A hold.
    watched = p.s.lib(trial.WEAVE, "watched.dll")
    p.s.guest("load-weave", "watched", watched, "check.watched", "--watch", who="grace")
    w.do("allow watched", "is loaded")
    grace = guest.come_in("grace", p.s.home)
    grace.call("living.AskStatus", {}, role="living.desk", timeout=10)
    p.s.guest("hold", "grace", "looping", who="joshua")
    try:
        said = repr(grace.call("living.AskStatus", {}, role="living.desk", timeout=3))
    except Exception as e:  # noqa: BLE001
        said = type(e).__name__
    p.that("a hold closes the connection that is there", said == "Disconnected", said)
    said = p.s.guest("hold", "joshua", who="joshua")
    p.that("and is for agents, not for a person", "is a person" in said, said)
    trial.rebuild(watched)
    time.sleep(1.5)
    p.that("new code of a held agent's weave is left alone", p.s.asked().count("watched") == 1 and "'watched'" not in p.s.guest("approvals", "list"), p.s.asked())
    said = w.do("lift grace", "may come in again")
    p.that("and so is a hold", "may come in again" in said and "connected" in p.s.guest("status", who="grace"), said)
    # The host's voice.
    said = w.do("ask @living.desk living.AskStatus", "guests")
    p.that("root asks as the host, and hears the answer", "answered with living.Status" in said and "joshua" in said, said)
    said = w.do("send @living.mail living.mail.Post to=vision about=\"\" text=\"a word nobody else should read\" tag=0", "delivered")
    p.that("and sends", "delivered" in said, said)
    row = w.line("send @nobody.here living.AskStatus")
    p.that("a role nobody stands at is said before", not row[1] and "nobody stands at" in row[2], row)
    row = w.line("ask @living.desk living.AskStatus")
    n = p.log().count("asked living.AskStatus")
    w.enter(row), w.enter(row)
    w.until(lambda: "nothing was done" in w.words() and "answered with" in w.words())
    p.that("one yes is one asking, however often Enter comes", p.log().count("asked living.AskStatus") == n + 1 and "nothing was done" in w.words(), w.words())
    p.that("`why` says what became of one", "answered with living.Status" in w.do("why 1", "answered"), w.words())
    row = w.line("ask @living.desk living.Shutdown")
    p.that("a message with a field missing is said before, and is not sent", not row[1] and "still wants why" in row[2], row)
    w.do("watch", "Watching")
    p.s.guest("who")
    p.that("`watch` shows who says what to whom, and no words", w.until(lambda: "ada -> living.desk  living.Who" in w.words()) , w.words())
    w.do("watch off", "no more")
    log = p.log()
    p.that("root.log has what was done, by whom", "done: denies 'counter'" in log and "done: lifts the hold on 'grace'" in log and "message 2: sent living.mail.Post v1 to=(6 letters)" in log, log)
    p.that("and never the words of a letter", "nobody else should read" not in log and "nobody else should read" not in p.s.guest("log", "400"), log)
    p.that("nor are root's lines in the shared log", "deny counter" not in p.s.guest("log", "400"))
    rows = {w.line(word)[2] for word in ("quit", "exit", "close")}
    p.that("`quit`, `exit` and `close` are one", rows == {"closes root; the terminal stays"}, rows)
    w.do("exit", "x", 1)
    p.that("and close it", w.bye is not None and "joshua closed it" in w.bye, w.bye)
    w.said.clear()  # `exit` itself is among it
    p.that("and nothing in it is heard after", not w.write("enter 1") or not w.until(lambda: w.said, 1.2), w.said)


def speech(p):
    """What each may say: shown, narrowed while it runs, and as the bus goes by it."""
    counter = p.s.lib(PIECE, "counter.dll")
    w = p.root()
    p.s.guest("load", "counter", counter)
    w.do("allow counter", "is loaded")
    said = w.do("who counter", "may say")
    p.that("`who` says by which rule and since when", "may say: " + ANY + " (since 20" in said and "allowed this build by joshua as root" in said, said)
    p.that("it draws", until(lambda: "picture" in p.s.guest("picture", "counter") or ".png" in p.s.guest("picture", "counter"), 5), p.s.guest("picture", "counter"))
    row = w.line("revoke counter")
    p.that("`revoke` says that it may say nothing then, and what it could", row[1] and "may say NOTHING" in row[2] and ANY in row[2] and "goes on running" in row[2], row)
    w.enter(row)
    w.until(lambda: "from now on" in w.words())
    p.that("it takes effect while the piece runs", until(lambda: "refused the piece counter's zengine.Picture" in p.s.guest("log", "100"), 5), p.s.guest("log", "30"))
    said = p.s.guest("who", "counter")
    p.that("and `who` says so to anybody", "may say: nothing" in said, said)
    w.do("allow counter zengine.Picture v1 -> role zengine.screen", "from now on")
    n = p.s.guest("log", "400").count("counter's zengine.Picture")
    said = p.s.guest("who", "counter")
    p.that("one word is given back", "zengine.Picture v1 -> role zengine.screen" in said and ANY not in said, said)
    p.s.guest("do", "counter", "press:Space")
    time.sleep(1)
    p.that("and is heard again", p.s.guest("log", "400").count("counter's zengine.Picture") == n)
    for line, says in (("allow counter zengine.Picture", "has no destination"), ("allow counter any shape -> role living.desk", "cannot be expressed"), ("allow nobody", "nothing here is called"), ("allow counter observe any shape", "not what is seen"), ("allow counter observe Tick v1", "not what is seen"),
                       ("revoke counter Nothing v1 -> any target", "has no rule"), ("allow counter zengine.Picture v1 -> role zengine.screen", "may say that already")):
        row = w.line(line)
        p.that("`%s` does nothing, and says why" % line, not row[1] and says in row[2], row)
    # A rebuild that is allowed says no more than the build before.
    trial.rebuild(counter)
    p.s.guest("reload", "counter")
    row = w.line("allow counter")
    p.that("a new build of it is let say what the one before was", row[1] and "zengine.Picture v1 -> role zengine.screen" in row[2] and ANY not in row[2], row)
    w.enter(row)
    w.until(lambda: "running" in w.words() or "loaded" in w.words())
    p.that("and no more", ANY not in p.s.guest("who", "counter"), p.s.guest("who", "counter"))
    # An older home put back.
    p.s.guest("load", "other", p.s.lib(PIECE, "other.dll"))
    w.do("allow other", "is loaded")
    w.close()
    shutil.copyfile(os.path.join(p.s.home, "loom-authority.json"), os.path.join(p.data, "older.json"))
    w = p.root()
    w.do("deny other", "is denied")
    w.do("revoke counter", "from now on")
    old = json.load(open(os.path.join(p.data, "older.json"), encoding="utf-8"))
    p.s.guest("shutdown", "to put an older home back", who="joshua")
    p.s.proc.wait(10)
    json.dump(old, open(os.path.join(p.s.home, "loom-authority.json"), "w", encoding="utf-8"))
    p.start()
    p.that("an older home put back gives no word back", until(lambda: "may say: nothing" in p.s.guest("who", "counter"), 5), p.s.guest("who", "counter"))
    p.that("nor lets what was denied run", "other" not in p.s.guest("status").split("pieces")[-1] or "denied" in p.s.guest("approvals", "list"), p.s.guest("approvals", "list"))
    # Through a stand-in of its own a weave says no more than it may say itself.
    prober, w = os.path.join(trial.where.checks(), trial.where.system.library("check-prober")), p.root()
    for n in ("one", "two"):
        p.s.guest("load-weave", n, p.s.lib(prober, n + "-prober.dll"), "check." + n)
        w.do("allow " + n, "is loaded")

    def tries(who, what, at=""):
        try:
            return p.me.call("check.prober.Try", {"what": what, "as": at, "to": ""}, role="check." + who, timeout=2)["heard"]
        except Exception:  # noqa: BLE001 - one that may say nothing answers nothing
            return None
        finally:
            time.sleep(0.4)
    tries("one", "stand", "place.one"), tries("two", "stand", "place.two")
    before = tries("one", "")
    tries("two", "say", "place.two")
    p.that("what a weave says through its stand-in is heard", tries("one", "") == before + 1, (before, tries("one", "")))
    w.do("revoke two", "from now on")
    w.do("allow two living.weaves.Say v1 -> role place.two", "from now on")
    tries("two", "say", "place.two")
    p.that("and no more once the weave may not say it", tries("one", "") == before + 1, (before, tries("one", ""), p.s.guest("log", "8")))


def guests(p):
    """What a guest may say, now that not everything is."""
    counter = p.s.lib(PIECE, "counter.dll")
    p.s.guest("load", "counter", counter)
    tries = {"a part of the session that is the pieces'": ("zengine.screen", "zengine.WindowWish", {"title": "x"}), "the session's own word": ("living.desk", "living.Answered", {"name": "x", "ok": True, "words": "y"})}
    for what, (role, shape, fields) in tries.items():
        said = p.raw("ada", role, shape, fields)
        p.that("a guest does not reach %s" % what, "CapabilityDenied" in said or "Unknown" in said or "SendRefused" in said, said)
    p.that("the shared log says so, and by which rule", until(lambda: "refused ada's living.Answered v1 to 'living.desk': a guest speaks to" in p.s.guest("log", "50"), 3), p.s.guest("log", "20"))
    said = p.raw("ada", "living.piece.counter", "zengine.ShowBoxes", {"on": False})
    p.that("it does reach what is loaded, at its role", "CapabilityDenied" not in said, said)
    p.s.guest("load", "mine", p.s.lib(PIECE, "mine.dll"), who="grace")
    for name, times in (("counter", 3), ("mine", 7)):
        p.s.guest("do", name, *["press:Space"] * times)
    time.sleep(0.6)
    p.s.guest("keep")
    with open(os.path.join(p.s.home, "held", "mine.held"), "rb") as f:
        mine = f.read()
    said = p.raw("grace", "living.piece.counter", "zengine.Recall", {"kept": mine[mine.index(b"ZK1"):]})
    time.sleep(0.5)
    now = p.s.guest("read", "counter").splitlines()[:1]
    p.that("but no piece is given another's state by a guest", "CapabilityDenied" in said and now == ["Count: 3"], (now, said))
    said = {n: p.raw("grace", "living.piece.counter", "zengine." + n, f) for n, f in (("Step", {"number": 1, "dt": 1.0, "times": 600, "width": 9.0, "height": 9.0, "events": []}), ("Closing", {}), ("Files", {"files": []}), ("AssetsChanged", {}))}
    p.that("nor told what the session alone tells it", all("CapabilityDenied" in x for x in said.values()), said)
    p.s.guest("unload", "mine")
    p.s.guest("unload", "counter")
    said = p.s.guest("shutdown", "I would like to", who="ada")
    p.that("an agent does not end the session where there is a person", "only a person" in said and p.s.proc.poll() is None, said)
    said = p.s.guest("who", "ada", who="grace")
    p.that("`who` says what a guest may say", "whatever is loaded hears" in said, said)


def running(p):
    """The question about everything running, and a denial that comes while it is up."""
    for n in ("one", "two"):
        p.s.guest("load", n, p.s.lib(PIECE, n + ".dll"))
        p.s.answer(n, "allow")
        until(lambda: p.s.runs(n), 6)
    c = guest.come_in("ada", p.s.home)
    c.ask("living.AskSeed", {"why": "the check"}, role="living.desk", fire=True)
    until(lambda: "seed" in p.s.asked(), 5)
    w = p.root()
    w.do("deny two", "is denied")
    p.s.answer("seed", "allow")
    p.that("a yes to everything running", until(lambda: "allowed everything running" in p.s.guest("log", "50"), 5), p.s.guest("log", "10"))
    p.that("does not undo what was denied while it was read", not p.s.rules()["two"]["may_run"] and p.s.rules()["one"]["may_run"], p.s.rules()["two"])
    p.that("and says so", "two: it was denied since" in p.s.guest("log", "50"), p.s.guest("log", "10"))
    said = p.s.guest("load", "two", p.s.lib(PIECE, "two.dll"))
    p.that("which stays out", "denied" in said, said)
    c.close()
    # A denial ends what was allowed for a day before it, whoever says it: once it is lifted, the next load asks, as `lift` says.
    for how in ("root", "dialog"):
        name = "day-" + how
        lib = p.s.lib(PIECE, name + ".dll")
        p.s.guest("load", name, lib)
        p.s.answer(name, "rebuilds")
        until(lambda: p.s.runs(name), 6)
        if how == "root":
            w.do("deny " + name, "is denied")
        else:
            other = p.s.lib(PIECE, name + "-graces.dll")
            trial.rebuild(other)
            p.s.guest("reload", name, other, who="grace")
            p.s.answer(name, "deny")
            until(lambda: not p.s.rules()[name]["may_run"], 5)
        row = w.line("lift " + name)
        w.enter(row)
        w.until(lambda: "taken back" in w.words())
        trial.rebuild(lib)
        said = p.s.guest("reload" if how == "dialog" else "load", name, *([] if how == "dialog" else [lib]))
        p.that("denied by the %s and lifted, its next build asks, whatever was allowed for the day before" % how, "its next load asks you" in row[2] and "waits for the person" in said, (row, said))
        p.s.answer(name, "notnow")


def closes(p):
    """Every way it closes; what is only the window's is tried with the window."""
    w = p.root()
    w.close()
    p.that("it closes when its window goes", until(lambda: "closed: its window went" in p.log(), 4), p.log())
    w = p.root()
    p.that("and is opened anew, with other letters", len(w.letters) == 4, w.letters)
    w.write("closed\nthe panel was put away")
    p.that("the window says why it closes", w.until(lambda: w.bye, 3) and "closed: the panel was put away" in p.log(), p.log())
    w = p.root()
    row = w.line("deny counter")
    began = time.monotonic()
    w.do("help", "who [<name>]")
    p.that("after so long without a line it closes by itself", w.until(lambda: w.bye, 8) and "nothing was entered" in w.bye and time.monotonic() - began > 2.5, (w.bye, time.monotonic() - began))
    w = p.root()
    row = w.line("approvals")
    p.s.guest("shutdown", "with root open", who="joshua")
    p.that("it goes with the session", not w.until(lambda: False, 6), "")
    p.s.proc.wait(10)
    p.start()
    p.that("root.log says so", "closed: the session ended or gave way" in p.log(), p.log())
    w = p.root()
    w.enter(row)
    p.that("a yes from before the restart is nobody's", w.until(lambda: "nothing was done" in w.words()), w.words())


class Shown:
    """Root's own window (weaveros-root.exe), on a desktop that is not shown, and what a hand does in it."""

    def __init__(self, desktop, told):
        self.desktop, self.told, self.w, self.pid = desktop, told, None, None

    def find(self):
        def each():
            w = apart.u.FindWindowW("weaveros-root", None)
            owner = W.DWORD()
            apart.u.GetWindowThreadProcessId(W.HWND(w), C.byref(owner))
            return w, owner.value
        self.w, self.pid = self.desktop.there.submit(each).result()
        return self.w

    def there(self):
        return bool(self.w and self.desktop.there.submit(lambda: apart.u.IsWindow(W.HWND(self.w))).result())

    def shows(self):
        for _ in range(20):
            try:
                with open(self.told, encoding="utf-8") as f:
                    return json.load(f)
            except (OSError, ValueError):
                time.sleep(0.02)
        return {}

    def post(self, *message):
        return self.desktop.there.submit(lambda: apart.u.PostMessageW(W.HWND(self.w), *message)).result()

    def type(self, words):
        for c in words:
            self.post(0x102, ord(c), 1)
        until(lambda: self.shows().get("line") == words and self.shows().get("row"), 4)

    def key(self, vk, held=False):
        self.post(0x100, vk, (1 << 30 if held else 0) | 1)
        if not held:
            self.post(0x101, vk, 0xC0000001)

    def box(self, w):
        r = W.RECT()
        self.desktop.there.submit(lambda: apart.u.GetWindowRect(W.HWND(w), C.byref(r))).result()
        return r.left, r.top, r.right, r.bottom


LOW = """
import ctypes as C, ctypes.wintypes as W, sys, time
u, k, out = C.WinDLL('user32', use_last_error=True), C.WinDLL('kernel32', use_last_error=True), []
u.FindWindowW.restype = W.HWND
w = u.FindWindowW('weaveros-root', None)
u.PostMessageW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]
u.SendMessageTimeoutW.argtypes = [W.HWND, W.UINT, W.WPARAM, C.c_wchar_p, W.UINT, W.UINT, C.c_void_p]
for m in (0x102, 0x100, 0x302, 0x8000, 0x10, 0x2B1): out.append((hex(m), bool(u.PostMessageW(w, m, 13, 1))))
out.append(('text', bool(u.SendMessageTimeoutW(w, 0xC, 0, 'taken', 2, 500, None))))
pid = W.DWORD(); t = u.GetWindowThreadProcessId(w, C.byref(pid))
out.append(('input', bool(u.AttachThreadInput(k.GetCurrentThreadId(), t, True))))
out.append(('memory', bool(k.OpenProcess(0x3A, False, pid.value))))
print(bool(w), out)
open(sys.argv[1], 'w').write(repr((bool(w), out)))
"""


def window(p):
    """The real window, opened by the terminal's own `root`."""
    desktop = apart.Desktop("weaveros-root-%d" % os.getpid(), for_low=True)
    os.makedirs(os.path.join(p.data, "terminal"))
    with open(os.path.join(p.data, "terminal", "settings.json"), "w") as f:
        json.dump({"name": "joshua", "prose_to": "vision", "hotkey": "Ctrl+Alt+Shift+F20"}, f)
    t = apart.Seat(TERMINAL, p.data, p.s.home, desktop)
    r = Shown(desktop, t.told + ".root")

    def opened():
        if os.path.exists(r.told):
            os.remove(r.told)
        t.enter("root", "ROOT ")
        return until(r.find, 6) and until(lambda: r.shows().get("letters"), 6)
    try:
        t.start()
        t.until(t.let_in)
        t.type("root")
        p.that("the terminal says that Windows asks first", t.until(lambda: "Windows asks you first" in t.shows().get("row", "") or "OpenRoot" in t.row()), t.shows().get("row"))
        t.clear()
        p.that("`root` brings up its window", opened(), t.said()[-300:])
        letters = r.shows()["letters"]
        p.that("with the letters the terminal shows", len(letters) == 4 and "ROOT %s:" % letters in t.said(), (letters, t.said()[-200:]))
        p.that("over the terminal's, all of it", until(lambda: r.box(r.w) == r.box(t.window()[0]), 2), (r.box(r.w), r.box(t.window()[0])))
        r.key(0x0D, held=True)
        time.sleep(0.6)
        r.type("who joshua")
        p.that("what a line does stands under it", "says what 'joshua' is" in r.shows()["row"] and r.shows()["acts"], r.shows())
        r.key(0x0D, held=True)
        time.sleep(0.4)
        p.that("an Enter that is held enters nothing", "did: who" not in r.shows()["said"] and r.shows()["line"] == "who joshua", r.shows())
        r.key(0x0D)
        p.that("one that is pressed does", until(lambda: "person" in r.shows()["said"] and r.shows()["line"] == "", 4), r.shows())
        p.that("nothing of it is in the terminal, nor in the person's own log", "who joshua" not in t.said() and "who joshua" not in p.s.guest("log", "50", "--of", "joshua", who="joshua"), t.said()[-300:])
        # A script with fewer rights than the window, as every one has that Windows' prompt did not let through.
        before, answer = r.shows(), os.path.join(os.environ["USERPROFILE"], "AppData", "LocalLow", "weaveros-root-check-%d.txt" % os.getpid())
        h, _ = desktop.start_low([sys.executable, "-B", "-c", LOW, answer])
        apart.k.WaitForSingleObject(W.HANDLE(h), 15000)
        said = open(answer).read() if os.path.exists(answer) else "it did not answer"
        if os.path.exists(answer):
            os.remove(answer)
        p.that("a script with fewer rights finds it and reaches nothing in it", said.startswith("(True") and "True)" not in said[6:] and r.there() and r.shows() == before, said)
        r.post(0x100, 0x1B, 1)
        time.sleep(0.4)
        p.that("Escape does nothing while it is down, as the terminal under this would get the rest of it", r.there() and t.shown())
        r.post(0x101, 0x1B, 0xC0000001)
        p.that("Escape closes it", until(lambda: not r.there(), 4) and until(lambda: "closed: Escape was pressed" in p.log(), 3), p.log()[-300:])
        time.sleep(0.5)
        p.that("and the terminal is there still", t.running() and t.shown(), t.window())
        opened()
        t.key(apart.ESCAPE)
        p.that("it closes when the terminal is put away", until(lambda: not r.there(), 4) and until(lambda: "closed: the terminal was put away" in p.log(), 3), p.log()[-300:])
        desktop.start([TERMINAL, "--silent"], t.env)  # started a second time, it shows the one that is up
        p.that("a second start shows the terminal again", t.until(t.shown), t.window())
        time.sleep(0.6)  # an Enter in the first moment is not taken
        opened()
        r.post(0x2B1, 7, 0)
        p.that("and when the screen is locked", until(lambda: not r.there(), 4) and until(lambda: "closed: the screen was locked" in p.log(), 3), p.log()[-300:])
        opened()
        apart.k.TerminateProcess(W.HANDLE(t.process), 0)
        p.that("and when the terminal goes", until(lambda: not r.there(), 4), p.log()[-300:])
        # A library of Windows' name beside it.
        beside = os.path.join(p.data, "beside")
        os.makedirs(beside)
        shutil.copy(os.path.join(os.path.dirname(TERMINAL), "parts", "weaveros-root.exe"), beside)
        for n in ("wtsapi32", "version", "uxtheme", "dwmapi", "winsta"):
            shutil.copy(PIECE, os.path.join(beside, n + ".dll"))
        a = p.ask()
        r.told = os.path.join(p.data, "beside.json")
        desktop.start([os.path.join(beside, "weaveros-root.exe"), "--pipe", a["pipe"], "--session", str(a["process"]), "--told", r.told])
        until(r.find, 5), until(lambda: r.shows().get("letters"), 5)
        loaded = subprocess.run(["powershell", "-NoProfile", "-Command", "(Get-Process -Id %d).Modules | ForEach-Object FileName" % (r.pid or 0)], capture_output=True, text=True).stdout.split("\n")
        strange = [m.strip() for m in loaded if m.strip() and not m.strip().lower().startswith("c:\\windows\\") and not m.strip().endswith("weaveros-root.exe")]
        p.that("no library put beside it is loaded into it", len(loaded) > 10 and not strange, strange or loaded[:3])
        r.key(0x1B)
        until(lambda: not r.there(), 4), time.sleep(0.4)
        # One whose pipe is not the session's says nothing to it.
        desktop.start([os.path.join(beside, "weaveros-root.exe"), "--pipe", p.ask()["pipe"], "--session", str(os.getpid()), "--told", r.told + "2"])
        r.told += "2"
        until(r.find, 5)
        p.that("a pipe that is another's is said nothing to", until(lambda: "not the session's" in r.shows().get("trouble", ""), 4) and not r.shows()["letters"], r.shows())
        r.key(0x1B)
    finally:
        if r.find():
            subprocess.run(["taskkill", "/F", "/PID", str(r.pid)], capture_output=True)
        t.end()
        desktop.close()


PARTS = {"door": (door, 7741, {"more": ()}), "acts": (acts, 7742, {"asking": True}), "speech": (speech, 7743, {"asking": True}),
         "guests": (guests, 7744, {}), "closes": (closes, 7745, {"more": ("--root-level", "medium", "--root-seconds", "3")}),
         "window": (window, 7746, {}), "running": (running, 7747, {"asking": True})}


def run(name):
    what, port, how = PARTS[name]
    p = None
    try:
        p = Part(name, port, **how)
        what(p)
        return p.lines
    except Exception as e:  # noqa: BLE001
        import traceback
        return (p.lines if p else []) + [(False, "%s went through" % name, traceback.format_exc()[-900:] if e else "")]
    finally:
        if p:
            p.end()


def main():
    names, check = sys.argv[1:] or list(PARTS), trial.Check()
    with ThreadPoolExecutor(6) as pool:
        for name, found in zip(names, pool.map(run, names)):
            print("-- " + name, flush=True)
            for ok, what, seen in found:
                check.that(what, ok, seen)
    return check.done()


if __name__ == "__main__":
    sys.exit(main())
