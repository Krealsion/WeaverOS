"""built: what stands in this checkout's `build/`, and whether it is of the source that is here now.

`weaveros.py test --build` writes down what it built from what: `build/made.json` has a fingerprint of the source, and the
size and time of each program that came of it. A build that was made by anything else is asked by its times: it is of this
source when nothing in it is older than anything that goes into it.

A program that is not the one that was tried is worse than none: what is wrong is said in words, with what mends it.
"""
import hashlib
import json
import os
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import system  # noqa: E402
import where  # noqa: E402

BUILD = os.path.join(where.REPO, "build")
MADE = os.path.join(BUILD, "made.json")
#: What is built apart from the rest: its targets, and in words what it is.
KINDS = {"main": ([], "the session, its keeper and the terminal"),
         "box": (["boxed-piece-box", "check-piece-box", "check-lively-box", "check-text-box", "check-wants-box", "check-settled-box", *("check-settled-%s-box" % each for each in ("renamed", "anew", "pots", "hears")), "check-full-box", *("check-jar%s-box" % each for each in ("", "-names", "-carried", "-more", "-order", "-poems"))], "the boxed pieces of the checks"),
         "ship": (["weaveros-ship", "check-piece-zip", "boxed-piece-zip"], "the folder that is handed out")}
#: What is there as somebody else built it.
OTHERS = ("SDL3.dll", "wasmtime.dll")
#: What goes into no program, of any of the three sources.
NOT_BUILT = ("docs/", "tests/", "examples/", "games/", "starter/", "talk/", "reports/", "prompts/", "drafts/", "wishes/", "archive/", ".github/", "applications/", "release/", "help/")


def _git(folder, *args):
    r = subprocess.run(["git", "-c", "safe.directory=*", "-C", folder, *args], capture_output=True, text=True, encoding="utf-8", errors="replace", **system.NO_WINDOW)
    return r.stdout if r.returncode == 0 else ""


def _written():
    try:
        with open(os.path.join(BUILD, "where-Release.json"), encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError):
        return {}


def sources():
    """{its name: the folder it is in} of WeaverOS, and of the Loom and the Zengine that it is built with."""
    said = _written()
    return {"WeaverOS": where.REPO, **{n: os.path.normpath(said[k]) for n, k in (("Loom", "loom"), ("Zengine", "zengine")) if said.get(k)}}


def _files(folder, kind):
    """What of this source goes into what is built, by its path in it."""
    listed = [f for f in _git(folder, "ls-files", "-co", "--exclude-standard", "-z").split("\0") if f]
    if kind == "ship":  # the pages and the kit are in it, but for what is only for trying WeaverOS itself (cmake/ship.cmake)
        return [f for f in listed if not f.startswith((".github/", "kit/mutate/", "docs/pictures/", "weaveros.py", "README.md", "CONTRIBUTING.md")) and
                not (f.endswith(".py") and (f.startswith("kit/checks/") or os.path.basename(f).startswith("test_")))]
    return [f for f in listed if not f.startswith(NOT_BUILT) and not f.endswith((".md", ".py", ".cmd")) or f.startswith("python/")]


def fingerprint(kind):
    """Of every byte that goes into it."""
    whole = hashlib.sha256()
    for name, folder in sorted(sources().items()):
        for file in sorted(_files(folder, kind if name == "WeaverOS" else "main")):
            try:
                with open(os.path.join(folder, file), "rb") as f:
                    whole.update(("%s/%s\0" % (name, file)).encode() + hashlib.sha256(f.read()).digest())
            except OSError:
                pass  # taken away, and not yet from Git
    if os.path.exists(os.path.join(where.REPO, "weaveros.local.json")):
        with open(os.path.join(where.REPO, "weaveros.local.json"), "rb") as f:
            whole.update(f.read())
    return whole.hexdigest()


def _programs(kind):
    """The files that came of it."""
    if kind == "ship":
        tops, ends = [os.path.join(BUILD, "ship", "weaveros")], (".exe", ".dll")
    elif kind == "box":
        tops, ends = [os.path.join(BUILD, "pieces")], (".wasm",)
    else:
        tops, ends = [where.built(), os.path.dirname(os.path.dirname(where.keeper())), where.checks(), os.path.dirname(where.mail_listener())], (".exe", ".dll", ".so")
        if not system.WINDOWS:
            ends += (where.SESSION, where.KEEPER)
    out = {os.path.join(at, f) for top in tops for at, _, files in os.walk(top) for f in files if f.endswith(ends)}
    return sorted(f for f in out if "%saside%s" % (os.sep, os.sep) not in f and os.path.basename(f) not in OTHERS)


def _of(files):
    out = {}
    for f in files:
        s = os.stat(f)
        out[os.path.relpath(f, BUILD).replace("\\", "/")] = [s.st_size, s.st_mtime_ns]
    return out


def _made():
    try:
        with open(MADE, encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError):
        return {}


def box_compiler():
    """The wasi-sdk that this checkout is built with, or "". A check has nothing of whoever runs it, so `make` finds none by itself there."""
    try:
        with open(os.path.join(BUILD, "CMakeCache.txt"), encoding="utf-8", errors="replace") as f:
            return next((line.split("=", 1)[1].strip() for line in f if line.startswith("LIVING_WASI_SDK:")), "")
    except OSError:
        return ""


def can(kind):
    """Whether this checkout can build it at all, or why not."""
    if kind == "ship" and not system.WINDOWS:
        return "nothing is handed out for Linux yet"
    if kind == "box":
        if not box_compiler():
            return "this build has no wasi-sdk: `cmake -S . -B build -DLIVING_WASI_SDK=<its folder>` gives it one (CONTRIBUTING.md)"
    return ""


def make(kinds, run):
    """Build those, `run` starting each command, and write down what they are of. Whether it went, and what is wrong."""
    at_once = os.environ.get("CMAKE_BUILD_PARALLEL_LEVEL") or str(os.cpu_count() or 4)
    if not run(["cmake", "-S", where.REPO, "-B", BUILD]):
        return "it could not be configured"
    kinds = [k for k in kinds if not can(k)]
    before = {k: fingerprint(k) for k in kinds}
    for targets in (KINDS[k][0] for k in kinds):
        if not run(["cmake", "--build", BUILD, "--config", "Release", "--parallel", at_once, *(["--target", *targets] if targets else [])]):
            return "it did not build"
    if {k: fingerprint(k) for k in kinds} != before:
        return "the source was changed while it was built, so nobody can say what this build is of: build it again"
    # At the end, as one of them may link anew what another has.
    made = {**_made(), **{k: {"source": before[k], "programs": _of(_programs(k))} for k in kinds}}
    with open(MADE + ".next", "w", encoding="utf-8") as f:
        json.dump(made, f, indent=1)
    os.replace(MADE + ".next", MADE)
    return ""


def wrong(kind):
    """Why this build cannot be tried, in words, or nothing."""
    programs, what = _programs(kind), KINDS[kind][1]
    if not programs or kind == "main" and not os.path.isfile(os.path.join(where.built(), where.SESSION)):
        return "%s: not built" % what
    made = _made().get(kind, {})
    if made.get("programs") == _of(programs):
        return "" if made["source"] == fingerprint(kind) else "%s: built from another source than the one that is here now" % what
    # Built by hand, so its times are asked.
    oldest = min(programs, key=os.path.getmtime)
    for name, folder in sources().items():
        for file in _files(folder, kind if name == "WeaverOS" else "main"):
            path = os.path.join(folder, file)
            if os.path.exists(path) and os.path.getmtime(path) > os.path.getmtime(oldest):
                return "%s: %s is older than %s of %s, which was changed since" % (what, os.path.relpath(oldest, BUILD), file, name)
    return ""


def identity(kinds):
    """What is in it now, to see afterwards that nobody built anew meanwhile."""
    return {kind: _of(_programs(kind)) for kind in kinds}


def says():
    """The commit of each source, and how many files in it are not as that has them."""
    out = {}
    for name, folder in sources().items():
        changed = len([line for line in _git(folder, "status", "--porcelain").splitlines() if line.strip()])
        out[name] = (_git(folder, "rev-parse", "--short", "HEAD").strip() or "no commit") + (" and %d changed file%s" % (changed, "" if changed == 1 else "s") if changed else "")
    return out
