"""book_held: help's quests and the entries of its words (help/). Each names only what is there, and explains all of it; each of
their examples is run in a practice room, and says there what the page says that it does; a quest is not done before it was
begun, is done by its own steps, and its other ways lead where the page says. For help/, kit/book.py, and every word that has an entry.

When a page is red because the program says something better now: `python kit/book.py write`, and then `git diff help`.
"""
CHECK = {"seconds": 120, "parts": {"list": {"seconds": 10}, "run": {"seconds": 120, "needs": ["windows", "git"]}, "git": {"seconds": 20, "needs": ["windows", "git"]}}}

import copy
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import own  # noqa: E402,F401
from own import REPO, Check  # noqa: E402

import book  # noqa: E402  (kit/book.py)


def list_(c):
    words, is_ = book.words_of(book.built()), book.Book()
    c.that("the terminal says which words it has, and their parts", "apps" in words and [p["name"] for p in words["load"]["parts"]] == ["name", "path", "assets", "watch"], list(words)[:9])
    c.that("every page holds: what it names is there, and what is there is explained", not book.faults(is_, words), book.faults(is_, words))
    files = [(where, n) for where in ("tasks", "words", "rooms") for n in is_.names(where)]
    c.that("and is written as the tool writes it, so that what changes in one is all that a person sees", not [n for where, n in files if as_it_is(where, n) != book.text_of(is_.read(where + "/" + n))],
           [n for where, n in files if as_it_is(where, n) != book.text_of(is_.read(where + "/" + n))])
    # Each of these is seen when it is wrong.
    quest, entry = "wrong-place", "apps"
    spoilt = {
        "an example whose words are explained and are not there": lambda b: b.quests[quest]["steps"][0]["parts"].append({"of": "a giraffe", "is": "tall"}),
        "a word that the terminal does not have": lambda b: b.quests[quest]["steps"][0].update(type="appz garden"),
        "something that `done` looks at and the page does not say": lambda b: b.quests[quest]["done"][0].pop("is"),
        "a `done` that does more than look": lambda b: b.quests[quest]["done"][2].update(says="drop garden --delete-kept"),
        "a `done` that puts an alias in": lambda b: b.quests["own-word"]["done"][0].update(says="alias evening = apps garden"),
        "a `done` that takes one out": lambda b: b.quests["own-word"]["done"][0].update(says="alias drop evening"),
        "a word of one's own that no step put in": lambda b: b.quests["own-word"]["steps"].pop(1),
        "a third hint that is written twice": lambda b: b.quests[quest]["hints"].append("move garden apps/tools now"),
        "a quest on no shelf": lambda b: b.shelves[1]["quests"].remove(quest),
        "a sentence that nobody reads once": lambda b: b.quests[quest].update(know="It is so. " * 12),
        "a part of a word that nobody explains": lambda b: b.words[entry]["parts"].clear(),
        "a part that the word does not have": lambda b: b.words[entry]["parts"].update(colour={"is": "red"}),
        "a word that has no home": lambda b: b.shelves[1]["words"].remove("apps"),
        "a tool that names a folder of somebody's PC": lambda b: b.quests[quest]["tool"].update(line="move {what} C:/apps", blank=""),
        "a name in what came out, of whom nobody has heard": lambda b: b.quests[quest].update(wish="Your garden stands in the wrong place."),
        "a field that nobody reads": lambda b: b.quests[quest].update(points=100)}
    for what, spoil in spoilt.items():
        b = copy.deepcopy(is_)
        spoil(b)
        c.that("it is red for %s" % what, len(book.faults(b, words)) > len(book.faults(is_, words)))


def as_it_is(where, name):
    with open(os.path.join(book.HELP, where, name), encoding="utf-8", newline="") as f:
        return f.read().replace("\r\n", "\n")


def run(c):
    sys.path.insert(0, os.path.join(book.HELP, "rooms", "garden"))
    import zips
    c.that("the garden is there as somebody gets it", not zips.made(), zips.made())
    b, one = book.Book(), book.Run(book.built(), c.that)
    for pages, how in ((b.quests, one.quest), (b.words, one.entry)):
        for name, page in pages.items():
            try:
                how(name, page)
            except book.No as e:
                c.that("%s: a room for it" % name, False, str(e))
    # And what is not so is seen.
    seen = []
    q = copy.deepcopy(b.quests["one-wrong-word"])
    q["steps"][0]["shows"][0] = "notes\\bread.txt:1:Ask Joanna."
    q["ways"][0]["done"] = [True, True, True]
    book.Run(book.built(), lambda said, holds, *_: holds or seen.append(said)).quest("spoilt", q)
    c.that("a page that says what does not come is red, and so is a way that leads elsewhere", len(seen) == 2, seen)


def git_(c):
    """What a quest about Git stands on: its repository is the one that its page tells of, and git itself runs inside the fence."""
    sys.path.insert(0, os.path.join(book.HELP, "rooms", "repos"))
    import make
    c.that("the repositories are what make.py makes, to the number of each commit", not make.lacks(), make.lacks())
    outside = os.path.join(own.REPO, "README.md")
    row = lambda line: {"run": line, "at": "shell"}  # noqa: E731
    with book.Room(book.built()) as room:
        made, _ = room.ask({"make": {"room": {"repo": "garden", "session": False}, "done": [{"file": "lamp.txt", "as": "tuesday"}, {"changed": []}, {"commits": 1, "why": True}]}})
        c.that("a room is that repository, and does not show git's own folder", ["lamp.txt", "there"] in made["files"] and not [f for f in made["files"] if ".git" in f[0]], made)
        c.that("nothing was done in it yet, and that is seen", room.goal["of"] == [True, True, False], room.goal)
        said, _ = room.ask(row("git config user.name"))
        c.that("git has the room's own settings there, and none of the person's", said["came"] == ["Robin"], said)
        said, _ = room.ask(row('git hash-object "%s"' % outside.replace("\\", "/")))
        c.that("it reads nothing outside the room: it runs in the fence", not said["ok"], said)
        said, _ = room.ask(row("git log | more"))
        c.that("a line that is more than git is not run", not said["ok"] and "nothing beside it" in said["came"][0], said)
        room.ask(row('git commit --allow-empty -m "So it is" -m "and why"'))
        c.that("a commit of one's own counts", room.goal["of"] == [True, True, True], room.goal)
        room.ask(row("git reset -q --hard HEAD~2"))
        c.that("and none when something that was there is not there any more", room.goal["of"][2] is False, room.goal)
        try:
            room.ask({"run": "dir", "at": "shell"})
            c.that("no other line of a shell is run there", False)
        except book.No:
            c.that("no other line of a shell is run there", True)


def main():
    c = Check()
    {"list": list_, "run": run, "git": git_}[sys.argv[1] if len(sys.argv) > 1 else "list"](c)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
