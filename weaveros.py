"""weaveros: set WeaverOS up on this machine, and start and stop its session.

    python weaveros.py install             fetch Loom and Zengine, build the session, put it in place
    python weaveros.py start | stop | status
    python weaveros.py add <name>          let a guest in: a person or an agent, by a name
    python weaveros.py update --as <name>  build again, and put the new core into the running session; a
                                           terminal that is open goes on, and says that a newer one is built

`install` takes Loom and Zengine from where `weaveros.json` says, builds in `build/`, and copies the
program to the session's home. That is `%USERPROFILE%\\.weaveros\\session` (`--home`, or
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
import re
import shutil
import socket
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(HERE, "kit"))

import where  # noqa: E402

KEEPER = os.path.join(HERE, "kit", "keeper", "keeper.py")
GUEST = os.path.join(HERE, "kit", "guest", "guest.py")
LOCK = os.path.join(HERE, "kit", "lock.py")


def python(script, *args, quiet=False):
    r = subprocess.run([sys.executable, "-B", script, *args], capture_output=quiet, text=True)
    return r.returncode, (r.stdout + r.stderr).strip() if quiet else ""


def make(*targets):
    if not shutil.which("cmake"):
        print("weaveros: cmake is not found; it takes CMake 4.2 or newer, on the PATH", file=sys.stderr)
        return False
    folder = os.path.join(HERE, "build")
    steps = [["cmake", "-S", HERE, "-B", folder],
             ["cmake", "--build", folder, "--config", "Release", "--parallel"]]
    if targets:
        steps[1] += ["--target", *targets]
    for step in steps:
        if subprocess.run(step).returncode != 0:
            print("weaveros: that did not go: " + " ".join(step), file=sys.stderr)
            return False
    return True


def install(a):
    if not make("living-session", "weaveros"):
        return 1
    code, _ = python(KEEPER, "install", "--home", a.home, "--from", where.built())
    if code == 0:
        print("next: open %s" % os.path.join(HERE, "build", "weaveros", "weaveros.exe"))
    return code


def free_port(first=7766):
    for port in range(first, first + 100):
        with socket.socket() as s:
            s.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
            try:
                s.bind(("127.0.0.1", port))
                return port
            except OSError:
                continue
    return first


def write_guests(home, file, guests):
    os.makedirs(home, exist_ok=True)
    with open(file + ".next", "w", encoding="utf-8", newline="\n") as f:
        json.dump(guests, f, indent=2)
        f.write("\n")
    os.replace(file + ".next", file)


def pass_for(a):
    """A new secret for a guest that runs under a Windows account of its own. The session keeps its
    fingerprint; the secret itself is in one file, which that account may read and take away."""
    if os.name != "nt":
        print("weaveros: a pass is for another Windows account", file=sys.stderr)
        return 1
    if not re.fullmatch(r"[A-Za-z0-9_-]+", a.name) or a.name == "all":
        print("weaveros: a guest's name is letters, digits, - and _ (and not `all`)", file=sys.stderr)
        return 1
    account, file = a.account or a.name, os.path.join(a.home, "guests.json")
    try:
        with open(file, encoding="utf-8") as f:
            guests = json.load(f)
        rows, listen = guests["guests"], str(guests["listen"])
    except (OSError, ValueError, KeyError) as e:
        print("weaveros: %s could not be read: %s; `add <your name>` makes it" % (file, e), file=sys.stderr)
        return 1
    folder = os.path.join(a.home, "passes")
    to = os.path.join(folder, a.name + ".json")
    os.makedirs(folder, exist_ok=True)
    if os.path.exists(to):
        os.remove(to)
    # Closed to everyone else before anything is in it.
    open(to, "x").close()
    me = os.environ.get("USERDOMAIN", ".") + "\\" + os.environ["USERNAME"]
    grants = ["*S-1-5-18:(F)", me + ":(F)"] + ([] if account.lower() == os.environ["USERNAME"].lower() else [account + ":(R,D)"])
    done = subprocess.run(["icacls", to, "/inheritance:r", "/grant:r", *grants], capture_output=True, text=True)
    if done.returncode != 0:
        os.remove(to)
        print("weaveros: no pass was made: Windows knows no account '%s', or would not give it the file (%s)" %
              (account, (done.stderr or done.stdout).strip().splitlines()[0]), file=sys.stderr)
        return 1
    secret = os.urandom(24).hex()
    row = next((g for g in rows if str(g.get("name")).lower() == a.name.lower()), None)
    if row is None:
        row = {"name": a.name}
        rows.append(row)
    row.pop("credential", None)
    row["credential_sha256"] = hashlib.sha256(secret.encode()).hexdigest()
    with open(to, "w", encoding="utf-8", newline="\n") as f:
        json.dump({"name": row["name"], "listen": "127.0.0.1:" + listen, "credential": secret}, f, indent=2)
    write_guests(a.home, file, guests)
    print("%s has a pass, for the Windows account '%s' alone; what let it in before does no more" % (row["name"], account))
    print("In that account, once:")
    print('  %s "%s" take-pass "%s"' % (sys.executable, GUEST, to))
    return 0


def add(a):
    if not re.fullmatch(r"[A-Za-z0-9_-]+", a.name) or a.name == "all":
        print("weaveros: a guest's name is letters, digits, - and _ (and not `all`)", file=sys.stderr)
        return 1
    file = os.path.join(a.home, "guests.json")
    try:
        with open(file, encoding="utf-8") as f:
            guests = json.load(f)
    except FileNotFoundError:
        guests = {"listen": str(a.listen or free_port()), "guests": []}
        if not (isinstance(guests, dict) and isinstance(guests.get("guests"), list) and
                all(isinstance(g, dict) for g in guests["guests"])):
            raise ValueError("it is no guests file")
    except (OSError, ValueError) as e:
        print("weaveros: %s could not be read: %s" % (file, e), file=sys.stderr)
        return 1
    if a.was and a.was != a.name and not any(str(g.get("name")).lower() == a.name.lower() for g in guests["guests"]):
        for g in guests["guests"]:
            if g.get("name") == a.was:
                g["name"] = a.name
                write_guests(a.home, file, guests)
                print("%s is called %s from now on" % (a.was, a.name))
    there = next((g.get("name") for g in guests["guests"] if str(g.get("name")).lower() == a.name.lower()), None)
    if there == a.name:
        row = next(g for g in guests["guests"] if g.get("name") == a.name)
        more = {"person": True} if a.person else {}
        if a.reader:
            more["readers"] = sorted(set(row.get("readers", [])) | set(a.reader))
        if all(row.get(k) == v for k, v in more.items()):
            print("%s is a guest already" % a.name)
            return 0
        row.update(more)
        write_guests(a.home, file, guests)
        print("%s is %sa guest already%s" % (a.name, "now a person here, and was " if a.person else "",
                                             "; their log is read by %s too" % ", ".join(row["readers"]) if row.get("readers") else ""))
        return 0
    if there is not None:
        print("weaveros: %s is a guest already, and names that differ in case alone are one" % there, file=sys.stderr)
        return 1
    row = {"name": a.name, "credential": os.urandom(16).hex()}
    if a.person:
        row.update(person=True, readers=sorted(set(a.reader)))
    guests["guests"].append(row)
    write_guests(a.home, file, guests)
    print("%s may come in, by the credential in %s, at once if the session is up" % (a.name, file))
    return 0


def stop(a):
    """The keeper first, so that it does not start the session again; then the session, by its desk."""
    if not os.path.isdir(a.home):
        print("weaveros: there is no session's home at %s, so nothing runs there" % a.home)
        return 0
    code, _ = python(KEEPER, "stop", "--home", a.home)
    try:
        with open(os.path.join(a.home, "guests.json"), encoding="utf-8") as f:
            guests = json.load(f)["guests"]
        # Where the file names a person, only they end the session.
        names = [g["name"] for g in sorted(guests, key=lambda g: not g.get("person"))]
    except (OSError, ValueError, KeyError, TypeError):
        names = []
    who = a.who or (names[0] if names else "")
    if not who:
        print("weaveros: no guest is named in guests.json, so nobody can ask the session to end; close "
              "it from the Task Manager", file=sys.stderr)
        return 1
    asked, said = python(GUEST, "--home", a.home, "--as", who, "shutdown", "weaveros.py stop", quiet=True)
    print(said)
    return code or (0 if asked in (0, 3) else asked)  # 3: no door is open, so it is not running


def build_of(path):
    """A library's build, as the session names it: the first 128 bits of its SHA-256."""
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()[:32]


def update(a):
    """Build, and put the new core into the running session, under the lock."""
    home = ["--home", a.home]
    guest = home + ["--as", a.who]
    code, said = python(LOCK, "take", "--as", a.who, "--why", "update: " + a.why, *home, quiet=True)
    print(said)
    if code != 0:
        return 1
    mine = "you hold it already" not in said  # a lock held before is given back by its taker
    try:
        if not make("living-session", "weaveros"):
            return 1
        code, core = python(KEEPER, "core", *home, "--from", where.built(), quiet=True)
        if code != 0:
            print("weaveros: the keeper did not take the new core: " + core, file=sys.stderr)
            return 1
        build = build_of(core)
        code, said = python(GUEST, *guest, "hand-over", core, a.why, quiet=True)
        if code != 0 and "waits for the person's decision" in said:
            print(said + "\nwaiting up to 15 minutes for the answer in the session's dialog")
            code, said = python(GUEST, *guest, "--timeout", "900", "approvals", "wait", "core", quiet=True)
        print(said)
        if code != 0:
            return 1
        for _ in range(80):
            time.sleep(0.5)
            code, after = python(GUEST, *guest, "status", quiet=True)
            if code == 0 and "core-%s.dll" % build in after:
                print(after)
                # Allowed, and running: from the next start on it is the program that starts.
                return python(KEEPER, "install", *home, "--from", where.built())[0]
        print("weaveros: the session does not run the new core: %s and session.out beside it say why"
              % os.path.join(a.home, "session.log"), file=sys.stderr)
        return 1
    finally:
        if mine:
            python(LOCK, "release", "--as", a.who, *home)


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--home", default=where.HOME, help="the session's home (default: %(default)s)")
    sub = p.add_subparsers(dest="command", required=True)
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
    s = sub.add_parser("pass", help="let a guest in from a Windows account of its own")
    s.add_argument("name")
    s.add_argument("account", nargs="?", default="", help="the Windows account (default: of the same name)")
    s = sub.add_parser("update")
    s.add_argument("--as", dest="who", required=True)
    s.add_argument("--why", default="a newer build")
    a = p.parse_args()
    a.home = os.path.abspath(a.home)
    if a.command in ("start", "status"):
        return python(KEEPER, a.command, "--home", a.home)[0]
    return {"install": install, "add": add, "pass": pass_for, "stop": stop, "update": update}[a.command](a)


if __name__ == "__main__":
    sys.exit(main())
