"""options_held: what the person may set. Each option has its sentence, is read by some program, and stands on the page and in
the file that is made; so does every word of the environment and every option of CMake's. The two that read the file, for C++
and for Python, make the same of it, however it is written. And the terminal and the session go by it.

For kit/options.json, kit/options.py, core/options, docs/options.md, and terminal/ where it goes by them.
"""
CHECK = {"seconds": 40, "parts": {"list": {"needs": ["nothing"]}, "both": {}, "session": {}, "terminal": {"seconds": 90, "needs": ["desk"]}}}

import copy
import json
import os
import random
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import own  # noqa: E402
from own import REPO, WINDOWS, Check  # noqa: E402

import options  # noqa: E402  (kit/options.py)

#: Folders of WeaverOS's own source.
SOURCES = ("ask", "cmake", "core", "keeper", "kit", "session", "terminal", "")
#: Words of the environment that are the system's, a compiler's or another program's, and mean here what they mean everywhere.
NOT_OURS = set("""PATH COMPUTERNAME CLAUDE_CONFIG_DIR GIT_AUTHOR_EMAIL GIT_SSH GIT_SSH_COMMAND NoDefaultCurrentDirectoryInExePath HOME USERPROFILE LOCALAPPDATA
USERNAME SHELL LANG LC_ALL LC_CTYPE TERM DISPLAY WAYLAND_DISPLAY XDG_RUNTIME_DIR XDG_ACTIVATION_TOKEN DESKTOP_STARTUP_ID SystemRoot ProgramFiles
ProgramFiles(x86) PROCESSOR_ARCHITECTURE PROCESSOR_ARCHITEW6432 WT_SESSION SDL_VIDEO_DRIVER CLAUDE_CODE_MESSAGING_SOCKET CLAUDE_CODE_MESSAGING_TOKEN
CLAUDE_CODE_SESSION_ID CLAUDE_CONFIG_DIR""".split())
#: What would open a door, or decide who may do what: it is asked where it is decided, and never an option (docs/options.md).
DOORS = "developer listen port guest guests person persons reader readers allow approve approvals deny root presses desk shell program editor credential secret unasked".split()
KINDS = {"yes-no": set(), "whole": {"least", "most"}, "choice": {"one_of"}, "theme": {"one_of"}, "words": set(), "folder": set(), "keys": set()}
COUNTS = ("at once", "after `restart`", "the next time it opens")


def sources(checks=False):
    """{file: its words}, of all that is WeaverOS's own; `checks`: also what tries it."""
    out = {}
    for top in SOURCES:
        for folder, below, files in os.walk(os.path.join(REPO, top)):
            below[:] = [] if not top else [b for b in below if b not in ("__pycache__", "build") and (checks or b != "checks")]
            for f in files:
                if f.endswith((".cpp", ".hpp", ".py", ".cmake", "CMakeLists.txt", ".in")) and (checks or not f.startswith("test_")):
                    name = os.path.relpath(os.path.join(folder, f), REPO).replace(os.sep, "/")
                    if name.startswith("kit/setup/new/") or name == "kit/checks/options_held.py":  # a project that `new` makes, and this
                        continue
                    with open(os.path.join(folder, f), encoding="utf-8") as each:
                        out[name] = each.read()
    return out


def wrong_in(all_, code, page, tried=None):
    """What does not hold of the list, the code and the page, in words. `tried`: the code with what tries it."""
    out, seen = [], set()
    groups = [g["id"] for g in all_["groups"]]
    ours = {f: t for f, t in code.items() if f not in ("kit/options.py", "core/options/options.cpp", "core/options/options.hpp", "core/options/say_options.cpp")}
    for o in all_["options"]:
        name = o.get("name", "?")
        say = lambda what: out.append("the option `%s` %s" % (name, what))  # noqa: E731, B023
        if not re.fullmatch("[a-z][a-z0-9_]{2,30}", name):
            say("has a name that is not small letters, digits and _")
        if name in seen:
            say("is there twice")
        seen.add(name)
        if set(name.split("_")) & set(DOORS):
            say("is about who may do what, which no file decides")
        if o.get("group") not in groups:
            say("is in no group")
        says = o.get("says", "")
        if len(says) < 20 or not says.endswith(".") or not says[0].isupper():
            say("has no sentence that says what is different for the person")
        if o.get("counts") not in COUNTS:
            say("does not say when it counts")
        if o.get("on", "windows") not in ("windows", "linux"):
            say("is on a system that is none")
        kind = o.get("kind")
        if kind not in KINDS or KINDS[kind] - set(o):
            say("is of no kind, or its kind wants more")
        elif options._fits(o, o.get("value", ""))[0] != o.get("value"):
            say("may not be what it is by itself")
        else:
            for such in o.get("such_as", []):
                n, _, v = such.partition(" = ")
                other = next((x for x in all_["options"] if x["name"] == n), None)
                if not other or options._fits(other, v)[0] is None:
                    say("is shown with `%s`, which is not taken" % such)
        read = r"""(?:\b(?:yes|whole|words|settle)|options\.value)\(\s*["']%s["']""" % re.escape(name)
        if not any(re.search(read, t) for t in ours.values()):
            say("is read by no program")
        if "| `%s` |" % name not in page:
            say("is not on the page")
    first = sorted(o["first"] for o in all_["options"] if "first" in o)
    if first != list(range(1, len(first) + 1)) or not 1 <= len(first) <= 12:
        out.append("`first` counts from 1 to ten or so, and each number is there once: %s" % first)
    for f, t in ours.items():
        for name in re.findall(r"""\boptions\.value\(\s*["']([^"']+)["']""", t):
            if name not in seen:
                out.append("%s asks for the option `%s`, which there is not" % (f, name))
    # The environment, in the ways in which it is asked here.
    asked = {}
    for f, t in ours.items():
        for name in re.findall(r"""\b(?:getenv|environment|env)\(\s*L?"([^"]+)"|::say\("([A-Z_]+)"|environ(?:\.get|\.pop|\.setdefault)?[\[(]\s*["']([^"']+)["']|["']([^"']+)["'] (?:not )?in os\.environ""", t):
            asked.setdefault("".join(name), f)
    listed = [e["name"] for e in all_["environment"] + all_["for_tests"]]
    for name, f in sorted(asked.items()):
        if name not in NOT_OURS and name not in listed and not name.startswith("GIT_"):  # which are Git's
            out.append("%s asks the environment for %s, which is on no list" % (f, name))
    for name in listed:
        if "<" not in name and not any(re.search(r"\b%s\b" % name, t) for f, t in (tried or ours).items() if f != "kit/options.json"):
            out.append("%s is on the list, and nothing asks the environment for it" % name)
    # CMake, but for what it settles for others.
    cmake = set()
    for f, t in ours.items():
        if f.endswith((".cmake", "CMakeLists.txt")):
            cmake |= {n for n, rest in re.findall(r"^\s*set\((\w+) (.*CACHE.*)$", t, re.M) if " FORCE)" not in rest} | set(re.findall(r"^\s*option\((\w+)", t, re.M))
    listed = {c["name"] for c in all_["cmake"]}
    out += ["CMake has the option %s, which is on no list" % n for n in sorted(cmake - listed)]
    out += ["CMake's %s is on the list, and no build asks for it" % n for n in sorted(listed) if not any(n in t for f, t in ours.items() if f.endswith((".cmake", "CMakeLists.txt")))]
    for s in all_["switches"]:
        program, switch = s["name"].split()[:2]
        folder = {"weaveros": "terminal/", "living-session": "session/"}[program]
        if not any('"%s"' % switch in t for f, t in ours.items() if f.startswith(folder)):
            out.append("%s does not know %s" % (program, switch))
    for what in ("environment", "for_tests", "cmake", "switches", "files", "left_out"):
        out += ["%s has no sentence" % e.get("name") for e in all_[what] if not e.get("says", "").endswith(".")]
        out += ["%s is not on the page" % e["name"] for e in all_[what] if e["name"].replace("|", "\\|") not in page]
    return out


def the_list(c):
    code = sources()
    with open(options.PAGE, encoding="utf-8") as f:
        page = f.read()
    tried = sources(checks=True)
    wrong = wrong_in(options.LIST, code, page, tried)
    c.that("every option has its sentence, is read by a program and stands on the page, and so does all else that can be set", not wrong, "; ".join(wrong))
    c.that("the page's tables are as the list has them: `python kit/options.py page` writes them", options.page(page) == page)
    asks = {n for f, t in tried.items() if f.startswith("kit/checks/") for n in re.findall(r'environ\.get\("(WEAVEROS_\w+)"', t)}
    c.that("and the words that checks ask for are listed as theirs", asks <= {e["name"] for e in options.LIST["for_tests"]}, asks)
    made = options.made()
    o = _of(made)
    c.that("the file that is made sets nothing and has nothing wrong in it", not o.troubles and not o.hints and not o.newer() and all(v[1] == options.ITSELF for v in o.values.values()), (o.troubles, o.hints, o.newer()))
    lost = [n for n, x in options.OPTIONS.items() if "\n#%s\n" % options._row_of(n, x["value"]) not in made or x["says"].split(" ")[0] not in made]
    c.that("every option is in it, behind a #, and no row is wider than an editor", not lost and max(map(len, made.split("\n"))) <= 100, (lost, max(made.split("\n"), key=len)))
    all_there = _of(options.made({n: x["value"] for n, x in options.OPTIONS.items()}))
    c.that("and what each is by itself may be written there", not all_there.troubles and all(v[1] == options.FILE for v in all_there.values.values()), all_there.troubles)

    # That it would see what it is for: each of these is broken once.
    def broken(what, says, change, code_=None):
        bad = copy.deepcopy(options.LIST)
        change(bad)
        got = wrong_in(bad, code_ or code, page, tried)
        c.that("red: " + what, any(says in g for g in got), got)
    new = {"name": "new_one", "group": "look", "kind": "yes-no", "value": "no", "counts": "at once", "says": "Whether there is a new one."}
    broken("an option without a sentence", "`letters` has no sentence", lambda b: b["options"][0].update(says=""))
    broken("a new option that no program reads", "`new_one` is read by no program", lambda b: b["options"].append(dict(new)))
    broken("and that is not on the page", "`new_one` is not on the page", lambda b: b["options"].append(dict(new)))
    broken("an option of which the value by itself is not taken", "`letters` may not be", lambda b: b["options"][0].update(value="huge"))
    broken("one that would open a door", "`developer` is about who may do what", lambda b: b["options"].append(dict(new, name="developer")))
    broken("a program that asks for an option that there is not", "kit/x.py asks for the option `nowhere`", lambda b: None, {**code, "kit/x.py": 'options.value("nowhere")'})
    broken("a new word of the environment", "kit/x.py asks the environment for WEAVEROS_NEW", lambda b: None, {**code, "kit/x.py": 'os.environ.get("WEAVEROS_NEW")'})
    broken("a new option of CMake's", "CMake has the option WEAVEROS_NEW", lambda b: None, {**code, "cmake/x.cmake": 'set(WEAVEROS_NEW "" CACHE STRING "what")'})
    c.that("red: a sentence that was changed in the list and not on the page", options.page(page.replace("How large the letters are", "How big the letters are")) != page.replace("How large the letters are", "How big the letters are"))


def _of(words, **how):
    f = os.path.join(own.folder("a-file"), "config.txt")
    with open(f, "wb") as out:
        out.write(words if isinstance(words, bytes) else words.encode("utf-8"))
    return options.Options(f, environment={}, **how)


# ---- the two that read it ----

ROWS = ["letters = 20", "Letters=18  # larger", "LETTERS = +0021", "letters = 200", "letters = -5", "letters = 18.5", "letters = 18px", "letters 20", "letters: 20", "letters", "letters =", "letters = # 18", "= 20", "=",
        "leters = 20", "lettres = 20", "lettersize = 3", "x = 1", "colors = light", "colours = light", 'colors = "Light"', "colors = 'dark' # so", 'colors = "light', 'colors = "light" and more', "colors = lihgt", "colors = l", "colors = contrsat", "colors = mine", "colors = MINE.theme", "colors = mien", "colors = two words", "colors = fr\u00fchling", "colors = Fr\u00fchling", "colors = folder", "colors = notes", "colors = ../themes/mine", "colors = .theme",
        "hotkey = ctrl + alt + t", "hotkey = Alt+Space", "hotkey = Ctrl+Alt+`", "hotkey = Ctrl+", "hotkey = F5", "hotkey = Win+F24", "hotkey = Win+F25", "hotkey = Ctrl+F0", "hotkey = Ctrl+F01", "hotkey = Ctrl+a+b", "hotkey = Shift+Ctrl+9", "hotkey = Ctrl",
        "sound = yes", "sound = On", "sound = 1", "sound = nope", "stays-above = no", "stays above = no", "# letters = 20", "#letters = 16", "##  height = 70", "#height = 400", "# a sentence = with one of these", "[look]", "[sound]",
        "hello there", "k\u00f6nig = 3", "letters = \u00fcber", "sound = \U0001f600", "letters = 20\t", "\tletters = 20", "letters\t=\t20", "letters == 20", "a" * 200, "a" * 200 + " = " + "b" * 200, "opens=bottom#here", "opens = bottom\t#here", "letters = 99999999999999999999",
        "letters = \x01\x1b[2J", "typed_lines = 0", "width = 30", "width = 29"]


GARDEN = os.path.join(REPO, "kit", "checks", "settled", "assets", "options.json")
GARDENS = ["grows_in = 2", "grows_in = 2.50", "Grows-In=.75", "grows_in = +3.", "grows_in = 0.4", "grows_in = -1", "grows_in = 2,5", "grows_in = 1,000.5", "grows_in = ,", "grows_in = 1e3", "grows_in = nan", "grows_in = 1.2.3", "grows_in = .", "grows_in = -", "grows_in = +", "grows_in = 99999999999999999", "grows_in = 600",
           "grows_in = 600.0000001", "grows_in = 0.1234567", "grows_in", "grows_in =", "grows_in = 2 # so", "grows_in = #2", "evening = 16", "evening = 16.5", "evening = 25", "grass = #F80", "grass = 6FAE5B", "grass = #6fae5b# so", "grass = #6fae5b # so", "grass = #abc\t# so", "grass = # abc", "grass = #", "grass = #12345",
           "grass = #1234567", "grass = green", 'grass = "#6FAE5B"', "grass = '#abc", "grass = #abc#abc", "grass = ##abc", "#grass = #6fae5a", "#grass = #000000", "leters = 20", "gras = #fff", "x = 1", "letters = 20", "hedgehog_x = 0", "hedgehog_y = 180.5", "[look]", "# How it looks", "hello there"]


def both(c):
    """WeaverOS's own options, and those of an application, each read by the two."""
    held(c, ROWS, options.Those(), [])
    held(c, GARDENS, options.Those("garden", GARDEN), ["--of", "garden", GARDEN])


def held(c, ROWS, those, of):  # noqa: N803
    folder, rng = own.folder("files"), random.Random(5)
    bodies = [r.encode("utf-8") for r in ROWS] + ["\n".join(ROWS).encode("utf-8"), "\r\n".join(ROWS).encode("utf-8"), b"", b"\n", b"\n\n#", options.made(those=those).encode("utf-8"), b"\xef\xbb\xbfletters = 20\n",
              b"\xff\xfe" + "letters = 20\r\ncolors = light\r\nh\u00f6he = \U0001f600".encode("utf-16-le"), b"\xfe\xff" + "letters = 20\nsound = yes".encode("utf-16-be"), b"\xff\xfel", b"letters = 20\n\xe4\xf6 = 1\n# \xe4\ncolors = light", b"\x00\x00\x00", b"letters\x00 = 20",
              b"sound = \xed\xa0\x80\nletters = \xc0\xaf\ncolors = \xf4\x90\x80\x80\nwidth = 50", b"#" * 3000]
    lines = [r.encode("utf-8") for r in ROWS] + options.made(those=those).encode("utf-8").split(b"\n")
    for _ in range(300):
        some = [rng.choice(lines) for _ in range(rng.randint(1, 12))]
        for _ in range(rng.randint(0, 3)):  # as a hand slips
            i = rng.randrange(len(some))
            at = rng.randint(0, len(some[i]))
            some[i] = some[i][:at] + rng.choice([b"", b" ", b"#", b"=", b"\"", b"'", b"x", b"\xc3\xa9", b"\xff", b":"]) + some[i][at + rng.randint(0, 2):]
        bodies.append(rng.choice([b"\n", b"\r\n"]).join(some))
    themes = os.path.join(folder, "themes")
    os.makedirs(os.path.join(themes, "folder.theme"), exist_ok=True)
    for name in ("mine.theme", "Two words.theme", "Fr\u00fchling.THEME", "dark.theme", "notes.txt", ".theme"):
        with open(os.path.join(themes, name), "w", encoding="utf-8") as f:
            f.write("accent: #123456\n")
    files = []
    for i, body in enumerate(bodies):
        files.append(os.path.join(folder, "%d.txt" % i))
        with open(files[-1], "wb") as f:
            f.write(body)
    files.append(os.path.join(folder, "none.txt"))
    files.append(folder)  # a folder in its place
    program = next(p for p in (os.path.join(REPO, "build", "core", "options", *at, "say-options" + (".exe" if WINDOWS else "")) for at in (("Release",), ())) if os.path.isfile(p))
    for switches, word in (([], {}), *(() if of else [(["letters=30", "sound=yes", "colors=purple", "nothing", "letters=x", "leters=2"], {"WEAVEROS_SET_WIDTH": "60", "WEAVEROS_SET_COLORS": "bright", "WEAVEROS_SET_HOTKEY": "alt+f4"})])):
        env = {**{k: v for k, v in os.environ.items() if not k.startswith("WEAVEROS_SET_")}, **word}
        shows = ["letters", "Colors", "how it looks", "place", "nothing", "leters", "opne", "letters = 20", "sound", "grass", "grows-in", "how it grows"]
        args = of + [w for s in switches for w in ("--set", s)] + [w for s in shows for w in ("--show", s)]
        said = []
        for at in range(0, len(files), 100):  # a command line has an end
            said += subprocess.run([program, *args, *files[at:at + 100]], capture_output=True, env=env, check=True).stdout.decode("utf-8", "replace").replace("\r\n", "\n").split("\x01== ")[1:]
        other = []
        for f, cpp in zip(files, said):
            o = options.Options(f, switches, word, those)
            py = "\n".join([f] + ["%s\t%s\t%d\t%d" % (n, *v) for n, v in o.values.items()] + ["trouble " + o.sentence(t) for t in o.troubles] + ["hint " + o.sentence(t) for t in o.hints] +
                           ["newer " + n for n in o.newer()] + [o.shown(s) for s in [""] + shows] + [o.made_anew()]) + "\n"
            if py != cpp:
                a, b = py.split("\n"), cpp.split("\n")
                other.append("%s: %r" % (os.path.basename(f), next(((x, y) for x, y in zip(a, b) if x != y), (len(a), len(b)))))
        c.that("C++ and Python make the same of %d files%s%s" % (len(files), " of the garden's" if of else "", ", with switches and the environment before them" if switches else ""), len(said) == len(files) and not other, (len(other), other[:3]))
    fine = all("Traceback" not in t and t for t in said)
    c.that("whatever stands in them, something counts", fine and len(said) == len(files))
    if of:
        return
    big = os.path.join(folder, "big.txt")
    with open(big, "wb") as f:
        f.write(b"letters = 20\n" * 100000)
    words = subprocess.run([program, big], capture_output=True).stdout.decode("utf-8")
    c.that("one that is far too large is not read, and that is said by both", "it is larger than 1 MB" in words and "larger than 1 MB" in options.Options(big, environment={}).shown(), words[:300])


# ---- the session ----

def session(c):
    import trial
    by_itself, port = options.OPTIONS["sound"]["value"] == "yes", own.port()  # the first is one word there, and no other place knows it
    for row, sounds in (("sound = yes", True), ("sound = no", False), ("#sound = %s" % ("no" if by_itself else "yes"), by_itself), ("sound = perhaps", by_itself), (None, False)):
        data = own.folder("data")
        if row:
            with open(os.path.join(data, "config.txt"), "w", encoding="utf-8") as f:
                f.write(row + "\n")
        s = trial.Trial("options", home=os.path.join(data, "session"), port=port)
        try:
            c.that("a session starts beside %s" % ("`%s`" % row if row else "no file, as a check's does"), s.start(), s.last_words())
            c.that("and plays sounds" if sounds else "and plays none", ("with the pieces' sounds" in s.read("session.log")) == sounds, s.read("session.log"))
        finally:
            s.stop()
    data = own.folder("data")
    with open(os.path.join(data, "config.txt"), "w", encoding="utf-8") as f:
        f.write("sound = yes\n")
    s = trial.Trial("options", home=os.path.join(data, "tried"))
    try:
        s.start()
        c.that("one that is tried out in a home of its own takes nothing of the person's", "at home in" in s.read("session.log") and "sounds" not in s.read("session.log"), s.read("session.log"))
    finally:
        s.stop()


# ---- the terminal ----

def terminal(c):
    import terminal as t_
    plus, zero = (46, 39) if WINDOWS else ("equal", "0")
    key = own.hotkey()
    p = t_.Part("options", up=False)
    p.write("settings.json", json.dumps({"name": "joshua", "prose_to": "vision", "hotkey": key, "of the person's own": [1, 2]}))
    p.write("history.txt", "".join("line %d\n" % i for i in range(60)))
    file, notes = os.path.join(p.data, "config.txt"), os.path.join(p.data, "terminal", "settings.json")
    text = lambda f: open(f, encoding="utf-8", newline="").read()  # noqa: E731, SIM115
    t = p.t

    def save(*rows, base=None):
        """As an editor does it: the person's file, written over."""
        with open(file, "w", encoding="utf-8", newline="\r\n") as f:
            f.write("\n".join(rows) + "\n" + (base or ""))

    def where():
        """(left, top, wide, tall), in hundredths of the screen that it is on."""
        if not WINDOWS:
            at, (wide, tall) = t.window()[3], getattr(t.d, "size", (1280, 900))
            return tuple(round(n * 100 / of) for n, of in zip(at, (wide, tall, wide, tall)))
        import ctypes
        from ctypes import wintypes
        u = ctypes.WinDLL("user32")

        def ask():
            r, m = wintypes.RECT(), (ctypes.c_long * 10)()
            m[0] = 40
            w = t.window()[0]
            u.GetWindowRect(wintypes.HWND(w), ctypes.byref(r))
            u.MonitorFromWindow.restype = ctypes.c_void_p
            u.GetMonitorInfoW(ctypes.c_void_p(u.MonitorFromWindow(wintypes.HWND(w), 2)), m)
            left, top, wide, tall = m[5], m[6], m[7] - m[5], m[8] - m[6]
            return round((r.left - left) * 100 / wide), round((r.top - top) * 100 / tall), round((r.right - r.left) * 100 / wide), round((r.bottom - r.top) * 100 / tall)
        return p.desktop.there.submit(ask).result()

    def above():
        """Whether it stays in front of other windows; None where that is the desktop's to know."""
        if not WINDOWS:
            return None
        import ctypes
        from ctypes import wintypes
        u = ctypes.WinDLL("user32")
        return p.desktop.there.submit(lambda: bool(u.GetWindowLongW(wintypes.HWND(t.window()[0]), -20) & 8)).result()
    def taken(keys):
        """Whether some program has this hotkey now: Windows gives each to one alone."""
        import ctypes
        u, held = ctypes.WinDLL("user32"), keys.split("+")
        with_ = sum({"Alt": 1, "Ctrl": 2, "Shift": 4, "Win": 8}[h] for h in held[:-1])
        code = 0x6F + int(held[-1][1:]) if held[-1][0] == "F" else ord(held[-1])

        def ask():
            got = u.RegisterHotKey(None, 99, with_, code)
            if got:
                u.UnregisterHotKey(None, 99)
            return not got
        return p.desktop.there.submit(ask).result()
    try:
        t.start()
        p.that("the terminal comes up with no session there", t.until(lambda: "session" in t.shows().get("standing", "")), t.shows())
        p.that("the person's file is made, with every option in it", os.path.isfile(file) and all("%s =" % n in text(file) for n in options.OPTIONS) and ("\r\n" in text(file)) == WINDOWS, text(file)[:400])
        p.that("the hotkey that was in settings.json is set in it, and nothing else is", {n: v[0] for n, v in options.Options(file, environment={}).values.items() if v[1] == options.FILE} == {"hotkey": options.keys_in(key)}, text(file)[:3000])
        now = json.loads(text(notes))
        p.that("it stands there no more, and all else of that file does", now == {"name": "joshua", "prose_to": "vision", "of the person's own": [1, 2]}, now)
        p.that("and the file as it was is kept", json.loads(text(os.path.join(p.data, "terminal", "settings.before-config.json"))).get("hotkey") == key)
        p.that("it comes up across the top, 40 hundredths high, above all others", where() == (0, 0, 100, 40) and above() is not False, (where(), above()))

        made = text(file)
        t.enter("config", "What you can set")
        p.that("`config` lists them, with where a value comes from", t.until(lambda: "letters = 16" in t.said() and "your file, row" in t.said() and "Wrong" not in t.said()), t.said())
        t.enter("config letters", "How large the letters are")
        p.that("`config letters` says all about one", "From 10 to 40. Counts at once." in t.said() and "WEAVEROS_SET_LETTERS" in t.said(), t.said()[-900:])
        t.key(plus, t_.apart.CTRL), t.key(plus, t_.apart.CTRL)
        p.that("Ctrl and + makes the letters larger for now, and it is said how they stay so", t.until(lambda: t.shows().get("letters") == 18 and "`letters = 18` in your file keeps them so" in t.said()), t.shows().get("letters"))
        t.key(zero, t_.apart.CTRL)
        p.that("and Ctrl+0 puts them back", t.until(lambda: t.shows().get("letters") == 16) and text(file) == made, t.shows().get("letters"))
        t.type("config le")
        t.key(t_.apart.TAB)
        p.that("Tab completes an option's name", t.until(lambda: t.shows().get("line", "").strip() == "config letters"), t.shows().get("line"))
        t.clear()
        t.enter("config leters", "`letters` perhaps?")
        p.that("a name that there is not is met with the one that was meant", "There is no option `leters`. `letters` perhaps?" in t.said(), t.said()[-300:])
        t.enter("config letters = 20", "No program writes into your file")
        p.that("one who types a value there is told where it goes, and the file stays as it is", text(file) == made and "with no # in front of it" in t.said())
        t.enter("config open", "Your file is open")
        p.that("`config open` says where it is", file.lower() in t.said().lower(), t.said()[-400:])
        p.that("and the terminal goes out of the editor's way, until it is called", t.until(lambda: not t.shown()))
        t.hotkey() if WINDOWS else t.again("--show")
        t.until(t.shown)

        keep = "hotkey = " + key
        save(keep, "letters = 24", "colors = light", "opens = bottom", "height = 50", "width = 60", "stays_above = no", "screen = main")
        p.that("what is saved counts at once: the letters", t.until(lambda: t.shows().get("letters") == 24), t.shows())
        p.that("the colours", t.shows().get("colors", "").split(" on ")[1:] and int(t.shows()["colors"].split(" on ")[1]) > 80, t.shows().get("colors"))
        p.that("where it is, and how large", t.until(lambda: where() == (20, 50, 60, 50)), where())
        p.that("and that it goes behind others", t.until(lambda: not above()))
        p.that("and each is said", all(w in t.said() for w in ("config letters = 24", "config opens = bottom", "config stays_above = no")) or all(w in t.said() for w in ("letters = 24", "opens = bottom", "stays_above = no")), t.said()[-600:])
        other = "sound = " + ("no" if options.OPTIONS["sound"]["value"] == "yes" else "yes")
        save(keep, "letters = 200", "leters = 20", "colors = lihgt", "#height = 70", other)
        p.that("what is wrong is said with its row, and what counts meanwhile", t.until(lambda: "config.txt, row 2: `letters = 200`: it goes from 10 to 40. 16 counts meanwhile." in t.said() and "row 3: there is no option `leters`. `letters` perhaps?" in t.said()
                                                                                       and "row 4: `colors = lihgt`" in t.said()), t.said()[-900:])
        p.that("a value behind a # is pointed out", t.until(lambda: "row 5: `height = 70` stands behind a #" in t.said()), t.said()[-400:])
        p.that("and what is wrong is as by itself", t.until(lambda: t.shows().get("letters") == 16 and where() == (0, 0, 100, 40)), (t.shows().get("letters"), where()))
        p.that("one that counts later says when", other + ". It counts after `restart`" in t.said(), t.said()[-900:])
        for at, wants in (("left", (0, 0, 50, 100)), ("right", (50, 0, 50, 100)), ("middle", (25, 0, 50, 100)), ("top", (25, 0, 50, 100))):
            save(keep, "opens = " + at, "height = 100", "width = 50")
            p.that("it comes up at the " + at, t.until(lambda: where() == wants), where())  # noqa: B023

        if WINDOWS:
            other = "Ctrl+Alt+Shift+Win+9"
            p.that("the hotkey is the terminal's, and another one is not", taken(key) and not taken(other), (key, taken(key), taken(other)))
            save("hotkey = win + shift + alt + ctrl + 9")
            p.that("one that is saved is asked for at once, and the one before let go", t.until(lambda: taken(other) and not taken(key)), (key, taken(key), taken(other), t.said()[-300:]))
        t.end()

        # ---- and without a hotkey in it, for which the usual one would be asked: that is somebody's who works here ----
        t.env["WEAVEROS_SET_HOTKEY"] = key
        save("letters = 20")
        t.start()
        save("letters = 20", "hotkey = Ctrl+Nonsense")
        p.that("a hotkey that is none is said", t.until(lambda: "`hotkey = Ctrl+Nonsense`: it wants Ctrl, Alt, Shift or Win" in t.said()), t.said()[-500:])
        os.remove(file)
        p.that("a file that is taken away sets nothing any more, and nothing falls over for it", t.until(lambda: t.shows().get("letters") == 16 and "letters = 16" in t.said()), t.said()[-600:])
        save("letters = 18", "of_a_later_one = 3")
        t.until(lambda: t.shows().get("letters") == 18)
        t.enter("config", "Not in your file yet")
        t.enter("config renew", "made anew")
        again = options.Options(file, environment={})
        p.that("`config renew` has every option in it, and what was set", not again.newer() and again.values["letters"][0] == "18" and "# of_a_later_one = 3" in text(file), again.shown())
        p.that("and the one before is beside it", any(n.startswith("config.before-") and "of_a_later_one" in text(os.path.join(p.data, n)) for n in os.listdir(p.data)), os.listdir(p.data))
        t.end()

        # ---- as it opens again ----
        p.s.write("session.args", "--headless\n")  # what a keeper starts is on the desktop of whoever is logged on
        save(keep, "typed_lines = 5", "letters = 22")
        no = t.env.pop("WEAVEROS_SET_START_SESSION")
        t.more = ["--set", "letters=30"]
        t.env["WEAVEROS_SET_COLORS"] = "contrast"
        t.start()
        p.that("a switch goes before the file, and a word of the environment does", t.until(lambda: t.shows().get("letters") == 30 and t.shows().get("colors") == "100 on 0"), t.shows())
        t.enter("config", "What you can set")
        p.that("and `config` says so", t.until(lambda: "a switch" in t.said() and "the environment" in t.said()), t.said()[-2500:])
        p.that("the lines that were typed are cut to those that are kept", len(text(os.path.join(p.data, "terminal", "history.txt")).splitlines()) in (5, 6), text(os.path.join(p.data, "terminal", "history.txt")))
        p.that("the terminal starts the session by itself, or says why not", t.until(lambda: "the session is up" in t.said() or t.let_in(), 40), t.said()[-1200:])
        t.enter("stop", "stop", 5)
        t.until(lambda: not os.path.exists(os.path.join(p.home, "door.json")) or "done" in t.said()[-200:], 30)
        t.end()
        save(keep, "typed_lines = 0", "start_session = no")
        t.more = []
        t.start()
        t.enter("config sound", "Whether you hear")
        p.that("with `start_session = no` it waits for `start`", "began" not in t.said() and not t.let_in(), (t.shows().get("standing"), t.said()))
        t.env["WEAVEROS_SET_START_SESSION"] = no
        p.that("with 0 none is written down, and what was there is gone", not os.path.exists(os.path.join(p.data, "terminal", "history.txt")))
    finally:
        p.end()
    c.held, c.failed = p.held, p.failed


def main():
    c = Check()
    for name, part in (("list", the_list), ("both", both), ("session", session), ("terminal", terminal)):
        if sys.argv[1:] == [name]:
            part(c)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
