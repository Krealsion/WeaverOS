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
back = "Ctrl+Alt and the key left of the 1 bring it up later on"
python = "python"  # as it is called on a command line
terminal = "weaveros.exe"
session_parts = ("living-session.exe", "living-core.dll", "SDL3.dll", "wasmtime.dll")
keeper = "weaveros-keeper.exe"
folder_parts = (terminal, "SDL3.dll", os.path.join("parts", keeper), os.path.join("parts", "weaveros-root.exe"),
                *(os.path.join("session", each) for each in session_parts))
quiet = {"creationflags": 0x08000000}  # no window of its own

# Where an installer puts a program whose folder is not on the PATH of a window that was open already.
_FILES = os.environ.get("ProgramFiles", r"C:\Program Files")
_USUAL = {"cmake": [os.path.join(_FILES, "CMake", "bin", "cmake.exe")],
          "git": [os.path.join(_FILES, "Git", "cmd", "git.exe")]}
_WINGET = "--exact --accept-source-agreements --accept-package-agreements"
_GET = {
    "git": ("winget install --id Git.Git " + _WINGET, "https://git-scm.com/downloads/win", "about 60 MB"),
    "cmake": ("winget install --id Kitware.CMake " + _WINGET, "https://cmake.org/download", "about 40 MB"),
    "compiler": ("winget install --id Microsoft.VisualStudio.BuildTools " + _WINGET +
                 ' --override "--passive --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"',
                 "https://visualstudio.microsoft.com/downloads, `Build Tools for Visual Studio 2026`, with `Desktop development with C++` ticked",
                 "several GB, and a while"),
    "python": ("winget install --id Python.Python.3.15 " + _WINGET, "https://www.python.org/downloads", "about 30 MB"),
}


def system():
    """(whether WeaverOS runs here, in words)."""
    v = sys.getwindowsversion()
    wide = "64-bit" if sys.maxsize > 2 ** 32 or os.environ.get("PROCESSOR_ARCHITEW6432") else "32-bit"
    machine = os.environ.get("PROCESSOR_ARCHITEW6432") or os.environ.get("PROCESSOR_ARCHITECTURE", "")
    said = "Windows %s, %s" % (11 if v.build >= 22000 else v.major, wide)
    if machine.upper() != "AMD64":
        return False, said + " on %s: WeaverOS runs on 64-bit PCs with an Intel or AMD processor" % (machine or "an unknown processor")
    if v.build < 22000:
        return False, said + ": WeaverOS is made for Windows 11, and tried on nothing older"
    return True, said


def which(program):
    """Its file, also where it was put while this window was open already."""
    return shutil.which(program) or next((f for f in _USUAL.get(program, ()) if os.path.isfile(f)), "")


cmake = (4, 2)  # the first that knows Visual Studio 2026


def compiler():
    """(whether there is one that WeaverOS is built with, in words)."""
    where = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"), "Microsoft Visual Studio", "Installer", "vswhere.exe")
    if not os.path.isfile(where):
        return False, "none is here"
    r = subprocess.run([where, "-products", "*", "-format", "json", "-utf8", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64"],
                       capture_output=True, text=True, encoding="utf-8", timeout=30, **quiet)
    try:
        found = sorted(json.loads(r.stdout or "[]"), key=lambda each: [int(n) for n in each["installationVersion"].split(".")], reverse=True)
    except (ValueError, KeyError):
        return False, "Visual Studio's installer did not say what is here"
    if not found:
        return False, "Visual Studio is here without its C++ tools" if _any_studio(where) else "none is here"
    said = found[0].get("displayName", "Visual Studio")
    if int(found[0]["installationVersion"].split(".")[0]) < 18:
        return False, said + " is here, and WeaverOS takes 2026"
    return True, said


def _any_studio(where):
    r = subprocess.run([where, "-products", "*", "-property", "instanceId"], capture_output=True, text=True, timeout=30, **quiet)
    return bool(r.stdout.strip())


def get(what):
    """(the line that installs it or "", where a person gets it, how much it is)."""
    line, page, size = _GET[what]
    return (line if shutil.which("winget") else ""), page, size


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
