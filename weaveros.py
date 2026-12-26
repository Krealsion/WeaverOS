"""weaveros: set WeaverOS up on this machine, and start and stop its session.

    python weaveros.py setup               all of it, one thing after another, each said before it is done
    python weaveros.py check               only look: what is there, what is wrong, and what would mend it
    python weaveros.py new <name>          a small application of your own to begin from, beside this clone
    python weaveros.py source <name>       the source of an application, with all that it stands on, shown and asked first
    python weaveros.py make <folder>       build such an application, for the box, and say how it is loaded
    python weaveros.py make <folder> --watch    and again whenever you save something in it, until Ctrl+C
    python weaveros.py try <folder> ...    begin it where no screen shows it, play it, and say what it shows
    python weaveros.py needs [<for what>]  what WeaverOS wants from outside; gets what is missing, once you say yes
    python weaveros.py install             fetch Loom and Zengine, build the session, put it in place
    python weaveros.py start | stop | status
    python weaveros.py add <name>          let a guest in: a person or an agent, by a name
    python weaveros.py config              what you can set, what is set, and what is wrong in your config.txt
    python weaveros.py map <question> ...  who comes to this function, what a change costs, what it touches: asks the source, builds nothing
    python weaveros.py test                try it all, each check in a home of its own; `test --help` has the rest
    python weaveros.py changes             what CHANGELOG.md says that is not released yet, and which commits say nothing there
    python weaveros.py release             all that is handed out, made from commits: `release --help` has the rest
    python weaveros.py update --as <name>  build again, and put the new core into the running session; a
                                           terminal that is open goes on, and says that a newer one is built

`setup` is kit/setup, and docs/setup.md is its page. The others ask nothing: they are for a script, and for who knows
what they want. `install` takes Loom and Zengine from where `weaveros.json` says, builds in `build/`, and copies the
program to the session's home. That is `.weaveros/session` in your own folder (`--home`, or
`WEAVEROS_HOME`, says another). `start` starts a keeper there, which starts the session and starts it
again whenever it ends, until `stop`. After the machine was restarted, `start` it again: nothing is
started at sign-in, and nothing outside the build
folder and that home is written.

Exit codes: 0 done, 1 refused or failed (the reason is printed), 2 the command line.
"""

import argparse
import hashlib
import json
import os
import queue
import re
import shutil
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(HERE, "kit"))

import system  # noqa: E402
import where  # noqa: E402

GUEST = os.path.join(HERE, "kit", "guest", "guest.py")
LOCK = os.path.join(HERE, "kit", "lock.py")
PARTS = ["living-session", "weaveros-keeper", "weaveros"]


def python(script, *args, quiet=False):
    r = subprocess.run([sys.executable, "-B", script, *args], capture_output=quiet, text=True)
    return r.returncode, (r.stdout + r.stderr).strip() if quiet else ""


def make(*targets, rows=False):
    env = where.needs().env()  # with what the helper got, which is on no PATH
    if not shutil.which("cmake", path=env["PATH"]):
        print("weaveros: there is no CMake here, 4.2 or newer: `%s weaveros.py needs build` gets it" % ("python" if system.WINDOWS else "python3"), file=sys.stderr)
        return False
    folder = os.path.join(HERE, "build")
    more, at_once = [], int(os.environ.get("CMAKE_BUILD_PARALLEL_LEVEL") or os.cpu_count() or 4)      # who says how many has as many
    if not system.WINDOWS:
        sys.path.insert(0, os.path.join(HERE, "kit", "setup"))
        import linux
        at_once = linux.at_once()
        if not os.path.isfile(os.path.join(folder, "CMakeCache.txt")):
            more = ["-DCMAKE_BUILD_TYPE=Release"]
    steps = [["cmake", "-S", HERE, "-B", folder, *more],
             ["cmake", "--build", folder, "--config", "Release", "--parallel", str(at_once)]]
    if targets:
        steps[1] += ["--target", *targets]
    began = time.time()
    for step in steps:
        line = [shutil.which("cmake", path=env["PATH"]), *step[1:]]
        if (built_quietly(line, env, began, step is steps[0]) if rows else subprocess.run(line, env=env).returncode) != 0:
            print("weaveros: that did not go: " + " ".join(step), file=sys.stderr)
            return False
    newer().is_built(began)
    return True


def newer():
    """What there is that is newer, and how it comes into this clone (kit/newer)."""
    sys.path.insert(0, os.path.join(HERE, "kit", "newer"))
    import newer as places
    return places


def built_quietly(line, env, began, first):
    """A step of the build for the terminal, which shows in one row how far it is (`::now ...`): what the compiler says goes into a file,
    and is shown where something is wrong. It steps back for whatever the person does meanwhile."""
    file, wrong, said = os.path.join(HERE, "build", "update.txt"), [], 0.0
    os.makedirs(os.path.dirname(file), exist_ok=True)
    took = newer().last_took()
    calm = {"creationflags": system.NO_WINDOW["creationflags"] | subprocess.BELOW_NORMAL_PRIORITY_CLASS} if system.WINDOWS else {"preexec_fn": lambda: os.nice(5)}
    with open(file, "w" if first else "a", encoding="utf-8") as out:
        p = subprocess.Popen(line, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace", **calm)
        heard = queue.Queue()
        threading.Thread(target=lambda: ([heard.put(l) for l in p.stdout], heard.put(None)), daemon=True).start()
        while True:
            try:
                l = heard.get(timeout=1)
                if l is None:
                    break
                out.write(l)
                if re.search(r"\berror\b[ :]|\bCMake Error\b", l) and l.strip() not in wrong:
                    wrong.append(l.strip())
            except queue.Empty:
                pass
            if time.time() - said >= 1:
                said = time.time()
                print("::now building WeaverOS: %s%s" % (lasted(said - began), ", and the last time it took %s" % lasted(took) if took else ""), flush=True)
        code = p.wait()
    if code != 0:
        for l in wrong[:8]:
            print(l[:400])
        print("All that the compiler said: %s" % file)
    return code


def lasted(seconds):
    return "%d s" % seconds if seconds < 100 else "%d min" % round(seconds / 60)


def set_up(a):
    more = ["--check"] if a.command == "check" else ["--listen", str(a.listen)] if a.listen else []
    return python(os.path.join(HERE, "kit", "setup", "setup.py"), "--home", a.home, *more)[0]


def new(a):
    sys.path.insert(0, os.path.join(HERE, "kit", "setup"))
    import new as maker
    code, said = maker.make(a.name, HERE, a.into)
    print(said, file=sys.stdout if code == 0 else sys.stderr)
    return code


def source(a):
    sys.path.insert(0, os.path.join(HERE, "kit", "setup"))
    import source as fetcher
    return fetcher.source(a.what, a.into, a.yes, a.show, tuple(a.also), a.home)


def make_it(a):
    sys.path.insert(0, os.path.join(HERE, "kit", "setup"))
    import made
    return made.make(a.folder, HERE, native=a.native, who=a.who, home=a.home, define=a.define, watch=a.watch)


def try_it(a):
    sys.path.insert(0, os.path.join(HERE, "kit", "setup"))
    import tried
    return tried.try_it(a.folder, HERE, a.acts)


def needs(a):
    return where.needs().main(a.words)


def build(a):
    return 0 if make(*PARTS) else 1


def install(a):
    if build(a) != 0:
        return 1
    code = keep(a, "install", "--from", where.built())
    if code == 0:
        print("next: open %s" % os.path.join(HERE, "build", "weaveros", system.program("weaveros")))
    return code


def keep(a, verb, *more):
    """The keeper's part of it (keeper/), said as it says it."""
    code, said = where.keep(verb, a.home, *more)
    print(said, file=sys.stdout if code == 0 else sys.stderr)
    return code


def pass_for(a):
    """A new secret for a guest that runs under an account of its own."""
    return keep(a, "pass", a.name, *([a.account] if a.account else []), "--tool", '%s "%s"' % (sys.executable, GUEST))


def add(a):
    more = ["--listen", str(a.listen)] if a.listen else []
    more += (["--person"] if a.person else []) + [w for r in a.reader for w in ("--reader", r)] + (["--was", a.was] if a.was else [])
    return keep(a, "add", a.name, *more)


def stop(a):
    """The keeper first, so that it does not start the session again; then the session, by its desk."""
    code = keep(a, "stop")
    if not os.path.isdir(a.home):
        return code
    try:
        with open(os.path.join(a.home, "guests.json"), encoding="utf-8") as f:
            guests = json.load(f)["guests"]
        # Where the file names a person, only they end the session.
        names = [g["name"] for g in sorted(guests, key=lambda g: not g.get("person"))]
    except (OSError, ValueError, KeyError, TypeError):
        names = []
    who = a.who or (names[0] if names else "")
    if not who:
        print("weaveros: no guest is named in guests.json, so nobody can ask the session to end; " +
              ("close it from the Task Manager" if system.WINDOWS else "`kill <its pid>` ends it, and what is kept is put down first"), file=sys.stderr)
        return 1
    asked, said = python(GUEST, "--home", a.home, "--as", who, "shutdown", "weaveros.py stop", quiet=True)
    print(said)
    return code or (0 if asked in (0, 3) else asked)  # 3: no door is open, so it is not running


def build_of(path):
    """A library's build, as the session names it: the first 128 bits of its SHA-256."""
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()[:32]


def update(a):
    """Build, and put the new core into the running session, under the lock. `--from`: what is newer in that place comes into this clone
    before, and is then built by its own rules, as they are in it."""
    home = ["--home", a.home]
    if a.place:
        try:
            newer().take(a.place, a.commit)
        except newer().Not as e:
            print("%s." % str(e).rstrip("."), file=sys.stderr)
            return 1
        code = subprocess.call([sys.executable, "-B", os.path.join(HERE, "weaveros.py"), *home, "update", "--as", a.who, "--why", a.why,
                                *["--rows"] * (a.rows and os.path.isfile(newer().__file__))])      # it may be one from before it knew that
        if code != 0:
            print("It is in your clone, and does not run: what ran goes on. " + "`update once more` tries it again" + ("" if a.place == "back" else ", and `update back` takes your clone back to where it was"), file=sys.stderr)
        return code
    guest = home + ["--as", a.who]
    code, said = python(LOCK, "take", "--as", a.who, "--why", "update: " + a.why, *home, quiet=True)
    if code != 0 or not a.rows:
        print(said)
    if code != 0:
        return 1
    mine = "you hold it already" not in said  # a lock held before is given back by its taker
    try:
        if not make(*PARTS, rows=a.rows):
            return 1
        code, core = where.keep("core", a.home, "--from", where.built())
        if code != 0:
            print("weaveros: the keeper did not take the new core: " + core, file=sys.stderr)
            return 1
        build = build_of(core)

        def runs():
            code, said = python(GUEST, *guest, "status", quiet=True)
            return said if code == 0 and system.library("core-" + build) in said else ""
        if runs():      # only the terminal is another one, or what lies beside it: nothing is asked for that
            print("The core of WeaverOS is the same, so nothing is asked about it.")
            return installed(a)
        code, said = python(GUEST, *guest, "hand-over", core, a.why, quiet=True)
        if code != 0 and "waits for the person's decision" in said:
            # However late it is allowed, the new core takes over then. Were nobody waiting for that here, it would not be put in for
            # the next start, and the one of before would come back.
            print("::now it waits for your answer, in WeaverOS's own window\nWeaverOS asks you now, in a window of its own, whether its new core may run." if a.rows else
                  said.removeprefix("refused: ") + "\nwaiting for the answer in the session's dialog, however long that takes", flush=True)
            code, said = python(GUEST, *guest, "--timeout", str(7 * 24 * 3600), "approvals", "wait", "core", quiet=True)
        if code != 0 or not a.rows:
            print(said)
        if code != 0:
            return 1
        for _ in range(80):
            time.sleep(0.5)
            after = runs()
            if after:
                print("The new core runs, and all that was open came back in it." if a.rows else after)
                # Allowed, and running: from the next start on it is the program that starts.
                return installed(a)
        print("weaveros: the session does not run the new core: %s and session.out beside it say why"
              % os.path.join(a.home, "session.log"), file=sys.stderr)
        return 1
    finally:
        if mine:
            python(LOCK, "release", "--as", a.who, *home, quiet=a.rows)


def installed(a):
    """What was built is what the session's next start begins."""
    code, said = where.keep("install", a.home, "--from", where.built())
    if code != 0 or not a.rows:
        print(said, file=sys.stdout if code == 0 else sys.stderr)
    return code


def test(words):
    sys.path.insert(0, os.path.join(HERE, "kit", "checks"))
    import run
    return run.main(words)


def release(words):
    sys.path.insert(0, os.path.join(HERE, "release"))
    import release as maker
    return maker.main(words)


def ask_the_map(words):
    sys.path.insert(0, os.path.join(HERE, "kit", "map"))
    import map as asks
    return asks.main(words)


def changes(words):
    sys.path.insert(0, os.path.join(HERE, "kit", "newer"))
    import changes as says
    return says.main(words)


def config(words):
    import options
    return options.main(words)


def main():
    sys.stdout.reconfigure(line_buffering=True)  # in the terminal too, where what is written here is read as it comes
    if sys.argv[1:2] == ["config"]:  # and so are this one's (kit/options.py)
        return config(sys.argv[2:])
    if sys.argv[1:2] == ["test"]:  # its words are its own (kit/checks/run.py)
        return test(sys.argv[2:])
    if sys.argv[1:2] == ["release"]:  # and so are these (release/release.py)
        return release(sys.argv[2:])
    if sys.argv[1:2] == ["changes"]:  # and these (kit/newer/changes.py)
        return changes(sys.argv[2:])
    if sys.argv[1:2] == ["map"]:  # and these, which ask the source of a program (kit/map)
        return ask_the_map(sys.argv[2:])
    if sys.argv[1:2] == ["needs"]:  # and these, of which the first may begin with a dash (kit/needs)
        return where.needs().main(sys.argv[2:])
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--home", default=where.HOME, help="the session's home (default: %(default)s)")
    sub = p.add_subparsers(dest="command", required=True)
    s = sub.add_parser("setup", help="set it up, or mend it, one thing after another")
    s.add_argument("--listen", type=int, default=0, help="the session's port, where none is chosen yet")
    sub.add_parser("check", help="only look, and say what is wrong")
    s = sub.add_parser("new", help="a small application of your own to begin from")
    s.add_argument("name")
    s.add_argument("--in", dest="into", default="", help="the folder to make it in (default: `weaveros-applications` in your own folder, where WeaverOS was installed; else the one this clone is in)")
    s = sub.add_parser("source", help="the source of an application, with all that it stands on")
    s.add_argument("what", help="a name of the list (applications/places.json), an https:// address, or a folder of yours")
    s.add_argument("--in", dest="into", default="", help="the folder to put it in (default: the one this clone is in)")
    s.add_argument("--show", action="store_true", help="only say what it would be")
    s.add_argument("--yes", action="store_true", help="fetch it without asking")
    s.add_argument("--also", action="append", default=[], metavar="HOST", help="a host beside github.com that may be asked; may be given again")
    s = sub.add_parser("make", help="build an application that `new` began")
    s.add_argument("folder", help="its folder, or its name when that is beside this clone")
    s.add_argument("--native", action="store_true", help="for this system alone, and not for the box: it can then do what you can")
    s.add_argument("--watch", action="store_true", help="go on, and build it again within seconds whenever a file of it is saved")
    s.add_argument("--as", dest="who", default="", help="load it into the session too, as this guest")
    s.add_argument("-D", dest="define", action="append", default=[], metavar="NAME=VALUE", help="for its CMakeLists.txt; may be given again")
    s = sub.add_parser("try", help="begin one that was built where no screen shows it, play it, and say what it shows")
    s.add_argument("folder", help="as for `make`")
    s.add_argument("acts", nargs="*", metavar="act", help='what a player does, such as click:Add type:Ada press:Enter')
    sub.add_parser("map", help="a question to the source of a program: who comes to this function, what a change costs, what it touches (`map -h`)")
    s = sub.add_parser("needs", help="what WeaverOS wants from outside, and getting it", add_help=False)
    s.add_argument("words", nargs=argparse.REMAINDER)
    sub.add_parser("build", help="the first half of `install`: build, and put nothing in place")
    sub.add_parser("config", help="what you can set, and what is set: `config <option>`, `config open`")
    sub.add_parser("test", help="try all of it, each check in a home of its own")
    sub.add_parser("changes", help="what CHANGELOG.md says that is not released yet, and which commits say nothing in it")
    sub.add_parser("release", help="make all that is handed out, from commits, and publish nothing")
    sub.add_parser("install")
    sub.add_parser("start")
    sub.add_parser("status")
    s = sub.add_parser("stop")
    s.add_argument("--as", dest="who", default="")
    s = sub.add_parser("add")
    s.add_argument("name")
    s.add_argument("--listen", type=int, default=0,
                   help="the door's port, when there is no guests file yet (default: the first free from 7766)")
    s.add_argument("--person", action="store_true",
                   help="not an agent: may hold agents, and has a log of their own (`log --of <name>`)")
    s.add_argument("--was", default="", help="the name it had until now: that guest is called this from now on")
    s.add_argument("--reader", action="append", default=[], help="who else may read that log; may be given again")
    s = sub.add_parser("pass", help="let a guest in from an account of its own on this machine")
    s.add_argument("name")
    s.add_argument("account", nargs="?", default="", help="the account (default: of the same name)")
    s = sub.add_parser("update")
    s.add_argument("--as", dest="who", required=True)
    s.add_argument("--why", default="a newer build")
    s.add_argument("--from", dest="place", default="", choices=["agent", "web", "back"], help="take what is newer there first: an agent's folder, the web, or the step before")
    s.add_argument("--rows", action="store_true", help="for the terminal: how far the build is, in one row, and not all that the compiler says")
    s.add_argument("--commit", default="", help="that one, and none that lies there by now")
    for each in sub.choices.values():  # after the command as well as before it: here only when it is said
        each.add_argument("--home", default=argparse.SUPPRESS, help="the session's home")
    a = p.parse_args()
    a.home = os.path.abspath(a.home)
    if a.command in ("start", "status"):
        # A virus scanner may have taken the keeper away since: the terminal's `start` puts it back too.
        if a.command == "start" and os.path.isdir(os.path.join(a.home, "program")) and not os.path.isfile(os.path.join(a.home, where.KEEPER)):
            keep(a, "install", "--from", where.built())
        return keep(a, a.command)
    return {"setup": set_up, "check": set_up, "new": new, "source": source, "make": make_it, "try": try_it, "needs": needs, "build": build, "install": install, "add": add, "pass": pass_for, "stop": stop, "update": update}[a.command](a)


if __name__ == "__main__":
    sys.exit(main())
