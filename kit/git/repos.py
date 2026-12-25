"""repos: your repositories: what each has that was not sent yet, and the sending of it.

    python kit/git/repos.py push               a window: pick what is to go, look at it, and send it after one yes
    python kit/git/repos.py commits            the same view, to look at: the commits, the files, the changes
    python kit/git/repos.py commit             what is changed and in no commit yet, and the commit of it after one yes
    python kit/git/repos.py pulls              the pull requests that are open: to read, to answer at their rows, and to merge
    python kit/git/repos.py push --plain       all that would be done, as text, and nothing is

Repositories are found in the folders that are named with `+` or `--in <folder>`, which are kept, and where this is
started. `push` and `commits` in WeaverOS's terminal are this, in a tab. It takes Python and git, and nothing else.
"""
import argparse
import json
import os
import re
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path[:0] = [HERE, os.path.join(HERE, "..")]
import looks as looking  # noqa: E402
import pages  # noqa: E402
import pulls  # noqa: E402
import repository as repo  # noqa: E402
import sending  # noqa: E402
import system  # noqa: E402
from screen.words import plain  # noqa: E402
from window import Window  # noqa: E402


class Kept:
    """What is kept of it: the folders that are looked in, and repositories that are named one by one."""

    def __init__(self, path=None):
        data = os.environ.get("WEAVEROS_DATA") or os.path.join(os.path.expanduser("~"), ".weaveros")
        self.path = path or os.path.join(data, "git", "repositories.json")
        self.folders, self.repositories, self.wrong = [], [], ""
        try:
            with open(self.path, encoding="utf-8-sig") as f:
                said = json.load(f)
            self.folders, self.repositories = ([x for x in said.get(k, []) if isinstance(x, str)] for k in ("folders", "repositories"))
        except FileNotFoundError:
            pass
        except (OSError, ValueError, AttributeError, TypeError, RecursionError) as e:
            self.wrong = "%s cannot be read, and is left as it is: %s" % (self.path, e)

    def add(self, folder):
        if self.wrong:
            return
        if folder not in self.folders:
            self.folders.append(folder)
            system.made_private(self.path, json.dumps({"folders": self.folders, "repositories": self.repositories}, indent=2) + "\n")


def mails_of(r):
    """The person's mails, by which their commits are known: what git writes in this repository."""
    return {m.lower() for m in r.settings.get("user.email", []) if m} | ({os.environ["GIT_AUTHOR_EMAIL"].lower()} if os.environ.get("GIT_AUTHOR_EMAIL") else set())


class Hub(Window):
    """The repositories, and what is known of each."""

    def __init__(self, name, folders, repositories=(), kept=None):
        super().__init__(name)
        self.folders, self.named, self.kept_in = list(folders), list(repositories), kept
        self.all, self.shown, self.picked, self.letters = [], [], [], {}
        self.once_again, self.closed = False, []      # `closed`: why a folder that is kept cannot be looked into
        self.since, self.since_when, self.asked_last = "", 0, time.monotonic()
        self.looks, self.asking, self.first, self.looking, self.pc = {}, set(), {}, False, looking.ThisPC()
        self.pull_letters = {}
        self.places, self.no_gh, self.me = {}, "", ""      # what is open in each at GitHub, why nobody can be asked, and who asks
        self.opened = {}      # {folder: (where, number)} of the pull requests that were opened from here
        import reviewpages      # here, as that is made of pages.py
        self.lists = [pages.List(self), reviewpages.Open(self)]      # `push` has both, one behind the other
        self.push(self.lists[1 if name == "pulls" else 0])

    # ---- finding and looking ----

    def begin(self):
        self.look_again()

    def look_again(self):
        if self.looking:      # what changed since that began would not be seen: once more, when it is through
            self.once_again = True
            return
        self.looking, self.once_again, was = True, False, [r.folder for r in self.picked]

        def found():
            out, self.closed = folders_of(self), [why for f in self.folders for why in [repo.cannot_look(f)] if why]
            if self.since:
                self.since_when = self.understood(self.since, out)
            return out

        def then(folders):
            if isinstance(folders, Exception):
                self.looking = False
                self.say(folders, "bad", 60)
                if self.since:      # those words were no time; without them there is something to see
                    self.since = ""
                    self.look_again()
                return None
            self.waiting, self.all, self.looks, self.asking, self.first = len(folders), [], {}, set(), {}
            for f in folders:
                self.work(lambda f=f: self.look_at(f), lambda r: self.looked(r, was))
            if not folders:
                self.looking, self.shown = False, []
        self.work(found, then, busy="looking")

    def look_at(self, folder):
        r = repo.Repository(folder).look()
        if self.since and not r.wrong:
            r.count_since(self.since)
        return r

    @staticmethod
    def understood(said, folders):
        """The time that these words mean; 0 when they are a commit of one of these repositories; Wrong when they are neither."""
        for f in folders:
            try:
                if re.fullmatch(r"[\w./@{}^~-]+", said) and repo.git(f, "rev-parse", "-q", "--verify", said + "^{commit}", well=(0, 1, 128)).strip():
                    return 0
            except repo.Wrong:
                continue
        for f in folders:      # git tells the time only in a repository
            if not repo.Repository(f).look().wrong:
                return repo.meant_by(f, said)
        return 0

    def ask_since(self):
        def then(said):
            if said.strip():
                try:
                    self.understood(said.strip(), [r.folder for r in self.shown])
                except repo.Wrong as e:
                    return self.say(e, "ask", 30)
            self.since, self.writing = said.strip(), None
            return self.look_again()
        self.writing = pages.Typing(self, "since when: a time like `9 hours ago` or `yesterday`, or a commit. Nothing: since each was last sent", "shows it", pages.Line(self.since, many=False), then)

    def looked(self, r, was):
        self.waiting -= 1
        if isinstance(r, Exception):
            self.say(r, "bad")
        else:
            self.all.append(r)
        if self.waiting:
            return None
        # All are here: they stand in one order now, and each keeps its letter, whatever is heard of them after this.
        self.looking = False
        self.order()
        if self.once_again:
            self.picked = [r for r in self.all if r.folder in was and not sending.cannot(r)]
            return self.look_again()
        if self.name == "pulls":
            return self.ask_places()
        self.picked = [r for r in self.all if r.folder in was and not sending.cannot(r)]
        if self.name == "push":
            self.ask_places()
        for r in self.all:
            if r.remote and r.branch and r.sha and not r.wrong and not self.since and self.name != "commit":
                self.ask(r)
            else:
                self.look_through(r)
        return None

    def order(self):
        def rank(r):
            if self.name != "push":
                return 0 if (r.loose if self.name == "commit" else r.commits) else 1 if r.wrong else 2
            return 0 if not sending.cannot(r) else 1 if r.commits or r.behind or r.wrong or r.holds else 2 if r.loose else 3
        self.all.sort(key=lambda r: (rank(r), r.name.lower(), r.folder.lower()))
        self.shown = list(self.all)
        letters = pages.LETTERS if self.name != "commits" else pages.LETTERS.replace("s", "")
        had = {r.folder: l for r, l in self.letters.items()}      # who has a letter keeps it: a key may be on its way already
        free = [l for l in letters if l not in [had.get(r.folder) for r in self.shown]]
        self.letters = {r: l for r in self.shown for l in [had.get(r.folder) or (free.pop(0) if free else "")] if l}
        self.version += 1

    def ask(self, r):
        self.asking.add(r)

        def then(what):
            self.asking.discard(r)
            if isinstance(what, Exception):
                r.not_asked = str(what)
            if sending.cannot(r) and r in self.picked:
                self.picked.remove(r)
                self.say("%s is not picked any more: %s" % (r.name, sending.cannot(r)), "ask", 30)
            self.look_through(r)
        self.work(lambda: r.ask(time.time()), then, busy="asking")

    def look_through(self, r):
        if self.name == "push" and r.commits and not r.wrong and r.remote and r.behind >= 0:
            self.work(lambda: looking.through(r, mails_of(r), self.pc), lambda found: self.looks.__setitem__(r, [looking.Look("it was not looked at", str(found), grave=True)] if isinstance(found, Exception) else found), busy="looking through the commits")

    def other_list(self):
        """From what is to be sent to the pull requests that are open, and back."""
        i = self.lists.index(self.pages[0])
        self.pages[0] = self.lists[1 - i]
        self.version += 1

    def two_lists(self):
        """What stands over both lists of `push`."""
        n, m = len([r for r in self.shown if r.commits and not r.wrong]), sum(len(x) for x in self.places.values() if isinstance(x, list))
        return ["To send" + (" %d" % n if n else ""), "Pull requests" + (" %d" % m if m else "")]

    def pulls_of(self, r):
        """The open ones of the place that this repository goes to."""
        found = self.places.get(pulls.place(r)) if r.remote and not r.wrong else None
        return found if isinstance(found, list) else []

    def tick(self):
        """What goes on by itself elsewhere is looked at now and then: the checks of a pull request, or a place that somebody makes just now."""
        now = time.monotonic()
        if self.pages and hasattr(self.pages[-1], "look_on") and not self.writing:
            self.pages[-1].look_on(now)
        if now - self.asked_last > 10 and "sending" not in self.busy and self.pages and not isinstance(self.pages[-1], (pages.Sure, pages.Going)):
            self.asked_last = now
            for r in self.shown:
                if r.missing and r not in self.asking:
                    self.ask_missing(r)

    def ask_missing(self, r):
        def then(what):
            self.asking.discard(r)
            if not r.missing and not isinstance(what, Exception):
                self.say("%s has a place now, at %s" % (r.name, repo.shown_address(r.address)), "good", 30)
                self.look_through(r)
        self.asking.add(r)
        self.work(lambda: r.ask(time.time()), then)

    # ---- picking ----

    def letter(self, r):
        return self.letters.get(r, " ")

    def by_letter(self, key):
        return next((r for r, l in self.letters.items() if l == key), None)

    def pick(self, r):
        why = sending.cannot(r)
        if r in self.picked:
            self.picked.remove(r)
        elif why:
            return self.say("%s: %s" % (r.name, why), "ask", 30)
        else:
            self.picked.append(r)
        self.version += 1
        return None

    def aim(self, r):
        """The next of its remotes."""
        r.aim(r.remotes[(r.remotes.index(r.remote) + 1) % len(r.remotes)] if r.remote else r.remotes[0])
        r.count()
        self.looks.pop(r, None)
        self.version += 1
        if r in self.picked and sending.cannot(r):
            self.picked.remove(r)
        self.say("%s goes to %s now, in this window: %s" % (r.name, r.remote, repo.shown_address(r.address)))
        self.ask(r)

    def name_branch(self, r):
        """Another name for the branch there, for this time."""
        def then(said):
            try:
                r.name_there(said.strip())
            except repo.Wrong as e:
                return self.say(e, "ask", 30)
            self.writing = None
            self.version += 1
            self.looks.pop(r, None)
            if r in self.picked and sending.cannot(r):
                self.picked.remove(r)
            self.look_through(r)
            return self.say("%s goes to the branch %s there, this time%s" % (r.name, r.to, ", which is new" if r.fresh else ""))
        self.writing = pages.Typing(self, "the branch of %s at %s" % (r.name, repo.shown_address(r.address)), "sends it to that", pages.Line(r.to, many=False), then)

    def sign_in(self, r):
        """Git asks the person itself, for a line that only looks."""
        words = ["git", "-C", r.folder, "ls-remote", "--heads", "--", r.place]
        self.lent = "This only asks what is there. Git wants you to sign in for it; nothing of what you type is seen or kept by this window.", ([shutil.which("git"), *words[1:]], sending.as_typed(words)), repo.environment(asks=True), lambda code: self.ask(r)

    def name_folder(self):
        def then(said):
            folder = os.path.abspath(os.path.expanduser(said.strip().strip('"')))
            why = repo.cannot_look(folder) if said.strip() else "that has no name"
            if why:
                return self.say(why[0].upper() + why[1:], "ask", 30)
            self.writing = None
            if self.kept_in:
                self.kept_in.add(folder)
            if folder not in self.folders:
                self.folders.append(folder)
            return self.look_again()
        pages.ask_folder(self, then)

    def commit_page(self, r):
        import commitpages      # here, as that is made of pages.py
        return commitpages.Committing(self, r.folder)

    # ---- the review of one ----

    def ask_places(self):
        """What is open in each of the repositories, by gh."""
        import reviewing
        import reviewpages
        had, self.places = self.places, reviewpages.places_of(self.all)
        if not self.places:
            return
        self.places.update({k: v for k, v in had.items() if k in self.places})      # what was heard last stands until it is heard anew

        def then(why):
            self.no_gh = str(why) if why else ""
            if self.no_gh:
                return
            self.work(reviewing.me, lambda who: setattr(self, "me", who if isinstance(who, str) else ""))
            for where in self.places:
                self.work(lambda where=where: reviewing.open_ones(where), lambda found, where=where: self.places.__setitem__(where, found), busy="asking")
        self.work(pulls.ready, then, busy="asking")

    def once_more(self, one, quiet=False):
        import reviewing

        def then(p):
            if isinstance(p, Exception):
                return self.say(p, "bad", 60)
            new = p.sha != one.p.sha
            one.p, one.got = p, {}
            one.version += 1
            if quiet and not new:
                return None
            return self.say("something was added to it: it ends with %s now" % p.sha[:9] if new else "nothing was added to it", "ask" if new else "good")
        self.work(lambda: reviewing.once_more(one.p), then, busy="asking")

    def moved(self, one, asked, e):
        """Something was added to one since it was looked at: that is shown, and nothing was done."""
        one.p, one.got = e.now, {}
        one.version += 1
        self.pages = [p for p in self.pages if p is not asked]
        self.say(e, "bad", 60)

    def answer(self, asked):
        """A verdict, and the remarks with it."""
        import reviewing
        p = asked.of.p
        one, verdict, words, remarks = asked.of, asked.verdict, asked.of.words, [reviewing.Remark(x.path, x.row, x.side, x.said) for x in asked.of.remarks]      # as they stand there now

        def then(what):
            asked.doing = False
            if isinstance(what, reviewing.Moved):
                return self.moved(one, asked, what)
            if isinstance(what, Exception):
                return self.say("NOT SENT: %s\n%s" % (reviewing.in_words(str(what)), what), "bad", 120)
            sent = [(x.path, x.row, x.side, x.said) for x in remarks]
            one.remarks = [x for x in one.remarks if (x.path, x.row, x.side, x.said) not in sent]      # what was written meanwhile stays
            one.words, one.got = one.words if one.words != words else "", {}
            one.keep()
            if asked in self.pages:
                self.pages.remove(asked)
            self.once_more(one, quiet=True)
            return self.say("sent to #%d: %s" % (one.p.n, reviewing.VERDICTS[verdict]), "good", 30)
        self.work(lambda: reviewing.send_review(p, verdict, words, remarks), then, busy="sending")

    def merge(self, one):
        """Puts together what one has to know before it is in."""
        import reviewing
        import reviewpages

        def make():
            p, commits = reviewing.once_more(one.p), reviewing.commits_of(one.p)
            if p.sha != one.p.sha:
                raise reviewing.Moved(p)
            shas, named = {c[0] for c in commits}, []
            for r in self.all:
                if not r.wrong and r.sha:
                    named += [("%s, in %s," % (r.name, where), sha) for sha, where in r.names().items() if sha in shas]
            return p, commits, named
        was = self.here()

        def then(what):
            if isinstance(what, reviewing.Moved):
                return self.moved(one, None, what)
            if isinstance(what, Exception):
                return self.say("NOT DONE: %s" % what, "bad", 60)
            if self.went_on(was, "whether to merge #%d" % one.p.n):
                return None
            one.p = what[0]
            return self.push(reviewpages.Merge(self, one, *what))
        self.work(make, then, busy="looking")

    def put_in(self, asked):
        import reviewing
        p, one, way, delete = asked.p, asked.of, asked.way, asked.delete

        def then(what):
            asked.doing = False
            if isinstance(what, reviewing.Moved):
                return self.moved(one, asked, what)
            if isinstance(what, Exception):
                return self.say("NOT MERGED: %s\n%s" % (reviewing.in_words(str(what)), what), "bad", 120)
            one.drafts.keep(p, [], "")
            here = [r for r in self.all if any(pulls.place_of(r, x) == p.where for x in r.remotes)]
            self.pages = [x for x in self.pages if x is not asked and x is not one]
            for page in self.pages:      # who shows that one, or the way of several, learns of it
                if hasattr(page, "is_in"):
                    page.is_in(p)
            self.ask_places()
            return self.say("#%d is in %s now.%s" % (p.n, p.base, "".join(" `git -C %s pull --ff-only` brings it here, on that branch." % sending.as_typed([r.folder]) for r in here[:1])), "good", 60)
        self.work(lambda: reviewing.merge(p, way, delete), then, busy="merging")

    # ---- a pull request ----

    def open_pull(self, r, branch=None, base=None, kept=None):
        """Puts one together, for a branch of its own, and shows all of it. `kept`: one whose words are kept."""
        import pullpages      # here, as that is made of pages.py
        if not pulls.place(r):
            return self.say("Pull requests are opened at GitHub from here, and %s goes to %s" % (r.name, repo.shown_address(r.address) or "no place yet"), "ask", 30)

        def make():
            new, into, commits = pulls.of_main(r, base)
            have = [new.heads[into]]
            if not commits:
                raise repo.Wrong("all of it is in %s there already" % into)
            title, words = (kept.subject, kept.words) if kept else pulls.begun(new, commits)
            # One that is open from these very commits, or from those before them: another one would be opened for the same.
            on = None if kept and not kept.on else next((p for p in self.pulls_of(r) if new.known(p.sha) and new.in_it(p.sha)), None)
            if on and on.sha == new.sha:
                return on
            new.name_there(on.head if on else branch or (new.branch if new.branch and new.branch != into else pulls.slug(title)))
            found = looking.through(new, mails_of(new), self.pc) if new.commits else []
            for having, sha, _, _ in looking.links(new, self.all):      # it may have gone there since that one was asked last: by a merge, a minute ago
                for x in having:
                    if x.remote and not x.has_there(sha):
                        x.ask(time.time())
            more = looking.named(new, self.all, [])[1]
            for l in more:      # nothing else is sent in this go: each has a pull request of its own
                l.words = re.sub(r"(\S+) is not among what you send$", r"\1 goes first, with a pull request of its own", l.words)
            return new, into, commits, new.differing(new.base(have), new.sha), title, words, pulls.ready(), more + found, on

        def then(what):
            if isinstance(what, Exception):
                return self.say("NOT DONE: %s" % what, "bad", 60)
            if self.went_on(was, "whether to open a pull request for %s" % r.name):
                return None
            if not isinstance(what, tuple):      # it is open already, with all of it
                import reviewpages
                self.push(reviewpages.One(self, what))
                return self.say("#%d is open for just these commits: this is how it stands" % what.n)
            page = pullpages.Opening(self, *what)
            if kept:
                page.draft, page.again = kept.draft, kept.again
                self.pages = [p for p in self.pages if p is not kept]
            return self.push(page)
        was = self.here()
        return self.work(make, then, busy="putting it together")

    def send_pull(self, opening):
        import pullpages
        page, r, step = pullpages.Opened(self, opening), opening.r, opening.step()
        self.pages[-1] = page

        def do():
            changed = sending.go([step], time.time) if r.now != r.sha else {}      # its commits may be there already, on another branch
            if changed:
                return "moved", changed[step]
            if step.state not in ("sent", "there", "waits"):
                return "not sent", "%s\n%s" % (sending.in_words(step.said), step.said)
            page.state = "the pull request is being opened"
            self.events.put(("came", lambda _: None, None, ""))      # it is drawn anew
            if opening.on:
                return "opened", opening.on.url
            if opening.gh:
                return "page", pulls.page_of(opening.where, opening.base, r.to, opening.subject, opening.words)
            try:
                return "opened", pulls.open_one(opening.where, opening.base, r.to, opening.subject, opening.words, opening.draft)
            except repo.Wrong as e:
                return "refused", str(e)

        def then(what):
            how, words = what if isinstance(what, tuple) else ("not sent", str(what))
            page.state = ""
            if how == "moved":      # nothing was sent: it is put together anew, with the words that were written
                if page not in self.pages:
                    return self.say("Nothing was sent, as something moved since you looked: " + words, "bad", 60)
                self.pages[self.pages.index(page):], self.writing, opening.doing = [opening], None, False
                opening.again = "Something moved since you looked: " + words
                return self.open_pull(r, branch=r.to, base=opening.base, kept=opening)
            if how == "not sent":
                page.wrong = "The branch was not sent. " + words
            elif how == "refused":
                page.wrong = "The branch is there, and the pull request was not opened: " + words
                page.address = pulls.page_of(opening.where, opening.base, r.to, opening.subject, opening.words)
            else:
                page.address = words
                opening.store.keep(opening.where, "", "", 0)      # it is out, and is no draft any more
                m = re.match(r"https://github\.com/(\S+)/pull/(\d+)", words)
                if m:
                    self.opened[r.folder] = m[1], int(m[2])
                    page.look_on(time.monotonic(), at_once=True)
                    self.ask_places()
                if how == "page":
                    self.browse(words)
                    if "&body=" not in words and opening.words.strip():      # too long for an address
                        self.copy(opening.words)
            return None
        self.work(do, then, busy="sending")

    def browse(self, address):
        import pullpages
        if not address.startswith("https://"):
            return
        self.work(lambda: pullpages.browse(address), lambda what: self.say("it opens in your browser" if what is True else "no browser opened. `c` copies the address", "good" if what is True else "ask"))

    # ---- sending ----

    def plan(self, again="", picked=None):
        picked = picked or [r for r in self.shown if r in self.picked]
        if not picked:
            return self.say("Pick one first, by its letter" if any(not sending.cannot(r) for r in self.shown) else "There is nothing that could be sent", "ask")
        waits = [r.name for r in picked if r in self.asking]
        if waits:
            return self.say("One moment: %s is still asked what it has" % " and ".join(waits), "ask")

        def make():
            first, found = {}, {}
            for r in picked:
                first[r], more = looking.named(r, self.all, picked)
                known = self.looks.get(r)
                found[r] = more + (looking.through(r, mails_of(r), self.pc) if known is None else known)
            return [sending.Step(r, first[r]) for r in looking.in_order(picked, first)], found
        was = self.here()

        def then(what):
            if isinstance(what, Exception):
                return self.say("NOT DONE: %s" % what, "bad", 60)
            if self.went_on(was, "whether to send %s" % " and ".join(r.name for r in picked)):
                return None
            if isinstance(self.pages[-1], (pages.Sure, pages.Going)):
                self.pages.pop()
            return self.push(pages.Sure(self, *what, again=again))
        return self.work(make, then, busy="putting it together")

    def send(self, sure):
        going = pages.Going(self, sure.steps)
        self.pages[-1] = going

        def then(changed):
            if isinstance(changed, Exception):
                for s in sure.steps:
                    if s.state in ("waits", "goes"):
                        s.state, s.said = "failed", str(changed)
            elif changed:      # it is looked at anew, and shown again
                words = "; ".join("%s: %s" % (s.name(), what) for s, what in changed.items())
                if going in self.pages:
                    return self.again(words, [s.repository.folder for s in sure.steps], going)
                return self.say("Nothing was sent, as something moved since you looked. " + words, "bad", 60)
            if going not in self.pages:      # its page is closed: it is said all the same
                self.say("; ".join("%s %s" % (s.name(), pages.Going.SAY[s.state][1]) for s in sure.steps), "good" if all(s.state in ("sent", "there") for s in sure.steps) else "bad", 60)
            self.version += 1
            return None
        self.work(lambda: sending.go(sure.steps, time.time, stop=lambda: going.stopped), then, busy="sending")

    def again(self, words, folders, going):
        """Something moved between the look and the yes: all that was picked is looked at anew, and the question comes once more."""
        def make():
            return [repo.Repository(f).look().ask(time.time()) for f in folders]

        def then(new):
            if isinstance(new, Exception):
                return self.say("NOT DONE: %s" % new, "bad", 60)
            for r in new:
                self.all = [r if o.folder == r.folder else o for o in self.all]
                self.shown = [r if o.folder == r.folder else o for o in self.shown]
                self.letters = {r if o.folder == r.folder else o: l for o, l in self.letters.items()}
            if going not in self.pages:
                return self.say("Nothing was sent: something moved since you looked. " + words, "bad", 60)
            del self.pages[self.pages.index(going) + 1:]      # what was opened over it, as all keys
            self.writing, self.picked = None, [r for r in new if not sending.cannot(r)]
            if self.picked:
                return self.plan("Something moved since you looked. " + words)
            self.pages.remove(going)
            return self.say("Nothing was sent: something moved since you looked. " + words, "bad", 60)
        self.work(make, then, busy="looking again")

    def send_by_hand(self, going, step):
        def then(code):
            step.ended = time.time()
            if code == 0:
                step.state, step.said = "sent", ""
                rest = [s for s in going.steps if s.state == "not tried"]      # what waited for it can go now
                for s in rest:
                    s.state, s.said = "waits", ""

                def do():
                    sending.after(step)
                    return sending.go(rest, time.time, stop=lambda: going.stopped, there=going.steps) if rest else {}
                self.work(do, lambda what: self.rest_of(going, what), busy="sending")
            else:
                step.state, step.said = "failed", "git ended with %s. What it said stood in the terminal." % code
            going.version += 1
        step.began = time.time()
        line, env = sending.by_hand(step)
        self.lent = "Git asks you to sign in. Nothing of what you type is seen or kept by this window.", (line, sending.as_typed(step.line)), env, then

    def rest_of(self, going, what):
        for s in going.steps:
            if s.state == "waits":
                s.state, s.said = "failed", str(what) if isinstance(what, Exception) else "; ".join(what.values()) if what else ""
        going.version += 1

    def way(self):
        """The page on which several go one after the other, when that is open."""
        return next((p for p in self.pages if p.__class__.__name__ == "Way"), None)

    def one_after_the_other(self, some):
        """Each by a pull request of its own, in the order in which they have to go."""
        import waypages
        first = {r: looking.named(r, self.all, some)[0] for r in some}
        self.push(waypages.Way(self, looking.in_order(some, first), first))

    def after_all(self):
        way = self.way()
        if way and self.pages[-1] is not way:      # there it goes on
            del self.pages[self.pages.index(way) + 1:]
            self.writing = None
            return way.ask()
        del self.pages[1:]
        self.writing = None
        self.picked = []
        self.look_again()

    def leave(self):
        going = self.goes_on()
        if going:
            return self.say("It is %s just now, and this waits for its end%s" % ({"sending": "being sent", "committing": "being committed", "merging": "being merged"}[going], ". `x` begins nothing after it" if isinstance(self.pages[-1], pages.Going) else ""), "ask")
        self.over = True
        return None

    def help(self):
        self.push(pages.Help(self))


# ---- without a window ----

def folders_of(hub):
    return list({os.path.normcase(os.path.realpath(f)): f for f in [f for top in hub.folders for f in repo.found_in(top)] + hub.named}.values())


def plain_commits(hub, out=print):
    """What is new in each, as text."""
    folders = folders_of(hub)
    if hub.since:
        hub.understood(hub.since, folders)
    for f in folders:
        r = hub.look_at(f)
        if r.wrong:
            out("%s: %s" % (r.name, r.wrong))
        elif r.commits:
            out("%s, %s: %d commit%s, %d file%s" % (r.name, r.branch, len(r.commits), "s" * (len(r.commits) != 1), len(r.files), "s" * (len(r.files) != 1)))
            for c in repo.folded(r.commits):
                out("  %s %s" % (c.number(), c.title))
                for u in c.under:
                    out("      %s %s" % (u.number(), u.title))


def plain_plan(hub, out=print):
    """All that would be done, as text."""
    hub.all = [repo.Repository(f).look() for f in folders_of(hub)]
    for r in hub.all:
        if not r.wrong:
            r.ask(time.time())
    hub.order()
    can = [r for r in hub.shown if not sending.cannot(r)]
    first = {r: looking.named(r, hub.all, can) for r in can}
    for r in hub.shown:
        if r not in can:
            out("%s: %s" % (r.name, sending.cannot(r)))
        elif r.not_asked:
            out("%s: %s could not be asked what it has: %s" % (r.name, repo.shown_address(r.address), r.not_asked.splitlines()[-1]))
    for r in looking.in_order(can, {r: f[0] for r, f in first.items()}):
        s = sending.Step(r, first[r][0])
        out("\n%s, %s: %d commit%s to %s" % (r.name, r.branch, len(r.commits), "" if len(r.commits) == 1 else "s", repo.shown_address(r.address)))
        out("  " + sending.as_typed(s.line))
        for c in r.commits:
            out("    %s %s" % (c.number(), c.title))
        for l in first[r][1] + looking.through(r, mails_of(r), hub.pc):
            out("  ! %s: %s  %s" % (l.kind, l.words, l.where or l.commit[:9]))
    return can


def main(argv=None):
    p = argparse.ArgumentParser(prog="repos", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("what", nargs="?", default="commits", choices=["push", "commits", "commit", "pulls"])
    p.add_argument("--since", default="", metavar="WHEN", help="for commits: since a time (`9 hours ago`) or a commit, and not since it was last sent")
    p.add_argument("--in", dest="folders", action="append", metavar="FOLDER", help="look for repositories in this folder, and keep that")
    p.add_argument("--only", action="append", metavar="REPOSITORY", help="these alone, whatever else is known; nothing is kept of it")
    p.add_argument("--plain", "--dry-run", action="store_true", help="say as text what would be done, and do nothing")
    a = p.parse_args(argv)
    kept = Kept()
    if kept.wrong:
        print("repos: " + kept.wrong, file=sys.stderr)
    for f in a.folders or ():
        if not os.path.isdir(f):
            p.error("there is no folder %s" % f)
        kept.add(os.path.abspath(f))
    at = os.getcwd()
    named = [os.path.abspath(f) for f in a.only or kept.repositories]
    if not a.only:
        try:      # the one that this was started in
            named.append(repo.git(at, "rev-parse", "--show-toplevel").strip())
        except repo.Wrong:
            pass
        if not kept.folders and not kept.repositories and os.path.exists(os.path.join(HERE, "..", "..", ".git")):      # to begin with
            named.append(os.path.abspath(os.path.join(HERE, "..", "..")))
    hub = Hub(a.what, [] if a.only else kept.folders, named, kept)
    hub.since = a.since.strip() if a.what == "commits" else ""
    if a.what in ("commit", "pulls") and (a.plain or not (sys.stdin.isatty() and sys.stdout.isatty())):
        p.error("`%s` is a window, and there is none here. `%s` is the line" % (a.what, "git commit" if a.what == "commit" else "gh pr list"))
    if a.plain or not (sys.stdin.isatty() and sys.stdout.isatty()):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
        try:
            (plain_plan if a.what == "push" else plain_commits)(hub, lambda words: print(plain(words, lines=True)))
        except repo.Wrong as e:
            print("repos: %s" % e, file=sys.stderr)
            return 1
        return 0
    from screen.canvas import colours_of
    from screen.console import WINDOWS, Terminal
    sys.stdout.reconfigure(encoding="utf-8", errors="replace", newline="")
    with Terminal() as terminal:
        hub.begin()
        hub.run(terminal, colours_of(os.environ, WINDOWS))
    return 0


if __name__ == "__main__":
    sys.exit(main())
