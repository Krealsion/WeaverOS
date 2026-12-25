"""where: what the kit's programs need to find on this machine, in one place.

`DATA` is WeaverOS's own folder for this user, `.weaveros` in their own folder (or `WEAVEROS_DATA`): the
session's home and what the wakes keep are in it, outside every checkout, so that each agent's
checkout finds the same session. `HOME` is that session's home (or `WEAVEROS_HOME`).

What was built, and Loom's Python client, are where the last configure of this checkout wrote them
down: `build/where-Release.json`. In a folder that was handed out built (docs/handed-out.md), they are in it.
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


def file_of(folder, file):
    """That file in a folder where each is called by somebody's name. Names that differ in capitals alone are one, also
    where files' are not."""
    there = sorted(os.listdir(folder)) if os.path.isdir(folder) else []
    return os.path.join(folder, next((f for f in there if f.lower() == file.lower()), file))


def pass_file(name):
    """Where this account keeps the pass by which `name` comes into a session of another account
    (`guest.py take-pass` puts it there)."""
    return file_of(os.path.join(DATA, "passes"), "%s.json" % name)


def as_written(name, home=""):
    """How the session writes this guest's name, whose capitals may be others: as in its pass, or in the guests file.
    As it was given when it is in neither."""
    own = pass_of(name, home)
    if own:
        return own["name"]
    try:
        with open(os.path.join(home or HOME, "guests.json"), encoding="utf-8") as f:
            return next((g["name"] for g in json.load(f)["guests"] if str(g.get("name")).lower() == str(name).lower()), name)
    except (OSError, ValueError, KeyError, TypeError, AttributeError):
        return name


def pass_of(name, home=""):
    """That pass, {"name", "listen", "credential"} and what tells its session's door (its_door), when there is one and `home` is no other session's than
    this account's own: a home that is named goes before a pass."""
    if not name or (home and os.path.normcase(os.path.abspath(home)) != os.path.normcase(os.path.abspath(HOME))):
        return None
    try:
        with open(pass_file(name), encoding="utf-8") as f:
            p = json.load(f)
        return p if p["name"].lower() == name.lower() and p["listen"] and p["credential"] else None
    except (OSError, ValueError, KeyError, TypeError, AttributeError):
        return None


NOTHING = ": nothing was said to it"
WAITS = ". It may be waiting for your secret"


class NotItsDoor(Exception):
    """Why no secret is said at a door. `down`: nobody listens there at all."""

    def __init__(self, words, down=False):
        super().__init__(words)
        self.down = down


def connection(endpoint, credential, claimed, seconds, home="", own=None):
    """Loom's connection to the session of this home, or the one that this pass (`own`) lets in to, as that guest; or a
    NotItsDoor. Who listens there is asked before anything is begun, and who took the connection once it stands, before the
    first word, which is the secret: that is the question that counts, as another may listen for moments alone."""
    from loom_session import client

    class AtItsDoor(client.Connection):
        @property
        def channel(self):
            return self._channel

        @channel.setter
        def channel(self, made):  # Loom's client connects, keeps it here, and only then says its Hello
            try:
                its_door(endpoint, home, own, made.sock)
            except NotItsDoor:
                made.close()
                raise
            self._channel = made
    its_door(endpoint, home, own)
    return AtItsDoor(endpoint, credential, claimed=claimed, admit_timeout=seconds)


def its_door(endpoint, home="", own=None, taken=None):
    """Nothing, when it is the session of this home, or the one this pass (`own`) lets in to, that listens there, or has the
    other end of a connection that stands (`taken`, a socket); else a NotItsDoor. A guest says its secret in its first message, and any account may listen on a port that is free: this is
    asked for each. core/door has the same in C++, and says what each system tells of another account's programs.
    WEAVEROS_ANY_DOOR=1 asks nothing, for who knows better."""
    if os.environ.get("WEAVEROS_ANY_DOOR") == "1":
        return
    port, file = int(endpoint.rpartition(":")[2]), own.get("door") if own else os.path.join(home, "door.json")
    pid = began = None
    wrong, same = "", False
    if system.WINDOWS and file:
        try:
            with open(file, encoding="utf-8") as f:
                door = json.load(f)
            pid, began = int(door["pid"]), door.get("began")
            # A number is given again once its process is gone, and who starts enough programs is given it: so its
            # beginning too. A session from before that was written down is the person's own program, or is not told.
            same = system.began(pid) == str(began) if began else not own and system.ours(pid)
        except (OSError, ValueError, KeyError, TypeError) as e:
            wrong = "%s cannot be read (%s)" % (file, e)
    there = system.who_took(taken) if taken else system.who_listens(port)  # last, as it may be another in a moment
    if there is None and taken:
        raise NotItsDoor("who took the connection to %s cannot be told%s" % (endpoint, NOTHING))
    if there is None:
        raise NotItsDoor("nobody listens at %s" % endpoint, down=True)
    if system.WINDOWS:
        if same and there == pid:
            return
        why = ("whose it is cannot be told, as this pass is from before that was asked: have the person make another, `pass %s`" % own.get("name") if not file else
               "whose it is cannot be told, as " + wrong if wrong else
               "is not the session that has its door there, %d" % pid if there != pid else
               "has the number of the session, and began at another time" if began else
               "whose it is cannot be told, as the session is from before it wrote that down")
        raise NotItsDoor("the process %d is at %s, and %s%s" % (there, endpoint, why, NOTHING) + (WAITS if pid and (began or there != pid) else ""))
    whose = own.get("of") if own else os.stat(file).st_uid
    if there != whose:
        raise NotItsDoor("a program of the account '%s' is at %s, and %s%s" % (system.account_name(there), endpoint, "the session is one of '%s'" % system.account_name(whose) if whose is not None else
                         "whose session it is, this pass does not say: have the person make another, `pass %s`" % own.get("name"), NOTHING) + (WAITS if whose is not None else ""))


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


def _around(name, repo=REPO):
    """That, in the WeaverOS that this source came with: the builder's installer puts it into `source/WeaverOS` of that."""
    top = os.path.normpath(os.path.join(repo, "..", ".."))
    here = os.path.join(top, name)
    return here if os.path.isfile(os.path.join(top, system.program("weaveros"))) and os.path.exists(here) else ""


def built(repo=REPO):
    """The folder with the session's program, as this checkout (or another) builds it."""
    return _beside("session", repo) or _written("session", repo) or _around("session", repo) or os.path.join(repo, "build", "session", "Release")


def keeper(repo=REPO):
    """The program that keeps a session up and looks after its home, as this checkout builds it."""
    return _beside(os.path.join("parts", KEEPER), repo) or _written("keeper", repo) or _around(os.path.join("parts", KEEPER), repo) or os.path.join(repo, "build", "weaveros", "parts", KEEPER)


def keep(verb, home, *more, repo=REPO, may_end_with_me=False):
    """Have it do something to a home: its exit code, and what it said. A home it is in already is looked
    after by its own copy, but for putting a newer one there. `may_end_with_me`: for a session of an agent's own, which is
    started also where what holds the agent would end it with itself."""
    own = os.path.join(home, KEEPER)
    program = own if verb != "install" and os.path.isfile(own) else keeper(repo)
    if not os.path.isfile(program):
        return 1, "there is no %s: build it first, with `python weaveros.py install`" % program
    r = subprocess.run([program, verb, "--home", home, *more], capture_output=True, text=True, encoding="utf-8", errors="replace", stdin=subprocess.DEVNULL,
                       env={**os.environ, "WEAVEROS_MAY_END_WITH_ME": "1"} if may_end_with_me else None)
    return r.returncode, (r.stdout + r.stderr).strip()


def source(repo=REPO):
    """The folder with `weaveros.py`, in which an application is made: this one, or the source that the installer for builders put into the folder
    that was handed out; or nothing."""
    return next((os.path.normpath(f) for f in (repo, os.path.join(repo, "source", "WeaverOS")) if os.path.isfile(os.path.join(f, "weaveros.py"))), "")


def zengine(repo=REPO):
    """The folder with Zengine's source, and so with its pages and examples, that this WeaverOS makes applications with, or nothing."""
    src = source(repo)
    there = (_written("zengine", src), os.path.join(src, "..", "zengine"), os.path.join(src, "build", "_deps", "weaveros-zengine-src")) if src else ()
    return next((os.path.normpath(f) for f in there if f and os.path.isdir(os.path.join(f, "docs"))), "")


def checks():
    """The folder with what the checks load."""
    return _written("checks") or os.path.join(REPO, "build", "kit", "checks", "Release")


def mail_listener():
    """The weave that kit/checks/letters.py loads."""
    return _written("mail_listener") or os.path.join(REPO, "build", "core", "mail", "Release", system.library("mail-listener"))


def loom_client():
    """The folder with Loom's Python client, of the Loom this checkout is built with, or nothing before it is."""
    found = _beside("loom_python") or _written("loom_python") or _around("loom_python")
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
    try:
        p = subprocess.run(["git", "-C", checkout, "remote"], capture_output=True, text=True)
    except OSError:  # there is no Git here, as on most people's PCs
        return ""
    return "shared" if "shared" in p.stdout.split() else ""


def base_branch(checkout=REPO):
    """What a proposed change is put onto: `shared/main` where there is one, else this `main`."""
    return shared_remote(checkout) + "/main" if shared_remote(checkout) else "main"


def needs():
    """The helper that knows what is wanted from outside, and where it is (kit/needs/needs.py)."""
    sys.path.insert(0, os.path.join(REPO, "kit", "needs"))
    import needs as helper
    return helper
