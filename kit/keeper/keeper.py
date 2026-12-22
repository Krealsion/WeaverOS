"""keeper: keeps the session up, starts it again when it ends, and writes down each time.

    python keeper.py install --home <session home> --from <built session folder>
    python keeper.py core    --home <session home> --from <built session folder>
    python keeper.py start   --home <session home>
    python keeper.py status  --home <session home>
    python keeper.py stop    --home <session home>
    python keeper.py run     --home <session home>        (what `start` runs, apart from you)

`install` copies the built session program (`living-session.exe` and what sits beside it) and this
keeper into the home. The first time it goes straight to `<home>/program/`; after that it waits in
`<home>/next/`, and the keeper puts it in place the next time the session starts. So to change the
session's program: build, `install`, then end the session by its desk (`guest.py ... shutdown`). `core` copies
the built core alone to where the running session can take it over (`guest.py ... hand-over`), and
says where; nothing runs it before the person has allowed it. A home is a folder of the session's
own: `install` refuses one that holds something else.

`start` runs the keeper from the home's own copy, apart from whoever started it (through WMI, so it
is no child of yours and outlives you), unless a keeper is already keeping that home. It needs
nothing more from anyone.

The keeper starts the session, waits for it to end, writes to `<home>/keeper.log` when it ended,
how long it was up, what it was running, and what brought it down, and starts it again. A session
that fails within 10 s is started again after a wait that grows to a minute; a new program that
cannot stay up three times running is set aside and the one before it put back. A piece that brings
the session down twice is left out by the session itself; when it goes down four times running and
nobody can say why, it is started with nothing in it (`--alone`). A session that is
already up when the keeper starts (the keeper itself was ended) is waited on, not started twice.

`stop` asks the keeper to start the session no more once it ends, and to end itself; it does not end
the session. `start` takes that back.

`<home>/session.args`, when it is there, gives the session more words, one a line (`--headless`,
say, for an agent's own Loom that shows no windows); read each time the session is started.
"""

import argparse
import ctypes
import ctypes.wintypes as wt
import datetime
import json
import msvcrt
import os
import shutil
import subprocess
import sys
import time

PROGRAM = "living-session.exe"
QUICK = 10.0  # seconds: a session that ends sooner than this did not get going
SOON = 90.0   # seconds: one that goes down sooner than this, again and again, has something in it that does it
DOWN_IN_A_ROW = 4
HERE = os.path.dirname(os.path.abspath(__file__))

kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
kernel32.OpenProcess.restype = wt.HANDLE
kernel32.OpenProcess.argtypes = [wt.DWORD, wt.BOOL, wt.DWORD]
kernel32.WaitForSingleObject.argtypes = [wt.HANDLE, wt.DWORD]
kernel32.GetExitCodeProcess.argtypes = [wt.HANDLE, ctypes.POINTER(wt.DWORD)]
kernel32.QueryFullProcessImageNameW.argtypes = [wt.HANDLE, wt.DWORD, wt.LPWSTR, ctypes.POINTER(wt.DWORD)]
kernel32.CloseHandle.argtypes = [wt.HANDLE]
SYNCHRONIZE, QUERY_LIMITED = 0x00100000, 0x1000
STILL_ACTIVE, INFINITE = 259, 0xFFFFFFFF

WHY_CODES = {
    0xC0000005: "an access violation",
    0xC0000409: "a fail-fast (a stack buffer overrun, or std::terminate)",
    0xC00000FD: "a stack overflow",
    0xC0000374: "a corrupted heap",
    0xC0000135: "a missing DLL",
    0xC0000142: "a DLL that failed to start",
    0x40010004: "being killed (debugger or task manager)",
    0xC000013A: "Ctrl+C",
    1: "its own failure (its log says what)",
}


def now():
    return datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")


def say(home, words):
    line = f"{now()} {words}\n"
    with open(os.path.join(home, "keeper.log"), "a", encoding="utf-8") as f:
        f.write(line)
    if sys.stdout:
        try:
            sys.stdout.write(line)
            sys.stdout.flush()
        except (OSError, ValueError):
            pass


def lasting(seconds):
    s = int(seconds)
    d, s = divmod(s, 86400)
    h, s = divmod(s, 3600)
    m, s = divmod(s, 60)
    return " ".join(f"{n}{u}" for n, u in ((d, "d"), (h, "h"), (m, "m"), (s, "s")) if n) or "0s"


def read_json(path):
    try:
        with open(path, encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError):
        return None


class Process:
    """A process by id, held open so that its id cannot be given to another while we wait."""

    def __init__(self, pid):
        self.pid = pid
        self.handle = kernel32.OpenProcess(SYNCHRONIZE | QUERY_LIMITED, False, pid)

    def image(self):
        if not self.handle:
            return ""
        size = wt.DWORD(1024)
        buf = ctypes.create_unicode_buffer(size.value)
        ok = kernel32.QueryFullProcessImageNameW(self.handle, 0, buf, ctypes.byref(size))
        return buf.value if ok else ""

    def alive(self):
        code = wt.DWORD()
        return bool(self.handle) and kernel32.GetExitCodeProcess(self.handle, ctypes.byref(code)) and \
            code.value == STILL_ACTIVE

    def wait(self):
        kernel32.WaitForSingleObject(self.handle, INFINITE)
        code = wt.DWORD()
        kernel32.GetExitCodeProcess(self.handle, ctypes.byref(code))
        kernel32.CloseHandle(self.handle)
        self.handle = None
        return code.value


def running_session(home):
    """The session already up at this home, if there is one: the pid in its door.json, still alive,
    and still the session program."""
    door = read_json(os.path.join(home, "door.json")) or {}
    try:
        pid = int(door.get("pid", 0))
    except ValueError:
        return None
    if pid <= 0:
        return None
    p = Process(pid)
    if p.alive() and os.path.basename(p.image()).lower() == PROGRAM:
        return p
    return None


def pieces_of(home):
    rows = (read_json(os.path.join(home, "pieces.json")) or {}).get("pieces", [])
    names = [f"{r.get('name', '?')} ({r.get('owner', '?')})" for r in rows if isinstance(r, dict)]
    return ", ".join(names) if names else "no pieces"


def log_since(home, offset):
    try:
        with open(os.path.join(home, "session.log"), "rb") as f:
            f.seek(offset)
            return f.read().decode("utf-8", "replace").splitlines()
    except OSError:
        return []


def log_size(home):
    try:
        return os.path.getsize(os.path.join(home, "session.log"))
    except OSError:
        return 0


def words_of(line):
    parts = line.split(" ", 2)  # date, time, words
    return parts[2] if len(parts) > 2 else line


def what_brought_it_down(code, lines):
    asked = [l for l in lines if "asked to end by" in l]
    trouble = [l for l in lines if " TROUBLE " in l]
    if code == 0:
        return words_of(asked[-1]) if asked else "it ended by itself, asked by nobody"
    why = WHY_CODES.get(code, "a cause its code does not name")
    words = f"code {code:#x}: {why}" if code > 255 else f"code {code}: {why}"
    if trouble:
        words += "; its last trouble: " + words_of(trouble[-1])
    elif code == 1:
        words = "code 1: it was killed (taskkill /F ends a program with 1), or failed naming no trouble"
        if lines:
            words += "; its last words: " + words_of(lines[-1])
    if not trouble and code != 1 and lines:
        words += "; its last words: " + words_of(lines[-1])
    return words


def move_folder(src, dst):
    """A folder to another name, tried for a while: what has just run may be held a moment longer."""
    for tries in range(20):
        try:
            os.replace(src, dst)
            return
        except OSError:
            if tries == 19:
                raise
            time.sleep(0.25)


def put_new_program_in_place(home):
    nxt, prog, prev = (os.path.join(home, n) for n in ("next", "program", "program.previous"))
    if not os.path.isfile(os.path.join(nxt, PROGRAM)):
        return False
    try:
        if os.path.isdir(prog):
            if os.path.isdir(prev):
                shutil.rmtree(prev)
            move_folder(prog, prev)
        try:
            move_folder(nxt, prog)
        except OSError:
            move_folder(prev, prog)  # the one before goes on
            raise
    except OSError as e:
        say(home, f"the new program could not be put in place, so the one before runs on; it is tried again at "
                  f"the next start: {e} (is something open in {prog}?)")
        return False
    built = datetime.datetime.fromtimestamp(os.path.getmtime(os.path.join(prog, PROGRAM)))
    say(home, f"a new session program is in place (built {built:%Y-%m-%d %H:%M:%S}); the one before "
              "it is in program.previous")
    return True


def put_previous_back(home):
    prog, prev, bad = (os.path.join(home, n) for n in ("program", "program.previous", "program.refused"))
    if not os.path.isfile(os.path.join(prev, PROGRAM)):
        return False
    if os.path.isdir(bad):
        shutil.rmtree(bad)
    os.replace(prog, bad)
    os.replace(prev, prog)
    say(home, "the new program could not stay up three times running; it is set aside in "
              "program.refused, and the one before it is back")
    return True


def session_args(home):
    """The words in <home>/session.args, one a line, blank lines and # remarks left out."""
    try:
        with open(os.path.join(home, "session.args"), encoding="utf-8") as f:
            return [l.strip() for l in f if l.strip() and not l.strip().startswith("#")]
    except OSError:
        return []


def pause(home, seconds):
    """Wait, but no longer once somebody asked the keeper to end."""
    end = time.monotonic() + seconds
    while time.monotonic() < end and not os.path.exists(os.path.join(home, "keeper.stop")):
        time.sleep(0.25)


def run(home):
    try:
        return keep(home)
    except Exception as e:  # nobody sees this program's window: what ends it is written down
        import traceback
        say(os.path.abspath(home), "the keeper ends, by a fault of its own: %s\n%s" % (e, traceback.format_exc()))
        raise


def keep(home):
    home = os.path.abspath(home)
    os.makedirs(home, exist_ok=True)
    # One keeper per home: the one holding keeper.lock.
    lock = open(os.path.join(home, "keeper.lock"), "a+")
    try:
        msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
    except OSError:
        print(f"keeper: another keeper is keeping {home}", file=sys.stderr)
        return 1
    with open(os.path.join(home, "keeper.json"), "w", encoding="utf-8") as f:
        json.dump({"pid": os.getpid(), "started": now(), "keeper": os.path.abspath(__file__)}, f, indent=2)
    say(home, f"the keeper starts (pid {os.getpid()}), keeping {home}")

    quick_in_a_row, fresh_program, down_in_a_row = 0, False, 0
    while True:
        if os.path.exists(os.path.join(home, "keeper.stop")):
            say(home, "keeper.stop is there, so the session is not started again; the keeper ends")
            return 0
        offset = log_size(home)
        session = running_session(home)
        if session:
            say(home, f"the session is already up (pid {session.pid}); waiting on it")
            began = time.time()
        else:
            if put_new_program_in_place(home):
                fresh_program, quick_in_a_row = True, 0
            exe = os.path.join(home, "program", PROGRAM)
            if not os.path.isfile(exe):
                say(home, f"there is no {exe}; `keeper.py install` puts one there. Looking again in a minute")
                pause(home, 60)
                continue
            out = open(os.path.join(home, "session.out"), "ab")
            alone = ["--alone"] if down_in_a_row >= DOWN_IN_A_ROW else []
            if alone:
                say(home, f"the session went down {down_in_a_row} times running, each time within a minute or so: "
                          "it is started with nothing in it. What was loaded is remembered: `reload` brings each back")
            proc = subprocess.Popen([exe, "--home", home] + session_args(home) + alone, cwd=home,
                                    stdin=subprocess.DEVNULL,
                                    stdout=out, stderr=subprocess.STDOUT,
                                    creationflags=subprocess.CREATE_NO_WINDOW)
            out.close()
            began = time.time()
            session = Process(proc.pid)
            say(home, f"the session is started (pid {proc.pid})")
        code = session.wait()
        up = time.time() - began
        lines = log_since(home, offset)
        say(home, f"the session (pid {session.pid}) ended after {lasting(up)}, running {pieces_of(home)}: "
                  f"{what_brought_it_down(code, lines)}")
        down_in_a_row = down_in_a_row + 1 if code != 0 and up < SOON else 0
        if up < QUICK and code != 0:  # asked to end is no failure, however soon
            quick_in_a_row += 1
            if fresh_program and quick_in_a_row >= 3 and put_previous_back(home):
                fresh_program, quick_in_a_row = False, 0
                continue
            wait = min(60, 2 ** quick_in_a_row)
            say(home, f"it did not get going ({quick_in_a_row} in a row); starting it again in {wait} s")
            pause(home, wait)
        else:
            quick_in_a_row, fresh_program = 0, False


def may_be_home(home):
    """Whether this folder may be a session's: not there, empty, or one already. `install` replaces
    folders in it, which is not to be done to somebody's documents."""
    return (not os.path.exists(home) or not os.listdir(home) or
            any(os.path.isfile(os.path.join(home, n)) for n in ("guests.json", "keeper.py")))


def keep_core(home, source):
    """The built core alone, kept where a running session can take it over: its path."""
    cores = os.path.join(home, "cores")
    os.makedirs(cores, exist_ok=True)
    kept = os.path.join(cores, "asked-%s.dll" % datetime.datetime.now().strftime("%Y%m%d-%H%M%S"))
    for old in sorted(n for n in os.listdir(cores) if n.startswith("asked-"))[:-2]:
        try:
            os.remove(os.path.join(cores, old))
        except OSError:
            pass
    shutil.copy2(os.path.join(source, "living-core.dll"), kept)
    return kept


def core(home, source):
    if not os.path.isfile(os.path.join(source, "living-core.dll")):
        print(f"keeper: there is no living-core.dll in {source}", file=sys.stderr)
        return 2
    print(keep_core(os.path.abspath(home), source))
    return 0


def install(home, source):
    home = os.path.abspath(home)
    if not may_be_home(home):
        print(f"keeper: {home} holds something, and is no session's home: name another folder", file=sys.stderr)
        return 1
    os.makedirs(home, exist_ok=True)
    if not os.path.isfile(os.path.join(source, PROGRAM)):
        print(f"keeper: there is no {PROGRAM} in {source}", file=sys.stderr)
        return 2
    first = not os.path.isfile(os.path.join(home, "program", PROGRAM))
    into = os.path.join(home, "program" if first else "next")
    if os.path.isdir(into):
        shutil.rmtree(into)
    os.makedirs(into)
    for name in os.listdir(source):
        if name.lower().endswith((".exe", ".dll")):
            shutil.copy2(os.path.join(source, name), into)
    shutil.copy2(os.path.abspath(__file__), os.path.join(home, "keeper.py"))
    print(f"installed into {into}" + ("" if first else
          "; it is put in place the next time the session starts"))
    return 0


def keeper_alive(home):
    k = read_json(os.path.join(home, "keeper.json")) or {}
    p = Process(int(k.get("pid", 0) or 0)) if k.get("pid") else None
    if p and p.alive() and "python" in os.path.basename(p.image()).lower():
        return k
    return None


def start(home):
    home = os.path.abspath(home)
    if os.path.exists(os.path.join(home, "keeper.stop")):
        os.remove(os.path.join(home, "keeper.stop"))
        print("keeper.stop is taken back")
    k = keeper_alive(home)
    if k:
        print(f"a keeper is already keeping {home} (pid {k['pid']}, since {k['started']})")
        return 0
    script = os.path.join(home, "keeper.py")
    if not os.path.isfile(script):
        print("keeper: install first, so the keeper runs from the home's own copy", file=sys.stderr)
        return 2
    exe = sys.executable
    quiet = os.path.join(os.path.dirname(exe), "pythonw.exe")
    if os.path.isfile(quiet):
        exe = quiet
    line = f'"{exe}" -B "{script}" run --home "{home}"'
    ps = ("$r = Invoke-CimMethod -ClassName Win32_Process -MethodName Create -Arguments "
          "@{CommandLine=$env:KEEPER_LINE; CurrentDirectory=$env:KEEPER_HOME}; "
          "'{0} {1}' -f $r.ReturnValue, $r.ProcessId")
    env = dict(os.environ, KEEPER_LINE=line, KEEPER_HOME=home)
    got = subprocess.run(["powershell", "-NoProfile", "-NonInteractive", "-Command", ps],
                         capture_output=True, text=True, env=env)
    parts = got.stdout.split()
    if got.returncode != 0 or len(parts) < 2 or parts[0] != "0":
        print(f"keeper: it could not be started apart: {got.stdout.strip()} {got.stderr.strip()}",
              file=sys.stderr)
        return 1
    print(f"the keeper is started apart (pid {parts[1]}); it writes to {os.path.join(home, 'keeper.log')}")
    return 0


def status(home):
    home = os.path.abspath(home)
    k = keeper_alive(home)
    print(f"keeper: pid {k['pid']}, since {k['started']}" if k else "keeper: not running")
    s = running_session(home)
    print(f"session: pid {s.pid}" if s else "session: not running")
    if os.path.exists(os.path.join(home, "keeper.stop")):
        print("keeper.stop is there: the session is not started again when it ends")
    try:
        with open(os.path.join(home, "keeper.log"), encoding="utf-8") as f:
            for line in f.readlines()[-5:]:
                print("  " + line.rstrip())
    except OSError:
        pass
    return 0


def stop(home):
    home = os.path.abspath(home)
    with open(os.path.join(home, "keeper.stop"), "w", encoding="utf-8") as f:
        f.write(f"asked {now()}\n")
    print("the keeper will not start the session again, and ends when the session ends")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("command", choices=["install", "core", "start", "status", "stop", "run"])
    ap.add_argument("--home", required=True)
    ap.add_argument("--from", dest="source", default="", help="the folder with the built program (install)")
    a = ap.parse_args()
    if a.command in ("install", "core"):
        if not a.source:
            ap.error("%s wants --from <built session folder>" % a.command)
        return {"install": install, "core": core}[a.command](a.home, a.source)
    return {"start": start, "status": status, "stop": stop, "run": run}[a.command](a.home)


if __name__ == "__main__":
    sys.exit(main())
