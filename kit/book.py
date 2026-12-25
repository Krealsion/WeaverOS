"""book: help's quests and the entries of its words (help/), read, held to what is so, and run.

    python kit/book.py                  what does not hold of them, as far as it can be seen without running anything
    python kit/book.py run [<name>...]  each of their examples run in a practice room: what came, held against what the page has
    python kit/book.py write [<name>...]  the same, and what came is what the page has from then on. Look at it with `git diff`
        --also-refusals                 also where a line was refused and is not any more, or the other way round

`shows` and `asks` in these files are what came out of a line, and are written by this alone. All else is written by hand.
kit/checks/book_held.py runs the first two. What a room is, and how one speaks with it: terminal/room.hpp.
Exit codes: 0 all of it holds, 1 something does not, 2 the command line.
"""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
HELP = os.path.join(REPO, "help")
#: How long a sentence may be, so that a person reads it once and knows.
LONGEST = {"title": 60, "wish": 260, "goal": 120, "know": 110, "for": 260, "say": 160, "so": 170, "is": 190, "without": 120, "hint": 200, "says": 120}
ACTS = ("type", "press", "look", "drag")
QUEST = {"form", "title", "minutes", "after", "find", "wish", "goal", "room", "done", "hints", "steps", "back", "ways", "know", "tool", "then", "with", "needs", "waits"}
ENTRY = {"form", "word", "for", "find", "changes", "parts", "room", "comes", "wrong", "see"}
STEP = {"say", "type", "press", "look", "drag", "to", "at", "real", "answer", "asks", "shows", "refused", "parts", "so", "or"}
CHANGES = ("looks", "changes", "asks")
#: Two words that are the line's own grammar, and in no list of the terminal's.
LINES_OWN = ("send", "ask")
#: What everybody is called in a practice room, so that what comes out is the same for all (terminal/room.hpp).
PERSON = "Robin"
#: A place on somebody's PC. A tool goes into the person's own terminal, and a place that is not there would be taken for a new name.
PLACE = re.compile(r"""(^|[\s"'])([A-Za-z]:[\\/]|[\\/~]|\.\.?[\\/])""")


# ---- the files ----

def text_of(what, wide=200):
    """A file as it is written: what fits into a row stands in one, and all else has a row for each."""
    def of(v, in_, room):
        flat = json.dumps(v, ensure_ascii=False)
        if not isinstance(v, (dict, list)) or not v or len(flat) <= room:
            return flat
        pad = " " * (in_ + 1)
        if isinstance(v, dict):
            rows = [json.dumps(k, ensure_ascii=False) + ": " + of(x, in_ + 1, wide - in_ - 3 - len(k)) for k, x in v.items()]
        else:
            rows = [of(x, in_ + 1, wide - in_ - 1) for x in v]
        return "{["[isinstance(v, list)] + "\n" + pad + (",\n" + pad).join(rows) + "}]"[isinstance(v, list)]
    return of(what, 0, 0) + "\n"


class Book:
    def __init__(self, folder=HELP):
        self.folder, self.wrong = folder, []
        self.shelves = (self.read("book.json") or {}).get("shelves", [])
        self.quests, self.words, self.rooms = ({n[:-5]: x for n in self.names(where) if (x := self.read(where + "/" + n))} for where in ("tasks", "words", "rooms"))

    def names(self, where):
        at = os.path.join(self.folder, where)
        return sorted(n for n in os.listdir(at) if n.endswith(".json")) if os.path.isdir(at) else []

    def read(self, name):
        try:
            with open(os.path.join(self.folder, name), encoding="utf-8") as f:
                return json.load(f)
        except (OSError, ValueError) as e:
            self.wrong.append("%s cannot be read: %s" % (name, e))

    def write(self, name, what):
        with open(os.path.join(self.folder, name), "w", encoding="utf-8", newline="\n") as f:
            f.write(text_of(what))


def steps_of(page):
    """[(where, step)] of all that a quest or an entry has, those within others too."""
    out = []
    for where in ("steps", "back", "comes", "wrong"):
        for n, step in enumerate(page.get(where, []), 1):
            out.append(("%s %d" % (where, n), step))
            out += [("%s %d, or %d" % (where, n, m), x) for m, x in enumerate(step.get("or", []), 1)]
    for n, way in enumerate(page.get("ways", []), 1):
        out += [("ways %d, %d" % (n, m), line) for m, line in enumerate(way["lines"], 1) if told(line)]
    return out


def told(line):
    """Whether a line of a way is a step that the page shows, and not only one that is run on the way there."""
    return isinstance(line, dict) and "say" in line


def words_of_a(step):
    return "\n".join([*step.get("shows", []), *step.get("asks", [])])


def words_in(row, words):
    """The longest word of the terminal's that the row begins with, or nothing."""
    parts = row.split()
    return next((w for n in (2, 1) if (w := " ".join(parts[:n])) in words), "")


def own_words(page):
    """The first words of the aliases that a page's own steps put in: from then on a line may begin with them."""
    return {step["type"].split()[1] for _, step in steps_of(page) if step.get("type", "").startswith("alias ") and " = " in step["type"] and not step.get("refused")}


def only_looks(row, words, book):
    """Whether a goal may be looked for with this line. `alias` puts one in or takes one out only by what stands after it."""
    word = words_in(row, words)
    if word.split()[:1] == ["alias"]:
        return word == "alias" and "=" not in row
    return not word or book.words.get(word.split()[0], {}).get("changes", "looks") == "looks"


# ---- what holds without running anything ----

def faults(book, words):
    """In sentences. `words`: {word: what the program itself says of it}, from `weaveros --chore words`; without them less is seen."""
    out = list(book.wrong)
    long = lambda where, kind, said: out.append("%s: `%s` has %d letters, and %d is the most: a person reads it once" % (where, kind, len(said), LONGEST[kind])) if len(said) > LONGEST[kind] else None  # noqa: E731

    def step_held(where, step, own=()):
        for other in sorted(set(step) - STEP):
            out.append("%s: a step has no field `%s`" % (where, other))
        if not step.get("say"):
            out.append("%s: it does not say what one is about to do" % where)
        if sum(act in step for act in ACTS) != 1:
            out.append("%s: a step does one thing: `type`, `press`, `look` or `drag`" % where)
        for kind in ("say", "so"):
            long(where, kind, step.get(kind, ""))
        for part in step.get("parts", []):
            long(where, "is", part.get("is", ""))
            stands = part.get("in", "type")
            text = step.get(stands, "")
            if part.get("nth", 1) > ("\n".join(text) if isinstance(text, list) else text).count(part["of"]):
                out.append("%s: `%s` is explained, and does not stand in its `%s`" % (where, part["of"], stands))
        word = words_in(step.get("type", ""), words)
        if words and "type" in step and step.get("at") != "shell" and not word and step["type"].split()[0] not in own:
            out.append("%s: `%s` begins with no word that the terminal has" % (where, step["type"]))
        if "real" in step and step["real"].split()[:1] != step.get("type", "").split()[:1] and step.get("at") != "shell":
            out.append("%s: `real` is another word than its `type`" % where)

    def room_held(where, room):
        if isinstance(room, str) and room not in book.rooms or isinstance(room, dict) and room.get("like", next(iter(book.rooms), "")) not in book.rooms:
            out.append("%s: there is no room called '%s'" % (where, room if isinstance(room, str) else room["like"]))

    shelved = [q for s in book.shelves for q in s["quests"]]
    for name, q in book.quests.items():
        at = "tasks/%s" % name
        out += ["%s: a quest has no field `%s`" % (at, x) for x in sorted(set(q) - QUEST)]
        out += ["%s: it has no `%s`" % (at, x) for x in ("title", "wish", "goal", "room", "done", "hints", "steps", "know", "minutes") if not q.get(x)]
        for kind in ("title", "wish", "goal", "know"):
            long(at, kind, q.get(kind, ""))
        for hint in q.get("hints", []):
            long(at, "hint", hint)
        if len(q.get("hints", [])) != 2:
            out.append("%s: two hints are written; the third is its steps" % at)
        for row in q.get("done", []):
            if not row.get("is"):
                out.append("%s: `done` looks at something that the page does not say: %s" % (at, json.dumps(row, ensure_ascii=False)))
            if not only_looks(row.get("says", ""), words, book):
                out.append("%s: `done` would do more than look, by `%s`" % (at, row["says"]))
        for other in q.get("after", []) + q.get("then", []):
            if other not in book.quests:
                out.append("%s: there is no quest called '%s'" % (at, other))
        if shelved.count(name) != 1:
            out.append("%s: it stands on %d shelves of book.json, and belongs on one" % (at, shelved.count(name)))
        for way in q.get("ways", []):
            if len(way["done"]) != len(q["done"]):
                out.append("%s: a way says %d times whether it is done, and the quest looks at %d things" % (at, len(way["done"]), len(q["done"])))
        if PLACE.search(q.get("tool", {}).get("line", "")):
            out.append("%s: its tool names a place, `%s`, and on another PC that is nowhere, or something else" % (at, q["tool"]["line"]))
        if ("<" in q.get("tool", {}).get("line", "")) != bool(q.get("tool", {}).get("blank")) or q.get("tool", {}).get("line", "").count("<") > 1:
            out.append("%s: a tool has one blank at most, as `<folder>`, and `blank` asks for what goes there" % at)
        if PERSON not in q.get("wish", "") and any(PERSON in words_of_a(step) for _, step in steps_of(q)):
            out.append("%s: what comes out speaks of %s, and nobody has said that this is the person" % (at, PERSON))
        room_held(at, q.get("room"))
        for where, step in steps_of(q):
            step_held("%s, %s" % (at, where), step, own_words(q))
    out += ["book.json: there is no quest called '%s'" % q for q in shelved if q not in book.quests]

    homes = [w for s in book.shelves for w in s["words"]]
    for s in book.shelves:
        long("book.json, %s" % s["id"], "says", s["says"])
    if words:
        for word in words:
            if (n := homes.count(word) or (" " in word and homes.count(word.split()[0]))) != 1:
                out.append("the word `%s` stands on %d shelves of book.json, and belongs on one" % (word, n))
        out += ["book.json: the terminal has no word `%s`" % w for w in homes if w not in words and w not in LINES_OWN]
    for name, e in book.words.items():
        at, word = "words/%s" % name, e.get("word", "")
        out += ["%s: an entry has no field `%s`" % (at, x) for x in sorted(set(e) - ENTRY)]
        out += ["%s: it has no `%s`" % (at, x) for x in ("for", "changes", "comes", "see") if not e.get(x)]
        long(at, "for", e.get("for", ""))
        if e.get("changes") not in CHANGES:
            out.append("%s: `changes` is one of %s" % (at, ", ".join(CHANGES)))
        room_held(at, e.get("room", {}))
        if any(PERSON in words_of_a(step) for _, step in steps_of(e)) and PERSON not in " ".join(p.get("is", "") for _, step in steps_of(e) for p in step.get("parts", [])) + " ".join(step.get("so", "") for _, step in steps_of(e)):
            out.append("%s: what comes out speaks of %s, and nobody has said that this is the person" % (at, PERSON))
        for part, said in e.get("parts", {}).items():
            for kind in said:
                long("%s, %s" % (at, part), kind, said[kind])
        for where, step in steps_of(e):
            step_held("%s, %s" % (at, where), step, own_words(e))
        if not words:
            continue
        if word not in words:
            out.append("%s: the terminal has no word `%s`" % (at, word))
            continue
        there = {p["name"]: p for p in words[word]["parts"]}
        out += ["%s: its part `%s` is explained by nobody" % (at, p) for p in there if p not in e.get("parts", {})]
        out += ["%s: `%s` is explained, and the word has no such part" % (at, p) for p in e.get("parts", {}) if p not in there]
        out += ["%s: it is not said what is when `%s` is left out" % (at, p) for p, is_ in there.items() if not is_["must"] and p in e.get("parts", {}) and not e["parts"][p].get("without")]
        out += ["%s: `see` names `%s`, which is no word" % (at, w) for w in e.get("see", {}) if w not in words]
    return out


def words_of(program):
    """{word: {"help", "usage", "asks_session", "parts": [...]}}, as the terminal itself has them."""
    said = subprocess.run([program, "--chore", "words"], capture_output=True, text=True, encoding="utf-8", timeout=30)
    return {w["word"]: w for w in json.loads(said.stdout)} if said.returncode == 0 else {}


# ---- running them ----

class No(Exception):
    """Why a room could not be had, or a line not be run in it."""


class Room:
    """One that stands, spoken with in rows of JSON (terminal/room.hpp). It is gone when this is closed, and when we are."""

    def __init__(self, program, seconds=60):
        self.p = subprocess.Popen([program, "--chore", "room"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8",
                                  env={**os.environ, "SDL_AUDIO_DRIVER": "dummy"}, **({"creationflags": 0x08000000} if os.name == "nt" else {}))
        self.seconds, self.goal = seconds, None

    def ask(self, row, answers=()):
        """What it says to this row: the answer to it, and the words of what was asked on the way."""
        answers, asked = list(answers), []
        self.p.stdin.write(json.dumps(row, ensure_ascii=False) + "\n"), self.p.stdin.flush()
        while True:
            said = self.p.stdout.readline()
            if not said:
                raise No("the room ended without a word")
            got = json.loads(said)
            if "goal" in got:
                self.goal = got["goal"]
            if "asks" in got:
                asked.append(got["asks"])
                if not answers:
                    raise No("it asks whether something may run, and the page does not say what is answered: %s" % " ".join(got["asks"]["says"])[:200])
                self.p.stdin.write(json.dumps({"answer": answers.pop(0)}) + "\n"), self.p.stdin.flush()
            elif "not" in got and "came" not in got:
                raise No(got["not"])
            elif "made" in got or "came" in got or "same" in got:
                if answers:
                    raise No("the page says what is answered, and nothing was asked")
                return got, asked

    def close(self):
        try:
            self.p.stdin.close()
            self.p.wait(30)
        except (OSError, subprocess.TimeoutExpired):
            self.p.kill()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()


class Folder:
    """In a room's place where a quest has files and a shell's lines, and no session: a folder of its own, gone when this is closed.
    It has no fence. So it is for the lines of this repository's own quests alone, and never for one that somebody typed."""

    def __init__(self):
        self.at, self.goal, self.made_of = "", None, None

    def ask(self, row, answers=()):
        if "same_of" in row:
            return {"same": [r.rstrip() for r in row["same_of"]]}, []
        if "make" in row or "anew" in row:
            self.made_of = row.get("make", self.made_of)
            self.close()
            self.at = tempfile.mkdtemp(prefix="weaveros-book-")
            for name, what in self.made_of["room"]["files"].items():
                to = os.path.join(self.at, name)
                os.makedirs(to if name.endswith("/") else os.path.dirname(to), exist_ok=True)
                if what.startswith("text:"):
                    with open(to, "w", encoding="utf-8", newline="\n") as f:
                        f.write(what[5:])
            got = {"made": True}
        elif row.get("at") != "shell" or not (shell := shutil.which("powershell") or shutil.which("pwsh")):
            raise No("this takes a session, or a PowerShell, which is not here")
        else:
            r = subprocess.run([shell, "-NoProfile", "-NonInteractive", "-Command", "[Console]::OutputEncoding = [Text.Encoding]::UTF8; " + row["run"]], cwd=self.at,
                               capture_output=True, text=True, encoding="utf-8", timeout=60)
            rows = [line.rstrip().replace(self.at, "{room}") for line in (r.stdout + r.stderr).splitlines()]
            while rows and not rows[-1]:
                rows.pop()
            while rows and not rows[0]:
                rows.pop(0)
            got = {"came": rows, "ok": r.returncode == 0}
        of = [self.is_so(each) for each in self.made_of.get("done", [])]
        self.goal = {"done": all(of), "of": of}
        return got, []

    def is_so(self, row):
        there = os.path.join(self.at, row.get("there") or row.get("gone") or row["file"])
        if "file" not in row:
            return os.path.exists(there) == ("there" in row)
        try:
            with open(there, encoding="utf-8-sig") as f:
                return row["has"] in f.read()
        except OSError:
            return False

    def close(self):
        shutil.rmtree(self.at, ignore_errors=True) if self.at else None

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()


def answers_of(step):
    said = step.get("answer", [])
    return [said] if isinstance(said, str) else said


def row_of(step):
    if "drag" in step:
        return {"drag": step["drag"], "to": step["to"]}
    return {"look": step["look"]} if "look" in step else {"run": step["type"], **({"at": step["at"]} if "at" in step else {})}


def rows_asked(asked):
    return [row for each in asked for row in each["says"] if row]


class Run:
    """The examples of a page, run. `tells` hears each thing that was seen: (what, whether it holds, how it was seen)."""

    def __init__(self, program, tells, takes=None):
        self.program, self.tells, self.takes = program, tells, takes

    def step(self, room, where, step):
        """One example: held against what the page has, or taken as that."""
        if "press" in step:
            return
        try:
            got, asked = room.ask(row_of(step), answers_of(step))
        except No as e:
            return self.tells("%s: `%s` runs" % (where, next(step[a] for a in ACTS if a in step)), False, str(e))
        came, says = got["came"], rows_asked(asked)
        refused = got.get("ok") is False
        same = lambda rows: room.ask({"same_of": rows})[0]["same"]  # noqa: E731
        if self.takes:  # what differs by its times and numbers alone stays as it is, so that a person sees what is really new
            if "shows" in step and same(step["shows"]) == same(came) and same(step.get("asks", [])) == same(says) and refused == step.get("refused", False):
                return
            if self.takes(where, step, came, refused):
                step.pop("asks", None), step.pop("refused", None)
                step.update(shows=came, **({"asks": says} if says else {}), **({"refused": True} if refused else {}))
            return
        self.tells("%s: `%s` says what the page has" % (where, next(step[a] for a in ACTS if a in step)), same(step.get("shows", [])) == same(came), "\n".join(came))
        self.tells("%s: and asks what the page has" % where, same(step.get("asks", [])) == same(says), says) if says or step.get("asks") else None
        self.tells("%s: and is %srefused" % (where, "" if step.get("refused") else "not "), refused == step.get("refused", False), came) if refused or step.get("refused") else None

    def quest(self, name, q):
        # A repository is made by the room's program alone, and git's lines are run in its fence.
        with Folder() if isinstance(q["room"], dict) and not q["room"].get("session", True) and not q["room"].get("repo") else Room(self.program) as room:
            room.ask({"make": {"room": q["room"], "done": q["done"]}})
            self.tells("%s: it is not done before it was begun" % name, room.goal and not room.goal["done"], room.goal)
            for n, step in enumerate(q["steps"], 1):
                self.step(room, "%s %d" % (name, n), step)
            self.tells("%s: its steps lead there" % name, room.goal and room.goal["done"], room.goal)
            for n, step in enumerate(q.get("back", []), 1):
                self.step(room, "%s, back %d" % (name, n), step)
            if q.get("back"):
                self.tells("%s: and the way back leads back" % name, room.goal and not room.goal["done"], room.goal)
            for n, step in enumerate(q["steps"], 1):
                for m, other in enumerate(step.get("or", []), 1):
                    room.ask({"anew": True})
                    for before in q["steps"][:n]:
                        room.ask(row_of(before), answers_of(before))
                    self.step(room, "%s %d, or %d" % (name, n, m), other)
            for way in q.get("ways", []):
                room.ask({"anew": True})
                try:
                    for m, line in enumerate(way["lines"], 1):
                        line = {"type": line} if isinstance(line, str) else line
                        self.step(room, "%s, another way %d" % (name, m), line) if told(line) else room.ask(row_of(line), answers_of(line))
                    self.tells("%s, another way: %s" % (name, way["say"]), room.goal["of"] == way["done"], room.goal)
                except No as e:
                    self.tells("%s, another way: %s" % (name, way["say"]), False, str(e))

    def entry(self, name, e):
        with Room(self.program) as room:
            for where in ("comes", "wrong"):
                for n, step in enumerate(e.get(where, []), 1):
                    if n == 1 or where == "wrong":  # what goes wrong is tried in a room that nothing was done in
                        room.ask({"make": {"room": e.get("room", {})}})
                    self.step(room, "%s, %s %d" % (name, where, n), step)


def built():
    """The terminal's program, of this clone's build or of the folder that was handed out."""
    name = "weaveros" + (".exe" if os.name == "nt" else "")
    return next((p for p in (os.path.join(REPO, "build", "weaveros", name), os.path.join(REPO, name)) if os.path.isfile(p)), "")


def main(words):
    also = "--also-refusals" in words
    words = [w for w in words if w != "--also-refusals"]
    what, names = (words[0] if words else ""), words[1:]
    if what not in ("", "run", "write"):
        print(__doc__, file=sys.stderr)
        return 2
    book, program = Book(), built()
    all_ = faults(book, words_of(program) if program else {})
    if not what:
        print("\n".join(all_) or "help/ holds: %d quests, %d entries." % (len(book.quests), len(book.words)))
        return 1 if all_ else 0
    if not program:
        print("book: WeaverOS is not built here, and an example runs in the real one", file=sys.stderr)
        return 1
    sys.path.insert(0, os.path.join(HELP, "rooms", "garden"))
    import zips
    if lacks := zips.made():
        print("book: " + lacks, file=sys.stderr)
        return 1
    red, changed = [], []

    def tells(said, holds, seen=""):
        if not holds:
            red.append(said)
            print("NOT SO  %s\n        %s" % (said, str(seen).replace("\n", "\n        ")))

    def takes(at, step, came, refused):
        if step.get("shows") and refused != step.get("refused", False) and not also:
            red.append(at)
            print("NOT TAKEN  %s: `%s` was %srefused until now, and is%s. When that is right: --also-refusals\n        %s" % (
                at, step.get("type"), "" if step.get("refused") else "not ", "" if refused else " not any more", "\n        ".join(came)))
            return False
        if step.get("shows") != came:
            changed.append(at)
        return True

    run = Run(program, tells, takes if what == "write" else None)
    for where_, pages, how in (("tasks", book.quests, run.quest), ("words", book.words, run.entry)):
        for name, page in pages.items():
            if names and name not in names:
                continue
            try:
                how(name, page)
            except No as e:
                tells("%s: a room for it" % name, False, str(e))
            if what == "write":
                book.write("%s/%s.json" % (where_, name), page)
    print("%d do not hold." % len(red) if red else "All of them hold.", ("%d are other than they were: `git diff help` shows them." % len(changed)) if what == "write" else "")
    return 1 if red else 0


if __name__ == "__main__":
    for each in (sys.stdout, sys.stderr):
        each.reconfigure(encoding="utf-8", errors="replace")
    sys.exit(main(sys.argv[1:]))
