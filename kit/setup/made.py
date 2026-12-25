"""made: builds an application that `new` began, or any folder with a living_add_piece in its CMakeLists.txt.

    python weaveros.py make <folder> [--native] [--as <guest>] [-D <NAME>=<value>]...

For the box, where its compiler is here (`weaveros.py needs applications` gets that): one file for Windows and Linux, and
no compiler for this system is wanted. Where only that one is here, or with --native, the application is native. It says
which it made, and the line that loads it. With --as it loads it too, as that guest, and the session asks its person.
"""
import os
import re
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..")))
sys.path.insert(0, HERE)
import new  # noqa: E402
import source  # noqa: E402
import where  # noqa: E402
import system  # noqa: E402
from system import WINDOWS  # noqa: E402

PYTHON = "python" if WINDOWS else "python3"


def say(words, wrong=False):
    print(words, file=sys.stderr if wrong else sys.stdout, flush=True)
    return 1 if wrong else 0


def find(folder, repo):
    """Its folder: as it was said, or where `new` makes them."""
    for each in (folder, os.path.join(new.beside(repo), folder)):
        if os.path.isfile(os.path.join(each, "CMakeLists.txt")):
            return os.path.abspath(each)
    return ""


def make(folder, repo, native=False, who="", home="", define=()):
    helper, at = where.needs(), find(folder, repo)
    if not at:
        return say("weaveros: there is no application in %s: `%s weaveros.py new <name>` begins one" % (os.path.abspath(folder), PYTHON), True)
    cmake, ninja, box = helper.program("cmake"), helper.program("ninja"), helper.box_compiler()
    boxed = not native and bool(cmake and ninja and box)
    if not boxed:
        lacks = [n["name"] for n in helper.look("native" if native else "applications") if n["state"] != "here"]
        there = native or not [n for n in helper.look("native") if n["state"] != "here"]
        if (native and lacks) or not there:
            return say("weaveros: building it takes what is not here yet: %s.\n`%s weaveros.py needs %s` shows that, and gets it once you say yes." % (", ".join(lacks), PYTHON, "native" if native else "applications"), True)

    try:  # what `source` fetched for it, so that nothing is fetched now; what the line says goes before it
        define = [*source.options(source.given(at)), *define]
    except source.No:
        pass  # not all of it is here: cmake/chain.cmake fetches that, and says why where it cannot
    build = os.path.join(at, "build-boxed" if boxed else "build-native")
    # For the WeaverOS that makes it, by either name that such a project has for its folder.
    first = [cmake, "-S", at, "-B", build, "-Wno-unused-cli", *("-D%s=%s" % (name, repo.replace("\\", "/")) for name in ("WEAVEROS", "WEAVEROS_DIR")), *("-D" + each for each in define)]
    if boxed:
        first += ["-G", "Ninja", "-DCMAKE_MAKE_PROGRAM=" + ninja, "-DCMAKE_TOOLCHAIN_FILE=" + os.path.join(repo, "cmake", "box.toolchain.cmake"), "-DLIVING_WASI_SDK=" + box]
    elif not WINDOWS:
        first += ["-DCMAKE_BUILD_TYPE=Release"]
    began = time.monotonic()
    if made_elsewhere(build, {"WEAVEROS_DIR": repo, **({"LIVING_WASI_SDK": box, "CMAKE_CXX_COMPILER_AR": os.path.join(box, "bin", system.program("llvm-ar")), "CMAKE_MAKE_PROGRAM": ninja} if boxed else {})}):
        say("(It is built anew from the beginning: its folder, WeaverOS or a tool is in another place than the last time.)")
        shutil.rmtree(build)
    for step in (first, [cmake, "--build", build, "--config", "Release", "--target", "living-pieces", "--parallel", os.environ.get("CMAKE_BUILD_PARALLEL_LEVEL") or str(os.cpu_count() or 4)]):
        r = subprocess.run(step, capture_output=True, text=True, encoding="utf-8", errors="replace", env=helper.env())
        if r.returncode != 0:
            return say(wrong_with(r.stdout + r.stderr) + "\nIt was not built.", True)
    pieces = os.path.join(build, "pieces")
    names = sorted(f[:-4] for f in os.listdir(pieces) if f.endswith(".zip")) if os.path.isdir(pieces) else []
    if not names:
        return say("weaveros: no application was made: its CMakeLists.txt has no living_add_piece", True)
    for name in names:
        library = os.path.join(pieces, name + ".wasm") if boxed else built_native(build, name)
        assets = os.path.join(at, "assets")
        load = ["load", name, library, "--watch", *(["--assets", assets] if os.path.isdir(assets) else [])]
        say("%s is built, %s, in %d s: %s" % (name, "for the box" if boxed else "NATIVE, so that it can do what you can", time.monotonic() - began, library))
        if who:
            code = into_session(name, load, who, home)
            if code:
                return code
            continue
        whole = lambda f: '"%s"' % os.path.abspath(f).replace("\\", "/")  # noqa: E731 - as it can be said from any folder: whoever reads this may be elsewhere by then
        say("See it without a screen:\n     %s %s try %s" % (PYTHON, whole(os.path.join(HERE, "..", "..", "weaveros.py")), whole(folder)))
        say("Open it while it is being made, in WeaverOS's terminal: its window then changes whenever it is built.\n     " + " ".join('"%s"' % w if re.search(r"[\s\\]", w) else w for w in load))
        say("Put it in once it is finished, there too, or hand it to somebody who does:\n     take \"%s\"" % os.path.join(pieces, name + ".zip"))
    return 0


def made_elsewhere(build, now):
    """Whether this build folder was begun with a WeaverOS or a tool that is somewhere else now, or when the application itself
    was: CMake keeps to what it began with, and to where."""
    now = {"CMAKE_HOME_DIRECTORY": os.path.dirname(build), **now}
    try:
        with open(os.path.join(build, "CMakeCache.txt"), encoding="utf-8", errors="replace") as f:
            was = dict(re.findall(r"^(\w+):\w+=(.*)$", f.read(), re.M))
    except OSError:
        return False
    same = lambda a, b: os.path.normcase(os.path.normpath(a)) == os.path.normcase(os.path.normpath(b))  # noqa: E731
    return any(name in was and not same(was[name], path) for name, path in now.items())


def built_native(build, name):
    ending = ".dll" if WINDOWS else ".so"
    for each in (os.path.join(build, "Release", name + ending), os.path.join(build, name + ending)):
        if os.path.isfile(each):
            return each
    return os.path.join(build, name + ending)


def into_session(name, load, who, home):
    guest = [sys.executable, "-B", os.path.join(where.REPO, "kit", "guest", "guest.py"), *(["--home", home] if home else []), "--as", who]
    r = subprocess.run([*guest, "status"], capture_output=True, text=True, encoding="utf-8", errors="replace")
    if r.returncode != 0:
        return say((r.stdout + r.stderr).strip(), True)
    if any(line.split()[:1] == [name] for line in r.stdout.splitlines()):  # it is watched, and may not have been looked at yet
        load = ["reload", name, load[2]]
    r = subprocess.run([*guest, *load], capture_output=True, text=True, encoding="utf-8", errors="replace")
    said = (r.stdout + r.stderr).strip()
    waits = "waits for the person" in said
    return say(said, r.returncode != 0 and not waits)


def wrong_with(said):
    """What the compiler or CMake found wrong, without the commands that found it."""
    lines, out = [w for w in said.splitlines() if len(w) <= 600 and not re.match(r"FAILED:|ninja: build stopped|In file included|\[\d+/", w)], []
    keep = re.compile(r"error|warning C?\d|CMake (Error|Warning)|fatal", re.I)
    for i, line in enumerate(lines):
        if keep.search(line):
            out += [w for w in lines[i:i + (12 if "CMake Error" in line else 4)] if w not in out[-12:]]
    return "\n".join(out[:60] or lines[-20:])
