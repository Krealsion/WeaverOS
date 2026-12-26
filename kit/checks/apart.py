"""A program's real window on a Windows desktop of its own, which is never shown: nobody sees it, and it
is typed into by messages of ours. What the terminal shows is read from the file it
writes when `WEAVEROS_TERMINAL_TOLD` names one; only then does it take keys sent to it, since on a desktop
that is not shown no window ever has the keyboard."""
import ctypes as C
import ctypes.wintypes as W
import json
import msvcrt
import os
import subprocess
import time
from concurrent.futures import ThreadPoolExecutor

import own

u = C.WinDLL("user32", use_last_error=True)
k = C.WinDLL("kernel32", use_last_error=True)


class _Startup(C.Structure):
    _fields_ = [("cb", W.DWORD), ("_r", W.LPWSTR), ("desktop", W.LPWSTR), ("title", W.LPWSTR)] + [
        (n, W.DWORD) for n in ("x", "y", "xs", "ys", "xc", "yc", "fill", "flags")] + [
        ("show", W.WORD), ("_r2", W.WORD), ("_r3", C.c_void_p), ("i", W.HANDLE), ("o", W.HANDLE), ("e", W.HANDLE)]


class _Process(C.Structure):
    _fields_ = [("process", W.HANDLE), ("thread", W.HANDLE), ("pid", W.DWORD), ("tid", W.DWORD)]


_EACH = C.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
u.CreateDesktopW.restype = W.HANDLE
u.CreateDesktopW.argtypes = [W.LPCWSTR, C.c_void_p, C.c_void_p, W.DWORD, W.DWORD, C.c_void_p]
u.EnumDesktopWindows.argtypes = [W.HANDLE, _EACH, W.LPARAM]
u.PostMessageW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]
u.CloseDesktop.argtypes = [W.HANDLE]
u.FindWindowExW.restype, u.FindWindowExW.argtypes = W.HWND, [W.HWND, W.HWND, W.LPCWSTR, W.LPCWSTR]
u.SendMessageW.argtypes = [W.HWND, W.UINT, W.WPARAM, C.c_void_p]
u.SetThreadDesktop.argtypes = [W.HANDLE]
a = C.WinDLL("advapi32", use_last_error=True)


class _Security(C.Structure):
    _fields_ = [("size", W.DWORD), ("sd", C.c_void_p), ("inherit", W.BOOL)]


class _Label(C.Structure):
    _fields_ = [("sid", C.c_void_p), ("attributes", W.DWORD)]


k.GetCurrentProcess.restype = W.HANDLE
a.OpenProcessToken.argtypes = [W.HANDLE, W.DWORD, C.POINTER(W.HANDLE)]
a.DuplicateTokenEx.argtypes = [W.HANDLE, W.DWORD, C.c_void_p, C.c_int, C.c_int, C.POINTER(W.HANDLE)]
a.SetTokenInformation.argtypes = [W.HANDLE, C.c_int, C.c_void_p, W.DWORD]
a.CreateProcessAsUserW.argtypes = [W.HANDLE, W.LPCWSTR, W.LPWSTR, C.c_void_p, C.c_void_p, W.BOOL, W.DWORD, C.c_void_p, W.LPCWSTR, C.c_void_p, C.c_void_p]
a.ConvertStringSecurityDescriptorToSecurityDescriptorW.argtypes = [W.LPCWSTR, W.DWORD, C.POINTER(C.c_void_p), C.c_void_p]
a.ConvertStringSidToSidW.argtypes = [W.LPCWSTR, C.POINTER(C.c_void_p)]
# SDL's numbers for keys, which are the keyboard's own.
ENTER, ESCAPE, BACK, TAB, A, E, L, UP, CTRL, SHIFT = 40, 41, 42, 43, 4, 8, 15, 82, 224, 225
D, W_KEY, DOWN, ALT = 7, 26, 81, 226


LETTER_BY_LETTER = os.environ.get("WEAVEROS_CHECK_KEYS") == "each"  # longer words too: slower, and as somebody types them
KEYS = {**{c: (4 + i, 0) for i, c in enumerate("abcdefghijklmnopqrstuvwxyz")}, **{c: (30 + i, 0) for i, c in enumerate("1234567890")}, **{c: (45 + i, 0) for i, c in enumerate("-=[]\\")},
        **{c: (51 + i, 0) for i, c in enumerate(";'`,./")}, " ": (44, 0), **{c: (4 + i, 1) for i, c in enumerate("ABCDEFGHIJKLMNOPQRSTUVWXYZ")}, **{c: (30 + i, 1) for i, c in enumerate("!@#$%^&*()")},
        **{c: (45 + i, 1) for i, c in enumerate("_+{}|")}, **{c: (51 + i, 1) for i, c in enumerate(":\"~<>?")}}  # a US keyboard's: which key, and whether with Shift


def keyed(letter):
    """What a keyboard says for it: Shift where it wants that, the key, which says no letter yet, and then what it writes. What no key
    of it writes comes as words alone, as an input method gives them."""
    code, shift = KEYS.get(letter, (0, 0))
    if not code:
        return [(1, letter)]
    return [(2, "225 1 0 1")] * shift + [(2, "%d 1 0 %d" % (code, shift)), (1, letter), (2, "%d 0 0 %d" % (code, shift))] + [(2, "225 0 0 0")] * shift


class _Data(C.Structure):
    _fields_ = [("what", C.c_void_p), ("size", W.DWORD), ("at", C.c_char_p)]


def on_screen(folder):
    """The titles of the windows that a person sees at this PC, of programs that run from this folder."""
    import hold
    u.OpenDesktopW.restype, u.OpenDesktopW.argtypes = W.HANDLE, [W.LPCWSTR, W.DWORD, W.BOOL, W.DWORD]
    seen, said, desk = [], hold.everybody(), u.OpenDesktopW("Default", 0, False, 0x0041)

    def each(w, _):
        owner, title = W.DWORD(), C.create_unicode_buffer(300)
        u.GetWindowThreadProcessId(W.HWND(w), C.byref(owner))
        if u.IsWindowVisible(W.HWND(w)) and os.path.normcase(said.get(owner.value, "").split("\n")[-1]).startswith(os.path.normcase(folder)):
            u.GetWindowTextW(W.HWND(w), title, 300)
            seen.append(title.value)
        return True
    u.EnumDesktopWindows(desk, _EACH(each), 0)
    u.CloseDesktop(desk)
    return seen


class Desktop:
    def __init__(self, name, for_low=False):
        """`for_low`: a program at Low integrity gets onto it too, as it does onto a person's own."""
        may = None
        if for_low:
            sd = C.c_void_p()
            a.ConvertStringSecurityDescriptorToSecurityDescriptorW("D:(A;;GA;;;WD)S:(ML;;NW;;;LW)", 1, C.byref(sd), None)
            may = C.byref(_Security(C.sizeof(_Security), sd, False))
        self.name, self.handle = name, u.CreateDesktopW(name, None, None, 0, 0x10000000 if for_low else 0x01FF, may)
        if not self.handle:
            raise OSError("no desktop could be made: Windows' error %d" % C.get_last_error())
        # A window hears only what a thread of its own desktop sends it.
        self.there = ThreadPoolExecutor(1, initializer=lambda: u.SetThreadDesktop(self.handle))

    def start(self, args, env=None, out=os.devnull, console=False, cwd=None):
        """Start it there; (process handle, pid, thread id). `console`: with a console of its own, and what it
        says in that."""
        with open(out, "wb") as f:
            os.set_handle_inheritable(msvcrt.get_osfhandle(f.fileno()), True)
            s, p = _Startup(), _Process()
            s.cb, s.desktop, s.flags = C.sizeof(_Startup), self.name, 0 if console else 0x100
            s.o = s.e = None if console else msvcrt.get_osfhandle(f.fileno())
            # What has a real window here has it by the system's own driver, whatever whoever runs this has set for others.
            block = "\0".join("%s=%s" % kv for kv in {**os.environ, **(env or {})}.items() if kv[0].upper() != "SDL_VIDEO_DRIVER") + "\0\0"
            if not k.CreateProcessW(None, C.create_unicode_buffer(subprocess.list2cmdline(args)), None, None, not console, 0x410 if console else 0x400,
                                    C.create_unicode_buffer(block), cwd, C.byref(s), C.byref(p)):
                raise OSError("it could not be started: Windows' error %d" % C.get_last_error())
        return p.process, p.pid, p.tid

    def start_low(self, args):
        """The same at Low integrity: what a program with fewer rights than another can do to it."""
        t, d, sid = W.HANDLE(), W.HANDLE(), C.c_void_p()
        a.OpenProcessToken(k.GetCurrentProcess(), 0xF01FF, C.byref(t))
        a.DuplicateTokenEx(t, 0xF01FF, None, 2, 1, C.byref(d))
        a.ConvertStringSidToSidW("S-1-16-4096", C.byref(sid))
        label = _Label(sid, 0x20)
        s, p = _Startup(), _Process()
        s.cb, s.desktop = C.sizeof(_Startup), self.name
        if not (a.SetTokenInformation(d, 25, C.byref(label), C.sizeof(label)) and
                a.CreateProcessAsUserW(d, None, C.create_unicode_buffer(subprocess.list2cmdline(args)), None, None, False, 0x08000000, None, None, C.byref(s), C.byref(p))):
            raise OSError("it could not be started at Low: Windows' error %d" % C.get_last_error())
        return p.process, p.pid

    def windows(self, pid):
        """(handle, title, shown, its rectangle) of each window of the process."""
        found = []

        def each(w, _):
            owner, title, box = W.DWORD(), C.create_unicode_buffer(200), W.RECT()
            u.GetWindowThreadProcessId(w, C.byref(owner))
            if owner.value == pid:
                u.GetWindowTextW(w, title, 200)
                u.GetWindowRect(w, C.byref(box))
                found.append((w, title.value, bool(u.IsWindowVisible(w)), (box.left, box.top, box.right, box.bottom)))
            return True
        u.EnumDesktopWindows(self.handle, _EACH(each), 0)
        return found

    def close(self):
        self.there.shutdown()
        u.CloseDesktop(self.handle)


class Seat:
    """One terminal, in a data folder and with a session's home of its own."""

    def __init__(self, program, data, home, desktop, name="1", more=()):
        self.program, self.data, self.home, self.desktop = program, data, home, desktop
        self.told = os.path.join(data, "told-%s.json" % name)
        self.out = os.path.join(data, "terminal-%s.txt" % name)
        self.env = {"WEAVEROS_DATA": data, "WEAVEROS_HOME": home, "WEAVEROS_TERMINAL_TOLD": self.told,
                    "WEAVEROS_SET_START_SESSION": "no"}  # what a keeper starts is on the desktop of whoever is logged on
        self.more = list(more)
        self.process = self.pid = self.tid = None

    def start(self):
        if os.path.exists(self.told):
            os.remove(self.told)
        self.process, self.pid, self.tid = self.desktop.start([self.program, "--silent", *self.more], self.env, self.out)
        self.until(lambda: self.window() and self.shows(), 15)
        time.sleep(0.4)  # an Enter in the first moment is not taken
        return self

    def start_program(self):
        """The same, for a program in a window of its own (`more` begins with --run)."""
        self.process, self.pid, self.tid = self.desktop.start([self.program, "--silent", *self.more], self.env, self.out)
        return self.until(lambda: self.window() and self.shows(), 15)

    def again(self, *words):
        """The same program started once more, as a person does it; what it ended with, or None when it goes on."""
        process, _, _ = self.desktop.start([self.program, *words], self.env)
        code = W.DWORD()
        if k.WaitForSingleObject(W.HANDLE(process), 8000) != 0:
            k.TerminateProcess(W.HANDLE(process), 1)
            return None
        k.GetExitCodeProcess(W.HANDLE(process), C.byref(code))
        return code.value

    def resize(self, wide, tall):
        w = self.window()[0]
        self.desktop.there.submit(lambda: u.SetWindowPos(W.HWND(w), None, 0, 0, wide, tall, 0x0016)).result()

    def window(self):
        for w in self.desktop.windows(self.pid):
            if w[1] == "WeaverOS" or w[1].startswith("WeaverOS: "):
                return w
        return None

    def shown(self):
        w = self.window()
        return bool(w and w[2])

    def became_another(self, seconds=30):
        """Another terminal took this one's place (`restart`): from now on it is the one that is meant."""
        was = self.process
        if not self.until(lambda: self.shows().get("process") not in (None, self.pid), seconds):
            return False
        self.pid = self.shows()["process"]
        self.process = k.OpenProcess(0x100000 | 0x1000 | 1, False, self.pid)  # to wait for it, to ask about it, to end it
        w = self.window()
        self.tid = u.GetWindowThreadProcessId(W.HWND(w[0]), None) if w else None
        time.sleep(0.5)  # an Enter in the first moment is not taken
        return k.WaitForSingleObject(W.HANDLE(was), 5000) == 0

    def running(self):
        return self.process is not None and k.WaitForSingleObject(W.HANDLE(self.process), 0) == 0x102

    def shows(self):
        for _ in range(20):
            try:
                with open(self.told, encoding="utf-8") as f:
                    return json.load(f)
            except (OSError, ValueError):
                time.sleep(0.01)
        return {}

    def until(self, test, seconds=8):
        return bool(own.until(test, seconds, 0.03))

    def ear(self):
        """The window that is never shown and hears the hotkey, a second start, and us."""
        def find():
            w = None
            while True:
                w = u.FindWindowExW(W.HWND(-3), w, None, None)
                if not w:
                    return None
                owner, name = W.DWORD(), C.create_unicode_buffer(100)
                u.GetWindowThreadProcessId(w, C.byref(owner))
                u.GetClassNameW(w, name, 100)
                if owner.value == self.pid and name.value.startswith("WeaverOS terminal"):
                    return w
        return self.desktop.there.submit(find).result()

    def send(self, what, words):
        """What the terminal takes from a check: 1 words, 2 a key, 3 the mouse, 4 and 5 which window has the keys. One letter alone
        comes as a keyboard gives it, the key first and what it writes behind it: a fault that only a person had was not seen else."""
        if what == 1 and (len(words) == 1 or LETTER_BY_LETTER):
            return self.at_once(*(part for letter in words for part in keyed(letter)))
        self.at_once((what, words))

    def at_once(self, *all_):
        """Several of these, one right behind the other: they come in one step, as what a person does in a slow one."""
        w, data = self.ear(), [(what, words.encode("utf-8")) for what, words in all_]
        self.desktop.there.submit(lambda: [u.SendMessageW(w, 0x4A, 0, C.byref(_Data(what, len(d), d))) for what, d in data]).result()

    def key(self, code, *with_, again=0, up=True):
        """A key down and up, with others held; `again`: it repeats so often, as one that is held does."""
        mods = (0x40 if CTRL in with_ else 0) | (1 if SHIFT in with_ else 0) | (0x100 if ALT in with_ else 0)
        for m in with_:
            self.send(2, "%d 1 0 %d" % (m, mods))
        time.sleep(0.05 if with_ else 0)  # no hand is quicker than a frame
        for i in range(1 + again):
            self.send(2, "%d 1 %d %d" % (code, i > 0, mods))
        time.sleep(0.05 if with_ else 0)
        for c in ([code] if up else []) + list(reversed(with_)):
            self.send(2, "%d 0 0 0" % c)

    def windows(self):
        """Every window of it that can be seen, by its title: a place may have one of its own."""
        all_ = {}

        def look():
            def one(h, _):
                owner, name, r = W.DWORD(), C.create_unicode_buffer(300), W.RECT()
                u.GetWindowThreadProcessId(W.HWND(h), C.byref(owner))
                if owner.value == self.pid and u.IsWindowVisible(W.HWND(h)):
                    u.GetWindowTextW(W.HWND(h), name, 300)
                    u.GetWindowRect(W.HWND(h), C.byref(r))
                    all_[name.value] = (h, (r.left, r.top, r.right, r.bottom))
                return True
            each = C.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)(one)
            u.EnumDesktopWindows(W.HANDLE(u.GetThreadDesktop(k.GetCurrentThreadId())), each, 0)
        self.desktop.there.submit(look).result()
        return all_

    def tell_window(self, window, message, a=0, rect=None):
        """What Windows itself says to a window as a hand moves, pulls or closes it."""
        r = W.RECT(*rect) if rect else None
        self.desktop.there.submit(lambda: u.SendMessageW(W.HWND(window), message, W.WPARAM(a), C.byref(r) if r else None)).result()
        return (r.left, r.top, r.right, r.bottom) if r else None

    def put_window(self, window, x, y, w, h):
        self.desktop.there.submit(lambda: u.SetWindowPos(W.HWND(window), None, x, y, w, h, 0x14)).result()

    def click(self, x, y, button=1):
        """A button down and up there, in the window's own pixels: 1 the left one, 3 the right."""
        for down in (-1, 1, 0):
            self.send(3, "%d %d %d %d" % (x, y, down, button))
            time.sleep(0.05)

    def point(self, x, y):
        self.send(3, "%d %d -1" % (x, y))

    def pull(self, x, y, to_x, to_y):
        """The left button down there, the mouse to there, and up."""
        self.send(3, "%d %d -1" % (x, y))
        self.send(3, "%d %d 1" % (x, y))
        for i in range(1, 6):
            time.sleep(0.04)
            self.send(3, "%d %d -1" % (x + (to_x - x) * i / 5, y + (to_y - y) * i / 5))
        time.sleep(0.04)
        self.send(3, "%d %d 0" % (to_x, to_y))

    def type(self, words):
        self.send(1, words)
        self.until(lambda: self.shows().get("line", "").endswith(words.replace("\r", "")))

    def how_it_is(self):
        """Whether it lives, moves and is shown, for a check that failed."""
        def spent():
            t = [W.FILETIME() for _ in range(4)]
            k.GetProcessTimes(W.HANDLE(self.process), *map(C.byref, t))
            return sum(x.dwHighDateTime << 32 | x.dwLowDateTime for x in t[2:]) / 1e7
        if not self.process:
            return "not started"
        if not self.running():
            return "it has ended"
        before = spent()
        time.sleep(0.3)
        try:
            age = "%.1f s ago" % (time.time() - os.path.getmtime(self.told))
        except OSError:
            age = "never"
        with open(self.out, encoding="utf-8", errors="replace") as f:
            said = f.read().strip()
        return "shown: %s; it last said something new %s; %.0f%% of a processor%s" % (self.shown(), age, 100 * (spent() - before) / 0.3, "; " + said if said else "")

    def clear(self):
        """The line emptied: all of it chosen, and taken out."""
        self.key(A, CTRL)
        self.key(BACK)
        self.until(lambda: not self.shows().get("line"))

    def empty_card(self):
        """What was typed on the card, taken out."""
        self.key(A, CTRL)
        self.key(BACK)
        time.sleep(0.1)

    def let_in(self):
        return self.shows().get("standing", "").endswith("\u00b7  connected")

    def row(self):
        return self.shows().get("row", "")

    def said(self):
        return self.shows().get("said", "")

    def gives(self, words):
        """Type a line and enter it once the row says something of it."""
        self.type(words)
        # An Enter in the first moment is not taken, and on a busy PC that begins late: when the window has the keyboard.
        self.until(lambda: self.row() and "asking the session" not in self.row() and self.shows().get("enter"))
        self.key(ENTER)

    def enter(self, words, sees=None, seconds=10):
        """The same; whether `sees` then came up after it."""
        before = len(self.said())
        self.gives(words)
        return self.until(lambda: (sees or words.split("\n")[0]) in self.said()[before:], seconds)

    def hotkey(self):
        """As Windows says that the hotkey was pressed."""
        w = self.ear()
        self.desktop.there.submit(lambda: u.PostMessageW(w, 0x312, 1, 0)).result()

    def end(self):
        if self.running():
            k.TerminateProcess(W.HANDLE(self.process), 0)
            k.WaitForSingleObject(W.HANDLE(self.process), 5000)
