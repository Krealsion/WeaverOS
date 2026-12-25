"""waypages: several repositories that go to GitHub one after the other, each by a pull request, in the order in which they need each
other: a list that ticks itself off. Where each stands is asked anew, here and there, so it is as true tomorrow, or when somebody merged one
in the browser meanwhile."""
import time

import pulls
import repository as repo
import reviewing
from screen.words import many, plain
from window import Page, own


class Stand:
    """Where one of them is. `state`: "asked" (nothing is known yet), "to open", "open", "in", "elsewhere", "wrong"."""

    def __init__(self, r):
        self.r, self.state, self.p, self.n, self.into, self.words = r, "asked", None, 0, "main", ""


def stand(r, opened):
    """How one stands now. `opened`: (where, number) of the pull request that was opened for it from here, or None."""
    out = Stand(r)
    where = pulls.place(r)
    if not where:
        out.state, out.words = "elsewhere", "it does not go to GitHub: `p` in the list sends it"
        return out
    if opened:
        out.p = reviewing.view(*opened)
        if out.p.state == "MERGED":
            out.state, out.into = "in", out.p.base
            return out
        if out.p.state == "OPEN":
            out.state, out.into = "open", out.p.base
            return out
        out.p = None      # it was closed, and not merged: it can be opened anew
    new, out.into, commits = pulls.of_main(r)
    out.n = len(commits)
    if not commits:
        out.state = "in"
        return out
    out.p = next((p for p in reviewing.open_ones(where) if p.sha == new.sha or p.head == new.branch != p.base), None)
    out.state = "open" if out.p else "to open"
    return out


class Way(Page):
    def __init__(self, window, some, first):
        super().__init__(window)
        self.stands, self.first, self.asked = [Stand(r) for r in some], first, 0.0
        self.ask()

    def title(self, now):
        n = sum(s.state == "in" for s in self.stands)
        return [("ONE AFTER THE OTHER  ", "head"), ("each by a pull request, and nothing before your yes", "dim")], [("%d of %d %s in" % (n, len(self.stands), "is" if n == 1 else "are"), "good" if n == len(self.stands) else "ask")]

    def ask(self):
        self.asked, self.version = time.monotonic(), self.version + 1
        for i, s in enumerate(self.stands):
            if s.state in ("in", "elsewhere"):
                continue

            def has(now, i=i):
                if isinstance(now, Stand) and (now.state != "wrong" or self.stands[i].state in ("asked", "wrong")):      # what was known stands, where it cannot be asked just now
                    self.stands[i] = now
                self.version += 1
            self.window.work(lambda r=s.r: self.look_at(r), has, busy="asking")

    def look_at(self, r):
        try:
            return stand(r, self.window.opened.get(r.folder))
        except repo.Wrong as e:
            out = Stand(r)
            out.state, out.words = "wrong", str(e)
            return out

    def look_on(self, now):
        if now - self.asked > 20:
            self.ask()

    def is_in(self, p):
        for s in self.stands:
            if s.p and s.p.key() == p.key():
                s.state = "in"
        self.version += 1

    def next(self):
        """The first that is not in yet."""
        return next((s for s in self.stands if s.state not in ("in", "elsewhere")), None)

    def after(self, folder):
        """The repository that goes after that one and has no pull request yet, or None."""
        i = next((i for i, s in enumerate(self.stands) if s.r.folder == folder), -1)
        return next((s.r for s in self.stands[i + 1:] if s.state in ("to open", "asked") and s.r.folder not in self.window.opened), None)

    def lines(self, width, now):
        out = own("", width)
        first = self.next()
        wide = max(len(s.r.name) for s in self.stands)
        for i, s in enumerate(self.stands):
            sign, ink, say, how = self.says(s, now)
            does = {"to open": "Enter opens it", "open": "Enter goes to it"}.get(s.state, "")
            out.append(([(" %d  " % (i + 1), "dim"), (sign + "  ", ink), (s.r.name + " " * (wide - len(s.r.name) + 2), "strong"), (say, how)], ("one", s.r.folder), [(does, "ask" if s is first else "dim")] if does else None))
            before = [b.name for b in self.first.get(s.r, ())]
            if s.state != "in" and before:
                out += [([(" " * (wide + 9), ""), (l, "dim")], None, None) for l in [row[0][0][0].strip() for row in own("after %s, as it names a commit of %s" % (" and ".join(before), "that" if len(before) == 1 else "those"), width - wide - 9)]]
            if s.p and s.state != "in":
                for words in [x for x, _ in reviewing.in_the_way(s.p, now)]:
                    out += [([(" " * (wide + 9), ""), (row[0][0][0].strip(), "")], None, None) for row in own(words + ".", width - wide - 9)]
            out += own("", width)
        if not first:
            return out + own("All of them are in. `Esc` goes back to the list.", width, "good")
        return out + own("GitHub tries each when it is opened. The next one can be opened as soon as the one before is there; it is merged after it.", width, "dim")

    def says(self, s, now):
        if s.state == "asked":
            return "\u00b7", "dim", "is asked\u2026", "dim"
        if s.state == "in":
            return "\u221a", "good", "is in %s%s" % (s.into, ", by #%d" % s.p.n if s.p else ""), "good"
        if s.state == "open":
            way = reviewing.in_the_way(s.p, now)
            stops = any(how == reviewing.STOPS for _, how in way)
            return ("\u25b2", "bad", "#%d is open, and something is in its way" % s.p.n, "bad") if stops else ("\u25cf", "going", "#%d is open, and GitHub still tries it" % s.p.n, "going") if way else ("\u25b6", "ask", "#%d is open, and nothing is in its way: it can be merged" % s.p.n, "ask")
        if s.state == "to open":
            return "\u00b7", "dim", "%s, and no pull request yet" % many(s.n, "commit"), ""
        return "\u25b2" if s.state == "wrong" else "\u00b7", "bad" if s.state == "wrong" else "dim", plain(s.words), "bad" if s.state == "wrong" else "dim"

    def body(self, width, now):
        rows = super().body(width, now)
        first = self.next()
        if first and not self.mine:      # what comes next is chosen, until somebody chooses another
            self.at = next((i for i, row in enumerate(rows) if row[1] == ("one", first.r.folder)), self.at)
        return rows

    def enter(self, opens):
        w = self.window
        s = next((s for s in self.stands if s.r.folder == opens[1]), None)
        if s.state == "open":
            import reviewpages
            w.push(reviewpages.One(w, s.p))
        elif s.state == "to open":
            w.open_pull(s.r)
        else:
            w.say({"in": "%s is in already" % s.r.name, "asked": "One moment: it is still asked how %s stands" % s.r.name}.get(s.state, s.words), "ask")

    def press(self, key):
        if key == "r":
            self.ask()
        elif key in ("escape", "back"):
            self.window.after_all()
        else:
            return False
        return True

    def usual(self):
        s = self.next()
        if not s:
            return "Esc", "back to the list"
        return ("Enter", "opens the pull request for %s" % s.r.name) if s.state == "to open" else ("Enter", "goes to #%d of %s" % (s.p.n, s.r.name)) if s.state == "open" else None

    def keys(self):
        return [("Enter", "does what comes next"), ("r", "looks again")]

