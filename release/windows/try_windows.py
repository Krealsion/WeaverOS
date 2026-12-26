"""try_windows: the WeaverOS that is handed out, started ten times, each time with an application's window open for some
seconds; whether the session is the same process at the end of them. `python weaveros.py release` runs it on what it made:

    python release/windows/try_windows.py dist/weaveros-<v>-windows-x64-setup.exe        put in, and taken out again
    python release/windows/try_windows.py dist/weaveros-<v>-windows-x64.zip              the same files, and nothing is installed

The checks run without a window (kit/checks), and so without the graphics driver, which has threads of its own in the
session. The windows are on a desktop that is not shown. It says which graphics driver it was, as it says nothing of
another maker's.

What goes wrong between a session and a driver goes wrong now and then: the one that this was made for (64 KB kept back of
every thread's stack, also of the driver's, which have 128) ended three starts of eight, and none of the eight before
them. Ten starts that hold are no proof. So it also measures, in the session as it runs, what is kept back of each stack.
"""
import argparse
import ctypes
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from try_installer import ID, QUIET, UNINSTALL, Life, keys  # noqa: E402  (it adds kit/checks to the path)
import apart  # noqa: E402
import own  # noqa: E402
from trial import Check, until  # noqa: E402

DRIVERS = {"nvwgf2umx": "NVIDIA", "nvldumdx": "NVIDIA", "atidxx64": "AMD", "amdxx64": "AMD", "igd10": "Intel", "igdumdim": "Intel", "igc64": "Intel", "d3d10warp": "Windows' own, with no graphics card"}


def installed():
    return ID in keys(UNINSTALL)


def log_of(life):
    try:
        with open(os.path.join(life.home, "keeper.log"), encoding="utf-8", errors="replace") as f:
            return f.read().splitlines()
    except OSError:
        return []


def number(life):
    m = re.search(r"pid (\d+)", life.keeper())
    return int(m.group(1)) if m else 0


def window(life, pid):
    return any(title.startswith("first-steps") and shown for _, title, shown, *_ in life.desktop.windows(pid))


def drivers(pid):
    """Whose graphics driver is in this process."""
    said = subprocess.run(["tasklist", "/FI", "PID eq %d" % pid, "/M", "/FO", "CSV", "/NH"], capture_output=True, text=True, errors="replace", **QUIET).stdout.lower()
    return sorted({maker for name, maker in DRIVERS.items() if name in said})


def cramped(pid):
    """[(what a thread of this process has for its stack, what is kept back of it)] of those that have too little left, and how
    many it has looked at. A thread says both in its own block (TEB): the ends of its stack, and SetThreadStackGuarantee's."""
    k, nt, found, looked = ctypes.WinDLL("kernel32"), ctypes.WinDLL("ntdll"), [], 0
    k.OpenProcess.restype = k.OpenThread.restype = k.CreateToolhelp32Snapshot.restype = ctypes.c_void_p
    process, all_of_them = ctypes.c_void_p(k.OpenProcess(0x0410, False, pid)), ctypes.c_void_p(k.CreateToolhelp32Snapshot(4, 0))
    row = (ctypes.c_uint32 * 7)(28)  # THREADENTRY32: its size, -, the thread, its process, ...

    def read(at, kind):
        value, got = kind(), ctypes.c_size_t()
        return value.value if k.ReadProcessMemory(process, ctypes.c_void_p(at), ctypes.byref(value), ctypes.sizeof(value), ctypes.byref(got)) else 0
    more = k.Thread32First(all_of_them, row)
    while more:
        if row[3] == pid:
            thread, about = ctypes.c_void_p(k.OpenThread(0x0040, False, row[2])), (ctypes.c_uint64 * 6)()
            if thread.value and nt.NtQueryInformationThread(thread, 0, about, 48, None) == 0 and about[1]:
                high, low, kept = read(about[1] + 0x08, ctypes.c_uint64), read(about[1] + 0x1478, ctypes.c_uint64), read(about[1] + 0x1748, ctypes.c_uint32)
                looked += bool(high and low)
                if high and low and kept * 8 > high - low:
                    found.append((high - low, kept))
            k.CloseHandle(thread)
        more = k.Thread32Next(all_of_them, row)
    k.CloseHandle(all_of_them), k.CloseHandle(process)
    return found, looked


def fell(life, since):
    return [line[20:] for line in log_of(life)[since:] if " ended after " in line]


def stopped(life):
    """`stop`, and all of it written down; how the session ended, where that was not because of it."""
    since = len(log_of(life))
    life.seat.enter("stop")
    if not until(lambda: any("the keeper ends" in line for line in log_of(life)[since:]), 30):
        return "`stop` did not end it"
    return next((how for how in fell(life, since) if "asked to end by" not in how), None)


def look(life, since, seconds):
    """The session that was started a moment ago: (what went wrong or None, whose drivers it had, cramped() of it)."""
    if not until(lambda: fell(life, since) or (number(life) and window(life, number(life))), 40):
        return "no window came up", [], ([], 0)
    pid = number(life)
    whose, stacks = drivers(pid) if pid else [], ([], 0)
    end = time.monotonic() + seconds
    while time.monotonic() < end and not fell(life, since):
        time.sleep(0.25)
        stacks = max(stacks, cramped(pid) if pid else stacks, key=lambda s: (len(s[0]), s[1]))
    if fell(life, since):
        return fell(life, since)[0], whose, stacks
    if number(life) != pid:
        return "the session was process %d, and is %d" % (pid, number(life)), whose, stacks
    return None if window(life, pid) else "the window is gone", whose, stacks


def main(words=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("what", help="the installer, or the .zip")
    p.add_argument("--times", type=int, default=10)
    p.add_argument("--seconds", type=float, default=6, help="how long the window is open each time (default: %(default)s)")
    p.add_argument("--port", type=int, default=0)
    p.add_argument("--in", dest="top", default=None, help="the folder to make its own folder in (default: the one for what is temporary)")
    a = p.parse_args(words)
    what = os.path.abspath(a.what)
    if what.endswith(".exe") and installed():
        print("WeaverOS is installed for this account, and this would take it out: try the .zip instead, which has the same files")
        return 2
    c, top = Check(), os.path.realpath(tempfile.mkdtemp(prefix="weaveros-windows-", dir=a.top))
    life = Life(top, a.port or own.port(), windows=True)
    t, went, whose, least, most = life.seat, [], set(), [], 0
    t.env["WEAVEROS_SET_START_SESSION"] = "yes"
    try:
        if what.endswith(".exe"):
            c.that("it goes in", life.put_in(what) == 0 and not life.whole(), life.whole()[:5] if os.path.isdir(life.app) else "no folder")
        else:
            with zipfile.ZipFile(what) as z:  # with one folder in it, WeaverOS
                z.extractall(os.path.dirname(life.app))
        t.start()
        t.until(lambda: "What is your name?" in t.shows().get("card", "") and "(waits)" not in t.shows()["card"], 10)
        t.key(apart.ENTER)
        t.until(lambda: "Where do you want to begin?" in t.shows()["card"] and "(waits)" not in t.shows()["card"], 20)
        t.key(apart.TAB), t.until(lambda: "| first-steps |" in t.shows()["card"])  # past the tour
        t.key(apart.ENTER)
        for n in range(a.times):
            since = 0
            if n:
                if not t.shown():
                    t.hotkey(), t.until(t.shown)
                went[-1] = went[-1] or stopped(life)
                since = len(log_of(life))
                t.enter("start")
            wrong, whom, (tight, looked) = look(life, since, a.seconds)
            whose, least, most = whose | set(whom), max(least, tight, key=len), max(most, looked)
            went.append(wrong)
            print("  %2d  %s" % (n + 1, "still the same" if wrong is None else wrong), flush=True)
        c.that("a session with a window is the same process after %g seconds, %d times of %d" % (a.seconds, went.count(None), len(went)), went and not any(went), [w for w in went if w][:2])
        c.that("each of its threads, the driver's too, has its stack to itself, but for an eighth at most (%d looked at)" % most, most and not least,
               ["%d KB kept back of %d" % (kept // 1024, size // 1024) for size, kept in least[:6]])
        c.that("with a graphics driver in it: %s" % (", ".join(sorted(whose)) or "none that is known here"), whose)
    finally:
        life.end()
        time.sleep(0.5)
        shutil.rmtree(top, ignore_errors=True)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
