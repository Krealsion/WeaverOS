"""run: the checks of WeaverOS, all of them that can be run here, side by side.

    python weaveros.py test                      all of it, against what `build/` has
    python weaveros.py test --build              build first, and then all of it
    python weaveros.py test --only root,kept     those alone: a check, a part of one (`root.door`), or a word in its name
    python weaveros.py test --again              what was red the last time, and nothing else
    python weaveros.py test --list               what there is, and what each is for

Each has a folder, an environment, ports and a desktop of its own, none of it yours, and is ended after a time of its own
with all that it started. What is red is run once more by itself: when it holds then it is called unsteady, which is a
fault too, of the check or of the program. The logs are in `build/test`; the folder of a red one stays for a look until
the next run, and all others go.

    --at-once <n>     so many side by side, else as many as this PC has room for
    --rounds <n>      each so many times, to find what is unsteady
    --lacks <what>    for a machine that nobody watches: it lacks this (wsl,person,...) and nothing else. What cannot be run
                      there for want of anything else is red. What is about the other system is no lack
    --json            what came of it as JSON, on the standard output, and nothing else there

Exit codes: 0 what was run held; 1 something is red; 2 the command line; 3 nothing could be tried: there is no build, or
one of another source; 4 something was red beside the others, and held by itself.
"""
import argparse
import ast
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path[:0] = [HERE, os.path.join(HERE, "..")]
import built  # noqa: E402
import hold  # noqa: E402
import own  # noqa: E402
import system  # noqa: E402

LOGS = os.path.join(built.BUILD, "test")
#: Where the checks are, and what else is in those folders and is none.
FOLDERS = ("kit/checks", "kit/mcp", "kit/wake", "kit/log", "kit/setup", "kit/git", "kit/map", "kit/newer")
#: What a check gets of the environment of whoever runs this: what the system and the compilers need, and nothing that
#: says who somebody is, where their session is, or how their shell is set up.
KEPT = ("PATH PATHEXT SYSTEMROOT WINDIR SYSTEMDRIVE COMSPEC OS PROGRAMFILES PROGRAMFILES(X86) PROGRAMW6432 COMMONPROGRAMFILES COMMONPROGRAMFILES(X86) "
        "COMMONPROGRAMW6432 PROGRAMDATA ALLUSERSPROFILE PUBLIC COMPUTERNAME USERNAME USERDOMAIN NUMBER_OF_PROCESSORS PROCESSOR_ARCHITECTURE "
        "PROCESSOR_IDENTIFIER PROCESSOR_LEVEL PROCESSOR_REVISION CMAKE_BUILD_PARALLEL_LEVEL CXX CC CMAKE_GENERATOR WEAVEROS_TEST_PORTS "
        "USER LOGNAME SHELL LANG LC_ALL TZ XDG_RUNTIME_DIR DBUS_SESSION_BUS_ADDRESS "
        "WEAVEROS_HANDS WEAVEROS_HAND_SEEDS WEAVEROS_HAND_OTHER WEAVEROS_HAND_KEEP").split()  # which hands a person wants tried (hands.py)


# ---- what there is ----

def said_of(file):
    """What a check says of itself (own.py), and its first words; None when it is none."""
    with open(file, encoding="utf-8") as f:
        tree = ast.parse(f.read())
    for each in tree.body:
        if isinstance(each, ast.Assign) and getattr(each.targets[0], "id", "") == "CHECK":
            return {**ast.literal_eval(each.value), "about": ast.get_docstring(tree) or ""}
    return None


class Job:
    def __init__(self, file, part, said):
        self.file, self.part, self.about = file, part, said["about"]
        self.check = os.path.basename(file)[:-3]
        self.name = self.check + ("." + part if part else "")
        self.seconds, self.needs = said.get("seconds", 60), said.get("needs", [])
        self.heavy = said.get("heavy", False)
        self.limit = said.get("limit") or max(120, self.seconds * own.PATIENCE)


def jobs(folders=None):
    out = []
    for folder in folders or [os.path.join(own.REPO, *f.split("/")) for f in FOLDERS]:
        for n in sorted(os.listdir(folder)):
            said = said_of(os.path.join(folder, n)) if n.endswith(".py") else None
            for part, more in (said.get("parts") or {"": {}}).items() if said else ():
                out.append(Job(os.path.join(folder, n), part, {**said, **more}))
    return out


def chosen(all_, words):
    """Those that these words name: whole names go before parts of names."""
    out = []
    for word in words:
        some = [j for j in all_ if word in (j.name, j.check)] or [j for j in all_ if word.lower() in j.name.lower()]
        if not some:
            raise SystemExit("weaveros test: nothing is called %r; `--list` says what there is" % word)
        out += [j for j in some if j not in out]
    return out


def _wsl():
    there = shutil.which("wsl") and subprocess.run(["wsl", "-e", "sh", "-c", "command -v htop vim less nano"], capture_output=True, **system.NO_WINDOW).returncode == 0
    return "" if there else "it takes WSL with `htop`, `vim`, `less` and `nano` in it"


def _display(kind):
    """What a display that no screen shows takes on Linux (unseen.py)."""
    import unseen
    missing = unseen.KINDS[kind].missing()
    return "it takes a display that no screen shows, and there is no %s: %s" % (", ".join(missing), unseen.KINDS[kind].how) if missing else ""


def _desk():
    """Where a program of ours has a window that no screen shows, and hears keys: on Windows always."""
    return "" if system.WINDOWS else _display("x11") or _programs("xclip")


def _programs(*names):
    missing = [n for n in names if not shutil.which(n)]
    return "it takes %s: sudo apt install %s" % (", ".join(missing), " ".join(PACKAGES.get(n, n) for n in missing)) if missing else ""


PACKAGES = {"wl-copy": "wl-clipboard", "tesseract": "tesseract-ocr", "convert": "imagemagick"}


def _eyes():
    """Something that reads the words on a picture (hand.py): Windows brings it with each language that it is set to."""
    if not system.WINDOWS:
        return _programs("tesseract", "convert")
    there = os.path.join(os.environ.get("WINDIR", r"C:\Windows"), "OCR")
    return "" if os.path.isdir(there) and any(os.path.isdir(os.path.join(there, n)) for n in os.listdir(there)) else "Windows has no language here whose pictures it can read"


def _history():
    """What a check asks of how this source was before some mend: a clone made with little of its history has not got it."""
    there = subprocess.run(["git", "-c", "safe.directory=*", "-C", own.REPO, "cat-file", "-e", "41e9bab^{commit}"], capture_output=True, **system.NO_WINDOW).returncode == 0
    return "" if there else "this clone has not the commits of before: `git fetch --unshallow`"


def _gnome():
    """GNOME's own shell, and what speaks to it."""
    import importlib.util
    return "" if shutil.which("gnome-shell") and importlib.util.find_spec("gi") else "it takes GNOME: sudo apt install --no-install-recommends gnome-shell python3-gi"


#: What may not be here, and how it is told: why not, or nothing.
NEEDS = {"windows": lambda: "" if system.WINDOWS else "it is about Windows, or about what Linux has not yet",
         "linux": lambda: "" if not system.WINDOWS else "it is about Linux", "x11": lambda: _display("x11"), "wayland": lambda: _display("wayland") or _programs("wtype", "wl-copy"),  # after "linux"
         "desk": _desk, "eyes": lambda: _eyes(), "texts": lambda: _programs("htop", "vim", "less", "nano", "tmux"), "gnome": _gnome,
         "box": lambda: built.can("box"), "ship": lambda: built.can("ship"), "wsl": _wsl,
         "root": lambda: "root does it, by `sudo python3 kit/checks/accounts.py`, as it makes three accounts",
         "person": lambda: "a person does it, by `python kit/checks/root_by_hand.py`", "nothing": lambda: "", "git": lambda: _programs("git"), "history": _history}


# ---- one of them ----

def environment(folder, name, ports):
    """What a check has around it. Its `~` is in its own folder, and Git knows nobody. Python writes and reads UTF-8
    whatever it is that runs it, as from 3.15 on it does by itself."""
    env = {k: v for k, v in os.environ.items() if k.upper() in KEPT}
    home, tmp = os.path.join(folder, "home"), os.path.join(folder, "tmp")
    for each in (tmp, os.path.join(home, "AppData", "Local"), os.path.join(home, "AppData", "Roaming")) if system.WINDOWS else (tmp, home):
        os.makedirs(each)
    env.update(HOME=home, WEAVEROS_CHECK=name, WEAVEROS_MAY_END_WITH_ME="1", WEAVEROS_CHECK_PORTS=",".join(map(str, ports)), WEAVEROS_CHECK_PATIENCE="%g" % own.PATIENCE,
               PATH=env["PATH"] if not system.WINDOWS and os.path.dirname(sys.executable) in env["PATH"].split(os.pathsep) else os.path.dirname(sys.executable) + os.pathsep + env.get("PATH", ""), PYTHONDONTWRITEBYTECODE="1", PYTHONUTF8="1",
               GIT_CONFIG_COUNT="1", GIT_CONFIG_KEY_0="safe.directory", GIT_CONFIG_VALUE_0="*", GIT_TERMINAL_PROMPT="0")
    if system.WINDOWS:
        env.update(TEMP=tmp, TMP=tmp, USERPROFILE=home, LOCALAPPDATA=os.path.join(home, "AppData", "Local"), APPDATA=os.path.join(home, "AppData", "Roaming"),
                   HOMEDRIVE=os.path.splitdrive(home)[0], HOMEPATH=os.path.splitdrive(home)[1])
        # Microsoft's tools lend their helpers to every other build of the same account. What a check has begun is ended with it, and
        # took them away under somebody else's build ("Child node exited prematurely"). So each has its own, and lends none.
        env.update(MSBUILDDISABLENODEREUSE="1", _MSPDBSRV_ENDPOINT_="weaveros-%d-%s" % (os.getpid(), name))
    else:
        env.update(TMPDIR=tmp)
    return env


def words_of(log):
    """What a check said: how many held, each line that did not, what came late and what never did, and its last words where
    it did not come to its end."""
    with open(log, encoding="utf-8", errors="replace") as f:
        lines = f.read().splitlines()
    held, red, late, vain, at, whole = 0, [], [], [], None, False
    for line in lines:
        if line.startswith("held "):
            held, at = held + 1, None
        elif line.startswith("FAILED "):
            red.append(line[8:].strip())
            at = red
        elif line.startswith("late "):
            late.append(line[8:].strip())
            at = None
        elif line.startswith("vain "):
            vain.append(line[8:].strip())
            at = None
        elif re.fullmatch(r"\d+ of \d+ held", line):
            at, whole = None, True
        elif at and len(at[-1]) < 1500 and not line.startswith("-- "):
            at[-1] += "\n" + line  # what was seen has lines of its own
    return held, red, late, vain, "" if whole else ([line for line in lines[1:] if line.strip()] or ["it said nothing"])[-1]


def begin(job, run, log_name=None):
    """Run it, and say what came of it."""
    folder = os.path.join(run.folder, log_name or job.name)
    log = os.path.join(run.logs, (log_name or job.name) + ".txt")
    os.makedirs(folder)
    lease = own.Lease()
    env = environment(folder, job.name, lease.ports)
    args = [sys.executable, "-B", job.file] + ([job.part] if job.part else [])
    with open(log, "w", encoding="utf-8") as f:
        f.write("%s   in %s, ports %s to %s, at most %d s\n" % (" ".join(args), folder, lease.ports[0], lease.ports[-1], job.limit))
    began, why, left, shown = time.monotonic(), "", [], 0
    held = hold.start(args, env, log, own.REPO)
    try:
        code = None
        while code is None and not run.over:
            code = held.wait(0.2)
            if run.show:
                shown += _show(log, shown)
            if code is None and time.monotonic() - began > job.limit:
                why = "it was not done within %d s, and was ended" % job.limit
                break
    finally:
        seconds = time.monotonic() - began
        left = held.end() + hold.ended(folder)
        lease.end()
    if run.over:
        return None
    count, red, late, vain, fall = words_of(log)
    tried = count + len(red)
    if not why and code != 0 and fall:
        why = "it broke off (exit %s): %s" % (code if code < 1 << 31 else hex(code), fall)
    if not why and not tried:
        why = "it checked nothing"
    if why:
        red.append(why)
    with open(log, "a", encoding="utf-8") as f:
        f.write("".join("(it left this running, which was ended: %s)\n" % x[:300] for x in left) + ("(%s)\n" % why if why else "") + "(%.1f s, exit %s)\n" % (seconds, code))
    if red or run.keep:
        kept = folder
    else:
        kept = "" if away(folder) else folder
    return {"name": job.name, "state": "red" if red else "held", "held": count, "tried": tried, "red": red, "late": late, "vain": vain, "left": left, "seconds": round(seconds, 1), "log": log, "folder": kept}


def _show(log, since):
    """What it has said since then, and how much that is."""
    with open(log, "rb") as f:
        f.seek(since)
        more = f.read().rpartition(b"\n")
    more = more[0] + more[1]  # whole lines
    print(more.decode("utf-8", "replace").replace("\r\n", "\n"), end="", flush=True)
    return len(more)


def away(folder, seconds=5):
    """Delete it, though something may still hold a file of it for a moment, or have closed one to this account."""
    def closed(f, path, _):
        try:
            os.chmod(os.path.dirname(path), 0o700)
            os.chmod(path, 0o700)
            f(path)
        except OSError:
            pass
    end = time.monotonic() + seconds
    while os.path.exists(folder):
        shutil.rmtree(folder, onexc=closed) if sys.version_info >= (3, 12) else shutil.rmtree(folder, onerror=closed)
        if not os.path.exists(folder) or time.monotonic() > end:
            break
        time.sleep(0.2)
    return not os.path.exists(folder)


# ---- all of them ----

class Run:
    """One run: its folder among the temporary ones, its logs, and what is under way (`held`)."""

    def __init__(self, a, logs=LOGS):
        self.keep, self.rounds, self.show = a.keep, a.rounds, False
        self.over, self.broken, self.held, self.results, self.begun, self.threads = False, None, {}, [], {}, []
        sweep()
        self.folder = os.path.realpath(tempfile.mkdtemp(prefix="weaveros-test-"))
        self.alive = hold.Alive(os.path.join(self.folder, "alive"))
        os.makedirs(logs, exist_ok=True)
        for old in sorted(d for d in os.listdir(logs) if d[:2] == "20")[:-9]:
            away(os.path.join(logs, old), 0)
        self.logs = os.path.join(logs, time.strftime("%Y-%m-%d-%H%M%S-") + str(os.getpid()))
        os.makedirs(self.logs)

    def all(self, todo, at_once, say):
        """`at_once` side by side, the longest first. Where nobody said how many: two for every three processors, as most of
        them mostly wait; and while this PC has no room, no more than a few."""
        cores, busy, lock, todo = os.cpu_count() or 4, hold.Busy(), threading.Lock(), sorted(todo, key=lambda j: -j.seconds)
        most, few, heavy = at_once or max(4, cores * 2 // 3), at_once or max(2, cores // 4), max(1, cores // 8)

        def work():
            while True:
                with lock:
                    if self.over or not todo:
                        return
                    under_way, job = list(self.held.values()), None
                    if len(under_way) < few or busy.now() < 0.9 and hold.room() > 4:
                        job = next((j for j in todo if not j.heavy or sum(o.heavy for o in under_way) < heavy), None)
                    if job:
                        todo.remove(job)
                        n = self.begun[job.name] = self.begun.get(job.name, 0) + 1
                        self.held[id(job), n] = job
                if not job:
                    time.sleep(1)
                    continue
                try:
                    got = begin(job, self, "%s#%d" % (job.name, n) if self.rounds > 1 else None)
                finally:
                    self.held.pop((id(job), n))
                if got:
                    self.results.append(got)
                    say(got)

        def guarded():
            try:
                work()
            except BaseException as e:  # noqa: BLE001 - said by the one that waits, and nothing is passed over
                self.broken = e
                self.over = True
        for _ in range(min(most, len(todo))):
            self.threads.append(threading.Thread(target=guarded, daemon=True))
            self.threads[-1].start()
            time.sleep(0.15)  # so that each sees how busy those before it have made this PC
        while any(t.is_alive() for t in self.threads):
            time.sleep(0.1)
        if self.broken:
            raise self.broken

    def end(self):
        """Nothing of it runs any more, whatever happened; and what is not kept is gone."""
        self.over = True  # which each hears, and ends its own
        for t in self.threads:
            t.join(30)
        hold.ended(self.folder)
        self.alive.close()
        if self.keep or any(r["folder"] for r in self.results):
            with open(os.path.join(self.folder, "of"), "w", encoding="utf-8") as f:
                f.write(own.REPO)
            os.remove(os.path.join(self.folder, "alive"))
        else:
            away(self.folder)


def sweep():
    """What earlier runs left in the temporary folder: what this clone's last one kept for a look, and all of one that was
    ended at a blow, with whatever of it still runs."""
    top = os.path.realpath(tempfile.gettempdir())
    for d in os.listdir(top):
        folder = os.path.join(top, d)
        if not d.startswith("weaveros-test-") or not os.path.isdir(folder):
            continue
        alive, of = os.path.join(folder, "alive"), os.path.join(folder, "of")
        try:
            if os.path.exists(alive):
                its = hold.Alive(alive)
                its.close()
                if not its.mine:
                    continue  # that run goes on
                hold.ended(d)
            elif os.path.exists(of):
                with open(of, encoding="utf-8") as f:
                    if f.read() != own.REPO and time.time() - os.path.getmtime(of) < 86400:
                        continue  # another clone's, and somebody may still look at it
            elif time.time() - os.path.getmtime(folder) < 86400:
                continue  # it has only just been made
        except OSError:
            continue
        away(folder, 1)


# ---- what is said ----

def took(seconds):
    return "%d min %02d s" % divmod(round(seconds), 60) if seconds >= 60 else "%.0f s" % seconds


def short(words, most=230):
    """One line of what was red: its end is in the log."""
    one = " ".join(words.split())
    return one if len(one) <= most else one[:most] + " ..."


def report(said, rounds, tell):
    """The few lines that matter."""
    results = said["checks"]
    for state, word in (("red", "RED"), ("unsteady", "UNSTEADY")):
        for name in dict.fromkeys(r["name"] for r in results if r["state"] == state):
            its = [r for r in results if r["name"] == name]
            red = [r for r in its if r["state"] == state]
            how = "%d of %d times" % (len(red), len(its)) if rounds > 1 else "red beside the others, and held by itself" if state == "unsteady" else took(red[0]["seconds"]) + (", and red by itself too" if red[0].get("alone") else "")
            tell("%-9s %s   (%s)" % (word, name, how))
            seen = [w for r in red for w in r["red"]]
            for words in list(dict.fromkeys(short(w) for w in seen))[:6]:
                tell("            " + words)
            if len(seen) > 6:
                tell("            ... %d in all" % len(seen))
            tell("          its log: %s%s" % (red[0]["log"], "\n          its folder: " + red[0]["folder"] if red[0]["folder"] else ""))
    for why in dict.fromkeys(r["why"] for r in said["not_run"]):
        tell("not run   %s: %s" % (", ".join(r["name"] for r in said["not_run"] if r["why"] == why), why))
    late = [r["name"] for r in results if r["late"]]
    if late:
        tell("late      %d waits took longer than they do on a PC with nothing else to do, in %s; `late` in a log says which" % (sum(len(r["late"]) for r in results), ", ".join(dict.fromkeys(late))))
    vain = sorted({v for r in results if r["state"] == "held" for v in r["vain"]})
    if vain:
        tell("in vain   waited for, and never came, though all held: %s%s" % ("; ".join(vain[:4]), " and %d more" % (len(vain) - 4) if len(vain) > 4 else ""))
    good = sum(r["state"] == "held" for r in results)
    more = [(sum(r["state"] == s for r in results), s) for s in ("red", "unsteady")] + [(len(said["not_run"]), "not run")]
    tell("%d of %d held (%d things tried)%s, in %s" % (good, len(results), sum(r["tried"] for r in results), "".join(", %d %s" % x for x in more if x[0]), took(said["seconds"])))


def main(words=None):
    p = argparse.ArgumentParser(prog="weaveros.py test", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter, usage="weaveros.py test [--build] [--only <names>] [--again] [--list] ...")
    p.add_argument("--build", action="store_true", help="build first")
    p.add_argument("--only", action="append", default=[], metavar="<names>", help="these alone, with commas between them")
    p.add_argument("--again", action="store_true", help="what was red the last time")
    p.add_argument("--list", action="store_true", help="what there is, and what each is for")
    p.add_argument("--at-once", type=int, default=0, metavar="<n>", help="so many side by side")
    p.add_argument("--rounds", type=int, default=1, metavar="<n>", help="each so many times")
    p.add_argument("--lacks", metavar="<what>", help="this machine lacks these alone (%s): else what cannot be run is red" % ", ".join(NEEDS))
    p.add_argument("--keep", action="store_true", help="also the folders of what held stay, until the next run")
    p.add_argument("--show", action="store_true", help="all that each says, and not only what is red")
    p.add_argument("--json", action="store_true", help="what came of it as JSON, and nothing else on the standard output")
    p.add_argument("--checks", help=argparse.SUPPRESS)  # a folder of other checks, by which run_itself.py tries this
    a = p.parse_args(words)
    for s in (sys.stdout, sys.stderr):
        s.reconfigure(errors="replace")
    out = sys.stderr if a.json else sys.stdout
    tell = lambda line: print(line, file=out, flush=True)  # noqa: E731
    os.environ.update(built.where.needs().env())  # the build and the checks find what `make` finds: a CMake that was fetched, a GCC that is called g++-14
    logs = os.path.join(a.checks, "logs") if a.checks else LOGS
    last = os.path.join(logs, "last.json")

    all_ = todo = jobs([a.checks] if a.checks else None)
    try:
        if a.only:
            todo = chosen(all_, [w.strip() for o in a.only for w in o.split(",") if w.strip()])
        if a.again:
            with open(last, encoding="utf-8") as f:
                red = {r["name"] for r in json.load(f)["checks"] if r["state"] != "held"}
            todo = [j for j in todo if j.name in red]
            if not todo:
                tell("nothing was red the last time")
                return 0
        lacks = [w for w in (a.lacks or "").split(",") if w]
        if set(lacks) - set(NEEDS):
            raise SystemExit("weaveros test: --lacks takes %s" % ", ".join(NEEDS))
    except SystemExit as e:
        print(e, file=sys.stderr)
        return 2
    except (OSError, ValueError):
        print("weaveros test: there is no last time", file=sys.stderr)
        return 2
    if a.list:
        for check in dict.fromkeys(j.check for j in todo):
            its = [j for j in todo if j.check == check]
            about = re.sub("^%s: " % check, "", its[0].about)
            if a.only:  # one that is asked for: all that it says of itself
                tell("%s%s\n\n%s\n" % (check, "  (%s)" % ", ".join(j.part for j in its) if its[0].part else "", about))
            else:
                tell("%-14s %s" % (check, short(about.split("\n\n")[0], 130)))
        if not a.only:
            tell("\n`--list --only <name>` has all that one says of itself, and its parts.")
        return 0

    # ---- what can be tried, and on what ----
    asked, not_run = {}, []
    for j in todo:
        for need in j.needs:  # in their order: what is about the other system is not looked for on this one
            if need not in asked:
                asked[need] = NEEDS[need]()
            if asked[need]:
                not_run.append({"name": j.name, "why": asked[need], "lacks": need})
                break
    names = {r["name"] for r in not_run}
    todo = [j for j in todo if j.name not in names]
    if not todo:
        for r in not_run:
            tell("not run   %s: %s" % (r["name"], r["why"]))
        return 3
    kinds = [k for k in built.KINDS if any(k in ("main", *j.needs) for j in todo if "nothing" not in j.needs)]
    if a.build:
        wrong = built.make(kinds, lambda command: subprocess.run(command, stdout=out).returncode == 0)
        if wrong:
            tell("weaveros test: " + wrong)
            return 3
    wrong = [w for w in map(built.wrong, kinds) if w]
    if wrong:
        tell("weaveros test: nothing was tried, as it would say nothing of this source.")
        for w in wrong:
            tell("  " + w)
        tell("`python weaveros.py test --build` builds first; that is quick where there is little to do.")
        return 3
    commits, before = built.says(), built.identity(kinds)
    tell("%s; %s, Python %s" % (", ".join("%s %s" % x for x in commits.items()), system.name(), sys.version.split()[0]))

    # ---- and then try it ----
    for each in ("SIGTERM", "SIGBREAK"):  # as a machine ends a run, and Ctrl+Break
        if hasattr(signal, each):
            signal.signal(getattr(signal, each), signal.default_int_handler)
    began, run = time.monotonic(), Run(a, logs)
    run.show = a.show and len(todo) == 1 and a.rounds == 1  # as it comes
    live = out.isatty() and not a.show
    n, code = len(todo) * a.rounds, 0

    def progress(got):
        if a.show and not run.show:
            with open(got["log"], encoding="utf-8", errors="replace") as f:
                tell("---- %s ----\n%s" % (got["name"], f.read()))
        if got["state"] == "red" and not a.show:
            tell(("\r\x1b[K" if live else "") + "red: %s, after %s" % (got["name"], took(got["seconds"])))
        if live:
            print("\r\x1b[K%d of %d, %s " % (len(run.results), n, took(time.monotonic() - began)), end="", file=out, flush=True)
    try:
        run.all(todo * a.rounds, a.at_once, progress)
        red = [r for r in run.results if r["state"] == "red"]
        if a.rounds == 1 and len(run.results) > 1 and len(red) <= 6:
            for r in red:
                tell(("\r\x1b[K" if live else "") + "by itself: %s" % r["name"])
                alone = begin(next(j for j in todo if j.name == r["name"]), run, r["name"] + ".alone")
                if alone:
                    r["alone"] = alone["state"]
                    alone["folder"] and away(alone["folder"])  # that of the first is the one to look at
                    r["state"] = "unsteady" if alone["state"] == "held" else "red"
    except KeyboardInterrupt:
        tell("\nended, with all that was under way")
        code = 130
    finally:
        run.end()
    if live:
        print("\r\x1b[K", end="", file=out)
    if code == 0:
        states = {r["state"] for r in run.results}
        code = 1 if "red" in states else 4 if "unsteady" in states else 0
        strange = [r for r in not_run if a.lacks is not None and r["lacks"] not in (*lacks, "windows", "linux")]
        code = 1 if strange else code
        if built.identity(kinds) != before:
            tell("weaveros test: somebody built this checkout anew meanwhile, so this says nothing of either build.")
            code = 3
    said = {"exit": code, "of": commits, "system": system.name(), "seconds": round(time.monotonic() - began, 1), "logs": run.logs,
            "checks": sorted(run.results, key=lambda r: r["name"]), "not_run": not_run}
    for path in (os.path.join(run.logs, "result.json"), last):
        beside = "%s.%d" % (path, os.getpid())
        with open(beside, "w", encoding="utf-8") as f:
            json.dump(said, f, indent=1)
        own.until(lambda: _moved(beside, path), 1, 0.02)
    report(said, a.rounds, tell)
    if code == 1 and strange:
        tell("RED: --lacks does not name %s, for which something was not run" % ", ".join(sorted({r["lacks"] for r in strange})))
    if a.json:
        json.dump(said, sys.stdout, indent=1)
        print()
    return code


def _moved(beside, path):
    """Whether it is in the other's place. Windows refuses that while somebody reads that one."""
    try:
        os.replace(beside, path)
        return True
    except PermissionError:
        return False


def by_hand(file, words):
    """A check started by its own file: its parts by their names, else all of it, and all that it says."""
    its = [j for j in jobs([os.path.dirname(file)]) if j.file == file]
    if set(words) - {j.part for j in its}:
        print("%s takes no words%s; `python weaveros.py test --help` is for how it is run" % (os.path.basename(file), " but " + ", ".join(j.part for j in its) if its[0].part else ""), file=sys.stderr)
        return 2
    return main(["--show", "--only", ",".join(j.name for j in its if not words or j.part in words)])


if __name__ == "__main__":
    sys.exit(main())
