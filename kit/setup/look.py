"""look: what WeaverOS finds on this machine, one row for each thing, and what would put right what is missing or broken.

Looking changes nothing. What changes something is a row's `mend`: it says why, and what it will do, and `setup.py`
does it once the person said yes. Nothing is remembered between two runs: each looks anew, so one that was ended half
way is taken up by running it again, and a check-up is the same look.

What is set aside is renamed and stays where it was (`guests.json.before-20261223-141500`); nothing of the person's is
deleted.
"""
import json
import os
import re
import secrets
import socket
import subprocess
import sys
import time
from dataclasses import dataclass
from typing import Callable, Optional

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..")))
import where  # noqa: E402

DONE, MISSING, WRONG, EXTRA = "done", "missing", "wrong", "extra"  # EXTRA: not there, and all works without it
PYTHON = (3, 10)
NAME = re.compile(r"[A-Za-z0-9_-]{1,60}\Z")


@dataclass
class Mend:
    why: str                                  # what the thing is for, or what is wrong, in a sentence
    does: str = ""                            # what `act` changes, said before it does
    act: Optional[Callable] = None            # act(answer, tell) -> (whether it went well, in words)
    hand: str = ""                            # the line, or the way, for the person to do it
    asks: str = ""                            # what to ask for, when `act` wants an answer; `default` is Enter's
    default: str = ""


@dataclass
class Row:
    id: str
    title: str
    state: str
    words: str
    mend: Optional[Mend] = None


def read_json(file):
    """(what is in it, why it could not be read). A file that is not there is (None, "")."""
    try:
        with open(file, encoding="utf-8-sig") as f:
            return json.load(f), ""
    except FileNotFoundError:
        return None, ""
    except (OSError, ValueError) as e:
        return None, str(e)


def write_json(file, value):
    os.makedirs(os.path.dirname(file), exist_ok=True)
    with open(file + ".new", "w", encoding="utf-8") as f:
        json.dump(value, f, indent=2)
    os.replace(file + ".new", file)


def set_aside(file):
    to = "%s.before-%s" % (file, time.strftime("%Y%m%d-%H%M%S"))
    while os.path.exists(to):
        to += "-"
    os.rename(file, to)
    return to


class Place:
    """The one WeaverOS that is looked at: its folder, the session's home, and the person's own folder."""

    def __init__(self, system, repo=where.REPO, home=where.HOME, data=where.DATA, listen=0):
        self.system, self.repo, self.home, self.data, self.listen = system, repo, os.path.abspath(home), data, listen
        self.cloned = os.path.isfile(os.path.join(repo, "CMakeLists.txt"))
        self.settings = os.path.join(data, "terminal", "settings.json")
        self.status = ""  # what the session said of itself, once it was asked

    # ---- what is in it ----
    def session(self):
        return where.built(self.repo)

    def terminal(self):
        return os.path.join(self.repo, *(("build", "weaveros") if self.cloned else ()), self.system.terminal)

    def programs(self):
        return [self.terminal(), where.keeper(self.repo), *(os.path.join(self.session(), each) for each in self.system.session_parts)]

    def is_built(self):
        return all(os.path.isfile(f) for f in self.programs())

    def tutorial(self):
        """The tutorial, as a piece somebody built, where it was handed out with this."""
        for each in ("pieces", os.path.join("build", "pieces")):
            f = os.path.join(self.repo, each, "first-steps.zip")
            if os.path.isfile(f):
                return f
        return ""

    def at(self, *name):
        return os.path.join(self.home, *name)

    # ---- who is in the guests file ----
    def guests(self):
        """The guests file, or None when it is not there or is none."""
        g, _ = read_json(self.at("guests.json"))
        rows = g.get("guests") if isinstance(g, dict) else None
        return g if isinstance(rows, list) and all(isinstance(r, dict) for r in rows) else None

    def named(self, person):
        return [r["name"] for r in (self.guests() or {}).get("guests", []) if isinstance(r.get("name"), str) and bool(r.get("person")) == person]

    def name(self):
        s, _ = read_json(self.settings)
        said = s.get("name") if isinstance(s, dict) else ""
        return said if isinstance(said, str) and NAME.match(said) else ""

    def port(self):
        try:
            port = int((self.guests() or {}).get("listen", 7766))
        except (TypeError, ValueError):
            return 0
        return port if 0 < port < 65536 else 0

    # ---- what runs ----
    def _process(self, card, program):
        """The process that a file of the home names, when it is that program still."""
        said, _ = read_json(self.at(card))
        try:
            pid = int(said["pid"])
        except (TypeError, KeyError, ValueError):
            return 0
        return pid if self.system.program_of(pid).startswith(program) else 0

    def session_runs(self):
        """Its process. Its number alone may be another home's session by now, and that one does not hold this home."""
        return self._process("door.json", self.system.session_parts[0]) if self.system.held(self.at("session.lock")) else 0

    def keeper_runs(self):
        return self._process("keeper.json", os.path.splitext(self.system.keeper)[0])

    def keep(self, verb, *more):
        return where.keep(verb, self.home, *more, repo=self.repo)

    def env(self):
        """For what is started: this home, and the programs that were installed while this window was open already."""
        out = dict(os.environ, WEAVEROS_HOME=self.home, WEAVEROS_DATA=self.data)
        found = [os.path.dirname(f) for f in map(self.system.which, ("cmake", "git")) if f]
        out["PATH"] = os.pathsep.join(dict.fromkeys(found + [out.get("PATH", "")]))
        return out

    def run(self, args, seconds=60, **more):
        """(its exit code, what it said). One that cannot be started, or takes too long, has no code."""
        try:
            r = subprocess.run(args, capture_output=True, text=True, encoding="utf-8", errors="replace", stdin=subprocess.DEVNULL, timeout=seconds, **self.system.quiet, **more)
            return r.returncode, (r.stdout + r.stderr).strip()
        except (OSError, subprocess.TimeoutExpired) as e:
            return None, str(e)


# ---- what is needed to build ----

def _version(words):
    m = re.search(r"\d+(?:\.\d+)+", words or "")
    return tuple(int(n) for n in m.group(0).split(".")[:3]) if m else ()


def _dots(version):
    return ".".join(map(str, version))


def _to_get(p, what, why):
    line, page, size = p.system.get(what)

    def act(_, tell):
        code = subprocess.run(line, shell=True).returncode  # it says itself how far it is, and the system asks for what it needs
        return code == 0, "" if code == 0 else "it ended with %d. By hand: %s" % (code, page)
    if line:
        return Mend(why, "Runs this (%s; your system may ask you first):\n    %s" % (size, line), act, hand="or get it from " + page)
    return Mend(why, hand="get it from " + page + ", and run this again in a new window")


def _tool(p, id, title, why, found, words):
    if found:
        return Row(id, title, DONE, words)
    if p.is_built():
        return Row(id, title, EXTRA, words + "; only building WeaverOS again takes it")
    return Row(id, title, MISSING, words, _to_get(p, id, why))


def look_system(p):
    ok, words = p.system.system()
    return Row("system", "This PC", DONE if ok else WRONG, words, None if ok else Mend("WeaverOS was made for another kind of system.", hand="there is nothing to be done about it here"))


def look_python(p):
    v = sys.version_info
    return Row("python", "Python", DONE if v >= PYTHON else WRONG, _dots(v[:3]), None if v >= PYTHON else _to_get(p, "python", "The tools an agent comes in with take %s or newer." % _dots(PYTHON)))


def look_git(p):
    program = p.system.which("git")
    code, said = p.run([program, "--version"]) if program else (None, "")
    return _tool(p, "git", "Git", "Git fetches the source of two libraries that WeaverOS is made with, Loom and Zengine.", code == 0, _dots(_version(said)) if code == 0 else "not here")


def look_compiler(p):
    ok, words = p.system.compiler()
    return _tool(p, "compiler", "Compiler", "A compiler turns source into programs. WeaverOS is built from its source, and so are the applications you make.", ok, words)


def look_cmake(p):
    program = p.system.which("cmake")
    code, said = p.run([program, "--version"]) if program else (None, "")
    v = _version(said) if code == 0 else ()
    return _tool(p, "cmake", "CMake", "CMake tells the compiler what to build, and in which order.", v >= p.system.cmake, _dots(v) if v >= p.system.cmake else "%s is here, and WeaverOS takes %s" % (_dots(v), _dots(p.system.cmake)) if v else "not here")


def _holds(folder, name):
    """Whether the source of that one is in this folder: Loom's, named for Zengine's, would be found out by a build that fails."""
    if name == "wasmtime":
        return os.path.isdir(folder)
    try:
        with open(os.path.join(folder, "CMakeLists.txt"), encoding="utf-8", errors="replace") as f:
            called = re.search(r"^\s*project\s*\(\s*(\w+)", f.read(), re.M | re.I)
    except OSError:
        return False
    return bool(called) and called.group(1).lower() == name


def look_sources(p):
    """Where Loom, Zengine and Wasmtime come from, as cmake/sources.cmake reads it, and whether they are to be had."""
    title, local = "Sources", os.path.join(p.repo, "weaveros.local.json")
    if p.is_built():
        return Row("sources", title, DONE, "here, and built")
    says = {}
    for f in (local, os.path.join(p.repo, "weaveros.json")):
        got, bad = read_json(f)
        if bad or (got is not None and not isinstance(got, dict)):
            name = os.path.basename(f)
            if f == local:
                return Row("sources", title, WRONG, name + " cannot be read", Mend(
                    "%s says where your own copies of Loom and Zengine are, and it is broken: %s." % (name, bad or "it is no list of names"),
                    "Sets it aside, beside where it was. They are then fetched as weaveros.json says.", lambda _, tell: (True, "it is now " + os.path.basename(set_aside(local))), hand="or mend it: " + f))
            return Row("sources", title, WRONG, name + " cannot be read", Mend("%s says what WeaverOS is made with, and it is broken: %s." % (name, bad), hand="take it back as it was: git checkout -- weaveros.json"))
        for key, value in (got or {}).items():
            if isinstance(value, dict) and "from" in value:
                says.setdefault(key, value)
    for name, called in (("loom", "Loom"), ("zengine", "Zengine"), ("wasmtime", "Wasmtime")):
        of = says.get(name, {})
        if of.get("from") == "path":
            folder = os.path.normpath(os.path.join(p.repo, str(of.get("path", ""))))
            if not _holds(folder, name):
                return Row("sources", title, WRONG, "there is no %s at %s" % (called, folder), _to_name(p, name, called, "weaveros.local.json says that %s is there, and it is not." % called))
        elif of.get("from") == "fetch" and not os.path.isfile(os.path.join(p.repo, "build", "_deps", "weaveros-%s-src" % name, "CMakeLists.txt")):
            git = p.system.which("git")
            if not git:
                return Row("sources", title, MISSING, "Git fetches them", None)
            code, said = p.run([git, "ls-remote", str(of.get("repo", "")), "HEAD"], 30, env=dict(p.env(), GIT_TERMINAL_PROMPT="0", GCM_INTERACTIVE="never", GIT_ASKPASS="", SSH_ASKPASS=""))
            if code != 0:
                last = said.splitlines()[-1] if said else "it did not answer"
                return Row("sources", title, WRONG, called + " cannot be fetched", _to_name(
                    p, name, called, "WeaverOS is built with %s, and %s does not give it out to you: there is no network, or it is not public. Git says: %s." % (called, of.get("repo"), last.strip(" ."))))
    return Row("sources", title, DONE, "to be had")


def _to_name(p, name, called, why):
    def act(folder, tell):
        folder = os.path.abspath(os.path.expanduser(folder.strip().strip('"')))
        if not _holds(folder, name):
            return False, "there is no %s in %s" % (called, folder)
        file = os.path.join(p.repo, "weaveros.local.json")
        now, _ = read_json(file)
        write_json(file, {**(now or {}), name: {"from": "path", "path": folder.replace("\\", "/")}})
        return True, "weaveros.local.json says so now"
    return Mend(why, "If you have a copy of it, that is as good. It is written into weaveros.local.json, which is for this PC alone.", act, asks="The folder with %s in it" % called)


def look_built(p):
    """In a clone: whether its programs are built, and here."""
    title, build = "Programs", os.path.join(p.repo, "build")
    try:
        with open(os.path.join(build, "CMakeCache.txt"), encoding="utf-8", errors="replace") as f:
            was = re.search(r"^CMAKE_HOME_DIRECTORY:INTERNAL=(.*)$", f.read(), re.M)
    except OSError:
        was = None
    if was and os.path.normcase(os.path.normpath(was.group(1))) != os.path.normcase(os.path.normpath(p.repo)):
        return Row("built", title, WRONG, "built in another place", Mend(
            "This folder was at %s when it was built, and CMake does not go on from there." % os.path.normpath(was.group(1)),
            "Sets the folder `build` aside, beside where it was. After that it is built anew.", lambda _, tell: (True, "it is now " + os.path.basename(set_aside(build)))))
    if p.is_built():
        return Row("built", title, DONE, "built")
    some = any(os.path.isfile(f) for f in p.programs())
    return Row("built", title, WRONG if some else MISSING, "built in part" if some else "not built yet", Mend(
        "WeaverOS is there as source, and its programs are made from that once.",
        "Builds them into the folder `build`: a few minutes, about half a GB, and the processor is busy. What it says goes into build\\setup.log.".replace("\\", os.sep), lambda _, tell: _build(p, tell)))


def _build(p, tell):
    log = os.path.join(p.repo, "build", "setup.log")
    os.makedirs(os.path.dirname(log), exist_ok=True)
    began = time.monotonic()
    with open(log, "w", encoding="utf-8", errors="replace") as f:
        run = subprocess.Popen([sys.executable, "-B", os.path.join(p.repo, "weaveros.py"), "build"], stdout=f, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, env=dict(p.env(), PYTHONUTF8="1"), **p.system.quiet)
        try:
            while run.poll() is None:
                tell("building: %d s" % (time.monotonic() - began))
                time.sleep(0.5)
        except KeyboardInterrupt:
            run.terminate()
            raise
    if run.returncode == 0:
        return True, "built in %d s" % (time.monotonic() - began)
    with open(log, encoding="utf-8", errors="replace") as f:
        lines = [line.rstrip() for line in f if line.strip()]
    wrong = [line.strip() for line in lines if re.search(r"\berror\b|CMake Error|fatal", line, re.I)] or lines
    return False, "it was not built. What went wrong first, of what is in %s:\n    %s" % (log, "\n    ".join(line[:200] for line in wrong[:4]))


# ---- a folder that was handed out ----

def look_folder(p):
    gone = [f for f in p.system.folder_parts if not os.path.isfile(os.path.join(p.repo, f))]
    if gone:
        return Row("folder", "This folder", WRONG, "not whole: %s%s" % (gone[0], " is missing" if len(gone) == 1 else " and %d more are missing" % (len(gone) - 1)), Mend(
            "The programs in this folder need each other. This is what is left when one file is taken out of the .zip, or a virus scanner takes one away.",
            hand="unpack the whole .zip once more, into a folder of its own such as C:\\WeaverOS. If the same file goes again, look into what your virus scanner says about it"))
    words = "whole"
    if p.system.blocked(p.terminal()):
        words += "; Windows asks before it opens it, as it is not signed: `More info`, `Run anyway`"
    return Row("folder", "This folder", DONE, words)


# ---- the session's home ----

def _is_home(home, keeper):
    """As the keeper has it (`may_be_home`): not there, empty, or a session's already."""
    try:
        there = os.listdir(home)
    except FileNotFoundError:
        return True
    except OSError:
        return False
    return not there or any(f in there for f in ("guests.json", "keeper.py", keeper))


def look_home(p):
    title = "Session home"
    if not _is_home(p.home, p.system.keeper):
        n = "it is a file" if os.path.isfile(p.home) else "it holds something else"
        return Row("home", title, WRONG, "%s: %s" % (p.home, n), Mend(
            "The session keeps all its own files in one folder, and does not put them among somebody else's.",
            hand="name another folder in WEAVEROS_HOME, or take WEAVEROS_HOME away to have the usual one"))

    # Files that the session does not begin without. The first that is broken is said; the next look finds the next.
    decisions = p.home + ".decisions.json"
    got, bad = read_json(decisions)
    if bad or (got is not None and not isinstance(got, dict)):
        return Row("home", title, WRONG, os.path.basename(decisions) + " cannot be read", Mend(
            "It says which agents you hold back and what you denied, so the session does not begin without understanding it.",
            "Sets it aside, beside where it was. From then on NOBODY IS HELD AND NOTHING IS DENIED: do that anew where you want it.", _aside(decisions), "or mend it: " + decisions))
    store = p.at("loom-authority.json")
    got, bad = read_json(store)
    if bad or (got is not None and not isinstance(got, dict)):
        return Row("home", title, WRONG, "loom-authority.json cannot be read", Mend(
            "It says which applications you allowed, and the session does not begin with half of it.",
            "Sets it aside, beside where it was. The session then asks you anew about each application, as if it were new.", _aside(store), "or mend it: " + store))
    guests = p.at("guests.json")
    if os.path.exists(guests) and p.guests() is None:
        _, bad = read_json(guests)
        return Row("home", title, WRONG, "guests.json cannot be read", Mend(
            "It says who may come in, each with a secret of their own; without it nobody can%s." % (": " + bad if bad else ""),
            "Sets it aside, beside where it was, and begins a new one with your name. Each agent is then let in again with `add <name>`. Letters, logs and what applications keep stay.",
            lambda _, tell: _new_guests(p), "or mend it: " + guests))
    if os.path.exists(guests) and not p.port():
        return Row("home", title, WRONG, "guests.json names no port", Mend(
            "The session listens on a port, a number from 1 to 65535, for agents and the terminal. guests.json has something else there.", "Writes a free one into it.", lambda _, tell: _new_port(p)))
    pieces = p.at("pieces.json")
    got, bad = read_json(pieces)
    if (bad or (got is not None and not isinstance(got, dict))) and not p.session_runs():
        return Row("home", title, WRONG, "pieces.json cannot be read", Mend(
            "It lists what was loaded, and without it nothing comes back by itself.",
            "Sets it aside, beside where it was. Load each application again; it goes on with what it kept, which is in another place.", _aside(pieces), "or mend it: " + pieces))

    program = p.at("program")
    gone = [f for f in p.system.session_parts if not os.path.isfile(os.path.join(program, f))]
    waits = all(os.path.isfile(p.at("next", f)) for f in p.system.session_parts)  # put in place as the session next begins
    if (gone and not waits) or not os.path.isfile(p.at(p.system.keeper)):
        first = len(gone) == len(p.system.session_parts)
        if not p.is_built():
            return Row("home", title, MISSING, "not made yet" if first else "its program is not whole")
        return Row("home", title, MISSING if first else WRONG, "not made yet" if first else "its program is not whole: %s is missing" % (gone[0] if gone else p.system.keeper), Mend(
            "The session works in a folder of its own, away from this one, and runs from a copy there. That is where all you make and keep will be.",
            "Copies the session's program into %s." % p.home, lambda _, tell: _install(p)))
    return Row("home", title, DONE, p.home)


def _aside(file):
    return lambda _, tell: (True, "it is now " + os.path.basename(set_aside(file)))


def _install(p):
    code, said = p.keep("install", "--from", p.session())
    return code == 0, said


def _free_port():
    for port in range(7766, 7866):
        with socket.socket() as s:
            if hasattr(socket, "SO_EXCLUSIVEADDRUSE"):
                s.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
            try:
                s.bind(("127.0.0.1", port))
                return port
            except OSError:
                continue
    return 0


def _new_port(p):
    port = p.listen or _free_port()
    g = p.guests()
    if not port or g is None:
        return False, "no port is free between 7766 and 7865"
    write_json(p.at("guests.json"), {**g, "listen": str(port)})
    return True, "it is %d from now on" % port


def _new_guests(p):
    """A guests file with the person in it. One that runs goes on at the port that it has."""
    set_aside(p.at("guests.json"))
    door, _ = read_json(p.at("door.json"))
    said = str((door or {}).get("listen") or (door or {}).get("endpoint") or "").rsplit(":", 1)[-1]
    port = p.listen or (int(said) if said.isdigit() else _free_port())
    name = p.name()
    rows = [{"name": name, "credential": secrets.token_hex(16), "person": True, "readers": []}] if name else []
    write_json(p.at("guests.json"), {"listen": str(port), "guests": rows})
    return True, "guests.json is new" + (", and %s is in it" % name if name else "")


# ---- who one is, and the session ----

def look_name(p):
    title, name = "Your name", p.name()
    if not os.path.isfile(p.at(p.system.keeper)):
        return Row("name", title, DONE if name in p.named(True) else MISSING, name or "not said yet")
    got, bad = read_json(p.settings)
    if bad or (got is not None and not isinstance(got, dict)):
        return Row("name", title, WRONG, "the terminal's settings cannot be read", Mend(
            "They have your name, your hotkey and which agent gets what you write; the terminal leaves the file as it is and asks you each time.",
            "Sets the file aside, beside where it was. You are asked your name next, and the hotkey is the usual one.", _aside(p.settings), "or mend it: " + p.settings))
    persons = p.named(True)
    if name and name in persons:
        return Row("name", title, DONE, name)
    if name:
        return Row("name", title, WRONG, "%s is not let in" % name, Mend(
            "The terminal calls you %s, and the session has nobody of that name on its list of guests, so it turns you away." % name,
            "Writes %s into guests.json, as a person." % name, lambda _, tell: _call(p, name)))
    was = persons[0] if persons else ""
    return Row("name", title, MISSING, "not said yet", Mend(
        "The session knows everybody in it by a name, you too. Letters, digits, - and _." + (" It has a person called %s." % was if was else ""),
        "Writes it into guests.json, as a person's, and into the terminal's settings.", lambda answer, tell: _call(p, answer), asks="Your name", default=was))


def _good(name):
    return bool(NAME.match(name)) and name.lower() not in ("all", "root")


def _call(p, name):
    name = name.strip()
    if not _good(name):
        return False, "a name is letters, digits, - and _, and not `all` or `root`"
    code, said = p.keep("add", name, "--person", *(["--listen", str(p.listen)] if p.listen else []))
    if code != 0:
        return False, said
    now, _ = read_json(p.settings)
    now = now if isinstance(now, dict) else {}
    write_json(p.settings, {"hotkey": "Ctrl+Alt+backtick", "prose_to": "", **now, "name": name})
    return True, "you are " + name


def _last_words(p):
    """What the session said last as it ended, without the time and without where the file is."""
    try:
        with open(p.at("session.out"), encoding="utf-8", errors="replace") as f:
            lines = [line.strip() for line in f.readlines()[-60:] if line.strip()]
    except OSError:
        return ""
    for line in reversed(lines):
        for sign in ("the session could not start: ", "living-session: "):
            if sign in line:
                return line.split(sign, 1)[1]
        if re.search(r"the session (starts|ends)", line):
            return ""
    return ""


def look_session(p):
    title = "The session"
    pid, name = p.session_runs(), p.name()
    if pid:
        if not name or name not in p.named(True) or not where.loom_client():  # what would ask it comes with the build
            return Row("session", title, DONE, "it runs (process %d)" % pid)
        code, said = p.run([sys.executable, "-B", os.path.join(where.REPO, "kit", "guest", "guest.py"), "--home", p.home, "--as", name, "status"])
        if code == 0:
            p.status = said
            return Row("session", title, DONE, "it runs (process %d), and lets %s in" % (pid, name))
        said = said.splitlines()[-1] if said else "nothing"
        return Row("session", title, WRONG, "it runs (process %d), and does not answer" % pid, Mend(
            "It was asked how it is, as %s, and what came back is: %s." % (name, said.strip(" .")),
            hand="type `restart now` in the terminal, which ends it and begins it anew: what is loaded comes back with what it kept, up to 15 seconds old. When it is your own code that does not come to an end, mend and build that first"))
    if not os.path.isfile(p.at(p.system.keeper)) or not p.guests():
        return Row("session", title, MISSING, "not running")
    taken = p.system.who_listens(p.port())
    if taken:
        by = "%s (process %d)" % (taken[1] or "another program", taken[0])
        return Row("session", title, WRONG, "its port, %d, is taken by %s" % (p.port(), by), Mend(
            "The session listens on port %d of this PC, for agents and the terminal, and there %s listens already." % (p.port(), by),
            "Writes a free port into guests.json, and starts the session with that.", lambda _, tell: _again(p, _new_port(p), tell), hand="or end that program, if you do not need it"))
    kept, why = p.keeper_runs(), _last_words(p)
    if kept and why:
        return Row("session", title, WRONG, "it does not get going", Mend(
            "It ends as soon as it is started. It says: %s" % why, "Starts it once more, and looks at what comes of it.", lambda _, tell: _again(p, (True, ""), tell),
            hand="session.out and keeper.log in %s have the whole of it" % p.home))
    stopped = os.path.exists(p.at("keeper.stop"))
    words = "stopped" if stopped else "not running" if os.path.exists(p.at("session.out")) else "not started yet"
    return Row("session", title, MISSING, words, Mend(
        "The session is the one program that your applications live in. After your PC was off, it is started by hand: WeaverOS puts nothing into your sign-in.",
        "Starts it, and its keeper, a small program that starts it again should it end.", lambda _, tell: _start(p, tell)))


def _start(p, tell, seconds=25):
    if not p.keeper_runs() and os.path.exists(p.at("keeper.json")):
        # It names a process, and that number may be another program's by now, which the keeper can take for one of its
        # own: it would then say that it runs, and start nothing. It writes the file anew as it begins.
        os.remove(p.at("keeper.json"))
    from_size = os.path.getsize(p.at("session.out")) if os.path.exists(p.at("session.out")) else 0
    code, said = p.keep("start")
    if code != 0:
        return False, said
    end, began = time.monotonic() + seconds, time.monotonic()
    while time.monotonic() < end:
        tell("starting: %d s" % (time.monotonic() - began))
        if p.session_runs() and _hears(p.port()):
            return True, "it runs"
        now = os.path.getsize(p.at("session.out")) if os.path.exists(p.at("session.out")) else 0
        if now > from_size and _last_words(p) and not p.session_runs():
            return False, "it ended at once. It says: " + _last_words(p)
        time.sleep(0.2)
    return False, "it did not get going within %d seconds; keeper.log in %s says how far it came" % (seconds, p.home)


def _hears(port):
    try:
        with socket.create_connection(("127.0.0.1", port), 1):
            return True
    except OSError:
        return False


def _again(p, mended, tell):
    """After something was put right: a keeper that waits before it tries again is ended, and a new one begins at once."""
    if not mended[0]:
        return mended
    if p.keeper_runs():
        p.keep("stop")
        end = time.monotonic() + 15
        while p.keeper_runs() and time.monotonic() < end:
            time.sleep(0.1)
    ok, said = _start(p, tell)
    return ok, "; ".join(w for w in (mended[1], said) if w)


def loaded(p):
    """{name: its line} of what is loaded, as the session's own status has it."""
    rows = [line.split() for line in p.status.splitlines() if line.startswith("  ") and line.strip()]
    return {row[1 if row[0] == "weave" and len(row) > 1 else 0]: " ".join(row) for row in rows}


def look_loaded(p):
    if not p.status:
        return None
    rows = loaded(p)
    bad = {name: line for name, line in rows.items() if "TROUBLE" in line or "NOT RUNNING" in line}
    if bad:
        name = next(iter(bad))
        return Row("loaded", "In it", WRONG, "%s has trouble%s" % (name, "" if len(bad) == 1 else ", and %d more" % (len(bad) - 1)), Mend(
            "The session says of it: %s" % bad[name], hand="type `notes %s` in the terminal: it says what happened. `reload %s` begins it anew" % (name, name)))
    return Row("loaded", "In it", DONE if rows else EXTRA, "%d application%s" % (len(rows), "" if len(rows) == 1 else "s") if rows else "nothing yet")


def look_terminal(p):
    there = os.path.isfile(p.terminal())
    return Row("terminal", "The terminal", DONE if there else MISSING, p.terminal() if there else "it comes with the programs")


def look_agent(p):
    title, agents = "An agent", p.named(False)
    if agents:
        return Row("agent", title, DONE, "%s may come in" % ", ".join(agents[:4]) + (", and %d more" % (len(agents) - 4) if len(agents) > 4 else ""))
    if not os.path.isfile(p.at(p.system.keeper)) or not p.guests():
        return Row("agent", title, EXTRA, "none yet, and none is needed")
    return Row("agent", title, EXTRA, "none yet, and none is needed", Mend(
        "An agent is a program such as Claude Code that you tell in plain words what you want. In WeaverOS it is a guest with a name, and cannot answer the session's questions for you.",
        "Writes its name into guests.json, with a secret of its own.", lambda answer, tell: _let_in(p, answer), asks="A name for one, such as grace, or only Enter for none"))


def _let_in(p, name):
    name = name.strip()
    if not _good(name):
        return False, "a name is letters, digits, - and _, and not `all` or `root`"
    if name.lower() in (n.lower() for n in p.named(True)):
        return False, "that is a person's name here already"
    code, said = p.keep("add", name)
    if code != 0:
        return False, said
    now, _ = read_json(p.settings)
    if isinstance(now, dict) and not now.get("prose_to"):
        write_json(p.settings, {**now, "prose_to": name})
    return True, "%s may come in. In Claude Code it does so after this line, said once in %s, in the folder that you start Claude Code in:\n    %s" % (name, p.system.shell, claude_line(p, name))


def claude_line(p, name):
    quoted = lambda f: '"%s"' % f if " " in f else f  # noqa: E731
    return "claude mcp add --scope local weaveros -- %s %s --as %s" % (quoted(sys.executable), quoted(os.path.join(p.repo, "kit", "mcp", "loom_mcp.py")), name)


def looks(p):
    """The looks, in the order in which each builds on those before it."""
    tools = [look_git, look_compiler, look_cmake, look_sources, look_built] if p.cloned else [look_folder]
    return [look_system, look_python, *tools, look_home, look_name, look_session, look_loaded, look_terminal, look_agent]
