"""What keeps the session up, and the one command that sets it up: a piece that brings the session down
does not do it for ever, a new program that cannot be put in place stops nothing, a denied core never
runs, and a home that is somebody else's is left alone. Run it after changing keeper/, weaveros.py, or what
the launcher does when something crashes:

    python kit/checks/kept_up.py [--port 7786]

It prints each check and ends with how many held; the exit code is 0 only when all did. The homes are
made under %TEMP% and left there for a look afterwards. Its keepers end with it.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time

from trial import PIECE, PROGRAM, REPO, Check, Trial, build_of, system, until

import where  # noqa: E402

KEEPER = where.keeper()
BUILT = os.path.dirname(PROGRAM)


def fails(to):
    """A program that never gets going, put there as a session's."""
    if system.WINDOWS:  # with a session's words this one says that it knows none, and ends with 1
        return shutil.copyfile(os.path.join(os.environ["SystemRoot"], "System32", "whoami.exe"), to)
    with open(to, "w") as f:
        f.write("#!/bin/sh\nexit 1\n")
    os.chmod(to, 0o755)


def in_the_way(home):
    """Something for which a new program cannot take the place of the one that is there, until what this gives is called:
    on Windows a program that runs in its folder. Linux moves the folder from under one; there it is one before that
    cannot be taken away."""
    if system.WINDOWS:
        inside = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(60)"], cwd=os.path.join(home, "program"))
        return lambda: (inside.kill(), inside.wait())
    closed = os.path.join(home, "program.previous", "closed")
    os.makedirs(closed)
    with open(os.path.join(closed, "one"), "w"):
        pass
    os.chmod(closed, 0o500)
    return lambda: os.chmod(closed, 0o700)


def run(script, *args):
    python = [sys.executable, "-B"] if script.endswith(".py") else []
    r = subprocess.run([*python, script, *args], capture_output=True, text=True, encoding="utf-8", errors="replace")
    return r.returncode, r.stdout + r.stderr


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--port", default="7786")
    a = p.parse_args()
    c = Check()
    s = Trial(a.port, "kept-up")
    print("home: " + s.home)
    home = ["--home", s.home]

    def pid():
        try:
            return json.loads(s.read("door.json"))["pid"]
        except (ValueError, KeyError):
            return ""

    def end(why):
        """The session told to end, once it hears anybody: its door is there before what it brings back is."""
        until(lambda: "pid" in s.guest("status"), 60)
        return s.guest("shutdown", why)

    def keeper():
        return subprocess.Popen([KEEPER, "run", *home], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    # One that never gets going, beside all the rest: the waits between its starts are half a minute.
    never = os.path.join(tempfile.mkdtemp(prefix="weaveros-never-"), "home")
    built = os.path.join(os.path.dirname(never), "built")
    os.makedirs(built)
    fails(os.path.join(built, where.SESSION))
    run(KEEPER, "install", "--home", never, "--from", built)
    downs = subprocess.Popen([KEEPER, "run", "--home", never], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def log_of(home):
        try:
            with open(os.path.join(home, "keeper.log"), encoding="utf-8") as f:
                return f.read()
        except OSError:
            return ""

    keeping = None
    try:
        # ---- a home of somebody else's, and names ----
        theirs = tempfile.mkdtemp(prefix="weaveros-theirs-")
        os.makedirs(os.path.join(theirs, "program"))
        with open(os.path.join(theirs, "program", "mine.txt"), "w") as f:
            f.write("mine")
        code, said = run(KEEPER, "install", "--home", theirs, "--from", BUILT)
        c.that("`install` leaves a folder that is no home alone", code == 1 and
               os.listdir(os.path.join(theirs, "program")) == ["mine.txt"], said)
        code, said = run(os.path.join(REPO, "weaveros.py"), "--home", os.path.join(theirs, "none"), "stop")
        c.that("`stop` where there is no home says so", code == 0 and "nothing runs there" in said, said)
        code, said = run(os.path.join(REPO, "weaveros.py"), *home, "add", "Ada")
        c.that("`add` takes no name that differs from another's in case alone", code == 1 and "ada is a guest" in said, said)

        # ---- a piece that brings the session down ----
        run(KEEPER, "install", *home, "--from", BUILT)
        s.write("session.args", "--headless\n--developer\n")
        keeping = keeper()
        until(lambda: pid(), 20)
        faulty = s.lib(PIECE, "faulty.dll")
        s.guest("load", "good", s.lib(PIECE, "good.dll"))
        s.guest("load", "faulty", faulty, "--watch")
        for n in (1, 2):
            before = pid()
            s.guest("do", "faulty", "press:X")
            c.that("brought down (%d), the session is started again" % n,
                   until(lambda: pid() not in ("", before) and s.runs("good"), 30), s.read("keeper.log")[-400:])
        said = s.guest("status")
        c.that("the piece that did it twice is left out, and named", not s.runs("faulty")
               and "brought the session down twice" in said, said)
        with open(faulty, "ab") as f:
            f.write(b"another build")
        c.that("until its code is another", until(lambda: s.runs("faulty"), 10), s.guest("status"))

        # ---- a new program, and the folder it goes to in use ----
        run(KEEPER, "install", *home, "--from", BUILT)
        out_of_the_way = in_the_way(s.home)
        before = pid()
        end("for the new program")
        c.that("a new program that cannot be put in place stops nothing", until(lambda: pid() not in ("", before), 40)
               and "could not be put in place" in s.read("keeper.log"), s.read("keeper.log")[-500:])
        out_of_the_way()
        before = pid()
        end("again")
        c.that("and is at the next start", until(lambda: pid() not in ("", before), 30)
               and "a new session program is in place" in s.read("keeper.log"), s.read("keeper.log")[-500:])

        # ---- `core` puts nothing where a start would run it ----
        code, said = run(KEEPER, "core", *home, "--from", BUILT)
        c.that("a core to be asked about is not the program that starts next",
               code == 0 and build_of(said.strip()) == build_of(os.path.join(BUILT, where.CORE))
               and not os.path.exists(os.path.join(s.home, "next")), said)

        # ---- a new program that never gets going ----
        run(KEEPER, "install", *home, "--from", built)
        before = pid()
        end("for one that does not run")
        c.that("a new program that cannot stay up gives way to the one before it", until(lambda: "the one before it is back" in log_of(s.home) and pid() not in ("", before) and s.runs("good"), 40),
               log_of(s.home)[-900:])
        c.that("and is set aside", os.path.isfile(os.path.join(s.home, "program.refused", where.SESSION)))

        # ---- and the end ----
        said = run(KEEPER, "status", *home)[1]
        c.that("`status` says who keeps it and what runs", "keeper: pid %d" % keeping.pid in said and "session: pid " + pid() in said, said)
        c.that("a second keeper of one home does not begin", run(KEEPER, "run", *home)[0] == 1)

        # ---- a number that is somebody else's by now ----
        elsewhere = tempfile.mkdtemp(prefix="weaveros-numbers-")

        def told(**files):
            """What `status` says of a home in which these stand."""
            for name, what in files.items():
                with open(os.path.join(elsewhere, name + ".json"), "w", encoding="utf-8") as f:
                    json.dump(what, f)
            return run(KEEPER, "status", "--home", elsewhere)[1]
        clock = lambda late=0: time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(time.time() - late))  # noqa: E731
        script = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(60)"])
        said = told(keeper={"pid": script.pid, "started": clock(3 * 86400)})
        c.that("a program of Python that has an old keeper's number is no keeper", "keeper: not running" in said, said)
        said = told(keeper={"pid": script.pid, "started": clock(), "keeper": "keeper.py"})
        c.that("and the script that was the keeper once still is, where it runs", "keeper: pid %d" % script.pid in said, said)
        script.kill()
        mine = json.loads(s.read("keeper.json"))
        said = told(keeper={**mine, "began": mine.get("began", "") + "1"})
        c.that("nor is another home's keeper this one's", "keeper: not running" in said, said)
        c.that("while one whose beginning is the same is", "keeper: pid %d" % keeping.pid in told(keeper=mine), mine)
        door = json.loads(s.read("door.json"))
        said = told(door={**door, "started": clock(3 * 86400 + 450)})
        c.that("another home's session that has this one's number is not waited for", "session: not running" in said, said)
        at = time.mktime(time.strptime(door["started"], "%Y-%m-%d %H:%M:%S"))
        for hours in (0, 1, -5.5):
            said = told(door={**door, "started": time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(at + hours * 3600))})
            c.that("this one is, by a clock that is %s h off since" % hours, "session: pid " + str(door["pid"]) in said, said)
        shutil.rmtree(elsewhere, ignore_errors=True)
        run(KEEPER, "stop", *home)
        end("for the last part")
        keeping.wait(timeout=20)
        c.that("asked to stop, the keeper ends with the session", keeping.returncode == 0, s.read("keeper.log")[-300:])
        keeping = None
        c.that("four times down running, one is started with nothing in it", until(lambda: "4 times running" in log_of(never) and "started with nothing in it" in log_of(never), 45), log_of(never)[-700:])
        starts = log_of(never).count("the session is started")
        c.that("and is waited for longer each time", all("starting it again in %d s" % n in log_of(never) for n in (2, 4, 8, 16)) and starts < 8, log_of(never)[-700:])
    finally:
        run(KEEPER, "stop", "--home", never)
        try:
            downs.wait(timeout=10)
        except subprocess.TimeoutExpired:
            downs.kill()
        shutil.rmtree(os.path.dirname(never), ignore_errors=True)
        if keeping is not None and keeping.poll() is None:
            run(KEEPER, "stop", *home)
            end("the check is done")
            try:
                keeping.wait(timeout=20)
            except subprocess.TimeoutExpired:
                keeping.kill()
    return c.done()


if __name__ == "__main__":
    raise SystemExit(main())
