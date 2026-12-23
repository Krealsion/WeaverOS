"""wake: WeaverOS wakes an agent's Claude Code session for what is owed to it.

    python wake.py register              the SessionStart hook: this session's inbox, kept
    python wake.py turn start|end        the UserPromptSubmit and Stop hooks: busy, or asleep
    python wake.py link --as <who>       the MCP, on an agent's first call: <who> speaks from here
    python wake.py list                  who can be woken now (no tokens shown)
    python wake.py post --to <who> [--from <who>] <words>
                                         words owed to <who>: handed over or woken for, below
    python wake.py deliver --to <who>    send what waits for <who> once its gather is over
    python wake.py held                  pairs of agents whose wakes are held, and why
    python wake.py release <a> <b> deliver|drop
                                         let a held pair's wakes go, or drop them
    python wake.py review <a> <b>        the stronger model reads a held pair and advises both

Every Claude Code session gives its hooks and its shell the address of its own inbox (a named
pipe here) and a token for it. The SessionStart hook keeps them in `~/.weaveros/wake/sessions/
<pid>.json`, under the session's own Claude process: outside every repository and the session's
home, readable by this machine's user alone. The hook knows no
agent's name; the MCP does, from `as`, and links that name to the Claude process it runs under, so
a name finds its session.

What is owed goes the cheapest way, as every turn takes in the session's whole conversation:

- **Busy** (a turn under way: the UserPromptSubmit hook said so, the Stop hook not yet): it waits,
  and the Stop hook hands it over as the turn ends, so the session goes on with it in the same
  turn. No new turn, and nothing lands in the middle of one.
- **Asleep**: it is gathered for `GATHER` seconds, then everything waiting goes in one wake.
- No agent wakes itself. There is no spacing between wakes: waiting saves no usage, only spreads it.
- **Runaways are caught, not blocked**: when two agents have woken each other `RUNAWAY` times or
  more within `RUNAWAY_MINUTES`, both ways, their wakes for each other are held (kept, not dropped),
  both are asked what they are working on, and the pair is listed by `held` until `release` lets
  it go. With a `reviewer` fresh setup (fresh.py), a stronger model reads what passed between them
  and advises both; its last line may let the held wakes go.
"""

import argparse
import ctypes
import ctypes.wintypes as wt
import datetime
import json
import os
import re
import sys
import time

sys.dont_write_bytecode = True  # it runs from a checkout: nothing is left beside it

sys.path.insert(0, os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")))
import where  # noqa: E402

HOME = os.path.join(where.DATA, "wake")
SESSIONS = os.path.join(HOME, "sessions")
NAMES = os.path.join(HOME, "names")
SENT = os.path.join(HOME, "sent.json")
CLAUDE_NAMES = ("claude.exe", "claude")
GATHER = 20.0            # seconds an asleep session's first item waits for others
RUNAWAY = 8              # wakes between two agents, both ways, that make a runaway
RUNAWAY_MINUTES = 10.0
MOST_HANDOVERS = 3       # Stop-hook handovers in a row before a turn is let end


def now():
    return datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")


# ---- processes ---------------------------------------------------------------------------------

class PROCESSENTRY32W(ctypes.Structure):
    _fields_ = [("dwSize", wt.DWORD), ("cntUsage", wt.DWORD), ("th32ProcessID", wt.DWORD),
                ("th32DefaultHeapID", ctypes.c_void_p), ("th32ModuleID", wt.DWORD),
                ("cntThreads", wt.DWORD), ("th32ParentProcessID", wt.DWORD),
                ("pcPriClassBase", ctypes.c_long), ("dwFlags", wt.DWORD),
                ("szExeFile", ctypes.c_wchar * 260)]


def processes():
    """{pid: (parent pid, exe name)} of this machine, now."""
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.CreateToolhelp32Snapshot.restype = wt.HANDLE
    snap = k.CreateToolhelp32Snapshot(0x2, 0)
    out = {}
    e = PROCESSENTRY32W()
    e.dwSize = ctypes.sizeof(e)
    ok = k.Process32FirstW(snap, ctypes.byref(e))
    while ok:
        out[e.th32ProcessID] = (e.th32ParentProcessID, e.szExeFile.lower())
        ok = k.Process32NextW(snap, ctypes.byref(e))
    k.CloseHandle(snap)
    return out


def claude_above(pid=None):
    """The nearest Claude Code process above this one (the session it runs for), or None."""
    procs = processes()
    pid = pid or os.getpid()
    seen = set()
    while pid in procs and pid not in seen:
        seen.add(pid)
        parent, exe = procs[pid]
        if exe in CLAUDE_NAMES and pid != os.getpid():
            return pid
        pid = parent
    return None


def spoken_from():
    """The process whose session this one is part of: Claude Code's, or, where none is found above it (a
    shell between them can break the chain) and an inbox was handed down all the same, its own parent."""
    return claude_above() or (os.getppid() if os.environ.get("CLAUDE_CODE_MESSAGING_SOCKET") else None)


def alive(pid):
    return pid in processes()


# ---- what is kept ------------------------------------------------------------------------------

def _write(path, value):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    nxt = "%s.%d" % (path, os.getpid())
    with open(nxt, "w", encoding="utf-8") as f:
        json.dump(value, f, indent=1)
    os.replace(nxt, path)


def _read(path, default=None):
    try:
        with open(path, encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError):
        return default


def _ran(what):
    """A line in `ran.log`: that a register ran, and what it saw (never the token)."""
    os.makedirs(HOME, exist_ok=True)
    with open(os.path.join(HOME, "ran.log"), "a", encoding="utf-8") as f:
        f.write("%s %s\n" % (now(), what))


def register(stdin_text, by="hook"):
    """Keep this session's inbox under its Claude process: by the SessionStart hook, or by the
    MCP on an agent's first call (it is given the inbox too). Says nothing (a SessionStart hook's
    words go into the session)."""
    socket = os.environ.get("CLAUDE_CODE_MESSAGING_SOCKET")
    token = os.environ.get("CLAUDE_CODE_MESSAGING_TOKEN")
    pid = spoken_from()
    try:
        hook = json.loads(stdin_text or "{}")
    except ValueError:
        hook = {}
    _ran("%s: claude process %s, inbox %s, token %s, source %s" % (
        by, pid, "seen" if socket else "NOT SEEN", "seen" if token else "NOT SEEN",
        hook.get("source", "-")))
    if not socket or not token or not pid:
        return 0
    _write(os.path.join(SESSIONS, "%d.json" % pid), {
        "pid": pid, "session_id": hook.get("session_id") or
        os.environ.get("CLAUDE_CODE_SESSION_ID", ""), "cwd": hook.get("cwd") or os.getcwd(),
        "source": hook.get("source", by), "socket": socket, "token": token, "since": now()})
    for folder in (SESSIONS, os.path.join(HOME, "turns")):  # sessions that have ended
        for f in os.listdir(folder) if os.path.isdir(folder) else []:
            if f.endswith(".json") and f[:-5].isdigit() and not alive(int(f[:-5])):
                try:
                    os.remove(os.path.join(folder, f))
                except OSError:
                    pass
    return 0


def link(who):
    """<who> speaks from the Claude process above this one (the MCP's, on its first call)."""
    pid = spoken_from()
    if not pid:
        return "no Claude Code session above this process"
    _write(os.path.join(NAMES, "%s.json" % who), {"name": who, "pid": pid, "since": now()})
    register("", by="mcp for " + who)
    return "%s speaks from the session of Claude process %d" % (who, pid)


def session_of(who):
    """(the kept session of <who>, or None, and why not)."""
    named = _read(os.path.join(NAMES, "%s.json" % who))
    if not named:
        return None, "%s has not spoken through the MCP since wakes began" % who
    pid = named["pid"]
    if not alive(pid):
        return None, "%s's session (Claude process %d) has ended" % (who, pid)
    s = _read(os.path.join(SESSIONS, "%d.json" % pid))
    if not s:
        return None, ("%s's session began before its hook was there: it can be woken once it "
                      "starts again" % who)
    return s, ""


def listing():
    out = []
    for f in sorted(os.listdir(NAMES)) if os.path.isdir(NAMES) else []:
        if not f.endswith(".json"):
            continue
        who = f[:-5]
        s, why = session_of(who)
        out.append("%-10s %s" % (who, "can be woken (Claude process %d, since %s, in %s)" % (
            s["pid"], s["since"], s["cwd"]) if s else why))
    return "\n".join(out) or "nobody yet: an agent is known once its MCP has spoken for it"


# ---- busy or asleep ---------------------------------------------------------------------------

def _turn_path(pid):
    return os.path.join(HOME, "turns", "%d.json" % pid)


BUSY_HOURS = 4.0  # a turn marked busy longer than this is taken as one whose Stop hook never ran


def busy(pid):
    """Whether the session of Claude process `pid` is in a turn. A session whose hooks never said
    is taken as asleep, and so is one marked busy for over BUSY_HOURS (a crash mid-turn, hooks
    that stopped), so nothing waits on a handover that never comes."""
    t = _read(_turn_path(pid), {}) or {}
    if not t.get("busy"):
        return False
    try:
        since = datetime.datetime.strptime(t.get("since", ""), "%Y-%m-%d %H:%M:%S")
    except ValueError:
        return False
    return (datetime.datetime.now() - since).total_seconds() < BUSY_HOURS * 3600


def names_of(pid):
    """The agents who speak from Claude process `pid`."""
    out = []
    for f in sorted(os.listdir(NAMES)) if os.path.isdir(NAMES) else []:
        if f.endswith(".json") and (_read(os.path.join(NAMES, f), {}) or {}).get("pid") == pid:
            out.append(f[:-5])
    return out


def turn(which, stdin_text=""):
    """The turn hooks. `start` marks the session busy. `end` marks it asleep, unless something is
    waiting for an agent who speaks from it: then that is handed over, and the turn goes on (the
    hook's words, a JSON `decision: block`, are what the session reads next). What it prints is
    the hook's whole answer."""
    pid = claude_above()
    if not pid:
        return ""
    path = _turn_path(pid)
    t = _read(path, {}) or {}
    if which == "start":
        _write(path, {"busy": True, "since": now(), "handovers": 0})
        return ""
    try:
        hook = json.loads(stdin_text or "{}")
    except ValueError:
        hook = {}
    handovers = int(t.get("handovers", 0)) if hook.get("stop_hook_active") else 0
    items = []
    if handovers < MOST_HANDOVERS:
        for who in names_of(pid):
            items += [(who, i) for i in _take_pending(who)]
    if not items:
        _write(path, {"busy": False, "since": now(), "handovers": 0})
        return ""
    _write(path, {"busy": True, "since": now(), "handovers": handovers + 1})
    text = "\n".join(_message(who, [i for w, i in items if w == who])
                     for who in dict.fromkeys(w for w, _ in items))
    _history([(i["from"], who) for who, i in items])
    return json.dumps({"decision": "block", "reason": text})


# ---- what waits ---------------------------------------------------------------------------------

def _plain(who):
    """An agent's name as it may be a file's: letters, digits, - and _, and nothing that leads elsewhere."""
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,64}", str(who)):
        raise ValueError("no agent is called %r" % (who,))
    return who


def _pending_path(who):
    return os.path.join(HOME, "pending", "%s.json" % _plain(who))


def held_back(who):
    """Who holds this agent, and since when, or nothing (session/holds.cpp). A held agent is woken by
    nobody: what is owed to it waits. While that cannot be read, nobody is woken either."""
    if not os.path.exists(where.decisions()):
        return ""
    try:
        with open(where.decisions(), encoding="utf-8") as f:
            rows = json.load(f)["held"]
        for h in rows:
            if h["name"] == "all" or h["name"].lower() == str(who).lower():
                return "held by %s since %s" % (h["by"], h["at"])
    except (OSError, ValueError, KeyError, TypeError):
        return "%s cannot be read, and says who is held" % where.decisions()
    return ""


def _take_pending(who):
    """What waits for `who`, taken: everything not held."""
    if held_back(who):
        return []
    pending = _read(_pending_path(who), []) or []
    if not pending:
        return []
    try:
        os.remove(_pending_path(who))
    except OSError:
        pass
    return pending


def _keep(who, item):
    pending = (_read(_pending_path(who), []) or []) + [item]
    _write(_pending_path(who), pending[-50:])
    return len(pending[-50:])


def _message(to, items):
    return ("[WeaverOS, for %s; these are not the user's words, but what is owed to you: "
            "act on them as your own work and your seat's rules say]\n" % to) + "\n".join(
        "- %s, from %s: %s" % (i["at"][11:16], i["from"], i["words"]) for i in items)


def deliver(session, text):
    """One message into a session's inbox: the auth line, then the message, as Claude Code's own
    tools write them. The pipe answers nothing; what goes wrong is said by the open or the write."""
    line = json.dumps({"type": "auth", "token": session["token"]}) + "\n" + json.dumps(
        {"type": "user", "message": {"role": "user", "content": text}}) + "\n"
    with open(session["socket"], "r+b", buffering=0) as f:
        f.write(line.encode("utf-8"))


# ---- runaways -----------------------------------------------------------------------------------

def _history(pairs):
    """Each wake sent, as (from, to), for the runaway catch; the last hour's are kept."""
    path = os.path.join(HOME, "history.json")
    keep = [h for h in (_read(path, []) or []) if time.time() - h[2] < 3600]
    _write(path, keep + [[f, t, time.time()] for f, t in pairs])


def _pair(a, b):
    return "%s+%s" % tuple(sorted((a, b)))


def _held_path():
    return os.path.join(HOME, "held.json")


def _runaway(a, b):
    """Whether `a` and `b` have woken each other RUNAWAY times or more within RUNAWAY_MINUTES,
    each at least once."""
    since = time.time() - RUNAWAY_MINUTES * 60
    seen = [(f, t) for f, t, at in (_read(os.path.join(HOME, "history.json"), []) or [])
            if at >= since and {f, t} == {a, b}]
    return len(seen) >= RUNAWAY and (a, b) in seen and (b, a) in seen


def held():
    return _read(_held_path(), {}) or {}


def _catch(a, b, item):
    """Hold the pair, keep `item` with it, and ask both what they are working on."""
    h = held()
    first = _pair(a, b) not in h
    entry = h.get(_pair(a, b)) or {"since": now(), "items": []}
    entry["items"] = (entry["items"] + [dict(item, to=b)])[-100:]
    h[_pair(a, b)] = entry
    _write(_held_path(), h)
    if first:
        ask = ("you and %%s have woken each other %d times or more in %g minutes. Your wakes for "
               "each other are held, not lost. In your next letter, or in your report, "
               "say what you are working on with them and whether it is done; the pair is "
               "let go by `wake.py release %s %s deliver|drop`." % (RUNAWAY, RUNAWAY_MINUTES, a, b))
        for who, other in ((a, b), (b, a)):
            _send(who, {"from": "WeaverOS", "words": ask % other, "at": now()}, now_=True)
        if _fresh_setup("reviewer"):
            spawn_reviewer(a, b)
    return "held: %s and %s woke each other %d times or more in %g minutes; kept with the pair " \
           "(`wake.py held`)" % (a, b, RUNAWAY, RUNAWAY_MINUTES)


def spawn_reviewer(a, b):
    """The reviewer, in a process of its own (it takes minutes). Replaced in the cases."""
    _start_apart("review %s %s" % (a, b))


def review(a, b):
    """The stronger model reads what passed between a held pair and advises both; its last line
    says whether to let the held wakes go (deliver or drop) or keep holding them."""
    entry = held().get(_pair(a, b))
    if not entry:
        return "%s and %s are not held" % (a, b)
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import fresh
    fresh.HOME = HOME
    advice = _fresh_review(a, b, entry["items"])
    if not advice:
        return "no reviewer answered; the pair stays held"
    h = held()
    if _pair(a, b) in h:
        h[_pair(a, b)]["review"] = {"at": now(), "advice": advice}
        _write(_held_path(), h)
    for who in (a, b):
        _send(who, {"from": "the reviewer", "words": advice, "at": now()})
    last = advice.strip().splitlines()[-1].upper() if advice.strip() else ""
    if "RELEASE: DELIVER" in last:
        return "reviewed: " + release(a, b, "deliver")
    if "RELEASE: DROP" in last:
        return "reviewed: " + release(a, b, "drop")
    return "reviewed: the pair stays held"


def _fresh_review(a, b, items):
    import fresh
    return fresh.review(a, b, items)


def release(a, b, how):
    """Let a held pair go: its kept wakes delivered (`deliver`) or dropped (`drop`)."""
    h = held()
    entry = h.pop(_pair(a, b), None)
    if entry is None:
        return "%s and %s are not held" % (a, b)
    _write(_held_path(), h)
    path = os.path.join(HOME, "history.json")
    _write(path, [x for x in (_read(path, []) or []) if {x[0], x[1]} != {a, b}])
    if how == "drop":
        return "dropped %d held wake(s) between %s and %s" % (len(entry["items"]), a, b)
    said = [_send(i["to"], {k: v for k, v in i.items() if k != "to"}) for i in entry["items"]]
    return "let go: %d wake(s) between %s and %s\n%s" % (len(said), a, b, "\n".join(said))


# ---- waking -------------------------------------------------------------------------------------

def spawn_deliverer(who):
    """A process of its own that sends what waits for `who` once the gather is over; one at a time
    per agent (the due file says when). Started apart through WMI, as the keeper is, so no job of
    its starter's (a weave's, the desktop app's) takes it down with it. Replaced in the cases."""
    _start_apart("deliver --to %s" % who)


def _start_apart(args):
    """`wake.py <args>` in a process started through WMI: in no job, ending with nobody."""
    import subprocess
    exe = sys.executable
    quiet = os.path.join(os.path.dirname(exe), "pythonw.exe")
    # Started by Windows, it has none of this process's environment: it is told where to look.
    line = '"%s" -I "%s" --data "%s" %s' % (quiet if os.path.isfile(quiet) else exe,
                                            os.path.abspath(__file__), os.path.dirname(HOME), args)
    ps = ("$r = Invoke-CimMethod -ClassName Win32_Process -MethodName Create -Arguments "
          "@{CommandLine=$env:WAKE_LINE}; '{0} {1}' -f $r.ReturnValue, $r.ProcessId")
    got = subprocess.run(["powershell", "-NoProfile", "-NonInteractive", "-Command", ps],
                         capture_output=True, text=True, env=dict(os.environ, WAKE_LINE=line),
                         creationflags=0x08000000 if os.name == "nt" else 0)
    _ran("started apart, %s: %s" % (args, (got.stdout or got.stderr).strip()))


def _due_path(who):
    return os.path.join(HOME, "pending", "%s.due" % _plain(who))


def _fresh_setup(who):
    """`who`'s fresh setup (fresh.py), or None: then its own session is woken."""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import fresh
    fresh.HOME = HOME
    return fresh.setup_of(who)


def _fresh_ready(who):
    """(whether a fresh session can start for `who` now, and why not): claude.exe there and
    signed in. Until it can, the agent's own session is woken, as without a fresh setup."""
    import fresh
    fresh.HOME = HOME
    said, ok = fresh.check(who)
    return ok, said


def _fresh_run(who, text):
    import fresh
    fresh.HOME = HOME
    return fresh.run(who, text)


def _fresh_path(who):
    return os.path.join(HOME, "fresh", "%s.json" % who)


def fresh_running(who):
    """Whether a fresh session for `who` is under way (its deliverer is alive)."""
    f = _read(_fresh_path(who), {}) or {}
    return bool(f.get("pid")) and alive(int(f["pid"]))


MOST_FRESH_IN_A_ROW = 3  # fresh sessions one deliverer starts for what came in while one ran


def _wake_fresh(who):
    """Fresh sessions for what waits for `who`: one, and again for what came in while it ran."""
    _write(_fresh_path(who), {"pid": os.getpid(), "since": now()})
    said = "nothing waits for %s" % who
    try:
        for _ in range(MOST_FRESH_IN_A_ROW):
            items = _take_pending(who)
            if not items:
                break
            _history([(i["from"], who) for i in items])
            said = _fresh_run(who, _message(who, items))
            _ran(said)
            if "exit 0;" not in said:  # it did not start, or failed: nothing is lost
                for i in items:
                    _keep(who, i)
                break
    finally:
        try:
            os.remove(_fresh_path(who))
        except OSError:
            pass
    return said


def deliver_due(who, wait=True):
    """The deliverer: wait out the gather, then wake `who` with everything waiting, unless its
    session went busy meanwhile (its Stop hook hands it over then). An agent with a fresh setup
    is woken in a fresh session instead of its own, unless its own is in a turn."""
    due = _read(_due_path(who), 0) or 0
    if wait and due > time.time():
        time.sleep(due - time.time())
    try:
        os.remove(_due_path(who))
    except OSError:
        pass
    if held_back(who):
        return "kept for %s: it is %s" % (who, held_back(who))
    session, why = session_of(who)
    if _fresh_setup(who):
        if session and busy(session["pid"]):
            return "kept for %s: its session is in a turn, and its Stop hook hands it over" % who
        if fresh_running(who):
            return "kept for %s: a fresh session of its is under way and takes it next" % who
        ready, why_not = _fresh_ready(who)
        if ready:
            return _wake_fresh(who)
        _ran("fresh wake of %s not possible (%s): its own session is woken instead"
             % (who, why_not))
    if not session:
        return "kept for %s: %s" % (who, why)
    if busy(session["pid"]):
        return "kept for %s: its session is in a turn, and its Stop hook hands it over" % who
    items = _take_pending(who)
    if not items:
        return "nothing waits for %s" % who
    try:
        deliver(session, _message(who, items))
    except OSError as e:
        for i in items:
            _keep(who, i)
        return "kept for %s: its inbox did not take it (%s)" % (who, e)
    _history([(i["from"], who) for i in items])
    return "woke %s with %d item(s)" % (who, len(items))


def _send(to, item, now_=False):
    n = _keep(to, item)
    if held_back(to):
        return "kept for %s (%d waiting): it is %s" % (to, n, held_back(to))
    session, why = session_of(to)
    fresh = _fresh_setup(to)
    if not session and not fresh:
        return "kept for %s (%d waiting): %s" % (to, n, why)
    if session and busy(session["pid"]):
        return "kept for %s (%d waiting): handed over as its turn ends" % (to, n)
    if fresh and fresh_running(to):
        return "kept for %s (%d waiting): the fresh session under way takes it next" % (to, n)
    if now_ and not fresh:  # a fresh session takes minutes: never in the poster's own process
        return deliver_due(to, wait=False)
    if (_read(_due_path(to), 0) or 0) > time.time():
        return "kept for %s (%d waiting): goes with the wake due in %.0f s" % (
            to, n, _read(_due_path(to), 0) - time.time())
    _write(_due_path(to), time.time() + GATHER)
    spawn_deliverer(to)
    return "kept for %s (%d waiting): woken in %.0f s, with whatever else comes" % (to, n, GATHER)


def post(to, words, sender="", every=None, force=False):
    """Owe <words> to <to>, from <sender>: handed over at its turn's end, woken for after the
    gather, or held with a runaway pair. What happened, in words. `every` is not used: there is no
    spacing. `force` wakes an asleep session now, with no gather."""
    if sender and sender == to:
        return "no wake: %s does not wake itself" % to
    item = {"from": sender or "WeaverOS", "words": words, "at": now()}
    if sender and (_pair(sender, to) in held() or _runaway(sender, to)):
        return _catch(sender, to, item)
    return _send(to, item, now_=force)


def main(argv=None):
    a = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    a.add_argument("--data", default="", help="WeaverOS's own folder, for a process Windows starts")
    sub = a.add_subparsers(dest="verb", required=True)
    sub.add_parser("register")
    tu = sub.add_parser("turn")
    tu.add_argument("which", choices=["start", "end"])
    ln = sub.add_parser("link")
    ln.add_argument("--as", dest="who", required=True)
    sub.add_parser("list")
    po = sub.add_parser("post")
    po.add_argument("--to", required=True)
    po.add_argument("--from", dest="sender", default="")
    po.add_argument("--now", action="store_true", help="wake an asleep session now, no gather")
    po.add_argument("words", nargs="+")
    de = sub.add_parser("deliver")
    de.add_argument("--to", required=True)
    sub.add_parser("held")
    rv = sub.add_parser("review")
    rv.add_argument("a")
    rv.add_argument("b")
    re_ = sub.add_parser("release")
    re_.add_argument("a")
    re_.add_argument("b")
    re_.add_argument("how", choices=["deliver", "drop"])
    args = a.parse_args(argv)
    if args.data:
        global HOME, SESSIONS, NAMES, SENT
        os.environ["WEAVEROS_DATA"] = where.DATA = args.data  # for what it starts, too
        HOME = os.path.join(args.data, "wake")
        SESSIONS, NAMES, SENT = (os.path.join(HOME, n) for n in ("sessions", "names", "sent.json"))
    if args.verb in ("register", "turn"):
        try:  # a hook that fails says nothing into the session, and holds nothing up
            if args.verb == "register":
                return register(sys.stdin.read())
            said = turn(args.which, sys.stdin.read() if args.which == "end" else "")
            if said:
                print(said)
        except Exception as e:
            _ran("turn %s failed: %r" % (args.verb, e))
        return 0
    if args.verb == "link":
        print(link(args.who))
    elif args.verb == "list":
        print(listing())
    elif args.verb == "deliver":
        print(deliver_due(args.to))
    elif args.verb == "held":
        h = held()
        print("\n".join("%s: held since %s, %d wake(s) kept" % (k, v["since"], len(v["items"]))
                        for k, v in h.items()) or "no pair is held")
    elif args.verb == "review":
        print(review(args.a, args.b))
    elif args.verb == "release":
        print(release(args.a, args.b, args.how))
    else:
        print(post(args.to, " ".join(args.words), args.sender, force=args.now))
    return 0


if __name__ == "__main__":
    sys.exit(main())
