"""linux: what the setup asks of Linux, by the names that `windows.py` has for it. The looks and their words are the
same in both."""
import os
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


def first_configure(env):
    """What CMake is told as it begins. Where GCC came as `g++-14` alone there is no `cc`, and SDL, where that is built along
    (cmake/sdl.cmake), is written in C. And Ninja, where that is."""
    out = ["-DCMAKE_BUILD_TYPE=Release"]
    if not env.get("CC") and not shutil.which("cc", path=env["PATH"]):
        c = env.get("CXX", "g++").replace("clang++", "clang").replace("g++", "gcc")
        out += ["-DCMAKE_C_COMPILER=" + c] if shutil.which(c, path=env["PATH"]) else []
    if shutil.which("ninja", path=env["PATH"]) and not env.get("CMAKE_GENERATOR"):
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
