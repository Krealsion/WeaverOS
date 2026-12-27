"""own: what a check has that is nobody else's, and how it says what held. Every check imports it first.

`python weaveros.py test` runs the checks (run.py), and gives each a folder, ports and an environment. A check that is
started by hand hands itself to run.py, so that there is one way in which any of them runs. What run.py has to know of
one is a word in its file, which is read and never run:

    CHECK = {"seconds": 40}

- `seconds`: what it takes at most on a PC with nothing else to do. It is ended after PATIENCE times that, and no sooner
  than after two minutes; or after `limit` seconds, where it says so.
- `heavy`: True for one that builds: it takes processors and memory by the handful, so that few of those go side by side.
- `parts`: {name: {...}}, each run by itself and given to the check as its first word. A part says what is other for it.
- `needs`: words of run.NEEDS, for what may not be here: "windows", "linux", "box", "ship", "wsl", "x11", "wayland", "desk", "texts",
  "eyes", "gnome", "person", "root", "git", "history"; and "nothing" for one that
  needs nothing that is built.

A check takes no port, folder or hotkey that it chose: two runs at once would meet on it.
"""
import functools
import os
import socket
import sys
import tempfile
import time

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(REPO, "kit"))
from system import WINDOWS  # noqa: E402

#: How many times as long as on a PC with nothing else to do something is waited for. A busy one is no fault.
PATIENCE = float(os.environ.get("WEAVEROS_CHECK_PATIENCE") or 6)


# ---- ports ----

#: Ports that nothing else is given: below those that Windows (49152) and Linux (32768) hand to whoever asks for any. Each
#: system has its own, as Windows listens at once on every port that is listened on in the Linux beside it (WSL).
PORTS = os.environ.get("WEAVEROS_TEST_PORTS") or ("21000-21899" if WINDOWS else "22000-22899")
EACH = 5


def _taken(port):
    """A socket that has this port, or None when somebody else has it."""
    s = socket.socket()
    try:
        # Linux keeps a port for a minute after its last talk, which is no reason not to listen there; on Windows the same
        # word would let two have one port.
        s.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE if WINDOWS else socket.SO_REUSEADDR, 1)
        s.bind(("127.0.0.1", port))
        s.listen(1)
        return s
    except OSError:
        s.close()
        return None


class Lease:
    """A few ports for one check. The first of them is held for as long as the lease lasts, so that whoever looks for some
    passes these by, also from another run, clone or account; and is let go with the process, however that ends."""

    def __init__(self, among=PORTS, patience=60):
        first, last = map(int, among.split("-"))
        end = time.monotonic() + patience
        while not self._found(first, last):
            if time.monotonic() > end:
                raise SystemExit("no %d ports are free side by side among %s: WEAVEROS_TEST_PORTS=<first>-<last> names others" % (EACH, among))
            time.sleep(1)  # another run has them all, and will be done with some

    def _found(self, first, last):
        for at in range(first, last - EACH + 2, EACH):
            self.guard = _taken(at)
            if not self.guard:
                continue
            others = [_taken(p) for p in range(at + 1, at + EACH)]
            for s in others:
                if s:
                    s.close()
            if all(others):
                self.ports = list(range(at + 1, at + EACH))
                return True
            self.guard.close()
        return False

    def end(self):
        self.guard.close()


_ports = _lease = None


def port():
    """The next port of this check's own."""
    global _ports, _lease
    if _ports is None:
        said = os.environ.get("WEAVEROS_CHECK_PORTS")
        _lease = None if said else Lease()  # by hand in Python: until it ends, and held here, or it would end with this line and give another the same
        _ports = list(map(int, said.split(","))) if said else _lease.ports
    if not _ports:
        raise RuntimeError("a check has %d ports, and this one asks for more" % (EACH - 1))
    return _ports.pop(0)


def number():
    """One from 0 to 179 that no other check has now: it goes by the ports."""
    return (int((os.environ.get("WEAVEROS_CHECK_PORTS") or str(port())).split(",")[0]) // EACH) % 180


def _is_taken(with_, key):
    import ctypes
    u = ctypes.WinDLL("user32")
    got = u.RegisterHotKey(None, 99, with_, 0x6F + key)
    if got:
        u.UnregisterHotKey(None, 99)
    return not got


@functools.cache  # one check has one, also while a terminal of its own holds it
def hotkey():
    """A hotkey for a terminal that is tried: Windows has each once for a whole desk, and some for itself, as Shift+Win+F23."""
    for n in range(number(), number() + 180):
        with_, key = n % 180 // 12 + 1, 13 + n % 12
        if not WINDOWS or not _is_taken(sum(is_ for i, is_ in enumerate((2, 1, 4, 8)) if with_ >> i & 1), key):
            break
    return "+".join([w for i, w in enumerate(("Ctrl", "Alt", "Shift", "Win")) if with_ >> i & 1] + ["F%d" % key])


def folder(name):
    """A new folder. run.py takes it away with all of this check's, or leaves it for a look when the check was red."""
    return os.path.realpath(tempfile.mkdtemp(prefix=name + "-"))


# ---- what held ----

class Check:
    """What held and what did not, a line for each as it is found."""
    hasty = False  # once one is red, nothing after it is waited for longer than it should take

    def __init__(self):
        self.held = self.failed = 0

    def that(self, what, ok, seen=""):
        print(("held    " if ok else "FAILED  ") + what + ("" if ok or not str(seen).strip() else "   (saw: %s)" % str(seen).strip()), flush=True)
        self.held, self.failed = self.held + bool(ok), self.failed + (not ok)
        Check.hasty = Check.hasty or not ok

    def done(self):
        print("%d of %d held" % (self.held, self.held + self.failed), flush=True)
        return 0 if self.failed == 0 and self.held else 1


def _said(what):
    """A line about a wait, with where in the check it stands, and who called that."""
    at, lines = sys._getframe(2), []
    while at and at.f_code.co_name != "<module>":
        if os.path.basename(at.f_code.co_filename) not in ("own.py", "apart.py", "apart_linux.py"):
            lines.append("%s:%d" % (os.path.basename(at.f_code.co_filename), at.f_lineno))
        at = at.f_back
    print(what % " in ".join(lines[:3]), flush=True)


def _late(took, seconds):
    if took > seconds:
        _said("late    %%s came after %.1f s, and %g were meant" % (took, seconds))


def until(test, seconds=10, every=0.1):
    """Whether it comes to hold. `seconds` is what that takes at most on a PC with nothing else to do. On a busy one it is
    waited for longer, and what then came late is said, so that something that became slow is not passed over; and so is what
    never came, as a check that goes on after that waits for the wrong thing."""
    began = time.monotonic()
    while True:
        got = test()
        took = time.monotonic() - began
        if got:
            _late(took, seconds)
            return got
        if took > seconds * (1 if Check.hasty else PATIENCE):
            _said("vain    %%s was waited for, and did not come within %.0f s" % took)
            return got
        time.sleep(every)


def soon(began, seconds):
    """Whether what began then took no longer than that; on a busy PC, not much longer, which is said."""
    took = time.monotonic() - began
    _late(took, seconds)
    return took <= seconds * PATIENCE


def stays(test, seconds, every=0.1):
    """Whether it holds, and goes on to for so long: for what must not happen."""
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if not test():
            return False
        time.sleep(every)
    return bool(test())


def part(parts):
    """(its name, what it is) of the one that this process is to try, of a check in parts."""
    name = sys.argv[1] if len(sys.argv) > 1 else ""
    if name not in parts:
        raise SystemExit("this check has the parts %s" % ", ".join(parts))
    return name, parts[name]


def tried(make, parts):
    """The part this process is to try, with what it needs: `make` gives that by the part's name and by what the part asks
    of it, and is a Check that can end. How the process ends."""
    name, (what, how) = part(parts)
    p = make(name, **how)
    try:
        what(p)
    finally:
        p.end()
    return p.done()


# ---- by hand ----

def _by_hand():
    """A check that somebody starts by its file runs as all of them do."""
    file = getattr(sys.modules.get("__main__"), "__file__", None)
    if not file or os.environ.get("WEAVEROS_CHECK") or os.path.basename(file) in ("run.py", "weaveros.py"):
        return
    sys.path.insert(0, HERE)
    import run
    said = run.said_of(os.path.abspath(file))
    if said and not {"person", "root"} & set(said.get("needs", [])):
        sys.exit(run.by_hand(os.path.abspath(file), sys.argv[1:]))


_by_hand()
