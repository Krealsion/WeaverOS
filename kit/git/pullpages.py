"""pullpages: opening a pull request: the branch that is sent for it, its title and its text, all of it shown before one yes."""
import time
import webbrowser

import committing
import pulls
import repository as repo
import reviewing
import saying
import sending
from pages import OneCommit, Question, commit_row, counted, look_rows
from screen.line import Line
from screen.words import cells, clock, cut, many, plain, wrapped
from window import Page, Typing, Words, own


FIELDS = ("title", "better", "stays", "held")
SAYS = {"title": "title", **{name: asks for name, asks, _ in saying.ASKS}}
HELPS = {"title": "the title: what holds once this is in, in words for who uses it", **{name: helps for name, _, helps in saying.ASKS}}


class Answer(Words):
    """One part of the text, as somebody writes it. Written for the first time, one comes to the next that is still empty; who only changes
    a word is back on the page, where the next key is no letter of a text."""

    def __init__(self, window, of, name):
        super().__init__(window, HELPS[name], saying.part(of.words, name), lambda said: of.write(name, said))
        self.of, self.name, self.leads = of, name, of.is_empty(name)

    def press(self, key):
        super().press(key)
        if key in ("escape", "ctrl-s") and self.leads and self.line.text.strip():
            self.of.goes_on(self.name)

    def keys(self):
        after = self.of.after(self.name) if self.leads else ""
        return [("Esc", "keeps it" + (", and goes on: %s" % SAYS[after] if after else "")), ("Enter", "another row")]


class Opening(Question):
    """One that is to be opened. `r` stands by itself, aimed at the branch that is sent for it."""
    word, nothing = "open", "nothing is sent"

    def __init__(self, window, r, base, commits, files, title, words, gh, found, on=None):
        super().__init__(window)
        self.r, self.base, self.commits, self.files, self.subject, self.words, self.gh, self.found = r, base, commits, files, title, words, gh, found
        self.draft, self.again, self.folded, self.passed = False, "", True, None
        self.on = on      # one that is open already, and gets these commits on top
        self.named_so = r.to == pulls.slug(title) and r.to != r.branch and not on
        self.where, self.store, self.begins = pulls.place(r), saying.Kept(), pulls.template(r)
        self.lies, self.laid, self.mine = pulls.lies(r), pulls.laid(r), 0
        mine = self.store.of(self.where) if not on else None
        if mine and mine[:2] != (title, words):      # what somebody wrote here before counts more than what lies ready
            self.subject, self.words, self.mine = mine
            if self.named_so and self.subject:
                r.name_there(pulls.slug(self.subject))
        self.does = "sends %s to #%d" % ("it" if len(commits) == 1 else "them", on.n) if on else "sends the branch, and opens it" if not gh else "sends the branch, and opens GitHub's page for it"

    @property
    def warned(self):
        return len(self.found) + sum(grave for _, grave in self.wrong())

    def wrong(self):
        """What of its title and its text is not as it should be; the merge writes both into the history."""
        return [(words, "credits" in words or "co-author" in words) for words, _ in committing.against((self.subject.strip() or "It has none yet") + "\n\n" + self.words)] if not self.on else []

    def wants(self):
        return [] if self.on else saying.wants(self.subject, self.words, [c.title for c in self.commits], self.begins)

    def title(self, now):
        return [("Send what is new to #%d of %s?" % (self.on.n, self.r.name) if self.on else "Open a pull request for %s?" % self.r.name, "ask")], [("nothing was sent yet", "dim")]

    def stamp(self, now):
        return super().stamp(now), self.subject, self.words, self.draft, self.base, self.r.to, self.folded, self.passed

    def step(self):
        return sending.Step(self.r)

    # ---- what it says ----

    def keep(self):
        self.mine, self.passed = time.time(), None
        self.store.keep(self.where, self.subject, self.words, self.mine)

    def write(self, name, said):
        if name == "title":
            self.subject = " ".join(said.split())
            if self.named_so and self.subject:      # the branch is called by the title, for as long as nobody says how else
                self.r.name_there(pulls.slug(self.subject))
        else:
            self.words = saying.put(self.words, name, said)
        self.keep()

    def is_empty(self, name):
        return not (self.subject if name == "title" else saying.part(self.words, name)).strip()

    def after(self, name):
        """The next one, in the order in which it is read, that says nothing yet; "" when there is none."""
        return next((f for f in FIELDS[FIELDS.index(name) + 1:] if self.is_empty(f)), "")

    def goes_on(self, name):
        if self.after(name):
            self.ask_for(self.after(name))

    def ask_for(self, name):
        w = self.window
        if name != "title":
            w.writing = Answer(w, self, name)
            return

        leads = self.is_empty("title")

        def title(said):
            w.writing = None
            self.write("title", said)
            if leads and said.strip():
                self.goes_on("title")
        w.writing = Typing(w, HELPS["title"], "keeps it" + (", and goes on: %s" % SAYS[self.after("title")] if leads and self.after("title") else ""), Line(self.subject, many=False), title)

    def from_whom(self, width):
        """Who wrote what stands here, in one sentence."""
        words = self.subject, self.words
        if self.laid == words:
            return own("An agent of yours wrote this, and laid it ready for just this commit. It goes out under your name: read it, and change what you like.", width, "ask")
        if self.lies and self.lies[:2] == words:
            return own("An agent of yours wrote this for the commit %s, and you stand on %s: does it say what came since? It goes out under your name." % (self.lies[2][:9], self.r.sha[:9]), width, "ask")
        out = own("You wrote this, %s. It is kept until it is open." % clock(self.mine, time.time()), width, "dim") if self.mine else []
        if self.laid and self.laid != words:
            return out + own("An agent of yours laid other words ready for it: `a` takes those.", width, "ask")
        if self.lies and not self.laid:
            return out + own("An agent of yours laid words ready, and for the commit %s: you stand on %s. They may not say what came since. `a` takes them all the same, to be read and changed." % (self.lies[2][:9], self.r.sha[:9]), width, "ask")
        return out or own("Say it to people: what gets better for them. The commits tell their own story, and stand below.", width, "dim")

    def lines(self, width, now):
        r, out = self.r, own("", width)
        wide = min(width, 124)
        beside = wide >= 88
        room = max(wide - (30 if beside else 6), 20)

        def field(key, name, words, ink="", empty="(nothing yet)", opens=None):
            """A row with its key and its name, and what it says beside that, or below where there is no room."""
            said = [l for row in words.strip("\n").split("\n") for l in (wrapped(plain(row), room) or [""])] if words.strip() else [empty]
            ink = ink if words.strip() else "ask"
            names = wrapped(name, 22)
            head = [(" ", ""), (key, "key"), ("  ", "")]
            if not beside:
                return [([*head, (name, "dim")], ("field", opens or key), None)] + [([("    ", ""), (l, ink)], None, None) for l in said]
            rows = []
            for i in range(max(len(said), len(names))):
                label = names[i] if i < len(names) else ""
                rows.append(((head if i == 0 else [("    ", "")]) + [(label + " " * (24 - cells(label)), "dim"), (said[i] if i < len(said) else "", ink)], ("field", opens or key) if i == 0 else None, None))
            return rows
        if self.again:
            out += own(self.again, width, "bad") + own("Nothing was sent. This is how it stands now:", width) + own("", width)
        if self.on:
            return out + self.on_top(width, now)
        out += self.from_whom(width) + own("", width)
        out += field("1", SAYS["title"], self.subject, "strong", "(none yet)") + own("", width)
        for i, name in enumerate(FIELDS[1:]):
            out += field(str(i + 2), SAYS[name], saying.part(self.words, name)) + own("", width)
        tail = self.words[max(b for _, b in saying.parts(self.words).values()):].strip()
        if tail:
            out += field("w", "and at its end", tail) + own("", width)
        for words, name, much in self.wants():
            out.append(([(" ! " if much else " \u00b7 ", "ask" if much else "dim"), (words, "ask" if much else "dim"), ("   `%d`" % (FIELDS.index(name) + 1), "key")], None, None))
        for words, _ in self.wrong():
            out += own("! " + words, width, "ask")
        if self.found:
            out += own("Look at %s first:" % ("this" if len(self.found) == 1 else "these %d things" % len(self.found)), width, "bad") + look_rows(self.found, width)
        out += own("", width) + [([(" \u2500\u2500 where it goes", "rule")], None, None)] + own("", width)
        fresh = "is new there" if r.fresh else "is there already, and gets these on top"
        for key, name, words in (("b", "from", "%s, which %s" % (r.to, fresh)), ("e", "into", "%s of github.com/%s" % (self.base, self.where)), ("d", "as", "a draft: nobody is asked to look at it yet" if self.draft else "ready to be looked at")):
            out.append(([(" ", ""), (key, "key"), ("  ", ""), ("%-6s" % name, "dim"), (words, "")], ("field", key), None))
        out.append(([(" ", ""), ("f", "key"), ("  ", ""), ("%-6s" % "with", "dim"), (many(len(self.commits), "commit") + ", ", "strong")] + counted(self.files) + [("   \u25b8 unfolds them" if self.folded else "   \u25be", "dim")], ("field", "f"), None))
        for c in repo.folded(self.commits) if not self.folded else ():
            out.append(commit_row(c, width, now, "   ", ""))
            out += [commit_row(u, width, now, "     \u2514 ", "dim") for u in c.under]
        out += own("", width) + [([(" \u2500\u2500 what will be done", "rule")], None, None)] + own("", width)
        for line in (sending.as_typed(self.step().line), sending.as_typed(pulls.line_of(self.where, self.base, r.to, self.subject, self.draft)) if not self.gh else pulls.page_of(self.where, self.base, r.to)):
            out += [([("   ", ""), (l, "key")], None, None) for l in wrapped(line, max(width - 5, 20), "  ")]
        out += own("", width) + (own("  %s. So the branch is sent, and GitHub's own page opens in your browser, with the title and the text in it, where you press the button." % (self.gh[0].upper() + self.gh[1:]), width, "ask") if self.gh else own("  Then GitHub tries it, where the project has checks. It is not in %s before you merge it: that is `g`, on the page that comes next." % self.base, width, "dim"))
        return out

    def on_top(self, width, now):
        """One that is open gets more commits: its title and its text stay as they are there."""
        r, p = self.r, self.on
        new = [c for c in r.commits]
        out = own("#%d is open: %s" % (p.n, p.title), width, "strong") + own("It comes from the branch %s. What you committed since goes there, on top, and GitHub tries all of it anew. Its title and its text stay as they are." % p.head, width) + own("", width)
        if self.found:
            out += own("Look at %s first:" % ("this" if len(self.found) == 1 else "these %d things" % len(self.found)), width, "bad") + look_rows(self.found, width) + own("", width)
        for c in repo.folded(new):
            out.append(commit_row(c, width, now, "   ", ""))
            out += [commit_row(u, width, now, "     \u2514 ", "dim") for u in c.under]
        return out + own("", width) + [([(" \u2500\u2500 what will be done", "rule")], None, None)] + own("", width) + [([("   ", ""), (l, "key")], None, None) for l in wrapped(sending.as_typed(self.step().line), max(width - 5, 20), "  ")]

    def enter(self, opens):
        if opens[0] == "field":
            self.press(opens[1])
        elif opens[0] == "commit":
            self.window.push(OneCommit(self.window, self.r, opens[1]))

    def press(self, key):
        w = self.window
        if self.doing or self.on:
            return super().press(key)
        heavy = [words for words, _, much in self.wants() if much]
        if key in ("1", "2", "3", "4", "t"):
            self.ask_for("title" if key == "t" else FIELDS[int(key) - 1])
        elif key == "w":
            def keep(said):
                self.words = said
                self.keep()
            w.writing = Words(w, "the whole text, as it goes out", self.words, keep, above=True)
        elif key == "a" and self.lies:
            self.write("title", self.lies[0])
            self.words, self.mine = self.lies[1], 0 if self.laid else time.time()
            self.store.keep(self.where, *(("", "", 0) if self.laid else (self.subject, self.words, time.time())))
            self.version += 1
        elif key == "f":
            self.folded = not self.folded
        elif key == "d":
            self.draft = not self.draft
        elif key == "b":
            w.writing = Typing(w, "the branch that is sent for it", "sends it to that", Line(self.r.to, many=False), self.other_branch)
        elif key == "e":
            w.writing = Typing(w, "the branch that it should go into", "looks at it", Line(self.base, many=False), self.other_base)
        elif key in ("y", "s") and not self.subject.strip():
            w.say("It has no title yet: `1` writes it, and then what it is about", "ask")
        elif key in ("y", "s") and self.r.behind:
            w.say("The branch %s is there with something in it that you do not have: another name, with `b`, or bring that in first" % self.r.to, "ask", 30)
        elif key in ("y", "s") and heavy and heavy != self.passed and not self.soon():
            self.passed, self.since = heavy, w.at      # and the next one is a yes only when this was read
            w.say(" ".join(heavy) + " `%s` once more opens it as it is" % key, "ask", 30)
        else:
            return super().press(key)
        return True

    def other_branch(self, said):
        w = self.window
        if said.strip() == self.base:
            return w.say("It has to be another branch than the one that it goes into", "ask")
        try:
            self.r.name_there(said.strip())
        except repo.Wrong as e:
            return w.say(e, "ask", 30)
        w.writing, self.named_so = None, False
        return None

    def other_base(self, said):
        w, base = self.window, said.strip()
        if not self.r.heads or base not in self.r.heads or base == self.r.to:
            return w.say("There is no branch %s there. There are: %s" % (base or "with no name", cut(", ".join(sorted(self.r.heads or ())), 200)), "ask", 30)
        w.writing = None
        return w.open_pull(self.r, branch=self.r.to, base=base, kept=self)

    def yes(self):
        self.window.send_pull(self)

    def keys(self):
        if self.on:
            return [("Enter", "opens a commit")]
        return [("1 2 3 4", "write it", "1"), ("w", "the whole text")] + [("a", "takes your agent's words")] * bool(self.lies and self.lies[:2] != (self.subject, self.words)) + [("f", "the commits"), ("b", "the branch"), ("e", "into which"), ("d", "a draft, or not")]


class Opened(Page):
    """What became of it, and what comes next until it is in: GitHub tries it, somebody merges it, and the next one follows."""

    def __init__(self, window, opening):
        super().__init__(window)
        self.of, self.address, self.wrong, self.state, self.began = opening, "", "", "the branch is being sent", time.time()
        self.p, self.asked, self.merged = None, 0.0, False
        self.tried = any(f.startswith(".github/workflows/") for f in opening.r.git("ls-tree", "--name-only", opening.r.sha, ".github/workflows/", well=(0, 128)).split("\n"))

    def title(self, now):
        return [("A pull request for %s" % self.of.r.name, "head")], []

    def stamp(self, now):
        return self.version, self.address, self.wrong, self.state, self.window.version, int(now) // 20

    def is_one(self):
        return "/pull/" in self.address

    def look_on(self, now, at_once=False):
        """How it stands at GitHub, a few times in a minute, as long as somebody looks at this page."""
        if not self.is_one() or self.merged or self.of.gh or not at_once and now - self.asked < 15:
            return

        def has(p):
            if isinstance(p, reviewing.Pull):
                self.p, self.merged = p, self.merged or p.state == "MERGED"
            self.version += 1
        self.asked = now
        self.window.work(lambda: reviewing.at(self.address), has)

    def is_in(self, p):
        if self.p and self.p.key() == p.key():
            self.merged = True
            self.version += 1

    def next(self):
        """The one that goes after this one, or None: the way of several knows it, and else who names a commit of it."""
        w, r = self.window, self.of.r
        way = w.way()
        if way:
            return way.after(r.folder)
        waits = [x for x in w.all if x.folder != r.folder and x.folder not in w.opened and not x.wrong and x.commits and pulls.place(x)]
        return next((x for x in waits if any(r.known(sha) for sha in x.names())), None)

    def lines(self, width, now):
        of, out = self.of, own("", width)
        if self.state:
            return out + own(self.state[0].upper() + self.state[1:] + "\u2026", width, "going")
        if self.wrong:
            out += [([(" " + l, "bad")], None, None) for row in plain(self.wrong, lines=True).split("\n") for l in wrapped(row, max(min(width, 124) - 2, 20))] + own("", width)
        if not self.address:
            return out
        out += own("It is open: %s" % (of.on.title if of.on else of.subject) if self.is_one() else "The branch %s is there. GitHub's page for the pull request:" % of.r.to, width, "good" if self.is_one() else "") + own("", width) + [
            ([("   ", ""), (l, "key")], ("address", self.address) if i == 0 else None, None) for i, l in enumerate(wrapped(self.address, max(width - 5, 20)))]
        return out + own("", width) + (self.what_comes(width, now) if not self.wrong else [])

    def what_comes(self, width, now):
        """A list that ticks itself off."""
        out, of, p = [([(" What comes now", "strong")], None, None)] + own("", width), self.of, self.p

        def step(sign, ink, words, does=None, strong=""):
            rows = wrapped(words, max(min(width, 124) - 8, 20))
            return [([("  " + sign + "  ", ink), (rows[0], strong)], ("press", does) if does else None, None)] + [([("     ", ""), (l, strong)], None, None) for l in rows[1:]]
        done, now_, later, bad = ("\u221a", "good"), ("\u25cf", "going"), ("\u00b7", "dim"), ("\u25b2", "bad")
        if not self.is_one():
            return out + step(*now_, "In your browser: read the title and the text, and press \u201cCreate pull request\u201d. Too long a text was copied: paste it there.") + step(*later, "Then `pulls` in the terminal shows it, says what is in its way, and merges it. For that GitHub's own tool has to be here: `needs git` gets it, and `gh auth login` signs you in.")
        way = reviewing.in_the_way(p, now) if p else []
        if p and not way and not p.checks and self.tried and now - self.began < 300 and not self.merged:      # the project has some, and they are not there yet
            way = [("GitHub has not begun to try it yet", reviewing.WAITS)]
        stops, waits = [x for x, how in way if how == reviewing.STOPS], [x for x, how in way if how == reviewing.WAITS]
        clear = self.merged or p and not way
        out += step(*done, "The branch %s is there, and the pull request is open." % of.r.to)
        if self.merged:
            out += step(*done, "It is in %s now, by a merge commit that keeps each of its commits." % of.base if getattr(self, "way", "--merge") == "--merge" else "It is in %s now." % of.base)
        else:
            if clear:
                out += step(*done, "GitHub tried it, and nothing is in the way." if p.checks else "Nothing is in the way: this project has no checks at GitHub.")
            for words in stops:
                out += step(*bad, words + ".")
            for words in waits or ([] if way or p else ["GitHub tries it now."]):
                out += step(*now_, words + ("." if words[-1] != "." else "") + (" That takes some minutes: about ten, for a project that is built on Windows and on Linux. You can leave this page, or close the window: `pulls` has it, too." if self.tried else ""))
            out += step(*(("\u25b6", "ask") if clear else later), "`g` merges it, with a merge commit." if clear else "Then `g` merges it, with a merge commit.", "g", "strong" if clear else "dim")
        follows = self.next()
        if follows:
            out += step(*(("\u25b6", "ask") if self.merged else later), "%s%s is next: `n` opens its pull request." % ("" if self.merged else "And then ", follows.name), "n", "strong" if self.merged else "dim")
        elif self.merged:
            out += step(*later, "`Esc` goes back to the list.", None, "dim")
        if self.merged:
            out += own("", width) + own("The merge is at GitHub. This line brings it here, too, on the branch %s:" % of.base, width, "dim") + [([("   ", ""), ("git -C %s pull --ff-only" % sending.as_typed([of.r.folder]), "key")], ("line", "git -C %s pull --ff-only" % sending.as_typed([of.r.folder])), None)]
        return out

    def enter(self, opens):
        if opens[0] == "press":
            self.press(opens[1])
        elif opens[0] == "line":
            self.window.copy(opens[1])
        else:
            self.window.browse(opens[1])

    def press(self, key):
        w = self.window
        if key == "c" and self.address:
            w.copy(self.address)
        elif key == "o" and self.address:
            w.browse(self.address)
        elif key == "g" and self.is_one() and not self.state and not self.wrong:
            if self.merged:
                w.say("It is in %s already" % self.of.base)
            elif not self.p:
                w.say("One moment: GitHub is still asked how it stands", "ask")
            else:
                stops = [x for x, _ in reviewing.in_the_way(self.p, time.time())]
                if stops and self.p.mergeable == "CONFLICTING":
                    w.say(stops[0], "ask", 30)
                else:      # what is in the way is shown there before the yes
                    import reviewpages
                    w.merge(reviewpages.One(w, self.p))
        elif key == "n" and not self.state and self.next():
            r = self.next()
            if w.way():
                del w.pages[w.pages.index(w.way()) + 1:]
            else:
                del w.pages[1:]
            w.open_pull(r)
        elif key == "u" and not self.state:
            if w.way():
                w.after_all()
            else:
                w.after_all()
                w.other_list()
        elif key == "r" and self.is_one() and not self.state:
            self.look_on(time.monotonic(), at_once=True)
        elif key in ("escape", "back") and not self.state:
            w.after_all()
        elif self.state and key in ("escape", "back", "q"):
            w.say("One moment: %s" % self.state, "ask")
        else:
            return False
        return True

    def usual(self):
        if self.state or self.wrong or not self.is_one():
            return None
        if self.merged:
            return ("n", "opens the one for %s" % self.next().name) if self.next() else ("Esc", "back to the list")
        return ("g", "merges it") if self.p and not reviewing.in_the_way(self.p, time.time()) else None

    def keys(self):
        if not self.address:
            return []
        return [("g", "merges it")] * (self.is_one() and not self.merged) + [("n", "the next one")] * bool(self.is_one() and self.next()) + [("u", "all of them" if self.window.way() else "all that are open"), ("o", "in your browser"), ("c", "copies the address")]


def browse(address):
    return webbrowser.open(address)
