"""linux: what the setup asks of Linux, by the names that `windows.py` has for it. The looks and their words are the
same in both."""
import os
import re
import shutil
import subprocess
import sys

name = "Linux"
shell = "a terminal"
back = "Started again it comes up, and `weaveros --show` is for a key of your desktop's (docs/linux.md)"
python = "python3"  # as it is called on a command line
terminal = "weaveros"
session_parts = ("living-session", "living-core.so", "libwasmtime.so", "weaveros-ask")
keeper = "weaveros-keeper"
folder_parts = (terminal, os.path.join("parts", keeper), *(os.path.join("session", each) for each in (*session_parts, "libSDL3.so.0")))  # a clone has the system's
quiet = {}

cmake = (3, 28)  # Ubuntu 24.04's
_WITH = [("apt-get", "sudo apt-get install -y "), ("dnf", "sudo dnf install -y "), ("pacman", "sudo pacman -S --needed "), ("zypper", "sudo zypper install -y ")]
_CALLED = {
    "git": ("git", "git", "git", "git"),
    "cmake": ("cmake ninja-build", "cmake ninja-build", "cmake ninja", "cmake ninja"),
    "compiler": ("g++-14 libsdl3-dev", "gcc-c++ SDL3-devel", "gcc sdl3", "gcc14-c++ SDL3-devel"),
    "python": ("python3", "python3", "python", "python3"),
}
#: Where apt has no SDL 3, as on Ubuntu 24.04, WeaverOS builds it (cmake/sdl.cmake), and that finds by these how a window
#: is opened and a sound played.
_SDL_FROM_SOURCE = ("libx11-dev libxext-dev libxcursor-dev libxi-dev libxfixes-dev libxrandr-dev libxss-dev libxtst-dev libxkbcommon-dev libwayland-dev libdecor-0-dev "
                    "libegl-dev libgl-dev libgles-dev libdbus-1-dev libpulse-dev libasound2-dev")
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
    return True, called


def which(program):
    return shutil.which(program) or ""


def _compilers():
    """Those that WeaverOS is built with, the newest first: (its program, its version)."""
    out = []
    for each in ("g++-16", "g++-15", "g++-14", "g++", "clang++"):
        if not shutil.which(each):
            continue
        said = subprocess.run([each, "--version"], capture_output=True, text=True, timeout=30).stdout.splitlines()
        major = re.search(r"\b(\d+)\.\d+", said[0]) if said else None
        if major and int(major.group(1)) >= (18 if "clang" in each else 14):
            out.append((each, major.group(0)))
    return out


def _is_there(file):
    """A header or a library's own word for CMake, in one of the places where a system's packages put it."""
    return any(os.path.exists(os.path.join(top, file)) for top in ("/usr/include", "/usr/local/include", "/usr/include/x86_64-linux-gnu"))


def compiler():
    there = _compilers()
    if not there:
        return False, "no GCC 14 or newer is here"
    if not _is_there("SDL3/SDL.h") and not (_is_there("X11/extensions/Xext.h") and _is_there("xkbcommon/xkbcommon.h") and _is_there("wayland-client.h")):
        return False, "%s %s is here, and what opens windows is not" % there[0]
    return True, "%s %s" % there[0]


def first_configure():
    """What CMake is told as it begins: the compiler that `compiler` found, which on Ubuntu 24.04 is not the one it would take
    itself, and Ninja where that is."""
    out = ["-DCMAKE_BUILD_TYPE=Release"]
    there = _compilers()
    if there and not os.environ.get("CXX"):
        out.append("-DCMAKE_CXX_COMPILER=" + there[0][0])
        c = there[0][0].replace("clang++", "clang").replace("g++", "gcc")
        if shutil.which(c) and not os.environ.get("CC"):
            out.append("-DCMAKE_C_COMPILER=" + c)
    if shutil.which("ninja") and not os.environ.get("CMAKE_GENERATOR"):
        out += ["-G", "Ninja"]
    return out


def at_once():
    """How many files are compiled side by side: as many as there are cores, and no more than there is room for. GCC takes about
    a GB for one of them, and Linux ends it when there is none left. `CMAKE_BUILD_PARALLEL_LEVEL` says another number."""
    if os.environ.get("CMAKE_BUILD_PARALLEL_LEVEL", "").isdecimal():
        return max(1, int(os.environ["CMAKE_BUILD_PARALLEL_LEVEL"]))
    try:
        with open("/proc/meminfo", encoding="ascii") as f:
            free = next(int(line.split()[1]) for line in f if line.startswith("MemAvailable"))
    except (OSError, StopIteration, ValueError):
        free = 1 << 40
    return max(1, min(os.cpu_count() or 4, free // (1200 * 1024)))


def get(what):
    for i, (program, line) in enumerate(_WITH):
        if shutil.which(program):
            names = _CALLED[what][i]
            if what == "compiler" and not shutil.which("cmake"):  # one line for both, and one question
                names += " " + _CALLED["cmake"][i]
            if program == "apt-get":  # which knows of nothing on a new system before it has looked
                if "libsdl3-dev" in names and "Candidate: (none)" in _apt_knows("libsdl3-dev"):
                    names = names.replace("libsdl3-dev", _SDL_FROM_SOURCE)
                line = "sudo apt-get update && " + line
            return line + names, _PAGE[what], "from your system's packages"
    return "", _PAGE[what], ""


def _apt_knows(package):
    """What apt says of it; for one that it never heard of, the same as for one that it cannot get."""
    r = subprocess.run(["apt-cache", "policy", package], capture_output=True, text=True, timeout=60, env=dict(os.environ, LC_ALL="C"))
    return r.stdout or "Candidate: (none)"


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
