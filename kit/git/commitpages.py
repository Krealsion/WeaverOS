"""commitpages: the commit window: the files that changed, each taken into the next commit or left, whole or by its parts; the message,
and what the project says about it; and the commit, after one yes."""
import json
import os

import committing
import looks
import repository as repo
import sending
import system
from pages import LETTERS, Change, OneCommit, Question, counted, file_row, look_rows
from screen.words import cells, cut, end_of, many, plain, wrapped
from window import Page, Words, change_rows, own

SAY = {"M": "changed", "A": "new", "D": "taken out", "R": "has another name", "C": "a copy", "T": "is of another kind", "?": "new, and unknown to git", "U": "a merge that is not done"}
SIGN = {"all": "[x] ", "part": "[~] ", "none": "[ ] ", "": "    "}


class Drafts:
    """Messages that were begun and not used yet, one for each repository: whoever closes the window finds them again."""

    def __init__(self):
        data = os.environ.get("WEAVEROS_DATA") or os.path.join(os.path.expanduser("~"), ".weaveros")
        self.path = os.path.join(data, "git", "messages.json")

    def all(self):
        try:
            with open(self.path, encoding="utf-8") as f:
                said = json.load(f)
            return {k: v for k, v in said.items() if isinstance(v, str)} if isinstance(said, dict) else {}
        except (OSError, ValueError, RecursionError):
            return {}

    def keep(self, folder, words):
        said = self.all()
        said.pop(folder, None)
        if words.strip():
            said[folder] = words
        try:
            system.made_private(self.path, json.dumps(said, indent=1) + "\n")
        except OSError:
            pass      # it stands in the window all the same


class Committing(Page):
    """One repository: what goes into its next commit."""

    def __init__(self, window, folder):
        super().__init__(window)
        self.r, self.folder, self.files, self.drafts, self.rules, self.busy = None, folder, {}, Drafts(), None, False
        self.order = []      # of the files, as they were first seen: git puts one that is taken elsewhere, and its letter would go along
        self.message = self.drafts.all().get(folder, "")
        self.refresh()

    def refresh(self, do=lambda r: None):
        """Something is done to what is taken, and all of it looked at again. One at a time, as each goes by what the last one left."""
        if self.busy:
            return self.window.say("One moment: the last one is still being done", "ask")
        self.busy = True

        def work():
            wrong, r = "", self.r or repo.Repository(self.folder).look(each=True)
            try:
                do(r)
            except repo.Wrong as e:
                wrong = str(e)
            r = repo.Repository(self.folder).look(each=True)
            files = {} if r.wrong or not r.sha else {f.path: f for f in repo.files_of(r.git("diff", *repo.SHOWN, "--numstat", "-z", "HEAD"))}
            return r, files, self.rules if self.rules is not None else committing.rules(r) if r.sha else "", wrong

        def then(what):
            self.busy = False
            self.version += 1
            if isinstance(what, Exception):
                return self.window.say("NOT DONE: %s" % what, "bad", 60)
            self.r, self.files, self.rules, wrong = what
            self.order += [p for _, p in self.r.loose if p not in self.order]
            self.r.loose.sort(key=lambda x: self.order.index(x[1]))
            if wrong:
                self.window.say("NOT DONE: %s" % wrong, "bad", 60)
            for page in self.window.pages:
                if isinstance(page, Parts) and page.of is self:
                    page.again()
            return None
        return self.window.work(work, then)

    def taken(self):
        return [p for how, p in self.r.loose if committing.taken(how) in ("all", "part")]

    def title(self, now):
        r = self.r
        n = len(self.taken()) if r else 0
        return [("COMMIT  ", "head"), (os.path.basename(self.folder), "head"), ("  " + (r.branch or "on no branch") if r else "", "place")], [("%d of %s go into it" % (n, many(len(r.loose), "file")) if r else "", "ask" if n else "dim")]

    def lines(self, width, now):
        r, out = self.r, own("", width)
        if r is None:
            return out + own("reading\u2026", width, "dim")
        if r.wrong:
            return out + own(r.wrong, width, "bad")
        if not r.loose:
            out += own("Everything is committed.", width, "good")
        for i, (how, path) in enumerate(r.loose):
            taken, f = committing.taken(how), self.files.get(path)
            say = SAY.get(next((k for k in how if k in SAY), ""), how) + ("; a part of it goes" if taken == "part" else "")
            right = [(say, "dim")] + ([("  +%d" % f.more, "good"), (" \u2212%d" % f.less, "gone")] if f and f.more >= 0 else [])
            goes = taken in ("all", "part")
            out.append(([(" ", ""), ((LETTERS[i] if i < len(LETTERS) else " ") + " ", "key"), (" ", ""), (SIGN[taken], "ask" if goes else "dim"),
                         (end_of(plain(path), max(width - 16 - sum(cells(w) for w, _ in right), 10)), "strong" if goes else "")], ("file", path), right))
        out += own("", width) + [([(" \u2500\u2500 the message   ", "dim"), ("m", "key"), (" writes it", "dim")], None, None)] + own("", width)
        rows = self.message.strip("\n").split("\n")
        if self.message.strip():
            out += own(rows[0], width, "strong") + [row for l in rows[1:] for row in own(l, width)] + own("", width)
            out += [row for words, _ in committing.against(self.message) for row in own("\u00b7 " + words, width, "ask")]
        else:
            out += own("There is none yet.", width, "dim")
        if self.rules:
            out += own("", width) + own("\u2500\u2500 what this project says about commits", width, "dim") + own("", width) + own(self.rules, width, "dim")
        return out

    def enter(self, opens):
        self.window.push(Parts(self.window, self, opens[1]))

    def turn_file(self, path):
        taken = committing.taken(next(how for how, p in self.r.loose if p == path))
        if not taken:
            return self.window.say("%s has a merge in it that is not done. Mend it first, in your editor" % path, "ask")
        return self.refresh(lambda r: (committing.leave if taken == "all" else committing.take)(r, [path]))

    def press(self, key):
        r, chosen = self.r, self.chosen()
        if key == "r":
            self.refresh()
        elif r is None or r.wrong:
            return False
        elif len(key) == 1 and key in LETTERS and LETTERS.index(key) < len(r.loose):
            self.turn_file(r.loose[LETTERS.index(key)][1])
        elif key == " " and chosen:
            self.turn_file(chosen[1])
        elif key == "*":
            can = [(how, p) for how, p in r.loose if committing.taken(how)]
            all_ = all(committing.taken(how) == "all" for how, _ in can)
            if can:
                self.refresh(lambda r: (committing.leave if all_ else committing.take)(r, [p for _, p in can]))
        elif key == "m":
            self.write()
        elif key == "p":
            self.ask()
        else:
            return False
        return True

    def write(self):
        def keep(words):
            self.message = words
            self.version += 1
            self.drafts.keep(self.folder, words)
        self.window.writing = Words(self.window, "the message: a title that says what holds from now on, an empty row, and why", self.message, keep)

    def ask(self):
        """All that will be done, once there is something to do."""
        w, r = self.window, self.r
        if r.holds and r.holds != "a merge":
            return w.say("%s is not finished here. `git status` says how it goes on" % r.holds.capitalize(), "ask")
        if any(not committing.taken(how) for how, _ in r.loose):
            return w.say("A merge is not done in every file yet", "ask")
        if not self.taken() and not r.holds:
            return w.say("Nothing goes into it yet. A letter takes a file, and `*` all of them", "ask")
        if not self.message.strip():
            self.write()
            return w.say("It has no message yet", "ask")

        def make():
            tree, found = committing.tree(r), looks.in_change(r.git("diff", *repo.SHOWN, "--cached", "-U0"), w.pc)
            for path in self.taken():
                whole = os.path.join(r.folder, path)
                large = os.path.getsize(whole) if os.path.isfile(whole) else 0
                if large > looks.LARGE:
                    found.append(looks.Look("a large file", "%s, %d MB" % (path, large >> 20), path, grave=large > looks.TOO_LARGE))
            return tree, repo.files_of(r.git("diff", *repo.SHOWN, "--cached", "--numstat", "-z")), found

        def then(what):
            if isinstance(what, Exception):
                return w.say("NOT DONE: %s" % what, "bad", 60)
            return None if w.went_on(was, "whether to commit this") else w.push(Commit(w, self, *what))
        was = w.here()
        return w.work(make, then, busy="looking")

    def keys(self):
        return [("a letter", "takes it, or leaves it", " "), ("Enter", "its parts"), ("*", "all of them"), ("m", "the message"), ("p", "shows what will be committed")]


class Parts(Page):
    """One file: each place that changed, taken or left by its letter."""

    def __init__(self, window, of, path):
        super().__init__(window)
        self.of, self.path = of, path

    def how(self):
        return next((how for how, p in self.of.r.loose if p == self.path), "")

    def again(self):
        self.got = {}
        self.version += 1

    def title(self, now):
        return [(self.path, "head"), ("  what of it goes into the commit", "dim")], []

    def lines(self, width, now):
        r, how = self.of.r, self.how()
        if not how:
            return own("", width) + own("Nothing of it is left that is not committed.", width, "good")
        if how == "??" or how == "A.":
            self.load("new", lambda: r.loose_change(self.path))
            return own("", width) + own("It is new, so it goes as a whole or not at all: `*` takes it, or leaves it. It %s now." % ("goes" if how != "??" else "stays out"), width, "ask") + self.loaded("new", width, lambda change: change_rows(change, width))
        self.load("parts", lambda: committing.parts(r, self.path))
        return self.loaded("parts", width, lambda parts: self.shown(parts, width))

    def shown(self, parts, width):
        if not parts:
            return own("", width) + own("It is no text, or only its name or its kind changed: it goes as a whole or not at all. `*` takes it, or leaves it.", width, "ask")
        out = []
        for i, p in enumerate(parts):
            out += own("", width) + [([(" ", ""), ((LETTERS[i] if i < len(LETTERS) else " ") + " ", "key"), (" ", ""), ("[x] " if p.taken else "[ ] ", "ask" if p.taken else "dim"), ("row %d" % p.where(), "strong"),
                                       ("   goes into the commit" if p.taken else "   stays out of it", "dim")], ("part", p), None)] + change_rows(b"\n".join(p.rows[1:]).decode("utf-8", "replace"), width)
        return out

    def enter(self, opens):
        self.of.refresh(lambda r: committing.turn(r, opens[1]))

    def press(self, key):
        parts = self.got.get("parts")
        if isinstance(parts, list) and len(key) == 1 and key in LETTERS and LETTERS.index(key) < len(parts):
            self.enter(("part", parts[LETTERS.index(key)]))
        elif key == "*" and self.how():
            self.of.turn_file(self.path)
        else:
            return False
        return True

    def keys(self):
        return [("a letter", "takes that place, or leaves it", "enter"), ("*", "all of the file"), ("Space", "further down", " ")]


class Commit(Question):
    """What will be committed, and the yes to it."""
    does, word, nothing = "commits it", "commit", "nothing is committed"

    def __init__(self, window, of, tree, files, found):
        super().__init__(window)
        self.of, self.tree, self.files, self.found = of, tree, files, found
        self.message = of.message.strip() + "\n"
        self.against, self.who = committing.against(self.message), committing.who(of.r)
        self.warned = len(found) + sum("credits" in words or "co-author" in words for words, _ in self.against)

    def title(self, now):
        return [("Commit this to %s?" % os.path.basename(self.of.folder), "ask")], [("nothing was committed yet", "dim")]

    def lines(self, width, now):
        r, out = self.of.r, own("", width)
        if not self.who:
            return out + own("Git does not know yet who you are, and writes that under every commit. Tell it once, in any shell:", width, "strong") + own("", width) + own('git config --global user.name "Your Name"', width, "key") + own(
                'git config --global user.email "you@example.org"', width, "key") + own("", width) + own("Everybody who sees the repository sees that address. GitHub has one for you that is not your own: github.com/settings/emails", width, "dim")
        if self.found:
            out += own("Look at %s first:" % ("this" if len(self.found) == 1 else "these %d things" % len(self.found)), width, "bad") + look_rows(self.found, width) + own("", width)
        out += [row for words, _ in self.against for row in own("\u00b7 " + words, width, "ask")] + own("", width) * bool(self.against)
        out += own(sending.as_typed(["git", "-C", r.folder, "commit", "-F", "-"]), width, "key") + own("on %s, by %s <%s>, with these words:" % ("the branch " + r.branch if r.branch else "no branch", *self.who), width, "dim") + own("", width)
        for i, row in enumerate(self.message.rstrip("\n").split("\n")):
            out += [([("   ", ""), (l, "strong" if i == 0 else "")], None, None) for l in (wrapped(plain(row), max(min(width, 124) - 5, 10)) or [""])]
        return out + own("", width) + [([(" ", "")] + counted(self.files), None, None)] + [file_row(f, width, "   ") for f in self.files]

    def press(self, key):
        if key in ("y", "s") and not self.who and not self.doing:
            self.window.say("Git has to know first who you are", "ask")
            return True
        return super().press(key)

    def enter(self, opens):
        if opens[0] == "file":
            path = opens[1].path
            self.window.push(Change(self.window, path, lambda: self.of.r.git("diff", *repo.SHOWN, "--cached", "--", ":(literal)" + path), "as it goes into the commit"))

    def keys(self):
        return [("Enter", "opens a file")]

    def yes(self):
        w, of, r_ = self.window, self.of, self.of.r

        def do():
            sha = committing.commit(r_, self.message, self.tree)
            return repo.Repository(of.folder).look(), sha

        def then(what):
            self.doing = False
            if isinstance(what, Exception):
                return w.say("NOT COMMITTED: %s" % what, "bad", 120)
            r, sha = what
            if of.message.strip() + "\n" == self.message:      # one that was begun meanwhile stays
                of.message = ""
                of.drafts.keep(of.folder, "")
            of.refresh()
            c = repo.Commit(r.git("log", "-1", repo.FORM, sha).strip("\n"))
            if not any(x.sha == sha for x in r.commits):
                r.commits = [c]
            if w.pages[-1] is self:      # who went on stays where they are
                w.pages[-1] = OneCommit(w, r, c)
            w.pages = [p for p in w.pages if p is not self]
            w.look_again()
            return w.say("committed: %s %s. `push` sends it" % (c.number(), cut(plain(c.title), 70)), "good", 30)
        w.work(do, then, busy="committing")
