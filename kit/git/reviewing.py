"""reviewing: the open pull requests, as gh tells of them: each with only what has the shape it should have, as others write into them. And
what is sent back: remarks at rows with one verdict, all at once; and the merge, of the very commit that was looked at."""
import json
import os
import re

import looks
import pulls
from repository import Wrong, system
from screen.words import moment

LIST = "number,title,author,createdAt,updatedAt,isDraft,additions,deletions,changedFiles,headRefName,baseRefName,headRefOid,reviewDecision,statusCheckRollup,mergeable,mergeStateStatus,state,url,body"
MOST = 100
VERDICTS = {"APPROVE": "takes it", "REQUEST_CHANGES": "asks for changes", "COMMENT": "only says something"}
WAYS = {"--merge": "a merge commit: every commit goes in as it is", "--squash": "squashed: all of it becomes one new commit", "--rebase": "rebased: each commit is made anew on top"}


def words(said, key, most=200000):
    v = said.get(key) if isinstance(said, dict) else ""
    return v[:most] if isinstance(v, str) else ""


def number(said, key):
    v = said.get(key) if isinstance(said, dict) else 0
    return v if type(v) is int else 0


class Check:
    """One thing that ran over it. `state`: green, red, runs, or passed over."""

    def __init__(self, said):
        self.name = words(said, "name", 200) or words(said, "context", 200) or "a check"
        self.address = words(said, "detailsUrl", 2000) or words(said, "targetUrl", 2000)
        end = (words(said, "conclusion") or words(said, "state")).upper()
        self.state = "green" if end in ("SUCCESS", "NEUTRAL") else "passed over" if end in ("SKIPPED", "STALE") else "runs" if not end or end in ("PENDING", "EXPECTED") or words(said, "status").upper() in ("QUEUED", "IN_PROGRESS", "WAITING", "PENDING") and not words(said, "conclusion") else "red"


class Pull:
    """One of them."""

    def __init__(self, where, said):
        self.where, self.n = where, number(said, "number")
        self.title, self.body, self.url = words(said, "title", 1000), words(said, "body"), words(said, "url", 500)
        self.author = words(said.get("author"), "login", 100) or "somebody"
        self.made, self.at = moment(words(said, "createdAt")), moment(words(said, "updatedAt"))
        self.draft = said.get("isDraft") is True
        self.more, self.less, self.files = number(said, "additions"), number(said, "deletions"), number(said, "changedFiles")
        self.head, self.base, self.sha = words(said, "headRefName", 300), words(said, "baseRefName", 300), words(said, "headRefOid", 64)
        self.decision, self.mergeable, self.rules = words(said, "reviewDecision"), words(said, "mergeable"), words(said, "mergeStateStatus")
        self.state = words(said, "state").upper() or "OPEN"      # OPEN, MERGED, CLOSED
        self.checks = [Check(c) for c in said.get("statusCheckRollup") or [] if isinstance(c, dict)][:500] if isinstance(said.get("statusCheckRollup"), list) else []
        if not self.n or not re.fullmatch(r"[0-9a-f]{40,64}", self.sha):
            raise Wrong("what gh said of one of %s has no number or no commit" % where)

    def key(self):
        return "%s#%d" % (self.where, self.n)

    def count(self, state):
        return sum(c.state == state for c in self.checks)


STOPS, WAITS = "somebody has to do something", "it goes on by itself"


def in_the_way(p, now=None):
    """[(a sentence, STOPS or WAITS)] of what holds the merge up, what stops it first; nothing in it: it can be merged."""
    out, into = [], p.base or "the branch"
    if p.mergeable == "CONFLICTING":
        out.append(("It and %s changed the same places. Who wrote it brings %s into it first" % (into, into), STOPS))
    red, runs = [c.name for c in p.checks if c.state == "red"], [c for c in p.checks if c.state == "runs"]
    if red:
        out.append(("%s is red: %s. `o` shows why, in your browser" % ("A check" if len(red) == 1 else "%d checks" % len(red), ", ".join(red[:3]) + (" and more" if len(red) > 3 else "")), STOPS))
    if p.decision == "CHANGES_REQUESTED":
        out.append(("Somebody asked for changes, and did not take that back yet", STOPS))
    elif p.decision == "REVIEW_REQUIRED":
        out.append(("%s takes nothing without somebody's yes, and nobody gave it yet" % into, STOPS))
    if p.draft:
        out.append(("It is a draft: who wrote it says that it is not done. At GitHub it is made ready", STOPS))
    if runs:
        out.append(("GitHub still tries it: %s" % ("its check has not ended" if len(p.checks) == 1 else "%d of %d checks have not ended" % (len(runs), len(p.checks))), WAITS))
    elif not p.checks and now is not None and 0 <= now - p.made < 90:      # they begin some seconds after it is opened
        out.append(("GitHub has not begun to try it yet. If the project has checks, they begin within a minute or two", WAITS))
    if p.mergeable == "UNKNOWN" and not out:
        out.append(("GitHub still works out whether it fits into %s" % into, WAITS))
    if p.rules == "BLOCKED" and not out:
        out.append(("The rules of %s hold it back, and GitHub does not say here which. `o` shows it, in your browser" % into, STOPS))
    return out


def open_ones(where):
    """[Pull] of one repository, the one that was touched last first."""
    said = pulls.said_as_json(pulls.gh("pr", "list", "--repo", where, "--state", "open", "--limit", str(MOST), "--json", LIST))
    return sorted((Pull(where, p) for p in said if isinstance(p, dict)), key=lambda p: -p.at) if isinstance(said, list) else []


def view(where, n):
    """One of them as it is now, also when it is merged by now."""
    said = pulls.said_as_json(pulls.gh("pr", "view", str(n), "--repo", where, "--json", LIST))
    return Pull(where, said if isinstance(said, dict) else {})


def once_more(p):
    """The same one as it is now."""
    return view(p.where, p.n)


def at(address):
    """The one at this address, or None when it is none of GitHub's."""
    m = re.match(r"https://github\.com/([\w.-]+/[\w.-]+)/pull/(\d+)", address)
    return view(m[1], int(m[2])) if m else None


def me():
    """Who is signed in to gh."""
    return pulls.gh("api", "user", "--jq", ".login").strip()


def commits_of(p):
    """[(its number, its title, its words, its authors)]"""
    said = pulls.said_as_json(pulls.gh("pr", "view", str(p.n), "--repo", p.where, "--json", "commits"))
    out = []
    for c in (said.get("commits") or [])[:1000] if isinstance(said, dict) and isinstance(said.get("commits"), list) else []:
        if isinstance(c, dict):
            authors = [words(a, "name", 100) or words(a, "login", 100) for a in c.get("authors") or [] if isinstance(a, dict)] if isinstance(c.get("authors"), list) else []
            out.append((words(c, "oid", 64), words(c, "messageHeadline", 1000), words(c, "messageBody"), authors))
    return out


def change_of(p):
    return pulls.gh("pr", "diff", str(p.n), "--repo", p.where, "--color", "never", seconds=300)


class Remark:
    """What is said at a row. `n`: 0 while it is a draft of the person's own."""

    def __init__(self, path, row, side, said, who="", at=0.0, n=0):
        self.path, self.row, self.side, self.said, self.who, self.at, self.n = path, row, side, said, who, at, n


def remarks_there(p):
    """What was said at rows of it already."""
    said = pulls.said_as_json(pulls.gh("api", "repos/%s/pulls/%d/comments?per_page=100" % (p.where, p.n)))
    return [Remark(words(c, "path", 1000), number(c, "line") or number(c, "original_line"), words(c, "side") or "RIGHT", words(c, "body"), words(c.get("user"), "login", 100), moment(words(c, "created_at")), number(c, "id") or 1)
            for c in said if isinstance(c, dict)] if isinstance(said, list) else []


def rows_of(change):
    """[(a row as git writes it, the file, the row's number, the side "RIGHT" or "LEFT")] of a change; the file is "" for a row that is
    none of a file's, at which nothing can be said."""
    out, path, was, old, new, left_old, left_new = [], "", "", 0, 0, 0, 0
    for row in change.split("\n"):
        first = row[:1]
        if (left_old > 0 or left_new > 0) and first in ("+", "-", " ", ""):
            if first == "+":
                out.append((row, path, new, "RIGHT"))
                new, left_new = new + 1, left_new - 1
            elif first == "-":
                out.append((row, path, old, "LEFT"))
                old, left_old = old + 1, left_old - 1
            else:
                out.append((row, path, new, "RIGHT"))
                old, new, left_old, left_new = old + 1, new + 1, left_old - 1, left_new - 1
            continue
        m = re.match(r"@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@", row)
        if m:
            old, new = int(m[1]), int(m[3])
            left_old, left_new = (int(n) if n is not None else 1 for n in (m[2], m[4]))
        elif row.startswith("--- "):
            was = row[6:].rstrip("\t").strip('"') if row[4:] != "/dev/null" else ""
        elif row.startswith("+++ "):
            path = row[6:].rstrip("\t").strip('"') if row[4:] != "/dev/null" else was
        elif row.startswith("diff --git "):
            path = was = ""
        out.append((row, "", 0, ""))
    return out


class Kept:
    """Remarks and a text that were begun and not sent yet, for each pull request: they stay until they are."""

    def __init__(self):
        data = os.environ.get("WEAVEROS_DATA") or os.path.join(os.path.expanduser("~"), ".weaveros")
        self.path = os.path.join(data, "git", "remarks.json")

    def all(self):
        try:
            with open(self.path, encoding="utf-8") as f:
                said = json.load(f)
            return said if isinstance(said, dict) else {}
        except (OSError, ValueError, RecursionError):
            return {}

    def of(self, p):
        said = self.all().get(p.key())
        said = said if isinstance(said, dict) else {}
        rows = said.get("remarks") if isinstance(said.get("remarks"), list) else []
        return [Remark(words(r, "path"), number(r, "row"), "LEFT" if words(r, "side") == "LEFT" else "RIGHT", words(r, "said")) for r in rows if words(r, "said") and number(r, "row") and words(r, "path")], words(said, "text")

    def keep(self, p, remarks, text):
        said = self.all()
        said.pop(p.key(), None)
        if remarks or text.strip():
            said[p.key()] = {"remarks": [{"path": r.path, "row": r.row, "side": r.side, "said": r.said} for r in remarks], "text": text}
        try:
            system.made_private(self.path, json.dumps(said, indent=1) + "\n")
        except OSError:
            pass      # they stand in the window all the same


# ---- what is sent back -----------------------------------------------------------------------------

def review_of(p, verdict, text, remarks):
    """The review, as GitHub takes it: about the very commit that was looked at."""
    return {"commit_id": p.sha, "event": verdict, "body": text.strip(), "comments": [{"path": r.path, "line": r.row, "side": r.side, "body": r.said} for r in remarks]}


def review_line(p):
    return ["gh", "api", "--method", "POST", "repos/%s/pulls/%d/reviews" % (p.where, p.n), "--input", "-"]


def send_review(p, verdict, text, remarks):
    now = once_more(p)
    if now.sha != p.sha:
        raise Moved(now)
    pulls.gh(*review_line(p)[1:], data=json.dumps(review_of(p, verdict, text, remarks)))


class Moved(Wrong):
    """Something was added to it since it was looked at. `now` is it as it is."""

    def __init__(self, now):
        super().__init__("Something was added to it since you looked: it ends with %s now. Nothing was sent. Look at what is new first" % now.sha[:9])
        self.now = now


def merge_line(p, way, delete=False):
    """The line that merges it: only while it ends with the commit that was looked at, which GitHub itself holds to."""
    return ["gh", "pr", "merge", str(p.n), "--repo", p.where, way, "--match-head-commit", p.sha, *(["--delete-branch"] if delete else [])]


def before_merging(p, way, commits, named=()):
    """[Look] of what one would want to know before it is in. `named`: [(who names one of its commits, the commit)] of what is known here."""
    out = []

    def add(kind, said, where="", grave=False):
        out.append(looks.Look(kind, said, where, "", grave))
    for c in p.checks:
        if c.state in ("red", "runs"):
            add("a check that is red" if c.state == "red" else "a check that still runs", c.name, grave=c.state == "red")
    if p.decision == "CHANGES_REQUESTED":
        add("somebody asked for changes", "and did not take that back yet", grave=True)
    if p.draft:
        add("it is a draft", "who wrote it says that it is not done")
    m = looks.CREDIT.search(p.title + "\n" + p.body) or looks.OTHERS.search(p.title + "\n" + p.body)
    if m:
        add("a line that credits an AI, or names a co-author", "%s: the merge writes it into the history" % m[0].strip()[:120], "its text", True)
    for sha, title, body, _ in commits:
        m = looks.CREDIT.search(title + "\n" + body) or looks.OTHERS.search(body)
        if m:
            add("a line that credits an AI, or names a co-author", m[0].strip()[:160], sha[:9], True)
    if way != "--merge":
        for who, sha in named:
            add("a commit that somebody names", "%s names %s, which is not in %s after this: only a merge commit keeps it" % (who, sha[:9], p.base), grave=True)
    return sorted(out, key=lambda l: not l.grave)


def merge(p, way, delete=False):
    now = once_more(p)
    if now.sha != p.sha:
        raise Moved(now)
    pulls.gh(*merge_line(p, way, delete)[1:], seconds=300)


def in_words(said):
    """What GitHub says when it did not do it, for one who does not read that every day."""
    small = said.lower()
    if "your own pull request" in small:
        return "GitHub lets nobody take, or refuse, a pull request of their own. `Only say something` works."
    if "not mergeable" in small or "merge conflict" in small:
        return "It cannot be merged as it is: it and the branch changed the same places. Who wrote it brings the branch in first."
    if "base branch policy" in small or "required status" in small or "review is required" in small or "protected" in small:
        return "The branch's own rules hold it back: a check that has to be green, or somebody's yes that is missing."
    if "head branch was modified" in small or "match-head-commit" in small or "head commit" in small:
        return "Something was added to it at the last moment, so it was not merged. Look again."
    if "pull_request_review_thread.line" in small or "must be part of the diff" in small or "could not be resolved" in small:
        return "GitHub does not take a remark at one of these rows, as it is not in what changed."
    return "GitHub did not do it."
