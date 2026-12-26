"""setup: from a folder of WeaverOS to a session that runs, and what is wrong with one that does not.

    python weaveros.py setup            in a clone                 (setup.cmd does the same, by a double-click)
    python kit/setup/setup.py           in a folder that was handed out built
        --check                         only look, and change nothing: `python weaveros.py check`
        --home <folder>                 another session's home than %USERPROFILE%\\.weaveros\\session
        --listen <port>                 the session's port, where none is chosen yet (else the first free from 7766)

It looks at what is there, shows it as a list, and goes through what is missing one by one: what it is for, what would
be done, and then Enter does it, `s` passes it by and `q` ends. It can be ended at any point and run again, as it
remembers nothing and looks anew each time.

It is Python 3.10 with nothing to install. `look.py` has what is looked at, `windows.py` and `linux.py` what each system
says otherwise. Where there is no Python, setup.cmd itself has a shorter look (docs/setup.md).

Exit codes: 0 all is there, 1 something is missing or wrong, 2 the command line.
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, HERE)
import look  # noqa: E402
from look import DONE, EXTRA, MISSING, WRONG  # noqa: E402

if os.name == "nt":
    import windows as system
else:
    import linux as system


class Page:
    """What is said, and what is answered: lines of text, in a window or not."""

    def __init__(self, out=sys.stdout, ask=input):
        self.out, self.input = out, ask
        self.live = bool(getattr(out, "isatty", lambda: False)())
        self.colour = self.live and "NO_COLOR" not in os.environ and system.colours()
        try:
            "".join(system.ticks()).encode(getattr(out, "encoding", None) or "ascii")
            signs = system.ticks()
        except (UnicodeEncodeError, LookupError):
            signs = ("+", "o", "x", "-")
        self.signs = dict(zip((DONE, MISSING, WRONG, EXTRA), zip(signs, ("32", "33", "31", "90"))))
        self.half = 0  # letters of a line that is not finished

    def say(self, words=""):
        self.wipe()
        print(words, file=self.out, flush=True)

    def tell(self, words):
        """How far something is, on one line that is written over; nothing where that cannot be."""
        if self.live:
            self.wipe()
            print("  " + words, end="", file=self.out, flush=True)
            self.half = 2 + len(words)

    def wipe(self):
        if self.half:
            print("\r" + " " * self.half + "\r", end="", file=self.out, flush=True)
            self.half = 0

    def in_colour(self, number, words):
        return "\x1b[%sm%s\x1b[0m" % (number, words) if self.colour else words

    def row(self, r):
        sign, number = self.signs[r.state]
        self.say("  %s  %s %s" % (self.in_colour(number, sign), r.title.ljust(13), self.in_colour("90", r.words) if r.state == EXTRA else r.words))

    def ask(self, prompt):
        """What was typed, or `q` where nobody is there to type."""
        self.wipe()
        try:
            return self.input(prompt).strip()
        except EOFError:
            self.say()
            return "q"


def look_at_all(p, page, known):
    """Each row, shown as soon as it is known. What was there once is not looked at again: `known` has it."""
    rows = []
    p.status, p.wanted = "", None
    for each in look.looks(p):
        id = each.__name__.removeprefix("look_")
        row = known.get(id)
        if row is None:
            page.tell("looking: %s" % id)
            try:
                row = each(p)
            except OSError as e:  # what cannot be looked at is said, and the rest is looked at all the same
                row = look.Row(id, id.capitalize(), WRONG, "could not be looked at: %s" % e)
        if row is None:
            continue
        if row.state == DONE and id in ("system", "sources", *(n["id"] for n in p.helper.wanted_for("build"))):
            known[id] = row
        rows.append(row)
        page.row(row)
    return rows


def go_through(p, page):
    """Look, and mend one thing after another until nothing is left that the person did not pass by: the rows as they
    were last, and whether it went to the end."""
    known, passed, rows = {}, set(), None
    while True:
        if rows is None:  # at first, and after anything that may have changed something
            page.say()
            rows = look_at_all(p, page, known)
            page.say()
        open_ = [r for r in rows if r.mend and r.id not in passed]
        r = next((r for r in open_ if r.state in (MISSING, WRONG)), None)
        if r is None:  # what is not needed is offered once all that is needed is there
            r = open_[0] if open_ and not any(r.state in (MISSING, WRONG) for r in rows) else None
        if r is None:
            return rows, True
        if r.mend.itself:  # the helper: it shows what it would get, and asks
            page.wipe()
            act(p, page, r, "")
            passed |= {each.id for each in rows if each.mend and each.mend.itself}  # what it did not get now was left out, or did not go
            rows = None
            continue
        said = offer(page, r)
        if said == "q":
            return rows, False
        if said == "s":
            passed.add(r.id)
        elif said is not None:
            known.pop(r.id, None)
            if not r.mend.act or act(p, page, r, said):
                rows = None
            elif not r.mend.asks:
                said = page.ask("Enter: look again    s: pass by    q: end > ").lower()
                if said == "q":
                    return rows, False
                if said == "s":
                    passed.add(r.id)
                rows = None


def offer(page, r):
    """What a row is for and what would be done, and what the person says to it: `q`, `s`, their answer, or None for
    nothing that it understands."""
    m = r.mend
    page.say(page.in_colour("1", r.title) + (" (%s)" % r.words if r.state != EXTRA else ""))
    page.say("  " + m.why)
    if not m.act:
        page.say("  What helps: %s." % m.hand.rstrip("."))
        said = page.ask("Enter: I did that, look again    s: pass by    q: end > ")
    else:
        page.say("  " + m.does)
        if m.hand:
            page.say("  %s." % (m.hand[0].upper() + m.hand[1:]).rstrip("."))
        if m.asks and r.state == EXTRA:
            return page.ask("  %s    q: end > " % m.asks) or "s"
        if m.asks:
            said = page.ask("  %s%s    s: pass by    q: end > " % (m.asks, ", or only Enter for %s" % m.default if m.default else "")) or m.default
            return said.lower() if said.lower() in ("s", "q") else said or None
        said = page.ask("Enter: do it    s: pass by    q: end > ")
    if said.lower() in ("", "s", "q"):
        return said.lower()
    page.say("  That is none of the three, so nothing was done.")
    return None


def act(p, page, r, answer):
    """Do what was offered, and say what came of it."""
    try:
        ok, words = r.mend.act(answer, page.tell)
    except OSError as e:
        ok, words = False, str(e)
    if r.mend.itself and not words:  # it said so itself
        return ok
    page.say("  " + (words or "done" if ok else "That did not go: %s" % (words or "it did not say why")))
    return ok


def by(p):
    """How this is called where it is."""
    if p.cloned:
        return system.python + " weaveros.py setup"
    return "setup.cmd" if os.name == "nt" else "python3 %s" % os.path.join(p.repo, "kit", "setup", "setup.py")


def close(p, page, rows, to_end):
    """How it stands, and what to do first."""
    bad = [r for r in rows if r.state in (MISSING, WRONG)]
    again = by(p)
    if bad:
        page.say("Still open: %s. Run `%s` again when you like: it goes on from what it finds." % (", ".join(r.title[0].lower() + r.title[1:] for r in bad), again))
        return 1
    page.say(page.in_colour("1", "All is there.") + " What to try first:")
    page.say("  1. Open the terminal: %s" % p.terminal())
    page.say("     It is where you type to WeaverOS. %s. Escape puts it away. Type `status`." % system.back)
    if os.name == "nt" and p.cloned:  # an installer puts it there itself
        page.say("     In Explorer a right click on that file has `Pin to Start`: then you find it in your Start menu from now on.")
    n = 2
    if p.tutorial() and "first-steps" not in look.loaded(p):
        page.say('  %d. Type this in it, for a tutorial that you grow a plant in:\n     take "%s"\n     `close first-steps` closes it then, `launch first-steps` opens it, and `drop first-steps` takes it out.' % (n, p.tutorial()))
        n += 1
    if p.cloned:
        page.say("  %d. For an application of your own, here in %s:\n     %s weaveros.py new mine" % (n, system.shell, system.python))
    page.say("If something is wrong one day, `%s` says what." % again)
    if to_end and page.live and page.ask("Enter: open the terminal now    q: end > ") == "":
        system.open_apart(p.terminal(), p.env())
    return 0


def check(p, page):
    """The look alone: what is wrong, and what would mend it."""
    page.say()
    rows = look_at_all(p, page, {})
    bad = [r for r in rows if r.state in (MISSING, WRONG)]
    page.say()
    for r in bad:
        if r.mend:
            page.say("%s: %s" % (r.title, r.words))
            page.say("  " + r.mend.why)
            page.say("  What helps: %s" % "`%s` does it, once you say yes" % by(p) if r.mend.act else "  What helps: %s" % r.mend.hand)
            break  # what comes after it often hangs on it
    page.say("All is there." if not bad else "%d of %d are not as they should be. Nothing was changed." % (len(bad), len(rows)))
    return 1 if bad else 0


def main(args=None, page=None):
    a = argparse.ArgumentParser(prog="setup", description=__doc__.split("\n\n")[0], epilog="It goes through what is missing one by one, and changes nothing that it has not said before.")
    a.add_argument("--check", action="store_true", help="only look, and change nothing")
    a.add_argument("--home", default=look.where.HOME, help="the session's home (default: %(default)s)")
    a.add_argument("--listen", type=int, default=0, help="the session's port, where none is chosen yet")
    a = a.parse_args(args)
    if page is None:
        for each in (sys.stdout, sys.stderr):
            if hasattr(each, "reconfigure"):
                each.reconfigure(errors="replace", **({"encoding": "utf-8"} if each.isatty() else {}))
        page = Page()
    p = look.Place(system, home=a.home, listen=a.listen)
    page.say(page.in_colour("1", "WeaverOS") + ": what is here" + ("" if p.cloned else ", in %s" % p.repo))
    try:
        if a.check:
            return check(p, page)
        return close(p, page, *go_through(p, page))
    except KeyboardInterrupt:
        page.say()
        page.say("Ended. What was done stays done, and the next run goes on from there.")
        return 1


if __name__ == "__main__":
    sys.exit(main())
