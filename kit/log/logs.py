"""logs: the session's logs, to look through and to follow, in any terminal of Windows'.

    python kit/log/logs.py --as <name> [--home <a session's>] [--of <name>]... [<words to find> | #<number>]

`logs` in WeaverOS's own terminal is this, in a tab, and `open logs` in a window of its own. The bar on top
says whose log it is, always: the shared one, which every agent reads, a person's own, or root's. Tab goes from one
to the next, and the screen is empty before anything of the other is asked for. The keys are in the last row.

It holds KEEP entries at most. When more comes in at once than anybody could read, what was passed over is one
row that says so, and Enter on it goes there. For a program, `guest.py log` says the same as plain lines.
"""

import argparse
import ctypes
import os
import queue
import re
import shutil
import sys
import threading
import time
import unicodedata

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(HERE, "..", "guest"))

KEEP = 2000   # entries held; what was before them is asked for again
PAGE = 200    # asked for at once
MOST = 400    # as many as the session hands over at once (core/log)
KEYS = {"\x1b[A": "up", "\x1b[B": "down", "\x1b[C": "right", "\x1b[D": "left", "\x1bOA": "up", "\x1bOB": "down", "\x1bOC": "right", "\x1bOD": "left",
        "\x1b[5~": "page up", "\x1b[6~": "page down", "\x1b[H": "home", "\x1b[F": "end", "\x1b[1~": "home", "\x1b[4~": "end", "\x1b": "escape",
        "\r": "enter", "\n": "enter", "\t": "tab", "\x7f": "back", "\x08": "back"}


# ---- what stands on a screen ----

def plain(words):
    """Another's words, with nothing in them that steers a screen or turns its letters round."""
    return "".join("  " if c == "\t" else c if c == "\n" or unicodedata.category(c) not in ("Cc", "Cf", "Cs", "Co", "Cn", "Zl", "Zp") else "\u00b7" for c in words)


def wide(c):
    return 0 if unicodedata.combining(c) else 2 if unicodedata.east_asian_width(c) in "WF" else 1


def cut(words, most):
    """As much as fits in so many cells, with a sign when that is not all."""
    if sum(map(wide, words)) <= most:
        return words
    out, n = "", 0
    for c in words:
        if n + wide(c) > most - 1:
            break
        out, n = out + c, n + wide(c)
    return out + "\u2026" if most > 0 else ""


def wrapped(words, most):
    """Its lines, none longer than so many cells, broken between words where there are any."""
    out = []
    for line in words.split("\n"):
        while sum(map(wide, line)) > most:
            n = i = 0
            while n + wide(line[i]) <= most:
                n, i = n + wide(line[i]), i + 1
            at = line.rfind(" ", 0, i + 1)
            i = at if at > most // 3 else max(i, 1)
            out.append(line[:i])
            line = line[i:].lstrip(" ")
        out.append(line)
    return out


# ---- one log, as far as it was read ----

class View:
    """What is held of one log, and where one is in it. It asks for nothing and draws nothing by itself."""

    def __init__(self, of, words=""):
        self.of, self.words = of, words
        self.all = []            # entries as the session says them; {"gap": (first, last)} for what was passed over
        self.at = self.top = 0   # the one chosen, and the first in sight
        self.follow = True
        self.newest = 0          # the last number there is
        self.asked = False       # something is asked for, and not answered yet
        self.open = None         # the first row in sight of the one opened whole
        self.wrong = ""
        self.aim = 0             # the number that was asked to be shown

    def numbers(self):
        return [e["n"] for e in self.all if "n" in e]

    def last(self):
        return (self.numbers() or [0])[-1]

    def chosen(self):
        return self.all[self.at] if self.at < len(self.all) else None

    def replace(self, entries, at=None):
        self.all, self.top, self.open = list(entries), 0, None
        self.at = next((i for i, e in enumerate(self.all) if e["n"] == at), len(self.all) - 1 if at is None else 0)
        self.at = max(self.at, 0)

    def later(self, entries, passed=None):
        """What came after the last; `passed`: these numbers were left out before it."""
        known = self.last()
        entries = [e for e in entries if e["n"] > known]
        if passed and passed[0] <= passed[1]:
            self.all.append({"gap": passed})
        self.all += entries
        over = len(self.all) - KEEP
        if over > 0:
            # Not from under the one who reads the first of them.
            over = over if self.follow else min(over, self.at)
            self.all, self.at, self.top = self.all[over:], max(self.at - over, 0), max(self.top - over, 0)
        if self.follow and self.open is None:
            self.at = max(len(self.all) - 1, 0)

    def earlier(self, entries):
        first = (self.numbers() or [1 << 60])[0]
        entries = [e for e in entries if e["n"] < first]
        self.all, self.at, self.top = entries + self.all, self.at + len(entries), self.top + len(entries)
        if len(self.all) > KEEP:
            del self.all[KEEP:]
            self.follow = False

    def rows(self, width, height):
        """The entries in sight, (its line, whether it is the chosen one, whether it is trouble)."""
        self.at = min(self.at, max(len(self.all) - 1, 0))
        self.top = max(min(self.top, self.at), self.at - height + 1, 0)
        out = []
        for i in range(self.top, min(self.top + height, len(self.all))):
            e = self.all[i]
            if "gap" in e:
                a, b = e["gap"]
                said = "\u00b7\u00b7\u00b7 %s passed over, more than could be read; Enter goes there" % ("#%d to #%d" % (a, b) if not self.words else "some of these were")
                out.append((cut(said, width), i == self.at, False))
                continue
            lines = plain(e["words"]).split("\n")
            more = "  (+%d %s)" % (len(lines) - 1, "line" if len(lines) == 2 else "lines") if len(lines) > 1 else ""
            head = "%6s %s  %s%s" % ("#%d" % e["n"], e["at"][5:], "TROUBLE " if e["trouble"] else "", ("%s: " % plain(e["by"]).replace("\n", " ")) if e["by"] else "")
            out.append((cut(head + cut(lines[0], width - len(head) - len(more)) + more, width), i == self.at, e["trouble"]))
        return out

    def whole(self, width, height):
        """The chosen one, all of it: (its rows in sight, how many there are)."""
        e = self.chosen()
        if not e or "gap" in e:
            self.open = None
            return [], 0
        rows = ["#%d   %s%s%s" % (e["n"], e["at"], "   by " + plain(e["by"]).replace("\n", " ") if e["by"] else "   by the session", "   TROUBLE" if e["trouble"] else ""), ""] + wrapped(plain(e["words"]), width)
        self.open = max(0, min(self.open, len(rows) - height))
        return [cut(r, width) for r in rows[self.open:self.open + height]], len(rows)


# ---- what is asked of the session ----

class Reader(threading.Thread):
    """Asks on a thread of its own, one thing after another, and again after the session was away."""

    def __init__(self, name, home, tell):
        super().__init__(daemon=True)
        self.name_, self.home, self.tell = name, home, tell
        self.jobs = queue.Queue()

    def run(self):
        import guest
        c = None
        while True:
            view, what, fields = self.jobs.get()
            while True:
                try:
                    if c is None:
                        c = guest.come_in(self.name_, self.home)
                    self.tell(("answer", view, what, self.answer(c, view, what, fields)))
                    break
                except guest.NoWay as e:
                    wrong = str(e)
                except (guest.client.Refused, guest.client.NotAnswered, guest.client.SendRefused, guest.client.DispatchRefused, guest.client.UnknownShape) as e:
                    self.tell(("answer", view, what, {"ok": False, "words": "not answered: %s" % e}))
                    break
                except (guest.Disconnected, OSError) as e:
                    wrong = "the session is not there now (%s); asking again" % e
                c = None
                self.tell(("away", view, what, wrong))
                time.sleep(2.0)

    @staticmethod
    def answer(c, view, what, fields):
        def look(**f):
            a = c.call("living.log.Look", {"of": view.of, "words": view.words, "since": -1, "most": PAGE, "tag": 0, **f}, role="living.log", timeout=20)
            return {"ok": a["ok"], "words": a["words"], "next": a["next"], "entries": [dict((k, e[k]) for k in ("n", "at", "by", "words", "trouble")) for e in a["entries"]]}
        if what == "write":
            a = c.call("living.log.Write", dict(fields, of=view.of, tag=0), role="living.log", timeout=20)
            return {"ok": a["ok"], "words": a["words"]}
        a = look(**fields)
        if what == "later" and a["ok"] and len(a["entries"]) >= MOST:  # more than one asking brings: the end of it
            end = look(most=PAGE)
            if end["ok"] and end["entries"] and end["entries"][0]["n"] > a["entries"][-1]["n"] + 1:
                end["passed"] = (fields["since"] + 1, end["entries"][0]["n"] - 1)
                return end
        return a


# ---- the screen ----

class Logs:
    def __init__(self, name, home, others, words):
        self.events = queue.Queue()
        self.reader = Reader(name, home, self.events.put)
        self.of = [""] + (others or [name, "root"])
        self.typing, self.typed = None, ""   # "find" or "note", and what is typed of it
        self.said, self.keys, self.keys_since = "", "", 0.0
        self.looked, self.size, self.drawn, self.over = 0.0, None, None, False
        self.view = View("")
        self.find(words) if words else self.show(self.view)

    def show(self, view, what="first", **fields):
        """Another log, or other words of it: the screen is empty before anything of it is asked."""
        self.view, self.said, self.drawn = view, "", None
        sys.stdout.write("\x1b[m\x1b[2J\x1b[3J\x1b[H")
        sys.stdout.flush()
        self.ask(what, **fields)

    def ask(self, what, **fields):
        self.view.asked = True
        self.reader.jobs.put((self.view, what, fields))

    def find(self, words):
        words = words.strip()
        if re.fullmatch(r"#\d+", words):
            view = View(self.view.of)
            view.follow, view.aim = False, int(words[1:])
            self.show(view, "aim", since=max(view.aim - PAGE // 2, 0), most=PAGE)
        else:
            self.show(View(self.view.of, words))

    def hears(self, event):
        _, view, what, a = event
        if view is not self.view:
            return  # it is of a log that is no longer shown
        view.asked = False
        if event[0] == "away":
            view.asked, view.wrong = True, a  # it is asked again
            return
        view.wrong = ""
        if not a["ok"]:
            if what in ("later", "write"):
                self.said = a["words"]
            else:
                view.replace([]), setattr(view, "wrong", a["words"])
            return
        if what == "write":
            self.said, view.follow = "written", True
            return
        view.newest = max(view.newest, a["next"])
        if what == "first":
            view.replace(a["entries"])
        elif what == "from":  # a gap's first, or the log's
            view.replace(a["entries"], view.aim)
        elif what == "aim":
            view.replace(a["entries"], view.aim)
            if (view.chosen() or {}).get("n") == view.aim:
                view.open = 0
            else:
                self.said = "there is no #%d in it" % view.aim
        elif what == "later":
            view.later(a["entries"], a.get("passed"))
        elif what == "earlier":
            view.earlier(a["entries"])
            if view.at:
                view.at -= 1

    def tick(self):
        """Each second: what is new. One who reads is only told how much there is."""
        v = self.view
        if v.asked or time.monotonic() - self.looked < 1.0:
            return
        self.looked = time.monotonic()
        if v.follow:
            self.ask("later", since=max(v.last(), v.newest if v.words else 0), most=MOST)
        else:
            self.ask("count", since=v.newest, most=1)

    def move(self, by):
        v = self.view
        if by < 0:
            v.follow = False
            numbers = v.numbers()
            if v.at + by < 0 and not v.asked and not v.words and numbers and numbers[0] > 1:
                v.at = 0
                return self.ask("earlier", since=max(numbers[0] - 1 - PAGE, 0), most=PAGE)
        elif v.at + by >= len(v.all) and not v.follow and not v.asked:
            v.at = max(len(v.all) - 1, 0)
            if v.last() >= v.newest:
                v.follow = True
            return self.ask("later", since=v.last(), most=PAGE)
        v.at = max(0, min(v.at + by, len(v.all) - 1))

    def press(self, key):
        v, page = self.view, max((self.size or (80, 24))[1] - 5, 1)
        self.said = ""
        if self.typing:
            what, words = self.typing, self.typed
            if key == "enter":
                self.typing = None
                if what == "find":
                    self.find(words)
                elif words.strip():
                    self.ask("write", words=words)
            elif key == "escape":
                self.typing = None
            elif key == "back":
                self.typed = words[:-1]
            elif len(key) == 1 and key.isprintable():
                self.typed += key
        elif key == "q":
            self.over = True
        elif key == "tab":
            self.show(View(self.of[(self.of.index(v.of) + 1) % len(self.of)]))
        elif key in ("/", "n"):
            self.typing, self.typed = "find" if key == "/" else "note", ""
        elif v.open is not None:
            if key in ("escape", "enter", "back"):
                v.open = None
            elif key in ("left", "right"):
                v.follow, was = False, v.at
                v.at = max(0, min(v.at + (-1 if key == "left" else 1), len(v.all) - 1))
                v.open = 0 if v.at != was else v.open
            else:
                v.open += {"up": -1, "down": 1, "page up": -page, "page down": page, "home": -1 << 30, "end": 1 << 30}.get(key, 0)
        elif key == "escape":
            if v.words:
                self.show(View(v.of))
            else:
                self.over = True
        elif key == "enter" and v.chosen():
            gap = v.chosen().get("gap")
            if gap:
                v.follow, v.aim = False, gap[0]
                self.ask("from", since=gap[0] - 1, most=PAGE)
            else:
                v.open, v.follow = 0, False
        elif key in ("f", "end", "G"):
            if v.follow and key == "f":
                v.follow = False
            elif v.last() < v.newest:
                self.show(View(v.of, v.words))
            else:
                v.follow, v.at = True, max(len(v.all) - 1, 0)
        elif key in ("home", "g"):
            v.follow, v.aim = False, 1
            if v.words or 1 in v.numbers():
                v.at = 0
            else:
                self.ask("from", since=0, most=PAGE)
        elif key in ("up", "down", "page up", "page down", "k", "j"):
            self.move({"up": -1, "k": -1, "down": 1, "j": 1, "page up": -page, "page down": page}[key])

    def draw(self):
        width, height = self.size
        v, body = self.view, max(height - 4, 1)
        own = (" ROOT'S LOG   what was asked and done as root; the session's persons read it, and whom they named" if v.of == "root" else
               " %s'S OWN LOG   read by its owner, and by whoever they named" % v.of.upper() if v.of else " THE SHARED LOG   every agent here reads it")
        how = "following " if v.follow else "%d newer; f follows " % (v.newest - v.last()) if v.newest > v.last() and not v.words else "not following "
        top = cut(own, width - len(how) - 1)
        rows = ["\x1b[%sm%s%s%s" % ("1;97;41" if v.of == "root" else "30;103" if v.of else "1;97;44", top, " " * (width - len(how) - sum(map(wide, top))), how),
                "\x1b[90m" + cut(" with \u201c%s\u201d in them; Escape shows all" % plain(v.words) if v.words else " #%d is the last" % v.newest if v.newest else "", width)]
        if v.wrong:
            rows += ["", "  " + cut(plain(v.wrong), width - 2)]
        elif v.open is not None:
            inner, of = v.whole(width - 4, body)
            rows += [("  " + r) for r in inner]
        elif not v.all:
            rows += ["", "  reading\u2026" if v.asked and not v.newest else "  nothing" + (" with these words" if v.words else " yet")]
        else:
            rows += [("\x1b[7m" if chosen else "") + ("\x1b[91m" if trouble else "") + line + " " * (chosen and width - sum(map(wide, line))) for line, chosen, trouble in v.rows(width, body)]
        rows += [""] * (height - 1 - len(rows))
        if self.typing:
            asks = " find: " if self.typing == "find" else " into %s: " % ("%s's own log" % v.of if v.of else "the shared log, for every agent")
            room, tail = width - len(asks) - 2, self.typed
            while sum(map(wide, tail)) > room:
                tail = tail[1:]
            rows = rows[:height - 1] + ["\x1b[1m" + asks + "\x1b[m" + tail]
        else:
            keys = "Up/Down scrolls   Left/Right: the one before, after   Escape: back to all" if v.open is not None else "Enter opens   / finds   f follows   n writes a line   %sq quits" % ("Tab: %s   " % {"": "the shared log", "root": "root's"}.get(self.of[(self.of.index(v.of) + 1) % len(self.of)], "a person's own") if len(self.of) > 1 else "")
            rows = rows[:height - 1] + [("\x1b[93m " + plain(self.said) if self.said else "\x1b[90m " + cut(keys, width - 2))]
        now = "".join("\x1b[%d;1H\x1b[m%s\x1b[K" % (i + 1, r) for i, r in enumerate(rows)) + "\x1b[m" + ("\x1b[?25h" if self.typing else "\x1b[?25l")
        if self.typing:
            now += "\x1b[%d;%dH" % (height, len(asks) + sum(map(wide, tail)) + 1)
        if now != self.drawn:
            self.drawn = now
            sys.stdout.write(now)
            sys.stdout.flush()

    def takes(self, text):
        """What the keyboard sent, taken apart; an Escape alone is one only when nothing follows it."""
        self.keys, self.keys_since = self.keys + text, time.monotonic()
        while self.keys:
            m = re.match(r"\x1b(\[[0-9;?]*[ -/]*[@-~]|O.)", self.keys)
            if m:
                key, self.keys = re.sub(r"1;\d+", "", m[0]), self.keys[m.end():]
                if key in KEYS:
                    self.press(KEYS[key])
            elif self.keys[0] == "\x1b" and (len(self.keys) == 1 or self.keys[1] in "[O"):
                return
            else:
                key, self.keys = self.keys[0], self.keys[1:]
                self.press(KEYS.get(key, key))

    def run(self):
        self.reader.start()
        while not self.over:
            size = shutil.get_terminal_size()
            if tuple(size) != self.size:
                self.size, self.drawn = (max(size[0], 20), max(size[1], 6)), None
            self.tick()
            self.draw()
            try:
                event = self.events.get(timeout=0.05 if self.keys else 0.2)
                while event:
                    self.takes(event[1]) if event[0] == "keys" else self.hears(event)
                    event = self.events.get_nowait()
            except queue.Empty:
                pass
            if self.keys and time.monotonic() - self.keys_since > 0.04:
                self.keys = ""
                self.press("escape")


class Console:
    """Windows' console, each key as it is pressed, and put back as it was."""

    def __enter__(self):
        self.k = k = ctypes.WinDLL("kernel32", use_last_error=True)
        k.GetStdHandle.restype = ctypes.c_void_p
        self.sides = [(ctypes.c_void_p(k.GetStdHandle(-10)), lambda m: m & ~0x16 | 0x201), (ctypes.c_void_p(k.GetStdHandle(-11)), lambda m: m | 0x5)]
        self.was = []
        for h, how in self.sides:
            m = ctypes.c_ulong()
            if not k.GetConsoleMode(h, ctypes.byref(m)):
                raise OSError("this is no console")
            self.was.append(m.value)
            k.SetConsoleMode(h, how(m.value))
        sys.stdout.write("\x1b[?1049h\x1b[?25l")
        return self

    def listen(self, tell):
        def reads():
            text, n = ctypes.create_unicode_buffer(256), ctypes.c_ulong()
            while self.k.ReadConsoleW(self.sides[0][0], text, 255, ctypes.byref(n), None):
                tell(("keys", text[:n.value]))
        threading.Thread(target=reads, daemon=True).start()

    def __exit__(self, *_):
        sys.stdout.write("\x1b[m\x1b[?25h\x1b[?1049l")
        sys.stdout.flush()
        for (h, _how), m in zip(self.sides, self.was):
            self.k.SetConsoleMode(h, m)


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--as", dest="who", default=os.environ.get("GUEST_AS", ""), help="who you are, as the session lets you in")
    p.add_argument("--home", default="", help="the session's home (default: this account's own)")
    p.add_argument("--of", action="append", help="whose own log Tab goes to (default: yours); may be given again")
    p.add_argument("words", nargs="*", help="show those with these words; or `#12`, that one")
    a = p.parse_args()
    if not a.who:
        print("logs: say who you are (--as)", file=sys.stderr)
        return 2
    if not (sys.stdin.isatty() and sys.stdout.isatty()):
        print("logs: this is for a terminal; `guest.py log` says the same as lines", file=sys.stderr)
        return 2
    import guest
    try:
        name = guest.way_in(a.who, a.home)[2]
    except guest.NoWay as e:
        if "no door" not in str(e):  # a session that is down is waited for
            print("logs: %s" % e, file=sys.stderr)
            return e.code
        name = a.who
    with Console() as console:
        logs = Logs(name, a.home, a.of, " ".join(a.words))
        console.listen(logs.events.put)
        try:
            logs.run()
        except KeyboardInterrupt:
            pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
