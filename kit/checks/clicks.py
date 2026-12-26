"""clicks: what is named in a letter, an answer or a page, with real clicks: what the mouse at it says, that a click puts it on the
line and runs nothing, that nothing typed is lost, its menu, rows that belong together, lines for a shell, files. For
terminal/things, pointing and clicks, and for where words are drawn (editor, place_view). On a desktop that is not shown.
"""
CHECK = {"seconds": 60, "needs": ["desk"], "parts": {"line": {}, "menu": {}, "rows": {"seconds": 90}, "shell": {"needs": ["desk", "windows"]}, "files": {}, "places": {}, "help": {}, "of_a_row": {}, "by_letter": {}, "hostile": {}, "beside": {}}}

import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from terminal import LIB, PIECE, Part, apart, letters  # noqa: E402
from trial import own, system, until  # noqa: E402

Z, ESC = 29, 41
TICKS = "```"


class Clicks(Part):
    def reads(self, words, who="vision", wants=1):
        """A letter comes, and what is named in it is found."""
        had, last = len(self.t.said()), words.strip().split("\n")[-1][-20:]
        self.s.guest("post", "joshua", words, who=who)
        self.t.until(lambda: last in self.t.said()[had:], 10)
        self.t.until(lambda: len([t for t in self.named(still=True) if t[4] == "you"]) >= wants)

    def named(self, still=False):
        """What is seen: [[kind, line, x, y, where]]. `still`: once nothing of it moves any more."""
        all_ = self.t.shows().get("things", [])
        while still:
            time.sleep(0.12)
            was, all_ = all_, self.t.shows().get("things", [])
            still = was != all_
        return all_

    def thing(self, words, where="you"):
        """The last one that is seen with these words in its line."""
        it = lambda t: t[4] == where and (words == t[1] if " " in words or "." not in words else words in t[1])  # noqa: E731
        self.t.until(lambda: any(it(t) for t in self.named()))
        return next((t for t in reversed(self.named(still=True)) if it(t)), [None, "", 5, 5, where])

    def row_before(self, words):
        """The row right before this one: of two that are alike it is the one in that block."""
        all_ = [t for t in self.named(still=True) if t[4] == "you"]
        return all_[max((i for i, t in enumerate(all_) if t[1] == words), default=1) - 1]

    def click(self, words, button=1, where="you"):
        t = self.thing(words, where)
        self.t.click(t[2], t[3], button)
        return t

    def chooses(self, words):
        """A row of the menu that is open, by its words, clicked where it stands."""
        self.t.until(lambda: any(words in r[0] for r in self.t.shows().get("menu", [])))
        time.sleep(0.45)  # one that came with the menu itself is none
        row = next((r for r in self.t.shows().get("menu", []) if words in r[0]), None)
        if row:
            self.t.click(row[1], row[2])
        return row

    line = property(lambda self: self.t.shows()["line"])

    def page_of(self, what):
        """What lies over the places, when it is that."""
        return next((x for x in self.t.shows()["places"] if x["what"] == what), None)

    def quiet(self, what):
        """Nothing was said or done meanwhile."""
        before = self.t.said()
        what()
        time.sleep(0.4)
        return self.t.said() == before


def line(p):
    t = p.begin()
    p.reads("Look first: `status`, and then `who ada`. `status` is a word, `garden` is none, and `launch <name>` has a blank.", wants=6)
    named = [x[1] for x in t.shows()["things"] if x[4] == "you"]
    p.that("in a letter each command in backticks is a thing, and no other word", named[-3:] == ["status", "who ada", "status"], named)
    a = p.thing("who ada")
    t.point(a[2], a[3])
    p.that("the mouse at it says what it would do, by the words of the row under the line", t.until(lambda: "shows who ada is, and what that one may say" in t.shows()["about"]), t.shows()["about"])
    p.that("and runs nothing, nor writes on the line", p.quiet(lambda: None) and p.line == "", (p.line, t.said()[-200:]))
    t.point(5, 300)
    p.that("and says no more when it is elsewhere", t.until(lambda: not t.shows()["about"]), t.shows()["about"])

    quiet = p.quiet(lambda: p.click("who ada"))
    p.that("a click puts it on the line, and the row says what Enter does", t.until(lambda: p.line == "who ada" and "shows who ada is" in t.row()), (p.line, t.row()))
    p.that("and nothing is run", quiet, t.said()[-300:])
    t.clear()
    p.click("who ada")
    t.key(apart.ENTER)
    p.that("nor by an Enter that was on its way", own.stays(lambda: "joshua: who ada" not in t.said() and p.line == "who ada", 0.3), (p.line, t.said()[-200:]))
    time.sleep(0.3)
    t.key(apart.ENTER)
    p.that("the next Enter does it", t.until(lambda: "ada" in t.said().split("who ada")[-1]) and t.until(lambda: p.line == ""), t.said()[-300:])

    # What somebody was writing.
    mine = "a long paragraph,\nwritten with care"
    t.type(mine)
    p.click("who ada")
    p.that("a click keeps what stood there", t.until(lambda: p.line == "who ada"), p.line)
    t.key(Z, apart.CTRL)
    p.that("Ctrl+Z has it back, whole", t.until(lambda: p.line == mine), p.line)
    t.clear()
    t.type("status")
    time.sleep(0.4)
    t.key(apart.ENTER)
    p.that("and what came back so does not come once more", t.until(lambda: "Here now" in t.said()) and own.stays(lambda: p.line == "", 0.6), p.line)
    t.type(mine)
    p.click("who ada")
    t.until(lambda: p.line == "who ada")
    p.click("status")
    p.that("a second click takes the place of the first", t.until(lambda: p.line == "status"), p.line)
    t.key(ESC)
    p.that("Escape has back what was written, and not the first", t.until(lambda: p.line == mine), p.line)
    p.click("status")
    t.until(lambda: "shows what is open" in t.row())
    time.sleep(0.5)
    t.key(apart.ENTER)
    p.that("after Enter it stands there again by itself", t.until(lambda: t.said().count("Here now") > 1) and t.until(lambda: p.line == mine), p.line)
    t.key(Z, apart.CTRL)
    t.key(Z, apart.CTRL)
    p.that("and no line is there twice", mine not in t.said() and letters(p, "ada").count("->") == 0, t.said()[-300:])
    t.clear()

    # A drag is for the words, also when it begins on a thing.
    p.reads("And `who ada` once more.")  # where it can be seen in a low window too
    a = p.thing("who ada")
    before = p.line
    t.pull(a[2] - 20, a[3], a[2] + 20, a[3])  # and ends on it as well
    p.that("a drag within a thing is no click", own.stays(lambda: p.line == before, 0.5), p.line)
    t.pull(a[2], a[3], a[2] + 260, a[3])
    b = p.thing("who ada")
    t.click(b[2], b[3], 3)
    p.that("a drag that begins on it chooses words, and is no click", t.until(lambda: any(r[0] == "Copy what you chose" for r in t.shows()["menu"])) and p.line == before, (p.line, t.shows()["menu"]))
    t.key(ESC)
    p.that("Escape closes the menu, and does nothing else", t.until(lambda: not t.shows()["menu"]) and p.line == before and t.shown(), (t.shows()["menu"], p.line))


def menu(p):
    t = p.begin()
    p.reads("Ask who is here by `who ada`, or have a look with `status`.", wants=2)
    p.click("who ada", 3)
    p.that("the right button opens what can be done with it, the whole line first and then what it does",
           t.until(lambda: [r[0] for r in t.shows()["menu"]] == ["who ada", "shows who ada is, and what that one may say", "Put it on my line", "Run it", "What does it do?", "Make it a word of mine", "Make it a key of mine", "Copy it"]), t.shows()["menu"])
    p.that("and that alone does nothing", p.line == "" and "kind" not in t.said().split("`who ada`")[-1], t.said()[-200:])
    row, ran = next(r for r in t.shows()["menu"] if r[0] == "Run it"), lambda: t.said().count("joshua: who ada")
    for _ in range(8):  # one that is there within 0.4 s came with the menu. On a busy PC this check is not always so quick, and then it runs rightly
        t.key(ESC), t.until(lambda: not t.shows()["menu"])
        had, began = ran(), time.monotonic()
        p.click("who ada", 3), t.click(row[1], row[2])
        quick = time.monotonic() - began < 0.3
        nothing = own.stays(lambda: ran() == had, 0.3)
        if quick or nothing:
            break
    p.that("a press that came with the menu runs nothing", nothing, t.said()[-200:])
    p.click("who ada", 3)
    before = len(t.said())
    p.chooses("Run it")
    p.that("`Run it` does just what it showed", t.until(lambda: "joshua: who ada\n" in t.said()[before:] and "ada " in t.said()[before + 20:]), t.said()[before:])
    p.that("and the line is as it was", p.line == "", p.line)
    t.key(82)
    p.that("Up has it, as if it had been typed", t.until(lambda: p.line == "who ada"), p.line)
    t.clear()
    p.click("status", 3)
    p.chooses("What does it do?")
    p.that("what it does is help's own page of its word", t.until(lambda: "what runs, how it is, and who is here" in t.said()[-300:]), t.said()[-300:])
    p.click("status", 3)
    p.chooses("Make it a word of mine")
    p.that("a word of one's own begins on the line, and its name is still to be written", t.until(lambda: p.line == "alias  = status" and "it has no name yet" in t.row()), (p.line, t.row()))
    t.send(1, "how-goes-it")
    p.that("where the caret stands already", t.until(lambda: p.line == "alias how-goes-it = status"), p.line)
    time.sleep(0.45)
    t.key(apart.ENTER)
    p.that("and it is one then", t.until(lambda: "'how-goes-it' stands for `status` now" in t.said()), t.said()[-300:])
    p.reads("Then `how-goes-it` will do.", wants=1)
    a = p.thing("how-goes-it")
    t.point(a[2], a[3])
    p.that("one's own word is a thing too, and says whose it is", t.until(lambda: "shows what is open" in t.shows()["about"] and "a word of yours" in t.shows()["about"]), t.shows()["about"])
    # Its meaning is another by the time that it is run.
    p.click("how-goes-it", 3)
    t.until(lambda: t.shows()["menu"])
    p.write("aliases.txt", "how-goes-it = who ada\n")  # which could be run as well as the other
    time.sleep(1.2)
    before = len(t.said())
    p.chooses("Run it")
    p.that("what has come to mean something else meanwhile is not run", t.until(lambda: "Nothing was done: what the line comes to had changed" in t.said()[before:]) and "joshua: how-goes-it" not in t.said()[before:] and p.line == "how-goes-it", t.said()[before:])
    t.clear()
    p.click("status", 3)
    t.until(lambda: t.shows()["menu"])
    t.click(5, 300)
    p.that("a press beside it closes it, and nothing else", t.until(lambda: not t.shows()["menu"]) and p.line == "", (t.shows()["menu"], p.line))


def rows(p):
    """A block of WeaverOS's own words, one after the other onto the line: blocks.py has what one press does with them."""
    t = p.begin()
    p.reads("In this order:\n%s\nstatus\nwho ada\napps\n%s" % (TICKS, TICKS), wants=3)
    block = lambda: next((x for x in p.named(still=True) if x[0] == "block" and x[4] == "you"), [None, "", 5, 5, "you"])  # noqa: E731
    first = block()
    p.that("rows that belong together are one thing", first[1] == "status\nwho ada\napps", p.named())
    t.type("half a sentence")
    t.click(first[2], first[3], 3)
    p.that("its menu has all of them, whole, and what can be done with it", t.until(lambda: [r[0] for r in t.shows()["menu"]] == ["status", "who ada", "apps", "See it whole, and run it", "Put it on my line", "Copy it"]), t.shows()["menu"])
    p.chooses("Put it on my line")
    t.until(lambda: p.line == "status" and "shows what is open" in t.row())
    time.sleep(0.5)
    p.that("that puts the first on the line, and no more than that", p.line == "status" and t.shows()["comes"][:2] == ["status", 2] and "Here now" not in t.said(), (p.line, t.shows()["comes"]))
    t.key(apart.ENTER)
    p.that("once it has run, the next comes, and is not run", t.until(lambda: "Here now" in t.said() and p.line == "who ada") and own.stays(lambda: "joshua: who ada" not in t.said(), 0.5), (p.line, t.said()[-200:]))
    t.key(apart.ENTER)
    p.that("and then the last", t.until(lambda: p.line == "apps"), (p.line, t.said()[-200:]))
    time.sleep(0.5)
    t.key(apart.ENTER)
    p.that("after which there stands what had been written", t.until(lambda: p.line == "half a sentence" and t.shows()["comes"] == []), (p.line, t.shows()["comes"]))
    t.clear()

    # One that waits for the person's yes has not ended with that.
    lib = p.s.lib(PIECE, "check-piece" + LIB)
    p.reads("Two more:\n%s\nload counter %s\nread counter\n%s" % (TICKS, lib, TICKS), wants=1)
    a = next(x for x in reversed(p.named(True)) if x[0] == "block" and "read counter" in x[1] and x[4] == "you")
    t.click(a[2], a[3], 3)
    p.chooses("Put it on my line")
    t.until(lambda: "opens " in t.row() and " from " in t.row())
    time.sleep(0.5)
    t.key(apart.ENTER)
    p.that("while the session asks, the next does not come", until(lambda: "counter" in p.s.asked()) and own.stays(lambda: p.line == "", 0.8), (p.line, t.said()[-300:]))
    p.s.answer("counter", "allow")
    p.that("and once the person said yes, it does", t.until(lambda: p.line == "read counter", 15), (p.line, t.said()[-300:]))
    t.key(ESC)
    p.that("Escape lets go of them all", t.until(lambda: p.line == "" and t.shows()["comes"] == []), (p.line, t.shows()["comes"]))


def shell(p):
    """A line for a shell that stands by itself in a sentence. A block of them is in blocks.py."""
    t = p.begin()
    p.reads("In PowerShell: `git --version` alone, or `cmd /c echo first-%s`." % "one", wants=2)
    a = p.thing("git --version")
    t.point(a[2], a[3])
    p.that("a line for a shell is said to be none of ours", a[0] == "shell" and t.until(lambda: "a line for PowerShell, and none of WeaverOS's words" in t.shows()["about"]), (a, t.shows()["about"]))
    t.click(a[2], a[3])
    p.that("a click shows it whole, and opens no shell", t.until(lambda: "git --version" in t.shows()["block"] and "Run it" in t.shows()["block"]) and t.shows()["front"] == "" and "powershell" not in t.shows()["tabs"], (t.shows()["block"], t.shows()["tabs"]))
    time.sleep(0.45)
    t.send(1, "p")
    p.that("`p` puts it on the line instead, for a shell", t.until(lambda: p.line == "shell git --version" and "types it in PowerShell, in a tab, and does not enter it" in t.row()), (p.line, t.row()))
    time.sleep(0.5)
    t.key(apart.ENTER)
    p.that("where Enter types it there, and it is not entered", t.until(lambda: "is typed and not entered" in t.shows()["foot"], 40) and "git --version" in t.shows()["screen"] and "git version" not in t.shows()["screen"], (t.shows()["foot"], t.shows()["screen"]))
    time.sleep(0.5)
    t.key(apart.ENTER)
    p.that("and Enter there runs it", t.until(lambda: "git version" in t.shows()["screen"], 30), (t.shows()["foot"], t.shows()["screen"]))
    p.that("nothing in a program's tab is a thing of ours", not [x for x in t.shows()["things"] if x[4] == "you"], t.shows()["things"])
    t.until(lambda: t.shows()["foot"] == "Escape: done")
    t.key(ESC)
    t.until(lambda: t.shows()["front"] == "")
    p.click("git --version", 3)
    p.that("its menu has the line, and what can be done with it", t.until(lambda: [r[0] for r in t.shows()["menu"]] == ["git --version", "See it whole, and run it", "Put it on my line", "What does it do?", "Make it a word of mine", "Copy it"]), t.shows()["menu"])
    p.chooses("What does it do?")
    p.that("what it would run is said, by its place on the disk", t.until(lambda: "git is " in t.said() and "git.exe" in t.said()), t.said()[-300:])
    p.click("git --version")
    t.until(lambda: t.shows()["block"])
    time.sleep(0.45)
    t.key(apart.ENTER)
    p.that("and with one more Enter it is run", t.until(lambda: "git version" in t.shows()["screen"] and "All of it went well." in t.shows()["foot"], 40), (t.shows()["foot"], t.shows()["screen"]))
    t.key(ESC)
    t.until(lambda: t.shows()["front"] == "")
    # Typed by hand, and nobody said that it is for a shell.
    t.type("git --exec-path")
    p.that("a shell's line that somebody types is said to be one", t.until(lambda: t.row().startswith("that is for a shell, as `shell git --exec-path`: types it in PowerShell") and "Ctrl+Enter" in t.row()), t.row())
    time.sleep(0.5)
    t.key(apart.ENTER)
    p.that("Enter types it in one, and does not enter it", t.until(lambda: t.shows()["front"] == "powershell" and "is typed and not entered" in t.shows()["foot"] and "git --exec-path" in t.shows()["screen"], 40) and "git-core" not in t.shows()["screen"], (t.shows()["foot"], t.shows()["screen"][-300:]))
    p.that("and nobody had a letter by it", "->" not in letters(p, "vision").replace("vision -> joshua", ""), letters(p, "vision"))
    t.key(ESC)
    p.that("Escape lets go of it, and once more is done with the shell", t.until(lambda: t.shows()["foot"] == "Escape: done") and (t.key(ESC), t.until(lambda: t.shows()["front"] == ""))[1], (t.shows()["foot"], t.shows()["front"]))
    p.that("`shell` alone opens one", (t.type("shell"), t.until(lambda: "opens a shell in a tab" in t.row()), time.sleep(0.2), t.key(apart.ENTER), t.until(lambda: t.shows()["front"] == "powershell"))[-1], t.shows()["front"])


def files(p):
    t = p.begin()
    top = os.path.join(p.data, "a folder").replace("/", "\\") if system.WINDOWS else os.path.join(p.data, "a folder")
    os.makedirs(top)
    at = lambda name: os.path.join(top, name)  # noqa: E731
    for name, words in (("notes.md", b"\xef\xbb\xbf# Notes\r\n\r\nThen type `who grace`.\r\n"), ("odd.txt", b"\xff\xfe\x00"), ("long.txt", b"x" * 300000), ("field.zip", b"PK"), ("run.exe", b"MZ")):
        with open(at(name), "wb") as f:
            f.write(words)
    p.reads("All of it is in `%s`: `%s`, `%s`, `%s`, `%s`, `%s`; and not `%s`." % (top, *[at(n) for n in ("notes.md", "odd.txt", "long.txt", "field.zip", "run.exe", "gone.md")]), wants=6)
    named = [x[1] for x in t.shows()["things"] if x[0] == "file"]
    p.that("what is there is a thing, and what is not is none", set(named) == {top, *[at(n) for n in ("notes.md", "odd.txt", "long.txt", "field.zip", "run.exe")]}, named)
    a = p.thing("notes.md")
    t.point(a[2], a[3])
    p.that("the mouse at it says how large it is, and what a click does", t.until(lambda: " bytes, from " in t.shows()["about"] and "Click: read it here" in t.shows()["about"]), t.shows()["about"])
    t.click(a[2], a[3])
    p.that("a page is read here", t.until(lambda: "# Notes\n\nThen type `who grace`." in t.said()) and p.line == "", t.said()[-300:])
    p.click("who grace")
    p.that("and what is named in it can be clicked too", t.until(lambda: p.line == "who grace"), p.line)
    t.clear()
    p.click("odd.txt")
    p.that("one that is no text is said to be none", t.until(lambda: "it is no text" in t.said()), t.said()[-200:])
    for name, says in (("long.txt", "Its folder is open, with it chosen: "), ("run.exe", "Its folder is open, with it chosen: "), ("field.zip", "Its folder is open, with it chosen: ")):
        p.click(name)
        p.that("of %s only the folder is opened, and nothing is run" % name, t.until(lambda: says + at(name) in t.said()), t.said()[-200:])  # noqa: B023
    p.reads("Its folder is `%s`, with `%s` and `%s` in it." % (top, at("field.zip"), at("notes.md")), wants=3)  # said once more, as the first may be out of sight by now
    t.until(lambda: any(x[1] == top for x in t.shows()["things"]))
    folder = [x for x in t.shows()["things"] if x[1] == top][-1]
    t.click(folder[2], folder[3])
    p.that("a folder is opened", t.until(lambda: "Open: " + top in t.said()), t.said()[-200:])
    p.click("field.zip", 3)
    p.that("the menu of a file has its path first", t.until(lambda: t.shows()["menu"] and t.shows()["menu"][0][0] == at("field.zip")), t.shows()["menu"])
    p.chooses("Put `take` with it on my line")
    p.that("and `take` for what can be put in", t.until(lambda: p.line == 'take "%s"' % at("field.zip")), p.line)
    t.clear()
    a = p.thing("notes.md")
    os.remove(at("notes.md"))
    time.sleep(5.2)  # it is looked at anew after five seconds
    t.point(a[2], a[3])
    p.that("one that went meanwhile is said to be gone", t.until(lambda: "it is not there any more" in t.shows()["about"] or not any("notes.md" in x[1] for x in t.shows()["things"])), (t.shows()["about"], t.shows()["things"]))


def places(p):
    os.makedirs(os.path.join(p.data, "terminal", "faces"))
    with open(os.path.join(p.data, "terminal", "faces", "full.txt"), "w", encoding="utf-8") as f:
        f.write("split across 50\n  you\n  letters\n")
    t = p.begin()
    t.key(68 if system.WINDOWS else "F11")
    t.until(lambda: t.shows()["full"])
    p.reads("The newest: `status`, and `who ada`.", wants=4)
    t.until(lambda: any(x[4] == "letters" for x in t.shows()["things"]))
    p.that("in the widget of letters they are things too", [x[1] for x in t.shows()["things"] if x[4] == "letters"] == ["status", "who ada"], t.shows()["things"])
    a = p.thing("who ada", "letters")
    t.point(a[2], a[3])
    p.that("and say what they would do", t.until(lambda: "shows who ada is" in t.shows()["about"]), t.shows()["about"])
    t.click(a[2], a[3])
    p.that("a click there puts it on the line, and the keys are there", t.until(lambda: p.line == "who ada" and t.shows()["at"] == "you"), (p.line, t.shows()["at"]))
    t.clear()
    p.click("status", 3, "letters")
    p.chooses("Run it")
    p.that("and its menu runs what it shows", t.until(lambda: "Here now" in t.said()), t.said()[-200:])
    t.key(59 if system.WINDOWS else "F2")
    p.that("with buttons they are there as well", t.until(lambda: t.shows()["buttons"]) and t.until(lambda: [x[1] for x in t.shows()["things"] if x[4] == "letters"] == ["status", "who ada"]), t.shows()["things"])
    p.click("who ada", 1, "letters")
    p.that("and do the same", t.until(lambda: p.line == "who ada"), p.line)
    t.clear()
    # A few rows of a long letter are no letter that anybody has read.
    p.s.guest("post", "joshua", "x " * 700 + "`shutdown now`", who="ada")
    p.s.guest("post", "joshua", "a newer one", who="ada")
    t.until(lambda: "a newer one" in t.said())
    time.sleep(0.6)
    shown = next(x for x in t.shows()["places"] if x["what"] == "letters")["words"]
    half = "cmd /c echo " + "so-and-so " * 40 + "end"
    p.s.guest("post", "joshua", "`%s`%s" % (half, " x" * 300), who="ada")
    p.s.guest("post", "joshua", "the newest", who="ada")
    # A window that nobody touches looks for letters every three seconds, and shows them in a place some seconds later.
    in_place = lambda: next(x for x in t.shows()["places"] if x["what"] == "letters")["words"]  # noqa: E731
    p.that("both letters are in the place", t.until(lambda: "the newest" in in_place() and half[:60] in in_place(), 20), in_place()[:300])
    t.until(lambda: any(x[1] == half and x[4] == "you" for x in t.shows()["things"]))
    time.sleep(0.6)
    named = [(x[1], x[4]) for x in t.shows()["things"]]
    p.that("nor is one of which only the beginning is seen, though it is one where all of it is", (half, "you") in named and (half, "letters") not in named, named)
    p.that("what is cut off there is no thing", "shutdown now" not in [x[1] for x in t.shows()["things"] if x[4] == "letters"] and "shutdown now" in shown, (shown[-200:], t.shows()["things"]))


def help_(p):
    """On help's own pages a click goes from part to part and explains; the right button has the example for one's own line."""
    t = p.begin()
    t.key(68 if system.WINDOWS else "F11")
    t.until(lambda: t.shows()["full"])
    t.type("apps")
    t.key(60 if system.WINDOWS else "F3")
    spots = lambda: next((x["spots"] for x in t.shows()["places"] if x["what"] == "help"), [])  # noqa: E731
    p.that("help opens on the word that stands there", t.until(lambda: any(s[0].startswith("  > apps") for s in spots())), spots())
    for was in iter(spots, None):
        time.sleep(0.15)
        if was == spots():
            break
    s = next(s for s in spots() if s[0].startswith("  > apps garden"))
    t.click(s[1], s[2], 3)
    p.that("an example of its has a menu, and it is not run from there", t.until(lambda: [r[0] for r in t.shows()["menu"]][:1] == [s[0][4:]] and [r[0] for r in t.shows()["menu"]][2:] == ["Put it on my line", "Copy it"]), t.shows()["menu"])
    p.chooses("Put it on my line")
    p.that("it stands on one's own line then, and help is away", t.until(lambda: p.line == s[0][4:] and t.shows()["at"] == "you" and not spots()), (p.line, t.shows()["at"]))
    t.key(Z, apart.CTRL)
    p.that("and what stood there is kept", t.until(lambda: p.line == "apps"), p.line)


def of_a_row(p):
    """What a row can do, each with its key: by the right button on it, and by F10 on the one that is chosen."""
    t = p.begin()
    t.key(68 if system.WINDOWS else "F11")
    p.s.guest("post", "joshua", "The river goes through it.", who="ada")
    p.s.guest("post", "joshua", "The mill turns.", who="vision")
    said = lambda: next((x["words"] for x in t.shows()["places"] if x["what"] == "letters"), "")  # noqa: E731
    menu = lambda: [r[0] for r in t.shows().get("menu", [])]  # noqa: E731
    t.until(lambda: "The river" in said() and "The mill" in said(), 16)
    time.sleep(0.4)
    spot = next(s for x in t.shows()["places"] if x["what"] == "letters" for s in x["spots"] if "The river" in s[0])
    t.type("kept")
    t.click(spot[1], spot[2], 3)
    p.that("the right button on a row has all that it can do", t.until(lambda: [m.split()[-1] for m in menu()][1:4] == ["r", "Enter", "c"]) and menu()[0].startswith("ada: The river"), menu())
    p.that("each with its key beside it, and what the place can do after that", any(m.startswith("Answer") and m.endswith(" r") for m in menu()) and any(m.startswith("Options") and m.endswith(" o") for m in menu()) and "Letters" in menu(), menu())
    p.that("and does nothing by itself", not p.page_of("shown") and p.line == "kept", (t.shows()["at"], p.line))
    t.key(ESC)
    p.that("Escape leaves it, and that row has the keys", t.until(lambda: not menu() and t.shows()["at"] == "letters" and "> ada:" in said()), (t.shows()["at"], said()))
    t.key(67 if system.WINDOWS else "F10")
    p.that("F10 has the same", t.until(lambda: menu() and menu()[0].startswith("ada: The river")), menu())
    t.key(ESC)
    t.until(lambda: not menu())
    line_ = next(x for x in t.shows()["places"] if x["what"] == "you")["box"]
    t.point(line_[0] + 200, line_[1] + 120)  # elsewhere: where the mouse is brings the keys too
    t.key(67 if system.WINDOWS else "F10")
    t.until(menu)
    t.key(ESC)
    p.that("after a menu that a key opened they are there again too, wherever the mouse is", t.until(lambda: not menu()) and own.stays(lambda: t.shows()["at"] == "letters", 0.5), t.shows()["at"])
    who = next(s for x in t.shows()["places"] if x["what"] == "agents" for s in x["spots"] if "ada" in s[0])
    t.click(who[1], who[2], 3)
    t.until(lambda: menu() and menu()[0] == "ada")
    t.key(apart.ENTER)  # its first deed is one that opens a page
    p.that("an Enter that was on its way does nothing", own.stays(lambda: not p.page_of("shown"), 0.5), (menu(), t.shows()["at"]))
    t.key(ESC), t.until(lambda: not menu())
    # Its keys are its own: behind it Down would choose another row, and Enter open that.
    p.s.guest("post", "joshua", "Nothing is lost.", who="ada")
    t.click(who[1], who[2], 3)
    t.until(lambda: menu() and menu()[0] == "ada")
    time.sleep(0.45)
    if system.WINDOWS:  # all of it in one step, as in a slow one: each key counts
        t.at_once((2, "81 1 0 0"), (2, "81 0 0 0"), (2, "81 1 0 0"), (2, "81 0 0 0"), (2, "82 1 0 0"), (2, "82 0 0 0"), (2, "40 1 0 0"), (2, "40 0 0 0"))
    else:
        t.key(apart.DOWN)
        t.key(apart.ENTER)
    p.that("by the arrows one goes through it, and Enter does what is chosen", t.until(lambda: p.line == "post ada ") and not p.page_of("shown") and not menu(), (menu(), p.line, t.shows()["at"]))
    t.clear()
    # So with what is named in the log, while something stands on the line that an Enter would do.
    t.type("status")
    a = p.thing("help")
    t.click(a[2], a[3], 3)
    t.until(lambda: menu()[:1] == ["help"])
    for _ in range(3):
        t.key(apart.DOWN)
    t.key(ESC)
    p.that("nor does the line hear of them", t.until(lambda: not menu()) and own.stays(lambda: p.line == "status" and "joshua: status" not in t.said() and t.shows()["at"] == "you", 0.5), (p.line, t.shows()["at"]))
    if system.WINDOWS:  # Escape, a, Backspace, b in one step: the first is the menu's, the others are the line's, in the order of the fingers
        for _ in range(4):
            t.click(a[2], a[3], 3)
            t.until(lambda: menu()[:1] == ["help"])
            t.at_once((2, "41 1 0 0"), (2, "41 0 0 0"), (2, "4 1 0 0"), (1, "a"), (2, "4 0 0 0"),
                      (2, "42 1 0 0"), (2, "42 0 0 0"), (2, "5 1 0 0"), (1, "b"), (2, "5 0 0 0"))
            good = t.until(lambda: p.line == "statusb" and not menu(), 2)
            got = p.line
            t.clear(), t.type("status")
            if not good:
                break
        p.that("what is typed right behind the Escape that closed it comes in its order", good, got)
    t.click(a[2], a[3], 3)
    t.until(lambda: menu()[:1] == ["help"])
    time.sleep(0.45)
    t.key(apart.ENTER)
    p.that("and Enter in it puts that on the line, and does no more", t.until(lambda: p.line == "help") and own.stays(lambda: "joshua: " not in t.said(), 0.5), (p.line, t.said()[-200:]))
    t.clear()
    if system.WINDOWS:  # the space bar chooses as Enter does, and it writes as well: that is no part of what stands on the line then
        t.click(a[2], a[3], 3)
        t.until(lambda: menu()[:1] == ["help"])
        time.sleep(0.45)
        t.at_once((2, "44 1 0 0"), (1, " "), (2, "44 0 0 0"))
        p.that("the space bar does the same, and what it writes goes nowhere", t.until(lambda: p.line == "help") and own.stays(lambda: p.line == "help" and not menu(), 0.5), (p.line, menu()))
        t.clear()
    spot = next(s for x in t.shows()["places"] if x["what"] == "letters" for s in x["spots"] if "The river" in s[0])
    t.click(spot[1], spot[2])
    t.until(lambda: p.page_of("shown"))
    time.sleep(0.45)
    t.key(67 if system.WINDOWS else "F10")
    p.that("a letter's own page has one as well", t.until(lambda: any(m.startswith("Answer") for m in menu())), menu())
    t.key(ESC)
    t.until(lambda: not menu())
    p.that("and Escape leaves only the menu", own.stays(lambda: t.shows()["at"] == "shown", 0.5), t.shows()["at"])
    t.key(ESC), t.until(lambda: t.shows()["at"] == "letters"), t.key(ESC), t.until(lambda: t.shows()["at"] == "you")
    t.key(67 if system.WINDOWS else "F10")
    p.that("at the line it is nothing", own.stays(lambda: not menu() and t.shows()["at"] == "you", 0.5), menu())


def by_letter(p):
    """All that can be clicked gets a letter, and that letter clicks it."""
    t = p.begin()
    show = lambda: t.key(44 if system.WINDOWS else "space", apart.CTRL)  # noqa: E731
    takes = lambda: t.shows()["takes"]  # noqa: E731
    press = lambda letter: t.send(1, letter)  # noqa: E731
    named = lambda line, where: next((x[0] for x in takes() if x[1] == line and x[2] == where), "")  # noqa: E731
    p.s.guest("post", "joshua", "Look with `who ada`, and then `apps`.", who="ada")
    t.until(lambda: "and then" in t.said() and [x for x in p.named() if x[1] == "apps"])
    t.type("kept")
    show()
    p.that("one key gives each thing in sight a letter, what was said last first", t.until(lambda: [x[:2] for x in takes()][:2] == [["a", "apps"], ["s", "who ada"]]), takes())
    time.sleep(0.3)
    p.that("and nothing else is done by it", p.line == "kept", p.line)
    press("s")
    p.that("the letter does what a click does: the command stands on the line, and nothing is run", t.until(lambda: p.line == "who ada") and not takes() and "joshua: who ada" not in t.said(), (p.line, takes()))
    t.key(Z, apart.CTRL)
    p.that("and Ctrl+Z has back what stood there", t.until(lambda: p.line == "kept"), p.line)
    for what, away in (("Escape", lambda: t.key(ESC)), ("any other key", lambda: press("z")), ("the same key", show)):
        show()
        t.until(takes)
        away()
        p.that("%s puts them away, and is not typed" % what, t.until(lambda: not takes()) and own.stays(lambda: p.line == "kept", 0.3), (p.line, takes()))
    t.clear()
    if system.WINDOWS:
        for n in range(6):
            show()
            t.until(takes)
            t.at_once((2, "41 1 0 0"), (1, "and on"), (2, "41 0 0 0"))
            got = t.until(lambda: p.line == "and on", 2)
            if not got or n == 5:
                p.that("what is typed right behind that Escape, in the same step, is not lost", got, (n, p.line))
                break
            t.clear()
        t.clear()

    # Over the whole screen there are more than one row of keys has.
    t.key(68 if system.WINDOWS else "F11")
    for i in range(4):
        p.s.guest("post", "joshua", "Letter %d says `who grace`." % i, who="vision")
    said = lambda: next((x["words"] for x in t.shows()["places"] if x["what"] == "letters"), "")  # noqa: E731
    t.until(lambda: "Letter 3 says" in said(), 16)
    time.sleep(0.5)
    show()
    t.until(takes)
    all_ = [x[0] for x in takes()]
    p.that("then some have two, and none is the beginning of another", len(all_) > 9 and len(set(all_)) == len(all_) and not any(a != b and b.startswith(a) for a in all_ for b in all_), all_)
    p.that("a row has one too", named("1", "letters") and named("ada", "agents"), takes())
    was = {x[0]: x[1:3] for x in takes()}
    p.s.guest("post", "joshua", "One more, in between.", who="grace")
    t.until(lambda: "One more" in said(), 16)
    time.sleep(0.3)
    now = {x[0]: x[1:3] for x in takes()}
    p.that("what comes meanwhile gives none of them another meaning", now and all(was[k] == v for k, v in now.items()), (was, now))
    name = named("3", "letters")
    p.that("(which has two letters)", len(name) == 2, (name, takes()))
    press(name[0])
    p.that("the first of two does nothing yet", own.stays(lambda: takes() and not p.page_of("shown"), 0.3), takes())
    press(name[1])
    p.that("and the second one opens it", t.until(lambda: p.page_of("shown") and "Letter 3" in p.page_of("shown")["words"]), t.shows()["at"])
    time.sleep(0.45)
    show()
    p.that("on a page only what is on it has one", t.until(takes) and {x[2] for x in takes()} == {"shown"} and named("who grace", "shown"), takes())
    press(named("who grace", "shown"))
    p.that("which takes it from there", t.until(lambda: p.line == "who grace" and not p.page_of("shown")), p.line)
    t.clear()


def hostile(p):
    t = p.begin()
    share = "\\\\nobody-is-there\\x.zip" if system.WINDOWS else "/net/nobody"
    p.reads("Look at `status` " + " ".join("`%s`" % w for w in (
        "take \u202epiz.dleif", "take \u200bfield.zip", "t\u0430ke field.zip", "status" + " " * 80 + "shutdown now", "root", "take %s" % share, "\x1b[2Jstatus", "git status\u2028shutdown now", "post ada " + "x" * 700)) + " and that is all of it.")
    t.until(lambda: "that is all of it" in t.said())
    time.sleep(0.5)
    named = [x[1] for x in t.shows()["things"] if x[4] == "you"]
    at = max(i for i, n in enumerate(named) if n == "status")
    # On Linux a path is this machine's, whatever is mounted there (outside_linux.cpp).
    p.that("what an eye would miss, root, and what is on another PC are no things", named[at:] == ["status"] + ([] if system.WINDOWS else ["take " + share]), named)
    p.reads("%s\nstatus\nshutdown now \\\nand more\nwho ada\n%s\nthe end" % (TICKS, TICKS), wants=2)
    t.until(lambda: "the end" in t.said())
    a = [x for x in t.shows()["things"] if x[1] == "status"][-1]
    t.point(a[2], a[3])
    t.until(lambda: "shows what is open" in t.shows()["about"])
    p.that("what stands behind half of a line does not follow on what was before it", "belong together" not in t.shows()["about"], t.shows()["about"])
    # Many at once, and no key or click decides what came up only now.
    for i in range(3):
        p.s.guest("post", "joshua", "\n".join("`status` %d" % n for n in range(40)), who="ada")
    t.until(lambda: "39" in t.said())
    before = t.said()
    t.key(apart.ENTER)
    p.that("a letter that comes while one presses Enter runs nothing", own.stays(lambda: "Here now" not in t.said()[len(before):], 0.4), t.said()[len(before):])


def beside(p):
    """All that can be clicked, but where one types: the row at the top, what stands there while one arranges, the bar at the foot, and every row of a place.
    The keys belong to the line, to a place or to a program: whatever takes them by itself has Tab end at it, and Enter press it, and nothing
    shows that (terminal/head_word.hpp)."""
    t = p.begin()
    F4, F11 = (61, 68) if system.WINDOWS else ("F4", "F11")
    t.key(F11), t.until(lambda: t.shows()["full"]), t.key(F4), t.until(lambda: t.shows()["editing"])
    t.until(lambda: any("Done" in words for words, *_ in t.shows()["clicked"]))
    all_ = t.shows()["clicked"]
    seen = " ".join(words for words, _, in_place in all_ if not in_place)
    p.that("everything there is gone through: the keys at the top, what one arranges with, the bar at the foot", sum(not in_place for _, _, in_place in all_) > 8 and "Done" in seen and "Otherwise?" in seen and "[+]" in seen, all_)
    p.that("and the rows of the places", any("ada" in words for words, _, in_place in all_ if in_place), all_)
    p.that("none of it takes the keys", not any(takes for _, takes, _ in all_), [words or "one that has no words now" for words, takes, _ in all_ if takes])
    t.key(ESC), t.until(lambda: not t.shows()["editing"])
    t.gives("run cmd /k prompt $G" if system.WINDOWS else "run sh")
    t.until(lambda: t.shows()["front"], 20)
    t.key(apart.TAB)
    p.that("so Tab in a program is the program's", own.stays(lambda: t.shows()["front"] and t.shows()["voice"] == "PROGRAM", 0.5), t.shows()["voice"])
    t.key(apart.TAB, apart.CTRL), t.until(lambda: not t.shows()["front"])
    p.that("and back from it what one types is on the line, and Enter enters that", t.enter("status", "Here now"), (p.line, t.said()[-300:]))


PARTS = {f.__name__: (f, {}) for f in (line, menu, rows, shell, files, places, of_a_row, by_letter, hostile, beside)}
PARTS["rows"], PARTS["help"] = (rows, {"asking": True}), (help_, {})

if __name__ == "__main__":
    sys.exit(own.tried(Clicks, PARTS))
