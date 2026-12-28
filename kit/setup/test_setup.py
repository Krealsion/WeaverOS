"""test_setup: what the setup says and does about compilers, sources, a folder that was moved and a build that fails, on
folders made here, with a stand-in for the system (no session needed, and nothing is installed).

The session's home and the rest of the way are in kit/checks/setup.py.
"""
CHECK = {"seconds": 40, "needs": ["nothing"]}

import contextlib
import io
import json
import os
import shutil
import subprocess
import sys
import types

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "checks"))
import own  # noqa: E402

sys.path.insert(0, HERE)
import linux  # noqa: E402
import look  # noqa: E402
import made  # noqa: E402
import new  # noqa: E402
import setup  # noqa: E402
import windows  # noqa: E402

c = own.Check()
check = c.that


class Helper:
    """A stand-in for kit/needs: Git, a CMake and a compiler are here, but for what `lacks` names, and its question is
    answered as `says` has it."""

    def __init__(self, *lacks, says=0):
        self.lacks, self.says, self.asked = list(lacks), says, 0

    def wanted_for(self, purpose):
        return [{"id": id, "short": short, "at_least": "4.2"} for id, short in (("git", "Git"), ("cmake", "CMake"), ("compiler", "Compiler"))]

    def look(self, purpose):
        return [{"id": n["id"], "state": "missing" if n["id"] in self.lacks else "here", "version": "4.5.1", "called": ""} for n in self.wanted_for(purpose)]

    def get(self, purpose):
        self.asked += 1
        if self.says == 0:
            self.lacks = []
        return self.says

    def program(self, name):
        return shutil.which(name) or ""

    def env(self):
        return dict(os.environ)


def stand_in(*lacks, says=0):
    """A system on which the session's own parts never run, and that helper."""
    s = types.SimpleNamespace(**{k: v for k, v in vars(windows if os.name == "nt" else linux).items() if not k.startswith("__")})
    s.system = lambda: (True, "a PC")
    s.program_of = lambda pid: ""
    s.who_listens = lambda port: None
    s.blocked = lambda file: False
    s.stand_in = Helper(*lacks, says=says)
    return s


def write(folder, name, value):
    file = os.path.join(folder, name)
    os.makedirs(os.path.dirname(file), exist_ok=True)
    with open(file, "w", encoding="utf-8") as f:
        f.write(value if isinstance(value, str) else json.dumps(value))
    return file


def files(folder):
    return {os.path.relpath(os.path.join(d, n), folder): os.path.getmtime(os.path.join(d, n)) for d, _, names in os.walk(folder) for n in names}


def open_doors():
    """Nobody is turned away for what was not tried: it is said, and whoever sits there decides."""
    class Untried:
        class system:
            @staticmethod
            def system():
                return False, "Windows 10, 64-bit: it was tried on Windows 11 alone"
    row = look.look_system(Untried)
    check("a system that nobody tried is said, and holds nothing up", row.state == look.EXTRA and row.mend is None and "tried" in row.words, row)
    was = windows.sys.getwindowsversion if hasattr(windows.sys, "getwindowsversion") else None
    if was:
        for build, runs, word in ((19045, True, "lightly tested"), (14393, False, "most likely not open")):
            try:
                windows.sys.getwindowsversion = lambda build=build: types.SimpleNamespace(build=build, major=10)
                ok, words = windows.system()
            finally:
                windows.sys.getwindowsversion = was
            check("Windows 10, build %d, is told what is known of it" % build, ok == runs and word in words, words)
    repo = os.path.join(HERE, "..", "..", "release")
    with open(os.path.join(repo, "windows", "weaveros.iss"), encoding="utf-8-sig") as f:
        iss = f.read()
    check("Windows' installer lets in whoever can begin it, and says what was not tried", "\nMinVersion=10.0\n" in iss and "lightly tested on Windows 10" in iss, [l for l in iss.splitlines() if "MinVersion" in l])
    with open(os.path.join(repo, "linux", "install.sh"), encoding="utf-8") as f:
        sh = f.read()
    refuses = [l for l in sh.splitlines() if "stop " in l and ("uname -m" in l or "glibc" in l or "C++ library" in l)]
    check("and so does the one for Linux", not refuses and sh.count("risk \"") == 4 and "You can try it all the same" in sh, refuses)


def main():
    open_doors()
    top = own.folder("setup")
    n = [0]

    def clone(system, sources=None, local=None):
        """A clone with nothing built. Loom and Zengine are in folders here, unless told otherwise."""
        n[0] += 1
        repo = os.path.join(top, "clone-%d" % n[0], "WeaverOS")
        write(top, "loom/CMakeLists.txt", "cmake_minimum_required(VERSION 4.2)\nproject(loom\n  VERSION 1)\n")
        write(top, "zengine/CMakeLists.txt", "project(zengine VERSION 0.3.0 LANGUAGES CXX)\n")
        write(repo, "CMakeLists.txt", ""), write(repo, "weaveros.py", "import sys; sys.exit(0)")
        by_path = {name: {"from": "path", "path": os.path.join(top, name).replace("\\", "/")} for name in ("loom", "zengine")}
        write(repo, "weaveros.json", sources or {**by_path, "wasmtime": by_path["loom"]})
        if local is not None:
            write(repo, "weaveros.local.json", local)
        return look.Place(system, repo=repo, home=os.path.join(repo, "..", "data", "session"), data=os.path.join(repo, "..", "data"), helper=system.stand_in)

    def types_(p, *lines, end=EOFError):
        """The wizard, with these lines typed: (whether it went to its end, its rows by name, what it said)."""
        out, left = io.StringIO(), list(lines)

        def ask(prompt):
            out.write(prompt + "\n")
            if not left:
                raise end
            return left.pop(0)
        page = setup.Page(out, ask)
        rows, to_end = setup.go_through(p, page)
        return to_end, {r.id: r for r in rows}, out.getvalue()

    # ---- what it takes to build ----
    p = clone(stand_in("compiler", "cmake", says=3))
    before = files(p.repo)
    _, rows, said = types_(p, "q")
    check("what is missing to build is handed to the helper, which shows and asks: once, and nothing before it", p.helper.asked == 1 and "Enter: do it" not in said, said)
    check("when nothing is got, it is still said to be missing, and the build is not offered", rows["compiler"].state == rows["cmake"].state == look.MISSING and not rows["built"].mend and "takes what is missing above" in said, said)
    check("and nothing was changed", files(p.repo) == before)
    p = clone(stand_in("compiler"))
    _, rows, said = types_(p, "q")
    check("once it is got, the setup goes on by itself to what comes next", p.helper.asked == 1 and rows["compiler"].state == look.DONE and "Programs (not built yet)" in said, said)

    # ---- the sources ----
    p = clone(stand_in(), local="{\"loom\": ")
    _, rows, said = types_(p, "", "q")
    check("a weaveros.local.json that cannot be read is set aside, and still there", "Sets it aside" in said and rows["sources"].state == look.DONE and any(f.startswith("weaveros.local.json.before-") for f in os.listdir(p.repo)), said)
    gone = os.path.join(top, "gone")
    p = clone(stand_in(), local={"zengine": {"from": "path", "path": gone}, "loom": {"from": "path", "path": "../../loom"}})
    loom, zengine = os.path.join(top, "loom"), os.path.join(top, "zengine")
    _, rows, said = types_(p, top, loom, '"%s"' % zengine, "q")
    now = json.load(open(os.path.join(p.repo, "weaveros.local.json")))
    check("a folder that is gone is asked for, until there is one with Zengine in it", "there is no Zengine in " + top in said and now["zengine"]["path"] == zengine.replace("\\", "/") and rows["sources"].state == look.DONE, said)
    check("and Loom's folder is not taken for Zengine's", "there is no Zengine in " + loom in said, said)
    check("and what else the file says stays", now["loom"] == {"from": "path", "path": "../../loom"}, now)
    nowhere = {"from": "fetch", "repo": "file:///" + gone.replace("\\", "/"), "ref": "x"}
    p = clone(stand_in(), sources={"loom": nowhere, "zengine": nowhere, "wasmtime": {"from": "archive"}})
    _, rows, said = types_(p, "q")
    check("one that cannot be fetched is known before anything is built, with Git's own words", rows["sources"].state == look.WRONG and "Loom cannot be fetched" in said and "Git says:" in said and "does not give it out to you" in said, said)

    # ---- the programs ----
    p = clone(stand_in())
    write(p.repo, "build/CMakeCache.txt", "CMAKE_HOME_DIRECTORY:INTERNAL=C:/somewhere/else\n")
    _, rows, said = types_(p, "", "q")
    check("a clone that was moved has its old build set aside", "This folder was at" in said and rows["built"].state == look.MISSING and any(f.startswith("build.before-") for f in os.listdir(p.repo)), said)
    p = clone(stand_in())
    write(p.repo, "weaveros.py", "import sys; print('fine\\nx.cpp(3): error C2065: no such name\\nmore'); sys.exit(1)")
    _, _, said = types_(p, "", "q")
    check("a build that fails says what went wrong first, and where the rest is", "error C2065: no such name" in said and "setup.log" in said and "fine" not in said, said)
    p = clone(stand_in())
    write(p.repo, "weaveros.py", "import sys; print('CMake Error at a.cmake:32 (message):\\n  nobody says where it is.\\nCall Stack'); sys.exit(1)")
    _, _, said = types_(p, "", "q")
    check("and with CMake's words not only where, but what", "nobody says where it is" in said and "Call Stack" not in said, said)

    def built(p):
        for f in p.programs():
            write(os.path.dirname(f), os.path.basename(f), "")
    p = clone(stand_in("compiler", "git"))
    built(p)
    rows = {r.id: r for r in setup.look_at_all(p, setup.Page(io.StringIO()), {})}
    check("what only building takes is not missed once it is built", rows["compiler"].state == rows["git"].state == look.EXTRA and not rows["compiler"].mend, rows["compiler"])
    os.remove(p.programs()[1])
    rows = {r.id: r for r in setup.look_at_all(p, setup.Page(io.StringIO()), {})}
    check("one program that is gone makes it built in part, and the compiler missing", rows["built"].words.startswith("built in part; that takes") and rows["compiler"].state == look.MISSING, rows["built"])

    # ---- how it ends ----
    p = clone(stand_in())
    try:
        types_(p, end=KeyboardInterrupt)
        check("Ctrl+C ends it", False)
    except KeyboardInterrupt:  # which main says in words
        check("Ctrl+C ends it", True)
    out = io.StringIO()
    code = setup.close(p, setup.Page(out), setup.look_at_all(p, setup.Page(io.StringIO()), {}), False)
    check("what is still open is said, with how to go on", code == 1 and "Still open: programs, session home, your name, the session, the terminal." in out.getvalue() and "Run `%s weaveros.py setup` again" % p.system.python in out.getvalue(), out.getvalue())
    before = files(p.repo)
    setup.check(p, setup.Page(io.StringIO()))
    check("a look changes nothing", files(p.repo) == before)
    r = subprocess.run([sys.executable, "-B", os.path.join(HERE, "setup.py"), "--check", "--home", os.path.join(top, "none", "session")], capture_output=True, encoding="ascii", errors="strict",
                       env={**os.environ, "PYTHONIOENCODING": "ascii:strict", "WEAVEROS_DATA": os.path.join(top, "none")})
    check("it can be read where there are no signs but ASCII's", "WeaverOS: what is here" in r.stdout and "Traceback" not in r.stderr, r.stdout + r.stderr)

    # ---- the two systems ----
    asked = {k for k in vars(windows) if not k.startswith("_") and k not in ("ctypes", "json", "os", "shutil", "subprocess", "sys")}
    check("linux.py answers all that windows.py does", asked <= set(vars(linux)), asked - set(vars(linux)))
    if os.name == "nt":
        check("Windows' own numbers: this program runs, and one that ended does not", windows.program_of(os.getpid()).startswith("python"), windows.program_of(os.getpid()))
        done = subprocess.Popen([sys.executable, "-c", ""])
        done.wait()  # its number is still held here
        check("though somebody holds it still", windows.program_of(done.pid) == "")
        marked = write(top, "marked.exe", "")
        check("a file that is from here is not marked", not windows.blocked(marked))
        with open(marked + ":Zone.Identifier", "w") as f:
            f.write("[ZoneTransfer]\nZoneId=3\n")
        check("one that came from elsewhere is", windows.blocked(marked))

    # ---- a session that runs, and a clone that is not built (again) ----
    s = stand_in()
    s.program_of, s.held = lambda pid: s.session_parts[0], lambda file: True
    p = clone(s)
    write(p.home, "door.json", {"pid": 7}), write(p.home, "guests.json", {"listen": 1, "guests": [{"name": "ada", "credential": "x", "person": True}]})
    write(p.data, "terminal/settings.json", {"name": "ada"})
    client, look.where.loom_client = look.where.loom_client, lambda: ""
    row = look.look_session(p)
    look.where.loom_client = client
    check("a session that cannot be asked yet is not said to give no answer", row.state == look.DONE and row.words == "it runs (process 7)", row)

    # ---- a first application ----
    repo = clone(stand_in()).repo
    code, said = new.make("my-garden", repo)
    folder = os.path.join(os.path.dirname(repo), "my-garden")
    text = "".join(open(os.path.join(folder, f), encoding="utf-8").read() for f in ("my-garden.cpp", "CMakeLists.txt")) if code == 0 else ""
    check("`new` makes a folder beside the clone, with its name in it", code == 0 and "class MyGarden : public GameState" in text and "living_add_piece(my-garden my-garden.cpp ABOUT " in text and "@" not in text, text)
    check("and says the line that builds it", 'weaveros.py make "%s"' % folder in said, said)
    installed = os.path.join(top, "Programs", "WeaverOS")
    write(installed, "files.txt", ""), write(installed, "unins000.exe", ""), write(installed, "source/WeaverOS/CMakeLists.txt", "")
    check("the source that an installer brought is no place for it: that is a folder of the person's own", new.beside(os.path.join(installed, "source", "WeaverOS")) == os.path.join(os.path.expanduser("~"), "weaveros-applications") and new.beside(repo) == os.path.dirname(repo), new.beside(repo))
    check("with the folder for its pictures", os.path.isdir(os.path.join(folder, "assets")))
    looked = look.where.needs()
    was, looked.program, looked.box_compiler, looked.look = (looked.program, looked.box_compiler, looked.look), lambda name: "", lambda: "", lambda *purposes, only=(): [{"id": "wasi-sdk", "name": "The compiler for the box", "state": "missing"}]
    out = io.StringIO()
    with contextlib.redirect_stderr(out):
        code = made.make("my-garden", repo)
    looked.program, looked.box_compiler, looked.look = was
    check("`make` without what it takes says what is missing, and which word gets it", code == 1 and "The compiler for the box" in out.getvalue() and "weaveros.py needs applications" in out.getvalue(), out.getvalue())
    write(folder, "build-boxed/CMakeCache.txt", "LIVING_WASI_SDK:STRING=C:/old/wasi-sdk-34\nWEAVEROS_DIR:UNINITIALIZED=%s\n" % repo.replace("\\", "/"))
    at = os.path.join(folder, "build-boxed")
    check("a build that was begun with a tool from another place is known for one", made.made_elsewhere(at, {"LIVING_WASI_SDK": "C:/new/wasi-sdk-34"}) and made.made_elsewhere(at, {"WEAVEROS_DIR": top}))
    check("and one that was begun with the same is not, nor one that is not there", not made.made_elsewhere(at, {"LIVING_WASI_SDK": os.sep.join(("C:", "old", "wasi-sdk-34")), "WEAVEROS_DIR": repo}) and not made.made_elsewhere(os.path.join(folder, "none"), {"WEAVEROS_DIR": top}))
    here = "CMAKE_HOME_DIRECTORY:INTERNAL=%s\nWEAVEROS_DIR:UNINITIALIZED=%s\n"
    write(folder, "build-boxed/CMakeCache.txt", here % (os.path.join(top, "before").replace("\\", "/"), repo.replace("\\", "/")))
    check("nor does one go on that was begun when the application's own folder was elsewhere", made.made_elsewhere(at, {"WEAVEROS_DIR": repo}))
    write(folder, "build-boxed/CMakeCache.txt", here % (folder.replace("\\", "/"), repo.replace("\\", "/")))
    check("and one begun where it is does", not made.made_elsewhere(at, {"WEAVEROS_DIR": repo}))
    with contextlib.redirect_stderr(out):
        code = made.make("nothing", repo)
    check("and one that is not there says how one is begun", code == 1 and "weaveros.py new <name>" in out.getvalue(), out.getvalue())
    check("of what a compiler says, the errors are shown and the long commands are not",
          made.wrong_with("[1/2] x\nFAILED: a.o\nclang " + "-I" * 400 + " error\na.cpp:3:1: error: no such thing\n    3 | x\n      | ^\nninja: build stopped") == "a.cpp:3:1: error: no such thing\n    3 | x\n      | ^")
    before = files(folder)
    code, said = new.make("my-garden", repo)
    check("what is there already is left alone", code == 1 and "nothing was written" in said and files(folder) == before, said)
    check("a name that is none is refused", all(new.make(bad, repo)[0] == 2 for bad in ("", "My", "a b", "../x", "1st")))
    check("and one that Zengine has itself makes a class of another name", new.make("button", repo)[0] == 0 and "class ButtonApp " in open(os.path.join(os.path.dirname(repo), "button", "button.cpp")).read())
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
