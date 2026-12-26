"""texts: an application that is a text is looked into, changed while it runs, and kept as its next version. For session/texts.cpp and
Folder::once_more, and the word `open` of the terminal (terminal/opens.cpp, opened.cpp). The player here is a small one of our own
(kit/checks/text.cpp), in the box, and so is the maker's table (a_table.cpp)."""
CHECK = {"seconds": 40, "needs": ["box"], "parts": {"changed": {}, "kept": {}, "none": {}, "word": {"needs": ["box", "desk"]}, "table": {"needs": ["box", "desk"]}}}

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
import terminal  # noqa: E402
from terminal import apart  # noqa: E402
from trial import REPO, client, own, until, where  # noqa: E402

PLAYER = os.path.join(REPO, "build", "pieces", "check-text.wasm")
FIRST = "Answers today\nstep 1\n# a row for whoever reads it\n"


def make(folder, name, text, version="1.0"):
    os.makedirs(folder, exist_ok=True)
    to = os.path.join(folder, "%s-%s.zip" % (name, version))
    with zipfile.ZipFile(to, "w") as z:
        with open(PLAYER, "rb") as f:
            z.writestr("%s/%s.wasm" % (name, name), f.read())
        z.writestr(name + "/piece.json", json.dumps({"name": name, "version": version, "about": "It is a text.", "source": "https://example.org/" + name, "weaveros": "0.1.0"}))
        if text is not None:
            z.writestr(name + "/assets/application.txt", text)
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

    def has(self, name, text, version="1.0"):
        said = self.s.guest("take", make(os.path.join(self.data, "zips"), name, text, version), who="joshua")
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
        super().__init__(name)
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
    p.write("text", "Another\nstep 3\n")
    until(lambda: p.words().get("Step") == "3", 5)
    p.that("`open answers back` has the one that was kept", t.enter("open answers back", sees="has the text again that it had when you opened it") and until(lambda: p.words().get("Step") == "20", 5) and p.read() == FIRST.replace("step 1", "step 20"), (p.said()[-300:], p.words(), p.read()))
    p.that("one that is made of no text says so, where it is from, and what opens its window", t.enter("open plain", sees="`launch plain` opens its window.") and "is made in C++, and there is no text to open. Its source: https://example.org/plain" in p.said(), p.said()[-400:])

    p.write("text", "Another\nstep 4\n")
    until(lambda: p.words().get("Step") == "4", 5)
    t.enter("quit")
    t.until(lambda: not t.running(), 10)
    t.start()
    t.until(t.let_in, 15)
    p.write("text", "Another\nstep 5\n")
    p.that("in the next terminal it goes on", until(lambda: p.words().get("Step") == "5", 8), p.words())
    p.that("and has the same to go back to", t.enter("open answers back", sees="has the text again that it had when you opened it") and until(lambda: p.words().get("Step") == "20", 5), (p.said()[-300:], p.words()))
    t.enter("close answers", sees="is closed")
    p.that("one that is closed is opened with it", t.enter("open answers", sees="is open in your editor") and until(lambda: p.s.runs("answers"), 8), p.said()[-400:])

    t.key(face.F11)
    t.until(lambda: t.shows()["full"])
    def menu_on(name):
        spot = lambda: next((s for x in t.shows()["places"] if x["what"] == "status" for s in x["spots"] if name in s[0].split()[:2]), None)  # noqa: E731
        t.until(spot)
        t.click(*spot()[1:3], 3)
        t.until(lambda: t.shows()["menu"])
        said = [m[0] for m in t.shows()["menu"]]
        t.key(apart.ESCAPE), t.until(lambda: not t.shows()["menu"])
        return said
    p.that("the menu on it has the same", any(m.startswith("Open it") for m in menu_on("answers")), menu_on("answers"))
    p.that("and not on one that is made of no text", not any(m.startswith("Open it") for m in menu_on("plain")), menu_on("plain"))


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
    p.that("and is as it was when it is told to be", t.enter("open answers back", sees="has the text again that it had when you opened it") and until(lambda: p.words().get("Step") == "1", 5) and p.read() == FIRST, (p.words(), p.read()))


PARTS = {"changed": (changed, {"asking": True}), "kept": (kept, {"asking": True}), "none": (none, {"asking": True}), "word": (word, {}), "table": (table, {})}

if __name__ == "__main__":
    sys.exit(own.tried(Seat if sys.argv[1:2] in (["word"], ["table"]) else Part, PARTS))
