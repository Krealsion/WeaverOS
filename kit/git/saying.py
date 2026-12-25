"""saying: what a pull request says to who looks at it, and what is still missing in it. The commits tell their own story, each with its
reason, and stand in every pull request by themselves. So its text answers what somebody asks who did not follow the work, in the order in
which they ask it: what gets better, and for whom; what stays as it was; how it was seen to hold.

It is one text, as it goes out. The second and the third part begin with words of their own in bold, by which they are found again."""
import json
import os
import re

from repository import system

#: (its name, what is asked, what helps one write it), in the order in which it is read.
ASKS = (("better", "what gets better, and for whom", "what gets better, and for whom: a sentence for everybody, and then a row for each thing, that begins with -"),
        ("stays", "what stays as it was", "what stays as it was: what nobody has to change, learn or fear"),
        ("held", "how it was seen to hold", "how it was seen to hold: what was tried, where, and what was not"))
BEGINS = {"stays": "**What stays as it was:** ", "held": "**How it was seen to hold:** "}
_WORDS = {"stays": r"what stays|what does not change|unchanged", "held": r"how (?:it|this|i) (?:(?:was|were|is|has been|have) )?(?:seen|tested|tried|checked)|testing|tests\b"}
FOUND = {k: re.compile(r"(?mi)^[ \t]*(?:\*\*[ \t]*(?:%s)[^\n*]*\*\*[:.]?[ \t]*\n*|#{1,4}[ \t]+(?:%s)[^\n]*(?:\n+|\Z))" % (w, w)) for k, w in _WORDS.items()}      # in bold, or as a heading
CLOSES = re.compile(r"(?m)^(?:Please merge|The commits tell)\b")      # what is said at the end, to who merges


def parts(text):
    """{its name: (where its words begin, where they end)} of those that are there; `better` is all that stands before the others."""
    marks = sorted((m.start(), m.end(), name) for name, form in FOUND.items() for m in [form.search(text)] if m)
    closes = [m.start() for m in CLOSES.finditer(text)]
    end = min([c for c in closes if not marks or c > marks[-1][0]] or [len(text)])
    first = min([marks[0][0]] if marks else [end])
    out = {"better": (0, first)}
    for i, (_, begins, name) in enumerate(marks):
        out[name] = begins, max(begins, marks[i + 1][0] if i + 1 < len(marks) else end)
    return {k: (a, a + len(text[a:b].rstrip())) for k, (a, b) in out.items()}


def part(text, name):
    where = parts(text).get(name)
    return text[slice(*where)].strip("\n") if where else ""


def put(text, name, words):
    """The text with another part of that name; one that is empty goes, with the words it began with."""
    words, there = words.strip("\n").rstrip(), parts(text)
    if name in there:
        a, b = there[name]
        if words or name == "better":
            return tidy(text[:a] + words + ("" if text[b:b + 1] == "\n" else "\n\n") + text[b:])
        a = next(m.start() for m in [FOUND[name].search(text)])
        return tidy(text[:a] + text[b:])
    if not words:
        return text
    if name == "stays" and "held" in there:      # it is read before that one
        at = FOUND["held"].search(text).start()
    else:
        closes = CLOSES.search(text)
        at = closes.start() if closes else len(text)
    begins = BEGINS[name] if words[0] not in "-*+#1" else BEGINS[name].rstrip() + "\n\n"      # a list begins on a row of its own
    return tidy(text[:at].rstrip() + "\n\n" + begins + words + "\n\n" + text[at:])


def tidy(text):
    return re.sub(r"\n{3,}", "\n\n", text).strip("\n") + "\n" if text.strip() else ""


def same(a, b):
    return " ".join(a.split()).strip(" .").lower() == " ".join(b.split()).strip(" .").lower()


def is_a_list_of(text, titles):
    """Whether the text only says again what the commits are called."""
    rows = [re.sub(r"^\s*(?:[-*+]|\d+[.)])\s+(?:[0-9a-f]{7,40}\s+)?", "", row).strip() for row in text.split("\n") if row.strip()]
    if not rows or len(titles) < 2:
        return False
    named = sum(any(same(row, t) for t in titles) for row in rows)
    return named >= 2 and named * 2 >= len(rows) or bool(re.match(r"\s*\d+ commits?:", text))


def wants(title, text, titles, begins=""):
    """[(what is to be said before it goes out, which of its fields, whether it is worth a second yes)]. `titles`: those of the commits that
    go in; `begins`: what the project has every text begin with."""
    out, many = [], len(titles) > 1
    if title.strip() and many and any(same(title, t) for t in titles):
        out.append(("The title is that of one commit, and %d go in. What do all of them make better?" % len(titles), "title", True))
    if not text.strip() or begins.strip() and same(text, begins):
        out.append(("It says nothing yet to who looks at it: what gets better, and for whom?", "better", True))
    elif is_a_list_of(text, titles):
        out.append(("The text is a list of the commits, which everybody finds under it anyway. What do they make better, and for whom?", "better", True))
    elif not begins:
        there = parts(text)
        if many and not part(text, "stays"):
            out.append(("It does not say what stays as it was. Who uses it asks that first", "stays", False))
        if "held" not in there or not part(text, "held"):
            out.append(("It does not say how it was seen to hold", "held", False))
    return out


class Kept:
    """What somebody wrote for one that is not open yet, for each repository: it stays until it is."""

    def __init__(self):
        data = os.environ.get("WEAVEROS_DATA") or os.path.join(os.path.expanduser("~"), ".weaveros")
        self.path = os.path.join(data, "git", "pull-requests.json")

    def all(self):
        try:
            with open(self.path, encoding="utf-8") as f:
                said = json.load(f)
            return said if isinstance(said, dict) else {}
        except (OSError, ValueError, RecursionError):
            return {}

    def of(self, where):
        """(the title, the text, when it was written), or None."""
        said = self.all().get(where)
        if not isinstance(said, dict) or not all(isinstance(said.get(k), str) for k in ("title", "text")) or not (said["title"].strip() or said["text"].strip()):
            return None
        return said["title"], said["text"], said["at"] if isinstance(said.get("at"), (int, float)) else 0

    def keep(self, where, title, text, now):
        said = self.all()
        said.pop(where, None)
        if title.strip() or text.strip():
            said[where] = {"title": title, "text": text, "at": int(now)}
        try:
            system.made_private(self.path, json.dumps(said, indent=1) + "\n")
        except OSError:
            pass      # it stands in the window all the same
