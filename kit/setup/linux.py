"""linux: what the setup asks of Linux, by the names that `windows.py` has for it. The looks and their words are the
same in both.

The session runs on Linux, and the terminal, which the setup ends with, does not yet: so `system` sends whoever asks to
the page that says how the rest is put up, until it does."""
import os
import re
import shutil
import subprocess
import sys

name = "Linux"
shell = "a terminal"
key = "Ctrl+Alt and the key left of the 1"
terminal = "weaveros"
session_parts = ("living-session", "living-core.so", "libwasmtime.so", "weaveros-ask")
keeper = "weaveros-keeper"
folder_parts = (terminal, os.path.join("parts", keeper), *(os.path.join("session", each) for each in session_parts))
quiet = {}
runs = False  # true once the terminal does

_WITH = [("apt-get", "sudo apt-get install -y "), ("dnf", "sudo dnf install -y "), ("pacman", "sudo pacman -S --needed "), ("zypper", "sudo zypper install -y ")]
_CALLED = {
    "git": ("git", "git", "git", "git"),
    "cmake": ("cmake", "cmake", "cmake", "cmake"),
    "compiler": ("g++-14 libsdl3-dev", "gcc-c++ SDL3-devel", "gcc sdl3", "gcc14-c++ SDL3-devel"),
    "python": ("python3", "python3", "python", "python3"),
}
_PAGE = {"git": "https://git-scm.com/downloads/linux", "cmake": "https://cmake.org/download", "compiler": "https://gcc.gnu.org/install/binaries.html",
         "python": "https://www.python.org/downloads"}


def system():
    called = "Linux"
    try:
        with open("/etc/os-release", encoding="utf-8") as f:
            called = dict(line.rstrip().split("=", 1) for line in f if "=" in line).get("PRETTY_NAME", "Linux").strip('"')
    except OSError:
        pass
    if os.uname().machine != "x86_64":
        return False, "%s on %s: WeaverOS runs on 64-bit PCs with an Intel or AMD processor" % (called, os.uname().machine)
    return runs, called + ("" if runs else ": the terminal is not on Linux yet, and docs/linux.md says how the rest of WeaverOS is put up there")


def which(program):
    return shutil.which(program) or ""


def compiler():
    for each in ("g++-15", "g++-14", "g++", "clang++"):
        if not shutil.which(each):
            continue
        said = subprocess.run([each, "--version"], capture_output=True, text=True, timeout=30).stdout.splitlines()
        major = re.search(r"\b(\d+)\.\d+", said[0]) if said else None
        if major and int(major.group(1)) >= (18 if "clang" in each else 14):
            return True, "%s %s" % (each, major.group(0))
    return False, "no GCC 14 or newer is here"


def get(what):
    for i, (program, line) in enumerate(_WITH):
        if shutil.which(program):
            return line + _CALLED[what][i], _PAGE[what], "from your system's packages"
    return "", _PAGE[what], ""


def who_listens(port):
    try:
        with open("/proc/net/tcp", encoding="ascii") as f:
            rows = [line.split() for line in f.readlines()[1:]]
    except OSError:
        return None
    for row in rows:
        if row[3] != "0A" or int(row[1].rsplit(":", 1)[1], 16) != port:
            continue
        for pid in filter(str.isdigit, os.listdir("/proc")):
            try:
                if any(os.readlink("/proc/%s/fd/%s" % (pid, fd)) == "socket:[%s]" % row[9] for fd in os.listdir("/proc/%s/fd" % pid)):
                    return int(pid), program_of(int(pid))
            except OSError:
                continue  # another account's
        return 0, ""
    return None


def program_of(pid):
    try:
        return os.path.basename(os.readlink("/proc/%d/exe" % pid)).lower() if pid and pid > 0 else ""
    except OSError:
        return ""


def held(file):
    import fcntl  # Windows has none, where this file is read too
    try:
        with open(file, "rb") as f:
            fcntl.flock(f, fcntl.LOCK_SH | fcntl.LOCK_NB)
            return False
    except BlockingIOError:
        return True
    except OSError:
        return False


def blocked(file):
    return os.path.isfile(file) and not os.access(file, os.X_OK)


def open_apart(file, env):
    subprocess.Popen([file], env=env, cwd=os.path.dirname(file), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)


def colours():
    return sys.stdout.isatty() and os.environ.get("TERM", "dumb") != "dumb"


def ticks():
    return "\u2713", "\u25cb", "\u2717", "\u00b7"
