"""texts: an application that is a text is looked into, changed while it runs, and kept as its next version. For session/texts.cpp and
Folder::once_more, and the word `open` of the terminal (terminal/opens.cpp, opened.cpp). The player here is a small one of our own
(kit/checks/text.cpp), in the box, and so is the maker's table (a_table.cpp)."""
CHECK = {"seconds": 40, "needs": ["box"], "parts": {"changed": {}, "gone": {}, "set": {}, "kept": {}, "none": {}, "word": {"needs": ["box", "desk"]}, "hand": {"needs": ["box", "desk", "eyes"]}, "table": {"needs": ["box", "desk"]}}}

import json
import os
import shutil
import sys
import time
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import apps  # noqa: E402
import face  # noqa: E402
import hand as hands  # noqa: E402
import terminal  # noqa: E402
from terminal import apart  # noqa: E402
from trial import REPO, client, own, until, where  # noqa: E402

PLAYER = os.path.join(REPO, "build", "pieces", "check-text.wasm")
FIRST = "Answers today\nstep 1\n# a row for whoever reads it\n"


def make(folder, name, text, version="1.0", options=None):
    os.makedirs(folder, exist_ok=True)
    to = os.path.join(folder, "%s-%s.zip" % (name, version))
    with zipfile.ZipFile(to, "w") as z:
        with open(PLAYER, "rb") as f:
            z.writestr("%s/%s.wasm" % (name, name), f.read())
        z.writestr(name + "/piece.json", json.dumps({"name": name, "version": version, "about": "It is a text.", "source": "https://example.org/" + name, "weaveros": "0.1.0"}))
        if text is not None:
            z.writestr(name + "/assets/application.txt", text)
        if options is not None:
            z.writestr(name + "/assets/options.json", json.dumps(options))
    return to


class Part(apps.Part):
    def says(self, word, who="joshua", **fields):
        """One message to the desk, and its answer: its fields, or the words by which it is refused."""
        c = client.Connection("127.0.0.1:" + self.s.port, "secret-of-" + who, claimed=who + "+compat")
        try:
            return c.call("living." + word, fields, role="living.desk", timeout=30).fields
        except client.Refused as e:
            return {"refused": str(e)}
        finally:
            c.close()

    def words(self, name="answers"):
        return dict(row.split(": ", 1) for row in apps.words(self.s, name) if ": " in row)

    def has(self, name, text, version="1.0", options=None):
        said = self.s.guest("take", make(os.path.join(self.data, "zips"), name, text, version, options), who="joshua")
        until(lambda: name in self.s.asked(), 8)
        self.s.answer(name, "allow")
        self.that("%s %s is put in" % (name, version), until(lambda: self.s.runs(name) and (text is None or self.words(name).get("Called") == text.splitlines()[0]), 10), said)


def refused(out):
    return out.get("refused", "") or ("" if out.get("ok", True) else str(out.get("said") or out.get("words") or out))


def changed(p):
    p.has("answers", FIRST)
    now = p.says("LookText", name="Answers")
    p.that("its text is told as its files have it, with its name and its version", now.get("text") == FIRST and now.get("name") == "answers" and now.get("version") == "1.0" and now.get("open") and not now.get("changed"), now)
    for _ in range(3):
        p.s.guest("do", "answers", "press:Space")
    p.that("it counts", until(lambda: p.words().get("Count") == "3", 5), p.words())
    second = FIRST.replace("step 1", "step 10")
    said = p.says("ChangeText", name="answers", text=second)
    p.that("another text counts at once, with what was counted", not refused(said) and p.words().get("Step") == "10" and p.words().get("Count") == "3", (said, p.words()))
    p.s.guest("do", "answers", "press:Space")
    p.that("and it goes on by it", until(lambda: p.words().get("Count") == "13", 5), p.words())
    now = p.says("LookText", name="answers")
    p.that("it is told as it is by now, and that its files have another", now.get("text") == second and now.get("changed") and now.get("version") == "1.0", now)
    with open(os.path.join(p.home, "apps", "answers", "1", "assets", "application.txt"), encoding="utf-8", newline="") as f:
        p.that("the files stay as they came", f.read() == FIRST, now)
    p.that("nothing of it stands among what is changed live", "nothing is changed live" in p.s.guest("live", who="joshua").lower(), p.s.guest("live", who="joshua"))

    for how in ("falls", "falls laid out"):  # as it is given the text, and as its words are looked up, where it falls over what it kept as well
        said = refused(p.says("ChangeText", name="answers", text="It falls\n%s\n" % how))
        p.that("one that it falls over is refused, and it has the one from before: " + how, "fell over that text, and has the one from before" in said and until(lambda: p.words().get("Called") == "Answers today" and p.words().get("Step") == "10" and p.words().get("Count") == "13", 5), (said, p.words()))
    said = p.says("ChangeText", name="answers", text="It falls\nfalls later\n")
    p.that("one that it falls by a moment later is taken at first", not refused(said) and p.words().get("Called") == "It falls", (said, p.words()))
    p.that("and it has the one from before once it fell", until(lambda: p.words().get("Called") == "Answers today" and p.words().get("Count") == "13", 8) and p.s.runs("answers"), (p.words(), p.s.guest("notes", "answers")))
    for more in ("falls later\n", "falls later\n# and somebody types on\n"):
        p.says("ChangeText", name="answers", text="It falls\n" + more)
    p.that("so it does after two of them, one right after the other", until(lambda: p.words().get("Called") == "Answers today" and p.words().get("Step") == "10", 8) and p.words().get("Count") == "13", (p.words(), p.s.guest("notes", "answers")))
    for i in range(30):  # as somebody types, and in the middle of it something that it cannot bear
        p.says("ChangeText", name="answers", text="A name of %d letters\nstep 10\n" % i + ("falls\n" if i == 17 else ""))
    p.that("a text that is typed letter by letter is there at its end", p.words().get("Called") == "A name of 29 letters" and p.words().get("Count") == "13", p.words())
    p.that("and is written down once, and not for each letter", p.s.guest("notes", "answers").count("changes its text while it runs") == 1, p.s.guest("notes", "answers"))
    p.that("the same again is no change, and no fault", not refused(p.says("ChangeText", name="answers", text="A name of 29 letters\nstep 10\n")), p.words())
    p.that("one whose last row has no end is taken, and is no other for that", not refused(p.says("ChangeText", name="answers", text="A name\r\nstep 10")) and p.words().get("Called", "").startswith("A name")
           and not any(refused(p.says("ChangeText", name="answers", text="A name of 29 letters\nstep 10")) for _ in range(2)), p.words())
    p.that("no text at all is refused", "there is no text" in refused(p.says("ChangeText", name="answers", text="")), "")
    p.that("and one that is larger than a text", "at most 256 KB" in refused(p.says("ChangeText", name="answers", text="x" * (257 << 10))), "")
    apps.again(p.s)
    p.that("after a restart it is as it was changed", until(lambda: p.words().get("Called") == "A name of 29 letters" and p.words().get("Count") == "13", 10), p.words())
    p.that("the text from before goes in as any other", not refused(p.says("ChangeText", name="answers", text=FIRST)) and p.words().get("Step") == "1" and not p.says("LookText", name="answers").get("changed"), p.words())


def gone(p):
    """A name goes out of the text, and what was counted by it with it. The text of before has it again."""
    p.has("answers", FIRST)
    count = lambda is_: until(lambda: p.words().get("Count") == is_, 5)  # noqa: E731
    def presses(times):
        for _ in range(times):
            p.s.guest("do", "answers", "press:Space")
    other = FIRST + "counts apples\n"
    presses(5)
    p.that("(five are counted)", count("5"), p.words())
    said = p.says("ChangeText", name="answers", text=FIRST.replace("step 1", "step 2"))
    presses(1)
    p.that("a text with the same names has what was counted", count("7"), (p.words(), said))
    said = p.says("ChangeText", name="answers", text=FIRST)
    p.that("and so has the one of before, with what was counted since", count("7") and "What it has counted stays" in said.get("value", ""), (p.words(), said))
    said = p.says("ChangeText", name="answers", text=other)
    p.that("one that counts by another name begins at none", count("0"), (p.words(), said))
    p.that("and that is said, and that it is not lost", "It has nothing of `count` any more. That is set aside, and the text of before has it again" in said.get("value", ""), said)
    presses(2)
    p.that("(two are counted by that)", count("2"), p.words())
    said = p.says("ChangeText", name="answers", text=FIRST)
    p.that("the text of before has what it last kept, and not none", count("7"), (p.words(), said))
    p.that("and that is said, with the name that was missing", "It has `count` again, as at 20" in said.get("value", "") and "What it kept until now is set aside" in said.get("value", ""), said)
    said = p.says("ChangeText", name="answers", text=other)
    p.that("and the other one has its own again too", count("2"), (p.words(), said))
    p.says("ChangeText", name="answers", text=FIRST)
    p.says("ChangeText", name="answers", text=FIRST.replace("step 1", "step 3"))
    presses(1)
    p.that("(counted further with a text in between)", count("10"), p.words())
    p.says("ChangeText", name="answers", text=other)
    said = p.says("ChangeText", name="answers", text=FIRST)
    p.that("the one of before has it as it was last, also where another text counted it", count("10"), (p.words(), said))
    copies = os.path.join(p.home, "copies", "answers")
    os.rename(copies, copies + "-away")
    open(copies, "w").close()
    said = refused(p.says("ChangeText", name="answers", text=other))
    p.that("where nothing can be set aside, its text and what it counted stay", "could not be set aside, and its text stays as it is until it can be" in said and count("10"), (said, p.words()))
    os.remove(copies), os.rename(copies + "-away", copies)
    said = p.says("ChangeText", name="answers", text=other)
    p.that("and where it can be again, that text counts", count("2"), (said, p.words()))
    presses(1)
    count("3")
    lie = sorted(os.listdir(copies))
    apps.again(p.s)
    p.that("a text with other names that nobody kept is there after a restart, with what it counted", until(lambda: p.words().get("Count") == "3", 12) and p.says("LookText", name="answers").get("changed"), p.words())
    p.that("and nothing is set aside for that, as nothing else came", sorted(os.listdir(copies)) == lie, sorted(os.listdir(copies)))
    p.that("(it is kept as a version of its own)", until(lambda: not refused(p.says("KeepText", name="answers")), 8) and until(lambda: p.says("LookText", name="answers").get("version") == "1.0.1", 5), p.says("LookText", name="answers"))
    said = p.s.guest("back", "answers", who="joshua")
    p.that("and the version before has what was counted by its own names", count("10") and p.says("LookText", name="answers").get("version") == "1.0", (said, p.words()))
    p.that("each was set aside before", "what 1.0 with a changed text kept at" in p.s.guest("apps", "answers", who="joshua"), p.s.guest("apps", "answers", who="joshua"))


def set_(p):
    """A row of the text says what can be set of it, and `options.json` beside it says the same: whoever changes the row changes what is meant,
    and sets nothing of their own."""
    options = {"options": [{"name": "goal", "kind": "whole", "value": 60, "least": 0, "most": 100, "says": "How many it is to be."}]}
    p.has("answers", FIRST + "goal 60\n", options=options)
    goal = lambda is_, seconds=5: until(lambda: p.words().get("Goal") == is_, seconds)  # noqa: E731
    file = os.path.join(p.home, "settings", "answers.txt")
    theirs = lambda: open(file, encoding="utf-8").read() if os.path.exists(file) else ""  # noqa: E731
    p.that("(it begins as its text says)", goal("60"), p.words())
    time.sleep(1.5)
    p.says("ChangeText", name="answers", text=FIRST + "goal 80\n")
    p.that("the row that is changed counts", goal("80"), p.words())
    p.says("ChangeText", name="answers", text=FIRST + "goal 60\n")
    p.that("and so does the one of before", goal("60"), p.words())
    p.says("ChangeText", name="answers", text=FIRST + "goal 150\n")
    p.that("also one beyond what the text of before allowed", goal("150"), p.words())
    time.sleep(6)  # by then it would be written down
    p.that("and is no wish of anybody's beside the text", goal("150") and "150" not in theirs(), (p.words(), theirs()))
    apps.again(p.s)
    p.that("after a restart it still counts", goal("150", 10), p.words())
    p.that("(it is kept)", until(lambda: not refused(p.says("KeepText", name="answers")), 8) and until(lambda: p.says("LookText", name="answers").get("version") == "1.0.1", 5), p.says("LookText", name="answers"))
    p.that("its next version means what its text says", goal("150") and until(lambda: p.s.runs("answers"), 5) and (time.sleep(2), goal("150"))[1], p.words())
    with open(os.path.join(p.home, "apps", "answers", "2", "assets", "options.json"), encoding="utf-8") as f:
        row = json.load(f)["options"][0]
    p.that("and so does its list of what can be set, whoever gets it, with all else as its maker wrote it", row == dict(options["options"][0], value=150, most=150), row)
    said = p.says("ChangeLive", name="answers", path="settings/goal", to="70", sure=True)
    p.that("what a person sets by hand is theirs", goal("70") and until(lambda: "goal = 70" in theirs(), 8), (said, theirs()))
    p.says("ChangeText", name="answers", text=FIRST + "goal 90\n")
    p.that("and stays, whatever the text says after that", goal("70") and (time.sleep(5), goal("70"))[1] and "goal = 70" in theirs(), (p.words(), theirs()))
    p.that("(that is kept too)", until(lambda: not refused(p.says("KeepText", name="answers")), 8) and until(lambda: p.says("LookText", name="answers").get("version") == "1.0.2", 5), p.says("LookText", name="answers"))
    with open(os.path.join(p.home, "apps", "answers", "3", "assets", "options.json"), encoding="utf-8") as f:
        p.that("and goes along to nobody", json.load(f)["options"][0]["value"] == 150 and goal("70"), p.words())
    p.s.guest("back", "answers", who="joshua")
    p.that("in the version before it is theirs as well", goal("70", 8) and p.says("LookText", name="answers").get("version") == "1.0.1", (p.words(), theirs()))


def kept(p):
    p.has("answers", FIRST)
    p.s.guest("do", "answers", "press:Space")
    p.that("with nothing changed there is nothing to keep", until(lambda: "there is nothing to keep" in refused(p.says("KeepText", name="answers")), 5), p.says("KeepText", name="answers"))
    second = FIRST.replace("step 1", "step 5")
    p.says("ChangeText", name="answers", text=second)
    asked = len(p.s.asked())
    said = {}

    def keeps():
        said.update(now=p.says("KeepText", name="answers"))
        return not refused(said["now"])
    p.that("what it runs by becomes its next version", until(keeps, 8) and "'answers' goes from 1.0 to 1.0.1" in str(said["now"]) and "`back answers` returns to 1.0" in str(said["now"]), said)
    p.that("nobody is asked about it", len(p.s.asked()) == asked, p.s.asked())
    now = p.says("LookText", name="answers")
    p.that("its files have it now", now.get("version") == "1.0.1" and now.get("own") and now.get("text") == second and not now.get("changed"), now)
    folder = os.path.join(p.home, "apps", "answers", "2")
    with open(os.path.join(folder, "piece.json"), encoding="utf-8") as f:
        row = json.load(f)
    p.that("and say so of themselves, with all else as its maker wrote it", row["version"] == "1.0.1" and row["about"] == "It is a text." and row["source"].endswith("/answers"), row)
    with open(os.path.join(folder, "assets", "made-from.json"), encoding="utf-8", newline="") as f:
        p.that("beside its text it says what that was made out of, as the running one had it, and not as it came", f.read() == "out of: " + FIRST, "")
    p.says("ChangeText", name="answers", text=second + "# and more\n")
    p.that("the next one after that is 1.0.2, so that its maker's 1.1 is newer than any of them", until(keeps, 8) and p.says("LookText", name="answers").get("version") == "1.0.2", said)
    p.s.guest("back", "answers", who="joshua")
    p.that("it goes on with what was counted", until(lambda: p.words().get("Count") == "1" and p.words().get("Step") == "5", 5), p.words())
    p.that("`apps answers` says what it came from", "its own text, changed here" in p.s.guest("apps", "answers"), p.s.guest("apps", "answers"))
    p.has("answers", FIRST + "# from its maker\n", "1.1")
    said = p.s.guest("back", "answers", who="joshua")
    p.that("`back` returns to the one before, with its text", until(lambda: p.words().get("Step") == "5" and p.words().get("Count") == "1", 8) and p.says("LookText", name="answers").get("version") == "1.0.1", (said, p.words()))
    p.that("nothing is left lying about", not [f for f in os.listdir(os.path.join(p.home, "apps")) if f.startswith(".new")], os.listdir(os.path.join(p.home, "apps")))
    apps.again(p.s)
    p.that("after a restart it is that one", until(lambda: p.words().get("Step") == "5", 10), p.words())
    p.s.guest("close", "answers", who="joshua")
    now = p.says("LookText", name="answers")
    p.that("closed, its text is told as its files have it", now.get("text") == second and not now.get("open"), now)
    p.that("and nothing is changed in it", "is not open" in refused(p.says("ChangeText", name="answers", text=second)) and "is not open" in refused(p.says("KeepText", name="answers")), "")


def none(p):
    """What is no text, and who is no person."""
    p.has("answers", FIRST)
    p.has("plain", None)
    now = p.says("LookText", name="plain")
    p.that("one that is made in C++ says so, and where its source is", "is made in C++, and there is no text to open. Its source: https://example.org/plain" in now.get("why", "") and not now.get("text"), now)
    p.that("and takes none", "is no application that is a text" in refused(p.says("ChangeText", name="plain", text="A text\n")), "")
    p.that("what is not here is said to be", "nothing called 'nobody' is installed" in p.says("LookText", name="nobody").get("why", ""), p.says("LookText", name="nobody"))
    before = p.words()
    for word, more in (("LookText", {}), ("ChangeText", {"text": "Theirs\n"}), ("KeepText", {})):
        said = refused(p.says(word, who="ada", name="answers", **more))
        p.that("an agent is refused: " + word, "only a person" in said, said)
    p.that("and nothing is done by it", p.words() == before, p.words())


class Seat(terminal.Part):
    """A person at the terminal, with one application that is a text and one that is none."""

    def __init__(self, name):
        super().__init__(name, screen="1920x1080")  # on a smaller one the second row in Status is under its edge
        for called, text in (("answers", FIRST), ("plain", None)):
            self.s.guest("take", make(os.path.join(self.data, "zips"), called, text), who="joshua")
        self.that("both are here", until(lambda: self.s.runs("answers") and self.s.runs("plain"), 10), self.s.guest("status"))
        self.file = os.path.join(self.data, "terminal", "open", "answers", "answers.txt")

    words = Part.words

    def read(self):
        with open(self.file, encoding="utf-8", newline="") as f:
            return f.read()

    def write(self, name, words):  # what the person's editor does with the file, or a file of the terminal's own
        if name != "text":
            return super().write(name, words)
        with open(self.file, "w", encoding="utf-8", newline="") as f:
            f.write(words)

    def said(self):
        return " ".join(self.t.said().split())


def word(p):
    """`open answers`, in the person's own editor."""
    t = p.begin()
    p.s.guest("do", "answers", "press:Space")
    t.type("open answers")
    p.that("the row under the line says what it opens, and in what", t.until(lambda: "opens the text that answers is made of, in your editor, while it runs" in t.row() and "`open answers back` has it as it was" in t.row()), t.row())
    time.sleep(0.5)
    t.key(apart.ENTER)
    p.that("it is laid out as a file, and that is said", t.until(lambda: "The text of answers 1.0 is open in your editor:" in p.said() and "Each time you save it, it counts here at once" in p.said()) and p.read() == FIRST, p.said()[-500:])
    p.write("text", FIRST.replace("step 1", "step 10"))
    p.that("what is saved there counts in the running one at once, with what was counted", until(lambda: p.words().get("Step") == "10", 5) and p.words().get("Count") == "1", p.words())
    p.write("text", "It falls\r\nfalls\r\n")
    p.that("a text that it falls over is said, and it has the one from before", t.until(lambda: "'answers' fell over that text, and has the one from before again." in p.said()) and until(lambda: p.words().get("Step") == "10", 5), (p.said()[-300:], p.words()))
    for i in range(4):
        p.write("text", "It falls\nfalls\n# %d\n" % i)
        time.sleep(0.5)
    p.that("once, and not at each letter", p.said().count("fell over that text") == 1, p.said()[-500:])
    p.write("text", FIRST.replace("step 1", "step 20"))
    p.that("and the next one counts again", until(lambda: p.words().get("Step") == "20", 5), p.words())
    time.sleep(0.5)
    p.that("`open answers keep` makes the next version of it", t.enter("open answers keep", sees="'answers' goes from 1.0 to 1.0.1", seconds=15), p.said()[-400:])
    p.write("text", "Another\nstep 3\ncounts apples\n")
    until(lambda: p.words().get("Step") == "3", 5)
    p.that("what went with a row that was typed away is said, and that it is not lost", t.until(lambda: "It has nothing of `count` any more. That is set aside, and the text of before has it again" in p.said()) and p.words().get("Count") == "0", (p.said()[-300:], p.words()))
    p.that("`open answers back` has the one that was kept", t.enter("open answers back", sees="As it was when you opened it: answers has") and until(lambda: p.words().get("Step") == "20", 5) and p.words().get("Count") == "1" and "It has `count` again, as at 20" in p.said() and p.read() == FIRST.replace("step 1", "step 20"), (p.said()[-300:], p.words(), p.read()))
    p.that("one that is made of no text says so, where it is from, and what opens its window", t.enter("open plain", sees="`launch plain` opens its window.") and "is made in C++, and there is no text to open. Its source: https://example.org/plain" in p.said(), p.said()[-400:])

    p.write("text", "Another\nstep 4\n")
    until(lambda: p.words().get("Step") == "4", 5)
    t.enter("quit")
    t.until(lambda: not t.running(), 10)
    t.start()
    t.until(t.let_in, 15)
    p.write("text", "Another\nstep 5\n")
    p.that("in the next terminal it goes on", until(lambda: p.words().get("Step") == "5", 8), p.words())
    p.that("and has the same to go back to", t.enter("open answers back", sees="As it was when you opened it: answers has") and until(lambda: p.words().get("Step") == "20", 5), (p.said()[-300:], p.words()))
    t.enter("close answers", sees="is closed")
    p.that("one that is closed is opened with it", t.enter("open answers", sees="is open in your editor") and until(lambda: p.s.runs("answers"), 8), p.said()[-400:])


def hand(p):
    """The same by a hand: from the menu of its row in Status, and by the letter there."""
    t = p.begin()
    t.key(face.F11)
    opened = lambda: p.said().count("is open in your editor")  # noqa: E731
    rows = lambda: [s[0] for x in t.shows()["places"] if x["what"] == "status" for s in x["spots"]]  # noqa: E731
    p.that("(their rows are there)", t.until(lambda: {"answers", "plain"} <= {w for r in rows() for w in r.split()[:2]}), rows())
    def leaves():  # the menu, which lies over the place that the eyes are to look at next
        t.key(apart.ESCAPE), t.until(lambda: not t.shows()["menu"]), time.sleep(0.2)
    def there():  # the eyes take a row that is chosen, being bright, for the edge of its place
        x, y, w, _ = h.eyes.place(h.sees("Status", last=True))
        return x, y, w, 340
    for who in ("steady", "unsure"):
        t.until(lambda: not t.shows()["menu"]), time.sleep(0.2)
        for seed in range(1, 6):  # a hand misses now and then, and tries again
            h, had = hands.Hand(t, who, seed), opened()
            try:
                _, does = h.opens(lambda: h.clicks(h.sees("answers", within=there()), button=3), "Open it, and change it")
                did = h.clicks(does)
            except hands.Unseen as e:
                print("        %s %d: %s" % (who, seed, e))
                leaves()
                continue
            if t.until(lambda: opened() == had + 1, 5) or (did.on and did.off):
                break
            leaves()
        p.that("%s: the menu on its row opens its text" % who, opened() == had + 1 and p.read() == FIRST, (str(h.did[-1]), p.said()[-300:]))
    h = hands.Hand(t, "steady", 9)
    h.opens(lambda: h.clicks(h.sees("plain", within=there()), button=3), "Bring it to the front")
    p.that("and on one that is made of no text the menu has all but that", t.shows()["menu"] and not any("Open it" in m[0] for m in t.shows()["menu"]), t.shows()["menu"])
    leaves()
    h.clicks(h.sees("answers", within=there()))
    letters = lambda: [r.split("]")[0][1:] for r in rows() if r.startswith("[")]  # noqa: E731
    p.that("on its row a letter does it too, and none stands in the place twice", t.until(lambda: "e" in letters()) and "o" in letters() and len(letters()) == len(set(letters())), rows())
    had = opened()
    h.presses("e")
    p.that("the letter opens it", t.until(lambda: opened() == had + 1, 5), p.said()[-300:])
    h.presses("o")
    p.that("and `o` has the options of the place, as everywhere", t.until(lambda: any(r == "[o] Back" for r in rows()), 5) and opened() == had + 1, rows())


def table(p):
    """The same on a maker's table, which is a program of its own."""
    folder = os.path.join(p.data, "a table")
    os.makedirs(folder)
    ending = ".exe" if os.name == "nt" else ""
    shutil.copy(os.path.join(where.checks(), "check-table" + ending), os.path.join(folder, "table" + ending))
    with open(os.path.join(p.data, "config.txt"), "w", encoding="utf-8") as f:
        f.write("table = %s\n" % folder)
    t = p.begin()
    t.type("open answers")
    p.that("the row says that it goes on the table", t.until(lambda: "opens the text that answers is made of, on your table" in t.row()), t.row())
    time.sleep(0.5)
    t.key(apart.ENTER)
    p.that("and so is said", t.until(lambda: "answers 1.0 lies on your table. What you change there counts here at once." in p.said()), p.said()[-400:])
    beside = lambda name: os.path.join(os.path.dirname(p.file), name)  # noqa: E731
    p.that("the table is told which one, and whose session it is", until(lambda: os.path.exists(beside("told.txt")), 8) and open(beside("told.txt"), encoding="utf-8").read().splitlines() == ["answers", p.home], os.listdir(os.path.dirname(p.file)))
    p.that("what it writes counts at once", until(lambda: p.words().get("Step") == "100", 6), p.words())
    with open(beside("answers.handed"), encoding="utf-8") as f, open(beside("answers.from"), encoding="utf-8", newline="") as g:
        p.that("beside the text it finds what that is called, whose it is, and what it was made out of", f.read() == "answers\n1.0\ntheirs\n" and g.read() == "out of: " + FIRST, os.listdir(os.path.dirname(p.file)))
    p.that("opened once more it lies there already, and no second one begins", t.enter("open answers", sees="lies on your table already"), p.said()[-300:])
    with open(beside("close"), "w"):
        pass
    p.that("and is as it was when it is told to be", t.enter("open answers back", sees="As it was when you opened it: answers has") and until(lambda: p.words().get("Step") == "1", 5) and p.read() == FIRST, (p.words(), p.read()))


PARTS = {"changed": (changed, {"asking": True}), "gone": (gone, {"asking": True}), "set": (set_, {"asking": True}), "kept": (kept, {"asking": True}), "none": (none, {"asking": True}), "word": (word, {}), "hand": (hand, {}), "table": (table, {})}

if __name__ == "__main__":
    sys.exit(own.tried(Seat if sys.argv[1:2] in (["word"], ["hand"], ["table"]) else Part, PARTS))
