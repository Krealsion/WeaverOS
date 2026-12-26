"""pages: what the git windows show: the list of repositories, one of them, a commit, a file; and what `push` asks and does."""
import os
import time

import pulls
import repository as repo
import reviewing
import sending
from screen.canvas import harmless
from screen.line import Line
from screen.words import cells, clock, cut, end_of, lasted, many, plain, wrapped
from window import GUARD, QUICK, Page, Typing, change_rows, folder_completed, own

LETTERS = "asdfghwevxziun"      # b, c, j, k, l, m, o, p, q, r, t and y do something themselves; and `s` in `commits`


def counted(files):
    more, less = sum(max(f.more, 0) for f in files), sum(max(f.less, 0) for f in files)
    return [(many(len(files), "file"), ""), ("  +%d" % more, "good"), (" \u2212%d" % less, "gone")]


def commit_row(c, width, now, indent="", ink="strong"):
    right = [(many(len(c.under), "commit") + "  ", "place")] if c.under else []
    right.append((clock(c.at, now), "dim"))
    room = max(width - 14 - len(indent) - sum(cells(w) for w, _ in right), 10)
    return ([(" " + indent, ""), (c.number() + "  ", "dim"), (cut(plain(c.title), room), ink)], ("commit", c), right)


def file_row(f, width, indent=" "):
    right = [("not text", "dim")] if f.more < 0 else [("+%d" % f.more, "good"), (" \u2212%d" % f.less, "gone")]
    return ([(indent, ""), (end_of(plain(f.path), max(width - 24, 10)), "place"), ("  was " + cut(plain(f.was), 40) if f.was else "", "dim")], ("file", f), right)


def where_to(r):
    return repo.shown_address(r.address) + ("" if r.to == r.branch else ", as %s" % r.to)


class List(Page):
    """All repositories: what each has to send, and which are picked."""

    def __init__(self, window):
        super().__init__(window)
        self.sends, self.takes = window.name == "push", window.name == "commit"

    def title(self, now):
        w = self.window
        n = len(w.picked)
        return [(w.name.upper() + "  ", "head"), ("nothing is sent before your yes" if self.sends else "what is changed, and in no commit yet" if self.takes else "what is here since %s" % (w.since or "it was last sent"), "dim")], [
            (("%d picked" % n if n else "") if self.sends else "", "ask"), ("   " if n else "", ""), (clock(now, now), "dim")]

    def tabs(self):
        return self.window.two_lists() if self.sends else []

    def turn(self, tab):
        if tab == 1:
            self.window.other_list()

    def lines(self, width, now):
        w, out = self.window, own("", width) if not self.sends else []
        if w.looking and not w.shown:
            return out + own("Looking for repositories\u2026", width, "dim")
        if not w.shown:
            return out + [row for why in w.closed for row in own(why[0].upper() + why[1:] + ".", width, "ask")] + own("No repository is known here yet.", width, "strong") + own("", width) + own("`+` names a folder: every repository in it, and in the folders under it, stands here from then on.", width)
        names, branches = (min(max(cells(x) for x in some), most) for some, most in (([r.name for r in w.shown], max(width // 5, 12)), ([r.branch or "" for r in w.shown], max(width // 6, 8))))
        if w.name == "commits":
            new = [r for r in w.shown if r.commits]
            files = [f for r in new for f in r.files]
            out += [([(" ", ""), ("%s in %s" % (many(sum(len(r.commits) for r in new), "commit"), many(len(new), "repository", "repositories")), "strong"), ("   ", "")] + counted(files) + [("   since " + (clock(w.since_when, now) if w.since else "each was last sent"), "ask" if w.since else "dim")], None, None)] + own("", width)
        def part_of(r):      # how it stands now, which may be another than before its place was asked
            why = sending.cannot(r)
            return (0 if not why else 1 if r.commits or r.wrong or r.holds else 2) if self.sends else 0 if (r.loose if self.takes else r.commits) else 1 if r.wrong else 2
        if self.sends and any(part_of(r) == 0 for r in w.shown):
            some = [r for r in w.shown if part_of(r) == 0 and pulls.place(r)]
            out += own("A letter picks a repository. `p` then sends it straight to its branch, after your yes%s." % ("; `o` opens a pull request instead: GitHub tries it first, and you merge it" if some else ""), width, "dim") + own("", width)
        last, begun = 0, len(out)
        for r in sorted(w.shown, key=part_of):      # each stands under the heading that is so, and its letter goes along
            why, part = sending.cannot(r), part_of(r)
            if part != last:
                last = part
                out += ([] if len(out) == begun else own("", width)) + [([(" \u2500\u2500 %s " % ("something is in the way" if part == 1 else "nothing to send" if self.sends else "everything is committed" if self.takes else "nothing new"), "dim")], None, None)]
            say, ink = self.state(r, why) if self.sends else self.open_files(r) if self.takes else self.changed(r, now)
            sign = ("[x] " if r in w.picked else "[ ] " if not why else "    ") if self.sends else ""
            name, branch = cut(plain(r.name), names), cut(plain(r.branch or ""), branches)
            room = width - 9 - cells(sign) - names - branches - cells(say) - 6
            out.append(([(" ", ""), (w.letter(r) + " ", "key"), (" ", ""), (sign, "ask" if r in w.picked else "dim"), (name + " " * (names - cells(name)), "strong"), ("  " + branch + " " * (branches - cells(branch)), "place"),
                         ("  \u2192 " + end_of(plain(where_to(r)), room) if r.address and room > 11 else "", "dim")], ("repository", r), [(say, ink), (" \u2026" if r in w.asking else "", "going")]))
            out += self.more(r, why, width, now)
        return out + own("", width) + [row for why in w.closed for row in own(why[0].upper() + why[1:] + ".", width, "ask")] + own("%s, in %s. `+` names another folder." % (many(len(w.shown), "repository", "repositories"), " and ".join(end_of(f, 50) for f in w.folders) or "the folder that this was started in"), width, "dim")

    @staticmethod
    def open_files(r):
        return ("is not opened", "bad") if r.wrong else (many(len(r.loose), "file"), "strong") if r.loose else ("", "")

    @staticmethod
    def changed(r, now):
        return ("is not opened", "bad") if r.wrong else (many(len(r.commits), "commit") + (" since " + clock(r.sent_last, now) if r.sent_last and not r.since_when else ""), "strong") if r.commits else ("", "")

    @staticmethod
    def state(r, why):
        if r.wrong:
            return "is not opened", "bad"
        if r.missing:
            return "%s, and no place for %s yet" % (many(len(r.commits), "commit"), "it" if len(r.commits) == 1 else "them"), "ask"
        if r.commits and r.behind:
            return "%s, and something newer there" % many(len(r.commits), "commit"), "bad"
        if r.behind:
            return ("%s there, and not here yet" % many(r.behind, "commit") if r.behind > 0 else "something newer is there"), "ask"
        if r.commits:
            return many(len(r.commits), "commit") + (" to send" if not why else "") + (", a new branch" if r.fresh and not why else ""), "ask" if not why else ""
        return ("all of it is there", "good") if r.remote and r.sha and r.branch else ("", "")

    def more(self, r, why, width, now):
        w, out = self.window, []
        indent = " " * (8 if self.sends else 4)

        def add(words, ink="dim"):
            out.extend(([(indent + l, ink)], None, None) for l in wrapped(plain(words), max(min(width, 130) - len(indent) - 1, 10)))
        if why and (self.sends or r.wrong) and (r.commits or r.behind or r.wrong or r.holds or not r.remote or not r.branch):
            add("Nothing of yours waits here. This line brings what is there, such as a merge, onto your branch:" if r.behind and not r.commits and not r.holds and not r.wrong else why[0].upper() + why[1:] + "." * (why[-1] not in ".`"), "bad" if r.wrong else "")
            if sending.mend(r):
                add(sending.mend(r), "key")
        if r.loose:
            add(("" if self.takes else "%s changed and not committed, so not sent: " % ("1 file is" if len(r.loose) == 1 else "%d files are" % len(r.loose))) + cut(", ".join(p for _, p in r.loose[:6]), 90))
        if r.not_asked and r.remote and not w.since and not r.missing:
            where = repo.shown_address(r.address)
            add("%s wants you to sign in before it says what it has: `l` does that" % where if r.sign_in else "%s could not be asked. %s What is said here is as it was seen last" % (where, sending.in_words(r.not_asked)), "ask")
        for p in w.pulls_of(r)[:3] if self.sends else ():
            way = reviewing.in_the_way(p, now)
            out.append(([(indent, ""), ("pull request #%d is open: " % p.n, "place"), (cut(way[0][0], max(width - 60, 30)) if way else "nothing is in its way, and it can be merged", "" if way else "good")], ("pull", p), None))
        looks = w.looks.get(r)
        if looks and self.sends:
            grave = sum(l.grave for l in looks)
            add("%s to look at first%s: Enter shows %s" % (many(len(looks), "thing"), "" if not grave else ", and it should hardly go" if len(looks) == 1 else ", %d of them should hardly go" % grave, "it" if len(looks) == 1 else "them"), "bad" if grave else "ask")
        if self.window.name == "commits":
            for c in repo.folded(r.commits)[:12]:
                room = max(width - len(indent) - 24, 10)
                out.append(([(indent, ""), ("\u25cf " if c.under else "\u00b7 ", "place"), (cut(plain(c.title), room), "")], ("commit in", r, c), [((many(len(c.under), "commit") + "  ") if c.under else "", "place"), (clock(c.at, now), "dim")]))
            if r.files:
                out.append(([(indent, "")] + counted(r.files) + [("   " + self.places(r.files), "dim")], None, None))
            if r.commits or r.loose:
                out += own("", width)
        return out

    @staticmethod
    def places(files):
        """Where most of it was."""
        by = {}
        for f in files:
            top = f.path.split("/")[0] if "/" in f.path else "on top"
            by[top] = by.get(top, 0) + 1
        return ", ".join("%s %d" % (k, n) for k, n in sorted(by.items(), key=lambda x: -x[1])[:6])

    def enter(self, opens):
        w = self.window
        if opens[0] == "repository" and not opens[1].wrong:
            w.push(w.commit_page(opens[1]) if self.takes else Inside(w, opens[1]))
        elif opens[0] == "commit in":
            w.push(OneCommit(w, opens[1], opens[2]))
        elif opens[0] == "pull":
            import reviewpages      # here, as that is made of this
            w.push(reviewpages.One(w, opens[1]))

    def press(self, key):
        w = self.window
        chosen = self.chosen()
        r = w.by_letter(key) or (chosen[1] if key == " " and chosen else None)
        if r:
            row = next((i for i, x in enumerate(self.kept[1]) if x[1] == ("repository", r)), None)
            if row is not None:
                self.at, self.mine = row, True
                self.see(row)
            if self.sends:
                w.pick(r)
            else:
                self.enter(("repository", r))
        elif key == "*" and self.sends:
            can = [x for x in w.shown if not sending.cannot(x)]
            w.picked = [] if set(can) <= set(w.picked) else can
            w.version += 1
        elif key == "p" and self.sends:
            w.plan()
        elif key == "t" and chosen and chosen[0] == "repository" and len(chosen[1].remotes) > 1:
            w.aim(chosen[1])
        elif key == "b" and self.sends and chosen and chosen[0] == "repository" and chosen[1].remote:
            w.name_branch(chosen[1])
        elif key == "o" and self.sends and len(w.picked) > 1:
            w.one_after_the_other([r for r in w.shown if r in w.picked])
        elif key == "o" and self.sends and (w.picked or chosen and chosen[0] == "repository" and chosen[1].remote):
            w.open_pull(w.picked[0] if w.picked else chosen[1])
        elif key == "l" and chosen and chosen[0] == "repository" and chosen[1].remote:
            w.sign_in(chosen[1])
        elif key == "m" and chosen and chosen[0] == "repository" and sending.homeless(chosen[1]):
            w.push(Making(w, chosen[1]))
        elif key == "r":
            w.look_again()
        elif key == "s" and w.name == "commits":
            w.ask_since()
        elif key == "+":
            w.name_folder()
        else:
            return False
        return True

    def keys(self):
        w, chosen = self.window, self.chosen()
        r = chosen[1] if chosen else None
        out = [("a letter", "picks" if self.sends else "goes into it", "enter")] if w.shown else []
        if self.sends and w.picked:
            out += [("p", "sends %s, after your yes" % ("it" if len(w.picked) == 1 else "them"))] + [("o", "opens a pull request for %s" % plain(w.picked[0].name) if len(w.picked) == 1 else "pull requests, one after the other")] * any(pulls.place(x) for x in w.picked)
        out += [("Enter", "goes into it")] * (self.sends and bool(r))
        if r is not None and chosen[0] == "repository":
            out += [("m", "how one is made")] * sending.homeless(r) + [("l", "signs in")] * r.sign_in + [("t", "another place to go to")] * (len(r.remotes) > 1) + [("o", "opens a pull request")] * (self.sends and not w.picked and bool(r.commits) and bool(pulls.place(r))) + [("b", "the branch there")] * (self.sends and bool(r.remote))
        return out + [("*", "picks all")] * (self.sends and bool(w.shown)) + [("s", "since when")] * (w.name == "commits") + [("r", "looks again"), ("+", "a folder")]


class Making(Page):
    """How a place for a repository is made, which is the person's to do: whether others see it is nobody else's to say."""

    def __init__(self, window, r):
        super().__init__(window)
        self.r = r

    def title(self, now):
        return [("A place for ", "head"), (self.r.name, "head")], [("nothing is made from here", "dim")]

    def lines(self, width, now):
        r, out = self.r, own("", width)
        if r.address:
            out += own("There is nothing at %s that you can see. It is not made yet; or it is somebody's who did not let you in, for which GitHub says the same." % repo.shown_address(r.address), width) + own("", width)
        else:
            out += own(("This one was never sent anywhere." if not r.remotes else "This one goes to %s, and to nowhere on GitHub." % " and ".join(r.remotes)) + " A place for it is made once, by one of these two lines, which also tells the repository where it is.", width) + own("", width)
        for what, line in sending.making(r):
            out += own(what, width, "strong") + [([("    ", ""), (l, "key")], ("line", line) if i == 0 else None, None) for i, l in enumerate(wrapped(line, max(width - 6, 20), "  "))] + own("", width)
        out += own("`Enter` copies the line that is chosen. `gh` is GitHub's own tool, and signs you in with your browser; or make it by hand at https://github.com/new, empty, with no README in it.", width, "dim")
        return out + own("", width) + own("Whether others may see it is yours alone to choose. Private can be made public later. The other way round, what was seen was seen.", width, "ask") + own("", width) + own(
            "The list asks again by itself, and this one can be picked as soon as it is there." if r.address else "Then `r` in the list looks again.", width, "dim")

    def enter(self, opens):
        self.window.copy(opens[1])

    def keys(self):
        return [("Enter", "copies that line")]


class Inside(Page):
    """One repository: its commits, its files, what is not committed, and what to look at first."""

    def __init__(self, window, r):
        super().__init__(window)
        self.r = r

    def looks(self):
        return self.window.looks.get(self.r)

    def title(self, now):
        r = self.r
        return [(r.name, "head"), ("  " + (r.branch or "on no branch"), "place"), ("  \u2192 " + where_to(r) if r.address else "", "dim")], [(("last sent %s   " % clock(r.sent_last, now) if r.sent_last else "") + (clock(r.asked, now) and "asked " + clock(r.asked, now)), "dim")]

    def tabs(self):
        looks = self.looks()
        return ["Commits %d" % len(self.r.commits), "Files %d" % len(self.r.files), "Not committed %d" % len(self.r.loose)] + ["To look at" + (" %d" % len(looks) if looks is not None else "")] * (self.window.name == "push")

    def lines(self, width, now):
        r = self.r
        if self.tab == 0:
            if not r.commits:
                why = sending.cannot(r)
                return own(why[0].upper() + why[1:] + ".", width) + (own("", width) + own(sending.mend(r), width, "key") if sending.mend(r) else [])
            out = []
            for c in repo.folded(r.commits):
                out.append(commit_row(c, width, now))
                for u in c.under:
                    out.append(commit_row(u, width, now, "  \u2514 ", ""))
            if len(r.commits) >= repo.MOST_COMMITS:
                out += own("", width) + own("These are the newest %d. There are more." % repo.MOST_COMMITS, width, "ask")
            return out
        if self.tab == 1:
            out, last = [([(" ", "")] + counted(r.files), None, None)] + own("", width), None
            for f in r.files:
                top = f.path.rpartition("/")[0]
                if top != last:
                    last = top
                    out.append(([(" " + (plain(top) or "on top"), "strong")], None, None))
                out.append(file_row(f, width, "   "))
            return out
        if self.tab == 2:
            say = {"M": "changed", "A": "new", "D": "taken out", "R": "another name", "C": "a copy", "U": "a merge that is not done", "?": "new, and unknown to git"}
            return [([("  ", ""), (end_of(plain(p), max(width - 34, 10)), "place")], ("loose", p), [(next((say[k] for k in how if k in say), how), "dim")]) for how, p in r.loose] or own("Everything is committed.", width, "good")
        looks = self.looks()
        if looks is None:
            return own("Every commit is looked at for what one would not want to send\u2026" if r.commits else "There is nothing to send.", width, "dim")
        return look_rows(looks, width) or own("Nothing was found: no secret by its form, no file of keys, no large one, no path of this PC, no credit to an AI, no other author.", width, "good")

    def enter(self, opens):
        w, r = self.window, self.r
        if opens[0] == "commit":
            w.push(OneCommit(w, r, opens[1]))
        elif opens[0] == "file":
            f = opens[1]
            w.push(Change(w, f.path, lambda: r.change(r.held_to, r.sha, f.path), "in all these commits"))
        elif opens[0] == "loose":
            w.push(Change(w, opens[1], lambda: r.loose_change(opens[1]), "not committed"))
        elif opens[0] == "look":
            c = next((c for c in r.commits if c.sha == opens[1].commit), None)
            if c:
                w.push(OneCommit(w, r, c, opens[1].where.rpartition(":")[0] or opens[1].where))

    def press(self, key):
        if key == "w" and self.tab == 2 and self.r.loose:
            self.window.push(self.window.commit_page(self.r))
            return True
        if key == "p" and self.window.name == "push":
            if self.r not in self.window.picked:
                self.window.pick(self.r)
            self.window.plan()
            return True
        return False

    def keys(self):
        return [("w", "commits these")] * (self.tab == 2 and bool(self.r.loose)) + [("Enter", "opens it"), ("Tab", "what else there is")] + ([("p", "goes on to sending it")] if self.window.name == "push" and not sending.cannot(self.r) else [])


def look_rows(looks, width):
    out, last = [], None
    for l in looks:
        if l.kind != last:
            last = l.kind
            out += ([([("", "")], None, None)] if out else []) + [([(" ! " if l.grave else " \u00b7 ", "bad" if l.grave else "ask"), (l.kind[0].upper() + l.kind[1:], "strong")], None, None)]
        times = "  and %d times more" % (l.times - 1) if l.times > 1 else ""
        rows = wrapped(plain(l.words) + times, max(width - 6 - cells(l.where), 24))
        out.append(([("     ", ""), (rows[0], "")], ("look", l) if l.commit else None, [(end_of(plain(l.where), max(width // 2, 12)) or l.commit[:9], "place")]))
        out += [([("     " + r, "")], None, None) for r in rows[1:]]
    return out


class OneCommit(Page):
    """A commit: who, when, its words, its files, and all that it changes. Of a merge also the commits that it brought."""

    def __init__(self, window, r, c, path=None):
        super().__init__(window)
        self.r, self.c, self.path = r, c, path

    def title(self, now):
        return [(self.r.name + "  ", "dim"), (self.c.number() + "  ", "place"), (self.c.title, "head")], [(clock(self.c.at, now), "dim")]

    def lines(self, width, now):
        c, r = self.c, self.r
        out = own("", width) + own(c.title, width, "strong") + (own("", width) + own(plain(c.words, lines=True), width) if c.words else []) + own("", width)
        out += own("%s <%s>, %s" % (c.author, c.mail, time.strftime("%a %d %B %Y, %H:%M", time.localtime(c.at))), width, "dim")
        if (c.by, c.by_mail) != (c.author, c.mail):
            out += own("committed by %s <%s>" % (c.by, c.by_mail), width, "dim")
        if c.under:
            out += own("", width) + own("It brought %s:" % many(len(c.under), "commit"), width, "dim") + [commit_row(u, width, now, " ", "") for u in c.under]
        self.load("files", lambda: r.commit_files(c))
        self.load("change", lambda: r.commit_change(c, self.path))
        out += own("", width) + self.loaded("files", width, lambda files: [([(" ", "")] + counted(files) + [(" against the branch that it was merged into" if len(c.parents) > 1 else "", "dim")], None, None)] + [file_row(f, width, "   ") for f in files])
        return out + self.loaded("change", width, lambda change: change_rows(change, width) + (own("", width) + own("Of this commit, what is in %s. `a` shows all of it." % self.path, width, "ask") if self.path else []))

    def enter(self, opens):
        w, r, c = self.window, self.r, self.c
        if opens[0] == "commit":
            w.push(OneCommit(w, r, opens[1]))
        elif opens[0] == "file":
            w.push(Change(w, opens[1].path, lambda: r.commit_change(c, opens[1].path), "in " + c.number()))

    def press(self, key):
        if key == "a" and self.path:
            self.path, self.got = None, {}
            self.version += 1
            return True
        if key in ("n", "b"):      # the next one, or the one before, as they stand in the list
            line = [x for c in repo.folded(self.r.commits) for x in (c, *c.under)]
            i = next((i for i, x in enumerate(line) if x.sha == self.c.sha), -9) + (1 if key == "n" else -1)
            if 0 <= i < len(line):
                self.window.pages[-1] = OneCommit(self.window, self.r, line[i])
            else:
                self.window.say("That was the %s" % ("last" if key == "n" else "first"))
            return True
        return False

    def keys(self):
        return [("Space", "further down", " "), ("n", "the next commit"), ("b", "the one before")]


class Change(Page):
    """What changes in one file."""

    def __init__(self, window, path, get, about):
        super().__init__(window)
        self.path, self.get, self.about = path, get, about

    def title(self, now):
        return [(self.path, "head"), ("  " + self.about, "dim")], []

    def lines(self, width, now):
        self.load("change", self.get)
        return self.loaded("change", width, lambda change: change_rows(change, width) or own("There is nothing in it that shows.", width, "dim"))

    def keys(self):
        return [("Space", "further down", " ")]


class Question(Page):
    """What will be done, all of it, and one yes. A key that was down as it came up decides nothing; and where something was found that
    one should look at first, a word is typed, and not only a key."""
    since, warned = None, 0
    doing = False      # it was said yes to: nothing of it can be changed any more, and a second yes is none
    word, does, nothing = "yes", "does it", "nothing is done"

    def yes(self):
        """It was said."""

    def draw(self, area, now):
        super().draw(area, now)
        area.paint(0, "sure")
        self.since = self.since or time.monotonic()

    def foot(self, area):
        if area:
            area.put(0, 0, "\u2500" * area.width, "rule")
            if self.top + self.height < len(self.kept[1]):
                area.put(1, 0, " there is more below: Space goes on ", "ask")
            if self.doing:
                area.put(1, 1, "it is being done\u2026", "going")
                return 2
            key = "s" if self.warned else "y"
            n = 1 + area.spans(1, 1, [(" %s " % key, "key"), (" %s " % (self.does + (" all the same: a word is asked for" if self.warned else "")), "strong")], "sure")
            area.click(1, ("key", key), 1, n)
            area.click(1, ("key", "n"), n + 3, area.spans(n + 3, 1, [("n", "key"), ("  goes back, and " + self.nothing, "")]))
        return 2

    def soon(self):
        w = self.window
        return self.since is None or w.at - self.since < GUARD or w.held(self.since) or w.crowd or w.alone < QUICK      # the last two: a letter among others, as of something that was pasted

    def press(self, key):
        w = self.window
        if self.doing:
            if key in ("n", "escape", "back", "q"):
                w.back()
                w.say("It is being done, and goes on. What comes of it is said here", "ask")
            elif key not in ("up", "down", "pgup", "pgdn", " ", "home", "end", "c", "C", "?"):
                w.say("One moment: it is being done", "ask")
            else:
                return False
        elif key in ("n", "escape", "back", "q"):
            w.back()
            w.say(self.nothing.replace(" is ", " was ").capitalize())
        elif key == "y" and self.warned:
            w.say("There is something to look at first. When you have: `s`, and then a word", "ask")
        elif key == "y" or key == "s" and self.warned:
            if self.soon():
                w.say("That was too soon to be a yes to this. `%s` once more, when you have read it" % key, "ask")
            elif key == "y":
                self.doing = True
                self.yes()
            else:
                w.writing = Typing(w, "type the word %s to do it with %s" % (self.word, "this in it" if self.warned == 1 else "these %d things in it" % self.warned), self.does, Line("", many=False), self.said)
        else:
            return False
        return True

    def said(self, said):
        w = self.window
        w.writing = None
        if said.strip().lower() == self.word:
            self.doing = True
            self.yes()
        else:
            w.say("That was another word, so %s" % self.nothing.replace(" is ", " was "), "ask")


class Sure(Question):
    """All that will be sent, as the lines of git, and one yes."""
    word, nothing = "send", "nothing is sent"

    def __init__(self, window, steps, looks, again=""):
        super().__init__(window)
        self.steps, self.looks, self.again = steps, looks, again
        self.warned = sum(len(l) for l in looks.values())
        self.does = "sends it" if len(steps) == 1 else "sends all %d" % len(steps)

    def yes(self):
        self.window.send(self)

    def title(self, now):
        return [("Send %s?" % (self.steps[0].name() if len(self.steps) == 1 else "these %d" % len(self.steps)), "ask")], [("nothing was sent yet", "dim")]

    def lines(self, width, now):
        out = own("", width)
        if self.again:
            out += own(self.again, width, "bad") + own("Nothing was sent. This is how it stands now:", width) + own("", width)
        if self.warned:
            out += own("Look at %s first. It is sent with the rest, and what is sent is not taken back." % ("this" if self.warned == 1 else "these %d things" % self.warned), width, "bad")
            for s in self.steps:
                if self.looks.get(s.repository):
                    out += own("", width) + ([([(" " + s.name(), "head")], None, None)] if len(self.steps) > 1 else []) + look_rows(self.looks[s.repository], width)
            out += own("", width)
        for i, s in enumerate(self.steps):
            r = s.repository
            before = [b.name for b in s.after]
            out.append(([((" %d  " % (i + 1)) if len(self.steps) > 1 else " ", "dim"), (s.name(), "head"), ("   after %s: it names a commit that goes with %s" % (" and ".join(before), "that" if len(before) == 1 else "those") if before else "", "dim")], None, None))
            has = "it has %s now%s" % (s.now[:9], ", as far as it was asked last" if s.unasked else "") if s.now else "that branch is new there"
            for words, ink in ((sending.as_typed(s.line), "key"), *(((sending.as_typed(s.then), "key"),) if s.then else ()), ("to %s" % " and ".join(repo.shown_address(a) + (" (%s)" % harmless(a) if repo.shown_address(a) != a else "") for a in s.addresses), "place"), ("branch %s: %s" % (s.to, has), "dim")):
                out += [([("    ", ""), (l, ink)], None, None) for l in wrapped(words, max(width - 6, 20), "  ")]
            if s.unasked:
                out += own("   It could not be asked without your sign-in, so git asks you when it is sent.", width, "ask")
            out.append(([("    " + many(len(s.commits), "commit") + ", ", "strong")] + counted(s.files), None, None))
            for c in repo.folded(s.commits):
                out.append(commit_row(c, width, now, "    ", ""))
                out += [commit_row(u, width, now, "      \u2514 ", "dim") for u in c.under]
            if s.loose:
                out += own("   Not sent, as it is not committed: %s" % many(s.loose, "file"), width, "dim")
            out += own("", width)
        return out + own("No tag goes along, no other branch, and nothing by force: where something newer is there, git refuses it.", width, "dim")

    def enter(self, opens):
        r = next((s.repository for s in self.steps if opens[1] in s.commits or opens[1] in self.looks.get(s.repository, ())), None)
        if opens[0] == "commit" and r:
            self.window.push(OneCommit(self.window, r, opens[1]))
        elif opens[0] == "look" and r:
            c = next((c for c in r.commits if c.sha == opens[1].commit), None)
            if c:
                self.window.push(OneCommit(self.window, r, c, opens[1].where.rpartition(":")[0] or None))

    def keys(self):
        return [("Enter", "opens a commit"), ("Space", "further down", " ")]


class Going(Page):
    """What becomes of each, as it goes."""
    SAY = {"waits": ("\u00b7", "waits", "dim"), "goes": ("\u25cf", "is being sent", "going"), "sent": ("\u221a", "is there", "good"), "there": ("\u221a", "was there already", "good"),
           "failed": ("\u25b2", "was NOT sent", "bad"), "sign-in": ("!", "wants you to sign in", "ask"), "not tried": ("\u25cb", "was not tried", "ask")}

    def __init__(self, window, steps):
        super().__init__(window)
        self.steps, self.stopped = steps, False

    def done(self):
        return all(s.state not in ("waits", "goes") for s in self.steps)

    def title(self, now):
        n = sum(s.state in ("sent", "there") for s in self.steps)
        return [("Sending\u2026" if not self.done() else "All of it is there" if n == len(self.steps) else "%d of %d are there" % (n, len(self.steps)), "head")], []

    def stamp(self, now):
        return self.version, tuple((s.state, s.said) for s in self.steps), int(now), self.stopped

    def lines(self, width, now):
        out = own("", width)
        for s in self.steps:
            sign, say, ink = self.SAY[s.state]
            r = s.repository
            took = lasted((s.ended or now) - s.began) if s.began else ""
            out.append(([(" " + sign + " ", ink), (s.name() + " ", "strong"), (say, ink)], ("step", s), [(took, "dim")]))
            if s.state in ("sent", "there"):
                out += own("   %s, up to %s, on %s, branch %s" % (many(len(s.commits), "commit"), r.sha[:9], repo.shown_address(r.address), r.to), width, "dim")
            if s.state == "failed":
                out += own("   " + sending.in_words(s.said), width, "bad")
            if s.state == "sign-in":
                out += own("   `l` runs the same line in the terminal itself, where git asks you. Nothing of what you type there is seen or kept here.", width, "ask")
            if s.said:
                out += [([("     " + l, "" if s.state == "failed" else "dim")], None, None) for row in plain(s.said, lines=True).splitlines() if row.strip() for l in wrapped(row, max(min(width, 124) - 7, 10))]
            out += own("", width)
        if self.done() and any(s.state in ("failed", "not tried", "sign-in") for s in self.steps):
            out += own("What was not sent is here as it was. When it is mended, `r` begins from the list again.", width)
        return out

    def press(self, key):
        w = self.window
        if not self.done():
            if key == "x":
                self.stopped = True
                w.say("The one that goes is let go to its end, and nothing after it is begun", "ask")
                return True
            if key in ("escape", "back", "q"):
                w.say("It is being sent just now. `x` begins nothing after this one", "ask")
                return True
            return False
        if key == "l":
            s = next((s for s in self.steps if s.state == "sign-in"), None)
            if s:
                w.send_by_hand(self, s)
            return bool(s)
        if key in ("escape", "back", "r"):
            w.after_all()
            return True
        return False

    def keys(self):
        if not self.done():
            return [("x", "begins nothing after this one")]
        return [("l", "signs in, and sends it")] * any(s.state == "sign-in" for s in self.steps) + [("r", "looks at all of them again")]


HELP = """Your repositories, what each of them has that was not sent yet, and the sending of it. `push`, `commits` and `commit` are three ways into the same.

  a letter      picks the repository beside it; once more, and it is not picked. `*` picks all that can go
  Enter         goes into what is chosen: a repository, a commit, a file. Escape goes back
  Up, Down      goes through what is there; Space, further down
  Tab           what else there is of a repository: its files, what is not committed, what to look at first
  p             shows all that will be done, as the lines of git. Nothing is sent before your yes to that
  o             opens a pull request: the commits go to a branch of their own, GitHub tries them, and you merge it. With several
                picked: one after the other, in the order in which they need each other
  Tab           in the list: the pull requests that are open, and back
  b             another name for the branch there: `main`, for one that is sent for the first time
  t             another place to go to, when a repository has more than one
  s             in `commits`: since when. A time (`9 hours ago`, `yesterday`), a commit, or nothing: since it was last sent
  m             how a place is made for one that has none yet
  l             signs you in: git itself asks you, in the terminal or in a window of its own
  r             looks at everything again
  +             names a folder that your repositories are in
  n, b          in a commit: the next one, and the one before
  w             where files stand that are not committed: commits them
  c             copies all of the page. A part of it: Shift and drag with the mouse, then Ctrl+Shift+C
  q             leaves

Before a yes, every commit that would go is looked at, not only the last: for secrets by their form, files of keys, large files, paths and the name of this PC, a line that credits an AI, and another author than you. And each repository that names a commit of another is held back until that one is there.

Nothing is ever sent by force, and no tag or other branch goes along. When something newer is there, git refuses, and this says so."""


class Help(Page):
    def title(self, now):
        return [("All keys", "head")], []

    def lines(self, width, now):
        out = own("", width)
        for row in HELP.split("\n"):
            out += [([(" " + l, "")], None, None) for l in wrapped(row, max(min(width, 124) - 2, 10), " " * 16 if row.startswith("  ") else "")]
        return out


def ask_folder(window, then):
    window.writing = Typing(window, "a folder that your repositories are in", "looks in it", Line("", many=False), then, complete=folder_completed)
    return window.writing


def exists(folder):
    return os.path.isdir(os.path.expanduser(folder.strip().strip('"')))
