"""universe: a parallel universe of the shared session, to try a change in apart from it.

    python kit/mcp/universe.py --as ada make <name> [--from own|shared] [--branch <ref>]
                                            [--pieces all|none|<a,b>] [--windowed]
    python kit/mcp/universe.py --as ada list | status <name> | start <name> | stop <name>
    python kit/mcp/universe.py --as ada drop <name>
    python kit/mcp/universe.py --as ada check <ref>     may <ref> go into main by itself?

A universe is a session of its own, in `<checkout>/.universes/<name>/`, begun as a copy of the
shared session as it is now: what its pieces and weaves keep (`held/`, asked to be put down first),
its mail and pieces' own folders, and its list of pieces and weaves
(`pieces.json`). Not copied: its guests, door, lock, keeper, logs and the
program and its copies, which are the universe's own. It runs on a port of its own (from 7850),
headless unless `--windowed`, with a guests file naming the agent alone, kept by the keeper as an
agent's own Loom is, so it outlives the agent's session and the app.

What it runs, the shared code with a proposed change:

  --from shared   the shared session's own program and the core it runs now: the shared session
                  exactly, apart, to try something on without touching it
  --from own      (the default) the agent's own build of the session (`build/session/Release`),
                  and the agent's own pieces from its own build, watched, so its next build of a
                  piece is running there at once; everyone else's pieces as the shared session
                  has them
  --branch <ref>  main with <ref> merged, in a git worktree of its own (`<universe>/src`), the
                  session built there (`<universe>/build`): someone's proposal, run as it would be
                  once merged; it takes a few minutes, said as it goes

`--pieces` says which of the shared session's pieces and weaves come in (by default all).

`check <ref>` is the test of a change someone proposes: the commits of <ref> main does not have yet
(by their changes, so one already there under another hash is not taken twice) put onto main in
a worktree, the whole tree built and every case run (`ctest`), a universe started from that build
with all of the shared session's pieces and weaves, none in trouble, and every shape compared with
main's: one whose fields changed under the same name and version (a field added, taken out,
renamed or retyped) is said, as that waits on its owner. It ends with yes or no, and why, and keeps
what it found in `.universes/check-<name>.txt`.
Everything said to the shared session can be said to a universe: `guest.py --home <universe>` or
the MCP's `on <name> <line>`. `drop` ends it and takes its folder (and worktree) away.
"""

import argparse
import contextlib
import io
import json
import os
import shutil
import socket
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..", "guest")))
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..")))
import system  # noqa: E402
import where  # noqa: E402

where.use_loom_client()

SHARED_HOME = where.HOME
FIRST_PORT = 7850
#: The shared home's files and folders a universe does not take: they say who may come in, who
#: holds what, what ran and where, or they are the shared session's own program.
NOT_COPIED = {
    "guests.json", "door.json", "lock.json", "lock.log", "keeper.json", "keeper.lock",
    "keeper.log", "keeper.py", where.KEEPER, "keeper.stop", "session.log", "session.out", "session.args",
    "program", "program.previous", "next", "cores", "core",
    "running", "pictures", "pieces.json", "session.lock", "crashed",
}


HALF_WRITTEN = shutil.ignore_patterns("*.next", "*.tmp", "*.writing", "*.part")


def _copy_if_there(src, dst):
    try:
        return shutil.copy2(src, dst)
    except FileNotFoundError:
        return dst


SHAPE_TREES = ("session", "core")


def shapes_in(root):
    """Every shape a header says, by (name, version): its members as declared, defaults and remarks
    left out, so what goes on the wire is what is compared."""
    import re
    out = {}
    macro = re.compile(r'ZENGINE_SHAPE\(\s*(\w+)\s*,\s*"([^"]+)"\s*,\s*(\d+)')
    for top in SHAPE_TREES:
        for dirpath, _, files in os.walk(os.path.join(root, top)):
            for f in files:
                if not f.endswith((".hpp", ".h")):
                    continue
                try:
                    with open(os.path.join(dirpath, f), encoding="utf-8", errors="replace") as fh:
                        text = fh.read()
                except OSError:
                    continue
                if "SHAPE(" not in text:
                    continue
                for m in macro.finditer(text):
                    cls, spoken, ver = m.group(1), m.group(2), int(m.group(3))
                    start = text.rfind("struct " + cls, 0, m.start())
                    body = text[text.find("{", start) + 1:m.start()] if start >= 0 else ""
                    body = re.sub(r"//[^\n]*", "", body)
                    body = re.sub(r"\s*=\s*[^;{}]*;", ";", body)  # defaults are not on the wire
                    body = re.sub(r"\{[^{}]*\}", "", body)  # a default made with braces, too
                    fields = re.search(r"ZEN_FIELDS\(([^)]*)\)", text[m.start():m.start() + 400])
                    sig = " ".join(body.split()) + " | " + (" ".join(fields.group(1).split())
                                                            if fields else "")
                    out[(spoken, ver)] = sig
    return out


def shape_changes(before_root, after_root):
    """Shapes said in both trees, by name and version, whose fields are not the same."""
    a, b = shapes_in(before_root), shapes_in(after_root)
    return sorted("%s v%d" % k for k in a if k in b and a[k] != b[k])


class Refused(Exception):
    pass


def say(*words):
    print(*words, flush=True)


class Universes(object):
    def __init__(self, who, checkout, shared=SHARED_HOME):
        self.who, self.checkout, self.shared = who, os.path.abspath(checkout), shared
        self.root = os.path.join(self.checkout, ".universes")

    def home(self, name):
        if not name or not all(c.isalnum() or c in "-_" for c in name):
            raise Refused("a universe's name is letters, digits, - and _, not '%s'" % name)
        return os.path.join(self.root, name)

    def names(self):
        try:
            return sorted(n for n in os.listdir(self.root)
                          if os.path.isfile(os.path.join(self.root, n, "universe.json")))
        except OSError:
            return []

    def there(self, name):
        """The home of the universe of that name, which there is."""
        home = self.home(name)
        if not os.path.isfile(os.path.join(home, "universe.json")):
            raise Refused("there is no universe called %s: %s" % (name, "there is " + ", ".join(self.names()) if self.names() else "there is none yet, and `universe make %s` makes one" % name))
        return home

    def about(self, name):
        with open(os.path.join(self.home(name), "universe.json"), encoding="utf-8") as f:
            return json.load(f)

    # ---- making one ------------------------------------------------------------------------

    def make(self, name, source="own", branch=None, pieces="all", windowed=False):
        home = self.home(name)
        if os.path.exists(home):
            raise Refused("there is a universe called %s already: drop it first, or start it"
                          % name)
        if branch:
            source = "branch"
        port = self._free_port()
        system.private_folder(home)
        try:
            program, core = self._program(home, source, branch)
            self._copy_state(home)
            self._pieces(home, source, pieces)
            system.made_private(os.path.join(home, "guests.json"), json.dumps({"listen": str(port), "guests": [
                {"name": self.who, "credential": os.urandom(16).hex()}]}, indent=2))
            # A try of its maker's own: nothing asks the person in it.
            args = ["--developer"] + ([] if windowed else ["--headless"]) + (["--core", core] if core else [])
            with open(os.path.join(home, "session.args"), "w", encoding="utf-8") as f:
                f.write("".join(a + "\n" for a in args))
            said = self._keeper("install", home, "--from", program)
            with open(os.path.join(home, "universe.json"), "w", encoding="utf-8") as f:
                json.dump({"name": name, "owner": self.who, "port": port, "from": source,
                           "branch": branch or "", "pieces": pieces, "made":
                           time.strftime("%Y-%m-%d %H:%M:%S"), "program": program,
                           "core": core or ""}, f, indent=2)
            say(said)
        except BaseException:
            self._take_away(home)
            raise
        return self.start(name)

    def _program(self, home, source, branch):
        """The folder the universe's program is installed from, and a core to run instead of the
        program's own (or None)."""
        if source == "own":
            built = where.built(self.checkout)
            if not os.path.isfile(os.path.join(built, where.SESSION)):
                raise Refused("no session built at %s: build the session first" % built)
            return built, None
        if source == "shared":
            program = os.path.join(self.shared, "program")
            cores = sorted((os.path.join(self.shared, "core", n) for n in
                            os.listdir(os.path.join(self.shared, "core")) if system.is_library(n)),
                           key=os.path.getmtime)
            if not cores:
                return program, None
            # The core the shared session runs now, copied: the shared one is its, in use.
            os.makedirs(os.path.join(home, "cores"))
            core = os.path.join(home, "cores", system.library("shared-core"))
            shutil.copy2(cores[-1], core)
            return program, core
        if source == "branch":
            return self._build_branch(home, branch), None
        raise Refused("a universe is made --from own or --from shared, or from a --branch")

    def _build_branch(self, home, branch):
        src, build = os.path.join(home, "src"), os.path.join(home, "build")
        git = ["git", "-C", self.checkout]
        if where.shared_remote(self.checkout):
            subprocess.run(git + ["fetch", "-q", "shared"], check=False)
        p = subprocess.run(git + ["worktree", "add", "--detach", src, where.base_branch(self.checkout)],
                           capture_output=True, text=True)
        if p.returncode != 0:
            raise Refused("no worktree of main: " + (p.stderr or p.stdout).strip())
        ref = branch if subprocess.run(["git", "-C", src, "rev-parse", "--verify", "-q", branch],
                                       capture_output=True).returncode == 0 else "shared/" + branch
        p = subprocess.run(["git", "-C", src, "-c", "user.name=universe", "-c",
                            "user.email=universe@localhost", "merge", "--no-edit", "-q", ref],
                           capture_output=True, text=True)
        if p.returncode != 0:
            subprocess.run(["git", "-C", src, "merge", "--abort"], capture_output=True)
            raise Refused("%s does not merge onto main without conflicts: %s"
                          % (branch, (p.stdout + p.stderr).strip()[-600:]))
        say("main with %s merged, in %s; building the session there (a few minutes)" %
            (branch, src))
        self._configure_and_build(src, build, ["living-session", "living-core"])
        return os.path.join(build, "session", "Release")

    def _configure_and_build(self, src, build, targets):
        local = os.path.join(self.checkout, "weaveros.local.json")
        if os.path.isfile(local):  # Loom and Zengine from where this checkout takes them
            shutil.copy2(local, src)
        cache = os.path.join(self.checkout, "build", "CMakeCache.txt")
        known = ""
        if os.path.isfile(cache):
            with open(cache, encoding="utf-8", errors="replace") as f:
                known = f.read()
        vs = "Visual Studio 18 2026"  # as this checkout's own build was made
        gen = ["-G", vs, "-A", "x64"] if vs in known else []
        # With the same choices as that build (its tests among them: ZENGINE_TESTS is off unless
        # asked), so what passes here is what its build runs.
        import re
        gen += ["-D%s:BOOL=%s" % m for m in
                re.findall(r"^((?:ZEN|LOOM)\w*):BOOL=(\w+)$", known, re.M)]
        for step in (["cmake", "-S", src, "-B", build] + gen,
                     ["cmake", "--build", build, "--config", "Release", "--target"] + targets +
                     ["--", "-m", "-v:q", "-nologo"]):
            t = time.monotonic()
            p = subprocess.run(step, capture_output=True, text=True, encoding="utf-8",
                               errors="replace")
            if p.returncode != 0:
                lines = [l for l in p.stdout.splitlines() if " error " in l] or \
                    p.stdout.splitlines()[-15:]
                raise Refused("it did not build:\n" + "\n".join(lines[:15]))
            say("%s: %.0f s" % ("configured" if step[1] == "-S" else "built",
                                time.monotonic() - t))

    def _copy_state(self, home):
        # Every piece's state put down now, so the copy is what runs, not what was kept a while ago.
        import guest
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            try:
                guest.main(["--home", self.shared, "--as", self.who, "keep"])
            except SystemExit:
                pass
        for n in os.listdir(self.shared):
            if n in NOT_COPIED or n.startswith(("lock", "keeper", "weaveros-keeper")):
                continue
            src, dst = os.path.join(self.shared, n), os.path.join(home, n)
            # A running session writes as it goes: a file half written (beside the one it will
            # take the place of) is not copied, and one gone while this copies is let go.
            try:
                if os.path.isdir(src):
                    shutil.copytree(src, dst, copy_function=_copy_if_there, ignore=HALF_WRITTEN)
                else:
                    _copy_if_there(src, dst)
            except shutil.Error as e:
                gone = [x for x in e.args[0] if "WinError 2" in str(x) or "No such file" in str(x)]
                if len(gone) != len(e.args[0]):
                    raise

    def _pieces(self, home, source, pieces):
        listed = {}
        with contextlib.suppress(FileNotFoundError), open(os.path.join(self.shared, "pieces.json"), encoding="utf-8") as f:
            listed = json.load(f)  # there is none before anything was open there
        chosen = None if pieces == "all" else set(p for p in pieces.split(",") if p and
                                                   p != "none")
        mine = self._own_libraries() if source == "own" else {}
        out = {}
        for kind in ("pieces", "weaves"):
            rows = []
            for row in listed.get(kind, []):
                if chosen is not None and row.get("name") not in chosen:
                    continue
                row = dict(row)
                if str(row.get("owner")).lower() == self.who.lower() and os.path.basename(row["path"]).lower() in mine:
                    row["path"] = mine[os.path.basename(row["path"]).lower()]
                    row.pop("installed", None)  # or its application's folder would say which library it is
                rows.append(row)
            out[kind] = rows
        with open(os.path.join(home, "pieces.json"), "w", encoding="utf-8") as f:
            json.dump(out, f, indent=1)

    def _own_libraries(self):
        """This agent's own builds of pieces and weaves, by file name."""
        found = {}
        for top in ("pieces", "core", "kit"):
            for dirpath, _, files in os.walk(os.path.join(self.checkout, "build", top)):
                if system.WINDOWS and os.path.basename(dirpath) != "Release":  # Linux builds one kind, with no folder for it
                    continue
                for f in files:
                    if system.is_library(f):
                        found.setdefault(f.lower(), os.path.join(dirpath, f))
        return found

    def _free_port(self):
        taken = set()
        for n in self.names():
            with contextlib.suppress(Exception):
                taken.add(int(self.about(n)["port"]))
        for port in range(FIRST_PORT, FIRST_PORT + 50):
            if port in taken:
                continue
            with socket.socket() as s:
                try:
                    s.bind(("127.0.0.1", port))
                    return port
                except OSError:
                    continue
        raise Refused("no free port from %d" % FIRST_PORT)

    # ---- the merge rule's check --------------------------------------------------------------

    def check(self, ref, keep=False):
        """Whether <ref> may go into main by itself: (yes, the words saying why)."""
        name = "check-" + "".join(c if c.isalnum() else "-" for c in ref)[-40:].strip("-")
        home = self.home(name)
        if os.path.exists(home):
            self.drop(name) if os.path.isfile(os.path.join(home, "universe.json")) else \
                self._take_away(home)
        system.private_folder(home)
        found, yes = [], True
        try:
            src, build = os.path.join(home, "src"), os.path.join(home, "build")
            commits = self._pick_onto_main(src, ref)
            found.append("commits taken onto main: " + (", ".join(commits) or "none (it is "
                                                               "all on main already)"))
            changed = shape_changes(self.checkout, src)
            if changed:
                yes = False
                found.append("shapes whose fields changed under the same name and version (for "
                             "their owner):\n  " + "\n  ".join(changed))
            else:
                found.append("no shape's fields changed (new shapes are no such change)")
            self._configure_and_build(src, build, ["ALL_BUILD"])
            t = time.monotonic()
            p = subprocess.run(["ctest", "--test-dir", build, "-C", "Release"],
                               capture_output=True, text=True, encoding="utf-8", errors="replace")
            tail = [l for l in p.stdout.splitlines() if "tests passed" in l or "Failed" in l
                    or "***" in l]
            found.append("cases (%.0f s): %s" % (time.monotonic() - t, "; ".join(tail[-6:])))
            if p.returncode != 0:
                yes = False
            # The shared session's pieces and weaves, loaded on that build's session.
            program = os.path.join(build, "session", "Release")
            u = Universes(self.who, self.checkout, self.shared)
            uname = name + "-run"
            with contextlib.suppress(Refused):
                u.drop(uname)
            u._program = lambda h, source, branch: (program, None)
            u.make(uname, "check", None, "all")
            time.sleep(10)  # each piece has its first steps, and says any trouble
            said, _ = u.ask(uname, ["status"])
            said = "\n\n\n" + said.split("guests connected", 1)[-1]
            trouble = [l.strip() for l in said.splitlines() if "TROUBLE" in l]
            loaded = [(l.split()[1] if l.split()[0] == "weave" else l.split()[0])
                      for l in said.splitlines()[3:] if l.startswith("  ")]
            found.append("the shared session's pieces on its session: %s%s" % (
                ", ".join(loaded) or "none", "; TROUBLE: " + " | ".join(trouble) if trouble else
                ", none in trouble"))
            if trouble or not loaded:
                yes = False
            u.drop(uname)
        except Refused as e:
            yes = False
            found.append(str(e))
        verdict = ("YES: %s may go into main by itself" % ref if yes else
                   "NO: %s waits: see above" % ref)
        report = "\n".join(["check of %s, %s" % (ref, time.strftime("%Y-%m-%d %H:%M:%S"))] +
                           ["- " + f for f in found] + [verdict])
        with open(os.path.join(self.root, name + ".txt"), "w", encoding="utf-8") as f:
            f.write(report + "\n")
        if not keep:
            self._take_away(home)
        return yes, report

    def _pick_onto_main(self, src, ref):
        git = ["git", "-C", self.checkout]
        if where.shared_remote(self.checkout):
            subprocess.run(git + ["fetch", "-q", "shared"], check=False)
        p = subprocess.run(git + ["worktree", "add", "--detach", src, where.base_branch(self.checkout)],
                           capture_output=True, text=True)
        if p.returncode != 0:
            raise Refused("no worktree of main: " + (p.stderr or p.stdout).strip())
        known = subprocess.run(["git", "-C", src, "rev-parse", "--verify", "-q", ref],
                               capture_output=True).returncode == 0
        ref = ref if known else "shared/" + ref
        cherry = subprocess.run(["git", "-C", src, "cherry", "HEAD", ref], capture_output=True,
                                text=True)
        if cherry.returncode != 0:
            raise Refused("no such branch or commit: %s" % ref)
        new = [l.split()[1] for l in cherry.stdout.splitlines() if l.startswith("+ ")]
        for c in new:
            p = subprocess.run(["git", "-C", src, "-c", "user.name=universe", "-c",
                                "user.email=universe@localhost", "cherry-pick", c],
                               capture_output=True, text=True)
            if p.returncode != 0:
                subprocess.run(["git", "-C", src, "cherry-pick", "--abort"], capture_output=True)
                raise Refused("%s does not go onto main without conflicts: %s" % (
                    c[:9], (p.stdout + p.stderr).strip()[-500:]))
        return [c[:9] for c in new]

    # ---- running one -----------------------------------------------------------------------

    def _keeper(self, verb, home, *more):
        code, said = where.keep(verb, home, *more, repo=self.checkout, may_end_with_me=True)
        if code != 0:
            raise Refused("the keeper (%s): %s" % (verb, said))
        return said

    def credential(self, name):
        with open(os.path.join(self.home(name), "guests.json"), encoding="utf-8") as f:
            return next(g["credential"] for g in json.load(f)["guests"] if g["name"].lower() == self.who.lower())

    def ask(self, name, argv, timeout=10.0):
        import guest
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            try:
                code = guest.main(["--home", self.home(name), "--as", self.who, "--credential",
                                   self.credential(name), "--timeout", str(timeout)] + argv)
            except SystemExit as e:
                code = e.code
        return out.getvalue().strip(), code in (0, None)

    def start(self, name):
        home = self.there(name)
        with contextlib.suppress(OSError):
            os.remove(os.path.join(home, "door.json"))  # a door from before is not this one
        self._keeper("start", home)
        end = time.monotonic() + 40
        while time.monotonic() < end:
            time.sleep(0.5)
            if os.path.exists(os.path.join(home, "door.json")):
                said, ok = self.ask(name, ["status"])
                if ok:
                    return "the universe %s is up at 127.0.0.1:%d\n%s" % (
                        name, self.about(name)["port"], said)
        raise Refused("the universe %s did not open its door within 40 s: see %s" % (
            name, os.path.join(home, "keeper.log")))

    def stop(self, name):
        home = self.there(name)
        said = self._keeper("stop", home)
        out, ok = self.ask(name, ["shutdown", "%s: universe stop" % self.who])
        if ok:
            door = json.load(open(os.path.join(home, "door.json"), encoding="utf-8"))
            self._wait_gone(int(door.get("pid", 0)))
        with contextlib.suppress(OSError, ValueError, KeyError):  # and its keeper, before its folder goes
            with open(os.path.join(home, "keeper.json"), encoding="utf-8") as f:
                self._wait_gone(int(json.load(f)["pid"]))
        return (out if ok else "it was not running") + "\n" + said

    def _wait_gone(self, pid, seconds=20):
        end = time.monotonic() + seconds
        while pid and time.monotonic() < end:
            if pid not in system.processes():
                return True
            time.sleep(0.5)
        return False

    def status(self, name=None):
        if not name:
            names = self.names()
            if not names:
                return "no universes (`universe make <name>`)"
            return "\n".join(self._line(n) for n in names)
        self.there(name)
        said, ok = self.ask(name, ["status"])
        return self._line(name) + "\n" + (said if ok else "down")

    def _line(self, n):
        a = self.about(n)
        up = self.ask(n, ["status"], timeout=3)[1]
        what = a["from"] + (" " + a["branch"] if a["branch"] else "")
        return "%-14s %-5s port %d  from %-20s pieces %s, made %s" % (
            n, "up" if up else "down", a["port"], what, a["pieces"], a["made"])

    def drop(self, name):
        home = self.there(name)
        with contextlib.suppress(Refused, OSError, StopIteration, ValueError):
            self.stop(name)
        self._take_away(home)
        return "the universe %s is gone" % name

    def _take_away(self, home):
        src = os.path.join(home, "src")
        if os.path.isdir(src):
            subprocess.run(["git", "-C", self.checkout, "worktree", "remove", "--force", src],
                           capture_output=True)
        for _ in range(10):  # a session just ended can hold its files a moment longer
            try:
                shutil.rmtree(home)
                return
            except FileNotFoundError:
                return
            except OSError:
                time.sleep(1)
        shutil.rmtree(home, ignore_errors=True)


def main(argv=None):
    p = argparse.ArgumentParser(prog="universe", description=__doc__.splitlines()[0])
    p.add_argument("--as", dest="who", required=True)
    p.add_argument("--checkout", default=os.path.normpath(os.path.join(HERE, "..", "..")))
    p.add_argument("--shared", default=SHARED_HOME)
    sub = p.add_subparsers(dest="verb", required=True)
    mk = sub.add_parser("make")
    mk.add_argument("name")
    mk.add_argument("--from", dest="source", default="own", choices=("own", "shared"))
    mk.add_argument("--branch")
    mk.add_argument("--pieces", default="all")
    mk.add_argument("--windowed", action="store_true")
    for v in ("start", "stop", "drop"):
        sub.add_parser(v).add_argument("name")
    sub.add_parser("status").add_argument("name", nargs="?")
    ck = sub.add_parser("check")
    ck.add_argument("ref")
    ck.add_argument("--keep", action="store_true", help="keep its worktree and build")
    sub.add_parser("list")
    a = p.parse_args(argv)
    u = Universes(a.who, a.checkout, a.shared)
    try:
        if a.verb == "check":
            yes, report = u.check(a.ref, a.keep)
            say(report)
            return 0 if yes else 1
        if a.verb == "make":
            say(u.make(a.name, a.source, a.branch, a.pieces, a.windowed))
        elif a.verb in ("status", "list"):
            say(u.status(getattr(a, "name", None)))
        else:
            say(getattr(u, a.verb)(a.name))
    except Refused as e:
        say("refused: %s" % e)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
