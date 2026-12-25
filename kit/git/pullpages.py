"""pullpages: opening a pull request: the branch that is sent for it, its title and its text, all of it shown before one yes."""
import time
import webbrowser

import committing
import pulls
import repository as repo
import sending
from pages import OneCommit, Question, commit_row, counted, look_rows
from screen.line import Line
from screen.words import cut, many, plain, wrapped
from window import Page, Typing, Words, own


class Opening(Question):
    """One that is to be opened. `r` stands by itself, aimed at the branch that is sent for it."""
    word, nothing = "open", "nothing is sent"

    def __init__(self, window, r, base, commits, files, title, words, gh, found):
        super().__init__(window)
        self.r, self.base, self.commits, self.files, self.subject, self.words, self.gh, self.found = r, base, commits, files, title, words, gh, found
        self.draft, self.again = False, ""
        self.laid = pulls.laid(r)
        self.where = pulls.place(r)
        self.does = "sends the branch, and opens it" if not gh else "sends the branch, and opens GitHub's page for it"

    @property
    def warned(self):
        return len(self.found) + sum(grave for _, grave in self.wrong())

    def wrong(self):
        """What of its title and its text is not as it should be; the merge writes both into the history."""
        return [(words, "credits" in words or "co-author" in words) for words, _ in committing.against(self.subject + "\n\n" + self.words)]

    def title(self, now):
        return [("Open a pull request for %s?" % self.r.name, "ask")], [("nothing was sent yet", "dim")]

    def stamp(self, now):
        return super().stamp(now), self.subject, self.words, self.draft, self.base, self.r.to

    def step(self):
        return sending.Step(self.r)

    def lines(self, width, now):
        r, out = self.r, own("", width)

        def field(key, name, words, ink=""):
            rows = wrapped(plain(words), max(min(width, 124) - 14, 20)) if words else ["(nothing yet)"]
            return [([(" ", ""), (key + "  ", "key"), ("%-8s" % name, "dim"), (rows[0], ink if words else "ask")], ("field", key), None)] + [([(" " * 12, ""), (l, ink)], None, None) for l in rows[1:]]
        if self.again:
            out += own(self.again, width, "bad") + own("Nothing was sent. This is how it stands now:", width) + own("", width)
        out += field("t", "title", self.subject, "strong")
        for words, _ in self.wrong():
            out += own("           \u00b7 " + words, width, "ask")
        if self.laid == (self.subject, self.words):
            out += own("           \u00b7 This title and the text below lay ready in your outbox: an agent of yours wrote them. They go out under your name, so read them; t and w change them", width, "ask")
        fresh = "is new there" if r.fresh else "is there already, and gets these on top"
        out += field("b", "from", "%s, which %s" % (r.to, fresh)) + field("e", "into", "%s of github.com/%s" % (self.base, self.where))
        out += field("d", "as", "a draft: nobody is asked to look at it yet" if self.draft else "ready to be looked at") + own("", width)
        out += [([(" ", ""), ("w  ", "key"), ("text", "dim")], ("field", "w"), None)] + ([([("    ", ""), (l, "")], None, None) for row in self.words.strip("\n").split("\n") for l in (wrapped(plain(row), max(min(width, 124) - 6, 20)) or [""])] if self.words.strip() else own("   (nothing yet)", width, "ask")) + own("", width)
        out += [([(" \u2500\u2500 what will be done", "rule")], None, None)] + own("", width)
        for line in (sending.as_typed(self.step().line), sending.as_typed(pulls.line_of(self.where, self.base, r.to, self.subject, self.draft)) if not self.gh else pulls.page_of(self.where, self.base, r.to)):
            out += [([("   ", ""), (l, "key")], None, None) for l in wrapped(line, max(width - 5, 20), "  ")]
        out += own("", width) + (own("  %s. So the branch is sent, and GitHub's own page opens in your browser, with the title and the text in it, where you press the button." % (self.gh[0].upper() + self.gh[1:]), width, "ask") + own("", width) if self.gh else [])
        if self.found:
            out += own("Look at %s first:" % ("this" if len(self.found) == 1 else "these %d things" % len(self.found)), width, "bad") + look_rows(self.found, width) + own("", width)
        out.append(([("  " + many(len(self.commits), "commit") + ", ", "strong")] + counted(self.files), None, None))
        for c in repo.folded(self.commits):
            out.append(commit_row(c, width, now, "  ", ""))
            out += [commit_row(u, width, now, "    \u2514 ", "dim") for u in c.under]
        return out

    def enter(self, opens):
        if opens[0] == "field":
            self.press(opens[1])
        elif opens[0] == "commit":
            self.window.push(OneCommit(self.window, self.r, opens[1]))

    def press(self, key):
        w = self.window
        if self.doing:
            return super().press(key)
        if key == "t":
            def title(said):
                w.writing, self.subject = None, " ".join(said.split())
            w.writing = Typing(w, "the title: what holds once this is in", "keeps it", Line(self.subject, many=False), title)
        elif key == "w":
            w.writing = Words(w, "the text: what one has to know who looks at it", self.words, lambda said: setattr(self, "words", said), above=True)
        elif key == "d":
            self.draft = not self.draft
        elif key == "b":
            w.writing = Typing(w, "the branch that is sent for it", "sends it to that", Line(self.r.to, many=False), self.other_branch)
        elif key == "e":
            w.writing = Typing(w, "the branch that it should go into", "looks at it", Line(self.base, many=False), self.other_base)
        elif key in ("y", "s") and not self.subject.strip():
            w.say("It has no title yet: `t` writes it", "ask")
        elif key in ("y", "s") and self.r.behind:
            w.say("The branch %s is there with something in it that you do not have: another name, with `b`, or bring that in first" % self.r.to, "ask", 30)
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
        w.writing = None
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
        return [("t", "the title"), ("w", "the text"), ("b", "the branch"), ("e", "into which"), ("d", "a draft, or not")]


class Opened(Page):
    """What became of it."""

    def __init__(self, window, opening):
        super().__init__(window)
        self.of, self.address, self.wrong, self.state, self.began = opening, "", "", "the branch is being sent", time.time()

    def title(self, now):
        return [("A pull request for %s" % self.of.r.name, "head")], []

    def stamp(self, now):
        return self.version, self.address, self.wrong, self.state

    def lines(self, width, now):
        of, out = self.of, own("", width)
        if self.state:
            return out + own(self.state[0].upper() + self.state[1:] + "\u2026", width, "going")
        if self.wrong:
            out += [([(" " + l, "bad")], None, None) for row in plain(self.wrong, lines=True).split("\n") for l in wrapped(row, max(min(width, 124) - 2, 20))] + own("", width)
        if self.address:
            is_one = "/pull/" in self.address
            out += own("It is there:" if is_one else "The branch %s is there. GitHub's page for the pull request:" % of.r.to, width, "good" if is_one else "") + own("", width) + [
                ([("   ", ""), (l, "key")], ("address", self.address) if i == 0 else None, None) for i, l in enumerate(wrapped(self.address, max(width - 5, 20)))]
        return out

    def enter(self, opens):
        self.window.browse(opens[1])

    def press(self, key):
        if key == "c" and self.address:
            self.window.copy(self.address)
        elif key == "o" and self.address:
            self.window.browse(self.address)
        elif key in ("escape", "back", "r") and not self.state:
            self.window.after_all()
        elif self.state and key in ("escape", "back", "q"):
            self.window.say("One moment: %s" % self.state, "ask")
        else:
            return False
        return True

    def keys(self):
        return [("Enter", "opens it in your browser"), ("c", "copies the address"), ("Esc", "back to the list")] if self.address else []


def browse(address):
    return webbrowser.open(address)
