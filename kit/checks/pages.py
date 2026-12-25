"""pages: what the pages say is there. Each link leads to a page and to a part of it, in this repository and in the folder that is
handed out for each system; each page is reached from the first one; and each word of the terminal, of weaveros.py and of the
kit that a page names exists.
"""
CHECK = {"seconds": 5, "needs": ["nothing"]}

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import own  # noqa: E402,F401
from own import REPO, Check  # noqa: E402

#: Where a page may stand. Those of folders that agents write to each other in, and of prompts, are no pages for a reader.
FOLDERS = ("", "docs", "kit", "core", "release", "help")
#: Not in the folder that is handed out (cmake/ship.cmake), for each system, and what its README.md is made of there.
HANDED = {"Windows": ("docs/handed-out.md", ()), "Linux": ("docs/handed-out-linux.md", ("setup.cmd",))}
#: What the build puts beside the pages there.
MADE = ("SOURCE.txt", "licences", "dist", "SHA256SUMS")
LINK = re.compile(r"\]\(([^)\s]+)\)")


def read(name):
    with open(os.path.join(REPO, name), encoding="utf-8") as f:
        return f.read()


def pages():
    out = {}
    for top in FOLDERS:
        for folder, below, files in os.walk(os.path.join(REPO, top)):
            below[:] = [] if not top else [b for b in below if b not in ("__pycache__", "build", "new")]
            for f in files:
                if f.endswith(".md"):
                    name = os.path.relpath(os.path.join(folder, f), REPO).replace(os.sep, "/")
                    out[name] = read(name)
    return out


def bare(text):
    """Without its blocks of code: a `#` there is no heading, and a bracket no link."""
    return re.sub(r"^( *)```.*?^\1```", "", text, flags=re.S | re.M)


def parts(text):
    """The names that GitHub gives the headings."""
    out = set()
    for line in re.findall(r"^#+ (.+)$", bare(text), re.M):
        line = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", line).replace("`", "")
        name = re.sub(r"[^\w\- ]", "", line.strip().lower()).replace(" ", "-")
        out.add(name if name not in out else name + "-1")
    return out


def links(text):
    return [x for x in LINK.findall(bare(text)) if not re.match(r"[a-z]+:", x)]


def lost(all_, there, start=lambda name: name):
    """Links that lead nowhere: `there` says whether a file is there, `start` where a page stands."""
    out = []
    for name, text in all_.items():
        for link in links(text):
            path, _, part = link.partition("#")
            to = os.path.normpath(os.path.join(os.path.dirname(start(name)), path)).replace(os.sep, "/") if path else start(name)
            if not there(to):
                out.append("%s: %s" % (name, link))
            elif part and part not in parts(next((t for n, t in all_.items() if start(n) == to), "")):
                out.append("%s: %s has no such part" % (name, link))
    return out


def reached(all_, first):
    """The pages one comes to from the first, with how many steps."""
    seen, now = {first: 0}, [first]
    while now:
        name = now.pop(0)
        for link in links(all_[name]):
            to = os.path.normpath(os.path.join(os.path.dirname(name), link.partition("#")[0])).replace(os.sep, "/")
            if to in all_ and to not in seen:
                seen[to] = seen[name] + 1
                now.append(to)
    return seen


def words():
    """What the terminal knows, what weaveros.py does, and the files of the kit."""
    code = read("terminal/commands.cpp")
    table = code[code.index('{"status"'):]
    typed = {w.split()[0] for w in re.findall(r'^\s*\{"([a-z][a-z \-]*)",', table, re.M)}
    helps = read("weaveros.py")
    shells = read("terminal/for_a_shell.cpp")
    own = shells[shells.index("const Names shells_own{"):]
    typed |= set(re.findall(r'"([^"]+)"', own[:own.index("};")]))  # `git status` is a line there as well, for a shell
    return typed | {"send", "ask", "exit", "cls"}, set(re.findall(r"python weaveros\.py ([a-z]+)", helps)) | {"stop", "status"}


def unknown(all_):
    """What a page tells one to type that is not there."""
    out = []
    typed, does = words()
    for name, text in all_.items():
        for script, word in re.findall(r"python3?(?: -\w)* ([\w./\\-]+\.py)(?: --\w+ \w+)?(?: ([a-z][a-z\-]*))?", text):
            script = script.replace("\\", "/")
            script = script[script.index("kit/"):] if "/kit/" in script else script
            if script == "weaveros.py":
                if word and word not in does:
                    out.append("%s: weaveros.py has no `%s`" % (name, word))
            elif script.startswith(("kit/", "release/")) and not os.path.isfile(os.path.join(REPO, script)):
                out.append("%s: there is no %s" % (name, script))
        if name.startswith("docs/") or name == "README.md":
            for table in re.findall(r"^\| (?:You type|To) \|.*\n\|[-| ]+\n((?:\|.*\n)+)", text, re.M):
                if name in ("docs/start.md",) or "python weaveros.py" in table:
                    continue
                for row in table.splitlines():
                    cell = row.split("|")[2 if "| To |" in text and name == "docs/your-applications.md" else 1]
                    for word in re.findall(r"`([a-z][a-z\-]*)", cell):
                        if word not in typed and "`staus`" not in cell:
                            out.append("%s: the terminal has no `%s`" % (name, word))
    return out


def main():
    c, all_ = Check(), pages()
    is_there = lambda to: os.path.exists(os.path.join(REPO, to)) or to.split("/")[0] in MADE  # noqa: E731
    at_home = {n: t for n, t in all_.items() if n not in ("docs/handed-out.md", "docs/handed-out-linux.md", "release/notes.md")}
    c.that("every link in the repository leads somewhere", not lost(at_home, is_there), lost(at_home, is_there))
    steps = reached(at_home, "README.md")
    far = sorted("%s: %s" % (n, steps.get(n, "never")) for n in at_home if n.startswith("docs/") and steps.get(n, 9) > 2)
    c.that("every page of docs/ is reached from the first in two steps", not far, far)
    for system, (first, gone) in HANDED.items():
        out = ("README.md", "CONTRIBUTING.md", "docs/handed-out.md", "docs/handed-out-linux.md", *gone)
        shipped = {n: t for n, t in all_.items() if n == first or n not in out and n.split("/")[0] in ("AGENTS.md", "docs", "kit", "THIRD_PARTY_NOTICES.md") and not n.startswith(("kit/mutate/", "kit/checks/"))}
        start = lambda n, first=first: "README.md" if n == first else n  # noqa: E731
        there = lambda to, out=out, first=first: to == "README.md" or to not in out and (is_there(to) if to.split("/")[0] in ("docs", "help", "kit", "prompts", "applications", "AGENTS.md", "LICENSE", "THIRD_PARTY_NOTICES.md", "setup.cmd", *MADE) else False) and not to.startswith(("kit/mutate", "kit/checks"))  # noqa: E731,E501
        not_there = lost(shipped, there, start)
        c.that("and in the folder that is handed out for %s" % system, not not_there, not_there)
    c.that("what a page tells one to type is there", not unknown(all_), unknown(all_))
    # and the check sees what is wrong
    c.that("a link to nowhere, a part that is not there and a word that is none are seen",
           lost({"README.md": "[a](docs/none.md) [b](#none)\n"}, is_there) == ["README.md: docs/none.md", "README.md: #none has no such part"] and
           unknown({"README.md": "python weaveros.py fly\n| You type | It does |\n|---|---|\n| `fly` | x |\n"}) == ["README.md: weaveros.py has no `fly`", "README.md: the terminal has no `fly`"],
           unknown({"README.md": "python weaveros.py fly\n| You type | It does |\n|---|---|\n| `fly` | x |\n"}))
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
