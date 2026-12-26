"""changes: what CHANGELOG.md says, and what somebody has not read in it yet. `update` shows that, and a release is told by it.

    python weaveros.py changes                 what is not released yet, and the commits since the last release that say nothing in it
    python weaveros.py changes close 0.1.1     what is not released yet becomes that version, of today

The file has a part for each version, the newest first, and on top one for what is not released yet. In a part there are up to three
headings, and under each a row for each thing that somebody notices:

    ## Not released yet
    ### New
    - **`Ctrl+F` finds a letter.** By any words that it has.
    ### Better
    ### Mended

**What stands in bold is a sentence by itself**, as it stands alone where there is little room. A row is one line, however long. Whoever
changes something that a person notices writes the row in the same commit.
"""
import argparse
import datetime
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import system  # noqa: E402
import where  # noqa: E402

FILE = "CHANGELOG.md"
KINDS = ("New", "Better", "Mended")
OPEN = "Not released yet"
# What of it a person has before them. The rest is for who builds WeaverOS, and has its reasons in the commits.
SEEN = ("terminal/", "session/", "keeper/", "ask/", "core/", "help/", "applications/", "kit/setup/", "kit/newer/", "kit/guest/", "kit/git/", "kit/map/", "release/windows/weaveros.iss", "release/linux/install.sh")


class Wrong(Exception):
    """What is not as it should be in the file, in words, with its row."""


def read(text):
    """[(the version, or "" for what is not released yet; its day; {New, Better, Mended: [(the sentence in bold, all of it)]})], as they
    stand there: the newest first."""
    parts, kind = [], None
    for n, row in enumerate(text.splitlines(), 1):
        row = row.rstrip()
        if row.startswith("## "):
            name = row[3:].strip()
            of = re.fullmatch(r"([0-9]+(?:\.[0-9]+)+), ([0-9]{1,2} [A-Z][a-z]+ [0-9]{4})", name)
            if name != OPEN and not of:
                raise Wrong("row %d: a part is called `## %s`, or as `## 0.1.0, 26 December 2026`" % (n, OPEN))
            parts.append((of[1] if of else "", of[2] if of else "", {k: [] for k in KINDS}))
            kind = None
        elif row.startswith("### "):
            kind = row[4:].strip()
            if not parts or kind not in KINDS:
                raise Wrong("row %d: under a version the headings are %s" % (n, ", ".join(KINDS)))
        elif row.startswith("- "):
            of = re.fullmatch(r"- \*\*(.+?)[.:]?\*\*(.*)", row)
            if not parts or not kind:
                raise Wrong("row %d stands under no heading" % n)
            if not of:
                raise Wrong("row %d: a row begins with a sentence in bold: `- **It does this.** And then more.`" % n)
            parts[-1][2][kind].append((of[1].strip(), re.sub(r"\*\*", "", row[2:]).strip()))
        elif parts and row.strip():
            raise Wrong("row %d: what is new is one row, however long, and begins with `- `" % n)
    versions = [v for v, _, _ in parts if v]
    if [v for v, _, _ in parts[1:] if not v]:
        raise Wrong("`## %s` stands on top, and once" % OPEN)
    if versions != sorted(set(versions), key=number, reverse=True):
        raise Wrong("the versions stand with the newest first, and each once")
    return parts


def number(version):
    return tuple(int(n) for n in version.split("."))


def since(have, there):
    """What `there` says and `have` does not, by kind, as rows for `update`. By the words of a row, so that it is the same between two
    versions and between two commits. Of whoever has none of it, the newest part is what is new."""
    try:
        new = [p for p in read(there) if any(p[2].values())]
        old = {whole for *_, kinds in read(have) for rows in kinds.values() for _, whole in rows}
    except Wrong:
        return []
    out = []
    for kind in KINDS:
        rows = [r for *_, kinds in (new if old else new[:1]) for r in kinds[kind] if r[1] not in old]
        if rows:
            out += [("head", kind)] + [("", lead, whole) for lead, whole in rows]
    return out


def part_of(text, version):
    """The rows of that version as they stand in the file, for the page of its release; "" for one that has none."""
    found = re.search(r"(?ms)^## %s,[^\n]*\n(.*?)(?=^## |\Z)" % re.escape(version), text)
    return found[1].strip() if found else ""


def closed(text, version, day):
    """The file with what was not released yet as that version."""
    parts = read(text)
    if not parts or parts[0][0] or not any(parts[0][2].values()):
        raise Wrong("nothing stands under `## %s`" % OPEN)
    if any(v == version or number(v) > number(version) for v, _, _ in parts[1:]):
        raise Wrong("%s is there already, or a later one is" % version)
    return text.replace("## " + OPEN, "## %s\n\n## %s, %d %s" % (OPEN, version, day.day, day.strftime("%B %Y")), 1)


# ---- in a clone ----

def git(*args):
    r = subprocess.run(["git", "-C", where.REPO, *args], capture_output=True, text=True, encoding="utf-8", errors="replace", **system.NO_WINDOW)
    return r.stdout if r.returncode == 0 else ""


def silent():
    """The commits since the last release that change what a person has before them, and say nothing of it here."""
    last = git("describe", "--tags", "--abbrev=0", "--match", "v[0-9]*").strip()
    if not last:
        last = git("log", "--diff-filter=A", "--format=%H", "-1", "--", FILE).strip()  # there was none to say it in before
    out = []
    for commit in git("log", "--no-merges", "--format=%h", last + "..HEAD").split() if last else ():
        files = git("show", "--name-only", "--format=", commit).split("\n")
        if FILE not in files and any(f.startswith(SEEN) and "/test_" not in f for f in files):
            out.append(git("log", "-1", "--format=%h %s", commit).strip())
    return out


def main(words):
    p = argparse.ArgumentParser(prog="weaveros.py changes", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("what", nargs="?", choices=("close",), help="close: it is released")
    p.add_argument("version", nargs="?", default="")
    a = p.parse_args(words)
    path = os.path.join(where.REPO, FILE)
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    try:
        if a.what:
            if not re.fullmatch(r"[0-9]+(\.[0-9]+)+", a.version):
                raise Wrong("which version? `python weaveros.py changes close 0.1.1`")
            text = closed(text, a.version, datetime.date.today())
            with open(path, "w", encoding="utf-8", newline="") as f:
                f.write(text)
            print("%s says %s now. The version itself stands in CMakeLists.txt." % (FILE, a.version))
            return 0
        parts = read(text)
    except Wrong as e:
        print("%s, %s" % (FILE, e))
        return 1
    rows = parts[0][2] if parts and not parts[0][0] else {}
    print("Not released yet:" if any(rows.values()) else "Nothing stands there that is not released.")
    for kind in KINDS:
        for lead, _ in rows.get(kind, ()):
            print("  %-7s %s" % (kind, lead))
    if missing := silent():
        print("\nThese change what a person has before them, and say nothing in %s. Where nobody notices it, that is as it should be:" % FILE)
        print("".join("  %s\n" % m[:150] for m in missing), end="")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
