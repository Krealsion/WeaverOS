"""agent: what an agent's Loom MCP does, apart from speaking MCP (loom_mcp.py speaks it).

One `Agent` is one agent (`ada`, `grace`, ...) in its own checkout. It holds a
guest connection to each Loom it speaks to, kept open between asks: the shared session, its own
Loom, or any other home. Everything it does is said as one line (`Agent.send`), in the words the
terminal and the guest tool already use, after the aliases have made common phrases into lines.

    learn [<about what>]                             what this is, how one looks around and makes an application
    status | apps [<name>] | launch <name> | close <name>    what is open, and what is installed
    read <piece> | picture <piece> [<copy.png>] | notes [<piece>]    the words in its window, a picture, what went wrong
    do <piece> "click:Count one more" click:80,40 type:words press:Enter ...    used as a player does
    send @<role> <Shape> [field=value | value]...   a word to whoever holds the role (Loom's own
    ask @<role> <Shape> [field=value | value]...    address grammar); ask waits for the answer. A list is
                                  field=[one "and another"]
    tell <who>[,<who>] [--alert] [on <conversation>:] <words>  a letter by the session's mail; with --alert it calls them
                                                     now, over whatever they do, if they let you
    alerts                                           the alerts you sent, each with when it was seen
    mail [all] [on <conversation>]                   the letters since you last looked
    talk [all | read <note>]                         the talk notes since you last looked
    lock [take <why> | release]                      the shared session's lock
    keep plan|open|decision|note <name>: <words>     the context house, kept in your own Loom
    done <name>                                      take an open item out of the house
    log [N] [trouble] [<words>] | find <words> | show <n> | note <words>     the shared log
    report [toc | read|edit|append <section> | of <who>]    your report; `docs new` begins it
    docs [list | toc <doc> | read <doc>[#<section>] | search <words> | ...]  the manuals
    universe make <name> [...] | list | status|start|stop|drop <name>        a copy of the session, apart
    map who|cost|silent|message|touches <what> [--in <folder>]    a question to the source of a program: `map -h`
    missing <what you needed>                        what this tool lacks, counted for everyone
    loom start [windowed] | stop | status | update    your own Loom, kept apart by the keeper
    alias <phrase> = <line>                          a phrase of your own, kept in your own Loom
    on shared|own|<home> <line>                      say a line to another Loom than the shared one

and any other line of the guest tool (guest.py), as that spells it. `context()` is the context house: who you are, what to read first, what you keep, what is new in
mail and talk, the lock, the session, and the top of your report, for after a compaction.
"""

import contextlib
import difflib
import io
import json
import os
import re
import shlex
import shutil
import socket
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..", "guest")))
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..")))
import system  # noqa: E402
import where  # noqa: E402

where.use_loom_client()

import guest  # noqa: E402
from loom_session import client, values  # noqa: E402
from loom_session.wire import Disconnected  # noqa: E402

#: What a kept connection raises when its Loom went away (ended, started again by its keeper,
#: handed to a new core): the ask is made once more, on a new connection.
GONE = (Disconnected, OSError)
#: What an ask ends with that nobody answered, though the session is there: in words, each of them.
NOT_ANSWERED = (client.NotAnswered, client.SendRefused, client.DispatchRefused, client.UnknownShape)

SHARED_HOME = where.HOME
#: Where the ports of the agents' own Looms begin; the shared session's is 7766.
FIRST_PORT = 7781
ONLY_SHARED = ("this server was started with --shared-only: it reaches the shared session and no other, "
               "where the person decides what runs")
CONTEXT_KINDS = ("plan", "open", "decision", "note")


#: The lines there are, for whoever asks: as this file's first words have them.
LINES = (__doc__.partition("lines.\n\n")[2].partition("\n\n")[0] + "\n    and: %s\n`<line> -h` says what one takes, as `load -h`." %
         ", ".join(n for n in guest.lines() if not re.search(r"\b%s\b" % n, __doc__.partition("lines.\n\n")[2].partition("\n\n")[0])))
#: The page for who has never been here (learn.md), by its name as a doc.
LEARN = "kit/mcp/learn.md"
#: How a line for a shell begins, which a small model says here too.
SHELL = ("python", "python3", "py", "cmd", "powershell", "pwsh", "bash", "sh", "cd", "ls", "dir", "cat", "mkdir", "git", "npm", "pip", "winget", "sudo")


class Said(Exception):
    """A line that could not be said, with why, in words."""


def _word(line, i, ends):
    """The word that begins at `i`, its "quoted parts" whole: the word, and where it ends."""
    out, quote = "", False
    while i < len(line) and (quote or line[i] not in ends):
        if line[i] == '"':
            quote = not quote
        else:
            out += line[i]
        i += 1
    return out, i


def _arguments(line):
    """What stands behind a shape, as [(field or "", its words, whether they were in brackets)]:
    `since=3`, `"some words"`, `doing=[press:Space "click:Count one more"]`."""
    out, i = [], 0
    while True:
        while i < len(line) and line[i].isspace():
            i += 1
        if i == len(line):
            return out
        named = re.compile(r"(\w+)=").match(line, i)
        i = named.end() if named else i
        words, listed = [], line[i:i + 1] == "["
        if listed:
            i += 1
            while line[i:i + 1] != "]":
                if i >= len(line):
                    raise Said("a list begins with [ in that line, and no ] ends it")
                if line[i].isspace():
                    i += 1
                    continue
                word, i = _word(line, i, " \t\r\n]")
                words.append(word)
            i += 1
        else:
            word, i = _word(line, i, " \t\r\n")
            words.append(word)
        out.append((named.group(1) if named else "", words, listed))


KINDS = {values.INT: "a whole number", values.FLOAT: "a number", values.TEXT: "words", values.BOOL: "true or false", values.BYTES: "bytes"}


def _kind(t):
    return "a list of " + _kind(t.element) if t.kind == values.LIST else KINDS.get(t.kind) or "a " + t.label()


def takes(schema):
    """What a shape takes, as a line says it: `piece=<words> doing=[<words> ...]`."""
    return " ".join("%s=%s" % (f.name, "[<%s> ...]" % _kind(f.type.element) if f.type.kind == values.LIST else "<%s>" % _kind(f.type))
                    for f in schema.fields) or "nothing"


def fields_of(schema, line):
    """The fields of a shape as a line says them: each by its name, or by its place where it is not named. A list is
    said in brackets, or a word at a time."""
    def one(f, t, word):
        if t.kind == values.TEXT:
            return word
        if t.kind == values.BYTES:
            return word.encode("utf-8")
        if t.kind == values.INT and re.fullmatch(r"[-+]?\d+", word):
            return int(word)
        if t.kind == values.FLOAT and re.fullmatch(r"[-+]?(\d+\.?\d*|\.\d+)(e[-+]?\d+)?", word, re.I):
            return float(word)
        if t.kind == values.BOOL and word.lower() in ("true", "false", "yes", "no"):
            return word.lower() in ("true", "yes")
        if t.kind not in KINDS:
            raise Said("`%s` of %s is %s, which has fields of its own, and a line cannot say those" % (f.name, schema.name, _kind(t)))
        raise Said("`%s` of %s is %s, not '%s'" % (f.name, schema.name, _kind(t), word))
    fields, last = {}, None
    for name, words, listed in _arguments(line):
        f = schema.by_name.get(name) if name else next((f for f in schema.fields if f.name not in fields), last)
        if f is None:
            raise Said("%s has no %s: it takes %s" % (schema.name, "field '%s'" % name if name else "more fields, for '%s'" % words[0], takes(schema)))
        if f.type.kind == values.LIST:
            fields.setdefault(f.name, []).extend(one(f, f.type.element, w) for w in words)
            last = None if name else f  # what follows with no name of its own, and no other field, goes there too
        elif listed or f.name in fields:
            raise Said("`%s` of %s is %s, and there is more than one of it" % (f.name, schema.name, _kind(f.type)))
        else:
            fields[f.name] = one(f, f.type, words[0])
    missing = [f.name for f in schema.fields if f.required and f.name not in fields]
    if missing:
        raise Said("%s wants %s too: it takes %s" % (schema.name, " and ".join("`%s`" % n for n in missing), takes(schema)))
    return fields


def _tokens(line):
    """Split on spaces, keeping "quoted words" whole, and saying which tokens were quoted."""
    out, cur, quote, started, quoted = [], "", False, False, False
    for ch in line:
        if ch == '"':
            quote, started, quoted = not quote, True, True
            continue
        if not quote and ch in " \t":
            if started:
                out.append((cur, quoted))
            cur, started, quoted = "", False, False
            continue
        cur += ch
        started = True
    if started:
        out.append((cur, quoted))
    return out


class Aliases(object):
    """Phrases made into lines. A line of an aliases file is `phrase = line`: `{name}` in the
    phrase takes one word, `{name...}` the rest, and the line says them back where it names them.
    Case and a closing ?, ! or . do not count. The first phrase that fits is taken, and the line it
    makes is looked at again (at most 8 times), so an alias may say another."""

    def __init__(self):
        self.rows = []  # (phrase, line, pattern, where)

    def add(self, phrase, line, where):
        rx, names = "", []
        for part in re.split(r"(\{\w+(?:\.\.\.)?\})", phrase.strip().lower()):
            if part.startswith("{") and part.endswith("}"):
                name = part[1:-1]
                if name.endswith("..."):
                    rx += r"(?P<%s>.+)" % name[:-3]
                else:
                    rx += r"(?P<%s>\S+)" % name
                names.append(name)
            else:
                rx += re.escape(part)
        rx = re.sub(r"(\\ )+", r"\\s+", rx)
        self.rows.append((phrase.strip(), line.strip(), re.compile(r"^" + rx + r"$", re.I), where))

    def read(self, path, where):
        try:
            with open(path, encoding="utf-8") as f:
                for row in f:
                    row = row.strip()
                    if not row or row.startswith("#") or " = " not in row:
                        continue
                    phrase, line = row.split(" = ", 1)
                    with contextlib.suppress(re.error):  # one that cannot be a phrase stops no other
                        self.add(phrase, line, where)
        except OSError:
            pass

    def expand(self, line):
        seen = []
        for _ in range(8):
            whole = line.strip()
            for phrase, out, rx, _where in self.rows:
                # What the last `{rest...}` takes keeps its question mark; a phrase that ends in words
                # of its own is found without one.
                m = rx.match(whole if phrase.endswith("...}") else whole.rstrip("?!.").strip())
                if m:
                    new = out
                    for k, v in m.groupdict().items():
                        new = new.replace("{%s...}" % k, v).replace("{%s}" % k, v)
                    if new == line:
                        return line, seen
                    seen.append(phrase)
                    line = new
                    break
            else:
                return line, seen
        return line, seen


class Loom(object):
    """One Loom this agent speaks to, by its home: its door, and a guest connection kept open."""

    def __init__(self, home, who, credential=None):
        self.home, self.who, self.credential = home, who, credential
        self.c = None

    def connection(self):
        if self.c is not None and not self.c.channel.closed:
            return self.c
        self.close()
        args = guest.parser().parse_args(["--home", self.home, "--as", self.who, "status"])
        args.credential = self.credential
        out, code = _caught(lambda: guest.connect(args))
        if not isinstance(code, client.Connection):
            raise Said(out.strip() or "no door is open at %s" % self.home)
        self.c = code
        return self.c

    def close(self):
        if self.c is not None:
            with contextlib.suppress(Exception):
                self.c.close()
        self.c = None

    def guest_line(self, argv, timeout=30.0):
        """A guest.py command, as guest.py spells it, over the kept connection: what it printed."""
        said, args = _caught(lambda: guest.parser().parse_args(["--home", self.home, "--as", self.who, "--timeout", str(timeout)] + argv))
        if args == 0:  # `read -h`
            return said.strip(), True
        if isinstance(args, int):  # no line of the guest tool's: what is wrong with it is the last thing it said
            why = said.strip().splitlines()[-1].partition("error: ")[2]
            meant = difflib.get_close_matches(argv[0], guest.lines(), 1)  # Python says it itself from 3.15 on
            raise Said("%s: %s; `%s -h` says what it takes" % (" ".join(argv), why, argv[0]) if argv[0] in guest.lines() else
                       "WeaverOS does not know '%s'%s; `learn` says how one begins, and `help` which lines there are" % (argv[0], ": '%s', maybe?" % meant[0] if meant else ""))
        for attempt in (1, 2):
            c = self.connection()
            try:
                out, code = _caught(lambda: guest.run(c, args))
            except GONE:
                if attempt == 2:
                    raise Said("the Loom at %s went away while it was asked" % self.home)
                self.close()
                continue
            if code in (0, None) or attempt == 2 or not c.channel.closed:
                return out.rstrip(), code in (0, None)
            self.close()  # the connection went while it was asked: once more, on a new one
        return out.rstrip(), False

    def call(self, shape, fields, role, timeout=30.0, fire=False):
        for attempt in (1, 2):
            c = self.connection()
            try:
                if fire:
                    return c.ask(shape, fields, role=role, fire=True)
                return c.call(shape, fields, role=role, timeout=timeout)
            except GONE:
                self.close()
                if attempt == 2:
                    raise Said("the Loom at %s went away while it was asked" % self.home)


def _json_at(path):
    try:
        with open(path, encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError):
        return None


def _caught(fn):
    """Run fn, keeping what it printed and how it ended: (printed, its value or exit code)."""
    out = io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
        try:
            value = fn()
        except SystemExit as e:
            value = e.code if e.code is not None else 0
    return out.getvalue(), value


class Agent(object):
    def __init__(self, who, checkout, shared=SHARED_HOME, own=None, own_port=None, shared_only=False):
        self.who = who
        self.shared_only = shared_only  # it starts and reaches no session but the shared one
        self.borrowed = False  # the checkout is the one this file is in, as it has none of its own
        self.checkout = os.path.abspath(checkout)
        self.shared = shared
        # Come in by a pass, from another Windows account: what it keeps is in this account's own folder,
        # since the checkout it reads may not be its to write in.
        self.by_pass = bool(where.pass_of(who, shared))
        if self.by_pass:
            os.makedirs(shared, exist_ok=True)
        # So it is where WeaverOS was handed out built: a newer one takes the place of that whole folder.
        self.handed_out = bool(where._beside("session", self.checkout))
        self.own = os.path.abspath(own or (os.path.join(where.DATA, "own", who) if self.by_pass or self.handed_out else os.path.join(self.checkout, ".own", who)))
        self.own_port = own_port or self._own_port()
        self.looms = {}
        self.owes = None  # where somebody hands the answers on (loom_mcp.py): what is to be marked as read then, as [(how, what)]
        self.back = {}  # by home: letters that the session counts as handed over, and that were not yet
        self.aliases = Aliases()
        self.aliases.read(os.path.join(HERE, "aliases.txt"), "shared")
        self.aliases.read(os.path.join(self.own, "aliases.txt"), "own")

    # ---- where things are ---------------------------------------------------------------------

    def _own_port(self):
        """The port this agent's own Loom listens on, apart from the shared session's: the one its
        guests file says, or, before there is one, the first from FIRST_PORT nobody listens on."""
        kept = _json_at(os.path.join(self.own, "guests.json"))
        if kept and str(kept.get("listen", "")).isdigit():
            return int(kept["listen"])
        for port in range(FIRST_PORT, FIRST_PORT + 60):
            with socket.socket() as s:
                try:
                    s.bind(("127.0.0.1", port))
                    return port
                except OSError:
                    continue
        return FIRST_PORT

    def home_of(self, name):
        if name in ("", "shared"):
            return self.shared
        if self.shared_only:
            raise Said(ONLY_SHARED)
        if name == "own":
            return self.own
        universe = os.path.join(self.checkout, ".universes", name)
        if os.path.isfile(os.path.join(universe, "universe.json")):
            return universe  # a universe of this agent's, by its name
        if not os.path.isdir(name):
            raise Said("there is no universe called '%s', and no session's home: a line goes to `own`, to `shared`, to a universe that "
                       "`universe list` names, or to a home by its path" % name)
        return os.path.abspath(name)

    def loom(self, name="shared"):
        home = self.home_of(name)
        if home not in self.looms:
            credential = self._own_credential() if home == self.own else None
            self.looms[home] = Loom(home, self.who, credential)
        return self.looms[home]

    def _seen_path(self):
        return os.path.join(self.own, "seen.json")

    def _seen(self):
        try:
            with open(self._seen_path(), encoding="utf-8") as f:
                return json.load(f)
        except (OSError, ValueError):
            return {}

    def _keep_seen(self, seen):
        system.private_folder(self.own)
        with open(self._seen_path(), "w", encoding="utf-8") as f:
            json.dump(seen, f, indent=1)

    # ---- one line -----------------------------------------------------------------------------

    def send(self, line, home="shared", text=None):
        """Say one line; what came back, in words. A line that cannot be said raises Said. text:
        words of many lines the line writes (`docs new|edit|append|add`, `report`, `talk write`, `tell`)."""
        # As a small model says it that was told of `learn`, and of the tool send: with the marks, or the tool's name before it.
        line = re.sub(r"^send\s+(?=[a-z])", "", line.strip().strip("`").strip())
        line, through = self.aliases.expand(line)
        lead = ("(%s: %s)\n" % (" -> ".join(through), line)) if through else ""
        m = re.match(r"^on\s+(\S+)\s+(.+)$", line, re.S)
        if m:
            home, line = m.group(1), m.group(2)
        first = line.split(None, 1)[:1]
        if first == ["docs"]:
            return lead + self.docs(line[4:], text)
        if first == ["report"]:
            return lead + self.report(line[6:], text)
        if line.split(None, 2)[:2] in (["talk", "write"], ["talk", "draft"]):
            return lead + self.talk_write(line.split(None, 2)[1], line.split(None, 2)[2:] and
                                          line.split(None, 2)[2] or "", text)
        if (text or "").strip():
            if first != ["tell"]:  # left out without a word, it would be thought said
                raise Said("`text` goes with `tell`, `talk write`, `report` and `docs`, and `%s` has no use for it: nothing was done" % line)
            line += "\n" + text.strip()
        return lead + self._said(line, home)

    def _in_a_clone(self, instead):
        """For what agents write in the clone that they build in: there is none where WeaverOS was handed out built."""
        if self.handed_out:
            raise Said("that is for agents that work in a clone of WeaverOS, and this is WeaverOS as it was handed out, whose whole folder a newer one takes the place of. " + instead)

    def docs(self, rest, text=None):
        """The checkout's manuals (docs.py): misses counted in the shared session's home, one
        count for every agent."""
        if rest.split()[:1] and rest.split()[0] in ("new", "edit", "append", "add"):
            self._in_a_clone("`keep note <name>: <words>` keeps something for you")
        from docs import Docs, DocsSaid  # noqa: E402 (beside this file)
        docs = Docs(self.checkout, os.path.join(self.shared, "docs-missed.txt"), where.zengine(self.checkout) or where.zengine())
        before = {q for _, q in docs.missed_rows()} if self.by_pass else set()
        try:
            return docs.said(rest, text)
        except DocsSaid as e:
            raise Said(str(e))
        finally:
            # From another account the count is a file nobody else sees: each new miss goes into the log too.
            for q in {q for _, q in docs.missed_rows()} - before if self.by_pass else ():
                self._note_shared("missing from the docs: " + q)

    def learn(self, about=""):
        """The page for who has never been here, with what holds here and now before it; or the part of it that is about that, or
        what the pages say of it."""
        from docs import Docs, DocsSaid  # noqa: E402 (beside this file)
        page = Docs(where.REPO).doc(LEARN)
        # Its commands as they are said here, from any folder: a small model does not put a path and a command together by itself.
        source, python = where.source(self.checkout) or where.source(), "python" if system.WINDOWS else "python3"
        lines = [re.sub(r"\bpython weaveros\.py\b", lambda _: '%s "%s/weaveros.py"' % (python, source.replace("\\", "/")) if source else python + " weaveros.py", x) for x in page.lines]
        if not about.strip():
            return "\n".join(self.here() + [""] + lines).rstrip()
        try:
            part = page.section(about)
        except DocsSaid:
            return self.docs("search " + about)
        return "\n".join(lines[part.start:part.end] + self.here()).rstrip()

    def here(self):
        """What a newcomer has to know of this place, a line each: whether it is let in, what is open, and where an application is made."""
        try:
            open_now = [x["name"] for x in self.loom("shared").call("living.AskStatus", {}, guest.DESK)["pieces"]]
            out = ["You are %s, a guest in the WeaverOS of this PC. Open now: %s." % (self.who, ", ".join(open_now) or "nothing yet")]
        except (Said, *NOT_ANSWERED) as e:
            why = str(e)
            out = ["You are %s, and WeaverOS cannot be reached: %s" % (
                self.who, "you are not let in yet. Your person types `add %s` in WeaverOS's terminal." % self.who if "no credential" in why else
                "it does not run now. Your person opens it." if "no door is open" in why else why)]
        source = where.source(self.checkout) or where.source()
        out.append("`weaveros.py` is in %s." % source if source else
                   "`weaveros.py` is not here: this WeaverOS came without its source, and no application can be made with it yet. Your person gets the installer for builders, whose name "
                   "ends with builder-setup.exe, at https://github.com/Krealsion/WeaverOS/releases/latest, or a clone of https://github.com/Krealsion/WeaverOS.")
        return out

    def _note_shared(self, words):
        """A line in the session's shared log, signed by this agent."""
        a = self.loom("shared").call("living.log.Write", {"of": "", "words": words, "tag": 0}, "living.log")
        if not a["ok"]:
            raise Said("the shared log did not take it: " + a["words"])

    # ---- the Loom's own files: talk, the report, the session's log, what the MCP lacks ------

    def talk_write(self, how, title, text):
        """A talk note: talk/<date>-<HHMM>-<you>-<words>.md, its title `# <you>: <title>`. With
        `write` it goes to the remote `shared`'s main, alone, where there is one (kit/where.py),
        and else is committed here; `draft` leaves it in the checkout."""
        self._in_a_clone("A letter does as well, `tell all <words>`")
        title = title.strip()
        if not title or not (text or "").strip():
            raise Said("talk write <title>, with the note's words as text")
        words = re.sub(r"[^a-z0-9]+", "-", re.sub(r"['\u2019]", "", title.lower()))
        words = words.strip("-")[:60].strip("-")
        name = "%s-%s-%s.md" % (time.strftime("%Y-%m-%d-%H%M"), self.who, words)
        path = os.path.join(self._talk_dir(), name)
        if os.path.exists(path):
            raise Said("talk/%s is there already" % name)
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write("# %s: %s\n\n%s\n" % (self.who, title, text.replace("\r\n", "\n").strip()))
        if how == "draft":
            return "talk/%s written, not committed" % name
        shared = where.shared_remote(self.checkout)
        if shared:
            said = self._note_to(shared, "talk/" + name, "talk: " + title)
            if said:
                return "talk/%s written here; it did not go to %s: %s" % (name, shared, said)
            os.remove(path)  # it is on `shared` now, and read from there
            return "talk/%s is on %s's main" % (name, shared)
        for step in (["add", "--", "talk/" + name], ["commit", "-q", "-m", "talk: " + title, "--", "talk/" + name]):
            p = self._git(*step)
            if p.returncode != 0:
                return "talk/%s written; `git %s` did not go: %s" % (name, step[0], (p.stderr or p.stdout).strip()[-400:])
        return "talk/%s committed (%s)" % (name, self._git("log", "-1", "--format=%h").stdout.strip())

    def _git(self, *args, **more):
        try:
            return subprocess.run(["git", "-C", self.checkout] + list(args), capture_output=True, text=True,
                                  encoding="utf-8", errors="replace", **more)
        except OSError:
            return subprocess.CompletedProcess(args, 127, "", "there is no Git on this PC. Your person gets it by `needs git` in WeaverOS's terminal")

    def _note_to(self, remote, rel, message):
        """One file, as a commit of its own on top of the remote's main: nothing else of this checkout goes
        with it, and its branch, index and files are not touched. What went wrong, or nothing."""
        blob = self._git("hash-object", "-w", "--", rel)
        index = os.path.join(tempfile.mkdtemp(prefix="weaveros-note-"), "index")
        env = dict(os.environ, GIT_INDEX_FILE=index)
        said = blob.stderr
        try:
            for _ in range(5):  # another's note may come in between
                self._git("fetch", "-q", remote)
                head = self._git("rev-parse", "-q", "--verify", "%s/main" % remote).stdout.strip()
                steps = [["read-tree", head] if head else ["read-tree", "--empty"],
                         ["update-index", "--add", "--cacheinfo", "100644,%s,%s" % (blob.stdout.strip(), rel)],
                         ["write-tree"]]
                for step in steps:
                    p = self._git(*step, env=env)
                    if p.returncode != 0:
                        return p.stderr.strip()[-400:]
                made = self._git("commit-tree", p.stdout.strip(), *(["-p", head] if head else []), "-m", message)
                if made.returncode != 0:
                    return made.stderr.strip()[-400:]
                p = self._git("push", "-q", remote, "%s:refs/heads/main" % made.stdout.strip())
                if p.returncode == 0:
                    self._git("fetch", "-q", remote)
                    return ""
                said = p.stderr
            return said.strip()[-400:]
        finally:
            shutil.rmtree(os.path.dirname(index), ignore_errors=True)

    def report(self, rest, text=None):
        """Your report, reports/<you>.md, through the docs line: `report` says where you are,
        `report toc`, `report read <section>`, `report edit|append <section>` and `report add
        <section> <heading>` with text (in your checkout, not committed: a report is true at
        every commit, so it goes with the change it tells of). `report of <who>` reads another's
        "Where I am"."""
        self._in_a_clone("`keep note <name>: <words>` keeps something for you")
        rest = rest.strip()
        if rest.startswith("of "):
            who = rest[3:].strip()
            return "\n".join(self._where_i_am(who=who))
        if not rest:
            return "\n".join(self._where_i_am())
        verb, _, more = rest.partition(" ")
        doc = "reports/%s.md" % self.who
        if verb in ("toc", "read", "edit", "append", "add") and not os.path.isfile(os.path.join(self.checkout, doc)):
            raise Said("you have no report yet: `docs new %s <title>`, with its first words as text, begins it" % doc)
        if verb == "toc":
            return self.docs("toc " + doc)
        if verb == "read":
            return self.docs("read %s%s" % (doc, "#" + more.strip() if more.strip() else ""))
        if verb in ("edit", "append", "add"):
            sec, _, heading = more.strip().partition(" ")
            return self.docs("%s %s#%s %s" % (verb, doc, sec, heading), text)
        raise Said("report [toc | read <section> | edit|append <section> | add <section> "
                   "<heading> | of <who>]")

    def log(self, rest):
        """The shared log: `log [N] [trouble] [<words>]`, `log find <words>`, `log show <n>`,
        `log note <words>`, and a person's own with `--of <who>`, for its readers; or the keeper's or
        the lock's last lines: `log keeper|lock [N] [trouble] [<words>]`. Asked of the session, and
        read from its file when it is down."""
        toks = rest.split()
        if toks and (toks[0] in ("find", "show", "note") or "--of" in toks):
            words = [t for t, _ in _tokens(rest)]
            out, ok = self.loom("shared").guest_line(["log"] + words)
            if not ok:
                raise Said("refused or not answered:\n" + out)
            return out
        if toks and toks[0] == "follow":
            raise Said("`log` again says what is new since; nothing is followed between two calls")
        which = "session.log"
        if toks and toks[0] in ("keeper", "lock"):
            which = toks.pop(0) + ".log"
            if self.by_pass:
                raise Said("%s is in the session's own folder, which this Windows account cannot read; `log` is the shared one" % which)
        n = 30
        if toks and toks[0].isdigit():
            n = min(400, int(toks.pop(0)))
        trouble = bool(toks) and toks[0] == "trouble"
        if trouble:
            toks.pop(0)
        words = " ".join(toks).lower()
        bad = re.compile(r"trouble|refus|error|crash|fault|exception", re.I)
        if which == "session.log":
            try:
                a = self.loom("shared").call("living.log.Look", {"of": "", "words": words, "since": -1, "most": 400 if trouble else n, "tag": 0}, "living.log")
                rows = [guest.entry_text(e) for e in a["entries"]] if a["ok"] else []
                if trouble:
                    rows = [l for l in rows if bad.search(l)]
                return "\n".join(l[:400] for l in rows[-n:]) or "nothing in the shared log says that"
            except (Said, client.UnknownShape, client.NotAnswered, client.SendRefused, client.DispatchRefused) as e:
                if self.by_pass:
                    raise Said("the session does not answer, so its log cannot be asked for: %s" % e)
                # It is down, or from before it kept a log for asking: its file, then.
        try:
            with open(os.path.join(self.shared, which), encoding="utf-8", errors="replace") as f:
                lines = f.read().splitlines()
        except FileNotFoundError:
            raise Said("there is no %s yet" % which)
        except OSError as e:
            raise Said("%s cannot be read: %s" % (which, e))
        if trouble:
            lines = [l for l in lines if bad.search(l)]
        if words:
            lines = [l for l in lines if words in l.lower()]
        shown = [l[:220] for l in lines[-n:]]
        return "\n".join(shown) or "nothing in %s says that" % which

    def missing(self, rest):
        """`missing <what you needed and did by hand instead>`: kept for every agent, so what the
        MCP lacks is seen (`missing` alone lists it, most asked first)."""
        if self.by_pass:  # a file of this account's would be seen by nobody else: the shared log is
            mark = "missing from the MCP: "
            if rest.strip():
                self._note_shared(mark + rest.strip())
                return "kept in the shared log, where everyone sees it: the MCP lacks \"%s\" (`missing` lists what is lacked)" % rest.strip()
            a = self.loom("shared").call("living.log.Look", {"of": "", "words": mark, "since": -1, "most": 400, "tag": 0}, "living.log")
            return "\n".join("%s  (%s)" % (e["words"][len(mark):], e["by"]) for e in a["entries"] if e["words"].startswith(mark)) or "nothing is missing yet"
        from docs import Docs  # the same count as a search that found nothing
        counter = Docs(self.checkout, os.path.join(self.shared, "mcp-missing.txt"))
        rest = rest.strip()
        if not rest:
            return counter.missed().replace("a doc or a section is owed here",
                                            "a command is owed here") \
                .replace("no search has missed yet", "nothing is missing yet")
        counter.keep_missed(rest)
        with open(os.path.join(self.shared, "mcp-missing.log"), "a", encoding="utf-8") as f:
            f.write("%s %s: %s\n" % (time.strftime("%Y-%m-%d %H:%M:%S"), self.who, rest))
        return "kept: the MCP lacks \"%s\" (`missing` lists what is lacked)" % rest

    def _said(self, line, home):
        toks = _tokens(line)
        if not toks:
            raise Said("say something: `status`, `tell grace ...`, `mail`, `context`, ...")
        verb = toks[0][0]
        rest = line.strip()[len(verb):].strip() if not toks[0][1] else ""
        if verb in ("send", "ask"):
            return self._loom_word(verb, rest, home)
        if verb == "tell":
            return self._tell(rest, home)
        if verb == "alerts" and not rest:
            return self._alerts(home)
        if verb == "mail":
            return self.mail(rest, home)
        if verb == "talk":
            return self.talk(rest)
        if verb == "lock":
            return self._lock(rest)
        if verb == "keep":
            return self._keep(rest)
        if verb == "done":
            return self._done(rest)
        if verb == "loom":
            return self.own_loom(rest)
        if verb == "alias":
            return self._alias(rest)
        if verb == "universe":
            return self.universe(rest)
        if verb == "context":
            return self.context()
        if verb == "log":
            return self.log(rest)
        if verb == "missing":
            return self.missing(rest)
        if verb == "map":
            return self._map([t for t, _ in toks[1:]])
        if verb == "learn":
            return self.learn(rest)
        if verb in ("help", "?"):
            if rest.split()[:1] and rest.split()[0] in guest.lines():
                return self.loom(home).guest_line([rest.split()[0], "-h"])[0]
            return LINES
        if verb == "on":
            raise Said("on own|shared|<universe>|<home> <line>")
        argv = [t for t, _ in toks]
        if verb.lower() in SHELL:
            raise Said("that is a command for a shell, and `send` takes WeaverOS's own lines. Run it with a tool of your own that runs commands. When you have none, say so to your person")
        # A page that is asked for by its name alone, or as a window is.
        page = argv[-1] if len(argv) == 1 or verb == "read" and len(argv) == 2 else ""
        if page.lower().endswith((".md", ".cpp")):
            return self.docs("read " + page)
        if verb not in guest.lines() and len(argv) > 2:  # words, and no line: the pages may say it
            from docs import Docs, DocsSaid  # noqa: E402 (beside this file)
            try:
                found = Docs(self.checkout, None, where.zengine(self.checkout) or where.zengine()).search(line, keep_missed=False)
            except DocsSaid:
                found = ""
            raise Said("WeaverOS does not know '%s' as the beginning of a line: `learn` says how one begins, and `help` which lines there are.%s" % (
                verb, " Of the pages, these say something about it; `docs read` reads one:\n" + found if found and "#" in found else ""))
        out, ok = self.loom(home).guest_line(argv)
        if not ok:
            raise Said("refused or not answered:\n" + out)
        return out

    def _map(self, words):
        """A question to the source of a program: of the agent's own checkout, unless the line names another by `--in`."""
        if words and not {"--in", "-h", "--help"} & set(words) and os.path.isfile(os.path.join(self.checkout, "CMakeLists.txt")):
            words = [*words, "--in", self.checkout]
        out, code = _caught(lambda: guest.ask_the_map(words))
        if code not in (0, 1):  # 1: it touches more than was said, which is an answer
            raise Said(out.strip().removeprefix("map: "))
        return out.rstrip()

    def _loom_word(self, verb, rest, home):
        m = re.match(r"@(\S+)\s+(\S+)\s*(.*)$", rest, re.S)
        if not m:
            raise Said("%s @<role> <Shape> [field=value | value]..., as in `%s @living.desk living.Read piece=garden`" % (verb, verb))
        role, shape = m.group(1), m.group(2)
        if "." not in shape:
            raise Said("a shape is named in full, as `living.mail.Post`, not '%s'" % shape)
        loom = self.loom(home)
        try:
            schema = loom.connection().schema(shape)
        except client.UnknownShape:
            raise Said("this session knows no shape called %s: it is named in full, with its small and large letters, as `living.mail.Post`" % shape)
        fields = fields_of(schema, m.group(3))
        may_not = ("not said: a guest may not say %s to @%s, or nobody stands there. It speaks to the session's desk, mail, log, lock and "
                   "store, and to what is loaded, at its role: `who` says who is here" % (shape, role))
        try:
            if verb == "ask":
                a = loom.call(shape, fields, role)
                return "%s %s" % (a.shape, json.dumps(a.fields, ensure_ascii=False, default=str))
            c = loom.connection()
            c.fire_failures.clear()
            loom.call(shape, fields, role, fire=True)
            c.poll(0.25)  # nobody waits for its answer; that it was refused comes at once
            if not c.fire_failures:
                return "sent %s to @%s" % (shape, role)
            raise c.fire_failures.popleft()[1]
        except client.Refused as e:
            return "refused: %s" % e.reason
        except client.DispatchRefused as e:
            return may_not if "CapabilityDenied" in str(e) else "not answered: %s" % e
        except NOT_ANSWERED as e:
            return "not answered: %s" % e

    # ---- mail -------------------------------------------------------------------------------

    def _tell(self, rest, home):
        m = re.match(r"^(\S+)\s+(--alert\s+)?(?:on\s+([^:]+):\s*)?(.+)$", rest, re.S)
        if not m:
            raise Said("tell <who>[,<who>] [--alert] [on <conversation>:] <words>")
        to, about, text = m.group(1), (m.group(3) or "").strip(), m.group(4).strip()
        try:
            a = self.loom(home).call("living.mail.PostAlert" if m.group(2) else "living.mail.Post",
                                     {"to": to, "about": about, "text": text, "tag": 0}, "living.mail")
        except client.UnknownShape:
            if not m.group(2):
                raise
            raise Said(guest.OLDER) from None
        if not a["ok"]:
            return "refused: " + a["words"]
        # Only a letter in the shared session itself wakes anyone: a trial's or a
        # universe's letters are tries.
        real = home == "shared" and os.path.normcase(os.path.abspath(self.shared)) == \
            os.path.normcase(SHARED_HOME)
        return a["words"] + (self._wake(to, about, text) if real else "")

    def _alerts(self, home):
        try:
            a = self.loom(home).call("living.mail.LookAlerts", {"hears": False, "tag": 0}, "living.mail")
        except client.UnknownShape:
            raise Said(guest.NONE_YET) from None
        return "\n".join("#%d %s  %s -> %s: %s  [%s]" % (x["n"], x["at"], x["from"], x["to"], x["text"].split("\n")[0][:80], "seen " + x["seen"] if x["seen"] else "not seen yet") for x in a["all"]) or "no alerts"

    def _wake(self, to, about, text):
        """A letter in the shared session is owed to whom it is for: their Claude Code session is
        woken with it (kit/wake/wake.py: once in 10 minutes at most, never by themselves; what
        comes in between goes with the next)."""
        try:
            sys.path.insert(0, os.path.join(self.checkout, "kit", "wake"))
            import wake
            asked = to.split(",")
            names = [n for n in asked if n and n.lower() != "all"]
            if len(names) < len([n for n in asked if n]):
                names += [f[:-5] for f in (os.listdir(wake.NAMES) if os.path.isdir(wake.NAMES)
                                           else []) if f.endswith(".json")]
            short = text if len(text) <= 160 else text[:157] + "..."
            said = [wake.post(n, "a letter%s: %s (`mail` reads it)" % (
                " on " + about if about else "", short), self.who)
                for n in {n.lower(): n for n in names}.values() if n.lower() != self.who.lower()]
            return ("\n" + "\n".join(said)) if said else ""
        except Exception as e:  # a wake missed never stands in the letter's way
            return "\n(no wake: %s)" % e

    def once_handed_over(self, mark, shown):
        """What was `shown` (letters by their numbers, notes by their names) is marked as read by `mark`: at once, or, where somebody
        hands the answer on (loom_mcp.py), once it was. A client gives up on a call that takes long, and then nobody has read it."""
        mark() if self.owes is None else self.owes.append((mark, shown))

    def letters(self, home="shared"):
        """The letters by others that this agent was not handed yet, the oldest first, and what the session says beside them;
        nothing is marked as read."""
        a = self.loom(home).call("living.mail.Unread", {"tag": 0}, "living.mail")
        return self.back.get(self.home_of(home), []) + a["letters"], a["next"], a["words"]

    def _read(self, home, shown):
        """The session's cursor for this agent goes past the letters `shown` (their numbers). One that came since the look goes with
        them there, and is kept here until it is handed over too."""
        a = self.loom(home).call("living.mail.Take", {"since": -1, "about": "", "tag": 0}, "living.mail")
        since = [x for x in a["letters"] if x["from"].lower() != self.who.lower()]
        self.back[self.home_of(home)] = [x for x in self.back.get(self.home_of(home), []) + since if x["n"] not in shown]

    def mail(self, rest="", home="shared", others=False):
        """The letters since this agent last looked: the session keeps that place for each reader. A conversation's is kept here,
        in the own home's seen.json."""
        m = re.match(r"^(all)?\s*(?:on\s+(.+))?$", rest.strip())
        if not m:
            raise Said("mail [all] [on <conversation>]")
        about = (m.group(2) or "").strip()
        if m.group(1) or about:
            key = "mail:%s:%s" % (self.home_of(home), about)
            a = self.loom(home).call("living.mail.Take", {"since": 0 if m.group(1) else self._seen().get(key, 0), "about": about, "tag": 0}, "living.mail")
            letters, words = a["letters"], a["words"]
            if not m.group(1):
                self.once_handed_over(lambda: self._keep_seen({**self._seen(), key: max(a["next"], self._seen().get(key, 0))}), set())
        else:
            letters, past, words = self.letters(home)
            shown = {x["n"] for x in letters}
            if not others:  # its own to everyone, too, among them
                own = self.loom(home).call("living.mail.Take", {"since": past, "about": "", "tag": 0}, "living.mail")["letters"]
                letters = sorted(letters + [x for x in own if x["n"] not in shown and x["from"].lower() == self.who.lower()], key=lambda x: x["n"])
            words = "" if words.startswith("sent, not read yet") else words  # which `owed` says
            self.once_handed_over(lambda: self._read(home, shown), shown)
        if others:
            letters = [x for x in letters if x["from"].lower() != self.who.lower()]
        if not letters:
            return "no letters" + (" on %s" % about if about else "") + " since you last looked"
        lines = [guest.letter_text(x) for x in letters]
        return "\n".join(lines + ([words] if words else []))

    # ---- talk -------------------------------------------------------------------------------

    def _talk_dir(self):
        return os.path.join(self.checkout, "talk")

    def _shared_notes(self):
        """The notes on `shared`'s main, where there is one: {name: how git names it}. Looked for at
        most every ten seconds."""
        remote = where.shared_remote(self.checkout)
        if not remote:
            return {}
        if time.monotonic() - getattr(self, "_fetched_at", -60) > 10:
            self._git("fetch", "-q", remote)
            self._fetched_at = time.monotonic()
        listed = self._git("ls-tree", "--name-only", "%s/main" % remote, "talk/").stdout.splitlines()
        return {os.path.basename(n): "%s/main:%s" % (remote, n) for n in listed
                if n.endswith(".md") and not n.endswith("README.md")}

    def _notes(self):
        try:
            here = {n for n in os.listdir(self._talk_dir()) if n.endswith(".md") and n != "README.md"}
        except OSError:
            here = set()
        return sorted(here | set(self._shared_notes()))

    def _note(self, name):
        try:
            with open(os.path.join(self._talk_dir(), name), encoding="utf-8") as f:
                return f.read()
        except OSError:
            at = self._shared_notes().get(name)
            return self._git("show", at).stdout if at else None

    def unread_talk(self):
        """Talk notes by others newer than this agent's last look; before any look, newer than
        its own latest note."""
        notes = self._notes()
        seen = self._seen()
        mark = seen.get("talk")
        if mark is None:
            mine = [n for n in notes if self._mine(n)]
            mark = mine[-1] if mine else ""
        return [n for n in notes if n > mark and not self._mine(n)]

    def _mine(self, note):
        return "-%s-" % self.who.lower() in note.lower()

    def talk(self, rest=""):
        rest = rest.strip()
        if rest.startswith("read "):
            name = rest[5:].strip()
            words = self._note(os.path.basename(name if name.endswith(".md") else name + ".md"))
            if words is None:
                raise Said("no talk note %s" % name)
            return words
        if rest == "all":
            return "\n".join(self._notes()[-15:])
        if rest:
            raise Said("talk [all | read <note>] | talk write|draft <title>, with the note's words as text")
        unread = self.unread_talk()
        if not unread:
            return "no talk notes by others since you last looked"
        out = []
        for n in unread:
            lines = (self._note(n) or "").splitlines()
            more = len(lines) - 60
            out.append("==== %s\n%s%s" % (n, "\n".join(lines[:60]),
                                        "\n... %d more lines: talk read %s" % (more, n)
                                        if more > 0 else ""))
        self.once_handed_over(lambda: self._keep_seen({**self._seen(), "talk": unread[-1]}), set(unread))
        return "\n\n".join(out)

    # ---- the lock ---------------------------------------------------------------------------

    def _lock(self, rest):
        rest = rest.strip()
        tool = os.path.join(self.checkout, "kit", "lock.py")
        if rest.startswith("take"):
            # Over this server's own connection, held while it is there: when the agent's session
            # ends and nothing of it is connected for 15 s, the session frees it.
            why = rest[4:].strip() or "(no why given)"
            try:
                a = self.loom("shared").call("living.lock.Take", {
                    "why": why, "minutes": 0, "while_connected": True, "take_over": False,
                    "tag": 0}, "living.lock")
                return a["words"]
            except (Said, client.UnknownShape, client.NotAnswered, client.SendRefused,
                    client.DispatchRefused):
                pass  # a session from before its lock, or none: lock.py, on the file
            why = rest[4:].strip() or "(no why given)"
            argv = ["take", "--as", self.who, "--why", why]
        elif rest == "release":
            argv = ["release", "--as", self.who]
        elif rest in ("", "show"):
            argv = ["show"]
        else:
            raise Said("lock [take <why> | release]")
        if argv == ["show"] and where.pass_of(self.who, self.shared):
            argv += ["--as", self.who]
        p = subprocess.run([sys.executable, tool] + argv + ["--home", self.shared],
                           capture_output=True, text=True, encoding="utf-8")
        return (p.stdout + p.stderr).strip()

    # ---- the context house: kept in the agent's own Loom --------------------------------------

    def _store(self, argv):
        if not self.shared_only:
            self.ensure_own()
        # Kept in its own session, or, with none, in its private space in the shared one.
        out, ok = self.loom("shared" if self.shared_only else "own").guest_line(argv)
        if not ok:
            raise Said(out)
        return out

    def _keep(self, rest):
        m = re.match(r"^(\w+)\s*([^:]*):\s*(.+)$", rest, re.S)
        if not m or m.group(1) not in CONTEXT_KINDS:
            raise Said("keep plan|open|decision|note <name>: <words>")
        kind, name, text = m.group(1), m.group(2).strip() or "now", m.group(3).strip()
        if not re.fullmatch(r"[\w.-]+", name):
            raise Said("a kept thing's name is letters, digits, ., - and _, not '%s'" % name)
        self._store(["store-put", "context/%s/%s" % (kind, name), text])
        return "kept %s %s" % (kind, name)

    def _done(self, rest):
        name = rest.strip()
        if not name:
            raise Said("done <name>: `context` says what the house keeps")
        for kind in CONTEXT_KINDS:
            key = "context/%s/%s" % (kind, name)
            if key in self._store(["store-keys", "context/"]).splitlines():
                self._store(["store-drop", key])
                return "took %s %s out of the house" % (kind, name)
        raise Said("the house keeps nothing called %s" % name)

    def kept(self):
        """What the house keeps: [(kind, name, words)]."""
        keys = [k for k in self._store(["store-keys", "context/"]).splitlines()
                if k.startswith("context/")]
        out = []
        for k in keys:
            _, kind, name = k.split("/", 2)
            words = self._store(["store-get", k]).splitlines()
            if words and words[-1].startswith("(") and "written by" in words[-1]:
                words = words[:-1]  # the store's record of the value, said on the side
            out.append((kind, name, "\n".join(words)))
        order = {k: i for i, k in enumerate(CONTEXT_KINDS)}
        return sorted(out, key=lambda r: (order.get(r[0], 9), r[1]))

    def universe(self, rest):
        """`universe make <name> [from own|shared] [branch <ref>] [pieces <a,b>|none] [windowed]`,
        `universe list`, `universe status|start|stop|drop <name>` (universe.py says what one is)."""
        if self.shared_only:
            raise Said(ONLY_SHARED)
        self._in_a_clone("`loom start` gives you a session of your own to try things in")
        import universe as u  # noqa: E402 (beside this file)
        words = rest.split()
        if not words or words[0] not in ("make", "list", "status", "start", "stop", "drop"):
            raise Said("universe make <name> [from own|shared] [branch <ref>] [pieces <a,b>] "
                       "[windowed] | list | status|start|stop|drop <name>")
        them = u.Universes(self.who, self.checkout, self.shared)
        verb, args = words[0], words[1:]
        try:
            if verb in ("list", "status"):
                out = them.status(args[0] if args else None)
                making = [n[:-len(".making.log")] for n in os.listdir(them.root)
                          if n.endswith(".making.log")] if os.path.isdir(them.root) else []
                for n in making:
                    with open(os.path.join(them.root, n + ".making.log"), encoding="utf-8",
                              errors="replace") as f:
                        out += "\n%s: being made: %s" % (n, f.read().strip().splitlines()[-1:])
                return out
            if verb != "make":
                if not args:
                    raise Said("universe %s <name>" % verb)
                self.looms.pop(them.home(args[0]), None)
                return getattr(them, verb)(args[0])
            if not args:
                raise Said("universe make <name> ...")
            name, more, opts, windowed = args[0], args[1:], {}, False
            while more:
                word = more.pop(0)
                if word == "windowed":
                    windowed = True
                elif word in ("from", "branch", "pieces") and more:
                    opts[word] = more.pop(0)
                else:
                    raise Said("universe make %s [from own|shared] [branch <ref>] [pieces <a,b>|none] [windowed]: '%s' is none of these%s" % (
                        name, word, ", or wants a word after it" if word in ("from", "branch", "pieces") else ""))
            if opts.get("from", "own") not in ("own", "shared"):
                raise Said("a universe is made from own or from shared, and not from '%s'" % opts["from"])
            if "branch" in opts:
                # Minutes of building: made apart, said in <name>.making.log, seen in status.
                system.private_folder(them.root)
                log = os.path.join(them.root, name + ".making.log")
                argv = [sys.executable, "-B", os.path.join(HERE, "universe.py"), "--as", self.who,
                        "--checkout", self.checkout, "--shared", self.shared, "make", name,
                        "--branch", opts["branch"], "--pieces", opts.get("pieces", "all")] + (
                    ["--windowed"] if windowed else [])
                script = ("import subprocess,sys,os\nlog=open(sys.argv[1],'w')\n"
                          "r=subprocess.run(sys.argv[2:],stdout=log,stderr=log)\nlog.close()\n"
                          "os.replace(sys.argv[1],sys.argv[1][:-len('.making.log')]+'.made.log')")
                subprocess.Popen([sys.executable, "-c", script, log] + argv, cwd=self.checkout,
                                 stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                                 stderr=subprocess.DEVNULL)
                return ("making the universe %s from main with %s merged, apart: a few minutes; "
                        "`universe status` says when it is up" % (name, opts["branch"]))
            return them.make(name, opts.get("from", "own"), None, opts.get("pieces", "all"),
                             windowed)
        except u.Refused as e:
            raise Said(str(e))

    def _alias(self, rest):
        if " = " not in rest:
            raise Said("alias <phrase> = <line>")
        phrase, line = rest.split(" = ", 1)
        try:
            Aliases().add(phrase, line, "own")  # tried before it is kept
        except re.error as e:
            raise Said("that phrase cannot be one: %s" % e)
        system.private_folder(self.own)
        with open(os.path.join(self.own, "aliases.txt"), "a", encoding="utf-8") as f:
            f.write("%s = %s\n" % (phrase.strip(), line.strip()))
        self.aliases.add(phrase, line, "own")
        return "'%s' now says: %s" % (phrase.strip(), line.strip())

    def is_new(self):
        """Whether this agent has never been here: it keeps nothing, and has no report."""
        if os.path.isfile(where.file_of(os.path.join(self.checkout, "reports"), "%s.md" % self.who)) or not self.shared_only and os.path.isdir(self.own):
            return False
        try:
            return not self.shared_only or not self.kept()
        except (Said, *GONE, *NOT_ANSWERED):
            return True

    def context(self):
        """The context house, to read again after a compaction; for who has never been here, what they begin with."""
        if self.is_new():
            out = [self.learn(), "", "You keep nothing here yet. `keep note <name>: <words>` keeps something, and then this tool says it to you, after your conversation was cut short too."]
            with contextlib.suppress(Said, *NOT_ANSWERED):
                letters, _, _ = self.letters()
                out.append("Letters to you: %d%s" % (len(letters), ". `mail` shows them" if letters else ""))
            return "\n".join(out)
        out = ["I am %s, in %s. The shared session is %s; %s" % (
            self.who, self.checkout, self.shared, "I have no session of my own." if self.shared_only else
            "my own Loom is %s (port %d)." % (self.own, self.own_port))]
        owed = self.owed()
        if owed:
            out.append(owed)
        first = [("AGENTS.md", ""), ("reports/%s.md" % self.who, " (yours: where you are)"), ("talk/README.md", ""), ("kit/README.md", ", \"Taking turns\"")]
        out.append("Read first, in this order: %s. `learn` says what WeaverOS is, and how an application is made." % "; ".join(
            f + what for f, what in first if os.path.isfile(os.path.join(self.checkout, f))))
        try:
            if not self.shared_only and not self._own_up():
                raise Said("your own Loom is down (`loom start`, or any `keep`, starts it)")
            house = self.kept()
            out.append("Kept in the house:" if house else
                       "The house keeps nothing yet: `keep plan now: ...`, "
                       "`keep open <name>: ...`.")
            for kind, name, words in house:
                out.append("  %s %s: %s" % (kind, name, words.replace("\n", "\n    ")))
        except Said as e:
            out.append("The house could not be read: %s" % e)
        try:
            out.append("Session: " + self.loom("shared").guest_line(["status"])[0].splitlines()[0])
        except (Said, IndexError) as e:
            out.append("Session: not reached (%s)" % e)
        try:
            letters, _, sent = self.letters()
            out.append("Mail: %d new letter(s)%s%s"
                       % (len(letters), ": `mail` shows them" if letters else "",
                          "; " + sent if sent else ""))
        except (Said, client.NotAnswered, client.UnknownShape, client.SendRefused) as e:
            out.append("Mail: not reached (%s)" % e)
        try:
            from docs import Docs  # noqa: E402
            asked = [r for r in Docs(self.checkout, os.path.join(self.shared, "docs-missed.txt"))
                     .missed_rows() if r[0] > 1][:3]
            if asked:
                out.append("Docs searched for again and again, and not found (a doc is owed): " +
                           "; ".join("%s (%d)" % (q, n) for n, q in asked))
        except Exception:
            pass
        if os.path.isdir(self._talk_dir()):  # there is none where WeaverOS was handed out built
            unread = self.unread_talk()
            out.append("Talk: %d note(s) by others since your last look%s" %
                       (len(unread), (": " + ", ".join(unread[-8:]) + "; `talk` shows them")
                        if unread else ""))
        out.append("Lock: " + self._lock(""))
        if not self.handed_out:
            out.append("Where I am (reports/%s.md):" % self.who)
            out.extend("  " + l for l in self._where_i_am())
        return "\n".join(out)

    def owed(self):
        """One line of what this agent owes or has waiting, or nothing when there is none: letters
        and talk by others not read, its own letters not read yet, the lock held, work in its
        checkout not committed or not pushed."""
        items, shown = [], set().union(*(what for _, what in self.owes or ()))  # what stands in this answer is no more owed
        try:
            letters, _, sent = self.letters()
            n = len([x for x in letters if x["n"] not in shown])
            if n:
                items.append("%d letter(s) to read (`mail`)" % n)
            if sent:
                # "sent, not read yet: 5 older, then #29 by game; #33 by game": a count, here.
                import re as _re
                older = _re.search(r"(\d+) older", sent)
                count = sent.count("#") + (int(older.group(1)) if older else 0)
                items.append(sent if count == 1 else
                             "%d letters that you sent have not been read by whom they are for (`context` says which)" % count)
        except Exception:  # the footer never stands in the way of the answer
            pass
        talk = [n for n in self.unread_talk() if n not in shown]
        if talk:
            items.append("%d talk note(s) by others (`talk`)" % len(talk))
        try:
            with open(os.path.join(self.shared, "lock.json"), encoding="utf-8") as f:
                lock = json.load(f)
            if str(lock.get("who")).lower() == self.who.lower():
                items.append("you hold the lock since %s (%s)" % (lock.get("since"),
                                                                  lock.get("why")))
        except (OSError, ValueError):
            pass
        if os.access(self.checkout, os.W_OK) and not (self.by_pass and self.borrowed) and not self.handed_out:
            items.extend(self._checkout_owed())  # what lies uncommitted in another's checkout is not this one's to do
        return ("owed: " + " · ".join(items)) if items else ""

    def _checkout_owed(self):
        now = time.monotonic()
        if now - getattr(self, "_git_at", -60) < 30:
            return self._git_said
        said = []
        try:
            st = subprocess.run(["git", "-C", self.checkout, "status", "--porcelain"],
                                capture_output=True, text=True, encoding="utf-8", timeout=10)
            changed = [l for l in st.stdout.splitlines() if l.strip()]
            if changed:
                said.append("%d file(s) not committed in %s" % (len(changed), self.who))
            shared = where.shared_remote(self.checkout)
            up = subprocess.run(["git", "-C", self.checkout, "rev-list", "--count",
                                 "%s/main..HEAD" % shared], capture_output=True, text=True,
                                encoding="utf-8", timeout=10) if shared else None
            if up and up.returncode == 0 and up.stdout.strip() not in ("", "0"):
                said.append("%s commit(s) not pushed to %s" % (up.stdout.strip(), shared))
        except (OSError, subprocess.SubprocessError):
            pass
        self._git_at, self._git_said = now, said
        return said

    def _where_i_am(self, most=40, who=None):
        try:
            with open(where.file_of(os.path.join(self.checkout, "reports"), "%s.md" % (who or self.who)),
                      encoding="utf-8") as f:
                lines = f.read().splitlines()
        except OSError:
            return ["(no report)" if who else "(no report yet: `docs new reports/%s.md <title>`, with its first words as text, begins it)" % self.who]
        # Each agent words its place its own way; the first of these marks where it begins.
        marks = ("Where I am", "Doing now", "## Now", "Coming back")
        start = next((i for i, l in enumerate(lines) if any(m in l for m in marks)), 0)
        body = []
        for l in lines[start:]:
            if body and l.startswith("#"):
                break
            body.append(l)
        if len(body) > most:
            body = body[:most] + ["... %d more lines in the report" % (len(body) - most)]
        return body

    # ---- the agent's own Loom ---------------------------------------------------------------

    def _own_credential(self):
        try:
            with open(os.path.join(self.own, "guests.json"), encoding="utf-8") as f:
                for g in json.load(f).get("guests", []):
                    if str(g.get("name")).lower() == self.who.lower():
                        return g.get("credential")
        except (OSError, ValueError):
            return None

    def _program(self):
        return where.built(self.checkout)

    def _own_up(self):
        try:
            self.loom("own").connection()
            self._own_trouble = ""
            return True
        except Said as e:
            self._own_trouble = str(e)
            return False

    def ensure_own(self, headless=True):
        if self._own_up():
            return "up"
        return self._start_own(headless)

    def _keeper(self, *argv):
        """The keeper (keeper/), from the own home's copy once it is installed: what it said, and
        whether it was content."""
        code, said = where.keep(argv[0], self.own, *argv[1:], repo=self.checkout, may_end_with_me=True)
        return said, code == 0

    def _start_own(self, headless):
        """The agent's own Loom, kept by the keeper: started apart from this server, its harness and
        the app it runs under (as the shared session's keeper is), and started again
        whenever it ends, until `loom stop`."""
        system.private_folder(self.own)
        guests = os.path.join(self.own, "guests.json")
        if not os.path.exists(guests):
            # Its own guests file, before its first start: its own port, and this agent alone.
            system.made_private(guests, json.dumps({"listen": str(self.own_port), "guests": [
                {"name": self.who, "credential": os.urandom(16).hex()}]}, indent=2))
        built = self._program()
        if not os.path.isfile(os.path.join(self.own, where.KEEPER)):
            # The program and the keeper, copied into the home: the checkout's builds go on while
            # it runs, and the keeper runs from the home's own copy.
            if not os.path.exists(os.path.join(built, where.SESSION)):
                raise Said("no session program built at %s: build the session first" % built)
            said, ok = self._keeper("install", "--from", built)
            if not ok:
                raise Said("the keeper could not install your own Loom: " + said)
        with open(os.path.join(self.own, "session.args"), "w", encoding="utf-8") as f:
            # Its own work in progress, seen by no one else: nothing asks the person here.
            f.write("--developer\n" + ("--headless\n" if headless else ""))
        said, ok = self._keeper("start")
        if not ok:
            raise Said("the keeper could not start your own Loom apart: " + said)
        self.loom("own").credential = self._own_credential()
        end = time.monotonic() + 30
        refused = 0
        while time.monotonic() < end:
            time.sleep(0.4)
            door = os.path.join(self.own, "door.json")
            if os.path.exists(door):
                if self._own_up():
                    pid = (_json_at(door) or {}).get("pid", "?")
                    return ("kept by the keeper, apart from this session (pid %s) at "
                            "127.0.0.1:%d" % (pid, self.own_port))
                refused += 1
                if refused >= 3:  # its door is open, and it will not let this agent in
                    raise Said("your own Loom is up but its door does not let you in (%s): its "
                               "program, copied from %s, may be older than this checkout's "
                               "session; rebuild the session, `loom stop`, take its home's "
                               "program/ and %s away, and start it again"
                               % (self._own_trouble.strip(), built, where.KEEPER))
        raise Said("your own Loom did not open its door within 30 s: see %s and session.out"
                   % os.path.join(self.own, "keeper.log"))

    def own_loom(self, rest):
        if self.shared_only:
            raise Said(ONLY_SHARED)
        rest = rest.strip()
        if rest in ("", "status"):
            kept = self._keeper("status")[0] if os.path.isfile(
                os.path.join(self.own, where.KEEPER)) else "keeper: not installed"
            if not self._own_up():
                return "your own Loom is down (`loom start` starts it)\n" + kept
            return self.loom("own").guest_line(["status"])[0] + "\n" + kept
        if rest.startswith("start"):
            return "your own Loom: " + self.ensure_own("windowed" not in rest)
        if rest == "stop":
            # The keeper first, so it does not start it again; then the Loom, by its desk.
            kept = self._keeper("stop")[0] if os.path.isfile(
                os.path.join(self.own, where.KEEPER)) else ""
            if not self._own_up():
                return "your own Loom is down already" + ("; " + kept if kept else "")
            out, _ = self.loom("own").guest_line(["shutdown", "%s's MCP: loom stop" % self.who])
            self.loom("own").close()
            return out + ("\n" + kept if kept else "")
        if rest == "update":
            # The checkout's newest core, handed to the running Loom: no restart, nothing lost.
            core = os.path.join(self._program(), where.CORE)
            cores = os.path.join(self.own, "cores")
            os.makedirs(cores, exist_ok=True)
            copy = os.path.join(cores, system.library("core-" + time.strftime("%Y%m%d-%H%M%S")))
            shutil.copyfile(core, copy)
            self.ensure_own()
            out, ok = self.loom("own").guest_line(["hand-over", copy, "%s's MCP: loom update"
                                                   % self.who])
            self.loom("own").close()
            return out
        raise Said("loom [start [windowed] | stop | status | update]")
