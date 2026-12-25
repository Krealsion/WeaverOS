"""test_chance: somebody who presses the wrong thing at the wrong moment, in each of the git windows: keys at random, held down, clicked and
pasted, while answers come late and in another order, repositories vanish and get commits, and GitHub says no. After each step what is
chosen is held against what stands on the screen, and all that was sent against what was shown whole and said yes to.

`WEAVEROS_CHANCE=<seconds>,<a number to begin with>` for longer than a few seconds, or for the one that was red.
"""
CHECK = {"seconds": 60, "needs": ["git"], "parts": {"push": {}, "commits": {}, "commit": {}, "pulls": {}, "hurry": {}, "faults_push": {}, "faults_open": {}, "faults_commit": {}, "faults_answer": {}, "faults_merge": {}}}

import collections
import json
import os
import queue
import random
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import test_git  # noqa: E402  (first, as it finds own.py)
from test_git import Git, own  # noqa: E402

import committing  # noqa: E402
import commitpages  # noqa: E402
import pages  # noqa: E402
import pullpages  # noqa: E402
import repos  # noqa: E402
import repository as repo  # noqa: E402
import reviewing  # noqa: E402
import reviewpages  # noqa: E402
import saying  # noqa: E402
import sending  # noqa: E402
import toys  # noqa: E402
import window  # noqa: E402

KEYS = (["enter"] * 8 + ["down"] * 8 + ["up"] * 4 + ["escape"] * 7 + ["tab"] * 3 + [" "] * 3 + ["y"] * 7 + list("pp") + list("asdfghwevxziun") + list("**ootblmrrckjqG1233wdvg?") + ["n", "back", "home", "end", "pgdn", "pgup", "ctrl-u", "newline"])
WORDS = ["send", "commit", "merge", "open", "day/x", "main", "no name", "", "A title", "yes", "2 days ago", "Co-Authored-By: Claude <x@anthropic.com>"]
SIZES = [(80, 24)] * 4 + [(140, 40), (100, 30), (20, 5), (50, 12)]


# Random keys hardly ever come to a yes. So now and then somebody wants something, and is hurried and disturbed on the way: `@` waits a little.
# A pull request is asked for by two kinds of hands: those that answer one question after the other, and those that write all of it at once.
ANSWERS = ["1", "=Ports are told from each other", "=Two programs on one port do not fight", "escape", "=All else", "escape", "=By a test", "escape"]
AT_ONCE = ["w", "=They do not fight", "=**What stays as it was:** all else", "=**How it was seen to hold:** by a test", "escape", "1", "=Ports are told"]
AIMS = {
    "push": [["a", "p", "@", "@", "y"], ["*", "p", "@", "@", "y"], ["*", "p", "@", "@", "s", "=send"], ["*", "p", "@", "@", "s", "=send", "@", "@", "r"], ["s", "d", "p", "@", "@", "s", "=send"], ["d", "p", "@", "@", "y"], ["v", "@", "down", "o", "@", "@", *ANSWERS, "y"],
             ["o", "@", "@", *AT_ONCE, "y"], ["o", "@", "@", *AT_ONCE, "s", "=open"], ["down", "o", "@", "@", *AT_ONCE, "y"], ["o", "@", "@", "y"]],
    "commits": [["down", "enter", "@", "escape"], ["down", "enter", "@", "enter", "@", "escape", "escape"]],
    "commit": [["down", "enter", "@", "*", "@", "m", "=A title", "escape", "p", "@", "@", "y"], ["enter", "@", "a", "@", "m", "=Another", "escape", "p", "@", "@", "y"], ["down", "down", "enter", "@", "*", "@", "m", "=Third", "escape", "p", "@", "@", "s", "=commit"]],
    "pulls": [["@", "@", "a", "@", "@", "v", "1", "w", "=Good as it is", "escape", "y"], ["@", "@", "s", "@", "@", "v", "2", "w", "=And this", "escape", "y"], ["@", "@", "a", "@", "@", "g", "@", "@", "y"], ["@", "@", "d", "@", "@", "g", "@", "@", "s", "=merge"]],
}


# What each window is for. As long as no yes came to one of these, nothing is known of it.
FOR = {"push": {"push", "create"}, "commits": set(), "commit": {"commit"}, "pulls": {"review", "merge"}}


class Wrong(Exception):
    """Something that must not be."""


def as_asked(words):
    """The text of a pull request as its page shows it: a part stands beside its question, which is what the part begins with as it goes out."""
    for begins in saying.BEGINS.values():
        words = words.replace(begins.strip(), begins.strip(" *:").lower()[:18] + "\n", 1)      # a long question goes on in the next row
    return words


class Hurried:
    """The hands, the slow PC, and what is held against what."""

    def __init__(self, t, name, chance):
        self.t, self.t_name, self.chance = t, name, chance
        self.hub, self.at, self.size = repos.Hub(name, [t.path("all")], kept=repos.Kept()), time.monotonic() + 1000, (80, 24)
        self.late, self.did, self.front, self.key, self.said = [], [], None, "", collections.Counter()
        self.yes = collections.Counter()      # what was said yes to, and how often
        self.done = collections.Counter()     # what was done
        self.watch()
        self.hub.begin()
        self.draw()

    # ---- what is said yes to, and what is done ----

    def said_yes(self, page, what):
        """It was shown, on the page in front, before the key that said yes to it."""
        if self.front is not page or self.key not in ("y", "enter") or page.since is None or self.at - page.since < window.GUARD and self.key == "y":
            raise Wrong("a yes that nobody said: %s, by %r on %s" % (what, self.key, type(self.front).__name__))
        self.yes[what] += 1

    def watch(self):
        hub, whole = self.hub, lambda page: " ".join(page.text(time.time()).split())

        def sends(sure, was=hub.send):
            text = whole(sure)
            for s in sure.steps:
                if " ".join(sending.as_typed(s.line).split()) not in text or not all(c.number() in text for c in s.commits) or not all(repo.shown_address(a) in text for a in s.addresses):
                    raise Wrong("not shown whole: %s" % s.line)
                self.said_yes(sure, ("push", *s.line))
            return was(sure)

        def opens(o, was=hub.send_pull):
            text = whole(o)
            if o.on:      # more commits for one that is open: its title and its text are GitHub's already
                if " ".join(sending.as_typed(o.step().line).split()) not in text or "#%d is open" % o.on.n not in text or not all(c.number() in text for c in o.commits):
                    raise Wrong("not shown whole: %s" % o.step().line)
                self.said_yes(o, ("push", *o.step().line))
                return was(o)
            if " ".join(sending.as_typed(o.step().line).split()) not in text or " ".join(o.subject.split()) not in text or not all(" ".join(window.plain(l).split()) in text for l in as_asked(o.words).split("\n")):
                raise Wrong("not shown whole: %s %r" % (o.subject, o.words))
            self.said_yes(o, ("push", *o.step().line)), self.said_yes(o, ("create", o.r.to, o.base, o.subject, o.words, o.draft))
            return was(o)

        def answers(a, was=hub.answer):
            text = whole(a)
            review = reviewing.review_of(a.of.p, a.verdict, a.of.words, a.of.remarks)
            if not all(" ".join(window.plain(l).split()) in text for x in [review["body"], *[c["body"] for c in review["comments"]]] for l in x.split("\n")):
                raise Wrong("not shown whole: %s" % review)
            self.said_yes(a, ("review", a.of.p.n, json.dumps(review, sort_keys=True)))
            return was(a)

        def merges(m, was=hub.put_in):
            if " ".join(sending.as_typed(reviewing.merge_line(m.p, m.way, m.delete)).split()) not in whole(m):
                raise Wrong("not shown whole: the merge")
            self.said_yes(m, ("merge", *reviewing.merge_line(m.p, m.way, m.delete)))
            return was(m)

        def commits(page, was=commitpages.Commit.yes):
            if not all(" ".join(window.plain(l).split()) in whole(page) for l in page.message.split("\n")):
                raise Wrong("not shown whole: %r" % page.message)
            self.said_yes(page, ("commit", page.of.folder, page.message.strip(), str(page.tree)))
            return was(page)
        hub.send, hub.send_pull, hub.answer, hub.put_in = sends, opens, answers, merges
        self.was = commitpages.Commit.yes, sending.send, committing.commit, pullpages.browse
        commitpages.Commit.yes = commits

        def send(step, line=None):
            self.do(("push", *(line or step.line)))
            return self.was[1](step, line)

        def commit(r, message, as_shown):
            self.do(("commit", r.folder, message.strip(), str(as_shown)))
            return self.was[2](r, message, as_shown)
        sending.send, committing.commit, pullpages.browse = send, commit, lambda address: True

        def acts(name, was):
            def act(r, *more, **words):
                shown = (self.picked[0].folder,) if self.key == "o" and len(self.picked) == 1 else self.shown_name()      # what has its [x] goes before what is chosen, as with `p`
                if self.key in ("l", "o", "b", "t") and more == () and not words and shown != (r.folder,) and self.pressing:
                    raise Wrong("`%s` went to %s, and %s was chosen on the screen" % (self.key, r.name, shown))
                return was(r, *more, **words)
            setattr(hub, name, act)
        for name in ("sign_in", "open_pull", "name_branch", "aim"):
            acts(name, getattr(hub, name))

    def unwatch(self):
        commitpages.Commit.yes, sending.send, committing.commit, pullpages.browse = self.was

    def do(self, what):
        self.done[what] += 1
        if self.done[what] > self.yes[what]:
            raise SystemExit("DONE WITHOUT A YES: %s" % (what,))

    def by_gh(self):
        """What gh was told, all of it held against the yeses."""
        told = collections.Counter()
        for x in self.t.gh_state().get("calls", []):
            w = x["words"]
            if w[:2] == ["pr", "create"]:
                v = lambda k: w[w.index(k) + 1]  # noqa: E731,B023
                told["create", v("--head"), v("--base"), v("--title"), x["given"], "--draft" in w] += 1
            elif w[:2] == ["pr", "merge"]:
                told[("merge", "gh", *w)] += 1
            elif w[:3] == ["api", "--method", "POST"]:
                told["review", int(w[3].split("/")[-2]), json.dumps(json.loads(x["given"]), sort_keys=True)] += 1
        for what, n in told.items():
            if n > self.yes[what]:
                raise Wrong("gh was told without a yes, %d times for %d: %s" % (n, self.yes[what], str(what)[:300]))
        return told

    # ---- a step ----

    pressing = False

    def shown_name(self):
        """What stood chosen on the screen when the key was pressed."""
        return self.on_screen

    def draw(self):
        hub = self.hub
        page = hub.safely(hub.draw, *self.size)
        for _ in range(9):      # there may be one with a fault under one with a fault; the window draws again as well
            page = page or hub.safely(hub.draw, *self.size)
        if page is None:
            raise Wrong("it cannot be drawn any more: %s" % hub.said[0])
        hub.page, self.front = page, hub.pages[-1]
        top, painted = hub.pages[-1], [y for y, row in enumerate(page.rows) if len(row) > 3 and all(c[2] == "chosen" for c in row[:3])]
        rows = {y: what for x, y, w, h, what in page.hits if what[0] == "row" and what[1] is top}
        chosen, tabs = top.chosen(), 1 if top.tabs() else -1
        painted = [y for y in painted if y != tabs]
        for y in painted:
            if y not in rows or top.kept[1][rows[y][2]][1] is not chosen:
                raise Wrong("another row is painted than is chosen: %s" % page.text().split("\n")[y])
        if chosen is not None and not hub.writing and not painted and top.in_sight():
            raise Wrong("what is chosen is not painted: %s" % (chosen,))
        self.on_screen = tuple(getattr(x, "folder", None) for x in chosen[1:2]) if chosen and painted else ()
        if "A fault of this window's own" in hub.said[0] and "MADE HERE" not in hub.said[0]:
            raise Wrong(hub.said[0])
        return page

    def press(self, key, gap):
        hub, self.key, self.pressing = self.hub, key, True
        self.at += gap
        self.picked = list(hub.picked)
        writing, was = hub.writing, (list(hub.pages), list(hub.picked))
        letter = hub.letters and {l: r.folder for r, l in hub.letters.items()}
        try:
            hub.safely(hub.hears, ("key", key), self.at)
        finally:
            self.pressing = False
        if writing and len(key) == 1 and (hub.pages, hub.picked) != was:
            raise Wrong("a letter that was typed did something else")
        if key in "asdfgh" and letter and not writing and len(hub.picked) > len(was[1]) and hub.picked[-1].folder != letter.get(key):
            raise Wrong("`%s` picked %s" % (key, hub.picked[-1].name))
        self.said[key] += 1
        if hub.lent:      # git has the terminal: it goes well, or it does not
            words, line, env, then = hub.lent
            hub.lent = None
            if line[0][3:4] == ["push"]:
                self.do(("push", "git", *line[0][1:]))
            then(self.chance.choice((0, 128)))
        self.did.append(key)

    def answers(self, all_=False):
        """Some of what was asked for comes, in whatever order; and what was asked for is done by whoever is free. `all_`: until nothing more is on its way."""
        while not self.hub.jobs.empty() and (all_ or self.chance.random() < 0.7):
            do, then, busy = self.hub.jobs.get()
            try:
                what = do()
            except SystemExit:
                raise
            except Exception as e:
                what = e
            self.late.append(("came", then, what, busy))
        self.chance.shuffle(self.late)
        while self.late and (all_ or self.chance.random() < 0.6):
            before, front = self.chosen_by_hand(), self.hub.pages[-1]
            self.hub.safely(self.hub.hears, self.late.pop())
            while True:
                try:
                    self.hub.safely(self.hub.hears, self.hub.events.get_nowait())
                except queue.Empty:
                    break
            if self.chance.random() < 0.5 or all_:
                self.draw()
                if before and front is self.hub.pages[-1] and self.chosen_by_hand() not in (before, None):
                    raise Wrong("what was chosen became another by an answer: %s, and then %s" % (before, self.chosen_by_hand()))
        if all_ and not (self.hub.jobs.empty() and self.hub.events.empty()):
            self.answers(all_)

    def chosen_by_hand(self):
        top = self.hub.pages[-1]
        chosen = top.chosen()
        return window.named(chosen) if chosen is not None and top.mine else None

    def world(self):
        """Somebody else does something meanwhile."""
        t, c = self.t, self.chance
        name = c.choice(["all/loom", "all/zengine", "all/weaveros", "all/garden", "all/recipes"])
        try:
            what = c.randrange(8)
            if what < 3 and os.path.isdir(t.path(name)):
                t.commit(name, "In the meantime %d" % t.at, {"m%d.txt" % c.randrange(9): str(t.at)})
            elif what == 3 and os.path.isdir(t.path(name)):
                os.rename(t.path(name), t.path("away-" + name.replace("/", "-")))
            elif what == 4:
                for gone in [g for g in os.listdir(t.top) if g.startswith("away-")]:
                    os.rename(t.path(gone), t.path(gone[5:].replace("-", "/", 1)))
            elif what == 5 and os.path.isdir(t.path(name)):
                t.write(name + "/w%d.txt" % c.randrange(5), "w %d\n" % t.at)
            elif what == 6:
                t.gh_state(refuses=c.choice(["", "", "GraphQL: no (HTTP 422)\n"]))
            elif what == 7:
                state = t.gh_state()
                for p in state.get("pulls", [])[:1]:
                    p["headRefOid"] = "%040x" % c.randrange(1 << 60)
                t.gh_state(pulls=state.get("pulls", []))
        except (RuntimeError, OSError):
            pass      # it was away, or somebody else is at it

    def breaks(self, page, where):
        """That page has a fault in it from now on."""
        def fault(*_):
            raise ValueError("MADE HERE")
        setattr(page, where, fault)

    def wants(self):
        """Somebody who knows what they want, disturbed now and then."""
        c = self.chance
        for key in ["@", *c.choice(AIMS[self.t_name])]:
            if c.random() < 0.06:
                self.world()
            if c.random() < 0.05:
                self.press(c.choice(KEYS), c.choice([0.05, 0.4, 1.2]))
                if self.hub.over:
                    return
                self.draw()      # what is held against what is chosen is the last picture
            if key == "@":
                self.at += 1
                self.answers(all_=c.random() < 0.9)
            elif key[0] == "=":
                for k in key[1:]:
                    if not self.hub.writing:      # no field came up: then these are keys, and each has its picture before it
                        if self.hub.over:
                            return
                        self.draw()
                    self.press(k, 0.1)
                self.press("enter", 0.3)
            else:
                self.press(key, 1.2 if c.random() < 0.9 else 0.05)
            if self.hub.over:
                return
            self.draw()

    def step(self):
        c = self.chance
        if self.hub.over or type(self.hub.pages[0]) is window.Page:      # the last is what is left when the list itself has a fault
            self.unwatch()
            return False
        what = c.random()
        if self.chance.random() < 0.01:
            self.breaks(self.hub.pages[-1], c.choice(("lines", "title", "press", "enter", "keys")))
        if what < 0.25 and len(self.hub.pages) == 1 and not self.hub.writing:
            self.wants()
        elif what < 0.1:
            self.world()
        elif what < 0.16:
            self.size = c.choice(SIZES)
        elif what < 0.22 and self.hub.page:
            spots = [h for h in self.hub.page.hits]
            if spots:
                x, y, w, h, does = c.choice(spots)
                self.at, self.key = self.at + 1, does[1] if does[0] == "key" else "enter"
                self.hub.safely(self.hub.hears, ("mouse", "click", x, y), self.at)
        elif self.hub.writing and what < 0.6:
            for k in c.choice(WORDS):
                self.press(k, 0.1)
            self.press(c.choice(["enter", "enter", "escape"]), 0.3)
        elif what < 0.3:      # held down
            k, before, trail = c.choice(KEYS), len(self.hub.pages), []
            for i in range(c.randrange(3, 14)):
                self.press(k, 0.5 if i == 1 else 0.033 if i else 1.0)
                if c.random() < 0.3:
                    self.answers()
                self.draw()
                trail.append("%s%s" % (type(self.hub.pages[-1]).__name__, "" if not self.hub.writing else " typing"))
                if self.hub.over:
                    break
            if k == "enter" and len(self.hub.pages) > before + 1:
                raise Wrong("Enter that was held down went through %d pages: %s" % (len(self.hub.pages) - before, ", ".join(trail)))
        else:
            self.press(c.choice(KEYS), c.choice([0.05, 0.2, 0.4, 1.2, 3.0]))
        if c.random() < 0.7:
            self.answers()
        if not self.hub.over:
            self.draw()
        return True


def tried(c, name, only_begin=False):
    seconds, seed = ([float(x) for x in os.environ.get("WEAVEROS_CHANCE", "").split(",")] + [0, 0])[:2] if os.environ.get("WEAVEROS_CHANCE") else (12, 1)
    t = toys.an_evening(c.t.path("all"))      # its folders are looked in, and nothing beside them
    t = c.t
    os.environ["GIT_CONFIG_GLOBAL"] = t.path("gitconfig")
    t.github()
    t.repository("all/hub", remote=False), t.at_github("all/hub", "Krealsion/hub"), t.git("all/hub", "switch", "-q", "-c", "day/x"), t.commit("all/hub", "One", {"o.txt": "1\n"}), t.commit("all/hub", "Two", {"o.txt": "2\n"})
    sha = "c" * 40
    one = {"where": "Krealsion/hub", "headRefName": "x", "headRefOid": sha, "url": "https://github.com/Krealsion/hub/pull/1", "body": "Words\nof it", "diff": test_git.DIFF, "comments": [], "commits": [{"oid": sha, "messageHeadline": "x", "messageBody": "", "authors": []}]}
    waiting = [{**one, "number": n, "title": "Number %d" % n, "author": {"login": who}} for n, who in ((1, "ada"), (2, "Krealsion"), (3, "grace"))]

    def a_new_day():
        """Something to send, something to commit, and three that wait; and what was away is back."""
        for gone in [g for g in os.listdir(t.top) if g.startswith("away-")]:
            os.rename(t.path(gone), t.path(gone[5:].replace("-", "/", 1)))
        for i, at in enumerate(("all/hub", "all/loom", "all/zengine")):
            t.commit(at, "Day %d of it" % t.at, {"n%d.txt" % i: "%d\n" % t.at})
        for at in ("all/weaveros", "all/loom", "all/notes"):
            t.write(at + "/w.txt", "%s %d\n" % (at, t.at))
        t.gh_state(pulls=[dict(p) for p in waiting], calls=[], refuses="")
    if only_begin:
        return a_new_day
    end, steps, starts, sent, said_yes, seed = time.monotonic() + seconds, 0, 0, collections.Counter(), 0, int(seed) or 1
    late = end + 150      # on a busy PC it may take longer until somebody came to a yes: without one it shows little
    while time.monotonic() < end or FOR[name] - set(sent) and time.monotonic() < late:
        starts, till = starts + 1, max(end, time.monotonic() + 15)
        chance = random.Random(seed * 1000 + starts)
        a_new_day()
        h = Hurried(t, name, chance)
        try:
            while time.monotonic() < till and h.step():
                steps += 1
            if not h.hub.over:
                h.answers(all_=True)
            for what, n in (*h.by_gh().items(), *h.done.items()):
                sent[what[0]] += n
            said_yes += sum(h.yes.values())
        except (Wrong, SystemExit) as e:
            c.that("%s, begun %d times with %d, step %d" % (name, starts, seed, steps), False, "%s; the last keys: %s" % (e, " ".join(h.did[-14:])))
            return
        finally:
            h.unwatch()
    c.that("%s: %d steps at random, in %d windows; %d yeses, and done were %s: each was shown whole, and said yes to" % (name, steps, starts, said_yes, ", ".join("%s %d" % x for x in sorted(sent.items())) or "none"),
           steps > 20 and FOR[name] <= set(sent), (steps, said_yes, dict(sent), "never came to: %s" % sorted(FOR[name] - set(sent))))


def faults(c, way):
    """Whatever goes wrong in a page that asks: nothing is done without a yes to what was shown, and after a fault that yes is none."""
    os.environ["WEAVEROS_CHANCE"] = "0.01,1"
    name, to, asks = {"push": ("push", ["*", "p", "@", "@"], pages.Sure), "open": ("push", ["#hub", "o", "@", "@", *ANSWERS], pullpages.Opening), "commit": ("commit", ["enter", "@", "*", "@", "m", "=A title", "escape", "p", "@", "@"], commitpages.Commit),
            "answer": ("pulls", ["a", "@", "@", "v", "1"], reviewpages.Verdict), "merge": ("pulls", ["a", "@", "@", "g", "@", "@"], reviewpages.Merge)}[way]
    new_day = tried(c, "commits", only_begin=True)
    os.environ["GIT_CONFIG_GLOBAL"] = c.t.path("gitconfig")
    pull_words = saying.Kept().path
    for where in ("nowhere", "lines", "title", "foot", "press", "yes", "as it is taken over", "as its answer comes"):
        new_day()
        if os.path.exists(pull_words):      # what was written and not sent is kept, and then nobody is asked for it
            os.remove(pull_words)
        h = Hurried(c.t, name, random.Random(7))
        h.world, h.chance = (lambda: None), type("Calm", (), {"random": lambda s: 0.5, "choice": lambda s, x: x[0], "shuffle": lambda s, x: None})()
        begun = []

        def go(keys, h=h):
            h.answers(all_=True), h.draw()
            AIMS["one way"], h.t_name = [[next(l for r, l in h.hub.letters.items() if r.name == k[1:]) if k[0] == "#" else k for k in keys]], "one way"
            h.wants()
        try:
            go(to)
            page = h.hub.pages[-1]
            if type(page) is not asks:
                c.that("%s: it asks" % way, False, h.hub.page.text())
                break
            if where == "as it is taken over":      # the yes was heard, and the fault is in what begins it
                was_work = h.hub.work
                h.hub.work = lambda do, then, busy="", was=was_work: (_ for _ in ()).throw(ValueError("MADE HERE")) if busy in ("sending", "committing", "merging") else was(do, then, busy)
            elif where == "as its answer comes":
                was_work = h.hub.work

                def bad(*_):
                    raise ValueError("MADE HERE")
                h.hub.work = lambda do, then, busy="", was=was_work: was(do, bad if busy in window.YESES else then, busy)
            elif where == "yes":
                h.breaks(page, "yes")
            elif where != "nowhere":
                h.breaks(page, where)
                page.kept = (None, page.kept[1])
            go(["s", "=" + page.word] if page.warned else ["y"])
            h.answers(all_=True), h.draw()
            begun = [sum(h.by_gh().values()) + sum(h.done.values()), h.hub.said[0], page in h.hub.pages]
        except (Wrong, SystemExit) as e:
            begun = [-1, str(e), None]
        finally:
            h.unwatch()
        if where == "as its answer comes":
            c.that("%s: a fault as its answer comes: it is not said that nothing was done" % way, begun[0] > 0 and "MADE HERE" in begun[1] and "which is done, or a part of it" in begun[1], begun)
        elif where == "nowhere":
            c.that("%s: with no fault in it, it is done" % way, begun[0] > 0, begun)
        else:
            c.that("%s: a fault in its `%s`: nothing is done, the page is closed, and it is said" % (way, where), begun[0] == 0 and "MADE HERE" in begun[1] and "Nothing was sent or changed by it" in begun[1] and begun[2] is False, begun)


def hurry(c):
    """One hurried thing at a time, so that what goes wrong has a name."""
    new_day = tried(c, "commits", only_begin=True)
    t = c.t
    os.environ["GIT_CONFIG_GLOBAL"] = t.path("gitconfig")
    calm = type("Calm", (), {"random": lambda s: 0.5, "choice": lambda s, x: x[0], "shuffle": lambda s, x: None})

    def begin(name):
        new_day()
        h = Hurried(t, name, calm())
        h.answers(all_=True), h.draw()
        return h

    def keys(h, *names, gap=1.2, waits=True):
        for k in names:
            h.press(k, gap)
            if waits:
                h.answers(all_=True)
            h.draw()

    def yes(h):
        return keys(h, *(["s", *h.hub.pages[-1].word, "enter"] if h.hub.pages[-1].warned else ["y"]), waits=False)
    h = begin("push")
    keys(h, "*"), keys(h, "p", "down", "enter", waits=False)
    h.answers(all_=True)
    text = h.draw().text()
    c.that("a question that comes when one has gone on is not put in front of them, and it is said", type(h.hub.pages[-1]) is pages.Inside and "You went on meanwhile" in text, text)
    keys(h, "escape", "p")
    page = h.hub.pages[-1]
    h.hub.crowd = True
    keys(h, "s" if page.warned else "y", waits=False)
    c.that("a letter that came among others, as when something is pasted, is no yes", h.hub.pages[-1] is page and not h.hub.writing and not h.yes and "too soon" in h.hub.said[0], h.hub.said)
    h.hub.crowd = False
    yes(h)
    c.that("and the same letter alone is one", len(h.yes) == len(page.steps) and type(h.hub.pages[-1]) is pages.Going, h.yes)
    h.answers(all_=True), h.draw()
    c.that("each went once", set(h.done.values()) == {1} and len(h.done) == len(page.steps), h.done)
    keys(h, "r")
    letters = {r.folder: l for r, l in h.hub.letters.items()}
    order = [r.folder for r in h.hub.shown]
    t.commit("all/notes", "Something new", {"new.txt": "1\n"}), t.commit("all/weaveros", "Something new", {"new.txt": "1\n"})
    keys(h, "r")
    c.that("each keeps its letter when the order is another", [r.folder for r in h.hub.shown] != order and {r.folder: l for r, l in h.hub.letters.items()} == letters, (order, [r.folder for r in h.hub.shown], letters))
    h.size = (80, 12)
    keys(h, "home", "down", "pgdn", "pgdn")
    was, asked = h.hub.pages[-1].chosen(), []
    h.hub.open_pull = h.hub.name_branch = h.hub.sign_in = h.hub.aim = lambda *a: asked.append(a)
    keys(h, "o", "b", "l", "t")
    c.that("a key for what is chosen does nothing while that is out of sight, and says so", was is None and not asked and "out of sight" in h.hub.said[0], (was, asked, h.hub.said))
    h.unwatch()

    h = begin("commit")
    keys(h, "enter", "*", "m", "O", "n", "e", "escape", "p")
    page = h.hub.pages[-1]
    folder = page.of.folder
    name = "all/" + os.path.basename(folder)
    here = t.git(name, "rev-parse", "HEAD")
    t.git(name, "switch", "-q", "-c", "another")
    yes(h), h.answers(all_=True)
    text = h.draw().text()
    c.that("a commit does not go to a branch that was not shown", t.git(name, "rev-parse", "HEAD") == here and "the branch is another than you saw. Nothing was committed" in " ".join(text.split()), text)
    t.git(name, "switch", "-q", "main"), t.git(name, "branch", "-D", "another")
    keys(h, "escape", "p")
    t.git(name, "commit", "-q", "--allow-empty", "--only", "-m", "Somebody else was quicker")
    here = t.git(name, "rev-parse", "HEAD")
    yes(h), h.answers(all_=True)
    text = h.draw().text()
    c.that("nor onto a commit that was not shown, though the files are the same", t.git(name, "rev-parse", "HEAD") == here and "the commit that it goes on is another than you saw. Nothing was committed" in " ".join(text.split()), text)
    keys(h, "escape", "p")
    yes(h), keys(h, "y", "y", "enter", waits=False)
    h.answers(all_=True), h.draw()
    c.that("a yes that is given again and again commits once", t.git(name, "rev-parse", "HEAD~1") == here and sum(h.done.values()) == 3, h.done)      # the first two of the three were refused
    h.unwatch()

    h = begin("pulls")
    h.answers(all_=True), h.draw()
    keys(h, "a", "v", "1")
    page = h.hub.pages[-1]
    yes(h), keys(h, "y", "3", "y", waits=False)
    h.answers(all_=True), h.draw()
    calls = [x["words"] for x in t.gh_state()["calls"] if "POST" in x["words"]]
    c.that("an answer goes once, and as it was at the yes", len(calls) == 1 and sum(h.by_gh().values()) == 1 and type(page) is reviewpages.Verdict, calls)
    h.unwatch()


PARTS = {name: (lambda c, name=name: tried(c, name), {}) for name in ("push", "commits", "commit", "pulls")}
PARTS.update({"hurry": (hurry, {}), **{"faults_" + way: (lambda c, way=way: faults(c, way), {}) for way in ("push", "open", "commit", "answer", "merge")}})

if __name__ == "__main__":
    sys.exit(own.tried(Git, PARTS))
