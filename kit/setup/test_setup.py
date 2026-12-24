"""test_setup: what the setup says and does about compilers, sources, a folder that was moved and a build that fails, on
folders made here, with a stand-in for the system (no session needed, and nothing is installed).

    python kit/setup/test_setup.py

The session's home and the rest of the way are in kit/checks/setup.py.
"""
import io
import json
import os
import shutil
import subprocess
import sys
import tempfile
import types

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, HERE)
import linux  # noqa: E402
import look  # noqa: E402
import new  # noqa: E402
import setup  # noqa: E402
import windows  # noqa: E402

held = failed = 0


def check(what, ok, seen=""):
    global held, failed
    print(("held    " if ok else "FAILED  ") + what + ("" if ok else "   (saw: %s)" % str(seen).strip()))
    held, failed = held + bool(ok), failed + (not ok)


def stand_in(top, **has):
    """A system with a Git, a compiler and a CMake 4.5, but for what `has` says."""
    s = types.SimpleNamespace(**{k: v for k, v in vars(windows if os.name == "nt" else linux).items() if not k.startswith("__")})
    here = {"git": shutil.which("git"), "cmake": program(top, "cmake", "cmake version 4.5.1"), "compiler": (True, "a compiler"), **has}
    s.system = lambda: (True, "a PC")
    s.which = lambda name: here[name] or ""
    s.compiler = lambda: here["compiler"]
    s.get = lambda what: (has.get("line", ""), "https://example.invalid/" + what, "small")
    s.program_of = lambda pid: ""
    s.who_listens = lambda port: None
    s.blocked = lambda file: False
    return s


def program(top, name, says):
    """A program that says one thing."""
    file = os.path.join(top, "%s-%d%s" % (name, abs(hash(says)) % 10000, ".cmd" if os.name == "nt" else ""))
    with open(file, "w") as f:
        f.write("@echo %s\n" % says if os.name == "nt" else "#!/bin/sh\necho '%s'\n" % says)
    os.chmod(file, 0o755)
    return file


def write(folder, name, value):
    file = os.path.join(folder, name)
    os.makedirs(os.path.dirname(file), exist_ok=True)
    with open(file, "w", encoding="utf-8") as f:
        f.write(value if isinstance(value, str) else json.dumps(value))
    return file


def files(folder):
    return {os.path.relpath(os.path.join(d, n), folder): os.path.getmtime(os.path.join(d, n)) for d, _, names in os.walk(folder) for n in names}


def main():
    top = os.path.realpath(tempfile.mkdtemp(prefix="weaveros-setup-test-"))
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
        return look.Place(system, repo=repo, home=os.path.join(repo, "..", "data", "session"), data=os.path.join(repo, "..", "data"))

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

    try:
        # ---- what it takes to build ----
        flag = os.path.join(top, "installed")
        line = '"%s" -c "open(r\'%s\', \'w\')"' % (sys.executable, flag)
        p = clone(stand_in(top, compiler=(False, "none is here"), line=line))
        before = files(p.repo)
        _, rows, said = types_(p, "q")
        check("a compiler that is missing is said to be, with what it is for", rows["compiler"].state == look.MISSING and "A compiler turns source into programs" in said, said)
        check("and the very line that would get it, before it is run", line in said and "https://example.invalid/compiler" in said and not os.path.exists(flag), said)
        types_(p, "yes please", "s", "s", "q")
        check("what is neither Enter nor a letter it knows does nothing", not os.path.exists(flag) and files(p.repo) == before)
        types_(p, "", "q")
        check("Enter runs that line", os.path.exists(flag))
        p = clone(stand_in(top, compiler=(False, "none is here")))
        _, _, said = types_(p, "", "q")
        check("where nothing can install it, it says where a person gets it, and looks again", said.count("get it from https://example.invalid/compiler") == 2 and "do it" not in said.split("Compiler (")[1], said)
        p = clone(stand_in(top, cmake=program(top, "cmake", "cmake version 3.31.2")))
        _, rows, said = types_(p, "q")
        check("a CMake that is too old is said to be, with both numbers", "3.31.2 is here, and WeaverOS takes 4.2" in said, said)

        # ---- the sources ----
        p = clone(stand_in(top), local="{\"loom\": ")
        _, rows, said = types_(p, "", "q")
        check("a weaveros.local.json that cannot be read is set aside, and still there", "Sets it aside" in said and rows["sources"].state == look.DONE and any(f.startswith("weaveros.local.json.before-") for f in os.listdir(p.repo)), said)
        gone = os.path.join(top, "gone")
        p = clone(stand_in(top), local={"zengine": {"from": "path", "path": gone}, "loom": {"from": "path", "path": "../../loom"}})
        loom, zengine = os.path.join(top, "loom"), os.path.join(top, "zengine")
        _, rows, said = types_(p, top, loom, '"%s"' % zengine, "q")
        now = json.load(open(os.path.join(p.repo, "weaveros.local.json")))
        check("a folder that is gone is asked for, until there is one with Zengine in it", "there is no Zengine in " + top in said and now["zengine"]["path"] == zengine.replace("\\", "/") and rows["sources"].state == look.DONE, said)
        check("and Loom's folder is not taken for Zengine's", "there is no Zengine in " + loom in said, said)
        check("and what else the file says stays", now["loom"] == {"from": "path", "path": "../../loom"}, now)
        nowhere = {"from": "fetch", "repo": "file:///" + gone.replace("\\", "/"), "ref": "x"}
        p = clone(stand_in(top), sources={"loom": nowhere, "zengine": nowhere, "wasmtime": {"from": "archive"}})
        _, rows, said = types_(p, "q")
        check("one that cannot be fetched is known before anything is built, with Git's own words", rows["sources"].state == look.WRONG and "Loom cannot be fetched" in said and "Git says:" in said and "does not give it out to you" in said, said)

        # ---- the programs ----
        p = clone(stand_in(top))
        write(p.repo, "build/CMakeCache.txt", "CMAKE_HOME_DIRECTORY:INTERNAL=C:/somewhere/else\n")
        _, rows, said = types_(p, "", "q")
        check("a clone that was moved has its old build set aside", "This folder was at" in said and rows["built"].state == look.MISSING and any(f.startswith("build.before-") for f in os.listdir(p.repo)), said)
        p = clone(stand_in(top))
        write(p.repo, "weaveros.py", "import sys; print('fine\\nx.cpp(3): error C2065: no such name\\nmore'); sys.exit(1)")
        _, _, said = types_(p, "", "q")
        check("a build that fails says what went wrong first, and where the rest is", "error C2065: no such name" in said and "setup.log" in said and "fine" not in said, said)

        def built(p):
            for f in p.programs():
                write(os.path.dirname(f), os.path.basename(f), "")
        p = clone(stand_in(top, compiler=(False, "none is here"), git=""))
        built(p)
        rows = {r.id: r for r in setup.look_at_all(p, setup.Page(io.StringIO()), {})}
        check("what only building takes is not missed once it is built", rows["compiler"].state == rows["git"].state == look.EXTRA and not rows["compiler"].mend, rows["compiler"])
        os.remove(p.programs()[1])
        rows = {r.id: r for r in setup.look_at_all(p, setup.Page(io.StringIO()), {})}
        check("one program that is gone makes it built in part, and the compiler missing", rows["built"].words == "built in part" and rows["compiler"].state == look.MISSING, rows["built"])

        # ---- how it ends ----
        p = clone(stand_in(top))
        try:
            types_(p, end=KeyboardInterrupt)
            check("Ctrl+C ends it", False)
        except KeyboardInterrupt:  # which main says in words
            check("Ctrl+C ends it", True)
        out = io.StringIO()
        code = setup.close(p, setup.Page(out), setup.look_at_all(p, setup.Page(io.StringIO()), {}), False)
        check("what is still open is said, with how to go on", code == 1 and "Still open: programs, session home, your name, the session, the terminal." in out.getvalue() and "Run `python weaveros.py setup` again" in out.getvalue(), out.getvalue())
        before = files(p.repo)
        setup.check(p, setup.Page(io.StringIO()))
        check("a look changes nothing", files(p.repo) == before)
        r = subprocess.run([sys.executable, "-B", os.path.join(HERE, "setup.py"), "--check", "--home", os.path.join(top, "none", "session")], capture_output=True, encoding="ascii", errors="strict",
                           env={**os.environ, "PYTHONIOENCODING": "ascii:strict", "WEAVEROS_DATA": os.path.join(top, "none")})
        check("it can be read where there are no signs but ASCII's", "WeaverOS: what is here" in r.stdout and "Traceback" not in r.stderr, r.stdout + r.stderr)

        # ---- a session that runs, and a clone that is not built (again) ----
        s = stand_in(top)
        s.program_of = lambda pid: s.session_parts[0]
        p = clone(s)
        write(p.home, "door.json", {"pid": 7}), write(p.home, "guests.json", {"listen": 1, "guests": [{"name": "ada", "credential": "x", "person": True}]})
        write(p.data, "terminal/settings.json", {"name": "ada"})
        built, look.where.loom_client = look.where.loom_client, lambda: ""
        row = look.look_session(p)
        look.where.loom_client = built
        check("a session that cannot be asked yet is not said to give no answer", row.state == look.DONE and row.words == "it runs (process 7)", row)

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

        # ---- a first application ----
        repo = clone(stand_in(top)).repo
        code, said = new.make("my-garden", repo)
        folder = os.path.join(os.path.dirname(repo), "my-garden")
        text = "".join(open(os.path.join(folder, f), encoding="utf-8").read() for f in ("my-garden.cpp", "CMakeLists.txt")) if code == 0 else ""
        check("`new` makes a folder beside the clone, with its name in it", code == 0 and "class MyGarden : public GameState" in text and "living_add_piece(my-garden my-garden.cpp ABOUT " in text and "@" not in text, text)
        check("and says the lines that build and load it", 'cmake --build "%s"' % os.path.join(folder, "build") in said and "load my-garden " in said and "--watch" in said, said)
        check("with the folder for its pictures, which is there", '--assets "%s"' % os.path.join(folder, "assets") in said and os.path.isdir(os.path.join(folder, "assets")), said)
        before = files(folder)
        code, said = new.make("my-garden", repo)
        check("what is there already is left alone", code == 1 and "nothing was written" in said and files(folder) == before, said)
        check("a name that is none is refused", all(new.make(bad, repo)[0] == 2 for bad in ("", "My", "a b", "../x", "1st")))
        check("and one that Zengine has itself makes a class of another name", new.make("button", repo)[0] == 0 and "class ButtonApp " in open(os.path.join(os.path.dirname(repo), "button", "button.cpp")).read())
    finally:
        shutil.rmtree(top, ignore_errors=True)
    print("%d of %d held" % (held, held + failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
