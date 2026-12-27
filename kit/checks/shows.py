"""shows: `show`, with real keys and clicks: a letter whole on a page over the window, from its first row to its last, with who, when,
about what and the ones beside it in its talk; its keys, what is named in it, and that Escape is where one was. For terminal/shows,
written and show_place. On a desktop that is not shown.
"""
CHECK = {"seconds": 90, "needs": ["desk"], "parts": {"letter": {}, "look": {}, "keys": {}, "finds": {}, "behind": {"needs": ["desk", "windows"]}, "held": {"needs": ["desk", "windows"]}, "none": {}}}

import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from terminal import apart  # noqa: E402
from clicks import Clicks, ESC, Z  # noqa: E402
from trial import own, system  # noqa: E402

LONG = "Here is all of it.\n\nLook with `who ada`, and\n```\nstatus\n```\n" + "\n".join("%d. A row of a letter that is too long for the widget, which cuts it off." % (i + 1) for i in range(60)) + "\nThe very end."
PAGE_DOWN, HOME, END, LEFT, RIGHT, BACKSPACE = 78, 74, 77, 80, 79, 42


class Shows(Clicks):
    def page(self):
        """What lies over the window now, or nothing."""
        return next((x for x in self.t.shows()["places"] if x["what"] == "shown"), None)

    def says(self):
        return (self.page() or {"words": ""})["words"]

    def letters(self, *all_):
        for who, to, about, words in all_:
            self.s.guest("post", to, *(["--about", about] if about else []), words, who=who)

    def shows(self, line):
        """Typed as anybody would, and Enter once the row under it has said what that does."""
        self.t.type(line)
        self.t.until(lambda: "shows" in self.t.row() or "lists" in self.t.row())
        self.t.key(apart.ENTER)

    def sees(self, spot):
        """Whether these words of the page stand inside of its box."""
        page = self.page() or {"spots": [], "y": 0, "tall": 0}
        return any(spot in s[0] and page["y"] < s[2] < page["y"] + page["tall"] for s in page["spots"])


def letter(p):
    t = p.begin()
    p.letters(("vision", "joshua", "", "The first of them."), ("joshua", "vision", "", "And my answer."), ("vision", "joshua", "", LONG), ("ada", "joshua", "the realm", "A river goes through it."),
              ("joshua", "vision", "", "That is a long one."), ("ada", "grace", "the realm", "Do you see it too?"))
    t.until(lambda: "through it" in t.said() and "too long" in t.said())
    t.type("show letter 3")
    p.that("the row under the line says what Enter does", t.until(lambda: t.row() == "shows letter 3 whole, with the ones before and after it in its talk"), t.row())
    t.key(apart.ENTER)
    t.until(lambda: p.page())
    t.send(1, "b")
    p.that("a letter typed right behind that Enter is no key: it was on its way to the line", own.stays(lambda: p.says().startswith("Letter 3"), 0.3), p.says()[:60])
    p.that("the letter stands there whole, from its first row to its last", t.until(lambda: LONG.replace("\n", "") in p.says().replace("\n  ", "").replace("\n", "")), p.says()[-300:])
    said = p.says()
    p.that("with who, to whom and when, and the ones before and after it", "vision  to you" in said and "today, " in said and "you:  And my answer." in said and "you:  That is a long one." in said, said[:200])
    p.that("and no other talk's", "river" not in said and "3 of 4 in this talk" in said, said[:200])
    p.that("its beginning is what one sees", t.until(lambda: p.sees("to you")), (p.page() or {}).get("spots"))
    p.that("nothing is on the line, and the keys are there", p.line == "" and t.shows()["at"] == "shown", (p.line, t.shows()["at"]))
    p.that("what is named in it is a thing", t.until(lambda: {"who ada", "status"} <= {x[1] for x in t.shows()["things"] if x[4] == ""}), t.shows()["things"])
    time.sleep(0.45)
    t.key(PAGE_DOWN)
    t.key(77)
    p.that("End goes to its end, and the one after it is in sight", t.until(lambda: p.sees("That is a long one")), (p.page() or {}).get("spots"))
    t.key(HOME)
    t.until(lambda: p.sees("And my answer"))
    t.send(1, "b")
    p.that("`b` goes to the one before it", t.until(lambda: "Letter 2 (2 of 4" in p.says()), p.says()[:120])
    time.sleep(0.45)
    t.key(RIGHT)
    p.that("and Right to the one after", t.until(lambda: "Letter 3 (" in p.says()), p.says()[:120])
    time.sleep(0.45)
    t.key(BACKSPACE)
    p.that("Backspace goes back to what one had before", t.until(lambda: "Letter 2 (" in p.says()), p.says()[:120])
    time.sleep(0.45)
    t.send(1, "n")
    t.until(lambda: "Letter 3 (" in p.says())
    p.letters(("vision", "joshua", "", "One more, just now."))
    p.that("one that comes meanwhile is counted in it", t.until(lambda: "3 of 5 in this talk" in p.says(), 16), p.says()[:120])

    # What is named in it, by a click.
    a = p.thing("who ada", "")
    t.click(a[2], a[3])
    p.that("a click on a command puts it on the line, and the page is away", t.until(lambda: p.line == "who ada" and not p.page()), (p.line, bool(p.page())))
    t.clear()

    # Answering it.
    p.shows("show letter 4")
    p.that("a talk with a name has all of it, whoever wrote", t.until(lambda: "1 of 2 in this talk" in p.says() and "to grace" not in p.says() and "ada" in p.says() and "Do you see it too?" in p.says()), p.says()[:300])
    p.that("and says what it is about", "to you, about the realm" in p.says(), p.says()[:200])
    time.sleep(0.45)
    t.send(1, "r")
    p.that("`r` answers it, in its talk", t.until(lambda: p.line == 'post ada --about "the realm" '), p.line)
    t.send(1, "I see it.")
    p.that("and that is a letter that goes", t.until(lambda: "ada" in t.row() and "I see it." in t.row()), t.row())
    t.clear()

    # Leaving it.
    mine = "half of a thought"
    p.shows("show last letter")
    p.that("the last letter is the last that came to one", t.until(lambda: "One more, just now." in p.says()), p.says()[:300])
    t.key(ESC)
    p.that("Escape leaves it, and one is at the line", t.until(lambda: not p.page() and t.shows()["at"] == "you"), t.shows()["at"])
    t.type(mine)
    p.that("where one types on", t.until(lambda: p.line == mine), p.line)
    p.that("nothing of it was sent or run", "who ada" not in "".join(x for x in t.said().splitlines() if x.startswith("joshua:")), t.said()[-300:])


def none(p):
    t = p.begin()
    p.letters(("vision", "joshua", "", "The only one."), ("vision", "ada", "", "This is hers alone."))
    t.until(lambda: "The only one." in t.said())
    p.shows("show letter 2")
    p.that("one that is somebody else's is not shown, and is not said to be there", t.until(lambda: "There is no letter 2 that you may read. The last that came to you is `show letter 1`." in t.said()) and not p.page() and "hers alone" not in t.said(), t.said()[-200:])
    p.shows("show letter 174")
    p.that("nor is one that nobody wrote", t.until(lambda: "There is no letter 174 that you may read." in t.said()) and not p.page(), t.said()[-200:])
    p.shows("show last letter from grace")
    p.that("and somebody who never wrote is named", t.until(lambda: "No letter came to you from grace yet." in t.said()), t.said()[-200:])
    t.type("show leter 1")
    p.that("a slip is said, with what would do", t.until(lambda: "show letter 1" in t.row()), t.row())
    t.key(43)
    p.that("and Tab puts that in", t.until(lambda: p.line == "show letter 1"), p.line)
    t.clear()
    t.type("show me what you did")
    p.that("a sentence is a letter to somebody, as ever", t.until(lambda: "show me what you did" in t.row() and "shows" not in t.row()), t.row())
    t.clear()
    t.enter("show")
    p.that("alone it says what it can show", t.until(lambda: "`show letter 174`" in t.said()), t.said()[-300:])
    p.shows("show letters")
    p.that("the list has those that one may read", t.until(lambda: "Letters (1)" in p.says() and "The only one." in p.says()), p.says()[:200])
    time.sleep(0.45)
    t.key(apart.ENTER)
    p.that("and Enter opens the one that is chosen", t.until(lambda: p.says().startswith("Letter 1")), p.says()[:120])
    t.key(60 if system.WINDOWS else "F3")
    p.that("F3 is help, in its place", t.until(lambda: any(x["what"] == "help" for x in t.shows()["places"]) and not p.page()), [x["what"] for x in t.shows()["places"]])
    t.key(ESC)
    t.until(lambda: not any(x["what"] == "help" for x in t.shows()["places"]))
    p.that("and from there one is at the line again", t.until(lambda: t.shows()["at"] == "you"), t.shows()["at"])


MEANT = """**Two rows** to run:
```text
status
who grace
```
| What | How |
|---|---|
| Ada | `who ada` says who she is |

- Or `who vision`, in a list.
- And `who` with two stars in it: `who **ada**`.
"""
# Each of these would be read as something else than it is, were its signs taken away.
TRICKS = """``` status, and nothing else is run by it
shutdown now
```
| `who ada` |
|---|
| run a \\| b |

letter **1**, and [status](https://elsewhere.example)
```
never ended: `apps`"""


def look(p):
    """A letter as it was meant: its signs are gone, and what is named in it stands where it is seen."""
    t = p.begin()
    p.letters(("vision", "joshua", "", MEANT), ("ada", "joshua", "", TRICKS))
    t.until(lambda: "never ended" in t.said())
    p.shows("show letter 1")
    t.until(lambda: p.page())
    here = lambda: [x for x in p.named(True) if x[4] == ""]  # noqa: E731
    p.that("what is named in it is there without its signs", t.until(lambda: [x[1] for x in here()] == ["status\nwho grace", "who ada", "who vision", "who", "who **ada**"]), here())
    rows = {x[1]: x for x in here()}
    p.that("each in the place where it is seen: under each other in a block, and further to the right in a table", rows["status\nwho grace"][3] < rows["who ada"][3] < rows["who vision"][3] and rows["who ada"][2] > rows["who vision"][2], here())
    for line in ("who ada", "who vision"):  # out of the table, and out of the list
        a = next(x for x in here() if x[1] == line)
        t.click(a[2], a[3])
        p.that("a click on `%s` puts just that on the line" % line, t.until(lambda: p.line == line), p.line)  # noqa: B023
        t.clear()
        p.shows("show letter 1")
        t.until(lambda: p.page())
    a = next(x for x in here() if x[1] == "status\nwho grace")
    t.click(a[2], a[3], 3)
    p.that("rows of a block are one thing here too", t.until(lambda: [r[0] for r in t.shows()["menu"]][:3] == ["status", "who grace", "See it whole, and run it"]), t.shows()["menu"])
    t.key(ESC)
    t.until(lambda: not t.shows()["menu"])
    p.shows("show letter 2") if not p.page() else (t.key(ESC), t.until(lambda: not p.page()), p.shows("show letter 2"))
    p.that("in one that would have us read something else, only what is seen whole is a thing", t.until(lambda: [x[1] for x in here()] == ["who ada"]), here())
    p.that("and all that is not known stands there as it was typed", "[status](https://elsewhere.example)" in p.says() and "``` status, and nothing else is run by it" in p.says(), p.says())
    t.key(ESC)
    t.until(lambda: not p.page())
    # The widget keeps the rows, and shows what is bold and what is set apart.
    t.key(68 if system.WINDOWS else "F11")
    t.until(lambda: t.shows()["full"])
    p.letters(("vision", "joshua", "", "**Now** `who ada`, and\n```\ntake a**b**.zip\n```"))
    there = lambda: [x for x in p.named(True) if x[4] == "letters"]  # noqa: E731
    p.that("in the widget too a thing reads as it is run, in a block with every sign in it", t.until(lambda: [x[1] for x in there()] == ["who ada", "take a**b**.zip"], 16), there())
    a = next((x for x in there() if x[1] == "who ada"), [0, 0, 5, 5])
    t.click(a[2], a[3])
    p.that("and stands under the mouse where it is seen", t.until(lambda: p.line == "who ada"), p.line)


def keys(p):
    """From the widget to what a letter names, without the mouse: and the same keys do the same in both."""
    t = p.begin()
    ends = lambda: t.shows()["at"]  # noqa: E731
    p.letters(("vision", "joshua", "", "Look with `who ada`, and\n```\nstatus\nwho vision\n```\n" + "\n".join("%d. A row that is only read." % i for i in range(40)) + "\nAnd `apps` at its end."),
              ("ada", "joshua", "", "One thing alone:\n```\nstatus\nwho grace\n```"))
    t.until(lambda: "One thing alone" in t.said())
    t.key(68 if system.WINDOWS else "F11")
    t.until(lambda: any(x["what"] == "letters" and "One thing alone" in x["words"] for x in t.shows()["places"]), 16)
    n = [x["what"] for x in t.shows()["places"]].index("letters")
    t.key(30 + n if system.WINDOWS else str(n + 1), apart.ALT)
    p.that("a number goes to the letters", t.until(lambda: ends() == "letters"), ends())
    t.key(BACKSPACE)
    p.that("Backspace is one step back, and never leaves", own.stays(lambda: ends() == "letters", 0.4), ends())
    t.until(lambda: "[Enter] Open it" in next(x for x in t.shows()["places"] if x["what"] == "letters")["words"])
    t.key(apart.ENTER)
    p.that("Enter opens the letter that is chosen, on a page of its own", t.until(lambda: p.says().startswith("Letter 2")), p.says()[:80])
    p.that("which says by which key what it names is taken", t.until(lambda: "[Enter] See it whole, and run it" in p.says() or "[Enter] Take it" in p.says()) and "[Tab]" not in p.says(), p.says())
    time.sleep(0.45)
    t.key(BACKSPACE)
    p.that("nor does Backspace leave that one", own.stays(lambda: p.page() is not None, 0.4))
    t.key(apart.ENTER)
    p.that("of one thing alone Enter shows the steps, and runs none", t.until(lambda: "2 steps" in (t.shows().get("block") or "")) and "Here now" not in t.said(), t.shows().get("block"))
    t.key(ESC)
    t.until(lambda: not t.shows().get("block"))
    p.that("Escape goes back to the letter", p.page() is not None and ends() == "shown", ends())
    p.that("with that still stood on", p.page()["on"] != "", p.page()["on"])
    t.key(ESC)
    t.until(lambda: p.page()["on"] == "")
    t.key(ESC)
    p.that("one more lets it go, and one more is back at the letters", t.until(lambda: not p.page() and ends() == "letters"), ends())

    t.key(apart.DOWN)
    t.key(apart.ENTER)
    t.until(lambda: p.says().startswith("Letter 1"))
    p.that("of several it says how many", t.until(lambda: "[Tab] 3 things to take here" in p.says()), p.says()[-300:])
    time.sleep(0.45)
    t.key(apart.ENTER)
    p.that("Enter goes to the first of several, and takes none", t.until(lambda: p.page()["on"] == "who ada") and own.stays(lambda: p.line == "" and p.page() is not None, 0.4), (p.page(), p.line))
    t.key(BACKSPACE)
    t.until(lambda: p.page()["on"] == "")
    seen = []
    for _ in range(4):
        t.key(apart.TAB)
        time.sleep(0.2)
        seen.append((p.page()["on"], p.sees("And `apps` at its end") or p.page()["on"] != "apps"))
    p.that("Tab goes from one to the next, and round again", [x[0].split("\n")[0] for x in seen] == ["who ada", "status", "apps", "who ada"], seen)
    # As fast as they come: none is lost while the page is built anew. Each has a picture of its own, and they go round three times: only
    # the key behind them says that all are through.
    both = lambda key: [(2, "%s 1 0 0" % key), (2, "%s 0 0 0" % key)]  # noqa: E731
    t.at_once(*both(apart.TAB) * 9, *both(END))
    p.that("however fast they come", t.until(lambda: p.page()["on"] == "who ada" and p.sees("And `apps` at its end")), p.page()["on"])
    t.key(apart.TAB, apart.SHIFT)
    p.that("Shift+Tab goes back", t.until(lambda: p.page()["on"] == "apps"), p.page()["on"])
    here = lambda: next((x for x in p.named(True) if x[1] == "apps" and x[4] == ""), [0, 0, 0, -1])  # noqa: E731
    p.that("and what is stood on is in sight", p.page()["y"] < here()[3] < p.page()["y"] + p.page()["tall"], (here(), p.page()["y"], p.page()["tall"]))
    t.key(apart.ENTER)
    p.that("Enter puts it on the line, and runs nothing", t.until(lambda: p.line == "apps" and not p.page()) and "joshua: apps" not in t.said(), (p.line, t.said()[-200:]))
    t.clear()

    # As one who is used to two clicks: the second one falls on the page that has just come up, and there on a row, or on a thing.
    p.letters(("grace", "joshua", "", "\n".join([" ".join(["`who ada`"] * 14)] * 6)), ("ada", "joshua", "", "The newest of hers."))
    t.until(lambda: "The newest of hers." in t.said())
    time.sleep(0.6)
    for who, words, page in (("ada", "The newest of hers.", "Letter 4"), ("grace", "`who ada`", "Letter 3")):
        place = next(x for x in t.shows()["places"] if x["what"] == "letters")
        at = place["box"][0] + 30, next(s for s in place["spots"] if words in s[0])[2]
        t.click(*at)
        t.until(lambda: p.page())
        t.click(*at)
        p.that("the second of two quick clicks does nothing on the letter of %s" % who, t.until(lambda: p.says().startswith(page)) and own.stays(lambda: p.says().startswith(page) and p.line == "", 0.8), (p.says()[:80], p.line))  # noqa: B023
        for back in ("letters", "you"):
            t.key(ESC)
            t.until(lambda: ends() == back)  # noqa: B023
        time.sleep(0.3)

    # But every other click is one, however soon it comes: on a thing right after the letter was opened, by a click or by typing.
    place = next(x for x in t.shows()["places"] if x["what"] == "letters")
    at = place["box"][0] + 30, next(s for s in place["spots"] if "`who ada`" in s[0])[2]
    t.click(*at)
    t.until(lambda: p.page())
    t.click(at[0] + 90, at[1] + 40)
    p.that("a click elsewhere on the page counts, right behind the one that opened it", t.until(lambda: p.line == "who ada" and not p.page()), (p.line, p.says()[:80]))
    t.clear()
    p.shows("show letter 3")
    t.until(lambda: p.page())
    t.click(at[0] + 90, at[1] + 40)
    p.that("and so does the first one on a page that was asked for by typing", t.until(lambda: p.line == "who ada" and not p.page()), (p.line, p.says()[:80]))
    t.clear()

    # News, while nobody is at the letters; and then no session, where what the widget has can still be read whole.
    p.letters(("ada", "joshua", "", "And this is new."))
    t.until(lambda: "And this is new." in t.said())
    time.sleep(0.5)
    p.s.stop()
    t.type("who")
    t.until(lambda: "no session" in t.row() or "closed its door" in t.row())
    t.clear()
    t.key(30 + n if system.WINDOWS else str(n + 1), apart.ALT)
    t.until(lambda: ends() == "letters")
    chosen = lambda: next((r for x in t.shows()["places"] if x["what"] == "letters" for r in x["words"].splitlines() if r.startswith("> ")), "")  # noqa: E731
    p.that("whoever goes to the letters stands on the newest", t.until(lambda: "And this is new." in chosen()), chosen())
    t.key(apart.ENTER)
    p.that("and reads it whole, where no session is too", t.until(lambda: p.says().startswith("Letter 5")), p.says()[:80])
    t.key(ESC)
    t.until(lambda: not p.page() and "And this is new." in chosen())  # the rows stand otherwise once the keys are there
    time.sleep(0.3)
    spot = lambda: next((s for x in t.shows()["places"] if x["what"] == "letters" for s in x["spots"] if "One thing alone" in s[0]), [0, 5, 5])  # noqa: E731
    t.click(*spot()[1:3])
    p.that("one click opens a letter, whichever is chosen", t.until(lambda: p.says().startswith("Letter 2")), p.says()[:80])
    for back in ("letters", "you"):
        t.key(ESC)
        t.until(lambda: ends() == back)  # noqa: B023
    time.sleep(0.3)
    t.click(*spot()[1:3])
    p.that("and also from the line", t.until(lambda: p.says().startswith("Letter 2")), p.says()[:80])
    t.key(ESC)
    t.until(lambda: not p.page())
    t.key(apart.UP)
    p.that("the arrows choose, and open nothing", t.until(lambda: "The newest of hers." in chosen() or "who ada" in chosen()) and own.stays(lambda: not p.page(), 0.5), chosen())


def finds(p):
    """`/` and Ctrl+F: only those letters stay that have the words one types."""
    t = p.begin()
    at = lambda: t.shows()["at"]  # noqa: E731
    p.letters(("ada", "joshua", "the realm", "A river goes through it."), ("vision", "joshua", "", "The mill turns, by the river."), ("joshua", "vision", "", "Good, and the bridge?"),
              ("vision", "joshua", "", "It holds. " + "One more sentence that nobody looks for. " * 8 + "Its lantern is lit."), ("grace", "joshua", "", "Reply when you can."))
    t.until(lambda: "Reply when" in t.said())
    t.type("kept")
    t.key(9 if system.WINDOWS else "f", apart.CTRL)
    p.that("Ctrl+F has all letters, and a caret for the words", t.until(lambda: "Letters (5)" in p.says() and "find > |" in p.says()), p.says())
    p.that("and what stands on the line stays there", p.line == "kept", p.line)
    t.send(1, "river")
    p.that("only those stay that have them", t.until(lambda: "Letters (2 of 5)" in p.says() and "mill" in p.says() and "A river" in p.says() and "bridge" not in p.says()), p.says())
    t.send(1, " ada")
    p.that("in any part of them, also by who wrote it", t.until(lambda: "Letters (1 of 5)" in p.says() and "mill" not in p.says()), p.says())
    t.key(apart.ENTER)
    p.that("Enter opens the one that is chosen", t.until(lambda: p.says().startswith("Letter 1")), p.says()[:80])
    time.sleep(0.45)
    t.key(BACKSPACE)
    p.that("and Backspace goes back to those that were found", t.until(lambda: "Letters (1 of 5)" in p.says() and "find > river ada|" in p.says()), p.says())
    t.key(ESC)
    p.that("Escape has all of them back", t.until(lambda: "Letters (5)" in p.says() and "find > |" in p.says()), p.says())
    t.at_once((1, "lantern"), (2, "%s 1 0 0" % apart.ENTER), (2, "%s 0 0 0" % apart.ENTER))
    p.that("Enter right behind the words, in the same step, opens the one that they leave", t.until(lambda: p.says().startswith("Letter ") and "lantern is lit" in p.says()), p.says()[:300])
    time.sleep(0.45)
    t.key(BACKSPACE), t.until(lambda: "find > lantern|" in p.says())
    t.key(ESC), t.until(lambda: "find > |" in p.says())
    t.send(1, "lantern")
    p.that("one that has it far behind its beginning is shown from there", t.until(lambda: "Letters (1 of 5)" in p.says() and "Its lantern is lit." in p.says() and "It holds." not in p.says()), p.says())
    t.send(1, "s and more")
    p.that("where none has them, that is said", t.until(lambda: "No letter has all of these words." in p.says()), p.says())
    t.key(ESC), t.until(lambda: "find > |" in p.says()), t.key(ESC)
    p.that("one more Escape is back at the line", t.until(lambda: not p.page() and at() == "you") and p.line == "kept", (at(), p.line))
    t.clear()

    if system.WINDOWS:  # and Ctrl+F with the words right behind it, in one step
        t.at_once((2, "224 1 0 64"), (2, "9 1 0 64"), (2, "9 0 0 64"), (2, "224 0 0 0"), *(part for letter_ in "river" for part in apart.keyed(letter_)))
        p.that("the words right behind Ctrl+F are what is looked for", t.until(lambda: "find > river|" in p.says()) and p.line == "", (p.says()[:120], p.line))
        t.key(ESC), t.until(lambda: "find > |" in p.says()), t.key(ESC), t.until(lambda: not p.page())

    # From the widget, by somebody who types fast: `r` would begin an answer there, and `x` close the place.
    t.key(68 if system.WINDOWS else "F11")
    t.until(lambda: any(x["what"] == "letters" and "Reply when" in x["words"] for x in t.shows()["places"]), 16)
    n = [x["what"] for x in t.shows()["places"]].index("letters")
    t.key(30 + n if system.WINDOWS else str(n + 1), apart.ALT)
    t.until(lambda: at() == "letters")
    time.sleep(0.45)
    places = [x["what"] for x in t.shows()["places"]]
    t.send(1, "/")
    for letter_ in "rix":
        t.send(1, letter_)
    p.that("`/` in the letters does the same, and what is typed right behind it are the words", t.until(lambda: "find > rix|" in p.says()) and p.line == "", (p.says()[:200], p.line))
    t.key(BACKSPACE), t.send(1, "ver")
    p.that("which can be mended", t.until(lambda: "find > river|" in p.says() and "Letters (2 of 5)" in p.says()), p.says()[:200])
    t.key(ESC), t.until(lambda: "find > |" in p.says()), t.key(ESC)
    p.that("and Escape is back there, with all places as they were", t.until(lambda: at() == "letters") and [x["what"] for x in t.shows()["places"]] == places, (at(), places))


def behind(p):
    """`r` begins an answer on the line, and what is written on right behind it belongs to that: also when all of it comes in one step,
    as on a busy PC. Before, the keys that came with it went to the place that had been left, or to nobody."""
    t = p.begin()
    at = lambda: t.shows()["at"]  # noqa: E731
    p.letters(("ada", "joshua", "", "Is it so?"))
    t.key(68)
    t.until(lambda: any(x["what"] == "letters" and "Is it so?" in x["words"] for x in t.shows()["places"]), 16)
    names = [x["what"] for x in t.shows()["places"]]
    for what, whom, place in (("the letters", "ada", "letters"), ("Agents", "vision", "agents"), ("a letter's own page", "ada", "letters")):
        t.key(30 + names.index(place), apart.ALT)
        t.until(lambda: at() == place)  # noqa: B023
        if "page" in what:
            t.key(apart.ENTER), t.until(lambda: p.page())
        time.sleep(0.5)
        t.at_once(*(part for letter_ in "rYes, it is." for part in apart.keyed(letter_)))
        p.that("an answer that is written on right behind `r` is whole, in %s" % what, t.until(lambda: p.line == "post %s Yes, it is." % whom) and at() == "you", (p.line, at()))  # noqa: B023
        t.clear()


def held(p):
    """A key that is held repeats some thirty times a second. Where a step is slow, nothing of that is kept for afterwards: a list stands
    still as the finger goes up, at most a step later. On a line all of it counts, as anywhere."""
    t = p.begin()
    p.s.guest("post", "joshua", "The last of them.", who="ada")
    for i in range(44):
        p.s.guest("post", "joshua", "Letter %02d." % i, who="ada")
    p.shows("show letters")
    chosen = lambda: next((r for r in p.says().splitlines() if r.startswith("> ")), "")  # noqa: E731
    t.until(lambda: "Letters (45" in p.says() and chosen(), 16)
    rows = lambda: [r[2:] for r in p.says().splitlines() if " ada" in r and " to you:" in r]  # noqa: E731
    stands = lambda: rows().index(chosen()[2:])  # noqa: E731
    time.sleep(0.6)
    down, again, up = (2, "%d 1 0 0" % apart.DOWN), (2, "%d 1 1 0" % apart.DOWN), (2, "%d 0 0 0" % apart.DOWN)
    p.that("(the first is chosen)", stands() == 0, chosen())
    t.at_once(down, *[again] * 40, up)
    time.sleep(0.5)
    p.that("forty repeats and the going up in one step go one or two rows on, and it stands", 1 <= stands() <= 3 and own.stays(lambda n=stands(): stands() == n, 0.6), (stands(), chosen()))
    was = stands()
    for _ in range(5):
        t.at_once(down, up)
        time.sleep(0.05)
    p.that("but each press of a finger counts", t.until(lambda: stands() == was + 5), (was, stands()))
    t.at_once(*[down, up] * 5)
    p.that("also five in one step", t.until(lambda: stands() == was + 10), (was, stands()))
    # A letter that is held writes as often as it repeats, and none of that is kept either: `b` and `n` go through a talk.
    t.key(apart.ENTER), t.until(lambda: p.says().startswith("Letter "))
    time.sleep(0.6)
    number = lambda: int(p.says().split()[1])  # noqa: E731
    was = number()
    t.at_once((2, "5 1 0 0"), (1, "b"), *[(2, "5 1 1 0"), (1, "b")] * 40, (2, "5 0 0 0"))
    time.sleep(0.6)
    p.that("so with a letter that is held", was - 3 <= number() < was and own.stays(lambda n=number(): number() == n, 0.8), (was, number()))
    t.key(ESC), t.until(lambda: not p.page())
    # In help.
    t.key(60)
    t.until(lambda: any(x["what"] == "help" for x in t.shows()["places"]))
    time.sleep(0.6)
    words = lambda: next((x["words"] for x in t.shows()["places"] if x["what"] == "help"), "").splitlines()  # noqa: E731
    row = lambda: next((i for i, r in enumerate([r for r in words() if r[2:4].strip().isdigit() or r.startswith("> ")]) if r.startswith("> ")), -1)  # noqa: E731
    first = row()
    t.at_once(down, *[again] * 40, up)
    time.sleep(0.5)
    p.that("in help, where one can write, all of them count in that step, and it stands too", row() > first and own.stays(lambda n=row(): row() == n, 0.8), (first, row()))
    t.key(ESC), t.until(lambda: t.shows()["at"] == "you")
    # On the line each repeat is one, however many come at once.
    left = []
    for _ in range(4):  # on a busy PC they do not always come in one step, and then this says nothing
        t.type("x" * 60)
        t.at_once((2, "42 1 0 0"), *[(2, "42 1 1 0")] * 40, (2, "42 0 0 0"))
        t.until(lambda: p.line == "x" * 19, 2)
        left.append(len(p.line))
        t.clear()
    p.that("on a line forty repeats of Backspace take forty and one", left == [19] * 4, left)


PARTS = {f.__name__: (f, {}) for f in (letter, look, keys, finds, behind, held, none)}

if __name__ == "__main__":
    sys.exit(own.tried(Shows, PARTS))
