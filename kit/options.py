"""options: what the person set in their `config.txt`, one row for each option, and what counts where they said nothing.

    import options
    options.value("letters")                    # 16, as long as nobody says anything else
    options.value("letters", switch=args.big)   # a switch of your own program goes first; None: it was not given

`options.json` beside this has every option with its sentence; core/options is the same as this for what is C++, and
kit/checks/options.py holds the two against each other. What counts is a switch, then `WEAVEROS_SET_<NAME>` in the
environment, then the file, then what the option is by itself. No program writes into the file once it is there. Nothing
that decides who may do what is an option: docs/options.md says which were left out for that.

    python kit/options.py [show [<name>]]       what is set, what could be, and what is wrong
    python kit/options.py open | renew          the file, made when it is not there; made anew, with what is set in it
    python kit/options.py page                  the tables of docs/options.md, after options.json was changed

Exit codes: 0 done, 1 something in the file is wrong, 2 the command line.
"""
import json
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import where  # noqa: E402
from system import WINDOWS  # noqa: E402

with open(os.path.join(HERE, "options.json"), encoding="utf-8") as _f:
    LIST = json.load(_f)
OPTIONS = {o["name"]: o for o in LIST["options"]}


class Those:
    """The options of an application, from its own `options.json`, in the same form; `Those()` are WeaverOS's own."""

    def __init__(self, of="", file=""):
        self.of, list_ = of, LIST
        if file:
            with open(file, encoding="utf-8") as f:
                list_ = json.load(f)
        self.groups = list(list_.get("groups", []))
        ids = {g["id"] for g in self.groups}
        self.options = {}
        for o in list_["options"]:
            is_ = o["value"]
            words = ("yes" if is_ else "no") if isinstance(is_, bool) else _plain(is_) if isinstance(is_, (int, float)) else is_
            self.options[o["name"]] = dict({"says": "", "counts": "at once"}, **dict(o, value=words, group=o["group"] if o.get("group") in ids else "others"))
        if any(o["group"] == "others" for o in self.options.values()):
            self.groups.append({"id": "others", "title": "And besides" if self.groups else "How it is meant to be"})
        self.title, self.word = of or "WeaverOS", "config " + of if of else "config"


def _plain(n):
    out = ("%.6f" % n).rstrip("0").rstrip(".")
    return "0" if out == "-0" else out


ITSELF, FILE, ENVIRONMENT, SWITCH = range(4)
_BLANK = " \t\r"


def path():
    return os.path.join(where.DATA, "config.txt")


# ---- small things, each as core/options/options.cpp has it ----

def _small(s):
    return re.sub("[A-Z]", lambda m: m[0].lower(), s)


def _name_in(typed):
    return _small(typed.strip(_BLANK)).replace("-", "_")


def _quoted(s):
    out = "".join("?" if ord(c) < 0x20 or ord(c) == 0x7F else c for c in s[:60])
    return "`%s%s`" % (out, "..." if len(s) > 60 else "")


def _apart(a, b):
    """How many letters are other, added, left out or in each other's place between two words."""
    a, b = a.encode("utf-8"), b.encode("utf-8")
    if len(a) > 40:
        return len(a)
    far = [[0] * (len(b) + 1) for _ in range(len(a) + 1)]
    for i in range(len(a) + 1):
        for j in range(len(b) + 1):
            far[i][j] = j if i == 0 else i if j == 0 else min(far[i - 1][j] + 1, far[i][j - 1] + 1, far[i - 1][j - 1] + (a[i - 1] != b[j - 1]))
            if i > 1 and j > 1 and a[i - 1] == b[j - 2] and a[i - 2] == b[j - 1]:
                far[i][j] = min(far[i][j], far[i - 2][j - 2] + 1)
    return far[len(a)][len(b)]


def _nearest(said, among):
    size = len(said.encode("utf-8"))
    best, least = "", max(1, size // 3) + 1
    for each in among:
        far = 1 if size >= 3 and each.startswith(said) else _apart(said, each)
        if far < least:
            best, least = each, far
    return best


def _perhaps(near, word="config"):
    return ". `%s` lists them" % word if not near else ". `%s` perhaps?" % near


_KEYS = {"ctrl": "Ctrl", "control": "Ctrl", "alt": "Alt", "shift": "Shift", "win": "Win", "windows": "Win"}


def keys_in(said):
    """"Ctrl+Alt+T" however it was typed, or nothing when it is no hotkey."""
    held, key = set(), ""
    for each in said.split("+"):
        part = _small(each.strip(_BLANK))
        if part in _KEYS:
            held.add(_KEYS[part])
            continue
        now = "Space" if part == "space" else "backtick" if part in ("backtick", "`") else part.upper() if re.fullmatch("[a-z0-9]|f([1-9]|1[0-9]|2[0-4])", part) else ""
        if not now or key:
            return ""
        key = now
    return "+".join([k for k in ("Ctrl", "Alt", "Shift", "Win") if k in held] + [key]) if key and held else ""


def themes(o, folder):
    """The themes that there are: those that come with WeaverOS, and the person's own, each a file in that folder (terminal/themes.hpp)."""
    own = []
    try:
        with os.scandir(folder) as all_:
            own = [e.name[:-6] for e in all_ if _small(e.name).endswith(".theme") and len(e.name) > 6 and e.is_file(follow_symlinks=False)]
    except OSError:
        pass
    return o["one_of"] + sorted((n for n in own if not any(ord(c) < 32 or 0xD800 <= ord(c) < 0xE000 for c in n) and _small(n) not in o["one_of"]), key=lambda n: n.encode("utf-8", "replace"))


def _fits(o, said, folder=""):
    """(the value, "") or (None, what is wrong with it). `folder`: where the person's themes are."""
    kind = o["kind"]
    if kind == "words":
        return (None, "it is longer than 1000 letters") if len(said) > 1000 else (said, "")
    if not said and kind != "folder":
        return None, "nothing stands after the ="
    if kind == "yes-no":
        s = _small(said)
        return ("yes", "") if s in ("yes", "on", "true", "1") else ("no", "") if s in ("no", "off", "false", "0") else (None, "it wants yes or no")
    if kind == "whole":
        if not re.fullmatch("[+-]?[0-9]+", said):
            return None, "it wants a whole number from %d to %d" % (o["least"], o["most"])
        n = int(said) if len(said) < 17 else o["most"] + 1
        return (str(n), "") if o["least"] <= n <= o["most"] else (None, "it goes from %d to %d" % (o["least"], o["most"]))
    if kind == "number":
        ends = (_plain(o["least"]), _plain(o["most"]))
        if "." not in said and "," in said.lstrip("+-") and said:
            return None, "it wants a number from %s to %s, with a point in it and no comma" % ends
        digits = said[1:] if said[0] in "+-" else said
        if len(digits) > 15 or not re.fullmatch(r"[0-9]+\.?[0-9]*|\.[0-9]+", digits):
            return None, "it wants a number from %s to %s" % ends
        n = float(digits) * (-1 if said[0] == "-" else 1)
        return (_plain(n), "") if o["least"] <= n <= o["most"] else (None, "it goes from %s to %s" % ends)
    if kind == "colour":
        s = _small(said).removeprefix("#")
        s = "".join(c * 2 for c in s) if len(s) == 3 else s
        return ("#" + s, "") if re.fullmatch("[0-9a-f]{6}", s) else (None, "it wants a colour, as #f2b84b: two digits each for red, green and blue")
    if kind in ("choice", "theme"):
        all_ = themes(o, folder) if kind == "theme" else o["one_of"]
        name = said[:-6] if kind == "theme" and _small(said).endswith(".theme") else said
        for each in [n for n in all_ if n == name] + [n for n in all_ if _small(n) == _small(name)]:
            return each, ""
        near = _nearest(_small(said), [_small(n) for n in all_])
        near = next((n for n in all_ if _small(n) == near), "")
        return None, "it is one of " + ", ".join(all_) + (". `%s` perhaps?" % near if near else "")
    if kind == "keys":
        keys = keys_in(said)
        return (keys, "") if keys else (None, "it wants Ctrl, Alt, Shift or Win, and one key: a letter, a digit, F1 to F24, Space or backtick")
    if not said:
        return "", ""
    return (None, "it wants the whole path of a folder") if not os.path.isabs(said) else (said, "") if os.path.isdir(said) else (None, "there is no such folder")


def _wrong_value(name, said, why, counts):
    return "%s: %s%s%s counts meanwhile" % (_quoted(name + " = " + said), why, " " if why.endswith("?") else ". ", counts or "What it is by itself")


def _value_in(after):
    """What stands after the =, without its quotes and a remark behind it; and whether its quote is closed."""
    s = after.strip(_BLANK)
    if s[:1] in ('"', "'"):
        end = s.find(s[0], 1)
        if end < 0:
            return s, False
        rest = s[end + 1:].strip(_BLANK)
        return (s[1:end] if not rest or rest[0] == "#" else s), True
    # "#f2b84b" is a colour; "# as before" is a remark.
    colour = re.match(r"#(?:[0-9a-fA-F]{3}|[0-9a-fA-F]{6})(?=[ \t]|$)", s)
    front = colour[0] if colour else ""
    return (front + re.split(r"(?:^|(?<=[ \t]))#" if not front else r"(?<=[ \t])#", s[len(front):], maxsplit=1)[0]).strip(_BLANK), True


def _written(value):
    plain = value == value.strip(_BLANK) and ("#" not in value or re.fullmatch("#[0-9a-f]{6}", value) is not None) and value[:1] not in ('"', "'")
    return value if not value or plain else '"%s"' % value if '"' not in value else "'%s'" % value


def _row_of(name, value):
    return ("%s = %s" % (name, _written(value))).strip(_BLANK)


def about(o):
    """What may stand there, and when it counts: "From 10 to 40. Counts at once."""
    kind, on = o["kind"], o.get("on")
    from_to = "From %s to %s. " % (o.get("least"), o.get("most"))
    out = {"whole": from_to, "number": from_to, "colour": "A colour, as #f2b84b. ", "yes-no": "yes or no. ", "folder": "The whole path of a folder. "}.get(kind, "")
    if kind == "choice":
        out = ", ".join(o["one_of"][:-1]) + " or " + o["one_of"][-1] + ". "
    if kind == "theme":
        out = ", ".join(o["one_of"]) + ", or one of yours. "
    return out + "Counts " + o["counts"] + "." + ({"windows": " On Windows alone.", "linux": " On Linux alone."}[on] if on else "")


def _broken(words, before, wide=96):
    rows = [""]
    for each in words.split(" "):
        if rows[-1] and len(rows[-1]) + 1 + len(each) > wide:
            rows.append("")
        rows[-1] += (" " if rows[-1] else "") + each
    return "".join(before + r + "\n" for r in rows)


def _text(data):
    """The rows of a file, as text; None for one with letters that cannot be read."""
    if data[:3] == b"\xef\xbb\xbf":
        data = data[3:]
    elif data[:2] in (b"\xff\xfe", b"\xfe\xff"):  # as Windows' editor once saved, when it said "Unicode"
        body = data[2:2 + (len(data) - 2) // 2 * 2]
        data = body.decode("utf-16-le" if data[:1] == b"\xff" else "utf-16-be", "replace").encode("utf-8")
    for row in data.split(b"\n")[:None if data and not data.endswith(b"\n") else -1]:
        row = row.strip(_BLANK.encode())
        try:
            yield row, row.decode("utf-8")
        except UnicodeDecodeError:
            yield row, None


# ---- the file, and what counts ----

class Options:
    """What a file says, and what goes before it."""

    def __init__(self, file=None, switches=(), environment=None, those=None):
        """`those`: an application's (Those). Nothing in the environment and no switch goes before its file."""
        self.those = those or Those()
        environment = {} if self.those.of else os.environ if environment is None else environment
        self.file = path() if file is None else file
        self.there = bool(self.file) and os.path.exists(self.file)
        self.values = {n: (o["value"], ITSELF, 0) for n, o in self.those.options.items()}
        self.troubles, self.hints = [], []  # (row, words); row 0: it is about no row
        self._in_file, self._behind, self.not_understood = set(), {}, []
        self.shows_all = False  # it has rows of a list that shows all of them, behind a #
        if self.there:
            self._read()
        self.in_file = dict(self.values)  # what the file says, also where something else goes before it
        for name in self.those.options:
            word = "WEAVEROS_SET_" + name.upper()
            if environment.get(word):
                self._set(name, environment[word], ENVIRONMENT, word + " in the environment")
        for each in switches:
            name, eq, said = each.partition("=")
            name = _name_in(name)
            if not eq:
                self.troubles.append((0, "--set %s: it wants `--set name=value`" % each))
            elif name not in self.those.options:
                self.troubles.append((0, "--set %s: there is no option `%s`%s" % (each, name, _perhaps(_nearest(name, self.those.options)))))
            else:
                self._set(name, said, SWITCH, "--set " + each)

    def _themes(self):
        return os.path.join(os.path.dirname(self.file), "themes") if self.file else ""

    def _set(self, name, said, source, by):
        value, wrong = _fits(self.those.options[name], said.strip(_BLANK), self._themes())
        if value is not None:
            self.values[name] = (value, source, 0)
        else:
            self.troubles.append((0, by + ": " + _wrong_value(name, said, wrong, self.values[name][0])))

    def _read(self):
        try:
            if os.path.getsize(self.file) > 1024 * 1024 and os.path.isfile(self.file):
                return self.troubles.append((0, "it is larger than 1 MB, which no file of options is, so nothing in it counts"))
            with open(self.file, "rb") as f:
                data = f.read()
        except OSError:
            return self.troubles.append((0, "it cannot be read, so nothing in it counts"))
        for n, (raw, words) in enumerate(_text(data), 1):
            self._row(n, raw, words)
        for name, o in self.those.options.items():
            if name in self._behind and self.values[name][1] == ITSELF:
                self.hints.append(self._behind[name])
            on = o.get("on")
            if self.values[name][1] == FILE and on and on != ("windows" if WINDOWS else "linux"):
                self.hints.append((self.values[name][2], "`%s` does nothing on this system: it is %s alone" % (name, "Windows'" if on == "windows" else "Linux'")))
        self.hints.sort(key=lambda h: h[0])

    def _row(self, n, raw, words):
        if not raw or raw[:1] == b"[":
            return None

        def wrong(why):
            self.troubles.append((n, why))
            self.not_understood.append(words if words is not None else raw.decode("utf-8", "replace"))
        off = raw[:1] == b"#"
        if words is None:
            return None if off else wrong("there are letters in it that cannot be read. Save the file as UTF-8")
        s = words.lstrip("# \t").strip(_BLANK) if off else words
        left, eq, right = s.partition("=")
        name = _name_in(left if eq else re.split("[ \t:]", s, maxsplit=1)[0])
        o = self.those.options.get(name)
        if off:  # most of these are sentences
            if o and eq:
                self._in_file.add(name)
                self.shows_all = True
                value, closed = _value_in(right)
                fits = _fits(o, value, self._themes())[0]
                if closed and (value if fits is None else fits) != o["value"]:
                    self._behind[name] = (n, _quoted(name + " = " + value) + " stands behind a #, so it does nothing. Take the # away if you mean it")
            return None
        if not eq:
            if not o:
                return wrong(_quoted(s) + " is no option: one is written as `name = value`, and a row of words begins with a #")
            self._in_file.add(name)
            value = re.sub("^[ \t:]+", "", s[len(re.split("[ \t:]", s, maxsplit=1)[0]):]).strip(_BLANK)
            return wrong("there is no = in it: %s perhaps? %s counts meanwhile" % (_quoted(name + " = " + (value or o["value"])), self.values[name][0]))
        if not o:
            return wrong("there is no option " + _quoted(name) + _perhaps(_nearest(name, self.those.options), self.those.word))
        self._in_file.add(name)
        value, closed = _value_in(right)
        fits, why = _fits(o, value, self._themes()) if closed else (None, "the quote at its beginning has none at its end")
        if fits is None:
            return wrong(_wrong_value(name, value, why, self.values[name][0]))
        if self.values[name][1] == FILE:
            self.hints.append((n, "`%s` stands in row %d too: this one counts, as it is the later" % (name, self.values[name][2])))
        self.values[name] = (fits, FILE, n)
        return None

    def value(self, name):
        """As Python has it: True or False, a whole number, or words."""
        said, kind = self.values[name][0], self.those.options[name]["kind"]
        return said == "yes" if kind == "yes-no" else int(said) if kind == "whole" else float(said) if kind == "number" else said

    def sentence(self, said):
        row, words = said
        end = "" if words.endswith("?") else "."
        return "%s, row %d: %s%s" % (os.path.basename(self.file), row, words, end) if row else ("%s: " % self.file if words.startswith("it ") else "") + words + end

    def newer(self):
        """The options that are not in the file, not even behind a #: they came after it was made."""
        if self.those.of and not self.shows_all:
            return []  # an application's may have what was set alone
        return [n for n in self.those.options if self.there and n not in self._in_file]

    def _source(self, name):
        _, source, row = self.values[name]
        return ("", "your file, row %d" % row, "the environment", "a switch")[source]

    def shown(self, what=""):
        """All of it, or a group, or all about one."""
        wanted, group = _name_in(what), ""
        those, word = self.those, self.those.word
        if wanted:
            if "=" in what and those.of:
                return "`live %s` changes it while it runs. Or `%s open` opens your file: write %s there, with no # in front of it, and save." % (those.of, word, _quoted(what.strip(_BLANK)))
            if "=" in what:
                return "No program writes into your file. `%s open` opens it: write %s there, with no # in front of it, and save." % (word, _quoted(what.strip(_BLANK)))
            if wanted in those.options:
                o, said, source = those.options[wanted], self.values[wanted][0], self._source(wanted)
                return (_row_of(wanted, said) + (", by %s. By itself it is %s.\n" % (source, o["value"] or "nothing") if source else ", as it is by itself.\n") + _broken(o["says"], "  ") + "  " + about(o) +
                        "\n  It is set in your file, %s, by a row such as `%s`." % (self.file, _row_of(wanted, o["value"] or "...")) +
                        ("" if those.of else "\n  WEAVEROS_SET_%s in the environment goes before the file, and `weaveros --set %s=...` before both." % (wanted.upper(), wanted)))
            for g in those.groups:
                if wanted in (g["id"], _name_in(g["title"])):
                    group = g["id"]
            if not group:
                near = _nearest(wanted, [*those.options, "open"] + ([] if those.of else ["renew"]))
                near = word + " " + near if near in ("open", "renew") else near
                return "There is no option %s.%s" % (_quoted(what.strip(_BLANK)), " `%s` perhaps?" % near if near else " `%s` lists them." % word)
        out = ("What you can set in " + those.title + ". Your file is " + self.file +
               ("; `%s open` opens it, and `%s %s` says more of one." % (word, word, next(iter(those.options), "...")) if self.there else ", which is not there yet: `%s open` makes it." % word) + "\n")
        for g in those.groups:
            if group in ("", g["id"]):
                out += "\n" + g["title"] + "\n"
                for n, o in those.options.items():
                    if o["group"] == g["id"]:
                        out += "  %-30s %-20s %s\n" % (_row_of(n, self.values[n][0]), self._source(n), re.split(r"(?<=\.) ", o["says"], maxsplit=1)[0])
        for title, said in (("Wrong", self.troubles), ("Perhaps not meant so", self.hints)):
            if said:
                out += "\n" + title + ":\n" + "".join("  " + self.sentence(each) + "\n" for each in said)
        if self.newer():
            out += "\nNot in your file yet, as they are newer than it: " + ", ".join(self.newer()) + ". `" + word + " renew` makes it anew with everything that you set in it, and keeps the old one beside it.\n"
        return out[:-1]

    def made_anew(self):
        """The file with all that this one sets, for one that was made before there were some of the options."""
        return made({n: v for n, (v, _, row) in self.in_file.items() if row}, self.not_understood, self.those)


def made(said=None, not_understood=(), those=None):
    """The file as it is made: every option with its sentence, behind a #, but for those in `said`."""
    those = those or Those()
    out = ("# What you can set in " + those.title + ".\n#\n"
           "# A row with a # in front of it does nothing: it shows what counts as long as you say nothing else.\n"
           "# To set something, take the # in front of its row away, write your own value after the =, and save.\n"
           "# When a row is wrong, WeaverOS tells you which, and goes on as if it were not there.\n#\n"
           "# `%s` in the terminal says what counts now, and `%s open` opens this file.\n" % (those.word, those.word))
    for g in those.groups:
        out += "\n\n# ======== %s ========\n" % g["title"]
        for n, o in those.options.items():
            if o["group"] == g["id"]:
                out += "\n" + _broken(o["says"], "# ") + "# " + about(o) + "\n" + (_row_of(n, said[n]) if said and n in said else "#" + _row_of(n, o["value"])) + "\n"
    if not_understood:
        out += "\n\n# ======== From your file before, and not understood ========\n\n" + "".join("# %s\n" % each for each in not_understood)
    return out


def write(text, file):
    """Whole or not at all, with the ends of lines that the system's own editor makes."""
    os.makedirs(os.path.dirname(file), exist_ok=True)
    with open(file + ".next", "w", encoding="utf-8", newline="\r\n" if WINDOWS else "\n") as f:
        f.write(text)
    os.replace(file + ".next", file)


# ---- for a program ----

_read = None


def read(again=False):
    """The person's options, read once for each program."""
    global _read
    if _read is None or again:
        _read = Options()
    return _read


def value(name, switch=None):
    """What counts for this option: the program's own switch when it was given, and what the person set otherwise."""
    if name not in OPTIONS:
        raise KeyError("there is no option %r in kit/options.json" % name)
    return read().value(name) if switch is None else switch


def troubles():
    """What is wrong in the person's file, as sentences."""
    return [read().sentence(t) for t in read().troubles]


# ---- the page ----

PAGE = os.path.join(where.REPO, "docs", "options.md")


def _cell(s):
    return s.replace("|", "\\|")


def _table(what):
    """A table of docs/options.md, by the name that stands in its mark."""
    if what == "first":
        rows = sorted((o for o in OPTIONS.values() if "first" in o), key=lambda o: o["first"])
        return "| You want | You write |\n|---|---|\n" + "".join("| %s | %s |\n" % (_cell(o["wish"]), " and ".join("`%s`" % w for w in o["such_as"])) for o in rows)
    if what == "options":
        out = ""
        for g in LIST["groups"]:
            out += "### %s\n\n| Option | By itself | It may be | What it does |\n|---|---|---|---|\n" % g["title"]
            for o in OPTIONS.values():
                if o["group"] == g["id"]:
                    may = {"whole": "%s to %s" % (o.get("least"), o.get("most")), "yes-no": "`yes`, `no`", "keys": "keys, with `+` between them", "folder": "a folder's whole path", "words": "words"}.get(o["kind"]) or ", ".join("`%s`" % c for c in o["one_of"]) + (", or one of yours" if o["kind"] == "theme" else "")
                    more = ("" if o["counts"] == "at once" else " Counts %s." % o["counts"]) + {"windows": " On Windows alone.", "linux": " On Linux alone."}.get(o.get("on"), "")
                    out += "| `%s` | %s | %s | %s |\n" % (o["name"], "`%s`" % o["value"] if o["value"] else "nothing", may, _cell(o["says"] + more))
            out += "\n"
        return out[:-1]
    kinds = {"environment": ("Word", "What it does"), "for_tests": ("Word", "What it does"), "cmake": ("Option", "What it does"), "switches": ("Switch", "What it does"), "files": ("File", "What it is"),
             "left_out": ("What", "Why, and where it is decided")}
    a, b = kinds[what]
    return "| %s | %s |\n|---|---|\n" % (a, b) + "".join("| %s | %s |\n" % (_cell(each["name"] if what == "left_out" else "`%s`" % each["name"]), _cell(each["says"])) for each in LIST[what])


def page(text):
    """The page with its tables made anew from the list; what stands around them is written by hand."""
    return re.sub(r"(<!-- made from kit/options.json: (\w+) -->\n).*?(<!-- to here -->)", lambda m: m[1] + "\n" + _table(m[2]) + "\n" + m[3], text, flags=re.S)


# ---- the commands ----

def open_it():
    """In whatever opens a text here. What was done, in words."""
    file = path()
    if not os.path.exists(file):
        write(made(), file)
    try:
        if WINDOWS:
            os.startfile(file)
        else:
            subprocess.Popen(["xdg-open", file], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
        return "opened: " + file
    except OSError:
        return "nothing here opens a text by itself. The file is " + file


def renew():
    file, now = path(), Options()
    if not now.there:
        write(made(), file)
        return "made: " + file
    old = os.path.join(os.path.dirname(file), "config.before-%s.txt" % time.strftime("%Y%m%d-%H%M%S"))
    text = now.made_anew()
    os.rename(file, old)
    write(text, file)
    return "made anew, with what you set in it: %s\nthe one before is %s" % (file, old)


def main(argv):
    what, rest = (argv or ["show"])[0], argv[1:]
    if what == "page":
        with open(PAGE, encoding="utf-8", newline="") as f:
            text = f.read()
        with open(PAGE, "w", encoding="utf-8", newline="") as f:
            f.write(page(text))
        return 0
    if what in ("open", "renew") and not rest:
        print(open_it() if what == "open" else renew())
        return 0
    if what in ("-h", "--help") or (what == "show" and len(rest) > 1):
        print(__doc__)
        return 0 if what.startswith("-") else 2
    now = Options()
    print(now.shown(" ".join(rest if what == "show" else argv)))
    return 1 if now.troubles else 0


if __name__ == "__main__":
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.exit(main(sys.argv[1:]))
