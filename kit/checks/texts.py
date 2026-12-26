"""texts: an application that is a text is looked into, changed while it runs, and kept as its next version. For session/texts.cpp and
Folder::once_more. The player here is a small one of our own (kit/checks/text.cpp), in the box."""
CHECK = {"seconds": 40, "needs": ["box"], "parts": {"changed": {}, "kept": {}, "none": {}}}

import json
import os
import sys
import time
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import apps  # noqa: E402
from trial import REPO, client, own, until  # noqa: E402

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


PARTS = {"changed": (changed, {"asking": True}), "kept": (kept, {"asking": True}), "none": (none, {"asking": True})}

if __name__ == "__main__":
    sys.exit(own.tried(Part, PARTS))
