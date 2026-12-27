"""settings: what can be set of an application, by its own `options.json`, in the form of WeaverOS's own options.

For cmake/piece_settings.cmake and LivingPiece.cmake, which make names of C++ of it, core/options/app_options.cpp, which reads it as the
session does, and session/live.cpp, by which one is changed while it runs. kit/checks/settled is the application, with the six values of
a garden.
"""
CHECK = {"seconds": 40, "parts": {"header": {"needs": ["nothing"]}, "runs": {}, "boxed": {"needs": ["box"]}, "yours": {}, "opened": {}, "given": {"needs": ["box"]}, "place": {"needs": ["desk"]}, "by_hand": {}, "newer": {}, "own_hand": {}, "native": {}, "installed": {"needs": ["box"]}, "whose": {"needs": ["box"]}, "settled": {}, "falls": {"needs": ["box"]}}}

import json
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
from trial import PIECE, REPO, Check, own, until  # noqa: E402

sys.path.insert(0, os.path.join(REPO, "kit", "mcp"))
ASSETS = os.path.join(HERE, "settled", "assets")
SETTLED = os.path.join(os.path.dirname(PIECE), "check-settled" + os.path.splitext(PIECE)[1])
BOXED = os.path.join(REPO, "build", "pieces", "check-settled.wasm")
FIRM, SECOND = (SETTLED.replace("check-settled", "check-settled-" + which) for which in ("firm", "second"))
MARK = "   # tried, not kept yet"


class Alone(Check):
    """What needs no session."""

    def __init__(self, name):
        super().__init__()

    def end(self):
        pass


# ---- names of C++ ----

def header(c):
    """What is made of a list, and that a wrong one is refused as it is built, with the option that is wrong."""
    folder = own.folder("header")

    def made(all_, *more):
        """(whether it went, what was said, the header)"""
        to, of = os.path.join(folder, "settings.hpp"), os.path.join(folder, "options.json")
        if os.path.exists(to):
            os.remove(to)
        with open(of, "w", encoding="utf-8") as f:
            f.write(all_ if isinstance(all_, str) else json.dumps(all_))
        r = subprocess.run([shutil.which("cmake"), "-DFROM=" + of, "-DTO=" + to, *more, "-P", os.path.join(REPO, "cmake", "piece_settings.cmake")], capture_output=True, text=True, encoding="utf-8", errors="replace")
        return r.returncode == 0, " ".join((r.stdout + r.stderr).split()), open(to, encoding="utf-8").read() if os.path.exists(to) else ""

    with open(os.path.join(ASSETS, "options.json"), encoding="utf-8") as f:
        garden = f.read()
    went, said, text = made(garden)
    c.that("each option is a member by its name, of its kind and with its value, and its sentence stands by it",
           went and "double grows_in = 20.0; ///< How many seconds a plant" in text and "std::int64_t letters = 14;" in text and "zen::Color grass = zen::Color::hex(0x6fae5a);" in text, said + text)
    c.that("they are kept", "ZEN_KEEP(grows_in, evening, letters, hedgehog_x, hedgehog_y, grass);" in text, text)
    went, said, text = made(garden, "-DFIRM=ON")
    c.that("firm, each is a constant, and none is kept", went and "static constexpr double grows_in = 20.0;" in text and "ZEN_KEEP" not in text, said + text)

    def one(**more):
        return {"options": [{k: v for k, v in dict({"name": "speed", "kind": "whole", "value": "4", "least": 0, "most": 9}, **more).items() if v is not None}]}
    went, said, text = made({"options": [{"name": "a", "kind": "yes-no", "value": True}, {"name": "b", "kind": "words", "value": 'say "hi" \\ bye'}, {"name": "c", "kind": "choice", "value": "sun", "one_of": ["rain", "sun"]}, {"name": "d", "kind": "number", "value": 0.5, "least": 0, "most": 1}]})
    c.that("the other kinds, and a value that is written as a maker writes it", went and "bool a = true;" in text and r'std::string b = "say \"hi\" \\ bye";' in text and 'std::string c = "sun";' in text and "double d = 0.5;" in text, said + text)
    c.that("an application of which nothing can be set yet has an empty one", made({"options": []})[0] and "struct Settings {" in made({"options": []})[2])
    for what, bad, says in (("a name that C++ would not take", one(name="Speed!"), "`Speed!` cannot be a name"), ("one that is there twice", {"options": one()["options"] * 2}, "`speed` cannot be a name"), ("a kind that there is not", one(kind="int"), "there is no kind `int`"),
                            ("a value outside of its limits", one(value="12"), "speed: 12 is not between 0 and 9"), ("a word where a number belongs", one(value="fast"), "`fast` is no whole number"), ("no limits", one(most=None), "it wants `least` and `most`"),
                            ("a choice among nothing", one(kind="choice"), "it wants `one_of`"), ("a value that is not one of them", one(kind="choice", one_of=["a", "b"]), "`4` is none of those"), ("what is no colour", one(kind="colour", value="green"), "`green` is no colour"),
                            ("no value", one(value=None), "has no `value`"), ("a file that cannot be read", "{", "there is no list `options`")):
        went, said, text = made(bad)
        c.that("refused, with why: " + what, not went and says in said and not text, said)


# ---- while it runs ----

class Told:
    """What a person says to such an application, and what it is then."""

    def ask(self, shape, who="joshua", **fields):
        import agent
        way = agent.Loom(self.s.home, who, credential="secret-of-" + who)
        try:
            return way.call(shape, fields, "living.desk")
        finally:
            way.close()

    def fields(self):
        return {f["path"]: f["value"] for f in self.ask("living.LookLive", name="settled", seen="", colour="")["fields"]}

    def says(self):
        """What stands in its window, in one line: there a long one is broken."""
        return " ".join(self.s.guest("read", "settled", who="joshua").split())

    def set(self, name, to):
        """By a person's hand, in `live`: what was said."""
        return self.ask("living.ChangeLive", name="settled", path="settings/" + name, to=to, sure=True)["value"]

    def look(self, who="joshua", what="", open=False):
        return self.ask("living.LookSettings", who=who, name="settled", what=what, open=open)

    def yours(self):
        """What counts of each, where that is another than its maker meant."""
        return {r["name"]: r["yours"] for r in self.look()["rows"] if r["mine"]}

    def changed(self):
        """The list "changed live"."""
        return [(c["path"], c["was"], c["now"], c["n"]) for c in self.ask("living.LookLive", name="settled", seen="", colour="")["changed"]]

    def file(self):
        return os.path.join(self.s.home, "settings", "settled.txt")

    def rows(self):
        """Those that set something, as they stand in the file."""
        try:
            with open(self.file(), encoding="utf-8") as f:
                return [line for line in f.read().splitlines() if line and not line.startswith("#")]
        except OSError:
            return []

    def again(self):
        """The session ends, and another begins."""
        self.s.stop()
        self.that("the session ends, and begins anew", self.s.start() and until(lambda: self.s.runs("settled") and "grows in" in self.says()), self.s.last_words())


class Part(Told, Check):
    """A session with a person in it, and an application with settings."""

    def __init__(self, name, library=SETTLED):
        super().__init__()
        self.s = trial.Trial("settings-" + name)
        self.s.write("guests.json", {"listen": self.s.port, "guests": [{"name": "joshua", "credential": "secret-of-joshua", "person": True}, {"name": "ada", "credential": "secret-of-ada"}]})
        self.that("the session starts", self.s.start(), self.s.last_words())
        self.s.guest("load", "settled", self.s.lib(library, "settled" + os.path.splitext(library)[1]), "--assets", ASSETS)
        self.that("and the application in it", until(lambda: self.s.runs("settled")), self.s.guest("notes"))

    def end(self):
        self.s.stop()


def runs(p):
    """What its maker meant is there by its name, and each can be another while it runs."""
    p.that("it goes by what its maker meant", until(lambda: "grows in 20, evening at 18, letters 14" in p.says()) and "hedgehog at 446 252, grass 6fae5a" in p.says(), p.says())
    now = p.fields()
    p.that("each is there under `settings`, by its name", {k[9:]: v for k, v in now.items() if k.startswith("settings/")} == {"grows_in": "20", "evening": "18", "letters": "14", "hedgehog_x": "446", "hedgehog_y": "252", "grass": "#6fae5a"}, now)
    for path, to, says in (("grows_in", "0.5", "grows in 0.5,"), ("letters", "20", "letters 20"), ("grass", "#c08a3a", "grass c08a3a")):
        p.ask("living.ChangeLive", name="settled", path="settings/" + path, to=to, sure=True)
        p.that("%s is %s at once, and the application goes by it" % (path, to), until(lambda: says in p.says()), p.says())  # noqa: B023
    p.that("and nothing else of it is another", p.fields()["count"] == "0" and "evening at 18" in p.says(), p.fields())


def yours(p):
    """A change is theirs at once, marked as one that was not kept yet, until it is kept or taken back."""
    until(lambda: "grows in 20" in p.says())
    p.that("nothing is theirs yet, and there is no file", p.yours() == {} and not os.path.exists(p.file()), p.yours())
    said = p.set("letters", "20")
    p.that("a change counts at once", "is 20 now, and was 14" in said and p.yours() == {"letters": "20"}, (said, p.yours()))
    p.that("and stands in their file, with the mark, once it was borne", until(lambda: p.rows() == ["letters = 20" + MARK], 8), p.rows())
    p.set("grass", "#c08a3a")
    until(lambda: len(p.rows()) == 2, 8)
    p.that("another one beside it", p.rows() == ["letters = 20" + MARK, "grass = #c08a3a" + MARK] and [c[:3] for c in p.changed()] == [("settings/letters", "14", "20"), ("settings/grass", "#6fae5a", "#c08a3a")], (p.rows(), p.changed()))
    p.again()
    p.that("both hold over a restart, with their mark", until(lambda: "letters 20" in p.says() and "grass c08a3a" in p.says(), 6) and len(p.changed()) == 2 and p.rows() == ["letters = 20" + MARK, "grass = #c08a3a" + MARK], (p.says(), p.changed(), p.rows()))
    first, second = (c[3] for c in p.changed())
    said = p.ask("living.EndLive", name="settled", n=first, keep=True, sure=False, all=False)["value"]
    p.that("kept, the mark goes, and it is off the list", "is yours from now on" in said and until(lambda: p.rows() == ["letters = 20", "grass = #c08a3a" + MARK], 6) and len(p.changed()) == 1, (said, p.rows(), p.changed()))
    said = p.ask("living.EndLive", name="settled", n=second, keep=False, sure=False, all=False)["value"]
    p.that("taken back, the row goes, and what its maker meant counts again", "is #6fae5a again" in said and until(lambda: "grass 6fae5a" in p.says()) and until(lambda: p.rows() == ["letters = 20"], 8) and p.yours() == {"letters": "20"}, (said, p.says(), p.rows()))
    p.set("letters", "24")
    p.that("what was kept before is what a change goes back to", until(lambda: p.rows() == ["letters = 24" + MARK], 8) and p.changed()[0][1:3] == ("20", "24"), (p.rows(), p.changed()))
    p.ask("living.EndLive", name="settled", n=0, keep=False, sure=False, all=False)
    p.that("and does", until(lambda: "letters 20" in p.says()) and until(lambda: p.rows() == ["letters = 20"], 8), (p.says(), p.rows()))
    p.set("letters", "14")
    p.that("set to what its maker meant, there is no row for it", until(lambda: p.rows() == [], 8) and p.yours() == {}, (p.rows(), p.yours()))
    p.ask("living.EndLive", name="settled", n=0, keep=True, sure=False, all=False)
    p.that("and with none left there is no file", until(lambda: not os.path.exists(p.file()), 6), p.rows())
    # What does not fit never gets there.
    for name, to, says in (("letters", "99", "it goes from 8 to 28"), ("letters", "many", "whole number"), ("grows_in", "0.1", "it goes from 0.5 to 600"), ("grass", "green", "colour")):
        try:
            said = p.set(name, to)
        except Exception as e:  # refused
            said = str(e)
        p.that("%s = %s is refused, in words" % (name, to), says in said and p.yours() == {}, said)
    # Who sees what.
    a = p.look(who="ada")
    p.that("an agent sees what there is and what was meant, and nothing of what somebody set", len(a["rows"]) == 6 and all(r["yours"] == "" and not r["mine"] for r in a["rows"]) and a["file"] == "" and a["rows"][2]["meant"] == "14", a.fields)
    p.that("each has its sentence, and its group", p.look()["rows"][0]["says"].startswith("How many seconds a plant") and p.look()["rows"][0]["group"] == "How it grows", p.look()["rows"][0])
    p.set("letters", "22")
    p.s.guest("close", "settled", who="joshua") if p.s.runs("settled") else None
    p.that("closed right after a change, it is in the file all the same", until(lambda: p.rows() == ["letters = 22" + MARK], 6), p.rows())


def given(p):
    """What is theirs, or some of it, as a file for somebody else, and such a file laid on theirs."""
    until(lambda: "grows in 20" in p.says())
    live = lambda *w, who="joshua": p.s.guest("live", "settled", *w, who=who).strip()  # noqa: E731
    p.that("with nothing set there is nothing to hand on, and that is said", "so there is nothing to hand on" in live("give", "spring"), live("give", "spring"))
    p.set("letters", "20"), p.set("grass", "#c08a3a"), p.set("evening", "16")
    said = live("give", "spring")
    file = os.path.join(p.s.home, "settings", "given", "settled-spring.txt")
    text = open(file, encoding="utf-8").read() if os.path.exists(file) else ""
    p.that("a word makes a file of what is theirs, also of what was set a moment ago", file in said and text.split("[settled]\n")[-1] == "evening = 16\nletters = 20\ngrass = #c08a3a\n", (said, text))
    p.that("it says what it is, and holds nothing of whose it is", text.startswith("# settled, as somebody set it: spring.") and "joshua" not in text and p.s.home not in text and len(text) < 500, text)
    p.that("some of it alone", live("give", "colours", "grass").startswith("grass: they are in ") and open(file.replace("spring", "colours"), encoding="utf-8").read().endswith("[settled]\ngrass = #c08a3a\n"), live("give", "colours", "grass"))
    p.that("what is as it was meant, and what there is not, are said", "there is nothing of it to hand on" in live("give", "x", "grows_in") and "There is no option `leters`" in live("give", "x", "leters"), (live("give", "x", "grows_in"), live("give", "x", "leters")))
    with open(file, "a", encoding="utf-8") as f:
        f.write("# with my love\n")
    live("give", "spring")
    p.that("a file that is there already stays as it is", open(file, encoding="utf-8").read().endswith("# with my love\n") and os.path.exists(file.replace("spring", "spring-2")), os.listdir(os.path.dirname(file)))
    p.that("a name that is a path is none", "it is called by letters" in live("give", "../spring"), live("give", "../spring"))
    p.that("an agent makes none, and lays none", "only a person" in live("give", "mine", who="ada") and "only a person" in live("lay", file, who="ada"), (live("give", "mine", who="ada"), live("lay", file, who="ada")))
    # On somebody else's: as it was meant, but for the letters.
    p.ask("living.EndLive", name="settled", n=0, keep=False, sure=False, all=True)
    until(lambda: "grows in 20, evening at 18, letters 14" in p.says())
    p.set("evening", "16")
    said = live("lay", file)
    p.that("laid on another it is so there, at once", "'settled-spring.txt' is laid on settled: letters is 20; grass is #c08a3a" in said and "So already: evening" in said and until(lambda: "letters 20" in p.says() and "grass c08a3a" in p.says()), (said, p.says()))
    p.that("each as a change of theirs, that waits for a yes and can be taken back by itself", sorted(c[0] for c in p.changed()) == ["settings/evening", "settings/grass", "settings/letters"] and until(lambda: len(p.rows()) == 3 and all(r.endswith(MARK) for r in p.rows()), 8), (p.changed(), p.rows()))
    other = os.path.join(own.folder("theirs"), "theirs.txt")

    def lays(text):
        with open(other, "w", encoding="utf-8") as f:
            f.write(text)
        return live("lay", other)
    said = lays("[settled]\nletters = 99\nspeed = 3\ngrass = green\nhedgehog_x = 100\n")
    p.that("of a file with rows that do not fit the others are laid, and those are said", "hedgehog_x is 100" in said and "'letters' stays: it goes from 8 to 28" in said and "there is no 'speed' in this one" in said and "'grass' stays" in said and p.yours()["letters"] == "20", said)
    p.that("one for another application is refused", "is for 'calendar', and this is 'settled'" in lays("[calendar]\nletters = 9\n"), lays("[calendar]\nletters = 9\n"))
    for what, text in (("any other text", "letters = 9\n"), ("nothing", ""), ("a large one", "[settled]\nletters = 9\n" + "# \n" * 30000)):
        p.that("%s is no such file" % what, "holds no settings that somebody handed on" in lays(text) and p.yours()["letters"] == "20", lays(text))
    p.that("and where there is none, that is said", "there is no file" in live("lay", other + "x"), live("lay", other + "x"))
    said = lays("[settled]\nhedgehog_x = 13\nletters = 22\n")
    p.that("one by which it falls stands as it was borne before, and is said; what comes after it is laid", "letters is 22" in said and "'hedgehog_x' stays: it cannot bear 13" in said and until(lambda: "hedgehog at 100" in p.says() and "letters 22" in p.says(), 8), (said, p.says()))
    time.sleep(3.6)
    p.that("and so it is in their file", "hedgehog_x = 100" + MARK in p.rows() and "letters = 22" + MARK in p.rows(), p.rows())


def by_hand(p):
    """Somebody writes into the file themselves: it counts as they save it."""
    until(lambda: "grows in 20" in p.says())

    def save(text):
        os.makedirs(os.path.dirname(p.file()), exist_ok=True)
        time.sleep(0.05)
        with open(p.file(), "w", encoding="utf-8") as f:
            f.write(text)
    save("# mine\nletters = 18   # for my mother\ngrows_in = 2\n")
    p.that("what one saves counts at once", until(lambda: "grows in 2," in p.says() and "letters 18" in p.says(), 6) and p.yours() == {"letters": "18", "grows_in": "2"}, (p.says(), p.yours()))
    p.that("and is no change that waits to be kept", p.changed() == [], p.changed())
    save("letters = 180\nleters = 20\ngrows_in = 2\n")
    p.that("what is wrong is said by its row, and what its maker meant counts", until(lambda: "letters 14" in p.says(), 6) and until(lambda: "row 1: `letters = 180`: it goes from 8 to 28" in p.s.guest("notes", "settled") and "row 2: there is no option `leters`. `letters` perhaps?" in p.s.guest("notes", "settled")), (p.says(), p.s.guest("notes", "settled")[-600:]))
    save("# mine\nletters = 18   # for my mother\n")
    until(lambda: "letters 18" in p.says(), 6)
    p.set("letters", "20")
    with_row = lambda: open(p.file(), encoding="utf-8").read()  # noqa: E731
    p.that("a change by hand in `live` is one row of it, and all else stays as they wrote it", until(lambda: with_row() == "# mine\nletters = 20   # tried, not kept yet\n", 8), with_row())
    save("# mine\nletters = 21\n")
    p.that("written over in the file it is theirs, and off the list", until(lambda: "letters 21" in p.says(), 6) and until(lambda: p.changed() == [], 4), (p.says(), p.changed()))
    os.remove(p.file())
    p.that("without the file all is as it was meant", until(lambda: "grows in 20, evening at 18, letters 14" in p.says(), 6) and p.yours() == {}, p.says())


def opened(p):
    """All of it to be read, and the file to be written in, with a row for each."""
    until(lambda: "grows in 20" in p.says())
    p.set("letters", "20")
    p.that("a change is among what is shown before the file has it", "letters = 20 " in p.look()["shown"] and "a change by hand" in p.look()["shown"] and p.rows() == [], p.look()["shown"])
    until(lambda: p.rows() == ["letters = 20" + MARK], 8)
    p.that("it is shown as WeaverOS's own options are", all(x in p.look()["shown"] for x in ("What you can set in settled.", "How it grows", "letters = 20", "your file, row", "evening = 18")), p.look()["shown"])
    p.that("and all about one of them", "How large the names under the plants are" in p.look(what="letters")["shown"] and "By itself it is 14" in p.look(what="letters")["shown"], p.look(what="letters")["shown"])
    p.that("a name that there is not is said, with the one that is near", "There is no option `leters`. `letters` perhaps?" in p.look(what="leters")["shown"], p.look(what="leters")["shown"])
    p.that("a value behind it is told where it belongs", "`live settled` changes it while it runs" in p.look(what="letters = 9")["shown"] and "No program writes" not in p.look(what="letters = 9")["shown"], p.look(what="letters = 9")["shown"])
    p.that("an agent is shown nothing of it, and opens nothing", p.look(who="ada", open=True)["shown"] == "" and p.rows() == ["letters = 20" + MARK] and "#evening" not in open(p.file(), encoding="utf-8").read(), p.rows())
    a = p.look(open=True)
    text = open(p.file(), encoding="utf-8").read()
    p.that("opened, each has its row, and what was set has its mark still", a["words"] == "" and p.rows() == ["letters = 20" + MARK] and all("\n#" + x in text for x in ("grows_in = 20", "evening = 18", "grass = #6fae5a")), (a["words"], text[-900:]))
    p.set("evening", "16")
    p.that("a change takes its own row there", until(lambda: "\nevening = 16" + MARK + "\n" in open(p.file(), encoding="utf-8").read(), 8) and "#evening" not in open(p.file(), encoding="utf-8").read(), p.rows())
    p.ask("living.EndLive", name="settled", n=0, keep=False, sure=False, all=True)
    p.that("and taken back it is as it was made", until(lambda: open(p.file(), encoding="utf-8").read() == text.replace("letters = 20" + MARK, "#letters = 14"), 8), open(p.file(), encoding="utf-8").read()[-900:])
    with open(p.file(), "w", encoding="utf-8") as f:
        f.write("# mine\nletters = 18   # for my mother\n")
    until(lambda: "letters 18" in p.says(), 6)
    a = p.look(open=True)
    old = [n for n in os.listdir(os.path.dirname(p.file())) if n.startswith("settled.before-")]
    p.that("where somebody wrote something beside their rows, the file before is kept, and that is said", len(old) == 1 and old[0] in a["words"] and "for my mother" in open(os.path.join(os.path.dirname(p.file()), old[0]), encoding="utf-8").read() and p.rows() == ["letters = 18"], (old, a["words"], p.rows()))


def newer(p):
    """Another version, with one more, one of another kind, one that means something else by itself, and one that is gone."""
    until(lambda: "grows in 20" in p.says())
    for name, to in (("letters", "20"), ("hedgehog_y", "200"), ("evening", "16")):
        p.set(name, to)
    p.ask("living.EndLive", name="settled", n=0, keep=True, sure=False, all=True)
    until(lambda: len(p.rows()) == 3, 8)
    p.s.guest("do", "settled", "click:One more", who="joshua")
    until(lambda: p.fields()["count"] == "1")
    p.set("letters", "21"), p.set("evening", "17")  # two that nobody has kept yet
    until(lambda: "evening = 17" + MARK in p.rows(), 8)
    p.s.guest("unload", "settled", who="joshua")
    p.s.guest("load", "settled", p.s.lib(SECOND, "second" + os.path.splitext(SECOND)[1]), "--assets", os.path.join(HERE, "settled", "second"))
    p.that("the newer one runs, and how far it had come is there", until(lambda: "second:" in p.says()) and until(lambda: p.fields()["count"] == "1"), p.says())
    p.that("what fits is theirs as before; what does not goes by what is meant now, and so does what is new and what means something else", until(lambda: "grows in 30, evening at 17, letters middling, wind false" in p.says(), 6), p.says())
    p.that("nothing is lost: the rows that mean nothing any more are set aside, each with why", p.rows() == ["evening = 17" + MARK] and "# set aside, it does not fit any more: letters = 21" in open(p.file(), encoding="utf-8").read() and "# set aside, there is none any more: hedgehog_y = 200" in open(p.file(), encoding="utf-8").read(), open(p.file(), encoding="utf-8").read())
    p.that("and that is said, where one looks", "`hedgehog_y`" in p.look()["words"] and "`letters = 21`" in p.look()["words"] and "That is set aside in it, and not lost" in p.look()["words"], p.look()["words"])
    p.that("of the two that waited to be kept, the one that means something still does", [c[0] for c in p.changed()] == ["settings/evening"], p.changed())
    p.ask("living.EndLive", name="settled", n=0, keep=True, sure=False, all=False)
    until(lambda: p.rows() == ["evening = 17"], 8)
    p.that("and in the notes", "other settings than your file knew" in p.s.guest("notes", "settled"), p.s.guest("notes", "settled")[-500:])
    p.set("letters", "large")
    p.that("the one of another kind is set as that now", until(lambda: "letters large" in p.says()) and p.yours() == {"evening": "17", "letters": "large"}, (p.says(), p.yours()))
    try:
        said = p.set("letters", "huge")
    except Exception as e:  # refused
        said = str(e)
    p.that("and is one of its words", "it is one of small, middling, large" in said, said)
    p.again()
    p.that("a second time nothing is set aside, and nothing is said", p.look()["words"] == "" and until(lambda: "letters large" in p.says(), 6), (p.look()["words"], p.says()))
    # And the version before comes back.
    p.s.guest("do", "settled", "click:One more", who="joshua")
    p.that("(it goes on in the newer one)", until(lambda: p.fields()["count"] == "2"), p.fields())
    p.s.guest("unload", "settled", who="joshua")
    p.s.guest("load", "settled", p.s.lib(SETTLED, "back" + os.path.splitext(SETTLED)[1]), "--assets", ASSETS)
    p.that("with the version before, what was set aside is theirs again", until(lambda: "evening at 17" in p.says() and "hedgehog at 446 200" in p.says(), 6) and "yours again, as this version has it: " in p.look()["words"] and "hedgehog_y" in p.look()["words"].split("yours again")[-1], (p.says(), p.look()["words"], open(p.file(), encoding="utf-8").read()))
    p.that("and what was done in the newer one stays: a setting that this one has no place for is no reason to go back to how it was then", p.fields()["count"] == "2", p.fields())
    p.that("also the one that was set otherwise meanwhile, and what was set then waits for the newer one", "letters 21" in p.says() and "# set aside, it does not fit any more: letters = large" in open(p.file(), encoding="utf-8").read(), (p.says(), open(p.file(), encoding="utf-8").read()))
    # A file in which all of them are shown is made anew with the new ones, and the one before is kept.
    p.s.guest("unload", "settled", who="joshua")
    sys.path.insert(0, os.path.join(REPO, "kit"))
    import options
    old = options.Those("settled", os.path.join(ASSETS, "options.json"))
    with open(p.file(), "w", encoding="utf-8") as f:
        f.write(options.made({"evening": "17"}, those=old))
    p.s.guest("load", "settled", p.s.lib(SECOND, "third" + os.path.splitext(SECOND)[1]), "--assets", os.path.join(HERE, "settled", "second"))
    until(lambda: "evening at 17" in p.says(), 6)
    text = open(p.file(), encoding="utf-8").read()
    p.that("a file that shows all of them is made anew with what is new, and what was set is in it", p.rows() == ["evening = 17"] and "#wind = no" in text and "new in it: wind" in p.look()["words"], (text[-900:], p.look()["words"]))
    p.that("and the one before is beside it", [n for n in os.listdir(os.path.dirname(p.file())) if n.startswith("settled.before-")] != [], os.listdir(os.path.dirname(p.file())))


def installed(p):
    """One that is put in from a .zip: what is set of it goes with it, and goes when it is to go."""
    import apps
    with open(BOXED, "rb") as f:
        code = f.read()
    with open(os.path.join(ASSETS, "options.json"), encoding="utf-8") as f:
        zip_ = apps.make(own.folder("zips"), "1.0", name="settled", code=code, files={"settled/assets/options.json": f.read()})
    p.s.guest("unload", "settled", who="joshua")
    said = p.s.guest("take", zip_, who="joshua")
    p.that("it is put in, and says what can be set of it", until(lambda: "grows in 20" in p.says(), 12) and len(p.look()["rows"]) == 6, said)
    p.set("letters", "20")
    until(lambda: p.rows() == ["letters = 20" + MARK], 8)
    p.set("hedgehog_x", "15")
    p.that("one at which it closes itself is not in the file", until(lambda: not p.s.runs("settled"), 8) and p.rows() == ["letters = 20" + MARK], (p.s.guest("notes", "settled")[-400:], p.rows()))
    p.s.guest("launch", "settled", who="joshua")
    p.that("so it can be opened again, and stays, with what was borne", until(lambda: "hedgehog at 446" in p.says() and "letters 20" in p.says(), 8) and own.stays(lambda: p.s.runs("settled"), 1.5), p.s.guest("notes", "settled")[-400:])
    said = p.s.guest("drop", "settled", who="joshua")
    p.that("whoever takes it out is told that it keeps something", "--keep" in said and "--delete-kept" in said, said)
    p.s.guest("drop", "settled", "--keep", who="joshua")
    p.that("what was set stays when that is to stay", until(lambda: not p.s.runs("settled"), 6) and p.rows() == ["letters = 20" + MARK], p.rows())
    p.s.guest("take", zip_, who="joshua")
    p.that("and counts as it is put in again", until(lambda: "letters 20" in p.says(), 12), p.says())
    p.s.guest("drop", "settled", "--delete-kept", who="joshua")
    p.that("and goes with all else when it is to go", until(lambda: not os.path.exists(p.file()), 8), p.rows())


def own_hand(p):
    """What a person sets in the application's own window is theirs too: a game that forgot its volume would be called broken."""
    until(lambda: "grows in 20" in p.says())
    press = lambda what: p.s.guest("do", "settled", "click:" + what, who="joshua")  # noqa: E731
    time.sleep(1.5)
    press("Larger letters")
    p.that("a button of its own makes it another", until(lambda: "letters 15" in p.says()), p.says())
    p.that("which is theirs once it was borne, with no mark and in no list: a hand did it", until(lambda: p.rows() == ["letters = 15"], 9) and p.yours() == {"letters": "15"} and p.changed() == [], (p.rows(), p.yours(), p.changed()))
    p.again()
    p.that("and holds over a restart", until(lambda: "letters 15" in p.says(), 6) and p.rows() == ["letters = 15"], (p.says(), p.rows()))
    p.set("letters", "20")
    until(lambda: p.rows() == ["letters = 20" + MARK], 8)
    time.sleep(1.5)
    press("Larger letters")
    p.that("one that was changed in `live` and then by its own button is as the button has it, and waits for no yes", until(lambda: p.rows() == ["letters = 21"], 16) and p.changed() == [], (p.rows(), p.changed()))
    with open(p.file(), "w", encoding="utf-8") as f:
        f.write("letters = 21\nhedgehog_x = 16\n")
    p.that("what it is given and does not take is no wish of anybody's: the file stays as they wrote it", until(lambda: "hedgehog at 17" in p.says(), 6) and own.stays(lambda: p.rows() == ["letters = 21", "hedgehog_x = 16"], 9), (p.says(), p.rows()))
    # Without a person, again and again.
    seen, end = [], time.time() + 24
    press("Restless")
    while time.time() < end:
        try:
            at = os.stat(p.file()).st_mtime_ns
        except OSError:
            at = 0
        if at not in seen:
            seen.append(at)
        time.sleep(0.05)
    p.that("one that sets something again and again does not write the file each time", len(seen) in (2, 3) and "hedgehog_y" in "".join(p.rows()), (len(seen), p.rows()))
    press("Restless")
    press("Larger letters")
    until(lambda: "letters 22" in p.says())
    p.s.guest("unload", "settled", who="joshua")
    p.that("closed right after, it is theirs all the same", "letters = 22" in p.rows(), p.rows())


def native(p):
    """A native one ends the session by what it cannot bear. As it is back it goes by what was borne, and not by that."""
    until(lambda: "grows in 20" in p.says())
    p.set("letters", "20")
    until(lambda: p.rows() == ["letters = 20" + MARK], 8)
    p.s.guest("live", "settled", "settings/hedgehog_x", "13", who="joshua")
    p.that("the session ends by it", until(lambda: p.s.proc.poll() is not None, 15), p.s.guest("status"))
    p.that("and begins again, with the application", p.s.start() and until(lambda: p.s.runs("settled") and "grows in" in p.says(), 10), p.s.last_words())
    p.that("the hedgehog stands where it stood, and the letters are as they were set", until(lambda: "letters 20" in p.says() and "hedgehog at 446" in p.says(), 6) and p.rows() == ["letters = 20" + MARK], (p.says(), p.rows()))


def settled(p):
    """Built firm: the same names, as constants. There is nothing to be set."""
    p.that("it goes by what its maker meant", until(lambda: "grows in 20, evening at 18, letters 14" in p.says()), p.says())
    p.that("and says that it is settled", p.look()["rows"] == [] and "was settled as it was built" in p.look()["words"], p.look().fields)
    p.that("how far it has come is seen as ever", p.fields()["count"] == "0" and not [f for f in p.fields() if f.startswith("settings/")], p.fields())


def falls(p):
    """What brings the application down never gets into the file, and neither does what was not borne yet as a session ends at once."""
    until(lambda: "grows in 20" in p.says())
    try:
        said = p.set("hedgehog_x", "13")
    except Exception as e:  # refused
        said = str(e)
    p.that("a value that it cannot bear, though its maker says that it fits, is not so for more than a moment", until(lambda: "hedgehog at 446" in p.says() and p.changed() == [], 6) and p.yours() == {}, (said, p.says(), p.changed()))
    p.set("hedgehog_x", "14")
    p.that("and one that it falls by a moment later goes back too", until(lambda: "hedgehog at 446" in p.says() and p.changed() == [], 8), (p.says(), p.changed()))
    time.sleep(3.6)
    p.that("neither is in the file", p.rows() == [] and p.yours() == {}, p.rows())
    p.set("letters", "20")
    until(lambda: p.rows() == ["letters = 20" + MARK], 8)
    p.set("letters", "26")
    p.s.proc.kill()
    p.s.proc.wait()
    p.that("killed right after a change, the file has what was borne", p.rows() == ["letters = 20" + MARK], p.rows())
    p.that("the session begins anew", p.s.start() and until(lambda: p.s.runs("settled") and "grows in" in p.says()), p.s.last_words())
    p.that("and it goes by that", until(lambda: "letters 20" in p.says(), 6), p.says())


def seat(name):
    """A person who sits at a terminal, with the application."""
    import live

    class Here(Told, live.Seat):
        def __init__(self, name):
            live.terminal.Part.__init__(self, "settings-" + name)
            self.s.guest("load", "settled", self.s.lib(SETTLED, "settled" + os.path.splitext(SETTLED)[1]), "--assets", ASSETS)

        def open(self):
            t = self.begin()
            t.key(live.face.F11)
            t.until(lambda: t.shows()["full"])
            t.enter("live settled")
            self.that("`live settled` opens a place beside the line", t.until(lambda: "live" in live.face.what(t) and "How it is meant to be" in self.words()), t.shows()["places"])
            self.goes()
            return t
    return Here(name)


def place(p):
    """The two parts in the terminal: how it is meant to be, and how far it has come."""
    import apart
    from live import RIGHT, LEFT
    t = p.open()
    all_ = p.words()
    p.that("first how it is meant to be, by its maker's groups, then how far it has come", 0 < all_.find("How it is meant to be") < all_.find("How it grows") < all_.find("grows_in") < all_.find("How it looks") < all_.find("grass") < all_.find("How far it has come") < all_.find("count  "), all_)
    p.that("and none of them stands in both", all_.count("letters") == 1 and "settings" not in all_ and "as its maker meant it" in all_, all_)
    p.that("one stands at the first of them", p.row("grows_in").startswith("> "), all_)
    p.choose("letters")
    p.that("the chosen one says what it is for, and how far it goes", t.until(lambda: p.under("How large the names under the plants are") and p.under("from 8 to 28")), p.words())
    t.key(RIGHT)
    p.that("a key changes it at once, and it stands there as one that is not kept yet", t.until(lambda: "  15" in p.row("letters") and "not kept yet; was 14" in p.row("letters")) and until(lambda: "letters 15" in p.says()), p.words())
    p.that("the title says that something is changed, and the part how many are one's own", t.until(lambda: "changed live: 1" in p.words().splitlines()[0] and p.under("yours: 1")), p.words())
    time.sleep(1)
    t.send(1, "k")
    p.that("kept, it is one's own", t.until(lambda: "yours; meant 14" in p.row("letters")) and "changed live" not in p.words().splitlines()[0] and until(lambda: p.rows() == ["letters = 15"], 6), (p.words(), p.rows()))
    p.that("and the chosen one says what its maker meant", p.under("its maker meant 14"), p.words())
    time.sleep(0.6)
    t.send(1, "b")
    p.that("one key brings back what was meant", t.until(lambda: "  14" in p.row("letters")) and until(lambda: p.rows() == [], 8), (p.words(), p.rows()))
    t.until(lambda: "not kept yet; was 15" in p.row("letters"))
    time.sleep(0.6)
    t.send(1, "k")
    p.that("and is as if it had never been otherwise", t.until(lambda: p.row("letters").rstrip().endswith("14") and p.under("as its maker meant it")), p.words())
    p.choose("evening"), t.key(LEFT)
    p.that("another one goes down", t.until(lambda: "  17" in p.row("evening")), p.words())
    t.key(apart.ENTER), t.until(lambda: "[i] 17" in p.words()), t.key(apart.A, apart.CTRL), t.send(1, "50"), time.sleep(0.4), t.key(apart.ENTER)
    p.that("beyond its limits it is refused under its row", t.until(lambda: p.under("it goes from 0 to 24")) and "  17" in p.row("evening"), p.words())
    p.choose("grass"), t.key(apart.ENTER), t.until(lambda: "[i] #6fae5a" in p.words()), t.key(apart.A, apart.CTRL), t.send(1, "#c08a3a"), time.sleep(0.4), t.key(apart.ENTER)
    p.that("a colour is written", t.until(lambda: "#c08a3a" in p.row("grass")) and until(lambda: "grass c08a3a" in p.says()), p.words())
    p.choose("letters"), t.key(RIGHT), t.until(lambda: "not kept yet" in p.row("letters")), time.sleep(1), t.send(1, "k")
    p.that("with one kept and others not, a key stands for one thing", t.until(lambda: "yours; meant 14" in p.row("letters")) and p.words().count("[b]") == 1 and p.under("[b] as it was meant"), p.words())
    time.sleep(0.6), t.send(1, "b")
    p.that("and does that one", t.until(lambda: "  14" in p.row("letters")) and "  17" in p.row("evening") and "#c08a3a" in p.row("grass"), p.words())
    p.choose("grows_in")
    p.that("where the chosen one has none, it is for the last change", t.until(lambda: p.under("[b] Take back the last")), p.words())
    time.sleep(0.6), t.send(1, "x")
    p.that("a place in which only settings were changed goes without a question: they are theirs", t.until(lambda: not any(x["what"] == "live" for x in t.shows()["places"])) and len(p.changed()) == 3, (t.shows()["places"], p.changed()))
    said = t.said()
    t.enter("live settled"), t.until(lambda: "How it is meant to be" in p.words())
    p.that("and nobody is told that something stands there unseen", "no place shows it any more" not in said and "not kept yet" in p.row("evening"), (said[-400:], p.words()))
    p.goes()
    p.choose("count"), t.key(RIGHT)
    p.that("how far it has come is changed as before, and is no setting", t.until(lambda: p.under("CAREFUL") or "was 0" in p.row("count")), p.words())
    t.key(apart.ESCAPE), t.until(lambda: t.shows()["at"] == "you")
    t.enter("config settled")
    p.that("`config settled` says all that can be set of it, and what is one's own", t.until(lambda: "What you can set in settled." in t.said() and "grass = #c08a3a" in t.said()), t.said()[-1500:])
    t.enter("config settled evening")
    p.that("and all about one", t.until(lambda: "By itself it is 18" in t.said()), t.said()[-900:])
    t.enter("config settled open")
    p.that("and opens the file, with every one of them in it", t.until(lambda: "What is yours of settled is open: " in t.said()) and "#hedgehog_x = 446" in open(p.file(), encoding="utf-8").read(), t.said()[-900:])
    t.enter("config letters")
    p.that("WeaverOS's own names come first", t.until(lambda: "letters = " in t.said() and "It is set in your file" in t.said()), t.said()[-900:])
    t.enter("config lettres")
    p.that("and a slip is said as before", t.until(lambda: "There is no option `lettres`. `letters` perhaps?" in t.said()), t.said()[-900:])


def whose(p):
    """What was set is of a program. Another one that is put in under the name begins with none of it, and `back` gives each its own again. A newer
    version is no other program, also where its maker called the class of its state otherwise, or wrote it anew: there it stays as it is."""
    import apps
    zips = own.folder("whose-zips")

    def takes(version, which, assets, *first):
        with open(BOXED.replace("check-settled", "check-settled" + which), "rb") as f, open(os.path.join(HERE, "settled", assets, "options.json"), encoding="utf-8") as g:
            code = f.read() + b"\0" + bytes([len(version) + 2, 1]) + b"v" + version.encode()  # so that each version is a build of its own
            zip_ = apps.make(zips, version, name="settled", code=code, files={"settled/assets/options.json": g.read()})
        for words in first:
            p.s.guest(*words, who="joshua")
        said = p.s.guest("take", zip_, who="joshua")
        until(lambda: "settled %s," % version in p.s.guest("apps", "settled"), 8)
        return said

    def sets(name, to):
        p.set(name, to)
        p.ask("living.EndLive", name="settled", n=0, keep=True, sure=False, all=True)
        return until(lambda: "%s = %s" % (name, to) in p.rows(), 9)
    back = lambda *more: p.s.guest("back", "settled", *more, who="joshua")  # noqa: E731
    has = lambda words, seconds=8: until(lambda: words in p.says(), seconds)  # noqa: E731
    p.s.guest("drop", "settled", "--delete-kept", who="joshua")

    takes("1.0", "", "assets")
    has("letters 14")
    p.s.guest("do", "settled", "click:One more", who="joshua")
    sets("evening", "16"), p.set("letters", "20")
    p.that("somebody set the letters, and the evening, of which the one waits for a yes", until(lambda: p.rows() == ["evening = 16", "letters = 20" + MARK], 9) and has("evening at 16, letters 20"), (p.says(), p.rows()))
    # ---- another program ----
    said = takes("7", "-hears", "pots")  # which does not come in place, as it hears something else
    p.that("another program under the name goes by what its own maker meant, also where one is called the same", has("0 pots, letters 12") and own.stays(lambda: "letters 12" in p.says(), 1.5), p.says())
    p.that("and nothing is set of it", p.rows() == [] and p.yours() == {} and p.changed() == [], (p.rows(), p.yours(), p.changed()))
    p.that("which is said, with the line that has it here as well", all("What you set of 1.0 is not set of 7, which is another program: `live settled lay 1.0`" in w for w in (p.s.guest("apps", "settled"), p.look()["words"])), (said, p.s.guest("apps", "settled"), p.look()["words"]))
    p.that("and nobody is told that a setting of the other is set aside in this one's file", "than your file knew" not in p.s.guest("notes", "settled"), p.s.guest("notes", "settled")[-900:])
    p.that("it can be set for itself", sets("letters", "26") and has("letters 26"), (p.says(), p.rows()))
    said = back()
    p.that("`back` has the first one's again, and none of the other's", has("evening at 16, letters 20") and p.rows() == ["evening = 16", "letters = 20"] and p.fields()["count"] == "1", (said, p.says(), p.rows()))
    p.that("and says so", "what was set of it" in said, said)
    back()
    p.that("and once more the other's", has("0 pots, letters 26") and p.rows() == ["letters = 26"], (p.says(), p.rows()))
    back()
    p.s.stop(), p.s.start()
    p.that("also after a restart", has("evening at 16, letters 20") and p.rows() == ["evening = 16", "letters = 20"], (p.says(), p.rows()))
    takes("8", "-pots", "pots", ("drop", "settled", "--keep"))
    p.that("another build of that one, once the first was taken out, begins with none of it either", has("0 pots, letters 12") and p.rows() == [], (p.says(), p.rows()))
    takes("1.0", "", "assets", ("drop", "settled", "--keep"))
    p.that("put in again, the first has its own", has("evening at 16, letters 20") and p.fields()["count"] == "1", (p.says(), p.rows()))
    # ---- no other program: what was set stays, and is of no version ----
    takes("1.1", "-renamed", "assets")
    p.that("a newer version, in which only the class of its state is called otherwise, begins with what was set", has("evening at 16, letters 20") and p.fields()["count"] == "0" and p.rows() == ["evening = 16", "letters = 20"], (p.says(), p.rows()))
    sets("letters", "22")
    back()
    p.that("and what was set in it stays, though how far it had come is as the older one left it", has("evening at 16, letters 22") and p.fields()["count"] == "1", (p.says(), p.fields(), p.rows()))
    p.s.guest("drop", "settled", "--delete-kept", who="joshua")
    takes("1.0", "", "assets")
    p.that("(another one is there, in which nobody has done anything but set the letters)", has("letters 14") and sets("letters", "22") and p.fields()["count"] == "0", p.says())
    takes("1.2", "-anew", "anew")
    p.that("one that was written anew, and can be set as before and in eight things more, begins with what was set too", has("0 pots, letters 22") and p.rows() == ["letters = 22"], (p.says(), p.rows()))
    sets("letters", "24")
    back()
    p.that("and what is set in that stays with the older one, though that knows the less of it", has("evening at 18, letters 24") and own.stays(lambda: p.rows() == ["letters = 24"], 1.5), (p.says(), p.rows()))
    # ---- and should that be wrong once, one line has it ----
    takes("9", "-pots", "pots")
    has("0 pots, letters 12")
    sets("wheel", "4")
    line = next((w for w in p.look()["words"].split("`") if w.startswith("live settled lay ")), "")
    said = p.s.guest("live", "settled", "lay", line[len("live settled lay "):].strip('"'), who="joshua")
    p.that("the line that is said with it lays on it what was set of the other, as far as it means something here", line != "" and has("letters 24") and until(lambda: p.rows() == ["wheel = 4", "letters = 24" + MARK], 9) and "what was set of 1.0 is laid on settled" in said, (line, said, p.says()))


PARTS = {"header": (header, {}), "runs": (runs, {}), "boxed": (runs, {"library": BOXED}), "yours": (yours, {}), "opened": (opened, {}), "given": (given, {"library": BOXED}), "place": (place, {}), "by_hand": (by_hand, {}), "newer": (newer, {}), "own_hand": (own_hand, {}), "native": (native, {}), "installed": (installed, {}), "whose": (whose, {}), "settled": (settled, {"library": FIRM}), "falls": (falls, {"library": BOXED})}


def made_for(name, **how):
    return Alone(name) if name == "header" else seat(name) if name == "place" else Part(name, **how)


if __name__ == "__main__":
    sys.exit(own.tried(made_for, PARTS))
