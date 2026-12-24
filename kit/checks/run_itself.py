"""run_itself: what runs all of these (run.py), with stand-ins for checks: one that hangs, falls, says nothing, leaves
programs behind or is red but once; what each is given; and which build is refused.
"""
CHECK = {"seconds": 60, "needs": ["nothing"]}

import json
import os
import signal
import socket
import subprocess
import sys
import time

import own
import built
import hold
import system
import where

HERE = os.path.dirname(os.path.abspath(__file__))
FIRST = "import os, sys, time, subprocess\nsys.path.insert(0, %r)\nimport own\nc = own.Check()\n" % HERE
#: Stand-ins, by name: what each says of itself, and does.
THESE = {
    "good": ('{"needs": ["nothing"]}', 'c.that("it holds", True)\n'),
    "red": ('{"needs": ["nothing"]}', 'c.that("the first", True), c.that("the second", False, "this and that"), c.that("the third", False)\n'),
    "falls": ('{"needs": ["nothing"]}', 'c.that("it holds", True)\nraise RuntimeError("the floor is gone")\n'),
    "half": ('{"needs": ["nothing"]}', 'c.that("the first", False)\nraise RuntimeError("and no more")\n'),
    "silent": ('{"needs": ["nothing"]}', 'sys.exit(0)\n'),
    "elsewhere": ('{"needs": ["nothing", "%s"]}' % ("linux" if system.WINDOWS else "windows"), 'c.that("it is not run", False)\n'),
    "by-hand": ('{"needs": ["nothing", "person"]}', 'c.that("it is not run", False)\n'),
    # Red the first time, and held from then on: a fault that comes and goes.
    "once": ('{"needs": ["nothing"]}', 'mark = os.path.join(os.path.dirname(os.path.abspath(__file__)), "once.mark")\nseen = os.path.exists(mark)\nopen(mark, "w").close()\nc.that("it holds", seen)\n'),
    "parts": ('{"needs": ["nothing"], "parts": {"one": {}, "two": {}}}', 'c.that("part " + sys.argv[1], True)\n'),
    # What it has around it, told in a file.
    "given": ('{"needs": ["nothing"], "parts": {"a": {}, "b": {}}}',
              'import json\nto = os.path.join(os.path.dirname(os.path.abspath(__file__)), "given-%s.json" % sys.argv[1])\njson.dump({"env": dict(os.environ), "ports": [own.port() for _ in range(4)], "home": os.path.expanduser("~"), "folder": own.folder("x")}, open(to, "w"))\n'
              'c.that("the other is there at the same time", own.until(lambda: len([f for f in os.listdir(os.path.dirname(to)) if f.startswith("given-")]) == 2, 20))\n'),
    # It waits for good, with a child and with one that has left it, as a keeper does.
    "hangs": ('{"needs": ["nothing"], "limit": %d}', 'import system\nfolder = own.folder("hangs")\nrun = "import time; time.sleep(600)  # "\n'
              'subprocess.Popen([sys.executable, "-c", run + "child of " + folder])\nsystem.start_apart(["-c", run + "apart from " + folder])\n'
              'open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "hangs.up"), "w").write(folder)\nprint("it waits now", flush=True)\ntime.sleep(600)\n'),
    # Two whose folders begin alike: the first ends while the second still has a child.
    "near": ('{"needs": ["nothing"], "parts": {"a": {}, "a-too": {}}}',
             'up = os.path.join(os.path.dirname(os.path.abspath(__file__)), "near.up")\nif sys.argv[1] == "a":\n    c.that("(the other is up)", own.until(lambda: os.path.exists(up), 20))\n    sys.exit(c.done())\n'
             'p = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(60)  # " + own.folder("x")])\nopen(up, "w").close()\nc.that("its child lives on when the other has ended", own.stays(lambda: p.poll() is None, 4), p.poll())\n'),
    "window": ('{"needs": ["nothing"], "limit": 60}', 'import ctypes\np = subprocess.Popen([sys.executable, "-c", "import ctypes; ctypes.windll.user32.MessageBoxW(None, \'x\', \'nobody sees this\', 0)"])\nimport apart\n'
               'here = os.path.dirname(os.path.abspath(__file__))\nopen(os.path.join(here, "window.up"), "w").write(str(p.pid))\nc.that("(the other looked)", own.until(lambda: os.path.exists(os.path.join(here, "window.seen")), 30))\np.kill()\n'),
}


def main():
    c, top = own.Check(), own.folder("run")
    leaks = {"WEAVEROS_HOME": "somebody's", "WEAVEROS_DATA": "somebody's", "GUEST_AS": "somebody", "LOOM_AS": "somebody", "CLAUDECODE": "1", "CLAUDE_CODE_MESSAGING_SOCKET": "x",
             "SDL_VIDEO_DRIVER": "dummy", "NoDefaultCurrentDirectoryInExePath": "1", "PYTHONPATH": "somebody's", "DISPLAY": ":0"}

    def checks(*names, limit=600):
        """A folder with those stand-ins in it."""
        folder = os.path.join(own.folder("checks"))
        for n in names:
            said, does = THESE[n]
            with open(os.path.join(folder, n + ".py"), "w", encoding="utf-8") as f:
                f.write('"""%s: a stand-in."""\nCHECK = %s\n%s%ssys.exit(c.done())\n' % (n, said % limit if "%d" in said else said, FIRST, does))
        return folder

    def start(folder, *words):
        return subprocess.Popen([sys.executable, "-B", os.path.join(HERE, "run.py"), "--checks", folder, *words], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8",
                                env={**os.environ, **leaks, "TMP": top, "TEMP": top, "TMPDIR": top}, **({"creationflags": subprocess.CREATE_NEW_PROCESS_GROUP} if system.WINDOWS else {}))

    def run(folder, *words):
        p = start(folder, *words)
        said = p.communicate(timeout=300)[0]
        return p.returncode, said

    def left():
        """The folders that are still there of runs that ended."""
        return [os.path.join(top, d, n) for d in os.listdir(top) if d.startswith("weaveros-test-") for n in os.listdir(os.path.join(top, d))]

    def alive(word):
        return [said for said in hold.everybody().values() if word in said.split("\n")[0]]

    def its_last(folder):
        with open(os.path.join(folder, "logs", "last.json"), encoding="utf-8") as f:
            return json.load(f)

    # ---- how it ends, and what it says ----
    code, said = run(checks("good", "parts"))
    c.that("where all holds it ends with 0, in one line", code == 0 and "3 of 3 held (3 things tried), in" in said and len(said.strip().splitlines()) == 2, (code, said))
    c.that("and leaves no folder", not left(), left())
    code, said = run(checks("half"))
    c.that("one that is red and then falls says both", "1 of 1" not in said and "the first" in said and "it broke off (exit 1): RuntimeError: and no more" in said, said)
    folder = checks("good", "red", "falls", "silent", "elsewhere")
    code, said = run(folder)
    c.that("one that is red ends it with 1, and its words are said", code == 1 and "RED       red" in said and "the second (saw: this and that)" in said and "the third" in said, (code, said))
    c.that("one that falls is red, by its last words", "it broke off (exit 1): RuntimeError: the floor is gone" in said, said)
    c.that("one that says nothing is red", "it checked nothing" in said, said)
    c.that("what cannot be run is said, and why", "not run   elsewhere: it is about" in said and "1 of 4 held (5 things tried), 3 red, 1 not run" in said, said)
    c.that("the folders of the red ones are there still, and no other", sorted(map(os.path.basename, left())) == ["falls", "of", "red", "silent"], left())
    logs = {r["name"]: r["log"] for r in its_last(folder)["checks"]}
    c.that("and the log of each", all(os.path.isfile(f) for f in logs.values()) and "held    the first" in open(logs["red"], encoding="utf-8").read(), logs)
    code, said = run(folder, "--again", "--json")
    again = json.loads(said[said.index("{"):said.rindex("}") + 1])
    c.that("`--again` runs what was red alone, and `--json` says it for a program", code == again["exit"] == 1 and [r["name"] for r in again["checks"]] == ["falls", "red", "silent"], said[-600:])
    code, said = run(folder, "--only", "good,no-such")
    c.that("a name that nothing has is the command line's fault", code == 2 and "nothing is called 'no-such'" in said, (code, said))
    code, said = run(checks("elsewhere"))
    c.that("where nothing can be run it ends with 3, and says why", code == 3 and "not run   elsewhere: it is about" in said, (code, said))
    folder = checks("good", "elsewhere", "by-hand")  # what is about the other system is no lack of this machine's
    here, there = run(folder, "--lacks", "wsl"), run(folder, "--lacks", "wsl,person")
    c.that("a machine that nobody watches is red for what is not run and was not said to be lacking", here[0] == 1 and "--lacks does not name" in here[1] and there[0] == 0, (here, there))

    # ---- red, and held by itself ----
    folder = checks("good", "once")
    code, said = run(folder)
    c.that("red beside others and held by itself is neither: it is unsteady, and ends with 4", code == 4 and "UNSTEADY  once" in said and "1 of 2 held" in said and "1 unsteady" in said, (code, said))
    os.remove(os.path.join(folder, "once.mark"))
    code, said = run(folder, "--rounds", "3", "--at-once", "1")
    c.that("in rounds it is counted", code == 1 and "once   (1 of 3 times)" in said and "5 of 6 held" in said, (code, said))

    # ---- what each is given ----
    folder = checks("given")
    first = int(own.PORTS.split("-")[0])
    code, said = run(folder, "--at-once", "2")
    a, b = (json.load(open(os.path.join(folder, "given-%s.json" % n), encoding="utf-8")) for n in "ab")
    c.that("two at once have no port in common", code == 0 and not set(a["ports"]) & set(b["ports"]) and min(a["ports"] + b["ports"]) > first, (code, said, a["ports"], b["ports"]))
    c.that("nor a folder, nor a home; and it is nobody's own", a["home"] != b["home"] and all(x["home"].startswith(os.path.realpath(top)) and x["folder"].startswith(os.path.realpath(top)) for x in (a, b)), (a["home"], a["folder"]))
    seen = {k.upper() for k in a["env"]}
    c.that("nothing of who ran it gets in", not {k.upper() for k in leaks} & seen, {k.upper() for k in leaks} & seen)
    lease = own.Lease()
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        taken = s.getsockname()[1]
        c.that("a port that somebody has is given to nobody", own._taken(taken) is None and own._taken(lease.ports[0] - 1) is None and set(own.Lease().ports).isdisjoint(lease.ports), lease.ports)
    lease.end()

    # ---- one that hangs, and what it leaves ----
    code, said = run(checks("near"), "--at-once", "2")
    c.that("one that ends takes nothing with it of one that is called much as it is", code == 0, said)
    mine = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(600)  # child of somebody else"])
    try:
        folder = checks("hangs", "good", limit=8)
        code, said = run(folder)
        its = open(os.path.join(folder, "hangs.up")).read()
        c.that("one that hangs is ended after its time, and named", code == 1 and "it was not done within 8 s, and was ended" in said and "1 of 2 held" in said, (code, said))
        c.that("with its child, and with what had left it", not alive(os.path.basename(its)), alive(os.path.basename(its)))
        c.that("and no other program", mine.poll() is None)

        # ---- ended from outside ----
        folder = checks("hangs")
        p = start(folder)
        up = own.until(lambda: os.path.exists(os.path.join(folder, "hangs.up")), 30) and own.until(lambda: len(alive(os.path.basename(open(os.path.join(folder, "hangs.up")).read()))) >= 2, 30)
        its = os.path.basename(open(os.path.join(folder, "hangs.up")).read())
        c.that("(it is up, with both)", up, alive(its))
        os.kill(p.pid, signal.CTRL_BREAK_EVENT if system.WINDOWS else signal.SIGINT)
        said = p.communicate(timeout=60)[0]
        c.that("told to end, it ends all of it, and says so", p.returncode == 130 and "ended, with all that was under way" in said and not alive(its), (p.returncode, said, alive(its)))
        folder = checks("hangs")
        p = start(folder)
        own.until(lambda: os.path.exists(os.path.join(folder, "hangs.up")), 30)
        its = os.path.basename(open(os.path.join(folder, "hangs.up")).read())
        own.until(lambda: len(alive(its)) >= 2, 30)
        p.kill()
        p.communicate()
        if system.WINDOWS:  # where a job ends with whoever holds it
            c.that("ended at a blow, what it holds goes with it", own.until(lambda: not alive("child of") or not [x for x in alive("child of") if its in x], 10), alive(its))
        code, said = run(checks("good"))
        c.that("and what got out, and its folders, go as the next run begins", code == 0 and not alive(its) and not [f for f in left() if "hangs" in f], (alive(its), left()))
        c.that("and no other program", mine.poll() is None)
    finally:
        mine.kill()

    # ---- a window nobody asked for ----
    if system.WINDOWS:
        import ctypes
        import ctypes.wintypes as W
        import apart
        folder = checks("window")
        p = start(folder)
        c.that("(a window is opened)", own.until(lambda: os.path.exists(os.path.join(folder, "window.up")), 20))
        time.sleep(2)
        seen, title = [], ctypes.create_unicode_buffer(200)

        def each(w, _):
            apart.u.GetWindowTextW(W.HWND(w), title, 200)
            seen.append(title.value)
            return True
        real = apart.u.OpenDesktopW
        real.restype, real.argtypes = W.HANDLE, [W.LPCWSTR, W.DWORD, W.BOOL, W.DWORD]
        apart.u.EnumDesktopWindows(real("Default", 0, False, 0x0041), apart._EACH(each), 0)
        open(os.path.join(folder, "window.seen"), "w").close()
        p.communicate(timeout=120)
        c.that("a window that a check opens by mistake is not on the person's desktop", len(seen) > 1 and "nobody sees this" not in seen, [x for x in seen if x][:20])

    # ---- which build ----
    repo = own.folder("clone")
    subprocess.run(["git", "init", "-q", repo], check=True)

    def write(name, words, at=None):
        path = os.path.join(repo, *name.split("/"))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8") as f:
            f.write(words)
        if at:
            os.utime(path, (at, at))
        return path
    now = time.time()
    write(".gitignore", "/build*/\n", now - 900), write("session/session.cpp", "one", now - 900), write("docs/start.md", "a page", now)
    was, where.REPO, built.BUILD, built.MADE = (where.REPO, built.BUILD, built.MADE), repo, os.path.join(repo, "build"), os.path.join(repo, "build", "made.json")
    real = {n: getattr(where, n) for n in ("built", "keeper", "checks", "mail_listener")}
    folder = os.path.join(repo, "build", "session")
    where.built, where.checks = lambda: folder, lambda: os.path.join(repo, "build", "checks")
    where.keeper, where.mail_listener = lambda: os.path.join(repo, "build", "weaveros", "parts", where.KEEPER), lambda: os.path.join(repo, "build", "mail", "x")
    try:
        c.that("no build is said to be none", "not built" in built.wrong("main"), built.wrong("main"))

        def build(run):
            write("build/session/" + where.SESSION, "a program", now - 600), write("build/session/" + where.CORE, "a core", now - 600)
            return True
        build(None)
        c.that("one that was built by hand after the last change is taken", built.wrong("main") == "", built.wrong("main"))
        write("session/session.cpp", "two", now - 300)
        c.that("one that is older than the source is not, and what was changed is named", "session/session.cpp of WeaverOS, which was changed since" in built.wrong("main"), built.wrong("main"))
        c.that("built by `test --build` it is known by what went into it", built.make(["main"], build) == "" and built.wrong("main") == "", built.wrong("main"))
        os.utime(os.path.join(repo, "session", "session.cpp"))
        c.that("whatever its time says", built.wrong("main") == "", built.wrong("main"))
        write("docs/start.md", "another page")
        c.that("and a page is no part of it", built.wrong("main") == "", built.wrong("main"))
        write("session/session.cpp", "three")
        c.that("another source is", "built from another source than the one that is here now" in built.wrong("main"), built.wrong("main"))
        write("session/session.cpp", "two")
        write("build/session/" + where.CORE, "a core of another branch", now - 100)
        c.that("and so is a program that something else put there since", "is older than" in built.wrong("main"), built.wrong("main"))

        def while_it_builds(command):
            write("session/session.cpp", "four" if "--build" in command else "three")
            return build(command)
        c.that("a source that is changed while it is built is no build of either", "changed while it was built" in built.make(["main"], while_it_builds))
    finally:
        where.REPO, built.BUILD, built.MADE = was
        for n, f in real.items():
            setattr(where, n, f)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
