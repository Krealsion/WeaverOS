"""map: a question to the source of a program, and an answer in a few rows. It builds nothing and runs nothing: it reads the text, and what the last build left.

    python kit/map/map.py who Session::place            who comes to this function, and over which borders
    python kit/map/map.py cost terminal/program.hpp     what a change to these files costs: what is compiled, begun anew, and whose yes it takes
    python kit/map/map.py cost v1..v2                   the same for a step between two commits; without a word for what is changed here now
    python kit/map/map.py silent takes_focus            of a function that each kind may answer for itself: which do, and which are silent and get the rule
    python kit/map/map.py message WindowWays            who hears this message, and who sends it
    python kit/map/map.py touches bytes_of              what a function, or a file, touches outside of itself: files, windows, the clock, chance, ...

It asks the project in whose folder it is typed, and WeaverOS itself where that is none; `--in <folder>` names another, as one that `weaveros.py make` built.
Each answer says of which commit and of which build it is, and what it cannot see. "I found nobody" is never "there is nobody".
"""
import argparse
import collections
import json
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..")]
import outside  # noqa: E402
import record  # noqa: E402
import text  # noqa: E402

REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
MOST = 30  # rows of one kind, unless all are asked for

UNSEEN = {
    "who": "what is called by way of a stored function or a table of virtual ones, by a name in a letter, by another language, or by the system itself",
    "cost": "a file that is read while it runs, as a page or a picture, and what is built by another folder than this one",
    "silent": "a kind that a macro or a template makes, and which of them is in a window just now",
    "message": "a message whose name is put together while it runs, and who sends by a pattern, as a rule or a flow does",
    "touches": "where a stored function or a virtual one leads, and what a library does that was not built here",
}
#: What has to be begun anew for a program of WeaverOS's own, and whose word that takes.
BEGUN = {"weaveros": ("the terminal is begun anew: `restart`", ""), "living-core": ("the session goes over to a new core", "its person, in the session's own window"),
         "living-session": ("the session ends, and is begun anew", "its person"), "weaveros-keeper": ("the keeper is put in place anew: `update`", "its person"),
         "weaveros-root": ("root's window is another from its next start on", "")}


class No(Exception):
    """Why there is no answer, in words."""


def plural(n, one, more=""):
    return "%d %s" % (n, one if n == 1 else more or one + "s")


def listed(words, most=6):
    words = list(words)
    return ", ".join(words[:most]) + (" and %d more" % (len(words) - most) if len(words) > most else "")


def last(name):
    """`place` of `living::Session::place`, and of `zen::Screen::on(Copy)` `on`."""
    return name.split("(")[0].split("::")[-1]


def bare(key):
    return key.split("\0")[0]


def short(name):
    """`zen::Screen::on(zen::msg::Copy)` as `zen::Screen::on(Copy)`."""
    return re.sub(r"\((?:\w+::)+(\w+)\)$", r"(\1)", name)


class Map:
    def __init__(self, folder="", build="", at="", keep=True):
        self.root = self._root(folder)
        self.at = at
        build = os.path.abspath(build) if build else record.find(self.root)
        if at and not text.git(self.root, "rev-parse", "--verify", "-q", at + "^{commit}"):
            raise No("there is no commit %s in %s" % (at, self.root))
        self.record = record.Record(build, keep) if build else None
        if self.record and not self.record.units:
            self.record = None
        self.tops = self._tops()
        try:
            read = {record.one(p) for u in self.record.units for p in u.reads} if self.record else set()  # of another repository only what went into this build
            self.text = text.Text({"" if one == self.root else name: {f: words for f, words in text.files(one, at if one == self.root else "").items() if one == self.root or record.one(os.path.join(one, f)) in read}
                                   for one, name in self.tops.items()})
        except LookupError as e:
            raise No(str(e))
        self._graph = self._built = None

    # ---- what there is ----

    @staticmethod
    def _root(folder):
        at = os.path.abspath(folder or ".")
        if folder and not os.path.isdir(at):
            raise No("there is no folder %s" % at)
        found, up = "", at
        while True:  # the outermost project that this folder is in, so that one of its parts is asked about with all of it
            if os.path.isfile(os.path.join(up, "CMakeLists.txt")):
                found = up
            if os.path.exists(os.path.join(up, ".git")) or os.path.dirname(up) == up:
                break
            up = os.path.dirname(up)
        if not found and folder:
            raise No("%s is in no project: there is no CMakeLists.txt in it, or above it" % at)
        if not found and not os.path.isfile(os.path.join(REPO, "CMakeLists.txt")):
            raise No("%s is in no project, and WeaverOS is here without its source: name one with `--in <folder>`" % at)
        return found or REPO

    @staticmethod
    def _called(top):
        try:
            with open(os.path.join(top, "CMakeLists.txt"), encoding="utf-8", errors="replace") as f:
                m = re.search(r"^\s*project\s*\(\s*\"?([\w.+-]+)", f.read(), re.M | re.I)
        except OSError:
            m = None
        return m[1] if m else os.path.basename(top)

    def _tops(self):
        """{folder: name} of each source that went into it: this one first, and each repository beside it."""
        out, seen = {self.root: self._called(self.root)}, {}
        if not self.record:
            return out
        inside, build = record.one(self.root) + os.sep, record.one(self.record.build) + os.sep
        for folder in {os.path.dirname(p) for u in self.record.units for p in u.reads if p.lower().endswith(text.ENDS)}:
            if record.one(folder + os.sep).startswith(inside) and not record.one(folder + os.sep).startswith(build):
                continue
            up = self.record.called(folder)
            way, top = [], ""  # its repository, or else the outermost folder with a project in it
            while up not in seen and os.path.dirname(up) != up:
                way.append(up)
                if os.path.isfile(os.path.join(up, "CMakeLists.txt")):
                    top = up
                if os.path.exists(os.path.join(up, ".git")) or os.path.basename(os.path.dirname(up)) == "_deps" and up.endswith("-src"):
                    top = up
                    break
                up = os.path.dirname(up)
            top = seen.get(up, "") or top
            for each in way:
                seen[each] = top if top and (each + os.sep).startswith(top + os.sep) else ""
        for top in sorted(set(seen.values()) - {""}):
            if record.one(top) != record.one(self.root):
                out[top] = self._called(top)
        return out

    def shown(self, path):
        """A path as the answer has it: from this project's folder, or behind its repository's name."""
        for top, name in sorted(self.tops.items(), key=lambda t: -len(t[0])):
            if record.one(path).startswith(record.one(top) + os.sep):
                rest = os.path.normpath(path)[len(os.path.normpath(top)) + 1:].replace("\\", "/")
                if self.record and self.record.by.startswith("Visual"):
                    rest = next((f for f in self._files() if f.lower() == (rest if top == self.root else name + "/" + rest).lower()), rest)
                    return rest
                return rest if top == self.root else name + "/" + rest
        return os.path.basename(path)

    def _files(self):
        return self.text.text

    def repository(self, file):
        head = file.split("/")[0]
        return head if head in [n for t, n in self.tops.items() if t != self.root] and file in self.text.text else ""

    def of(self):
        """Of what the answer is: the commit, and the build."""
        def commit(top):
            head = text.git(top, "rev-parse", "--short", "HEAD").strip()
            changed = len([r for r in text.git(top, "status", "--porcelain").splitlines() if r.strip()]) if head else 0
            return (head or "no commit") + (" and %s" % plural(changed, "changed file") if changed else "")
        out = {"text": {name: self.at if self.at and top == self.root else commit(top) for top, name in self.tops.items() if top == self.root or os.path.exists(os.path.join(top, ".git"))}}
        r = self.record
        if r:
            old = [u for u in r.units if u.older]
            out["build"] = {"folder": r.build.replace("\\", "/"), "by": r.by, "last": time.strftime("%Y-%m-%d %H:%M", time.localtime(r.time)), "sources": len(r.units),
                            "older": [self.shown(u.source) for u in old]}
        return out

    # ---- who calls whom ----

    def graph(self):
        """(to, down, back, units, handed, kept, tables, hears), once: a name that no other file can see has its object's number behind it, as two may be called alike."""
        if self._graph or not self.record:
            return self._graph
        to, down, units, handed, kept, tables, hears, says = {}, collections.defaultdict(set), {}, set(), set(), {}, collections.defaultdict(set), {}
        for i, (u, said) in enumerate(self.record.calls()):
            own = {f[0] for f in said["functions"] if f[1]}
            key = lambda n: "%s\0%d" % (n, i) if n in own else n  # noqa: E731, B023 - used at once
            for name, _, refs, hand, pieces in said["functions"]:
                k = key(name)
                if pieces:
                    down[k].update(map(key, pieces))
                to.setdefault(k, set()).update(map(key, refs))
                units.setdefault(k, []).append(u)
                if hand:
                    handed.add(k)
                for n in (name, *refs):
                    if n.startswith("loom::WeaveBase<") and n not in hears:
                        self._hears(n, hears)
            for name, writer, refs in said["made"]:  # what the library's own text does not name is called by who wrote what it was made for
                if name not in says:
                    f = self.where(name)
                    says[name] = set(re.findall(r"\w+", self.text.bare[f.file][f.first:f.end])) if f else set()
                for t in refs:
                    to.setdefault(key(name) if last(t) in says[name] else key(writer), set()).add(key(t))
            kept.update(said["kept"])
            kept.update("fixed " + n for n in said["fixed"])
            for t, those in said["tables"].items():
                tables.setdefault(re.sub(r"^const |::`vftable'$|^vtable for ", "", t), those)
        back = collections.defaultdict(set)
        for f, refs in to.items():
            for t in refs:
                back[t].add(f)
        kinds = collections.defaultdict(set)
        for who, those in hears.values():
            kinds[who] |= those
        self._graph = argparse.Namespace(to=to, down=down, back=back, units=units, handed=handed, kept=kept, tables=tables, hears=kinds)
        return self._graph

    @staticmethod
    def _hears(name, into):
        """`loom::WeaveBase<living::Windows,zen::msg::Held,loom::Accept<zen::msg::Picture,...> >::on`: a weave says in its type what it hears."""
        parts, deep, now = [], 0, ""
        for c in name[len("loom::WeaveBase<"):]:
            deep += (c == "<") - (c == ">")
            if deep < 0:
                break
            if c == "," and deep == 0:
                parts.append(now.strip())
                now = ""
            else:
                now += c
        parts.append(now.strip())
        accepts = next((p for p in parts if p.startswith("loom::Accept<")), "")
        into[name] = (parts[0].replace("struct ", "").replace("class ", ""), {re.sub(r"[<>\s]|struct |class ", "", w) for w in accepts[len("loom::Accept<"):].split(",")} - {""})

    def _older_of(self, rows):
        """The units of before that have a file of this answer in them: what the record knows of it, or does not know, is from before."""
        if not self.record:
            return []
        tops = {name: top for top, name in self.tops.items() if top != self.root}
        files = {r["file"] for r in rows if r.get("file")}
        paths = {record.one(os.path.join(tops[f.split("/")[0]], f.partition("/")[2]) if self.repository(f) else os.path.join(self.root, f)) for f in files}
        return [u for u in self.record.units if u.older and any(record.one(p) in paths for p in u.reads)]

    def programs(self, key):
        g = self.graph()
        return sorted({p for u in g.units.get(key, ()) for p in u.programs}) if g else []

    def built(self, file):
        """Whether this file went into the build: of two that say the same function, for Windows and for Linux, one did."""
        if self._built is None:
            self._built = {self.shown(p) for p in {p for u in self.record.units for p in u.reads if p.lower().endswith(text.ENDS)}} if self.record else set()
        return file in self._built

    def where(self, name):
        """The place in the text of a function of the record, or None."""
        those = sorted((f for f in self.text.named(name) if f.name == name.split("(")[0]), key=lambda f: not self.built(f.file))
        given = re.search(r"\((?:\w+::)*(\w+)\)$", name)
        if given:
            those = [f for f in those if re.search(r"\b%s\b" % given[1], f.head.partition("(")[2])] or those
        return those[0] if those else None

    @staticmethod
    def plumbing(name):
        """What only passes on: the library's, and the bus's own."""
        return name.startswith(("std::", "loom::WeaveBase", "loom::detail::", "loom::Mail::", "loom::Bus::", "loom::to_value", "zen::detail::", "`", "__", "dynamic ", "operator")) or not name

    def matching(self, word):
        """The functions that are meant by a word: [name], out of the text and out of the record; all of the name, or how it ends."""
        want, g = word.replace("()", "").strip(), self.graph()
        given = re.search(r"\(([\w:]+)\)$", want)
        names = {f.name for f in self.text.named(want)}
        if g:
            bases = ("::" + want.split("(")[0], want.split("(")[0])
            names |= {bare(k) for k in (*g.to, *g.back) if bare(k).split("(")[0].endswith(bases[0]) or bare(k).split("(")[0] in (bases[1], "__imp_" + bases[1])}
            names -= g.kept | {n for n in names if self.plumbing(n) and not want.startswith("std::") and not self.text.named(n)}
            on = {bare(k).split("(")[0] for k in g.to if re.search(r"\([\w:]+\)$", bare(k))}
            names = {n for n in names if n not in on or not any(m.startswith(n + "(") for m in names)}
            if given:
                names = {n for n in names if n.endswith((given[0], "::" + given[0][1:]))}
        return sorted(names)

    # ---- the five questions ----

    def who(self, word, deep=3, most=MOST):
        names = self.matching(word)
        if not names:
            return self._nobody_called(word)
        if len(names) > 6:
            raise No("%s are called `%s`. Which is meant? %s" % (plural(len(names), "function"), word, listed(map(short, names), 12)))
        g, rows, ways, direct, hidden, by_text = self.graph(), [], [], set(), 0, []
        virtual = [n for n in names if g and any(n in those for those in g.tables.values())]
        for name in names:
            keys = [k for k in (*g.to, *g.back) if bare(k) == name] if g else []
            rows += [{"depth": 0, "name": short(name), **place, "programs": self.programs(name)} for place in self._places(name)]
            seen, first = set(keys), {}
            hidden += self._up(keys, 1, deep, seen, rows, ways, [name], direct, first, most)
            by_text += self._by_text(name, {bare(k) for k in seen} if g else set(), rows)
        found = len(direct) + len(by_text)
        many = "" if len(names) == 1 else " (%s of that name)" % len(names)
        if found:
            lead = "%s to `%s`%s%s." % (plural(found, "function comes", "functions come"), word, many, ": " + listed(sorted({last_two(short(bare(d))) for d in direct}) or [b["name"] for b in by_text], 4))
        else:
            lead = "I found nobody who comes to `%s`%s, which is not to say that there is nobody: I do not see %s." % (word, many, UNSEEN["who"])
        notes = []
        if virtual:
            notes.append("`%s` can be answered by each kind for itself: whoever calls it by way of a kind that it is made from is not seen here. `silent %s` says which do." % (last(virtual[0]), last(virtual[0])))
        if hidden:
            notes.append("%d more are not shown: `--all`." % hidden)
        return {"answer": lead, "rows": rows, "ways": ways, "notes": notes, "units": [u for n in names for u in (g.units.get(n, ()) if g else ())] + self._older_of(rows)}

    def _places(self, name):
        """Where it stands: once, or once for each system that has its own."""
        those = [f for f in self.text.named(name) if f.name == name.split("(")[0]]
        those = those if len({f.file for f in those}) == len(those) else [f for f in (self.where(name),) if f]
        return [{"file": f.file, "row": f.row, "says": self.text.line(f.file, f.row)} for f in those] or [{}]

    def _callers(self, keys):
        """Who calls one of these, without what only passes on."""
        g, out, todo, seen = self.graph(), set(), list(keys), set(keys)
        while todo:
            for f in g.back.get(todo.pop(), ()):
                if f in seen:
                    continue
                seen.add(f)
                if not self.plumbing(bare(f)):
                    out.add(f)
                elif not bare(f).startswith("loom::WeaveBase"):  # that one is all weaves at once: from there a message leads on, and no call
                    todo.append(f)
        return out

    def _up(self, keys, depth, deep, seen, rows, ways, way, direct, first, most):
        if not keys or not self.graph():
            return 0
        g, hidden, callee = self.graph(), 0, bare(keys[0])
        on = re.search(r"^(.*)::on\(([\w:]+)\)$", callee)
        over = self._senders(on[2]) if on else {}
        callers = sorted(self._callers(keys) - seen, key=lambda k: (bare(k).split("::")[:-1] != callee.split("::")[:-1], bare(k)))
        if depth == 1:
            direct.update(map(bare, callers))
        steps = [(k, None) for k in callers] + [(k, on[2]) for k in sorted(over) if k not in seen and k not in callers]
        if depth == 1 and on:
            direct.update(bare(k) for k, m in steps if m)
        shown = set()
        for k, message in steps:
            if (bare(k), message) in shown:  # one that several objects have a copy of
                continue
            shown.add((bare(k), message))
            if len(rows) >= most:
                hidden += 1
                continue
            seen.add(k)
            name, border = bare(k), self._border(k, keys[0], message)
            row = {"depth": depth, "name": short(name), **self._call(name, last(callee), message), "programs": self.programs(k), **({"border": border} if border else {})}
            rows.append(row)
            before = len(ways)
            if depth < deep:
                hidden += self._up([k], depth + 1, deep, seen, rows, ways, [name, *way], direct, first, most)
            if len(ways) == before:
                ways.append([name, *way])
        return hidden

    def _border(self, caller, callee, message):
        a, b = (self.where(bare(k)) for k in (caller, callee))
        there, here = (self.repository(f.file) if f else None for f in (a, b))
        out = ["the message %s" % last(message)] if message else []
        mine, theirs = set(self.programs(caller)), set(self.programs(callee))
        if message and mine and theirs and not mine & theirs:
            out.append("another program")
        if there is not None and here is not None and there != here:
            out.append("another repository: %s" % (there or self.tops[self.root]))
        return ", ".join(out)

    def _call(self, name, word, message=""):
        """Where in this function the other one is called."""
        f = self.where(name)
        if not f:
            return {}
        words = self.text.bare[f.file]
        what = re.escape(last(message) if message else word.replace("__imp_", ""))
        m = re.compile(r"\b%s\s*(?:<[^;(){}]*>)?\s*\(" % what).search(words, f.start, f.end) or re.compile(r"\b%s\b" % what).search(words, f.start, f.end)  # called, or handed on
        row = self.text.row(f.file, m.start()) if m else f.row
        return {"file": f.file, "row": row, "says": self.text.line(f.file, row)}

    def _senders(self, message):
        """Who makes one of these, by its whole name."""
        g, out, name, space = self.graph(), set(), last(message), message.split("::")[:-1]
        if g:
            those = [t for t in g.back if re.search(r"^loom::(?:Mail::(?!on)|Bus::|to_value)\w*<%s>$" % message, t) or t == message + "::zen_fields"]
            out = {k for k in self._callers(those) if not bare(k).startswith("loom::") or space[:1] == ["loom"]} if those else set()
        for file, bare_ in self.text.bare.items():
            if "test" in os.path.basename(file):
                continue
            for m in re.finditer(r"(?<![\w<:])((?:\w+::)*)%s\s*(?:\{|\w+\s*[={;])" % name, bare_):
                f, said_ = self.text.around(file, m.start()), m[1].split("::")[:-1]
                if space and (said_ != space[len(space) - len(said_):] if said_ else not f or f.name.split("::")[0] != space[0]):
                    continue  # another one that is called like it
                if f and not re.search(r"\bstruct\s+$", bare_[max(0, m.start() - 9):m.start()]):
                    out.add(f.name)
        return {k: 1 for k in out if not re.search(r"(^|::)%s(::|$)" % name, bare(k))}

    def _by_text(self, name, known, rows):
        """Who has a call of it in the text, and none in the record: the compiler has put it into its caller, or that file was never built."""
        word, out = last(name).replace("__imp_", ""), {}
        if not re.fullmatch(r"~?\w+", word) or word.startswith("~"):
            return []
        same = {f.name for f in self.text.functions if last(f.name) == word}
        for file, at in self.text.calls(word):
            f = self.text.around(file, at)
            if not f or f.name in known or f.name == name or "test_" in file or not self._can_mean(name, f, file, at, same):
                continue
            out.setdefault((f.name, file), {"depth": 1, "name": f.name, "file": file, "row": self.text.row(file, at), "says": self.text.line(file, self.text.row(file, at)), "programs": [],
                                    "by": "the text"})
        rows.extend(list(out.values())[:12])
        return list(out.values())

    def _can_mean(self, name, caller, file, at, same):
        """Whether `x.place(` in this function can be this very one: by the kind that is written before it, or as there is no other of that name."""
        if len(same) <= 1:
            return True
        parent = name.rpartition("::")[0]
        kind = parent.split("::")[-1]
        before = self.text.bare[file][max(0, at - 80):at]
        m = re.search(r"([\w>)\]]+)\s*(::|\.|->)\s*$", before)
        if m and m[2] == "::":
            return m[1] == kind
        if not m:  # called by its bare name: by one of the same kind, or of its own space
            return not parent or caller.name.startswith(parent + "::") or any(k != kind and kind in self.text.line_of(k) for k in caller.name.split("::")[:-1][-1:])
        d = re.findall(r"\b(\w+)(?:<[^;<>]*>)?\s*[&*]?\s+[&*]?%s\b" % re.escape(m[1]), self.text.bare[file][:at]) if re.fullmatch(r"\w+", m[1]) else []
        return bool(d) and d[-1] == kind

    def _nobody_called(self, word):
        """No function has that name. Where the words stand in the text is what one who sees them in a window needs."""
        places = []
        want = re.compile(r"(?<!\w)%s(?!\w)" % re.escape(word), re.I)
        for file, words in self.text.text.items():
            for m in want.finditer(words):
                f = self.text.around(file, m.start())
                row = self.text.row(file, m.start())
                places.append({"depth": 0, "name": f.name if f else "(in no function)", "file": file, "row": row, "says": self.text.line(file, row), "programs": []})
        near = sorted({f.name for f in self.text.functions if word.lower().replace("_", "") in last(f.name).lower().replace("_", "")}, key=len)
        if not places:
            raise No("nothing in %s is called `%s`, and those words stand nowhere in it.%s" % (" or ".join(self.tops.values()), word, " Do you mean %s?" % listed(near, 8) if near else ""))
        own = [p for p in places if not self.repository(p["file"]) and "test" not in p["file"]] or places
        return {"answer": "No function is called `%s`. %s in the text, and here they are:" % (word, plural(len(own), "place has those words", "places have those words")), "rows": own[:12], "ways": [],
                "notes": (["%d more are not shown." % (len(own) - 12)] if len(own) > 12 else []) + (["Functions with that in their name: %s." % listed(near, 8)] if near else []), "units": []}

    def cost(self, words, most=8):
        if not self.record:
            raise No("there is no build of %s here, and what a change costs is known from that: build it once" % self.tops[self.root])
        r, what = self.record, "these files"
        step = [w for w in words if ".." in w and not os.path.exists(os.path.join(self.root, w))]
        if step or not words:
            changed = text.git(self.root, "diff", "--name-only", step[0]).splitlines() if step else \
                [row[3:].split(" -> ")[-1].strip('"') for row in text.git(self.root, "status", "--porcelain", "-uall").splitlines()]
            if not changed:
                raise No("nothing is changed %s" % ("from %s to %s, or one of the two is not here" % tuple(step[0].split("..", 1)) if step else "here"))
            what = "the step %s" % step[0] if step else "what is changed here now"
            words = changed
            paths = {record.one(os.path.join(self.root, w)) for w in changed}
        else:
            read = {record.one(p): p for u in r.units for p in u.reads}
            paths, none = set(), []
            for w in words:
                end = record.one(w)
                those = {p for p in read if p == record.one(os.path.join(self.root, w))} or {p for p in read if p.endswith(os.sep + end)}
                if not those and not os.path.exists(os.path.join(self.root, w)) and not any(f.endswith(w.replace("\\", "/")) for f in self.text.text):
                    none.append(w)
                paths |= those
            if none:
                raise No("no file here is called %s" % listed(none))
            what = listed(words, 3)
        hit = {u: ({one for one in map(record.one, u.reads) if one in paths}, record.one(u.source) in paths) for u in r.units}
        hit = {u: v for u, v in hit.items() if v[0]}
        built = {record.one(u.source) for u in r.units}
        new = sorted({f for w in words for f in self.text.text if f == w.replace("\\", "/") and f.endswith((".cpp", ".cc", ".cxx")) and record.one(os.path.join(self.root, f)) not in built})
        news = ["In no build here, as it is new or for another system, and on top of that where it is built: %s." % listed(new)] if new else []
        if not hit:
            return {"answer": "For %s nothing is compiled anew, as far as the last build shows; I do not see %s." % (what, UNSEEN["cost"]), "rows": [], "ways": [], "notes": news, "units": []}
        own = [u for u, (_, itself) in hit.items() if itself]
        rows, begun, doing = [], collections.Counter(p for u in hit for p in u.programs), []
        tests = [p for p in begun if re.match(r"(test|check|try|boxed-piece|zen_)", p)]
        for p, n in begun.most_common():
            if p not in tests:
                how, yes = self._begun(p)
                rows.append({"name": p, "count": n, "words": how, **({"yes": yes} if yes else {})})
                doing.append({"who": "you", "what": how[0].upper() + how[1:] + ".", "line": ""})
                doing += [{"who": yes.split(",")[0], "what": "Say yes to it%s." % yes[len(yes.split(",")[0]):], "line": ""}] if yes else []
        by = collections.Counter(p for u, (those, itself) in hit.items() if not itself for p in those)
        alone = collections.Counter(next(iter(those)) for those, itself in hit.values() if not itself and len(those) == 1)
        heads = [{"file": self.shown(next(q for u in hit for q in u.reads if record.one(q) == p)), "count": n, "alone": alone[p]} for p, n in by.most_common(most)]
        other = sorted({self.repository(self.shown(next(q for u in hit for q in u.reads if record.one(q) == p))) for p in {p for those, _ in hit.values() for p in those}} - {""})
        notes = ["%s, which is a repository of its own: it comes in here only once that has it, and whoever keeps it says so." % listed(other)] if other else []
        why = "all of them because of a header" if not own else "as %s changed" % ("it was" if len(hit) == 1 else "they were") if len(own) == len(hit) else "%d as they were changed, %d because of a header" % (len(own), len(hit) - len(own))
        lead = "%d of %s %s compiled anew for %s, %s." % (len(hit), plural(len(r.units), "source"), "is" if len(hit) == 1 else "are", what, why)
        notes += news
        if tests:
            notes.append("%s of its own to try it with are linked anew as well." % plural(len(tests), "program"))
        return {"answer": lead, "rows": rows, "headers": heads, "ways": [], "to do": doing, "notes": notes, "units": list(hit)}

    def _begun(self, program):
        stem, made = re.sub(r"^lib|\.(exe|dll|so|wasm)$", "", program), self.record.made.get(program, "")
        if stem in BEGUN and self.tops[self.root] == "weaveros":
            return BEGUN[stem]
        if program.endswith(".wasm") or program.endswith((".dll", ".so")) and (os.path.basename(os.path.dirname(made)) == "pieces" or self.tops[self.root] != "weaveros"):
            return "the application takes it up while it runs", "its person, once for each new build"
        return "it is linked anew", ""

    def silent(self, word):
        name, t = last(word), self.text
        rule = re.compile(r"\bvirtual\b[^;{}]*?\b%s\s*\([^;{}]*?(?:;|\{)" % re.escape(name))
        bases = []
        for kinds in t.kinds.values():
            for k in kinds:
                body = t.bare[k.file][k.start:k.end]
                m = rule.search(body)
                if m and (len(word.split("::")) < 2 or k.name.endswith(word.rpartition("::")[0])) and self._innermost(k.file, k.start + m.end() - 1) is k:
                    bases.append((k, k.start + m.start()))
        if not bases:
            raise No("no kind here has a function `%s` that others may answer for themselves (`virtual`)" % word)
        bases.sort(key=lambda b: -sum(b[0].name.split("::")[-1] in t.line_of(n) for n in t.kinds))
        base, at = bases[0]
        own = {}
        for f in t.functions:
            if last(f.name) == name and "::" in f.name:
                own.setdefault(f.name.split("::")[-2], f)
        for n, kinds in t.kinds.items():  # said there, and written elsewhere
            for k in kinds:
                m = re.search(r"\b%s\s*\([^;{}]*\)[^;{}]*\boverride\b[^;{}]*;" % re.escape(name), t.bare[k.file][k.start:k.end])
                if m and n not in own and self._innermost(k.file, k.start + m.start()) is k:
                    own[n] = None
        top, rows, silent = base.name.split("::")[-1], [], set()
        for n in sorted(t.kinds):
            line = t.line_of(n)
            if top not in line or n == top:
                continue
            who = next((k for k in line if k in own and k != top), None)
            k = t.kind(n)
            if who:
                f = own[who]
                rows.append({"name": k.name, "file": k.file, "row": k.row, "itself": True, "words": self._body(f) if f else "", **({"from": who} if who != n else {})})
            else:
                silent.add(n)
                rows.append({"name": k.name, "file": k.file, "row": k.row, "itself": False, "words": ""})
        f = next((f for f in t.functions if f.file == base.file and base.start < f.start < base.end and last(f.name) == name), None)
        rule_ = self._body(f) if f else "nothing: each has to say it"
        lead = "%s made from `%s`: %d say `%s` themselves, %d are silent, and for those holds `%s` (%s:%d)." % (
            plural(len(rows), "kind is", "kinds are"), base.name, sum(r["itself"] for r in rows), name, len(silent), rule_, base.file, t.row(base.file, f.start if f else at))
        places, setters = self._hangs_on(base, f, silent, own, top) if f else ([], [])
        others = sorted({b.name for b, _ in bases if b.name != base.name and top not in t.line_of(b.name)})
        notes = ["Others have a `%s` of their own too: `silent %s::%s` asks about that." % (name, last_two(others[0]), name)] if others else []
        if places:
            bad = [p for p in places if not p["itself"]]
            notes.append("That hangs on what `%s` gives it. %s in %s that, %d of them on a kind that is silent:" % ("`, `".join(setters), plural(len(places), "place"), self.tops[self.root] + (" does" if len(places) == 1 else " do"), len(bad)))
        return {"answer": lead, "rows": rows, "places": places, "ways": [], "notes": notes, "units": []}

    def _innermost(self, file, at):
        return max((k for kinds in self.text.kinds.values() for k in kinds if k.file == file and k.start <= at <= k.end), key=lambda k: k.start, default=None)

    def _body(self, f):
        words = " ".join(self.text.text[f.file][f.start + 1:f.end].split())
        words = re.sub(r"^return (.*);$", r"\1", words)
        return words if len(words) < 90 else words[:86] + " ..."

    def _hangs_on(self, base, f, silent, own, top):
        """The rule asks for something of the kind's own, `_on_click`: who sets that, and where is it called, on which kind?"""
        t = self.text
        members = set(re.findall(r"\b(_\w+|\w+_)\b", t.bare[f.file][f.start:f.end]))
        inside = [g for g in t.functions if g.file == base.file and base.start < g.start < base.end and g is not f]
        setters = sorted({last(g.name) for g in inside for m in members if re.search(r"\b%s\s*=(?!=)" % m, t.bare[g.file][g.start:g.end])})
        out = []
        for s in setters:
            for file, at in t.calls(s):
                if self.repository(file) or "test" in os.path.basename(file):
                    continue
                kind = self._given_to(file, at)
                line = t.line_of(kind) if kind else []
                who = next((k for k in line if k in own and k != top), None)
                said = own.get(who) if who else None
                out.append({"file": file, "row": t.row(file, at), "name": kind or "a kind that the text does not name", "itself": bool(who), "words": self._body(said) if said else "", "says": t.line(file, t.row(file, at))})
        return sorted(out, key=lambda p: (p["itself"], p["file"], p["row"])), setters

    def _given_to(self, file, at):
        """Of which kind that is on which something is called here: `add<Text>(...).on_click(`, `row.on_click(`, or its own."""
        bare_, k = self.text.bare[file], at
        while True:  # back along `row.add<Text>(...).faint().on_click(`, over what is given to each
            m = re.search(r"(?:\.|->)\s*$", bare_[max(0, k - 40):k])
            if not m:
                break
            k -= len(m[0])
            if bare_[k - 1] != ")":
                break
            deep = 0
            while k > 0:
                k -= 1
                deep += (bare_[k] == ")") - (bare_[k] == "(")
                if deep == 0:
                    break
            m = re.search(r"(\w+)\s*(?:<\s*(?:\w+::)*(\w+)[^;(){}]*>)?\s*$", bare_[max(0, k - 120):k])
            if not m:
                return ""
            if m[2] and m[1] in ("add", "emplace", "make_unique", "make_shared"):
                return m[2]
            k = max(0, k - 120) + m.start()
        v = re.search(r"(\w+)\s*(?:\.|->)\s*$", bare_[max(0, at - 80):at])
        if v:
            d = re.findall(r"auto\s*[&*]*\s*%s\s*=[^;]*?\b(?:add|emplace|make_unique|make_shared)<\s*(?:\w+::)*(\w+)|\b(\w+)\s*[&*]\s*%s\b(?!\s*\()" % (v[1], v[1]), bare_[:at])
            return next((x for x in d[-1] if x), "") if d else ""
        f = self.text.around(file, at)
        own = f.name.split("::") if f else []
        return own[-2] if len(own) > 1 else ""

    def message(self, word):
        t, g, shapes = self.text, self.graph(), {}
        for file, words in t.text.items():
            for m in re.finditer(r"\w*SHAPE\w*\(\s*(\w+),\s*\"([\w.]+)\",\s*(\d+)", words):
                k = self._innermost(file, m.start())
                full = k.name if k else m[1]
                if word.lower() in (m[2].lower(), full.lower()) or full.lower().endswith("::" + word.lower()):
                    shapes[full] = {"name": full, "wire": m[2], "version": int(m[3]), "file": file, "row": t.row(file, m.start())}
        if len(shapes) > 1 and word not in shapes:
            raise No("%s are called `%s`. Which is meant? %s" % (plural(len(shapes), "message"), word, listed(sorted(s["wire"] for s in shapes.values()), 12)))
        if not shapes:
            raise No("no message here is called `%s`%s" % (word, self._nearly(last(word))))
        full, shape = next(iter(shapes.items()))
        called, hears, sends, names = last(full), {}, {}, []
        for who, those in (g.hears if g else {}).items():
            if full in those:
                f = next((f for f in t.functions if f.name.split("::")[-2:] == [who.split("::")[-1], "on"] and re.search(r"\b%s\b" % called, f.head)), None)
                hears[who] = {"name": who, "programs": self.programs("%s::on(%s)" % (who, full)), **({"file": f.file, "row": f.row, "says": t.line(f.file, f.row)} if f else {})}
        for f in t.functions:
            m = re.search(r"((?:\w+::)*)\b%s\b" % called, f.head.partition("(")[2]) if last(f.name) in ("on", "hear", "heard") and "::" in f.name else None
            if m and (m[1].split("::")[:-1] == full.split("::")[:-1][len(full.split("::")) - len(m[1].split("::")):]) and (m[1] or f.name.split("::")[0] == full.split("::")[0]):
                who = f.name.rpartition("::")[0]
                if not any(h.split("::")[-1] == who.split("::")[-1] for h in hears):
                    hears[who] = {"name": who, "file": f.file, "row": f.row, "says": t.line(f.file, f.row), "programs": [], "by": "the text"}
        for k in self._senders(full):
            n = bare(k)
            if n.split("(")[0].rpartition("::")[0] not in hears or last(n) != "on":
                sends[n] = {"name": short(n), **self._call(n, "", full), "programs": self.programs(k)}
        for file, words in t.text.items():
            for m in re.finditer(r'"%s"' % re.escape(shape["wire"]), words):
                row = t.row(file, m.start())
                if (file, row) != (shape["file"], shape["row"]):
                    f = t.around(file, m.start())
                    names.append({"name": short(f.name) if f else "(in no function)", "file": file, "row": row, "says": t.line(file, row), "programs": []})
        for row in text.git(self.root, "grep", "-n", "-F", '"%s"' % shape["wire"], *([self.at] if self.at else []), "--", "*.py").splitlines():
            file, n, says = row.removeprefix(self.at + ":" if self.at else "").split(":", 2)
            names.append({"name": "(Python)", "file": file, "row": int(n), "says": says.strip(), "programs": []})
        lead = "`%s` (%s, version %d) is heard by %s, and sent by %s." % (
            full, shape["wire"], shape["version"], listed([last(w) for w in hears]) or "nobody that I found", plural(len(sends), "function") if sends else "nobody that I found")
        if not hears or not sends:
            lead += " That is not to say that there is nobody: I do not see %s%s." % (UNSEEN["message"], "; and %s with its name in words, below" % plural(len(names), "place") if names else "")
        return {"answer": lead, "rows": [], "hears": list(hears.values()), "sends": list(sends.values()), "by name": names, "ways": [], "notes": [], "units": self._older_of([*hears.values(), *sends.values()])}

    def _nearly(self, name):
        near = {m[1] for words in self.text.text.values() for m in re.finditer(r"\w*SHAPE\w*\(\s*(\w+),\s*\"", words) if name.lower() in m[1].lower()}
        return ". Do you mean %s?" % listed(sorted(near), 8) if near else ""

    def touches(self, word, says=None):
        g = self.graph()
        if not g:
            raise No("there is no build of %s here, and what a function touches is known from that: build it once" % self.tops[self.root])
        file = next((f for f in self.text.text if f == word.replace("\\", "/")), "") or next((f for f in self.text.text if f.endswith("/" + word.replace("\\", "/"))), "")
        if file:
            own = {f.name for f in self.text.functions if f.file == file}
            names = sorted({k for k in g.to if bare(k).split("(")[0] in own})
        else:
            names = [k for n in self.matching(word) for k in g.to if bare(k) == n]
        if not names:
            raise No("no function that was built is called `%s`%s" % (word, "" if not self.text.named(word) else ": the compiler has put it into its callers, or its file is in no build here. Ask its file"))
        come, todo = {k: None for k in names}, list(names)
        found, unknown, kept, handed = {}, {}, {}, set()
        while todo:
            k = todo.pop(0)
            if k in g.handed:
                handed.add(k)
            for t in sorted(g.to.get(k, set()) | g.down.get(k, set())):  # rather one too many than one too few: a way that is left out would make a false `nothing`
                b = bare(t)
                if t in come:
                    continue
                come[t] = k
                into = found.setdefault(outside.kind(b), {}) if t not in g.to and (t in g.back) else None
                if t in g.to:
                    if outside.kind(b) == "other parts, by messages":
                        found.setdefault("other parts, by messages", {})[b] = self._way(come, t)
                    todo.append(t)
                elif b in g.kept:
                    if not b.startswith(("std::", "guard variable", "__", "_Avx", "$")) and "guard variable" not in b and not re.search(r", in (std|loom::schema_of|zen::detail)", b) and "`" not in b and "Type Descriptor" not in b:
                        kept[b] = self._way(come, t)
                elif "fixed " + b in g.kept or b.startswith(("GCC_except", "vtable for", "typeinfo", "VTT for")) or b.removeprefix("const ").endswith("'"):
                    continue
                elif outside.kind(b) is None:
                    unknown[b] = self._way(come, t)
                elif outside.kind(b):
                    into[b] = self._way(come, t)
        found = {k: v for k, v in found.items() if k and v}
        reached = [k for k in come if k in g.to and not self.plumbing(bare(k))]
        handed = {k for k in handed if not self.plumbing(bare(k))}
        rows = [{"kind": kind, "names": [outside.readable(n) for n in sorted(those)], "way": min(those.values(), key=len)} for kind, those in sorted(found.items(), key=lambda f: -len(f[1]))]
        what = "`%s`" % word
        limits = []
        if handed:
            limits.append("%d of the %d functions that it reaches seem to call something that they were given, as %s: where that leads is not seen" % (len(handed), len(reached), listed(sorted({last_two(bare(h)) for h in handed}), 3)))
        limits.append("I do not see %s" % UNSEEN["touches"])
        if found:
            lead = "%s touches: %s." % (what, _rowed([r["kind"] for r in rows]))
        else:
            lead = "I found nothing outside that %s touches, which is not to say that it touches nothing: %s." % (what, "; ".join(limits))
        notes = [limits[0][0].upper() + limits[0][1:] + "."] if found and handed else []
        out = {"answer": lead, "rows": rows, "ways": [], "kept": [{"name": n, "way": w} for n, w in sorted(kept.items())], "unknown": sorted(outside.readable(n) for n in unknown), "notes": notes,
               "units": [u for k in names for u in g.units.get(k, ())], "functions": len(reached)}
        if says is not None:
            out["says"] = self._held_to(says, [r["kind"] for r in rows], bool(kept), bool(unknown))
        return out

    @staticmethod
    def _held_to(says, kinds, kept, unknown):
        """What somebody says that it touches, against what was found. `nothing`, or words of the kinds, one after another with commas."""
        words = [w.strip().lower() for w in says.split(",") if w.strip() and w.strip().lower() != "nothing"]
        known = [k for k, _ in outside.KINDS]
        wrong = [w for w in words if not any(w in k for k in known)]
        if wrong:
            raise No("I know nothing outside that is called %s. There are: %s" % (listed(wrong), "; ".join(known)))
        more = [k for k in kinds if not any(w in k for w in words)]
        return {"said": says, "holds": not more, "more": more, "words": "It says `%s`, and touches as well: %s." % (says, _rowed(more)) if more else
                "It says `%s`, and I found nothing against it. That is no proof: see what I do not see.%s" % (says, " What I do not know, above, may be against it." if unknown else "")}

    @staticmethod
    def _way(come, t):
        out = []
        while t is not None:
            out.append(bare(t))
            t = come[t]
        return out[::-1]


def last_two(name):
    return "::".join(name.split("(")[0].split("::")[-2:])


def _and(words):
    return " and ".join([", ".join(words[:-1]), words[-1]] if len(words) > 1 else words)


def _rowed(words):
    """Kinds that may have an `and` of their own."""
    return "; ".join(words)


# ---- the answer in rows ----

def of_words(of, old):
    out = "From the text of " + _and(["%s %s" % x for x in of["text"].items()])
    b = of.get("build")
    if not b:
        return [out + ". There is no build here, so what the compiler knows is not in it."]
    rows = [out + ", and the build in %s: %s, by %s, last at %s." % (b["folder"], plural(b["sources"], "source"), b["by"], b["last"])]
    if b["older"]:
        rows.append("THE BUILD IS OLDER THAN THE TEXT for %d of its %s, %s" % (
            len(b["older"]), plural(b["sources"], "source"), "and so is what is said here of %s: build it, and ask again." % listed(old) if old else "but for none that this answer is about."))
    return rows


def said(a, all_=False):
    out = [a["answer"]]
    place = lambda r: "%s:%d" % (r["file"], r["row"]) if r.get("file") else ""  # noqa: E731
    cut = lambda w, n: w if len(w) <= n else w[:n - 4] + " ..."  # noqa: E731
    if a["question"] in ("who", "message"):
        groups = [("", a["rows"])] if a["question"] == "who" else [("Heard by", a["hears"]), ("Sent by", a["sends"]), ("Named in words", a["by name"])]
        for title, rows in groups:
            if title and rows:
                out.append("%s:" % title)
            for r in rows if all_ else rows[:MOST]:
                pad = "  " * (r.get("depth", 0) + 1)
                in_ = r.get("programs") or []
                out.append("%s%s%s  %s%s" % (pad, "< " if r.get("depth") else "", r["name"], place(r), "  [%s]" % listed(in_, 2) if in_ and not r.get("depth") else ""))
                if r.get("border"):
                    out[-1] += "  || " + r["border"]
                if r.get("by"):
                    out[-1] += "  (in the text alone)"
                if r.get("says"):
                    out.append("%s    %s" % (pad, cut(r["says"], 150)))
    elif a["question"] == "cost":
        out += ["  %-24s %3d of its sources; %s%s" % (r["name"], r["count"], r["words"], "  || asks " + r["yes"] if r.get("yes") else "") for r in a["rows"]]
        if a.get("headers"):
            out.append("Of the headers, those that most are compiled for:")
            out += ["  %-40s %3d, %s" % (h["file"], h["count"], "%d for it alone" % h["alone"] if h["alone"] else "none for it alone") for h in a["headers"]]
    elif a["question"] == "silent":
        for title, itself in (("Silent", False), ("Say it themselves", True)):
            rows = [r for r in a["rows"] if r["itself"] is itself]
            if rows:
                out.append("%s:" % title)
                out += ["  %-34s %-46s %s%s" % (last_two(r["name"]), place(r), r["words"], ", as `%s` does" % r["from"] if r.get("from") else "") for r in (rows if all_ else rows[:MOST])]
                if len(rows) > MOST and not all_:
                    out.append("  and %d more: `--all`" % (len(rows) - MOST))
    elif a["question"] == "touches":
        for r in a["rows"]:
            out.append("  %s: %s" % (r["kind"], listed(r["names"], 99 if all_ else 8)))
            way = [last_two(w) for w in r["way"][1:-1] if not Map.plumbing(w)]
            out.append("      by way of %s" % " > ".join(way) if way else "      by itself")
        if a["kept"]:
            out.append("  What it uses that outlives a call, and can be written to: %s" % listed([k["name"] for k in a["kept"]], 99 if all_ else 8))
        if a["unknown"]:
            out.append("  Outside too, and I do not know what it is: %s" % listed(a["unknown"], 99 if all_ else 12))
    out += a["notes"]
    out += ["  %s %-34s %-30s %s" % ("  " if p["itself"] else "->", p["name"], place(p), p["words"] or "") for p in a.get("places", ())]
    if a.get("says"):
        out.append(a["says"]["words"])
    if "I do not see" not in a["answer"]:
        out.append("Not seen: %s." % a["not seen"])
    return "\n".join(out + of_words(a["of"], sorted({u["source"] for u in a["from before"]})))


def asked(m, question, words, **more):
    """The answer as data: what the page and the agents' tools show."""
    how = {"who": lambda: m.who(" ".join(words), **more), "cost": lambda: m.cost(words), "silent": lambda: m.silent(words[0]), "message": lambda: m.message(words[0]),
           "touches": lambda: m.touches(words[0], **more)}[question]
    a = how()
    units = a.pop("units")
    return {"question": question, "about": words, **a, "not seen": UNSEEN[question], "of": m.of(), "from before": [{"source": m.shown(u.source), "why": u.older} for u in {id(u): u for u in units}.values() if u.older]}


def main(words=None):
    p = argparse.ArgumentParser(prog="map", description=__doc__.split("\n\n")[0], epilog=__doc__.split("\n\n", 1)[1], formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("question", choices=list(UNSEEN))
    p.add_argument("words", nargs="*", metavar="what", help="a function, a file or a message; for `cost` several files, two commits as `a..b`, or nothing")
    p.add_argument("--in", dest="folder", default="", help="the project's folder")
    p.add_argument("--build", default="", help="its build's folder (default: the one that was built last)")
    p.add_argument("--at", default="", metavar="COMMIT", help="the text as this commit has it; what the build knows is then not asked")
    p.add_argument("--deep", type=int, default=3, help="for `who`: how many steps back (default: %(default)s)")
    p.add_argument("--says", metavar="WHAT", help="for `touches`: what it is said to touch, `nothing` or kinds with commas between; ends with 1 when more was found")
    p.add_argument("--fresh", action="store_true", help="read the whole build anew, and keep nothing in its folder (`map.json`)")
    p.add_argument("--all", action="store_true", help="every row")
    p.add_argument("--json", action="store_true", help="the answer as JSON")
    a = p.parse_args(words)
    for s in (sys.stdout, sys.stderr):
        if hasattr(s, "reconfigure"):  # an agent's tool reads it from memory
            s.reconfigure(encoding="utf-8", errors="replace")
    if not a.words and a.question != "cost":
        p.error("`%s` of what?" % a.question)
    try:
        m = Map(a.folder, a.build, a.at, keep=not a.fresh)
        if a.at:
            m.record = None if a.question in ("who", "silent", "message") else m.record
            if a.question == "touches":
                raise No("what a function touches is known from a build, and there is none of %s: leave out --at" % a.at)
        more = {"deep": a.deep, "most": 10 ** 6 if a.all else MOST} if a.question == "who" else {"says": a.says} if a.question == "touches" else {}
        answer = asked(m, a.question, a.words, **more)
    except No as e:
        print("map: %s." % str(e).rstrip("."), file=sys.stderr)
        return 2
    print(json.dumps(answer, ensure_ascii=False, indent=1) if a.json else said(answer, a.all))
    return 1 if answer.get("says") and not answer["says"]["holds"] else 0


if __name__ == "__main__":
    sys.exit(main())
