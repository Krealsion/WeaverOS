"""window: a full screen of pages in a terminal: one thread that draws and hears the keys, and never waits; workers for all that takes
time; and what they bring comes by the same queue as the keys. The pages themselves stand in pages.py."""
import os
import queue
import re
import subprocess
import sys
import threading
import time
import traceback

from screen import clip
from screen.canvas import Canvas, Screen, hit
from screen.line import Line
from screen.words import cells, cut, many, pieces, plain, wrapped

WORKERS = 8
GUARD = 0.35      # who pressed a key sooner than this after a question came up did not read it
HELD = 1.1, 0.55  # a key that is held down comes again after a second at most, and then at least twice a second
READS = 124       # no line of words is longer, however wide the screen is
WIDE = 4000       # as wide as a line is when it is copied


def own(words, width, ink=""):
    return [([(" " + l, ink)], None, None) for l in wrapped(words, max(min(width, READS) - 2, 10))]


def bare(row):
    return re.sub(r"^ ", "", "".join(w for w, _ in row[0])).rstrip() + ("   " + "".join(w for w, _ in row[2]).strip() if row[2] else "")


def change_rows(change, width, most=30000):
    """A change as git writes it, as rows: none is cut, as it is what the yes is to."""
    out, inks, was, now = [], {"+": "good", "-": "gone", "@": "place"}, [], []
    rows = change.split("\n")

    def ends():      # of one place: rows that differ in nothing that one sees
        if was != now and [w.rstrip("\r") for w in was] == [n.rstrip("\r") for n in now]:
            out.extend(own("(only the ends of these rows changed: Windows writes them in another way than Linux)", width, "dim"))
        was.clear(), now.clear()
    for row in rows[:most]:
        if row[:1] in ("@", "d", ""):
            ends()
        elif row[:1] in "+-":
            (was if row[0] == "-" else now).append(row[1:])
        row = row.removesuffix("\r")
        if row.startswith("diff --git ") or row.startswith("diff --cc "):
            name = row.split(" b/")[-1] if " b/" in row else row.split(" ")[-1]
            out += [([("", "")], None, None), ([(" " + name.strip('"'), "head")], None, None)]
        elif row.startswith(("index ", "--- ", "+++ ", "similarity ", "\\ No newline")):
            continue
        elif row.startswith(("new file", "deleted file", "old mode", "new mode", "rename ", "copy ", "Binary ")):
            out.append(([("   " + row, "dim")], None, None))
        else:
            ink = inks.get(row[:1], "")
            for i, part in enumerate(pieces(plain(row.expandtabs(4)), max(width - 4, 10))):
                out.append(([(" " if i == 0 else " \u2514", "rule"), (part, ink)], None, None))
    ends()
    if len(rows) > most:
        out += own("and %d rows more, which are not shown here" % (len(rows) - most), width, "ask")
    return out


def named(opens):
    """What a row is about, by a name that stays when it is looked at anew: a folder, a commit, a number; not by the place of the row."""
    return tuple(x.key() if hasattr(x, "key") else getattr(x, "folder", None) or getattr(x, "sha", None) or (x if isinstance(x, (str, int)) else id(x)) for x in opens)


class Page:
    """Rows, one of them chosen; `opens` of a row is what Enter does there."""
    top, at, tab = 0, None, 0
    mine = False      # whether the person chose that row, or it is only the first

    def __init__(self, window):
        self.window, self.version, self.kept, self.height, self.got, self.still = window, 0, (None, []), 10, {}, False

    def title(self, now):
        return [("", "")], []

    def tabs(self):
        return []

    def lines(self, width, now):
        """[(spans, what it opens or None, spans at the right end or None)]"""
        return []

    def keys(self):
        return []

    def press(self, key):
        return False

    def enter(self, opens):
        pass

    def foot(self, area):
        """A last part of its own; how many rows it takes."""
        return 0

    def stamp(self, now):
        return self.window.version, self.version, self.tab

    def load(self, name, get):
        """Have something fetched by a worker; `self.got[name]` is it once it is there, or an exception."""
        if name not in self.got:
            self.got[name] = None

            def has(what):
                self.got[name] = what
                self.version += 1
            self.window.work(get, has)

    def loaded(self, name, width, show):
        what = self.got.get(name)
        self.still = self.still or what is None
        return own("reading\u2026", width, "dim") if what is None else own(str(what), width, "ask") if isinstance(what, Exception) else show(what)

    def body(self, width, now):
        stamp = width, self.stamp(now)
        if self.kept[0] != stamp:
            self.still = False
            was = self.chosen()
            self.kept = stamp, self.lines(width, now)
            if was is not None and self.mine:      # what comes in above it moves the rows, and neither the choice nor its place on the screen
                name = named(was)
                to = next((i for i, row in enumerate(self.kept[1]) if row[1] is not None and named(row[1]) == name), None)
                self.top += to - self.at if to is not None else 0
                self.at, self.mine = to, to is not None
            elif self.at is not None:
                self.at = None
        return self.kept[1]

    def draw(self, area, now):
        spans, right = self.title(now)
        took = sum(cells(plain(w)) for w, _ in right)
        area.paint(0, "bar")
        area.spans(1, 0, spans, most=area.width - took - 9)
        area.spans(area.width - took - 1, 0, right)
        y, tabs = 1, self.tabs()
        self.tab = max(0, min(self.tab, len(tabs) - 1))
        if tabs:
            x = 1
            for i, name in enumerate(tabs):
                n = area.put(x, 1, " %s " % name, "head" if i == self.tab else "dim", "chosen" if i == self.tab else "")
                area.click(1, ("tab", self, i), x, n)
                x += n + 1
            y = 3
        foot = self.foot(None)
        if foot:
            self.foot(area.part(0, area.height - foot, height=foot))
        page = area.part(0, y, height=area.height - y - foot)
        self.height = max(page.height, 1)
        rows = self.body(page.width, now)
        if self.at is None:
            self.at = next((i for i, r in enumerate(rows[self.top:self.top + self.height], self.top) if r[1] is not None), None)
        last = max(len(rows) - self.height, 0)
        self.top = max(0, min(self.top, last))
        for i, (spans, opens, right) in enumerate(rows[self.top:self.top + self.height]):
            room = page.width
            if right:
                its = sum(cells(plain(w)) for w, _ in right)
                page.spans(page.width - its - 1, i, right)
                room -= its + 2
            page.spans(0, i, spans, most=room)
            if opens is not None:
                page.click(i, ("row", self, self.top + i))
                if self.top + i == self.at and not self.window.writing:
                    page.paint(i, "chosen")
        if last:
            down = "%d%%" % (100 * self.top // last)
            area.put(area.width - took - len(down) - 3, 0, down, "dim")

    def choose(self, by):
        rows = self.kept[1]
        i = (self.at if self.at is not None and self.top <= self.at < self.top + self.height else self.top - 1 if by > 0 else self.top + self.height) + by
        while 0 <= i < len(rows):
            if rows[i][1] is not None:
                if self.top - 3 <= i <= self.top + self.height + 2:
                    self.at, self.top, self.mine = i, max(min(self.top, i), i - self.height + 1), True
                    return
                break
            i += by
        self.scroll(by)

    def scroll(self, by):
        self.top = max(0, min(self.top + by, max(len(self.kept[1]) - self.height, 0)))

    def moves(self, key):
        page = max(self.height - 2, 1)
        if key in ("up", "k", "down", "j"):
            self.choose(-1 if key in ("up", "k") else 1)
        elif key in ("pgup", "pgdn", " "):
            self.scroll(-page if key == "pgup" else page)
        elif key in ("home", "g"):
            self.top, self.at, self.mine = 0, None, False
        elif key in ("end", "G"):
            self.scroll(1 << 30)
        elif key in ("left", "right", "tab", "backtab") and self.tabs():
            self.turn((self.tab + (-1 if key in ("left", "backtab") else 1)) % len(self.tabs()))
        elif key == "enter" and self.chosen() is not None:
            self.enter(self.chosen())
        else:
            return False
        return True

    def turn(self, tab):
        self.tab, self.top, self.at, self.mine = tab, 0, None, False

    def chosen(self):
        rows = self.kept[1]
        return rows[self.at][1] if self.at is not None and self.at < len(rows) else None

    def text(self, now):
        """All of it as words, to copy, with no line broken that was whole."""
        global READS
        was, READS, kept = READS, WIDE, self.kept
        try:
            return "\n".join(bare(row) for row in self.lines(WIDE, now)).strip("\n")
        finally:
            READS, self.kept = was, kept


class Window:
    def __init__(self, name):
        self.name, self.version = name, 0
        self.events, self.jobs, self.pages = queue.Queue(), queue.Queue(), []
        self.busy, self.said, self.writing, self.over, self.lent, self.clip = [], ("", "", 0.0), None, False, None, ""
        self.at, self.last, self.gap, self.page = 0.0, ("", 0.0), HELD[0], None

    # ---- work ----

    def work(self, do, then, busy=""):
        """Have `do` done by a worker, and `then` told here what it gave: also when that is an exception."""
        if busy:
            self.busy.append(busy)
        self.jobs.put((do, then, busy))

    def worker(self):
        while True:
            do, then, busy = self.jobs.get()
            try:
                what = do()
            except Exception as e:
                what = e
            self.events.put(("came", then, what, busy))

    def say(self, words, ink="", seconds=12):
        self.said = str(words), ink, time.monotonic() + seconds

    # ---- pages ----

    def push(self, page):
        self.pages.append(page)

    def back(self):
        if len(self.pages) > 1:
            self.pages.pop()
        else:
            self.leave()

    def leave(self):
        self.over = True

    # ---- what is heard ----

    def hears(self, event, at=None):
        self.at, kind = at or time.monotonic(), event[0]
        if kind == "key":
            self.press(event[1])
        elif kind == "paste" and self.writing:
            self.writing.line.put(event[1])
        elif kind == "mouse":
            self.mouse(*event[1:])
        elif kind == "came":
            _, then, what, busy = event
            if busy in self.busy:
                self.busy.remove(busy)
            self.version += 1
            then(what)
        elif kind == "ended":
            self.over = True

    def held(self, since):
        """Whether the key may be one that is held down, since before something stood there."""
        return self.gap < HELD[1] or self.gap < HELD[0] and self.at - since < HELD[0]

    def press(self, key):
        self.said = ("", "", 0.0)
        self.gap, self.last = self.at - self.last[1] if key == self.last[0] else HELD[0], (key, self.at)
        if key == "ctrl-c":
            return self.leave()
        if self.writing:
            return self.writing.press(key)
        top = self.pages[-1]
        if top.press(key) or top.moves(key):
            return None
        if key in ("escape", "back"):
            self.back()
        elif key == "q":
            self.leave()
        elif key in ("c", "C"):
            self.copy(top.text(time.time()))
        elif key in ("?", "f1") and top.__class__.__name__ != "Help":
            self.help()
        return None

    def help(self):
        pass

    def mouse(self, what, x, y):
        if what.startswith("wheel"):
            self.pages[-1].scroll(-3 if what == "wheel up" else 3)
        elif what == "click" and self.page:
            does = hit(self.page, x, y)
            if does and does[0] == "key":
                self.press(does[1])
            elif does and does[0] == "tab":
                does[1].turn(does[2])
            elif does and does[0] == "row" and not self.writing:
                does[1].at, does[1].mine = does[2], True
                does[1].enter(does[1].kept[1][does[2]][1])

    def copy(self, words):
        if not words.strip():
            return self.say("There is nothing to copy here", "ask")
        n = len(words.split("\n"))

        def then(what):
            if isinstance(what, Exception):
                return self.say(what, "bad")
            self.clip = what
            self.say("copied: %s%s. A part of a page: Shift and drag with the mouse, then Ctrl+Shift+C" % (many(n, "line"), ". This terminal was asked to do it, and not every one does" if what else ""), "good")
        return self.work(lambda: clip.copied(words), then)

    # ---- drawing ----

    def draw(self, width, height, now=None):
        now = time.time() if now is None else now
        width, height = max(width, 20), max(height, 5)
        self.page = page = Canvas(width, height)
        area = page.area()
        took = self.writing.height(height) if self.writing else 0
        self.pages[-1].draw(area.part(0, 0, height=height - 1 - took), now)
        if took:
            self.writing.draw(area.part(0, height - 1 - took, height=took))
        self.draw_keys(area.part(0, height - 1), page)
        return page

    def draw_keys(self, area, page):
        area.paint(0, "bar")
        words, ink, until = self.said
        lines = wrapped(plain(words, lines=True), area.width - 2) if words and time.monotonic() < until else []
        if lines:      # what does not fit into one row stands above it, whole
            above = page.area(0, max(page.height - len(lines), 0))
            above.clear("bar")
            for i, l in enumerate(lines[:page.height]):
                above.put(1, i, l, ink or "strong")
            return
        busy = "\u2026 " + self.busy[-1] if self.busy else ""
        room, x = area.width - (cells(busy) + 2 if busy else 0), 1
        if busy:
            area.put(area.width - cells(busy) - 1, 0, busy, "going")
        for hint in self.hints():
            n = cells(hint[0]) + 1 + cells(hint[1])
            if x + n > room:
                break
            area.spans(x, 0, [(hint[0], "key"), (" " + hint[1], "dim")])
            area.click(0, ("key", hint[2] if len(hint) > 2 else {"Enter": "enter", "Esc": "escape", "Tab": "tab"}.get(hint[0], hint[0])), x, n)
            x += n + 3

    def hints(self):
        if self.writing:
            return self.writing.keys()
        return self.pages[-1].keys() + [("Esc", "back" if len(self.pages) > 1 else "leaves"), ("c", "copies it"), ("?", "all keys")]

    # ---- as long as it is open ----

    def tick(self):
        """Once in a while, with nothing heard."""

    def run(self, terminal, colours):
        from screen.console import WINDOWS, Keys
        screen, keys, held = Screen(terminal.write, colours, WINDOWS), Keys(), 0.0
        for n in range(WORKERS):
            threading.Thread(target=self.worker, daemon=True, name="worker %d" % n).start()
        terminal.listen(lambda text: self.events.put(("typed", text, time.monotonic())))
        size, due = None, 0.0
        while not self.over:
            try:
                event = self.events.get(timeout=0.03 if keys.rest else 0.1)
                end, due = time.monotonic() + 0.05, 0.0
                while event:
                    if event[0] == "typed":
                        held = time.monotonic()
                        for e in keys.feed(event[1]) if event[1] is not None else [("ended",)]:
                            self.safely(self.hears, e, event[2])
                    else:
                        self.safely(self.hears, event)
                    event = self.events.get_nowait() if time.monotonic() < end and not self.over else None
            except queue.Empty:
                pass
            if keys.rest and time.monotonic() - held > 0.04:
                due = 0.0
                for e in keys.late():
                    self.safely(self.hears, e)
            if self.lent:
                self.lend(terminal, *self.lent)
                self.lent, due = None, 0.0
                screen.forget()
            self.tick()
            now = terminal.size()
            if now != size:
                size, due = now, 0.0
                screen.forget()
            if time.monotonic() < due:
                continue
            due = time.monotonic() + 1
            if self.clip:
                terminal.write(self.clip)
                self.clip = ""
            page = self.safely(self.draw, *size)
            if page:
                screen.show(page)
            else:
                due = 0.0

    def safely(self, do, *what):
        """A fault of this program's own is said where it happened, and ends nothing but the page that it happened on."""
        try:
            return do(*what)
        except Exception as e:
            at = traceback.extract_tb(e.__traceback__)[-1]
            self.writing = None
            if len(self.pages) > 1:
                self.pages.pop()
            elif do == self.draw:
                raise
            self.version += 1
            self.say("A fault of this window's own, so that page is closed: %s: %s, at %s:%d. Nothing was done by it" % (type(e).__name__, e, os.path.basename(at.filename), at.lineno), "bad", 120)
            return None

    def lend(self, terminal, words, line, env, then):
        """The terminal itself for a line of git, which may ask for a sign-in there: nothing of that is seen here."""
        terminal.__exit__()
        try:
            print("\n%s\n\n%s\n" % (words, line[1]), flush=True)
            try:
                code = subprocess.call(line[0], env=env)
            except OSError as e:
                code = str(e)
            if code:      # why it went wrong is to be read, and stands here alone
                print("\nIt ended with %s. Enter goes back to the window." % code, flush=True)
                sys.stdin.readline()
        finally:
            terminal.__enter__()
        self.version += 1
        then(code)


class Typing:
    """A line that is typed, over the last row: `enter` is given its words."""

    def __init__(self, window, label, does, line, enter, leave=lambda: None, complete=None):
        self.window, self.label, self.does, self.line, self.enter, self.leave, self.complete = window, label, does, line, enter, leave, complete

    def height(self, all_):
        return min(len(self.line.rows(max(self.line.width, 20))) + 2, max(all_ // 2, 3))

    def press(self, key):
        if key == "escape":
            self.window.writing = None
            self.leave()
        elif key == "enter":
            self.enter(self.line.text)
        elif key == "tab" and self.complete:
            self.complete(self.line)
        else:
            self.line.press(key)

    def keys(self):
        return [("Enter", self.does), ("Esc", "goes back")] + ([("Tab", "completes it")] if self.complete else [])

    def draw(self, area):
        area.clear("line")
        area.spans(0, 0, [("\u2500 ", "you"), (cut(plain(self.label), max(area.width - 6, 4)), "you"), (" " + "\u2500" * area.width, "rule")])
        self.line.draw(area.part(2, 1, area.width - 4, area.height - 2))


class Words(Typing):
    """A page of words that are typed: Enter begins another row, and Escape is done with it. Each letter is kept as it is typed."""

    def __init__(self, window, label, words, keep, above=False):
        super().__init__(window, label, "another row", Line(words), None)
        self.keep = keep
        if above:      # one begins before what stands there
            self.line.at = 0

    def height(self, all_):
        return max(min(len(self.line.rows(max(self.line.width, 20))) + 3, all_ // 2), min(8, all_ // 2))

    def press(self, key):
        if key in ("escape", "ctrl-s"):
            self.window.writing = None
        else:
            self.line.press("newline" if key == "enter" else key)
        self.keep(self.line.text)

    def keys(self):
        return [("Esc", "is done with it, and keeps it"), ("Enter", "another row")]


def folder_completed(line):
    """The next part of a folder's name, as far as there is but one way to go on."""
    text = os.path.expanduser(line.text)
    folder, begin = os.path.split(text)
    try:
        fits = sorted(e.name for e in os.scandir(folder or ".") if e.is_dir() and e.name.lower().startswith(begin.lower()))
    except OSError:
        return
    if fits:
        line.set(os.path.join(folder, os.path.commonprefix([f.lower() for f in fits]) if len(fits) > 1 else fits[0] + os.sep))
