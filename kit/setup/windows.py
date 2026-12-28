"""windows: what the setup asks of Windows. `linux.py` answers the same questions there; `look.py` and `setup.py` know
neither system by name."""
import ctypes
import json
import os
import shutil
import subprocess
import sys

name = "Windows"
shell = "PowerShell"
back = "Ctrl+Alt+W brings it up later on"
python = "python"  # as it is called on a command line
terminal = "weaveros.exe"
session_parts = ("living-session.exe", "living-core.dll", "SDL3.dll", "wasmtime.dll")
keeper = "weaveros-keeper.exe"
folder_parts = (terminal, "SDL3.dll", os.path.join("parts", keeper), os.path.join("parts", "weaveros-root.exe"),
                *(os.path.join("session", each) for each in session_parts))
quiet = {"creationflags": 0x08000000}  # no window of its own

def system():
    """(whether it was tried on such a PC, in words). What was not is said, and is no reason to stop: whoever sits here decides."""
    v = sys.getwindowsversion()
    wide = "64-bit" if sys.maxsize > 2 ** 32 or os.environ.get("PROCESSOR_ARCHITEW6432") else "32-bit"
    machine = os.environ.get("PROCESSOR_ARCHITEW6432") or os.environ.get("PROCESSOR_ARCHITECTURE", "")
    said = "Windows %s, %s" % (11 if v.build >= 22000 else v.major, wide)
    if machine.upper() != "AMD64":
        return False, said + " on %s: it was tried on 64-bit PCs with an Intel or AMD processor alone, and may not build or run here" % (machine or "an unknown processor")
    if v.build < 22000:
        return False, said + (": older than version 1809, which has something that WeaverOS calls. It will most likely not open" if v.build < 17763 else ": it was tried on Windows 11 alone. It may well run here, and something may look or work otherwise")
    return True, said


def who_listens(port):
    """The process that listens on this port, as (its number, its program), or None."""
    r = subprocess.run(["netstat", "-ano", "-p", "TCP"], capture_output=True, text=True, errors="replace", timeout=30, **quiet)
    for line in r.stdout.splitlines():
        part = line.split()
        # The state's name is in Windows' own language; who listens has nobody at the other end.
        if len(part) == 5 and part[0] == "TCP" and part[1].rsplit(":", 1)[-1] == str(port) and part[2].endswith(":0"):
            return int(part[4]), program_of(int(part[4]))
    return None


def program_of(pid):
    """The file name of the program that runs as this process, in small letters, or "" when none does."""
    if not pid or pid < 0:
        return ""
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.OpenProcess.restype = ctypes.c_void_p
    h = k.OpenProcess(0x1000 | 0x100000, False, pid)
    if not h:
        return ""
    try:
        size, out = ctypes.c_uint32(2000), ctypes.create_unicode_buffer(2000)
        over = k.WaitForSingleObject(ctypes.c_void_p(h), 0) == 0  # its number lives on while somebody holds it
        if over or not k.QueryFullProcessImageNameW(ctypes.c_void_p(h), 0, out, ctypes.byref(size)):
            return ""
        return os.path.basename(out.value).lower()
    finally:
        k.CloseHandle(ctypes.c_void_p(h))


def held(file):
    """Whether a program holds this file for itself, as a session holds `session.lock` in its home for as long as it runs."""
    try:
        with open(file, "rb"):
            return False
    except PermissionError:
        return True
    except OSError:
        return False


def blocked(file):
    """Whether Windows has marked it as come from elsewhere, and asks before it opens it."""
    try:
        with open(file + ":Zone.Identifier", encoding="utf-8", errors="replace") as f:
            return "ZoneId=3" in f.read() or "ZoneId=4" in f.read()
    except OSError:
        return False


def open_apart(file, env):
    """Open a program with a window, which goes on when this ends."""
    subprocess.Popen([file], env=env, cwd=os.path.dirname(file), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                     creationflags=0x00000008 | 0x00000200, close_fds=True)


def colours():
    """Let this window understand colours; false where it cannot."""
    k = ctypes.windll.kernel32
    out, mode = k.GetStdHandle(-11), ctypes.c_uint32()
    return bool(k.GetConsoleMode(out, ctypes.byref(mode)) and k.SetConsoleMode(out, mode.value | 4))


def ticks():
    """(there, not yet there, broken, not needed): the font of an old console has no tick, but one that looks like it."""
    return ("\u2713", "\u25cb", "\u2717", "\u00b7") if os.environ.get("WT_SESSION") else ("\u221a", "o", "x", "\u00b7")
