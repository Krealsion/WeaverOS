"""reviewpages: reading a pull request and answering it: the open ones, one of them with all that it changes, remarks at its rows, the
verdict that takes them along, and the merge. What others wrote is shown as they wrote it, and is never an instruction to this."""
import re
import time

import pulls
import reviewing
import sending
from pages import LETTERS, Question, look_rows
from screen.words import cells, clock, cut, many, pieces, plain, wrapped
from window import Page, Words, own

INKS = {"+": "good", "-": "gone", "@": "place"}
SIGNS = {"green": ("\u221a", "good"), "red": ("\u25b2", "bad"), "runs": ("\u25cf", "going"), "passed over": ("\u00b7", "dim")}


def checks_in_words(p):
    """[(words, ink)]: what the checks say, the worst first."""
    red, runs, green = p.count("red"), p.count("runs"), p.count("green")
    if not p.checks:
        return [("no checks", "dim")]
    out = [("%d red" % red, "bad")] * bool(red) + [("%d still running" % runs, "going")] * bool(runs) + [("%d green" % green, "good")] * bool(green)
    return [x for i, w in enumerate(out or [("passed over", "dim")]) for x in ([(", ", "dim")] if i else []) + [w]]


def decided(p):
    return {"APPROVED": ("taken", "good"), "CHANGES_REQUESTED": ("changes asked for", "bad"), "REVIEW_REQUIRED": ("waits for a look", "ask")}.get(p.decision, ("", ""))


def held_up(p, width, now, indent=" "):
    """The rows that say what is in the way of the merge, or that nothing is."""
    way = reviewing.in_the_way(p, now)
    if not way:
        return [([(indent + "\u25b6 ", "ask"), ("Nothing is in the way: it can be merged.", "strong")], None, None)]
    out = []
    for words, how in way:
        sign, ink = ("\u25b2 ", "bad") if how == reviewing.STOPS else ("\u25cf ", "going")
        rows = wrapped(plain(words) + ".", max(min(width, 124) - len(indent) - 3, 20))
        out += [([(indent + sign, ink), (rows[0], "")], None, None)] + [([(indent + "  " + l, "")], None, None) for l in rows[1:]]
    return out


class Open(Page):
    """The open ones, over all repositories."""

    def __init__(self, window):
        super().__init__(window)
        self.beside = window.name == "push"      # the list of what is to be sent stands beside it
        self.tab, self.asked = int(self.beside), 0.0

    def tabs(self):
        return self.window.two_lists() if self.beside else []

    def turn(self, tab):
        if tab == 0:
            self.window.other_list()

    def look_on(self, now):
        """The checks go on by themselves, and so does what is said of them."""
        self.asked = self.asked or now
        if now - self.asked > 30 and not self.window.no_gh:
            self.asked = now
            self.window.ask_places()

    def letter(self, p):
        """The letter of one stays its own, whatever is heard of the other places meanwhile."""
        had = self.window.pull_letters
        if p.key() not in had:
            free = [l for l in LETTERS if l not in had.values()]
            if not free:      # those that are not open any more give theirs back
                here = {q.key() for q in self.pulls()}
                for k in [k for k in had if k not in here]:
                    free.append(had.pop(k))
            had[p.key()] = free[0] if free else " "
        return had[p.key()]

    def pulls(self):
        return [p for r in self.window.places.values() if isinstance(r, list) for p in r]

    def title(self, now):
        n = len(self.pulls())
        return [("PULLS  ", "head"), ("what waits for a look at GitHub", "dim")], [("%d open" % n if n else "", "ask"), ("   " + clock(now, now), "dim")]

    def lines(self, width, now):
        w, out = self.window, own("", width) if not self.beside else []
        if w.no_gh:
            return out + own(w.no_gh[0].upper() + w.no_gh[1:] + ".", width, "ask") + own("", width) + own("Pull requests are read, and answered, with it. `r` looks again.", width, "dim")
        if not w.places:
            return out + own("Looking for repositories\u2026" if w.looking else "No repository here goes to GitHub. `+` names a folder that yours are in.", width, "dim")
        for where, found in w.places.items():
            out.append(([(" " + where, "strong"), ("" if found is not None else "   asking\u2026", "going")], None, None))
            if isinstance(found, Exception):
                out += own("   " + str(found).splitlines()[0], width, "ask")
            elif found == []:
                out += own("   Nothing is open.", width, "dim")
            for p in found if isinstance(found, list) else ():
                letter = self.letter(p)
                right = checks_in_words(p) + [("   " + clock(p.at, now), "dim")]
                out.append(([(" ", ""), (letter + "  ", "key"), ("#%-5d" % p.n, "dim"), (cut(plain(p.title), max(width - 16 - sum(cells(x) for x, _ in right), 12)), "strong")], ("pull", p), right))
                say, ink = decided(p)
                out.append(([("          ", ""), (p.author, "vision"), ("  into %s, %s" % (p.base, many(p.files, "file")), "dim"), ("  +%d" % p.more, "good"), (" \u2212%d" % p.less, "gone"), ("  a draft" if p.draft else "", "ask"), ("  " + say if say else "", ink)], None, None))
                out += held_up(p, width, now, " " * 10)
            out += own("", width)
        return out

    def enter(self, opens):
        self.window.push(One(self.window, opens[1]))

    def press(self, key):
        all_ = self.pulls()
        p = next((p for p in all_ if self.letter(p) == key), None) if key != " " else None
        if p:
            self.enter(("pull", p))
        elif key == "r":
            self.window.ask_places() if self.beside else self.window.look_again()
        elif key == "+":
            self.window.name_folder()
        else:
            return False
        return True

    def usual(self):
        p = next((p for p in self.pulls() if not reviewing.in_the_way(p, time.time())), None)
        return (self.letter(p), "goes into #%d, which can be merged" % p.n) if p else None

    def keys(self):
        return [("a letter", "goes into it", "enter")] * bool(self.pulls()) + [("Tab", "what is to be sent")] * self.beside + [("r", "looks again"), ("+", "a folder")]


class One(Page):
    """One of them: what it says, what it changes, its commits, and what was said at its rows."""

    def __init__(self, window, p):
        super().__init__(window)
        self.p, self.drafts = p, reviewing.Kept()
        self.remarks, self.words = self.drafts.of(p)

    def title(self, now):
        p = self.p
        return [("#%d  " % p.n, "dim"), (p.title, "head")], [("%s   %s" % (p.where, clock(p.at, now)), "dim")]

    def tabs(self):
        n = len(self.remarks)
        return ["What it says", "The change", "Commits", "Your remarks" + (" %d" % n if n else "")]

    def stamp(self, now):
        return super().stamp(now), self.p.sha, len(self.remarks), self.words, int(now) // 20

    def look_on(self, now):
        """Its checks go on while somebody reads: what came of them is seen, and nothing else moves."""
        self.asked = getattr(self, "asked", 0.0) or now
        if now - self.asked < 20:
            return

        def has(p):
            if isinstance(p, reviewing.Pull) and p.sha == self.p.sha:      # another commit is another thing to read: `r` brings that
                self.p = p
                self.version += 1
        self.asked = now
        self.window.work(lambda: reviewing.once_more(self.p), has)

    def usual(self):
        return ("g", "merges it, after your yes") if not reviewing.in_the_way(self.p, time.time()) else None

    def keep(self):
        self.drafts.keep(self.p, self.remarks, self.words)
        self.version += 1

    def lines(self, width, now):
        return (self.says, self.change, self.commits, self.not_sent)[self.tab](width, now)

    def says(self, width, now):
        p = self.p
        out = own(p.title, width, "strong") + [([(" ", ""), (p.author, "vision"), ("  %s, from %s into %s, %s" % (clock(p.made, now), p.head, p.base, many(p.files, "file")), "dim"), ("  +%d" % p.more, "good"), (" \u2212%d" % p.less, "gone"), ("  a draft" if p.draft else "", "ask"), ("  " + decided(p)[0] if decided(p)[0] else "", decided(p)[1])], None, None)]
        out += own("", width) + held_up(p, width, now) + ([([("   `g` merges it, with a merge commit, after your yes.", "dim")], None, None)] if not reviewing.in_the_way(p, now) else [])
        out += own("", width) + [([(" the checks: ", "dim")] + checks_in_words(p), None, None)]
        for c in sorted(p.checks, key=lambda c: ["red", "runs", "green", "passed over"].index(c.state)):
            if c.state in ("red", "runs") or len(p.checks) <= 12:
                sign, ink = SIGNS[c.state]
                out.append(([("   " + sign + " ", ink), (plain(c.name), "" if c.state == "red" else "dim")], ("address", c.address) if c.address.startswith("https://") else None, None))
        out += own("", width) + ([row for l in p.body.replace("\r", "").strip("\n").split("\n") for row in own(l, width)] if p.body.strip() else own("It says nothing more.", width, "dim"))
        return out

    def change(self, width, now):
        self.load("change", lambda: reviewing.rows_of(reviewing.change_of(self.p)))
        self.load("there", lambda: reviewing.remarks_there(self.p))
        return self.loaded("change", width, lambda rows: self.changed(rows, width, now))

    def changed(self, rows, width, now):
        there = self.got.get("there")
        said = {}
        for r in (there if isinstance(there, list) else []) + self.remarks:
            said.setdefault((r.path, r.row, r.side), []).append(r)
        out = own(str(there), width, "ask") if isinstance(there, Exception) else []
        for row, path, n, side in rows:
            row = row.removesuffix("\r")
            if row.startswith("diff --git "):
                out += own("", width) + [([(" " + plain(row.split(" b/")[-1].strip('"')), "head")], None, None)]
            elif not path and row.startswith(("index ", "--- ", "+++ ", "similarity ", "\\ No newline")) or not row and not path:
                continue
            else:
                for i, part in enumerate(pieces(plain(row.expandtabs(4)), max(width - 10, 10))):
                    out.append(([("%5s " % (n if path and i == 0 else ""), "rule"), (" " if i == 0 else "\u2514", "rule"), (part, INKS.get(row[:1], "") if path or row[:1] == "@" else "dim")], ("row", path, n, side) if path and i == 0 else None, None))
            for r in said.pop((path, n, side), ()) if path else ():
                out += self.remark(r, width, now)
        for r in [r for some in said.values() for r in some]:      # its row is not in what changed any more
            out += own("", width) + own("%s, row %d, which is not in the change any more:" % (r.path, r.row), width, "dim") + self.remark(r, width, now)
        return out

    def remark(self, r, width, now):
        ink, who = ("you", "you, not sent yet") if not r.n else ("vision", "%s, %s" % (r.who or "somebody", clock(r.at, now)))
        rows = [l for row in r.said.replace("\r", "").split("\n") for l in (wrapped(plain(row), max(min(width, 124) - 14, 20)) or [""])]
        return [([("        \u2503 ", ink), (who, "dim")], ("remark", r) if not r.n else None, None)] + [([("        \u2503 ", ink), (l, "")], None, None) for l in rows]

    def commits(self, width, now):
        self.load("commits", lambda: reviewing.commits_of(self.p))

        def show(commits):
            out = own(many(len(commits), "commit"), width, "dim") + own("", width)
            for sha, title, body, who in commits:
                out += [([(" " + sha[:9] + "  ", "dim"), (plain(title), "strong"), ("  " + ", ".join(who), "dim")], None, None)] + [([("            " + l, "dim")], None, None) for row in body.strip().split("\n") if row.strip() for l in wrapped(plain(row), max(min(width, 124) - 14, 20))]
            return out
        return self.loaded("commits", width, show)

    def not_sent(self, width, now):
        out = own("They stay here until you send them, all at once, with `v`.", width, "dim") + own("", width)
        for r in self.remarks:
            out += [([(" %s, row %d" % (plain(r.path), r.row), "place")], ("remark", r), None)] + self.remark(r, width, now)[1:] + own("", width)
        return out + (own("There is none yet. In the change, `Enter` at a row says something there.", width) if not self.remarks else [])

    def enter(self, opens):
        if opens[0] == "address":
            self.window.browse(opens[1])
        elif opens[0] == "row":
            self.write(next((r for r in self.remarks if (r.path, r.row, r.side) == opens[1:]), None) or reviewing.Remark(*opens[1:], ""))
        elif opens[0] == "remark":
            self.write(opens[1])

    def write(self, r):
        def keep(said):
            r.said = said
            self.remarks = [x for x in self.remarks if x is not r] + [r] * bool(said.strip())
            self.remarks.sort(key=lambda x: (x.path, x.row))
            self.keep()
        self.window.writing = Words(self.window, "at %s, row %d%s" % (r.path, r.row, ", which goes" if r.side == "LEFT" else ""), r.said, keep)

    def press(self, key):
        w, chosen = self.window, self.chosen()
        if key == "v":
            w.push(Verdict(w, self))
        elif key == "g":
            w.merge(self)
        elif key == "o":
            w.browse(self.p.url)
        elif key == "d" and chosen and chosen[0] == "remark":
            self.remarks = [r for r in self.remarks if r is not chosen[1]]
            self.keep()
        elif key in ("n", "b") and self.tab == 1:
            heads = [i for i, row in enumerate(self.kept_rows()) if row[0] and row[0][0][1] == "head"]
            to = next((i for i in heads if i > self.top), None) if key == "n" else next((i for i in reversed(heads) if i < self.top), None)
            if to is None:
                w.say("That was the %s file" % ("last" if key == "n" else "first"))
            else:
                self.top, self.at, self.mine = to, None, False
        elif key == "r":
            w.once_more(self)
        else:
            return False
        return True

    def kept_rows(self):
        return Page.body(self, *self.drawn) if getattr(self, "drawn", None) else []

    def draw(self, area, now):
        self.drawn = area.width, now
        super().draw(area, now)

    def keys(self):
        return [("Tab", "what else there is")] + [("Enter", "says something at a row"), ("n", "the next file")] * (self.tab == 1) + [("d", "takes one away")] * (self.tab == 3 and bool(self.remarks)) + [
            ("v", "your answer"), ("g", "merges it"), ("o", "in your browser")]


class Verdict(Question):
    """The answer to one, with all that was said at its rows."""
    does, word, nothing = "sends it", "send", "nothing is sent"

    def __init__(self, window, of):
        super().__init__(window)
        self.of, self.verdict = of, ""

    def title(self, now):
        return [("Your answer to #%d of %s" % (self.of.p.n, self.of.p.where), "ask")], [("nothing was sent yet", "dim")]

    def stamp(self, now):
        return super().stamp(now), self.verdict, self.of.words, len(self.of.remarks), self.window.me

    def lines(self, width, now):
        of, out = self.of, own("", width)
        own_one = self.window.me and self.window.me.lower() == of.p.author.lower()
        for key, (event, says) in zip("123", reviewing.VERDICTS.items()):
            cannot = own_one and event != "COMMENT"
            out.append(([(" ", ""), (key + "  ", "key"), ("(\u25cf) " if event == self.verdict else "( ) ", "ask" if event == self.verdict else "dim"), (says, "dim" if cannot else "strong"), ("   not for one of your own: GitHub does not let you" if cannot else "", "dim")], ("verdict", event), None))
        out += own("", width) + [([(" ", ""), ("w  ", "key"), ("what you say to all of it", "dim")], ("words",), None)]
        out += [([("    ", ""), (l, "")], None, None) for row in of.words.strip("\n").split("\n") for l in (wrapped(plain(row), max(min(width, 124) - 6, 20)) or [""])] if of.words.strip() else own("   (nothing)", width, "dim")
        out += own("", width) + own("With it goes what you said at %s:" % many(len(of.remarks), "row") if of.remarks else "You said nothing at a row.", width, "dim")
        for r in of.remarks:
            out += own("", width) + [([("   %s, row %d" % (plain(r.path), r.row), "place")], None, None)] + of.remark(r, width, now)[1:]
        out += own("", width) + own(sending.as_typed(reviewing.review_line(of.p)), width, "key") + own("about the commit %s, which is the one that you looked at. If something was added since, nothing is sent, and you see it first." % of.p.sha[:9], width, "dim")
        return out

    def enter(self, opens):
        self.press({"APPROVE": "1", "REQUEST_CHANGES": "2", "COMMENT": "3"}[opens[1]] if opens[0] == "verdict" else "w")

    def press(self, key):
        w, of = self.window, self.of
        if self.doing:
            return super().press(key)
        if key in ("1", "2", "3"):
            self.verdict = list(reviewing.VERDICTS)["123".index(key)]
        elif key == "w":
            def keep(said):
                of.words = said
                of.keep()
                self.version += 1
            w.writing = Words(w, "what you say to all of it", of.words, keep)
        elif key == "y" and not self.verdict:
            w.say("Say first what it is: `1`, `2` or `3`", "ask")
        elif key == "y" and self.verdict != "APPROVE" and not of.words.strip() and not of.remarks:
            w.say("GitHub wants some words with that: `w` writes them", "ask")
        else:
            return super().press(key)
        return True

    def yes(self):
        self.window.answer(self)

    def keys(self):
        return [("1 2 3", "which", "1"), ("w", "your words")]


class Merge(Question):
    """Putting one in."""
    does, word, nothing = "merges it", "merge", "nothing is merged"

    def __init__(self, window, of, p, commits, named):
        super().__init__(window)
        self.of, self.p, self.commits, self.named, self.way, self.delete = of, p, commits, named, "--merge", False

    def looks(self):
        return reviewing.before_merging(self.p, self.way, self.commits, self.named)

    @property
    def warned(self):
        return len(self.looks())

    def title(self, now):
        return [("Merge #%d into %s of %s?" % (self.p.n, self.p.base, self.p.where), "ask")], [("nothing was merged yet", "dim")]

    def stamp(self, now):
        return super().stamp(now), self.way, self.delete

    def lines(self, width, now):
        p, out, found = self.p, own("", width) + own(self.p.title, width, "strong") + own("", width), self.looks()
        if found:
            out += own("Look at %s first:" % ("this" if len(found) == 1 else "these %d things" % len(found)), width, "bad") + look_rows(found, width) + own("", width)
        for key, (way, says) in zip("123", reviewing.WAYS.items()):
            out.append(([(" ", ""), (key + "  ", "key"), ("(\u25cf) " if way == self.way else "( ) ", "ask" if way == self.way else "dim"), (says, "strong" if way == self.way else "")], ("way", way), None))
        out.append(([(" ", ""), ("d  ", "key"), ("[x] " if self.delete else "[ ] ", "ask" if self.delete else "dim"), ("and takes the branch %s away there" % plain(p.head), "")], ("delete",), None))
        out += own("", width) + [([(" the checks: ", "dim")] + checks_in_words(p) + [("   " + decided(p)[0], decided(p)[1])], None, None)] + own("", width)
        out += [([(" ", ""), (l, "key")], None, None) for l in wrapped(sending.as_typed(reviewing.merge_line(p, self.way, self.delete)), max(width - 3, 20), "  ")]
        out += own("It merges the commit %s, which is the one that you looked at. If something was added since, GitHub does not merge it." % p.sha[:9], width, "dim") + own("", width) + own("%s in:" % ("1 commit goes" if len(self.commits) == 1 else "%d commits go" % len(self.commits)), width, "dim")
        return out + [([("   " + sha[:9] + "  ", "dim"), (plain(title), ""), ("  " + ", ".join(who), "dim")], None, None) for sha, title, _, who in self.commits]

    def enter(self, opens):
        self.press("d" if opens[0] == "delete" else "123"[list(reviewing.WAYS).index(opens[1])])

    def press(self, key):
        if self.doing:
            return super().press(key)
        if key in ("1", "2", "3"):
            self.way = list(reviewing.WAYS)["123".index(key)]
        elif key == "d":
            self.delete = not self.delete
        elif key in ("y", "s") and self.p.mergeable == "CONFLICTING":
            self.window.say("It cannot be merged as it is: it and %s changed the same places" % self.p.base, "ask")
        else:
            return super().press(key)
        return True

    def yes(self):
        self.window.put_in(self)

    def keys(self):
        return [("1 2 3", "how", "1"), ("d", "the branch goes, or stays")]


def places_of(repositories):
    """{`Krealsion/Loom`: None} of all that go to GitHub, each once, in their order."""
    out = {}
    for r in repositories:
        for remote in ([r.remote] if r.remote else []) + ([x for x in r.remotes] if not r.wrong else []):
            at = pulls.place_of(r, remote)
            if at:
                out.setdefault(at, None)
                break
    return out


def is_address(words):
    return bool(re.match(r"https://github\.com/", words))
