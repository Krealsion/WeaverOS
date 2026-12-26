"""guest: one ask of a session's desk, from a program of your own, in Python.

Each command connects to the session's door as the guest you name, asks the desk one thing,
prints the answer and leaves. The words are the session's own (`session/living.hpp`).

    python guest.py [--home <session home>] --as ada status
    python guest.py ... load field <its library> [--assets <folder>] [--watch]
    python guest.py ... reload field [<path>]
    python guest.py ... unload field
    python guest.py ... apps [<name>]
    python guest.py ... get <name> | get | take <file.zip> | launch <name> | close <name> | back <name>
    python guest.py ... load-weave agenda <its library> agenda.store [--watch]
    python guest.py ... unload-weave agenda
    python guest.py ... do field click:300,250 press:Space "type:some words"
    python guest.py ... drive field pause|play|again|show|step
    python guest.py ... picture field [<copy to.png>]
    python guest.py ... read field
    python guest.py ... notes [field] [--since N]
    python guest.py ... keep
    python guest.py ... post grace,alan "the build is green" [--about <conversation>]
    python guest.py ... mail [--since N] [--about <conversation>] | mail --wait
    python guest.py ... who [<name>]
    python guest.py ... log [<how many>] [--of <person>]
    python guest.py ... log find "<words>" | show <n> | follow | note "<words>"  [--of <person>]
    python guest.py map who|cost|silent|message|touches <what> [--in <project's folder>]
    python guest.py ... hold <agent>|all ["<why>"]
    python guest.py ... lift <name>
    python guest.py ... presses [allow | refuse]
    python guest.py take-pass <file>
    python guest.py ... shutdown "<why: it is written down, and it costs everyone>"
    python guest.py ... approvals list | seed-running ["<why>"] | wait <name>

`apps` shows the applications that are here, and those that can be had by name. `get` fetches one of these from its place on
GitHub, or a newer one of it, and `take` puts one in from a .zip; it is called by its name from then on. `launch` and `close` open and close it, and `back` returns to the version before. Each new build
waits for the person as a load does. Taking one out, `drop`, is a person's word alone.

A load, reload or new core the person has not decided on waits for them (unless the session runs in
developer mode):
the session asks in a dialog of its own, and only that dialog decides. `approvals list` shows what
waits and what is decided; `approvals wait <name>` waits for the person's answer (give --timeout);
`approvals seed-running` asks the person to allow everything running now, before developer mode
goes. A guest asks and waits; it cannot answer.

The shared log is what happened in the session and what its agents noted in it for each other: every guest
may read all of it. A person's own log is theirs, and its readers' as the guests file names them. Only a
person holds an agent, and lifting a hold or a denial is root's: `root` in the terminal opens that.

`presses` is about the dialog on Linux under X11, where any program can press in it: `presses allow` is a person's word
that they have seen its warning, and takes such presses from then on, their own from another machine among them.

A guest that runs under a Windows account of its own cannot read the session's home. It comes in by a pass:
the person makes one (`pass <name>` in the terminal), and `take-pass <file>`, run in that account, puts it
into the account's own folder and takes the file away. From then on `--as <name>` finds it.

<session home> holds `door.json`, which the session writes when its door opens, and `guests.json`,
which names the guests and their credentials. `--credential` gives yours instead of reading it from
there. `GUEST_HOME` and `GUEST_AS` stand for `--home` and `--as`.

It needs Loom's `loom_session` Python package, which `kit/where.py` finds. Exit codes: 0 answered,
1 refused or not answered (the reason is printed), 2 the command line, 3 no door, or not admitted.
"""

import argparse
import json
import os
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..")))
import system  # noqa: E402
import where  # noqa: E402

where.use_loom_client()

from loom_session import client  # noqa: E402
from loom_session.wire import Disconnected  # noqa: E402

DESK = "living.desk"
ADMIT_SECONDS = 2.5  # how long one connection waits to be let in
ADMIT_TRIES = 4      # connections made before the door is said not to admit
NOBODY = "no door is open at %s any more, where %s was: the session is not running now. `start` in the terminal starts it"

class NoWay(Exception):
    """Why one cannot come in; `code` is what guest.py exits with."""

    def __init__(self, words, code=3):
        super().__init__(words)
        self.code = code


def way_in(name, home="", credential=None):
    """(where the door is, the secret, the name as the session writes it), or NoWay."""
    home = home or where.HOME
    own = where.pass_of(name, home)
    if own:
        return own["listen"], credential or own["credential"], own["name"]
    name = where.as_written(name, home)
    try:
        with open(os.path.join(home, "door.json"), encoding="utf-8") as f:
            door = json.load(f)
        endpoint = door.get("listen") or door["endpoint"]
    except (OSError, ValueError, KeyError) as e:
        raise NoWay("no door is open at %s (%s): %s" % (home, e, "`start` in the terminal starts the session there" if os.path.isdir(home) else
                                                        "there is no such folder; --home names a session's home"))
    others = []
    if credential is None:
        try:
            with open(os.path.join(home, "guests.json"), encoding="utf-8") as f:
                for g in json.load(f).get("guests", []):
                    others.append(str(g.get("name")))
                    if g.get("name") == name:
                        credential = g.get("credential")
                        if not credential and g.get("credential_sha256"):
                            raise NoWay("'%s' comes in by its pass alone, from the account that has it" % name)
        except (OSError, ValueError):
            pass
    if not credential:
        raise NoWay("no credential for '%s'%s; give one with --credential" % (
            name, ": the guests there are %s, and `add %s` in the terminal lets another in" % (", ".join(others), name) if others and name not in others else ""))
    return endpoint, credential, name


def come_in(name, home="", credential=None, say=lambda words: None):
    """A connection as that guest, or NoWay."""
    endpoint, credential, name = way_in(name, home, credential)
    # The session's door hears a program that speaks JSON by the "+compat" on its name. A door
    # answers in a few milliseconds; now and then one connection hears nothing back, while a new
    # one is let in at once. So a connection is given ADMIT_SECONDS, and a silent one is let go
    # and another made, a few times, rather than one waited on for ten seconds.
    last = None
    home = home or where.HOME
    for attempt in range(1, ADMIT_TRIES + 1):
        try:
            c = where.connection(endpoint, credential, name + "+compat", ADMIT_SECONDS, home, where.pass_of(name, home))
            if attempt > 1:
                say("admitted on try %d; before it: %s" % (attempt, last))
            return c
        except where.NotItsDoor as e:
            raise NoWay(str(e) if not e.down else NOBODY % (endpoint, home))
        except client.Denied as e:
            last = str(e)
            if "within" not in last:
                break  # refused outright: asking again changes nothing
        except ConnectionRefusedError:
            raise NoWay(NOBODY % (endpoint, home))
        except (Disconnected, OSError) as e:
            last = str(e) or "it closed the connection"
    raise NoWay("the door at %s did not admit '%s': %s" % (endpoint, name, last))


def connect(args):
    name = args.who or os.environ.get("GUEST_AS")
    if not name:
        print("guest: say who you are (--as or GUEST_AS)",
              file=sys.stderr)
        sys.exit(2)
    try:
        return come_in(name, args.home or os.environ.get("GUEST_HOME") or "", args.credential, lambda words: print("guest: " + words, file=sys.stderr))
    except NoWay as e:
        print("guest: %s" % e, file=sys.stderr)
        sys.exit(e.code)


def listen(c, wakes, heard, stop=lambda: False):
    """Hear of each letter for this guest as it comes, until the connection ends or `stop`: `heard` gets how
    many waited already, or nothing, and then each Arrived."""
    a = c.call("living.mail.Listen", {"wakes": wakes, "tag": 0}, role="living.mail", timeout=30)
    heard(a["unread"], None)
    while not stop():
        c.poll(5.0)
        while c.unsolicited:
            shape, _, fields = c.decode(c.unsolicited.popleft().payload)
            if shape == "living.mail.Arrived":
                heard(0, fields)
        if c.channel.closed:
            raise Disconnected("the session closed its door")


def ask(c, shape, fields, timeout):
    began = time.monotonic()
    try:
        return c.call(shape, fields, role=DESK, timeout=timeout)
    except client.Refused as e:
        print("refused: %s" % e.reason, file=sys.stderr)
        sys.exit(1)
    except client.NotAnswered as e:
        waited = "%d second%s" % (n, "" if n == 1 else "s") if (n := round(time.monotonic() - began)) else "a moment"
        if not getattr(e, "sent", True):  # an older client says neither
            words = "the session was busy for %s, and was not even asked: nothing is done. Ask again" % waited
        elif getattr(e, "there", False):
            words = "it answered, and was too busy for %s to say how that is read: what you asked for may well be done. Look before you ask again" % waited
        elif shape == "living.AwaitApproval":
            words = "the person has not answered about '%s' within %s, and may yet; `--timeout 600` waits for ten minutes, and `approvals list` says what they are asked" % (fields["name"], waited)
        else:
            words = "the session has not answered within %s, and may yet; what you asked for may be done all the same: look before you ask again. `--timeout 600` waits for ten minutes" % waited
        print("not answered: " + words, file=sys.stderr)
        sys.exit(1)
    except (client.SendRefused, client.DispatchRefused, client.UnknownShape) as e:
        print("not answered: %s" % e, file=sys.stderr)
        sys.exit(1)


def said(a):
    """A zen.Result's words, or the answer as it came."""
    return a["value"] if a.shape == "zen.Result" else repr(a)


def parser():
    p = argparse.ArgumentParser(prog="guest", description=__doc__.splitlines()[0])
    p.add_argument("--home")
    p.add_argument("--as", dest="who")
    p.add_argument("--credential")
    p.add_argument("--timeout", type=float, default=30.0)
    sub = p.add_subparsers(dest="command", required=True)
    sub.add_parser("status", help="the session, its pieces and who is connected")
    ld = sub.add_parser("load", help="load a piece's library into the session")
    ld.add_argument("name")
    ld.add_argument("path")
    ld.add_argument("--assets", default="", help="the folder with its pictures and sounds; `assets` beside the library when none is said")
    ld.add_argument("--watch", action="store_true", help="reload by itself when the library changes, and read a picture or sound again that is saved")
    rl = sub.add_parser("reload", help="new code under a running piece; what it keeps goes on")
    rl.add_argument("name")
    rl.add_argument("path", nargs="?", default="")
    ul = sub.add_parser("unload", help="take a piece out, its state put down first")
    ul.add_argument("name")
    sub.add_parser("apps", help="the applications: what is installed, whether it is open, what it keeps; or all of one").add_argument("name", nargs="?", default="")
    sub.add_parser("get", help="fetch an application that a list names, or a newer one of what is here; without a name: look "
                               "whether there is a newer one of anything").add_argument("name", nargs="?", default="")
    sub.add_parser("take", help="put in an application from its .zip, or a newer one of it; it runs once the person allows it").add_argument("path")
    sub.add_parser("launch", help="open an application that is installed, or show its window again").add_argument("name")
    sub.add_parser("close", help="close an application or a piece: the same as unload").add_argument("name")
    ba = sub.add_parser("back", help="an application's version before runs again, with what is kept now")
    ba.add_argument("name")
    ba.add_argument("--as-it-was", action="store_true", help="a person's word: with what was kept when the newer one took its place")
    mo = sub.add_parser("move", help="what would be done to take the folder of an application that is worked on elsewhere; `now` at the end does it, and is a person's word")
    mo.add_argument("name")
    mo.add_argument("to", help="a folder that is there is gone into, any other is the new name; or `back`")
    mo.add_argument("now", nargs="?", choices=["now"])
    lv = sub.add_parser("live", help="what an open application keeps, as it is now; `live garden watered 7` changes one value of it while it runs, `live garden back` takes that back, `live garden keep` lets it stand; `live garden give spring` makes a file of what is yours of it, `live garden lay <file>` lays one on it")
    lv.add_argument("name", nargs="?", default="", help="none: all that was changed live, in any of them")
    lv.add_argument("path", nargs="?", default="", help="one of the names that `live <name>` shows, such as plants/2/grown; or `back`, `keep`, `give` or `lay`")
    lv.add_argument("to", nargs="?", help="what it is to be; or, after `back` or `keep`, the number of the change; after `give`, what the file is called; after `lay`, the file")
    lv.add_argument("only", nargs="*", help="after `give <as>`: these of it alone")
    lv.add_argument("--all", action="store_true", help="with `back` or `keep`: all that was changed of it")
    lv.add_argument("--sure", action="store_true", help="take it back though it is another by now; or change a native one without being told first what that may come to")
    tr = sub.add_parser("trust", help="a person's word: let an application out of its box, where it brought a build without one; `back` puts it into it again")
    tr.add_argument("name")
    tr.add_argument("back", nargs="?", choices=["back"], default="")
    dp = sub.add_parser("drop", help="a person's word: take an application out, and what was decided about it")
    dp.add_argument("name")
    dp.add_argument("--keep", action="store_true", help="what it kept stays, for when it is put in again")
    dp.add_argument("--delete-kept", action="store_true", help="what it kept is deleted, for good")
    lw = sub.add_parser("load-weave", help="load a weave with no window at a role of its own, for the pieces to ask")
    lw.add_argument("name")
    lw.add_argument("path")
    lw.add_argument("role")
    lw.add_argument("--watch", action="store_true", help="reload by itself when the library changes")
    uw = sub.add_parser("unload-weave", help="take a weave out, what it keeps put down first")
    uw.add_argument("name")
    d = sub.add_parser("do", help="press:Space, hold:Left, release:Left, type:words, click:words, click:x,y, move:x,y, "
                                         "down:x,y, up:x,y, right-click:x,y, right-down:x,y, right-up:x,y, wheel:1")
    d.add_argument("piece")
    d.add_argument("doing", nargs="+")
    dr = sub.add_parser("drive", help="pause, play, again, show, put-away or step")
    dr.add_argument("piece")
    dr.add_argument("what")
    pc = sub.add_parser("picture", help="a picture of the piece's window; prints where it is")
    pc.add_argument("piece")
    pc.add_argument("copy", nargs="?", help="also copy it here")
    r = sub.add_parser("read", help="the words on the piece's window")
    r.add_argument("piece")
    n = sub.add_parser("notes", help="what a piece, or the whole session, said")
    n.add_argument("piece", nargs="?", default="")
    n.add_argument("--since", type=int, default=0)
    sub.add_parser("keep", help="put every piece's state down now")
    kp = sub.add_parser("store-put", help="keep a value under a key in your own private space")
    kp.add_argument("key"), kp.add_argument("value")
    sub.add_parser("store-get", help="what your own private space keeps under a key").add_argument("key")
    sub.add_parser("store-keys", help="the keys your own private space keeps").add_argument("prefix", nargs="?", default="")
    sub.add_parser("store-drop", help="take a key out of your own private space").add_argument("key")
    po = sub.add_parser("post", help="a letter by the session's mail: to a name, several (a,b), or all")
    po.add_argument("to")
    po.add_argument("text", nargs="+")
    po.add_argument("--about", default="", help="the conversation it is in; anyone may read one whole")
    po.add_argument("--alert", action="store_true", help="it cannot wait until they look: their terminal shows it over whatever they do, if they let you. For what they have to know now")
    al = sub.add_parser("alerts", help="the alerts that you sent, each with when it was seen, and those for you")
    al.add_argument("--wait", type=int, metavar="N", help="wait until alert N was seen, say when, and end; `--timeout` says how long at most")
    ml = sub.add_parser("mail", help="the letters you may read since --since, or a conversation whole")
    ml.add_argument("--since", type=int, default=0)
    ml.add_argument("--about", default="")
    ml.add_argument("--wait", action="store_true", help="wait until there is one that is unread, say it, and end: run in the "
                                                        "background, it brings its reader back when a letter comes")
    ho = sub.add_parser("hand-over", help="put a new session core in this one's place, in the same process")
    ho.add_argument("core", help="a session's core, built")
    ho.add_argument("why")
    ap = sub.add_parser("approvals",
                        help="what waits for the person, and what is decided; the seed; a wait")
    ap.add_argument("what", choices=["list", "seed-running", "wait"])
    ap.add_argument("name", nargs="?", default="",
                    help="for wait: the piece's or weave's name, core, or seed; "
                         "for seed-running: why")
    wh = sub.add_parser("who", help="who is here: guests, pieces and weaves; or what one of them is, and what it may say")
    wh.add_argument("name", nargs="?", default="")
    lg = sub.add_parser("log", help="the shared log's last entries, or: find <words>, show <n>, follow, note <words>")
    lg.add_argument("what", nargs="*")
    lg.add_argument("--of", default="", help="a person's own log, for them and its readers")
    lg.add_argument("--since", type=int, default=-1, help="the entries after this number")
    hd = sub.add_parser("hold", help="a person's word: turn an agent away, or all of them, until it is lifted")
    hd.add_argument("name")
    hd.add_argument("why", nargs="*")
    sub.add_parser("lift", help="a person's word: lift a hold or a denial. On Linux the session's dialog asks whether it is to be; on Windows it is root's, and this says how").add_argument("name")
    pr = sub.add_parser("presses", help="whether the session's dialog on Linux takes what a program presses in it; `allow` is a person's word that they have seen its warning, and `refuse` takes that back")
    pr.add_argument("how", nargs="?", default="", choices=["", "allow", "refuse"])
    sub.add_parser("map", add_help=False, help="a question to the source of a program, for which no session is needed: `map -h`").add_argument("words", nargs=argparse.REMAINDER)
    sub.add_parser("take-pass", help="put a pass the person made into this account's own folder").add_argument("file")
    sd = sub.add_parser("shutdown", help="end the session; its keeper starts it again")
    sd.add_argument("why")
    for each in sub.choices.values():  # who one is, and how long to wait, may also stand behind the command
        for option, kind in (("--home", str), ("--as", str), ("--credential", str), ("--timeout", float)):
            each.add_argument(option, dest="who" if option == "--as" else None, type=kind, default=argparse.SUPPRESS, help=argparse.SUPPRESS)
    return p


def lines():
    """The commands there are, by their names."""
    return [name for action in parser()._subparsers._group_actions for name in action.choices]


def run(c, args):
    """Ask what `args` says over the connection `c`, printing the answer; exits as `main` does."""
    t = args.timeout
    if args.command == "status":
        s = ask(c, "living.AskStatus", {}, t)
        print("session %s, pid %d, since %s (%s), %s" % (s["home"], s["pid"], s["started"], s["loom"],
                                                   "developer mode" if s["developer"] else "asks a person"))
        print("guests connected: %s" % (", ".join(s["guests"]) or "none"))
        for w in s.get("weaves", []):
            print("  weave %s" % w)
        for x in s["pieces"]:
            flags = [f for f, on in (("paused", x["paused"]), ("resting", x["rests"]),
                                     ("watched", x["watched"]), ("hidden", not x["shown"])) if on]
            print("  %-14s step %-8d %-8s %s%s" % (x["name"], x["step"], x["owner"], " ".join(flags),
                                                   ("  TROUBLE: " + x["trouble"]) if x["trouble"] else ""))
    elif args.command == "load":
        print(said(ask(c, "living.Load", {"name": args.name, "path": os.path.abspath(args.path),
                                          "assets": os.path.abspath(args.assets) if args.assets else "", "watch": args.watch}, t)))
    elif args.command == "reload":
        path = os.path.abspath(args.path) if args.path else ""
        print(said(ask(c, "living.Reload", {"name": args.name, "path": path}, t)))
    elif args.command in ("unload", "close"):
        print(said(ask(c, "living.Unload", {"name": args.name}, t)))
    elif args.command == "apps":
        print(ask(c, "living.LookApps", {"name": args.name}, t)["words"].rstrip("\n"))
    elif args.command == "get":
        print(said(ask(c, "living.Get", {"name": args.name}, max(t, 3600.0))).rstrip("\n"))
    elif args.command == "take":
        path = args.path if "://" in args.path else os.path.abspath(args.path)
        print(said(ask(c, "living.Take", {"path": path}, max(t, 300.0))))
    elif args.command == "launch":
        print(said(ask(c, "living.Launch", {"name": args.name}, t)))
    elif args.command == "back":
        print(said(ask(c, "living.Back", {"name": args.name, "as_it_was": args.as_it_was}, t)))
    elif args.command == "move":
        to = args.to if args.to == "back" else os.path.abspath(args.to)
        print(said(ask(c, "living.Move", {"name": args.name, "to": to, "now": args.now is not None}, max(t, 120.0))))
    elif args.command == "live":
        if args.path in ("back", "keep"):
            print(said(ask(c, "living.EndLive", {"name": args.name, "n": int(args.to or 0), "keep": args.path == "keep", "sure": args.sure, "all": args.all}, t)))
        elif args.path == "give":
            print(said(ask(c, "living.GiveSettings", {"name": args.name, "as": args.to or "", "only": " ".join(args.only)}, t)))
        elif args.path == "lay":
            print(said(ask(c, "living.LaySettings", {"name": args.name, "path": os.path.abspath(args.to or "")}, t)))
        elif args.path and args.to is not None:
            print(said(ask(c, "living.ChangeLive", {"name": args.name, "path": args.path, "to": args.to, "sure": args.sure}, t)))
        else:
            a = ask(c, "living.LookLive", {"name": args.name, "seen": "", "colour": ""}, t)
            for f in a["fields"]:
                if not args.path or f["path"].startswith(args.path):
                    may = ("one of " + ", ".join(f["names"]) if f["names"] else "%s to %s" % (f["low"], f["high"]) if f["low"] else "")
                    print("%s%-*s %-14s %s%s%s%s" % ("  " * f["deep"], max(1, 24 - 2 * f["deep"]), f["name"], f["kind"], f["value"], "   (%s)" % may if may else "", "   (changed live by %s)" % f["by"] if f["by"] else "", "   (fixed: %s)" % f["why"] if f["why"] else ""))
            for x in a["changed"]:
                print("changed live: %d. %s%s was %s, set to %s by %s at %s%s" % (x["n"], "" if args.name else x["name"] + ": ", x["path"], x["was"], x["now"], x["by"], x["at"], "; " + x["state"] if x["state"] else ""))
            if a["words"]:
                print(a["words"])
            if a["more"]:
                print("(there is more than is shown)")
    elif args.command == "trust":
        print(said(ask(c, "living.Trust", {"name": args.name, "back": args.back == "back"}, t)))
    elif args.command == "drop":
        print(said(ask(c, "living.Drop", {"name": args.name, "keep": args.keep, "delete_kept": args.delete_kept}, t)))
    elif args.command == "load-weave":
        print(said(ask(c, "living.LoadWeave", {"name": args.name, "path": os.path.abspath(args.path),
                                               "role": args.role, "watch": args.watch}, t)))
    elif args.command == "unload-weave":
        print(said(ask(c, "living.UnloadWeave", {"name": args.name}, t)))
    elif args.command == "do":
        a = ask(c, "living.Do", {"piece": args.piece, "doing": args.doing}, t)
        now = next((x for x in ask(c, "living.AskStatus", {}, t)["pieces"] if x["name"] == a["piece"]), None)
        if now and (now["paused"] or not now["shown"]):
            print("given to %s, which has not seen it: %s goes on with it" % (a["piece"], "it is paused, and `drive %s play` or `step`" % a["piece"] if now["paused"] else
                                                                           "its window is put away, and `drive %s show`" % a["piece"]))
        else:
            print("done: %s saw it at step %d" % (a["piece"], a["step"]))
    elif args.command == "drive":
        print(said(ask(c, "living.Drive", {"piece": args.piece, "what": args.what}, t)))
    elif args.command == "picture":
        a = ask(c, "living.TakePicture", {"piece": args.piece}, t)
        at = a["file"]
        if args.copy:
            try:
                at = os.path.abspath(shutil.copy(at, args.copy))
            except OSError as e:
                print("guest: the picture is in %s, and could not be copied to %s: %s" % (at, args.copy, e.strerror or e), file=sys.stderr)
                sys.exit(1)
        print("%s  %dx%d, step %d" % (at, a["width"], a["height"], a["step"]))
    elif args.command == "read":
        a = ask(c, "living.Read", {"piece": args.piece}, t)
        for w in a["words"]:
            print(w["text"])
    elif args.command == "notes":
        a = ask(c, "living.ReadNotes", {"piece": args.piece, "since": args.since}, t)
        for x in a["notes"]:
            print("%s %s%s: %s" % (x["at"], "TROUBLE " if x["trouble"] else "", x["piece"] or "session", x["words"]))
        if not a["notes"]:
            print("(nothing is noted%s%s)" % (" of '%s'" % args.piece if args.piece else "", " since then" if args.since > 0 else ": `who` says who is here"))
        print("(next: --since %d)" % a["next"])
    elif args.command == "keep":
        print(said(ask(c, "living.Keep", {}, t)))
    elif args.command == "shutdown":
        print(said(ask(c, "living.Shutdown", {"why": args.why}, t)))
    elif args.command == "who":
        a = ask(c, "living.Who", {"name": args.name}, t)
        for x in a["all"]:
            print(someone_text(x, bool(args.name)))
        if a["words"]:
            print(a["words"])
    elif args.command == "hold":
        print(said(ask(c, "living.Hold", {"name": args.name, "why": " ".join(args.why)}, t)))
    elif args.command == "lift":
        print(said(ask(c, "living.Lift", {"name": args.name}, max(t, 900.0))))
    elif args.command == "presses":
        print(said(ask(c, "living.Presses", {"how": args.how}, t)))
    elif args.command == "log":
        return read_log(c, args, t)
    elif args.command == "approvals":
        if args.what == "list" and args.name:
            print("guest: approvals list has them all; `approvals wait %s` waits for the answer about one" % args.name, file=sys.stderr)
            sys.exit(2)
        if args.what == "list":
            print(said(ask(c, "living.LookApprovals", {}, t)).rstrip())
        elif args.what == "seed-running":
            print(said(ask(c, "living.AskSeed", {"why": args.name}, t)))
        else:
            if not args.name:
                print("guest: approvals wait wants a name", file=sys.stderr)
                sys.exit(2)
            print(said(ask(c, "living.AwaitApproval", {"name": args.name}, t)))
    elif args.command in ("store-put", "store-get", "store-keys", "store-drop"):
        shape, fields = {
            "store-put": ("living.store.Put", lambda: {"key": args.key, "value": args.value, "shape": "", "tag": 0}),
            "store-get": ("living.store.Get", lambda: {"key": args.key, "tag": 0}),
            "store-keys": ("living.store.Keys", lambda: {"prefix": args.prefix, "tag": 0}),
            "store-drop": ("living.store.Drop", lambda: {"key": args.key, "tag": 0}),
        }[args.command]
        try:
            a = c.call(shape, fields(), role="living.store", timeout=t)
        except (client.NotAnswered, client.SendRefused, client.DispatchRefused, client.UnknownShape) as e:
            print("not answered: %s" % e, file=sys.stderr)
            sys.exit(1)
        if a.shape == "living.store.Got":
            print(a["value"] if a["state"] == "found" else "nothing is kept under '%s'" % args.key if a["state"] == "absent" else "%s %s" % (a["state"], a["words"]))
            if a["state"] == "found":
                print("(%s; written by %s at %s)" % (a["shape"] or "no shape", a["writer"], a["at"]), file=sys.stderr)
        elif a.shape == "living.store.KeyList":
            print("\n".join(a["keys"]) if a["keys"] else "(none) " + a["words"])
        else:
            print(a["words"] if a["ok"] else "refused: " + a["words"])
            if not a["ok"]:
                sys.exit(1)
    elif args.command == "hand-over":
        print(said(ask(c, "living.HandOver", {"why": args.why, "core": os.path.abspath(args.core)}, t)))
    elif args.command == "mail" and args.wait:
        class There(Exception):
            pass

        def heard(waiting, letter):
            if waiting or letter:
                raise There
        try:
            listen(c, True, heard)
        except There:
            pass
        me = (args.who or os.environ.get("GUEST_AS") or "").lower()
        for x in c.call("living.mail.Take", {"since": -1, "about": "", "tag": 0}, role="living.mail", timeout=t)["letters"]:
            if x["from"].lower() != me:  # one's own are taken with them, and are no news
                print(letter_text(x))
        print("(answer with `post <name> \"<words>\"`: nothing else reaches them. Wait again to hear the next.)")
    elif args.command == "alerts":
        try:
            a = c.call("living.mail.LookAlerts", {"hears": args.wait is not None, "tag": 0}, role="living.mail", timeout=t)
        except (client.NotAnswered, client.SendRefused, client.DispatchRefused, client.UnknownShape) as e:
            print(NONE_YET if isinstance(e, client.UnknownShape) else "not answered: %s" % e, file=sys.stderr)
            sys.exit(1)
        if args.wait is not None:
            sys.exit(wait_for_seen(c, args.wait, a["all"], t))
        for x in a["all"]:
            print("#%d %s  %s -> %s: %s  [%s]" % (x["n"], x["at"], x["from"], x["to"], x["text"].split("\n")[0][:80], "seen " + x["seen"] if x["seen"] else "not seen yet"))
        if not a["all"]:
            print("(no alerts%s)" % (": " + a["words"] if a["words"] else ""))
    elif args.command in ("post", "mail"):
        if args.command == "post":
            shape = "living.mail.PostAlert" if args.alert else "living.mail.Post"
            fields = {"to": args.to, "about": args.about, "text": " ".join(args.text), "tag": 0}
        else:
            shape, fields = "living.mail.Take", {"since": args.since, "about": args.about, "tag": 0}
        try:
            a = c.call(shape, fields, role="living.mail", timeout=t)
        except (client.NotAnswered, client.SendRefused, client.DispatchRefused,
                client.UnknownShape) as e:
            print(OLDER if shape == "living.mail.PostAlert" and isinstance(e, client.UnknownShape) else "not answered: %s" % e, file=sys.stderr)
            sys.exit(1)
        if args.command == "post":
            print(a["words"] if a["ok"] else "refused: " + a["words"])
            if not a["ok"]:
                sys.exit(1)
        else:
            for x in a["letters"]:
                print(letter_text(x))
            if a["words"]:
                print(a["words"])
            if not a["letters"]:
                print("(no letters%s%s)" % (" on %s" % args.about if args.about else "", " since then" if args.since > 0 else ""))
            print("(next: --since %d)" % a["next"])
    return 0


NONE_YET = "the session that runs is from before there were alerts, and `restart` in the terminal begins the newer one"
OLDER = "nothing was sent: %s. Without `--alert` it goes as a letter" % NONE_YET


def wait_for_seen(c, n, all_, seconds):
    """Say when alert `n` was seen by each whom it names: 0, or 1 when that was not within the time."""
    of = {x["to"].lower(): x["seen"] for x in all_ if x["n"] == n}
    if not of:
        print("there is no alert %d of yours: `alerts` lists them" % n, file=sys.stderr)
        return 1
    until = time.monotonic() + seconds
    while not all(of.values()) and time.monotonic() < until:
        c.poll(min(5.0, max(0.1, until - time.monotonic())))
        while c.unsolicited:
            shape, _, fields = c.decode(c.unsolicited.popleft().payload)
            if shape == "living.mail.AlertSeen" and fields["n"] == n:
                of[fields["by"].lower()] = fields["at"]
        if c.channel.closed:
            raise Disconnected("the session closed its door")
    for who, seen in of.items():
        print("alert %d: %s" % (n, "%s saw it, %s" % (who, seen) if seen else "%s has not seen it yet" % who))
    return 0 if all(of.values()) else 1


def someone_text(x, whole):
    """One of those who are here, as a line; `whole`: with all that is known of it."""
    line = "%-14s %-8s %s%s" % (x["name"], x["kind"], ("%s's " % x["owner"]) if x["owner"] else "", "" if x["here"] else "(not here now)")
    if x["held"]:
        line += "  HELD: " + x["held"]
    if whole:
        line += "".join("\n  %s: %s" % (k, x[f]) for k, f in (("may say", "says"), ("build", "build"), ("from", "file")) if x[f])
    return line.rstrip()


def entry_text(e):
    return "#%d %s %s%s%s" % (e["n"], e["at"], "TROUBLE " if e["trouble"] else "", "[%s] " % e["by"] if e["by"] else "", e["words"])


def read_log(c, args, t):
    """`log ...`: which log it is comes first, so that nobody takes one for the other."""
    what, rest = (args.what or [""])[0], " ".join(args.what[1:])
    most = 30
    if what.isdigit():
        most, what = int(what), ""
    if what not in ("", "find", "show", "follow", "note") or (what in ("", "follow") and rest):
        print("guest: log [<how many>] | find <words> | show <n> | follow | note <words>", file=sys.stderr)
        return 2
    if (what in ("find", "note") and not rest) or (what == "show" and not rest.isdigit()):
        print("guest: log %s wants %s" % (what, "a number" if what == "show" else "words"), file=sys.stderr)
        return 2

    def of_log(shape, fields):
        try:
            a = c.call(shape, dict(fields, of=args.of, tag=0), role="living.log", timeout=t)
        except (client.Refused, client.NotAnswered, client.SendRefused, client.DispatchRefused, client.UnknownShape) as e:
            print("not answered: %s" % e, file=sys.stderr)
            sys.exit(1)
        if not a["ok"]:
            print("refused: " + a["words"])
            sys.exit(1)
        return a
    if what == "note":
        print("kept: " + entry_text(of_log("living.log.Write", {"words": rest})["entries"][0]))
        return 0
    if what == "show":
        a = of_log("living.log.Show", {"n": int(rest)})
    else:
        a = of_log("living.log.Look", {"words": rest if what == "find" else "", "since": args.since, "most": most})
    print("(%s)" % ("the shared log" if not args.of else "%s's own log" % args.of))
    for e in a["entries"]:
        print(entry_text(e))
    if not a["entries"]:
        print("(nothing)")
    while what == "follow":
        sys.stdout.flush()
        time.sleep(1.0)
        a = of_log("living.log.Look", {"words": "", "since": a["next"], "most": 100})
        for e in a["entries"]:
            print(entry_text(e))
    if what != "show":
        print("(next: --since %d)" % a["next"])
    return 0


def letter_text(x):
    """One letter as a line or more: its number, when, who to whom, its conversation, its words."""
    about = " on %s" % x["about"] if x["about"] else ""
    return "#%d %s %s -> %s%s: %s" % (x["n"], x["at"], x["from"], x["to"], about, x["text"])


def take_pass(file):
    """The pass, moved into this account's own folder and tried. It is taken from where it lay last, so that
    one that did not arrive is still there."""
    try:
        with open(file, encoding="utf-8") as f:
            p = json.load(f)
        name = p["name"]
        if not (name and p["listen"] and p["credential"]) or os.path.basename(name) != name:
            raise ValueError("it is no pass")
    except (OSError, ValueError, KeyError, TypeError) as e:
        print("guest: %s is no pass this account can read (%s)" % (file, e), file=sys.stderr)
        return 1
    if not system.WINDOWS:
        p.setdefault("of", os.stat(file).st_uid)  # whoever made it: the session it lets in to is theirs (where.its_door)
    to = where.pass_file(name)
    system.made_private(to, json.dumps(p, indent=2))
    print("the pass of '%s' is in %s" % (name, to))
    try:
        if os.path.normcase(os.path.abspath(file)) != os.path.normcase(os.path.abspath(to)):
            os.remove(file)
    except OSError as e:
        print("guest: %s could not be taken away (%s): take it away yourself, since who reads it comes in as '%s'" % (file, e, name), file=sys.stderr)
        return 1
    return main(["--as", name, "status"])


def ask_the_map(words):
    """What the source of a program says to a question (kit/map), with no session asked."""
    sys.path.insert(0, os.path.join(where.REPO, "kit", "map"))
    import map as asks
    return asks.main(words)


def main(argv=None):
    args = parser().parse_args(argv)
    if args.command == "map":
        return ask_the_map(args.words)
    if args.command == "take-pass":
        return take_pass(args.file)
    c = connect(args)
    try:
        return run(c, args)
    except (Disconnected, OSError) as e:
        print("guest: the session closed its door while it was asked (%s); it may be putting a new core in, or "
              "ending" % (str(e) or type(e).__name__), file=sys.stderr)
        return 3
    finally:
        c.close()


if __name__ == "__main__":
    sys.exit(main())
