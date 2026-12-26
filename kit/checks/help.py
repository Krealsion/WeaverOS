"""help: the place where one learns by doing: the board, a quest beside its room, the reward, and the entries of words and keys. For
terminal/help_place, help_book and place_view. In most parts the room only speaks as one (stand_in_room.py); `room` has the real one,
with the real `move` in it. On a desktop that is not shown (apart.py)."""
CHECK = {"seconds": 60, "needs": ["desk"], "parts": {"board": {}, "left": {}, "words": {}, "quest": {}, "asks": {}, "mouse": {"needs": ["desk", "windows"]}, "room": {"needs": ["desk", "windows"]}, "none": {}, "beside": {"needs": ["desk", "windows"]}, "each": {"needs": ["desk", "windows"], "seconds": 300}}}

import json
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from terminal import REPO, Part, apart  # noqa: E402
from trial import own, system, until  # noqa: E402,F401

STAND_IN = os.path.join(HERE, "stand_in_room.py")
if system.WINDOWS:
    F3, F9, LEFT, RIGHT, H, N, B = 60, 66, 80, 79, 11, 17, 5
else:
    F3, F9, LEFT, RIGHT, H, N, B = "F3", "F9", "Left", "Right", "h", "n", "b"


def page(t):
    return next((x for x in t.shows()["places"] if x["what"] == "help"), {})


def words(t):
    return page(t).get("words", "")


def typed(t, letters):
    """Into the page: letters are marks where no caret is."""
    t.send(1, letters) if system.WINDOWS else t.letters(letters)
    time.sleep(0.1)


def tidy(t):
    """The page without what stands before each row and behind it."""
    return "\n".join(line.strip() for line in words(t).splitlines())


def spot(t, says):
    def there():
        return next((s for s in page(t).get("spots", []) if says in s[0] and s[1] > 0), None)
    t.until(there)
    before = None
    for _ in range(20):  # until it stands still: a page glides to what came
        time.sleep(0.12)
        now = there()
        if now == before:
            break
        before = now
    return now


def click(t, says):
    at = spot(t, says)
    if at:
        t.click(at[1], at[2])
    return bool(at)


def task(name):
    return json.load(open(os.path.join(REPO, "help", "tasks", name + ".json"), encoding="utf-8"))


def with_stand_in(p, how=""):
    os.environ["WEAVEROS_CHECK_ROOM"], os.environ["STAND_IN"] = STAND_IN, how
    return p.begin()


def board(p):
    t = with_stand_in(p)
    t.key(F3)
    p.that("F3 opens help over the whole window, with the quests to choose from", t.until(lambda: "What do you want to be able to do?" in words(t) and "The garden stands in the wrong place" in words(t)) and t.shows()["at"] == "help", words(t))
    p.that("what the first of them wants is said before one begins", "What is wanted:" in words(t), words(t))
    book = json.load(open(os.path.join(REPO, "help", "book.json"), encoding="utf-8"))
    all_ = [task(q) for s in book["shelves"] for q in s["quests"]]
    waits = [q["title"] for q in all_ if q.get("waits")]
    p.that("each quest of each shelf stands there", all("○ " + q["title"] in words(t) for q in all_ if not q.get("waits")), words(t))
    p.that("one that cannot be done yet is no quest there", waits and not any("○ " + w in words(t) for w in waits), (waits, words(t)))
    p.that("and a shelf with nothing to do yet is only named", all(s["title"] in words(t).split("  Later\n")[1].split("To look up")[0] for s in book["shelves"] if s.get("later") and all(task(q).get("waits") for q in s["quests"])), words(t)[-900:])
    p.that("at its foot it says which WeaverOS this is", "This is WeaverOS 0." in words(t), words(t)[-300:])
    p.that("and no file of the book is broken", "cannot be read" not in words(t) and "has no" not in words(t), words(t)[-400:])
    t.key(F3)
    p.that("F3 goes back to the line", t.until(lambda: t.shows()["at"] == "you" and not page(t)), t.shows()["at"])
    t.enter("help all")
    p.that("`help all` has every word", t.until(lambda: "Every word" in words(t) and "log follow" in words(t) and "What do you want to be able to do?" not in words(t)), words(t)[:400])
    t.key(apart.BACK)
    p.that("and from there one goes back to the first page", t.until(lambda: "What do you want to be able to do?" in words(t)), words(t)[:400])
    typed(t, "relocate")
    p.that("a word that somebody else would use finds it", t.until(lambda: "find > relocate|" in words(t) and "The garden stands in the wrong place" in words(t)) and "Something from a friend" not in words(t), words(t))
    t.key(apart.ESCAPE)
    typed(t, "zebra")
    p.that("what is not there is said, with what to do", t.until(lambda: "Nothing here is called so" in words(t)), words(t))
    t.key(apart.ESCAPE)
    t.until(lambda: "find > |" in words(t))
    typed(t, "2")
    p.that("while nothing is looked for a number chooses", t.until(lambda: "\n> 2 " in words(t)), words(t))
    t.key(apart.ESCAPE)
    p.that("Escape goes back to the line, as F3 does", t.until(lambda: t.shows()["at"] == "you"), t.shows()["at"])
    t.type("half a line")
    t.key(F3)
    t.until(lambda: page(t))
    typed(t, "status")
    p.that("a word that only looks can be done from here: that is its first row, with what it comes to", t.until(lambda: "\n> status" in words(t) and "Enter does it on your line." in words(t) and "shows what is open" in words(t)), words(t))
    t.key(apart.ENTER)
    p.that("Enter does it on the line, and what stood there comes back", t.until(lambda: "Here now: joshua" in t.said()) and t.shows()["at"] == "you" and t.until(lambda: t.shows()["line"] == "half a line"), (t.shows()["line"], t.said()[-300:]))
    t.key(F3)
    t.until(lambda: page(t))
    typed(t, "close")
    p.that("one that does more is not what Enter does first: `close` may be a word that one looks for", t.until(lambda: "close|" in words(t) and "Enter does it on your line." in words(t)) and "\n> " in words(t).split("find > ")[1].split("On your line")[0], words(t))
    t.key(apart.ESCAPE), t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "you")


def looked_up(p):
    t = with_stand_in(p)
    t.type("load garden x.wasm --watch")
    t.key(F3)
    p.that("F3 is about the word on the line, and the part that the caret is at", t.until(lambda: "load <name> <path>" in words(t) and "▸ --watch" in words(t)), words(t))
    t.key(LEFT)
    p.that("Left goes to the part before it", t.until(lambda: "▸ --assets" in words(t)), words(t))
    t.key(F3)
    p.that("the line is as it was", t.until(lambda: t.shows()["at"] == "you") and t.shows()["line"] == "load garden x.wasm --watch", t.shows()["line"])
    t.clear()
    t.key(F3)
    t.until(lambda: page(t))
    typed(t, "/")
    p.that("`/` goes to the caret from anywhere", t.until(lambda: "find > |" in words(t)), words(t)[:300])
    for _ in range(40):  # to the end of the board, by the keys
        t.key(apart.DOWN)
    for _ in range(3):
        if "> Every word" in words(t):
            break
        t.key(apart.UP)
        time.sleep(0.15)
    t.key(apart.ENTER)
    p.that("Enter opens every word", t.until(lambda: "(every word)" in words(t)), words(t)[:300])
    sys.path.insert(0, os.path.join(REPO, "kit", "guest"))
    import guest
    all_ = next(x for x in guest.parser()._actions if x.dest == "command").choices
    has = {line.replace(">", " ").strip().split("  ")[0] for line in words(t).splitlines()}
    # Neither is a word of the terminal's line: a pass is taken by an agent, and `map` is asked in the folder of a source.
    p.that("each word that the guest tool has is there", set(all_) - {"take-pass", "map"} <= has, set(all_) - has)
    typed(t, "/")
    t.until(lambda: "find > |" in words(t))
    typed(t, "status")
    t.until(lambda: "Words" in words(t))
    for _ in range(12):
        if "\n> status" in words(t).split("Words", 1)[-1]:
            break
        t.key(apart.DOWN)
        time.sleep(0.15)
    t.key(apart.ENTER)
    p.that("and a word that is found has its entry", t.until(lambda: "(a word)" in words(t) and "\n  status\n" in words(t)), words(t)[:600])
    typed(t, "y")
    p.that("`y` puts it onto one's own line, and enters nothing", t.until(lambda: t.shows()["at"] == "you" and t.shows()["line"] == "status "), t.shows()["line"])
    p.write("keys.txt", "help = F9\n")
    t.until(lambda: t.shows()["marks"]["help"] == "F9")
    t.key(F9)
    p.that("the key that one gave it does it, and stands on the page", t.until(lambda: "[F9] To your line" in words(t)), words(t)[-300:])


def begin_quest(p, t):
    t.key(F3)
    t.until(lambda: page(t))
    typed(t, "wrong place")
    t.until(lambda: "find > wrong place|" in words(t))
    t.key(apart.ENTER)
    p.that("before the first room it is said what is made, and what is gone afterwards", t.until(lambda: "what a practice room is" in words(t) and "all of that is gone" in words(t)) and "room > " not in words(t), words(t))
    t.key(apart.ENTER)
    return t.until(lambda: "room > |" in words(t) and "downloads/garden/garden.wasm" in words(t), 20)


def quest(p):
    t = with_stand_in(p)
    p.that("a quest begins with its wish, and the caret in its room", begin_quest(p, t) and "emptied on Sundays" in words(t) and "○ It stands in apps/tools." in words(t), words(t))
    p.that("and says no step by itself", "How it is usually done" not in words(t), words(t))
    typed(t, "apps garden")
    p.that("before Enter the row under its line says what that comes to, as under one's own", t.until(lambda: "room > apps garden|\ndoes what `apps garden` does, in (room)\nand nothing before Enter" in tidy(t)), words(t))
    t.key(apart.ENTER)
    p.that("what is typed there runs there", t.until(lambda: "its library: (room)/downloads/garden/garden.wasm" in words(t)), words(t))
    t.key(H, apart.CTRL)
    p.that("a hint comes when it is asked for", t.until(lambda: "A hint\n" in words(t) and "You could drag the folder" in words(t)), words(t))
    typed(t, "hint")
    t.key(apart.ENTER)
    p.that("the second by its word, typed in the room", t.until(lambda: "And which word" in words(t)), words(t))
    t.key(H, apart.CTRL)
    p.that("the third is the steps, and the first of them was done", t.until(lambda: "How it is usually done\n> 1 ✓ First see where" in words(t)), words(t))
    t.key(apart.ESCAPE)
    t.until(lambda: "[t] Try it" in words(t))
    typed(t, "2")
    t.until(lambda: "> 2 Ask what" in words(t))
    seen = set()
    for _ in range(12):
        t.key(RIGHT)
        time.sleep(0.12)
        lines = words(t).splitlines()
        at = next((i for i, line in enumerate(lines) if line.strip() == "> move garden apps/tools"), 0)
        seen.add(lines[at + 1].strip())  # right under the line, whichever part it is of
    said = task("wrong-place")["steps"][1]["parts"]
    p.that("each part that the step says something of can be stood on, and what it is stands right under the line", all("%s:  %s" % (x["of"], x["is"]) in seen for x in said), (said, seen))
    typed(t, "t")
    p.that("where something else came out than the page has, that is said and both stay", t.until(lambda: "marked on the right" in words(t)) and words(t).count("garden goes from") == 2, words(t))
    typed(t, "c")
    p.that("`c` puts its line into the room, to be changed", t.until(lambda: "room > move garden apps/tools|" in words(t)), words(t))
    typed(t, " now")
    t.key(apart.ENTER)
    p.that("done is what is so, and not what was typed: the last thing falls into place, and the reward is there", t.until(lambda: "✦  Done" in words(t) and task("wrong-place")["know"] in words(t)), words(t))
    typed(t, "a")
    p.that("a letter that was on its way to the line does nothing here", own.stays(lambda: "<folder> |" not in words(t), 0.6), words(t))
    time.sleep(1.4)
    file = os.path.join(p.data, "terminal", "aliases.txt")
    typed(t, "a")
    p.that("a tool with a blank is not put in: the caret goes to the blank", t.until(lambda: "<folder> |" in words(t)) and not os.path.exists(file), words(t))
    typed(t, "C:/no such folder" if system.WINDOWS else "/no such folder")
    t.key(apart.ENTER)
    p.that("nor with a folder that is not there, which is said at once", t.until(lambda: "There is no such folder." in words(t)) and own.stays(lambda: not os.path.exists(file), 0.4), words(t))
    for _ in range(len("C:/no such folder")):
        t.key(apart.BACK)
    mine = os.path.join(p.data, "my things").replace("\\", "/")
    os.makedirs(mine)
    typed(t, mine)
    p.that("one that is there is good, and the line stands there whole", t.until(lambda: "That folder is there." in words(t) and '= move {what} "%s"' % mine in words(t)), words(t))
    t.key(apart.ESCAPE)
    t.until(lambda: "[e] Another name" in words(t))
    typed(t, "e")
    t.until(lambda: "alias tidy {what}|" in words(t))
    for _ in range(len("tidy {what}")):
        t.key(apart.BACK)
    typed(t, "status")
    p.that("a name that cannot be is said while it is written", t.until(lambda: "alias status|" in words(t)) and "WeaverOS" in words(t).split("That folder is there.")[1].split("[Enter]")[0], words(t))
    for _ in range(len("status")):
        t.key(apart.BACK)
    typed(t, "home {what}")
    t.key(apart.ENTER)
    row = 'home {what} = move {what} "%s"' % mine
    p.that("one press puts the tool in, under the name one gave it", t.until(lambda: os.path.isfile(file) and row in open(file, encoding="utf-8").read()) and t.until(lambda: "Put it among" not in words(t)), words(t))
    known = json.load(open(os.path.join(p.data, "terminal", "quests.json"), encoding="utf-8"))
    p.that("what one knows is kept, with the tool", [(d["quest"], d["tool"]) for d in known["did"]] == [("wrong-place", row)] and known["told_of_rooms"], known)
    t.key(F3)
    t.until(lambda: t.shows()["at"] == "you")
    p.that("nothing of what was typed in the room came to the person's own window or log", "move garden" not in t.said() and "move garden" not in p.s.guest("log", "--of", "joshua", who="vision"), t.said()[-300:])
    t.type("home garden")
    p.that("and the tool is a word of the person's", t.until(lambda: "by 'home {what}'" in t.row()), t.row())
    t.clear()
    t.key(F3)
    t.until(lambda: page(t))
    typed(t, "b")
    p.that("on the board it is done", t.until(lambda: "✓ The garden stands in the wrong place" in words(t) and "What you know" in words(t)), words(t))


def left(p):
    """Help is there again as one left it, but not for who asks for something else; and it stands alike, however it was opened."""
    t = with_stand_in(p)
    begin_quest(p, t)
    t.key(F3)
    t.until(lambda: not page(t))
    t.enter("help all")
    p.that("`help all` has every word, also when a quest was left open", t.until(lambda: "Every word" in words(t) and "emptied on Sundays" not in words(t)), words(t)[:400])
    t.key(apart.BACK)
    t.until(lambda: "What do you want to be able to do?" in words(t))
    typed(t, "wrong place")
    t.until(lambda: "find > wrong place|" in words(t))
    t.key(apart.ENTER)
    p.that("and its room goes on", t.until(lambda: "emptied on Sundays" in words(t) and "room > |" in words(t)), words(t))
    t.key(F3)
    t.until(lambda: not page(t))
    t.key(68 if system.WINDOWS else "F11")
    t.until(lambda: any(x["name"] == "Help" for x in t.shows()["bar"]))
    time.sleep(0.3)
    at = next(x for x in t.shows()["bar"] if x["name"] == "Help")
    t.click(at["x"] + at["wide"] / 2, at["y"] + at["tall"] / 2)
    p.that("opened by the mouse it is where one left it", t.until(lambda: "emptied on Sundays" in words(t)), words(t)[:400])
    time.sleep(0.3)
    room = spot(t, "The practice room")
    p.that("with its two halves beside one another, as by the key", room and room[1] > t.shows()["wide"] * 0.6, (room, t.shows()["wide"]))
    if system.WINDOWS:
        t.resize(900, 1000)
        t.until(lambda: t.shows()["wide"] == 900)
        p.that("where the window gets narrow they come to stand one above the other, without a letter typed", t.until(lambda: (spot(t, "The practice room") or [0, 900])[1] < 500, 3), spot(t, "The practice room"))


def asks(p):
    t = with_stand_in(p)
    begin_quest(p, t)
    for _ in range(3):
        t.key(H, apart.CTRL)
        time.sleep(0.15)
    p.that("a step can be put onto one's own line by its letter", t.until(lambda: "[Ctrl+Y] To your own line" in words(t)), words(t))
    typed(t, "take post/garden.zip")
    t.key(apart.ENTER)
    p.that("what the room asks is shown as the room's, with both buttons and none chosen", t.until(lambda: "The practice room asks. This decides nothing outside it." in words(t) and "[y] Allow this build" in words(t) and "[n] Deny" in words(t)), words(t))
    p.that("and nothing else has their letters now, also not the steps", "To your own line" not in words(t) and "The room anew" not in words(t), words(t))
    time.sleep(0.6)
    typed(t, "n")
    p.that("a no is a no, and one is in the line again", t.until(lambda: "You answered: Deny" in words(t) and "Nothing of it was kept" in words(t) and "room > |" in words(t)), words(t))
    typed(t, "move garden")
    t.key(N, apart.CTRL)
    p.that("Ctrl+N makes the room anew: what was done in it is gone", t.until(lambda: "You answered" not in words(t) and "downloads/garden/garden.wasm" in words(t)), words(t))
    t.key(B, apart.CTRL)
    p.that("Ctrl+B goes back to the board, which says what is under way", t.until(lambda: "◐ The garden stands in the wrong place" in words(t)), words(t))
    os.environ["STAND_IN"] = "none"
    t.end()
    t.start()
    t.until(t.let_in)
    t.key(F3)
    t.until(lambda: page(t))
    typed(t, "wrong place")
    t.until(lambda: "find > wrong place|" in words(t))
    t.key(apart.ENTER)
    p.that("where there can be no room it is said why, and the page can be read all the same", t.until(lambda: "There is no fence on this PC" in words(t) and "The page can be read without it." in words(t)), words(t))
    for _ in range(3):
        t.key(H, apart.CTRL)
        time.sleep(0.2)
        typed(t, "h")
        time.sleep(0.2)
    p.that("with its steps, and nothing to try them with", t.until(lambda: "How it is usually done" in words(t)) and "Try it in the room" not in words(t), words(t))


def mouse(p):
    t = with_stand_in(p)
    begin_quest(p, t)
    p.that("a click asks for a hint", click(t, "A hint") and t.until(lambda: "You could drag" in words(t)), words(t))
    click(t, "Which word"), t.until(lambda: "And which word" in words(t))
    click(t, "How it is usually done")
    t.until(lambda: "  > apps garden" in words(t))
    line, letter = spot(t, "  > apps garden"), t.shows()["letters"] * 0.55
    x, y = line[3] + letter * 11, line[2]
    top, bottom = page(t)["y"] + 30, page(t)["y"] + page(t)["tall"] - 20
    p.that("what comes is in sight, also in the strip", all(top < spot(t, s)[2] < bottom for s in ("First see where", "  > apps garden")), (line, top, bottom))
    t.send(3, "%d %d -1" % (x, y))
    is_ = "garden:  Its name."
    p.that("the mouse resting on a part, with nothing pressed, says what it is", t.until(lambda: is_ in words(t)), words(t))
    t.send(3, "%d %d -1" % (x, y + 400))
    p.that("and when it goes on, that goes", t.until(lambda: is_ not in words(t)), words(t))
    t.click(x, y)
    t.send(3, "%d %d -1" % (x, y + 400))
    p.that("after a click one stands on it, wherever the mouse is", t.until(lambda: is_ in words(t)) and own.stays(lambda: is_ in words(t), 0.4), words(t))
    p.that("a click tries the step", click(t, "Try it in the room") and t.until(lambda: "> 1 ✓ First see" in words(t)), words(t))
    click(t, "Back")
    t.until(lambda: "What do you want to be able to do?" in words(t))
    typed(t, "status")
    t.until(lambda: "find > status|" in words(t))
    p.that("a click on what a line does puts it on yours, and runs nothing", click(t, "Enter does it on your line.") and t.until(lambda: t.shows()["line"] == "status" and not page(t)) and own.stays(lambda: "joshua: status" not in t.said(), 0.5), (t.shows()["line"], t.said()[-200:]))
    t.clear()
    t.key(F3)
    t.until(lambda: "What do you want to be able to do?" in words(t))
    p.that("one click opens a quest", click(t, "Before you press Enter") and t.until(lambda: "What do you want to be able to do?" not in words(t) and "Before you press Enter" in words(t)), words(t)[:300])


def none(p):
    """The real program, where it can make none: on Linux there is no fence yet, and on Windows a quest with Git is tried on a PC that
    has no Git."""
    os.environ.pop("WEAVEROS_CHECK_ROOM", None)
    if system.WINDOWS:
        os.environ["PATH"] = os.pathsep.join(d for d in os.environ["PATH"].split(os.pathsep) if "git" not in d.lower())
    t = p.begin()
    t.key(F3)
    t.until(lambda: page(t))
    typed(t, "yesterday" if system.WINDOWS else "wrong place")
    t.until(lambda: "|" in words(t) and "\n> ○ " in words(t))
    t.key(apart.ENTER)
    t.until(lambda: "what a practice room is" in words(t))
    t.key(apart.ENTER)
    why = "it is not on this PC" if system.WINDOWS else "there is no practice room on Linux yet"
    p.that("a room that cannot be made says why, in the room's own words, and nothing waits for it", t.until(lambda: why in words(t) and "The page can be read without it." in words(t)) and "being made" not in words(t), words(t))


def beside(p):
    """Help over the places: what stands or goes on in them is as it was when one comes back."""
    import face
    os.environ["WEAVEROS_CHECK_ROOM"], os.environ["STAND_IN"] = STAND_IN, ""
    face.outbox(p, [face.asks(7, "Boxed or native?", ["boxed", "native"]), face.asks(8, "Larger letters?", ["yes", "no"])])
    t = p.begin()
    decisions = lambda: face.words(t, "decisions")  # noqa: E731
    p.that("Decisions stands there", t.until(lambda: "Boxed or native?" in decisions()), t.shows()["places"])
    t.key(face.digit(1), apart.ALT)
    t.until(lambda: t.shows()["at"] == "decisions")
    time.sleep(0.6)
    typed(t, "i")
    time.sleep(0.3)
    typed(t, "Boxed, as long as")
    p.that("a sentence is begun there", t.until(lambda: "[i] Boxed, as long as" in decisions()), decisions())
    t.key(F3)
    p.that("F3 opens help over it", t.until(lambda: "What do you want" in words(t)) and t.shows()["at"] == "help", t.shows()["at"])
    typed(t, "zebra")
    p.that("what one types is the finder's", t.until(lambda: "find > zebra|" in words(t)), words(t)[:300])
    t.key(F3)
    p.that("F3 goes back to Decisions, and the sentence stands there still", t.until(lambda: t.shows()["at"] == "decisions" and "[i] Boxed, as long as" in decisions()) and "zebra" not in decisions(), decisions())
    typed(t, "i")
    time.sleep(0.3)
    typed(t, " it is quick")
    p.that("and goes on", t.until(lambda: "[i] Boxed, as long as it is quick" in decisions()), decisions())
    t.key(apart.ENTER)
    t.key(F3)
    t.until(lambda: page(t))
    p.that("what was said goes its way while help lies over it, once", t.until(lambda: "it is quick" in p.s.guest("mail", who="vision"), 14) and p.s.guest("mail", who="vision").count("it is quick") == 1, p.s.guest("mail", who="vision")[-400:])
    t.key(F3)
    t.until(lambda: t.shows()["at"] == "decisions")
    t.key(apart.ESCAPE), t.key(apart.ESCAPE)
    p.that("and Escape leads from there to the line, as ever", t.until(lambda: t.shows()["at"] == "you"), t.shows()["at"])


def each(p):
    """Each quest of the board as a person does it, in a real room: its steps, one after the other, tried by their key."""
    os.environ.pop("WEAVEROS_CHECK_ROOM", None)
    t = p.begin()
    t.key(68)  # over the whole screen, where all of a page is laid out
    book = json.load(open(os.path.join(REPO, "help", "book.json"), encoding="utf-8"))
    names = [q for shelf in book["shelves"] for q in shelf["quests"] if not task(q).get("waits")]
    first = True
    for name in names:
        q = task(name)
        if first:
            t.key(F3)
        t.until(lambda: "find > |" in words(t))
        typed(t, q["title"].replace("?", ""))
        t.until(lambda: "\n> ○ " + q["title"] in words(t))  # noqa: B023
        t.key(apart.ENTER)
        if first:
            t.until(lambda: "what a practice room is" in words(t))
            t.key(apart.ENTER)
            first = False
        made = t.until(lambda: "room > |" in words(t) and "being made" not in words(t) and "\n  %s\n" % q["title"] in words(t), 30)  # noqa: B023
        for _ in range(3):
            t.key(H, apart.CTRL)
            time.sleep(0.2)
        t.key(apart.ESCAPE)
        t.until(lambda: "How it is usually done" in words(t))
        went, unread = [], []
        for i, step in enumerate(q["steps"]):
            if "✦  Done" in words(t):
                break
            typed(t, str(i + 1))
            t.until(lambda: "\n> %d " % (i + 1) in words(t))  # noqa: B023
            if not step.get("type"):
                continue
            typed(t, "t")
            answers = step.get("answer", [])
            for answer in [answers] if isinstance(answers, str) else answers:
                t.until(lambda: "The practice room asks." in words(t), 20)
                time.sleep(0.6)
                # Under the room's own heading: the page beside it has the same words. What is another each time is left out.
                there = " ".join(words(t).split("The practice room asks.")[-1].split())
                unread += [row for row in step.get("asks", []) if "{" not in row and not re.search(r"\d{4}-\d\d-\d\d", row) and " ".join(row.split()) not in there] + ["a sign for a new row"] * ("\u23ce" in there)
                typed(t, answer[0])
            went.append(t.until(lambda: "\n> %d ✓" % (i + 1) in words(t) or "✦  Done" in words(t), 25))  # noqa: B023
        if any(step.get("asks") for step in q["steps"]):
            p.that("%s: what is asked stands there whole, before one says yes or no" % name, not unread, unread)
        p.that("%s: its steps lead to what is wanted, and one knows: %s" % (name, q["know"]), made and all(went) and t.until(lambda: "✦  Done" in words(t) and q["know"] in words(t), 10), (made, went, words(t)))  # noqa: B023
        time.sleep(1.6)
        typed(t, "b")
        t.until(lambda: "What do you want" in words(t))
    known = json.load(open(os.path.join(p.data, "terminal", "quests.json"), encoding="utf-8"))
    p.that("all of them stand in what one knows, once each", sorted(d["quest"] for d in known["did"]) == sorted(names), known)


def room(p):
    os.environ.pop("WEAVEROS_CHECK_ROOM", None)
    t = p.begin()
    p.that("a real room is made", begin_quest(p, t), words(t))
    typed(t, "drop garden")
    p.that("the row under the room's line says what `drop` would take, before Enter", t.until(lambda: "takes garden out; if it kept something, nothing is done yet and you choose" in words(t) and "`--delete-kept` deletes it for good" in words(t)), words(t))
    for _ in "drop garden":
        t.key(42 if system.WINDOWS else apart.BACK)
    p.that("and nothing once the line is empty", t.until(lambda: "takes garden out" not in words(t)), words(t))
    rooms = os.path.join(p.data, "rooms")
    there = os.listdir(rooms) if os.path.isdir(rooms) else []
    p.that("in the person's own data folder", len(there) == 1, there)
    for _ in range(3):
        t.key(H, apart.CTRL)
        time.sleep(0.15)
    t.key(apart.ESCAPE)
    t.until(lambda: "[t] Try it" in words(t))
    for step in "123":
        typed(t, step)
        t.until(lambda: "> %s " % step in words(t))  # noqa: B023
        typed(t, "t")
        if step != "3":
            p.that("step %s comes out as the page has it, and what it has is folded" % step, t.until(lambda: "> %s ✓" % step in words(t) and "is as it stands here" in words(t) and "[o] Show it here" in words(t), 25), words(t))  # noqa: B023
    p.that("the garden is moved by the real word, and that is seen by itself", t.until(lambda: "✦  Done" in words(t), 25), words(t))
    p.that("nothing of it is in the person's session", "garden" not in p.s.guest("status"), p.s.guest("status"))
    t.key(F3)
    t.until(lambda: t.shows()["at"] == "you")
    t.type("quit")
    t.until(lambda: "quit" in t.row())
    t.key(apart.ENTER)
    p.that("when the terminal ends, the room is gone with all that was in it", until(lambda: not t.running(), 10) and until(lambda: not os.path.isdir(rooms) or not os.listdir(rooms), 15), os.listdir(rooms) if os.path.isdir(rooms) else "")


PARTS = {"board": (board, {}), "left": (left, {}), "words": (looked_up, {}), "quest": (quest, {}), "asks": (asks, {}), "mouse": (mouse, {}), "room": (room, {}), "none": (none, {}), "beside": (beside, {}), "each": (each, {})}

if __name__ == "__main__":
    sys.exit(own.tried(Part, PARTS))
