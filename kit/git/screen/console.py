"""The terminal that this runs in: each key as it is pressed, the mouse, what is pasted, its size; and all put back as
it was. For Windows' consoles and pseudo consoles, and for any terminal of a Unix."""
import os
import re
import shutil
import sys
import threading

WINDOWS = os.name == "nt"
BEGIN = "\x1b[?1049h\x1b[?25l\x1b[?7l\x1b[?1000h\x1b[?1002h\x1b[?1006h\x1b[?2004h"
END = "\x1b[m\x1b[?2004l\x1b[?1006l\x1b[?1002l\x1b[?1000l\x1b[?7h\x1b[?25h\x1b[?1049l"

LETTERED = {"A": "up", "B": "down", "C": "right", "D": "left", "H": "home", "F": "end", "P": "f1", "Q": "f2", "R": "f3", "S": "f4", "Z": "backtab"}
NUMBERED = {1: "home", 2: "insert", 3: "delete", 4: "end", 5: "pgup", 6: "pgdn", 7: "home", 8: "end", 11: "f1", 12: "f2", 13: "f3", 14: "f4", 15: "f5",
            17: "f6", 18: "f7", 19: "f8", 20: "f9", 21: "f10", 23: "f11", 24: "f12"}
CONTROL = {"\r": "enter", "\n": "newline", "\t": "tab", "\x7f": "back", "\x08": "back", "\x1b": "escape", "\0": "ctrl-space"}
SEQUENCE = re.compile(r"\x1b(\[<\d+;\d+;\d+[Mm]|\[[0-9;?]*[ -/]*[@-~]|O.)", re.S)
MOST_PASTED = 1 << 20


class Keys:
    """What a terminal sends, taken apart into what a person did: ("key", its name), ("mouse", what, x, y) with `click`,
    `up`, `drag`, `wheel up` or `wheel down`, and ("paste", words).

    An Escape alone is one only when nothing follows it, which `late` says once a moment has passed."""

    def __init__(self):
        self.rest, self.pasting = "", None

    def feed(self, text):
        out, self.rest = [], self.rest + text
        while self.rest:
            if self.pasting is not None:
                end = self.rest.find("\x1b[201~")
                if end < 0:
                    keep = next((n for n in range(min(5, len(self.rest)), 0, -1) if "\x1b[201~".startswith(self.rest[-n:])), 0)
                    self.pasting, self.rest = (self.pasting + self.rest[:len(self.rest) - keep])[:MOST_PASTED], self.rest[len(self.rest) - keep:]
                    break
                out.append(("paste", (self.pasting + self.rest[:end]).replace("\r\n", "\n").replace("\r", "\n")))
                self.pasting, self.rest = None, self.rest[end + 6:]
                continue
            c = self.rest[0]
            if c != "\x1b":
                # Lines that come all at once are pasted, also where the terminal does not say so.
                m = re.match(r"[^\x00-\x1f\x7f]+(?:\r\n?|\n)(?=[^\x00-\x1f\x7f])[^\x1b]*", self.rest)
                if m and len(m[0]) > 8:
                    out.append(("paste", m[0].replace("\r\n", "\n").replace("\r", "\n")))
                    self.rest = self.rest[m.end():]
                    continue
                self.rest = self.rest[1:]
                out.append(("key", CONTROL.get(c) or ("ctrl-" + chr(ord(c) + 96) if c < "\x1b" else c if c >= " " else "")))
                continue
            m = SEQUENCE.match(self.rest)
            if m:
                self.rest = self.rest[m.end():]
                said = self.sequence(m[1])
                if said:
                    out.append(said)
            elif len(self.rest) == 1 or (self.rest[1] in "[O" and len(self.rest) < 40):
                break   # it goes on, or it is Escape: `late` knows
            elif self.rest[1] == "\x1b":
                self.rest = self.rest[1:]
                out.append(("key", "escape"))
            else:
                c, self.rest = self.rest[1], self.rest[2:]
                out.append(("key", "alt-" + (CONTROL.get(c) or c)))
        return [e for e in out if e[1]]

    def late(self):
        """Nothing followed: what is held is an Escape."""
        held, self.rest = self.rest, "" if self.pasting is None else self.rest
        if not held or self.pasting is not None:
            return []
        return [("key", "escape")] if len(held) == 1 else [("key", "alt-" + held[1])] + self.feed(held[2:])

    def sequence(self, said):
        if said == "[200~":
            self.pasting = ""
            return None
        if said[:2] == "[<":
            b, x, y = map(int, said[2:-1].split(";"))
            what = "wheel up" if b & 64 and not b & 1 else "wheel down" if b & 64 else "drag" if b & 32 else "up" if said[-1] == "m" else "click"
            return ("mouse", what, x - 1, y - 1) if what.startswith("wheel") or b & 3 == 0 else None
        if said[0] == "O":
            return ("key", LETTERED[said[1]]) if said[1] in LETTERED else None
        numbers = [int(n) if n.isdigit() else 0 for n in said[1:-1].split(";")]
        name = NUMBERED.get(numbers[0]) if said[-1] == "~" else LETTERED.get(said[-1])
        held = numbers[1] - 1 if len(numbers) > 1 else 0
        if not name or held < 0:
            return None
        return ("key", ("ctrl-" if held & 4 else "") + ("alt-" if held & 2 else "") + ("shift-" if held & 1 else "") + name)


class Terminal:
    """`with Terminal() as t`: the whole screen is this program's until the end of it."""

    def __init__(self):
        self.alive = False
        self.rests, self.listens = threading.Event(), False      # whether the thread that reads the keys has let go of them

    def __enter__(self):
        (self.windows if WINDOWS else self.unix)()
        self.alive = True
        self.write(BEGIN)
        return self

    def __exit__(self, *_):
        """What is typed after this is not read here: another program may ask for a password then."""
        self.alive = False
        if self.listens:
            self.rests.wait(5)
        self.write(END)
        self.back()

    def write(self, words):
        sys.stdout.write(words)
        sys.stdout.flush()

    @staticmethod
    def size():
        """Asked of the terminal itself: COLUMNS and LINES may be of another time."""
        for stream in (sys.__stdout__, sys.__stdin__, sys.__stderr__):
            try:
                return tuple(os.get_terminal_size(stream.fileno()))
            except (OSError, ValueError, AttributeError):
                continue
        return tuple(shutil.get_terminal_size())

    # ---- Windows ----
    def windows(self):
        import ctypes
        self.c, k = ctypes, ctypes.WinDLL("kernel32", use_last_error=True)
        k.GetStdHandle.restype = ctypes.c_void_p
        self.k = k
        # In: each key at once, none of them a signal, as VT says them, and no choosing of words by the window (which
        # would stop the output). Out: VT.
        sides = [(ctypes.c_void_p(k.GetStdHandle(-10)), lambda m: m & ~0x57 | 0x280), (ctypes.c_void_p(k.GetStdHandle(-11)), lambda m: m | 0x5)]
        self.sides, was = sides, []
        for h, how in sides:
            m = ctypes.c_ulong()
            if not k.GetConsoleMode(h, ctypes.byref(m)):
                raise OSError("this is no console")
            was.append(m.value)
        for (h, how), m in zip(sides, was):
            k.SetConsoleMode(h, how(m))
        if self.listens:      # what was typed for another program, and came too late for it, is not for this one
            k.FlushConsoleInputBuffer(sides[0][0])
        self.pages = k.GetConsoleOutputCP()
        k.SetConsoleOutputCP(65001)

        def back():
            for (h, _), m in zip(sides, was):
                k.SetConsoleMode(h, m)
            k.SetConsoleOutputCP(self.pages)
        self.back = back

    def read_windows(self, tell):
        """Reads only when a letter is there. A read that waits would take what is typed for the program that has the terminal next."""
        text, n, half, record = self.c.create_unicode_buffer(4096), self.c.c_ulong(), "", (self.c.c_ushort * 10)()
        side = self.sides[0][0]
        while True:
            if not self.alive:
                self.rests.set()
                threading.Event().wait(0.03)
                continue
            self.rests.clear()
            waited = self.k.WaitForSingleObject(side, 100)
            if waited == 0x102 or not self.alive:
                continue
            if waited or not self.k.PeekConsoleInputW(side, record, 1, self.c.byref(n)):
                return
            # a record: what it is, then of a key whether it goes down (2 words), how often, which, its place, its letter
            if not n.value:
                continue
            letter = record[0] == 1 and record[7] and (record[2] or record[5] == 0x12)
            if not letter:
                self.k.ReadConsoleInputW(side, record, 1, self.c.byref(n))
                continue
            if not self.k.ReadConsoleW(side, text, 4095, self.c.byref(n), None):
                return
            if not n.value:
                continue
            now = half + text[:n.value]
            half = now[-1] if "\ud800" <= now[-1] <= "\udbff" else ""   # half a letter: its other half is in the next
            now = now[:len(now) - len(half)]
            if now:
                tell(now.encode("utf-16-le", "surrogatepass").decode("utf-16-le", "replace"))

    # ---- a Unix ----
    def unix(self):
        import termios
        import tty
        fd = sys.stdin.fileno()
        if self.listens:      # what was typed for another program, and came too late for it, is not for this one
            termios.tcflush(fd, termios.TCIFLUSH)
        was = termios.tcgetattr(fd)
        tty.setraw(fd)
        now = termios.tcgetattr(fd)
        now[1] = now[1] | termios.OPOST   # what goes out is left as it was
        termios.tcsetattr(fd, termios.TCSANOW, now)
        self.back = lambda: termios.tcsetattr(fd, termios.TCSAFLUSH, was)

    def read_unix(self, tell):
        import codecs
        import select
        letters = codecs.getincrementaldecoder("utf-8")("replace")
        while True:
            if not self.alive:   # another program has the screen, and its keys
                self.rests.set()
                threading.Event().wait(0.03)
                continue
            self.rests.clear()
            if not select.select([sys.stdin], [], [], 0.2)[0] or not self.alive:
                continue
            now = os.read(sys.stdin.fileno(), 65536)
            if not now:
                return tell(None)   # the terminal is gone
            tell(letters.decode(now))

    def listen(self, tell):
        """Have `tell` called with what is typed, from a thread of its own; with None when the terminal is gone."""
        def reads():
            try:
                (self.read_windows if WINDOWS else self.read_unix)(tell)
            except (OSError, ValueError):
                pass
            tell(None)
        self.listens = True
        threading.Thread(target=reads, daemon=True, name="keys").start()
