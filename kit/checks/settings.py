"""settings: what can be set of an application, by its own `options.json`, in the form of WeaverOS's own options.

For cmake/piece_settings.cmake and LivingPiece.cmake, which make names of C++ of it, core/options/app_options.cpp, which reads it as the
session does, and session/live.cpp, by which one is changed while it runs. kit/checks/settled is the application, with the six values of
a garden.
"""
CHECK = {"seconds": 40, "parts": {"header": {"needs": ["nothing"]}, "runs": {}, "boxed": {"needs": ["box"]}}}

import json
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
from trial import PIECE, REPO, Check, own, until  # noqa: E402

sys.path.insert(0, os.path.join(REPO, "kit", "mcp"))
ASSETS = os.path.join(HERE, "settled", "assets")
SETTLED = os.path.join(os.path.dirname(PIECE), "check-settled" + os.path.splitext(PIECE)[1])
BOXED = os.path.join(REPO, "build", "pieces", "check-settled.wasm")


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

class Part(Check):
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
        return self.s.guest("read", "settled", who="joshua")


def runs(p):
    """What its maker meant is there by its name, and each can be another while it runs."""
    p.that("it goes by what its maker meant", until(lambda: "grows in 20, evening at 18, letters 14" in p.says()) and "hedgehog at 446 252, grass 6fae5a" in p.says(), p.says())
    now = p.fields()
    p.that("each is there under `settings`, by its name", {k[9:]: v for k, v in now.items() if k.startswith("settings/")} == {"grows_in": "20", "evening": "18", "letters": "14", "hedgehog_x": "446", "hedgehog_y": "252", "grass": "#6fae5a"}, now)
    for path, to, says in (("grows_in", "0.5", "grows in 0.5,"), ("letters", "20", "letters 20"), ("grass", "#c08a3a", "grass c08a3a")):
        p.ask("living.ChangeLive", name="settled", path="settings/" + path, to=to, sure=True)
        p.that("%s is %s at once, and the application goes by it" % (path, to), until(lambda: says in p.says()), p.says())  # noqa: B023
    p.that("and nothing else of it is another", p.fields()["count"] == "0" and "evening at 18" in p.says(), p.fields())


PARTS = {"header": (header, {}), "runs": (runs, {}), "boxed": (runs, {"library": BOXED})}

if __name__ == "__main__":
    sys.exit(own.tried(lambda name, **how: (Alone if name == "header" else Part)(name, **how), PARTS))
