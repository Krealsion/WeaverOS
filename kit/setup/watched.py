"""watched: an application that is built again whenever a file of it is saved, for as long as this runs.

    python weaveros.py make <folder> --watch

Of all that a compiler makes for one, most is the same in each: Zengine's headers, and what they bring. That is made once for a
WeaverOS, and optimised, in its `build/quick` (kit/setup/quick, cmake/LivingBox.cmake), and here only the application's own files are
compiled, and not optimised. Without --watch it is built whole, as it is handed out.

Beside the library that a session watches lies `<library>.watched` meanwhile: it says that what lies there is the quick one, what is wrong
in the text, when something is, and since when it is built, when that takes longer than one waits without a word. The session says it at
the application (session/watched.cpp), and the terminal in Status.
"""
import json
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..")))
from system import NO_WINDOW, WINDOWS  # noqa: E402

LOOKS = 0.05     # seconds between two looks at the files
OWN = (".cpp", ".hpp", ".h", ".inl", ".txt", ".cmake")
SILENT = 3.0     # seconds that nobody is told what is waited for
WORDLESS = 1.5   # and that who saved something sees nothing of it: then it is said that it is being built
LONGEST = 3.0    # seconds for which one who saves all the time waits for a window that is of one of their texts


class No(Exception):
    """Why it cannot be, in words."""


# ---- what all applications have ----

class Alone:
    """While one builds in this folder, another waits; or hears that it is not alone, when it would not wait. It is let go with the
    program, however that ends."""

    def __init__(self, folder, name="making", waits=True):
        os.makedirs(folder, exist_ok=True)
        self.path, self.waits = os.path.join(folder, name), waits

    def __enter__(self):
        self.file = open(self.path, "a+b")
        while True:
            try:
                if WINDOWS:
                    import msvcrt
                    self.file.seek(0)
                    msvcrt.locking(self.file.fileno(), msvcrt.LK_NBLCK, 1)
                else:
                    import fcntl
                    fcntl.flock(self.file, fcntl.LOCK_EX | fcntl.LOCK_NB)
                return self
            except OSError:
                if not self.waits:
                    self.file.close()
                    raise No("it is watched already, by another `make --watch`")
                time.sleep(0.1)

    def __exit__(self, *_):
        self.file.close()


def common_folder(repo, build):
    """Where it lies: with the WeaverOS that makes applications, or, where this account may not write there, with this one application."""
    there = os.path.join(repo, "build", "quick")
    try:
        os.makedirs(there, exist_ok=True)
        with open(os.path.join(there, "making"), "a+b"):
            return there
    except OSError:
        return os.path.join(build, "common")


def common(repo, to, cmake, ninja, box, env, elsewhere, say):
    """Make what all applications have, where it is not made yet or something in it was changed: the folder that it is in."""
    with Alone(to):
        first = [cmake, "-S", os.path.join(HERE, "quick"), "-B", to, "-G", "Ninja", "-DCMAKE_MAKE_PROGRAM=" + ninja,
                 "-DCMAKE_TOOLCHAIN_FILE=" + os.path.join(repo, "cmake", "box.toolchain.cmake"), "-DLIVING_WASI_SDK=" + box]
        if elsewhere(to):  # of another folder, or of a tool that is somewhere else now
            for each in ("CMakeCache.txt", "common.pch", "common.o"):
                if os.path.exists(os.path.join(to, each)):
                    os.remove(os.path.join(to, each))
        told = False
        steps = [] if os.path.isfile(os.path.join(to, "build.ninja")) and os.path.isfile(os.path.join(to, "CMakeCache.txt")) else [first]
        for step in [*steps, [cmake, "--build", to, "--target", "living-box-common", "--parallel", os.environ.get("CMAKE_BUILD_PARALLEL_LEVEL") or str(os.cpu_count() or 4)]]:
            p = subprocess.Popen(step, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace", env=env, **NO_WINDOW)
            try:
                words = p.communicate(timeout=SILENT)[0]
            except subprocess.TimeoutExpired:  # it is not there yet, or not of this Zengine
                if not told:
                    say("(What every application has in it is made first, once for this WeaverOS. That takes a minute or two.)")
                told, words = True, p.communicate()[0]
            if p.returncode != 0:
                raise No(words)
    return to


# ---- the files ----

def _files(folder, more):
    """Each file that goes into it, and when it was saved last."""
    out = {}
    for at, folders, files in os.walk(folder):
        folders[:] = [f for f in folders if not f.startswith(("build", ".")) and f != "assets"]
        for f in files:
            if f.endswith(OWN):
                more.add(os.path.join(at, f))
    for path in more:
        try:
            s = os.stat(path)
            out[path] = (s.st_mtime_ns, s.st_size)
        except OSError:
            out[path] = None  # taken away
    return out


def _read_elsewhere(ninja, build, names, common, env):
    """What else it reads, by what the compiler said, such as a library that it stands on; and not what all applications read."""
    try:
        with open(os.path.join(common, "common.pch.d"), encoding="utf-8") as f:
            of_all = {os.path.normcase(os.path.normpath(w)) for w in re.split(r"(?<!\\)\s+", f.read().replace("\\\n", " ")) if w}
    except OSError:
        of_all = set()
    r = subprocess.run([ninja, "-C", build, "-t", "deps"], capture_output=True, text=True, encoding="utf-8", errors="replace", env=env, **NO_WINDOW)
    out, own = set(), tuple("quick/%s/" % n for n in names) + tuple("boxed/%s/" % n for n in names)
    mine = False
    for line in r.stdout.splitlines():
        if not line.startswith(" "):
            mine = line.replace("\\", "/").startswith(own)
        elif mine and line.strip().endswith(OWN):
            path = os.path.normpath(os.path.join(build, line.strip()))
            if os.path.normcase(path) not in of_all:
                out.add(path)
    return out


# ---- the watching ----

def wrong_file(library):
    return library + ".watched"


def write_state(library, wrong="", builds=""):
    """What lies there is the quick one; what is wrong in the text that was saved last, or nothing; and since when that text is built."""
    with open(wrong_file(library) + ".next", "w", encoding="utf-8") as f:
        json.dump({"quick": True, "wrong": wrong, "builds": builds}, f, ensure_ascii=False)
    _put(wrong_file(library) + ".next", wrong_file(library))


def set_aside(pieces):
    """The quick ones that lie there, out of the way of the whole ones: what a build leaves alone is what it finds in its place."""
    out = []
    for f in os.listdir(pieces) if os.path.isdir(pieces) else []:
        library = os.path.join(pieces, f[:-len(".watched")])
        if f.endswith(".watched") and os.path.exists(library):
            _put(library, library + ".quick")
            out.append(library)
    return out


def put_back(quick):
    for library in quick:
        _put(library + ".quick", library)


def done_with(quick):
    for library in quick:
        for each in (library + ".quick", wrong_file(library)):
            if os.path.exists(each):
                os.remove(each)


def _put(new, there):
    """In one step, also while somebody reads what is there."""
    for left in range(100, -1, -1):
        try:
            return os.replace(new, there)
        except PermissionError:  # Windows: the session copies it just now, or a virus scanner looks at it
            if not left:
                raise
            time.sleep(0.01)


def short(said, folder):
    """The first thing that is wrong, with its file and row, in few words: for the window itself."""
    m = re.search(r"^(.*?)(?::(\d+):\d+|\((\d+)(?:,\d+)?\)) ?: (?:fatal )?error(?: \w+)?: (.*)$", said, re.M)
    if not m:
        return next((w.strip() for w in said.splitlines() if "error" in w.lower()), "it does not build")[:300]
    path = m.group(1).strip()
    return "%s, row %s: %s" % (os.path.basename(path), m.group(2) or m.group(3), m.group(4).strip()[:240])


def watch(folder, build, names, ninja, common, env, say, wrong_with, common_again, ends=lambda: False):
    """Until somebody ends it. `names` are its applications; `common_again` makes what all have, when something in it was changed."""
    pieces, command = os.path.join(build, "pieces"), [ninja, "-C", build, *(n + "-quick" for n in names)]
    more, placed, said, again, saved = set(), 0.0, None, True, time.strftime("%H:%M:%S")
    before = _files(folder, more)
    while True:
        began = time.monotonic()
        with Alone(build):
            r = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace", env=env, **NO_WINDOW)
            try:
                words = r.communicate(timeout=WORDLESS)[0]
            except subprocess.TimeoutExpired:
                if placed:  # somebody may look at it
                    for n in names:
                        write_state(os.path.join(pieces, n + ".wasm"), builds=saved)
                words = r.communicate()[0]
        if r.returncode != 0 and re.search(r"has been modified since the (precompiled|module) ", words) and again:
            again = False
            common_again()
            continue
        again, now = True, _files(folder, more)
        late = now != before
        if late:
            saved = time.strftime("%H:%M:%S")
            # Saved while it was compiled: nobody knows which text was read. It is compiled again, whatever its time says.
            for path in {p for p in now if now[p] != before.get(p)}:
                _forget(build, names, path)
        before = now
        if r.returncode == 0:
            if not late or time.monotonic() - placed > LONGEST:
                for n in names:
                    _place(os.path.join(build, "quick", n + ".wasm"), os.path.join(pieces, n + ".wasm"))
                placed = time.monotonic()
            if not late:
                say("%s in %.1f s%s" % ("Built" if said is None else "Built again", time.monotonic() - began, "" if not said else ": nothing is wrong any more"))
                said = ""
                more |= _read_elsewhere(ninja, build, names, common, env)
                before = {**_files(folder, more), **before}
        elif not late:
            said = wrong_with(words)
            say(said + "\nIt was not built, and what ran goes on.")
            for n in names:
                write_state(os.path.join(pieces, n + ".wasm"), short(words, folder))
        while not late and _files(folder, more) == before:
            if ends():
                return
            time.sleep(LOOKS)
        before, saved = _files(folder, more), time.strftime("%H:%M:%S")


def _forget(build, names, path):
    stem = os.path.splitext(os.path.basename(path))[0]
    for n in names:
        at = os.path.join(build, "quick", n)
        for f in os.listdir(at) if os.path.isdir(at) else []:
            if f.endswith(".o") and (f.startswith(stem + "-") or not path.endswith(".cpp")):
                os.remove(os.path.join(at, f))


def _place(quick, library):
    """The quick one to where the session looks for it. The word that it is that comes first: nobody then finds it without."""
    write_state(library)
    with open(quick, "rb") as f, open(library + ".next", "wb") as to:
        to.write(f.read())
    _put(library + ".next", library)
