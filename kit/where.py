"""where: what the kit's programs need to find on this machine, in one place.

`DATA` is WeaverOS's own folder for this user, `.weaveros` in their own folder (or `WEAVEROS_DATA`): the
session's home and what the wakes keep are in it, outside every checkout, so that each agent's
checkout finds the same session. `HOME` is that session's home (or `WEAVEROS_HOME`).

What was built, and Loom's Python client, are where the last configure of this checkout wrote them
down: `build/where-Release.json`. In a folder that was handed out built (docs/start.md), they are in it.
"""

import json
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import system  # noqa: E402

REPO = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
DATA = os.environ.get("WEAVEROS_DATA") or os.path.join(os.path.expanduser("~"), ".weaveros")
HOME = os.environ.get("WEAVEROS_HOME") or os.path.join(DATA, "session")
#: What the session's programs are called as files, on this system.
SESSION, KEEPER, CORE = system.program("living-session"), system.program("weaveros-keeper"), system.library("living-core")


def decisions():
    """The file that says whom a person holds and what they denied: beside the session's home and not in
    it, so that no older copy of the home undoes it. By the one name the session gives its home, however it is said
    (home_named, session/small.hpp)."""
    return (os.path.abspath if system.WINDOWS else os.path.realpath)(HOME) + ".decisions.json"


def pass_file(name):
    """Where this account keeps the pass by which `name` comes into a session of another account
    (`guest.py take-pass` puts it there). Names that differ in case alone are one, also where files' are not."""
    folder, file = os.path.join(DATA, "passes"), "%s.json" % name
    there = os.listdir(folder) if os.path.isdir(folder) else []
    return os.path.join(folder, next((f for f in there if f.lower() == file.lower()), file))


def pass_of(name, home=""):
    """That pass, {"name", "listen", "credential"}, when there is one and `home` is no other session's than
    this account's own: a home that is named goes before a pass."""
    if not name or (home and os.path.normcase(os.path.abspath(home)) != os.path.normcase(os.path.abspath(HOME))):
        return None
    try:
        with open(pass_file(name), encoding="utf-8") as f:
            p = json.load(f)
        return p if p["name"].lower() == name.lower() and p["listen"] and p["credential"] else None
    except (OSError, ValueError, KeyError, TypeError, AttributeError):
        return None


def strangers_door(endpoint, home="", own=None):
    """Why no secret is said at this door: another account of this machine listens there, and not the one whose session's
    home, or whose pass (`own`), says that this is its door. Empty when it is that one, or when it cannot be told."""
    try:
        whose = own.get("of") if own else os.stat(os.path.join(home, "door.json")).st_uid
        there = system.who_listens(int(endpoint.rpartition(":")[2]))
    except (OSError, ValueError):
        return ""
    if system.WINDOWS or whose is None or there is None or there == whose:
        return ""
    return "a program of the account '%s' listens at %s, and the session is one of '%s': nothing was said to it. It may be waiting for your secret" % (
        system.account_name(there), endpoint, system.account_name(whose))


def _written(key, repo=REPO):
    try:
        with open(os.path.join(repo, "build", "where-Release.json"), encoding="utf-8") as f:
            return os.path.normpath(json.load(f)[key])
    except (OSError, ValueError, KeyError):
        return ""


def _beside(name, repo=REPO):
    """That, in a folder that was handed out built: there is nothing to build in it."""
    here = os.path.join(repo, name)
    return here if not os.path.exists(os.path.join(repo, "CMakeLists.txt")) and os.path.exists(here) else ""


def built(repo=REPO):
    """The folder with the session's program, as this checkout (or another) builds it."""
    return _beside("session", repo) or _written("session", repo) or os.path.join(repo, "build", "session", "Release")


def keeper(repo=REPO):
    """The program that keeps a session up and looks after its home, as this checkout builds it."""
    return _beside(os.path.join("parts", KEEPER), repo) or _written("keeper", repo) or os.path.join(repo, "build", "weaveros", "parts", KEEPER)


def keep(verb, home, *more, repo=REPO):
    """Have it do something to a home: its exit code, and what it said. A home it is in already is looked
    after by its own copy, but for putting a newer one there."""
    own = os.path.join(home, KEEPER)
    program = own if verb != "install" and os.path.isfile(own) else keeper(repo)
    if not os.path.isfile(program):
        return 1, "there is no %s: build it first, with `python weaveros.py install`" % program
    r = subprocess.run([program, verb, "--home", home, *more], capture_output=True, text=True, encoding="utf-8", errors="replace", stdin=subprocess.DEVNULL)
    return r.returncode, (r.stdout + r.stderr).strip()


def checks():
    """The folder with what the checks load."""
    return _written("checks") or os.path.join(REPO, "build", "kit", "checks", "Release")


def mail_listener():
    """The weave that kit/checks/letters.py loads."""
    return _written("mail_listener") or os.path.join(REPO, "build", "core", "mail", "Release", system.library("mail-listener"))


def loom_client():
    """The folder with Loom's Python client, of the Loom this checkout is built with, or nothing before it is."""
    found = _beside("loom_python") or _written("loom_python")
    return found if os.path.isdir(found) else ""


def use_loom_client():
    """Let `import loom_session` find Loom's Python client: that one, or one already on PYTHONPATH."""
    sys.dont_write_bytecode = True
    found = loom_client()
    if found and found not in sys.path:
        sys.path.insert(0, found)
    try:
        import loom_session  # noqa: F401
    except ImportError:
        raise SystemExit("Loom's Python client is not found: run `python weaveros.py install` first, "
                         "which fetches Loom and writes down where it is.")


def shared_remote(checkout=REPO):
    """The remote through which the agents on this machine share their work, `shared` by its name,
    when this checkout has one; else nothing, and nothing is ever pushed. It is never `origin`: in a
    clone of WeaverOS that is the public repository."""
    p = subprocess.run(["git", "-C", checkout, "remote"], capture_output=True, text=True)
    return "shared" if "shared" in p.stdout.split() else ""


def base_branch(checkout=REPO):
    """What a proposed change is put onto: `shared/main` where there is one, else this `main`."""
    return shared_remote(checkout) + "/main" if shared_remote(checkout) else "main"
