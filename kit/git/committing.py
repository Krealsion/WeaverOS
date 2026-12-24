"""committing: what the commit window changes, each thing as the line of git that does it: what is taken into the next commit, and the
commit itself, after a yes. Git's own index is the only one there is: what somebody prepared by hand stands here as it is, and what is
prepared here is there for git."""
import re

import looks
from repository import SHOWN, Wrong, environment, system

TITLE = 72      # what GitHub shows of a title before it cuts it


class Part:
    """One place of a file that changed: its rows as git writes them, and whether it is taken into the commit."""

    def __init__(self, head, rows, taken):
        self.head, self.rows, self.taken = head, rows, taken

    def patch(self):
        return b"\n".join([*self.head, *self.rows]) + b"\n"

    def where(self):
        m = re.search(rb"\+(\d+)", self.rows[0])
        return int(m[1]) if m else 0


def parts_of(said, taken):
    """[Part] of what `git diff` says of one file, letter by letter as it said it."""
    head, out, rows = [], [], said.split(b"\n")
    if rows and rows[-1] == b"":
        rows.pop()
    for row in rows:
        if row.startswith(b"@@ "):
            out.append(Part(head, [row], taken))
        elif out:
            out[-1].rows.append(row)
        else:
            head.append(row)
    return out


def parts(r, path):
    """Those of this file, in the order that they stand in it, so that none moves when it is taken."""
    where = ["--", ":(literal)" + path]
    return sorted(parts_of(r.git("diff", *SHOWN, "--cached", *where, raw=True), True) + parts_of(r.git("diff", *SHOWN, *where, raw=True), False), key=Part.where)


def turn(r, part):
    """Takes one part into the commit, or out of it again. What is in the file stays as it is."""
    r.git("apply", "--cached", "--whitespace=nowarn", *(["--reverse"] if part.taken else []), "-", data=part.patch(), own=True)


def taken(how):
    """How much of a file is taken, by what `git status` says of it: "all", "part", "none"; "" of one that cannot be."""
    if how == "UU" or "U" in how:
        return ""
    if how == "??" or how[0] == ".":
        return "none"
    return "all" if how[1] == "." else "part"


def take(r, paths):
    r.git("add", "-A", "--", *[":(literal)" + p for p in paths], own=True)


def leave(r, paths):
    """Out of the commit again; the files stay as they are."""
    where = [":(literal)" + p for p in paths]
    if r.sha:
        r.git("reset", "-q", "HEAD", "--", *where, own=True)
    else:
        r.git("rm", "-r", "-q", "--cached", "--", *where, own=True)


def tree(r):
    """What the next commit would have in it, on which commit, and on which branch."""
    return r.git("write-tree", own=True).strip(), r.git("rev-parse", "-q", "--verify", "HEAD", well=(0, 1)).strip(), r.git("symbolic-ref", "-q", "HEAD", well=(0, 1)).strip()


def who(r):
    """(name, mail) that git would write under it, or None where it does not know."""
    name, mail = r.setting("user.name"), r.setting("user.email")
    return (name, mail) if name and mail else None


def against(message):
    """What of a message is not as it is held here: [(words, whether it can be passed)]."""
    rows, out = message.strip("\n").split("\n"), []
    title = rows[0].strip()
    if not title:
        return [("It has no title: its first row says what holds from now on", False)]
    if len(title) > TITLE:
        out.append(("Its title has %d letters, and GitHub cuts it after %d" % (len(title), TITLE), True))
    if len(rows) > 1 and rows[1].strip():
        out.append(("After the title comes an empty row, or git takes both for one", True))
    if title.endswith(".") and not title.endswith("..."):
        out.append(("A title ends without a point", True))
    if looks.HALF.search(title):
        out.append(("Its title says that it is not done", True))
    m = looks.CREDIT.search(message)
    if m:
        out.append(("It credits an AI: %s" % m[0].strip()[:100], True))
    elif looks.OTHERS.search(message):
        out.append(("It has a co-author line: %s" % looks.OTHERS.search(message)[0].strip()[:100], True))
    return out


def rules(r):
    """What the project itself says about commits, from the page where projects say that; "" where there is none."""
    for page in ("CONTRIBUTING.md", "docs/CONTRIBUTING.md", ".github/CONTRIBUTING.md"):
        try:
            words = r.git("show", "HEAD:" + page)
        except Wrong:
            continue
        out, heading = [], ""
        for piece in re.split(r"\n\s*\n|\n(?=[-*] )", words):
            if piece.lstrip().startswith("#"):
                heading = piece.strip()
            elif re.search(r"(?i)\bcommits?\b", piece) and re.search(r"(?i)\bmessage|\btitle|\bcredit|co-author|\bone commit\b", piece) and not piece.lstrip().startswith("```"):
                out += [heading] * bool(heading) + [piece.strip()]
                heading = ""
        if out:
            return "From %s:\n\n%s" % (page, "\n\n".join(out)[:4000])
    return ""


def commit(r, message, as_shown):
    """The commit, when what goes into it is still what was shown. Its number, or Wrong."""
    now = tree(r)
    if now != as_shown:
        raise Wrong("%s is another than you saw. Nothing was committed" % " and ".join(w for w, a, b in zip(("What goes into it", "the commit that it goes on", "the branch"), now, as_shown) if a != b))
    r.git("commit", "-q", "-F", "-", data=message.strip() + "\n", own=True, seconds=900)
    return r.git("rev-parse", "HEAD").strip()
