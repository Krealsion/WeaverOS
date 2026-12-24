"""needs: looks at what WeaverOS wants from outside, and gets what is missing once the person said yes (docs/needs.md).

    python kit/needs/needs.py [<purpose>...] [--dry-run] [--yes] [--only <what>,...] [--without <what>,...] [--json]

What there is to get, from where and in which words, is in needs.json. On Windows needs.ps1 does it, which wants no Python,
as Python is one of the things it gets; this only starts it. On Linux it is done here, by the system's own package manager
and with one `sudo`; needs.sh gets a Python first where there is none.

For the other tools of the kit: `look()` says what there is, `program("gh")` where one is, and `env()` is an environment in
which all of them are found.

Exit codes: 0 all is there, 1 something is missing, 2 the words, 3 the person said no, 4 --dry-run and something is missing.
"""
import ctypes
import glob
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tarfile
import textwrap
import time
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..")))
import where  # noqa: E402
from system import WINDOWS  # noqa: E402

LIST = os.environ.get("WEAVEROS_NEEDS_LIST") or os.path.join(HERE, "needs.json")
SYSTEM = "windows-x64" if WINDOWS else "linux-x64"
MANAGERS = {  # its program: (the name in needs.json, what brings its lists up to date, what installs)
    "apt-get": ("apt", "apt-get update", "apt-get install -y"),
    "dnf": ("dnf", "", "dnf install -y"),
    "pacman": ("pacman", "", "pacman -Sy --needed --noconfirm"),
    "zypper": ("zypper", "", "zypper --non-interactive install"),
}


def the_list():
    with open(LIST, encoding="utf-8") as f:
        said = json.load(f)
    for n in said["all"]:
        n.update({} if WINDOWS else n.pop("linux", {}))  # what is said of it otherwise there
    return said


def tools():
    """The folder for what this helper fetches itself."""
    return os.path.join(where.DATA, "tools")


def places():
    """Where what was fetched is looked for: that folder, and `tools` beside weaveros.exe, which the builder's installer
    brings along. The kit is in such a WeaverOS twice, as it runs and as source."""
    tops = [os.path.normpath(os.path.join(HERE, *up)) for up in ((os.pardir,) * 2, (os.pardir,) * 4)]
    return [tools()] + [os.path.join(top, "tools") for top in tops if os.path.isfile(os.path.join(top, "weaveros.exe" if WINDOWS else "weaveros")) and os.path.isdir(os.path.join(top, "tools"))]


# ---- for the other tools ----

def look(*purposes, only=()):
    """What there is of it: a list of {"id", "state", "version", "at", "way", "line", ...}, as `--json` has it."""
    words = [*purposes, "--json", *(["--only", ",".join(only)] if only else [])]
    if WINDOWS:
        r = subprocess.run(_shell(*words), capture_output=True, text=True, encoding="utf-8", errors="replace", stdin=subprocess.DEVNULL, timeout=120, creationflags=0x08000000)
        try:
            return json.loads(r.stdout)["all"]
        except (ValueError, KeyError):
            raise OSError("what is there could not be looked at: %s" % (r.stderr or r.stdout).strip()[-300:])
    rows = _chosen(the_list(), purposes, only or None, ())
    for n in rows:
        _look(n)
    return [_as_json(n) for n in rows]


def wanted_for(purpose):
    """The rows of needs.json for it on this system, as they stand there."""
    return _chosen(the_list(), [purpose], None, ())


def _own(name, n=None):
    """Among what this helper fetched: the newest."""
    n = n or next((r for r in the_list()["all"] if r["found_by"].get("program") == name), None)
    f = (n or {}).get("fetch", {}).get(SYSTEM, {})
    if not f.get("unpack"):
        return ""
    kind = re.sub(r"-[0-9.]+$", "", f["unpack"])
    found = [(d, place) for place in places() if os.path.isdir(place) for d in os.listdir(place) if re.fullmatch(re.escape(kind) + r"-[0-9.]+", d)]
    for folder, place in sorted(found, key=lambda each: [int(p) for p in re.findall(r"\d+", each[0])], reverse=True):
        file = os.path.join(place, folder, f.get("programs", "."), name + (".exe" if WINDOWS else ""))
        if os.path.isfile(file):
            return os.path.normpath(file)
    return ""


def program(name):
    """Where this one is: on the PATH, where its installer puts it, or among what this helper fetched; else "". A `cmake` that
    is too old is passed over for a newer one that was fetched."""
    n = next((r for r in the_list()["all"] if r["found_by"].get("program") == name), None)
    places = [shutil.which(name)] + ([os.path.expandvars(f) for f in n["found_by"].get("windows_files", [])] if n and WINDOWS else [])
    for each in places:
        if each and os.path.isfile(each) and (not n or not n.get("at_least") or not _own(name, n) or not _older(_version([each, n["found_by"]["says"]]), n["at_least"])):
            return each
    return _own(name, n)


def box_compiler():
    """The wasi-sdk's folder, or ""."""
    n = next(r for r in the_list()["all"] if r["id"] == "wasi-sdk")
    for folder in (os.environ.get("LIVING_WASI_SDK"), *(os.path.join(place, n["found_by"]["folder"]) for place in places())):
        if folder and os.path.isfile(os.path.join(folder, "bin", "clang++" + (".exe" if WINDOWS else ""))):
            return folder
    return ""


def env():
    """This environment, with everything in it that the helper got or an installer put beside the PATH."""
    out = dict(os.environ)
    found = [os.path.dirname(f) for f in map(program, ("cmake", "ninja", "git", "gh")) if f]
    here = os.path.normcase(out.get("PATH", "")).split(os.pathsep)
    fresh = [d for d in dict.fromkeys(found) if os.path.normcase(d) not in here]
    old = [d for d in dict.fromkeys(found) if d.startswith(tuple(places()))]  # one that was fetched goes before one that is too old
    out["PATH"] = os.pathsep.join(old + [d for d in fresh if d not in old] + [out.get("PATH", "")])
    if box_compiler():
        out["LIVING_WASI_SDK"] = box_compiler()
    if not WINDOWS:
        out.update(_compilers(out))
    return out


def _compilers(env):
    """On Linux, what CMake would not find by itself: the compiler where it came as `g++-14`, with an older one or none beside it,
    and with it the one for C, in which SDL is written; and Ninja, as there may be no `make`."""
    out, gcc = {}, next(r for r in the_list()["all"] if r["id"] == "gcc")
    if not env.get("CXX") and _older(_version(["g++", "-dumpfullversion"]), gcc["at_least"]):
        newer = next((c for c in gcc["found_by"]["also"] if shutil.which(c)), "")
        out.update({"CXX": newer} if newer else {})
    c = out.get("CXX", "").replace("g++", "gcc")
    if c and not env.get("CC") and shutil.which(c):
        out["CC"] = c
    if not env.get("CMAKE_GENERATOR") and shutil.which("ninja", path=env["PATH"]):
        out["CMAKE_GENERATOR"] = "Ninja"  # of a folder that is new: one that was begun goes on as it was
    return out


def get(*purposes, only=()):
    """The helper itself, in this window: it shows, asks and does. Its exit code."""
    return main([*purposes, *(["--only", ",".join(only)] if only else [])])


def _shell(*words):
    return [os.path.join(os.environ["SystemRoot"], "System32", "WindowsPowerShell", "v1.0", "powershell.exe"), "-NoLogo", "-NoProfile", "-ExecutionPolicy", "Bypass",
            "-File", os.path.join(HERE, "needs.ps1"), *words]


# ---- looking ----

def _version(command):
    try:
        r = subprocess.run(command, capture_output=True, text=True, errors="replace", stdin=subprocess.DEVNULL, timeout=20)
    except (OSError, subprocess.TimeoutExpired):
        return ""
    m = re.search(r"\d+(\.\d+)+|^\d+$", r.stdout + r.stderr, re.M) if r.returncode == 0 else None
    return m.group(0) if m else ""


def _older(version, least):
    a, b = ([int(p) for p in re.findall(r"\d+", v or "0")] for v in (version, least))
    return a + [0] * (len(b) - len(a)) < b


def _library(name):
    try:
        return bool(ctypes.CDLL(name))
    except OSError:
        return False


def _look(n):
    f, least = n["found_by"], n.get("at_least")
    n.update(state="missing", version="", at="")
    if "library" in f:
        n["state"] = "here" if _library(f["library"]) else "missing"
    elif "file" in f:
        n["at"] = next((each for each in f["file"] if os.path.exists(each)), "")
        if not n["at"] and f.get("or_all") and all(map(os.path.exists, f["or_all"])):  # what it is built from, where it is not to be had
            n["at"] = f["or_all"][0]
        n["state"] = "here" if n["at"] else "missing"
    elif "folder" in f:
        n["at"] = box_compiler()
        n.update(state="here", version=least) if n["at"] else None
    else:
        for each in [shutil.which(p) for p in (f["program"], *f.get("also", []))] + [_own(f["program"], n)]:
            version = _version([each, f["says"]]) if each and f.get("says") else ""
            if each and (not f.get("says") or version):
                fits = not least or not _older(version, least)
                if fits or n["state"] == "missing":
                    n.update(state="here" if fits else "old", version=version, at=each)
                if fits:
                    break
    n["ways"] = [] if n["state"] == "here" else _ways(n)


def _manager():
    return next(((m, *MANAGERS[m]) for m in MANAGERS if shutil.which(m)), None)


def _offered(manager, package):
    """The version that the package manager would install, or "" where it does not say."""
    ask = {"apt": ["apt-cache", "policy", package], "dnf": ["dnf", "-q", "repoquery", "--latest-limit=1", "--qf", "%{version}\n", package],
           "pacman": ["pacman", "-Si", package], "zypper": ["zypper", "--non-interactive", "info", package]}[manager]
    try:
        said = subprocess.run(ask, capture_output=True, text=True, timeout=120, stdin=subprocess.DEVNULL, env={**os.environ, "LC_ALL": "C"}).stdout
    except (OSError, subprocess.TimeoutExpired):
        return ""
    m = re.search({"apt": r"Candidate: (?:\d+:)?(\d[\d.]*)", "dnf": r"^(\d[\d.]*)", "pacman": r"^Version\s*: (?:\d+:)?(\d[\d.]*)", "zypper": r"^Version\s*: (\d[\d.]*)"}[manager], said, re.M)
    return m.group(1).rstrip(".") if m else ""


def _knows_its_packages(manager):
    """Whether one that it says nothing of is not to be had: apt says nothing of any before it has looked for the first time."""
    return manager != "apt" or bool(glob.glob("/var/lib/apt/lists/*_Packages*"))


def _ways(n):
    """In the order in which they are tried."""
    out, m, f = [], _manager(), n.get("fetch", {}).get(SYSTEM)
    if m and n["from"].get(m[1]):
        packages, offered = n["from"][m[1]], _offered(m[1], n["from"][m[1]][0])
        if m[1] in n.get("or", {}) and (_older(offered, n["at_least"]) if offered else _knows_its_packages(m[1])):
            packages = n["or"][m[1]]
            offered = "" if "or_all" in n["found_by"] else _offered(m[1], packages[0])  # what it is built from has versions of its own
        n["offered"] = offered
        if not (offered and n.get("at_least") and _older(offered, n["at_least"])):
            out.append({"way": m[1], "packages": packages, "line": "%s %s" % (m[3], " ".join(packages)), "by": "by %s, your system's own installer" % m[1], "administrator": True})
    if f and f.get("unpack"):
        out.append({"way": "fetch", "line": "%s\n  into %s" % (f["url"], os.path.join(tools(), f["unpack"])), "by": "from %s, its maker, into a folder of WeaverOS's own" % "/".join(f["url"].split("/")[2:4 if "github.com" in f["url"] else 3]), "administrator": False})
    return out


def _chosen(said, purposes, only, without):
    return [n for n in said["all"] if n.get("on", SYSTEM.split("-")[0]) == SYSTEM.split("-")[0] and n["id"] not in without and
            (n["id"] in only if only is not None else not purposes or set(purposes) & set(n["purposes"]))]


def _as_json(n):
    w = n["ways"][0] if n["ways"] else None
    return {"id": n["id"], "name": n["name"], "state": n["state"], "version": n["version"], "at": n["at"], "called": "", "way": w["way"] if w else "" if n["state"] == "here" else "none",
            "line": w["line"] if w else "", "administrator": bool(w and w["administrator"]), "megabytes": _sizes(n)[0]}


# ---- getting ----

def _by_apt(packages):
    """What apt would fetch for these with all that they stand on, in MB; 0 where it does not say, as on a system whose lists
    are not there yet."""
    try:
        said = subprocess.run(["apt-get", "-y", "--print-uris", "install", *packages], capture_output=True, text=True, timeout=60, stdin=subprocess.DEVNULL, env={**os.environ, "LC_ALL": "C"}).stdout
    except (OSError, subprocess.TimeoutExpired):
        return 0
    return round(sum(int(m) for m in re.findall(r"^'\S+' \S+ (\d+) ", said, re.M)) / 1e6)


def _run(line):
    print("  $ " + line, flush=True)
    return subprocess.run(line, shell=True).returncode


def _by_manager(rows):
    """All that the package manager brings, in one go and with one question for the password."""
    m = _manager()
    sudo = "" if os.geteuid() == 0 else "sudo "
    lines = [sudo + each for each in (m[2], "%s %s" % (m[3], " ".join(dict.fromkeys(p for n in rows for p in n["ways"][0]["packages"])))) if each]
    return lines


def _fetch(n):
    f = n["fetch"][SYSTEM]
    os.makedirs(os.path.join(tools(), "fetched"), exist_ok=True)
    file = os.path.join(tools(), "fetched", f["url"].rsplit("/", 1)[1])
    part, have, live = file + ".part", 0, sys.stdout.isatty()
    if os.path.exists(part):
        have = os.path.getsize(part)
    if have != f["bytes"]:
        request = urllib.request.Request(f["url"], headers={"User-Agent": "WeaverOS", **({"Range": "bytes=%d-" % have} if have else {})})
        with urllib.request.urlopen(request, timeout=60) as r:
            if r.status != 206:
                have = 0
            with open(part, "ab" if have else "wb") as out:
                said = 0
                while block := r.read(1 << 20):
                    out.write(block)
                    have += len(block)
                    if live and time.monotonic() - said > 0.3:
                        said = time.monotonic()
                        print("\r  %d of %d MB" % (have / 1e6, f["bytes"] / 1e6), end="", flush=True)
        if live:
            print("\r" + " " * 40 + "\r", end="")
    sum_ = hashlib.sha256()
    with open(part, "rb") as r:
        while block := r.read(1 << 20):
            sum_.update(block)
    if sum_.hexdigest() != f["sha256"].lower():
        os.remove(part)
        raise OSError("what came was not opened, and is deleted: its sum is not the one that its maker published")
    to, new = os.path.join(tools(), f["unpack"]), os.path.join(tools(), "%s.new-%d" % (f["unpack"], os.getpid()))
    try:
        with tarfile.open(part) as t:
            t.extractall(new, filter="tar") if sys.version_info >= (3, 12) else t.extractall(new)
        if os.path.exists(to):
            os.rename(to, "%s.before-%s" % (to, time.strftime("%Y%m%d-%H%M%S")))
        os.rename(os.path.join(new, f.get("top", "")), to)
    finally:
        shutil.rmtree(new, ignore_errors=True)
    os.remove(part)
    try:
        os.rmdir(os.path.dirname(part))  # when nothing else waits in it
    except OSError:
        pass


# ---- all of it, on Linux ----

def _much(mb):
    return "%.1f GB" % (mb / 1000) if mb >= 1000 else "%d MB" % mb


def _sizes(n):
    """(to fetch, on the disk), in MB: of the way it comes by, where that one says so itself."""
    f = n["fetch"][SYSTEM] if n["ways"] and n["ways"][0]["way"] == "fetch" else {}
    return (round(f["bytes"] / 1e6) or 1 if f.get("bytes", 0) > 1e5 else n["megabytes"]), f.get("on_disk", n["on_disk"])


def _and(words):
    words = list(words)
    return ", ".join(words[:-1]) + " and " + words[-1] if len(words) > 1 else "".join(words)


def _say(words="", indent=0):
    wide = min(110, max(60, shutil.get_terminal_size((100, 30)).columns - 1))
    print("\n".join(textwrap.wrap(words, wide, initial_indent=" " * indent, subsequent_indent=" " * indent, break_long_words=False, break_on_hyphens=False)) if words else "", flush=True)


def _show(n, number, taken):
    name = n["name"] + (": %s is here, and %s is wanted" % (n["version"], n["at_least"]) if n["state"] == "old" else ", %s or newer" % n["at_least"] if n.get("at_least") and n["found_by"].get("says") else "")
    _say("%s  %s" % (number if taken else "-", name), 2)
    if not taken:
        return _say("left out: " + "; ".join(n["without"]), 5)
    _say(n["for"], 5)
    _say("Without it %s." % "; ".join(n["without"]), 5)
    if not n["ways"]:
        return _say(("Your system has %s, which is too old. " % n["offered"] if n.get("offered") else "") + "It is not got from here: " + n["page"], 5)
    w = n["ways"][0]
    _say("It comes %s. %s to fetch, %s on the disk. Its licence: %s." % (w["by"], *map(_much, _sizes(n)), n["licence"]), 5)
    if w["way"] == "fetch":
        print("\n".join("       " + line for line in w["line"].split("\n")))


def _ask(prompt):
    try:
        return input(prompt).strip()
    except EOFError:
        print()
        return None


def main(args=None):
    args = sys.argv[1:] if args is None else list(args)
    if WINDOWS:
        return subprocess.run(_shell(*args)).returncode
    if args == ["--shell"]:  # for who calls CMake by hand (docs/linux.md)
        print("\n".join("export %s=%s" % (k, shlex.quote(v)) for k, v in sorted(env().items()) if os.environ.get(k) != v))
        return 0
    said, purposes, only, without, flags = the_list(), [], None, [], set()
    known, ids = [p["id"] for p in said["purposes"]], [n["id"] for n in said["all"]]
    while args:
        a = args.pop(0)
        if a in ("--dry-run", "--yes", "--json"):
            flags.add(a)
        elif a in ("--only", "--without"):
            named = [w for w in re.split(r"[,\s]+", args.pop(0) if args else "") if w]
            for w in named:
                if w not in ids:
                    print("needs: there is no '%s' in the list: it has %s" % (w, ", ".join(ids)), file=sys.stderr)
                    return 2
            only, without = (named, without) if a == "--only" else (only, named)
        elif a in known:
            purposes.append(a)
        else:
            print("needs: '%s' is no purpose. Say one of %s; or --only <what>, --without <what>, --dry-run, --yes, --json" % (a, ", ".join(known)), file=sys.stderr)
            return 2
    rows = _chosen(said, purposes, only, without)
    if "--json" not in flags and sys.stdout.isatty():
        print("  looking ...", end="", flush=True)
    for n in rows:
        _look(n)
    if "--json" in flags:
        print(json.dumps({"form": 1, "all": [_as_json(n) for n in rows]}))
        return 1 if any(n["state"] != "here" for n in rows) else 0
    print("\r" + " " * 14 + "\r", end="") if sys.stdout.isatty() else None

    here = [n for n in rows if n["state"] == "here"]
    tick = "\u2713" if (sys.stdout.encoding or "").lower().startswith("utf") else "+"
    if not purposes and only is None:
        _say("This is what WeaverOS wants from outside, and what more can be done with it:")
        print()
        for n in rows:
            _say("%s  %s" % (tick if n["state"] == "here" else "o", n["name"] + (" " + n["version"] if n["state"] == "here" else ": not here" if n["state"] == "missing" else ": %s is here, and %s is wanted" % (n["version"], n["at_least"]))), 2)
        print()
        for i, p in enumerate(said["purposes"], 1):
            lacks = [n for n in rows if p["id"] in n["purposes"] and n["state"] != "here"]
            _say("%d  %s: %s" % (i, p["says"], "%d missing, %s" % (len(lacks), _much(sum(_sizes(n)[0] for n in lacks))) if lacks else "all is there"), 2)
        print()
        if flags & {"--yes", "--dry-run"}:
            _say("Say what it is for: needs " + " | needs ".join(known))
            return 4 if "--dry-run" in flags else 2
        answer = _ask("A number: see what that takes, and be asked before anything is done.   Enter: change nothing > ")
        if not answer or not answer.isdigit() or not 0 < int(answer) <= len(known):
            _say("Nothing was changed.")
            return 3
        purposes = [known[int(answer) - 1]]
        rows = [n for n in rows if purposes[0] in n["purposes"]]
        here = [n for n in rows if n["state"] == "here"]
        print()

    _say(("What was asked for" if only is not None else "What WeaverOS wants from outside, " + _and(p["says"] for p in said["purposes"] if p["id"] in purposes)) + ":")
    print()
    for n in here:
        _say("%s  %s" % (tick, n["name"] + (" " + n["version"] if n["found_by"].get("says") else "")), 2)
    missing, left = [n for n in rows if n["state"] != "here"], set()
    if not missing:
        print()
        _say("All of it is there.")
        return 0
    while True:
        for i, n in enumerate(missing, 1):
            _show(n, i, n["id"] not in left)
            print()
        todo = [n for n in missing if n["id"] not in left and n["ways"]]
        if not todo:
            _say("Nothing was changed.")
            return 4 if "--dry-run" in flags else 3 if left else 1
        by_manager = [n for n in todo if n["ways"][0]["administrator"]]
        fetched = [n for n in todo if n not in by_manager]
        lines = _by_manager(by_manager) if by_manager else []
        sudo = bool(lines) and lines[0].startswith("sudo ")
        fetch, disk = (sum(each) for each in zip(*map(_sizes, todo)))
        whole = _by_apt([p for n in by_manager for p in n["ways"][0]["packages"]]) if by_manager and _manager()[1] == "apt" else 0
        if whole > sum(_sizes(n)[0] for n in by_manager):  # with what they stand on, and what of the system is brought up to date for them
            more = whole - sum(_sizes(n)[0] for n in by_manager)
            fetch, disk = fetch + more, disk + 2 * more
        _say("Together: %s %s to fetch, %s on the disk%s. %s" % ("at least" if by_manager and not whole else "about", _much(fetch), _much(disk),
             ", with what these stand on in your system" if whole else ", as what these stand on in your system comes along, and it does not say yet how much that is" if by_manager else "",
             "You are asked for your password once, as an administrator, for what your system's own installer brings: %s." % _and(n["name"] for n in by_manager) if sudo else "No administrator is asked for."))
        for line in lines:
            print("       " + line)
        if sudo and not shutil.which("sudo"):
            _say("There is no sudo here. An administrator says these lines, without the `sudo`; then run this again.")
            return 1
        if "--dry-run" in flags:
            _say("Nothing was done, as --dry-run was said.")
            return 4
        if "--yes" in flags:
            _say("It is done now without a question, as --yes was said.")
            break
        answer = _ask("Enter: get %s   %sn: change nothing > " % ("it" if len(todo) == 1 else "these", "a number: leave that one out, or take it in again   " if len(missing) > 1 else ""))
        if answer is None or answer.lower() in ("n", "no", "q"):
            _say("Nothing was changed.")
            return 3
        if not answer:
            break
        if answer.isdigit() and 0 < int(answer) <= len(missing):
            left ^= {missing[int(answer) - 1]["id"]}
        else:
            _say("That is none of these, so nothing was done.")
        print()

    done, why, ended = [], {}, False
    try:
        if by_manager:
            print()
            for line in lines:
                code = _run(line)
            for n in by_manager:
                _look(n)
                if n["state"] == "here":
                    done.append((n, "sudo %s %s" % ({"apt": "apt-get remove", "dnf": "dnf remove", "pacman": "pacman -R", "zypper": "zypper remove"}[_manager()[1]], " ".join(n["from"][_manager()[1]]))))
                elif any(w["way"] == "fetch" for w in n["ways"]):
                    fetched.append(n)  # the lists were too old to say before that theirs is
                else:
                    why[n["id"]] = "the installer ended with %d" % code if code else "what your system has is %s" % (n["version"] or n.get("offered") or "not found after it was installed")
        for n in fetched:
            print()
            _say(n["name"])
            try:
                _fetch(n)
                _look(n)
                if n["state"] != "here":
                    raise OSError("it was unpacked, and does not run here")
                done.append((n, "delete the folder " + os.path.join(tools(), n["fetch"][SYSTEM]["unpack"])))
            except (OSError, tarfile.TarError) as e:
                why[n["id"]] = str(e)
        ended = True
    except KeyboardInterrupt:
        print("\nIt was ended before it was done.")
    print()
    if done:
        print("There now, and how each goes again:")
        for n, undo in done:
            print("  %s: %s" % (n["name"], undo))
    open_ = [n for n in todo if n not in [d for d, _ in done]]
    for n in open_:
        if n["id"] in why:
            _say("%s did not go: %s. By hand: %s" % (n["name"], why[n["id"]], n["page"]))
    if open_:
        _say("Still missing: %s. Run this again when you like: it looks anew, and gets only what is missing." % _and(n["name"] for n in open_))
    return 0 if ended and not open_ else 1


if __name__ == "__main__":
    sys.exit(main())
