"""lock: the one lock over the shared session: merge, shared build and load into the session together.

    python lock.py take    --as <you> [--why "<what you are doing>"] [--take-over]
                           [--minutes N] [--while-connected]
    python lock.py release --as <you>
    python lock.py show

The lock is `lock.json` in the session's home (`--home`, or the one `kit/where.py` says). It says
who holds it, since when and why. `take` waits for nobody: it takes the lock or says who has it and exits 1. A lock held longer than `--stale`
minutes (default 30) is stale; `--take-over` takes a stale one, and writes in `lock.log` whose it
was. Every take, release and take-over is written in `lock.log`.

While the session is up, the lock is the session's (`living.lock`, session/turns.cpp): `take`,
`release` and `show` ask it, as the guest `--as` names, so who holds the lock is told by the
session, and only its holder can give it back. It frees itself when its time runs out
(`--minutes`, default 20, at most 120; taking it again while you hold it starts the time again),
and, taken `--while-connected`, when no connection of its holder's has been seen for 15 s. It keeps
`lock.json` and `lock.log` in the words below. While the session is down (or does not know the
lock, or you), this works on the file alone, as it always did.

Exit codes: 0 done, 1 someone else holds it (or you do not, for release), 2 the command line.
"""

import argparse
import datetime
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import where  # noqa: E402

DEFAULT_HOME = where.HOME
ROLE = "living.lock"


def ask_session(home, who, shape, fields):
    """The session's answer to a lock ask, as {ok, who, ..., words}; None when it cannot be asked
    (no door, not let in, or a core from before the lock was the session's)."""
    own = where.pass_of(who, home)
    try:
        if own:
            raise LookupError
        with open(os.path.join(home, "door.json"), encoding="utf-8") as f:
            endpoint = json.load(f)["listen"]
        with open(os.path.join(home, "guests.json"), encoding="utf-8") as f:
            # `show` names no one: any guest may look, so the first is as good as another.
            who, credential = next((g["name"], g["credential"]) for g in json.load(f)["guests"]
                                   if g.get("credential") and (not who or who.lower() == str(g.get("name")).lower()))
    except LookupError:  # KeyError is one too
        if not own:
            return None
        endpoint, credential, who = own["listen"], own["credential"], own["name"]
    except (OSError, ValueError, StopIteration):
        return None
    where.use_loom_client()
    try:
        c = where.connection(endpoint, credential, who + "+compat", 2.5, home, own)
    except where.NotItsDoor as e:
        if not e.down:
            print("lock: %s" % e, file=sys.stderr)
        return None
    except Exception:
        return None
    try:
        a = c.call(shape, fields, role=ROLE, timeout=10)
        return dict(a.fields)
    except Exception:
        return None
    finally:
        c.close()
FORMAT = "%Y-%m-%d %H:%M:%S"


def now():
    return datetime.datetime.now()


def lock_path(home):
    return os.path.join(home, "lock.json")


def write_down(home, words):
    with open(os.path.join(home, "lock.log"), "a", encoding="utf-8") as f:
        f.write(f"{now():{FORMAT}} {words}\n")


def held(home):
    try:
        with open(lock_path(home), encoding="utf-8") as f:
            return json.load(f)
    except FileNotFoundError:
        return None
    except (OSError, ValueError):
        return {"who": "?", "since": "?", "why": "lock.json cannot be read"}


def age_minutes(lock):
    try:
        return (now() - datetime.datetime.strptime(lock["since"], FORMAT)).total_seconds() / 60
    except (KeyError, ValueError, TypeError):
        return float("inf")


def describe(lock):
    return f"{lock.get('who')} since {lock.get('since')} ({age_minutes(lock):.0f} min): {lock.get('why') or 'no why given'}"


def take(home, who, why, take_over, stale, minutes=0, while_connected=False):
    a = ask_session(home, who, "living.lock.Take", {"why": why, "minutes": int(minutes),
                                                    "while_connected": while_connected,
                                                    "take_over": take_over, "tag": 0})
    if a is not None:
        print(a["words"])
        return 0 if a["ok"] else 1
    mine = {"who": who, "since": f"{now():{FORMAT}}", "why": why, "pid": os.getpid()}
    try:
        # Created only if absent, so two takers at once cannot both have it.
        fd = os.open(lock_path(home), os.O_WRONLY | os.O_CREAT | os.O_EXCL)
    except FileExistsError:
        lock = held(home) or {}
        if str(lock.get("who")).lower() == who.lower():
            print(f"you hold it already: {describe(lock)}")
            return 0
        if not take_over or age_minutes(lock) < stale:
            stale_words = " It is stale; --take-over takes it." if age_minutes(lock) >= stale else ""
            print(f"lock: held by {describe(lock)}.{stale_words}")
            return 1
        tmp = lock_path(home) + f".{os.getpid()}"
        with open(tmp, "w", encoding="utf-8") as f:
            json.dump(mine, f, indent=2)
        os.replace(tmp, lock_path(home))
        write_down(home, f"{who} took over the stale lock of {describe(lock)}; now: {why}")
        print(f"taken over from {lock.get('who')}")
        return 0
    with os.fdopen(fd, "w", encoding="utf-8") as f:
        json.dump(mine, f, indent=2)
    write_down(home, f"{who} took it: {why}")
    print(f"taken: {who}, {why}")
    return 0


def release(home, who):
    a = ask_session(home, who, "living.lock.Give", {"tag": 0})
    if a is not None:
        print(a["words"])
        return 0 if a["ok"] else 1
    lock = held(home)
    if not lock:
        print("lock: nobody holds it")
        return 1
    if str(lock.get("who")).lower() != who.lower():
        print(f"lock: it is not yours; it is held by {describe(lock)}")
        return 1
    os.remove(lock_path(home))
    write_down(home, f"{who} gave it back after {age_minutes(lock):.0f} min")
    print("given back")
    return 0


def show(home, who=None):
    a = ask_session(home, who, "living.lock.Look", {"tag": 0})
    if a is not None:
        print(a["words"])
        return 0
    lock = held(home)
    print(f"held by {describe(lock)}" if lock else "free")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("command", choices=["take", "release", "show"])
    ap.add_argument("--as", dest="who")
    ap.add_argument("--why", default="")
    ap.add_argument("--take-over", action="store_true")
    ap.add_argument("--stale", type=float, default=30)
    ap.add_argument("--minutes", type=float, default=0, help="how long it lasts (20, at most 120)")
    ap.add_argument("--while-connected", action="store_true",
                    help="free it too once no connection of yours has been seen for 15 s")
    ap.add_argument("--home", default=DEFAULT_HOME)
    a = ap.parse_args()
    if a.command in ("take", "release") and not a.who:
        ap.error(f"{a.command} needs --as <you>")
    a.who = a.who and where.as_written(a.who, a.home)
    if where.pass_of(a.who, a.home):
        # The session is another account's, and so is the file that holds while it is down: one of this
        # account's own would say that the lock is had when it is not.
        shape, fields = {"take": ("living.lock.Take", {"why": a.why, "minutes": int(a.minutes), "while_connected": a.while_connected,
                                                       "take_over": a.take_over, "tag": 0}),
                         "release": ("living.lock.Give", {"tag": 0}), "show": ("living.lock.Look", {"tag": 0})}[a.command]
        said = ask_session(a.home, a.who, shape, fields)
        print(said["words"] if said else "lock: the session does not answer, so nothing is known of it and nothing was taken")
        return 0 if said and (said["ok"] or a.command == "show") else 1
    os.makedirs(a.home, exist_ok=True)
    if a.command == "take":
        return take(a.home, a.who, a.why, a.take_over, a.stale, a.minutes, a.while_connected)
    if a.command == "release":
        return release(a.home, a.who)
    return show(a.home, a.who)


if __name__ == "__main__":
    sys.exit(main())
