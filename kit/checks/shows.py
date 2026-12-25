"""shows: `show`, with real keys and clicks: a letter whole on a page over the window, from its first row to its last, with who, when,
about what and the ones beside it in its talk; its keys, what is named in it, and that Escape is where one was. For terminal/shows,
written and show_place. On a desktop that is not shown.
"""
CHECK = {"seconds": 90, "needs": ["desk"], "parts": {"letter": {}, "none": {}}}

import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from terminal import apart  # noqa: E402
from clicks import Clicks, ESC, Z  # noqa: E402
from trial import own, system  # noqa: E402

LONG = "Here is all of it.\n\nLook with `who ada`, and\n```\nstatus\n```\n" + "\n".join("%d. A row of a letter that is too long for the widget, which cuts it off." % (i + 1) for i in range(60)) + "\nThe very end."
PAGE_DOWN, HOME, LEFT, RIGHT, BACKSPACE = 78, 74, 80, 79, 42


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
    t.send(1, "r")
    p.that("a letter typed at once is no key: it was on its way to the line", own.stays(lambda: p.page() is not None, 0.3), p.line)
    time.sleep(0.4)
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


PARTS = {"letter": (letter, {}), "none": (none, {})}

if __name__ == "__main__":
    sys.exit(own.tried(Shows, PARTS))
