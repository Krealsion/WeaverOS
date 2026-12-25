"""pulls: pull requests on GitHub, by its own tool `gh`, which has the person's own sign-in: no password and no token is seen here. Where
it is not there, or nobody is signed in to it, the branch is sent all the same, and GitHub's own page does the rest."""
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import time
import urllib.parse

from repository import Repository, Wrong, shown_address, system

LONGEST = 6000      # of an address that a browser is given


class NoTool(Wrong):
    """There is no gh here."""


class NotSignedIn(Wrong):
    """gh is here, and nobody is signed in to it."""


def program():
    """gh, as a line begins: the one that `needs` fetched, or the system's. A check has a stand-in, which is a Python file."""
    stand_in = os.environ.get("WEAVEROS_CHECK_GH")
    if stand_in:
        return [sys.executable, "-B", stand_in]
    data = os.environ.get("WEAVEROS_DATA") or os.path.join(os.path.expanduser("~"), ".weaveros")
    ours = sorted(glob.glob(os.path.join(glob.escape(data), "tools", "gh-*", "bin", "gh.exe" if system.WINDOWS else "gh")))
    found = ours[-1] if ours else shutil.which("gh") or next((p for p in [os.path.expandvars(r"%ProgramFiles%\GitHub CLI\gh.exe")] if system.WINDOWS and os.path.isfile(p)), "")
    if not found:
        raise NoTool("GitHub's own tool, gh, is not here. `needs git` in the terminal gets it")
    return [found]


def gh(*words, data=None, seconds=120):
    """What gh says, or Wrong. It asks nothing: who is not signed in is told so."""
    env = {**os.environ, "GH_PROMPT_DISABLED": "1", "GH_NO_UPDATE_NOTIFIER": "1", "NO_COLOR": "1", "GH_PAGER": "cat", "GIT_TERMINAL_PROMPT": "0", "CLICOLOR": "0"}
    try:
        r = subprocess.run([*program(), *words], input=(data or "").encode("utf-8", "replace"), capture_output=True, timeout=seconds, env=env, **system.NO_WINDOW)
    except subprocess.TimeoutExpired:
        raise Wrong("gh gave no answer within %d s" % seconds)
    except OSError as e:
        raise Wrong("gh did not start: %s" % e)
    out, wrong = r.stdout.decode("utf-8", "replace"), r.stderr.decode("utf-8", "replace").strip()
    if r.returncode:
        if re.search(r"gh auth login|not logged in|authentication required|HTTP 401", wrong + out, re.I):
            raise NotSignedIn("nobody is signed in to gh. `gh auth login` does that once, with your browser")
        raise Wrong(wrong or out.strip() or "gh ended with %d" % r.returncode)
    return out


def ready():
    """Why gh does nothing here, or ""."""
    try:
        gh("auth", "status", "--hostname", "github.com", seconds=30)
        return ""
    except NoTool as e:
        return str(e)
    except Wrong as e:
        return str(e) if isinstance(e, NotSignedIn) else "nobody is signed in to gh. `gh auth login` does that once, with your browser"


def place(r):
    """`Krealsion/Loom` of a repository that goes to GitHub, by its address, or by the one that stands in it where git is told to go
    another way there; "" of any other."""
    return place_of(r, r.remote, r.address)


def place_of(r, remote, *addresses):
    """The same of one of its remotes."""
    for address in (*addresses, r.setting("remote.%s.pushurl" % remote), r.setting("remote.%s.url" % remote)):
        m = re.match(r"github\.com/([\w.-]+/[\w.-]+)$", shown_address(address))
        if m:
            return m[1]
    return ""


def main_there(r):
    """The branch that the other side calls its main one."""
    said = r.git("ls-remote", "--symref", "--", r.place, "HEAD", seconds=45)
    m = re.search(r"^ref: refs/heads/(\S+)\s+HEAD", said, re.M)
    return m[1] if m else "main"


def of_main(r, base=""):
    """(the repository looked at anew, the branch there that it would go into, the commits that are not in that yet)."""
    new = Repository(r.folder).look()
    new.aim(r.remote)
    new.count()
    new.ask(time.time())
    if new.not_asked:
        raise Wrong("%s could not be asked what it has: %s" % (shown_address(r.address), new.not_asked.splitlines()[-1]))
    into = base or main_there(new)
    if into not in new.heads:
        raise Wrong("there is no branch %s at %s yet. The first commits go there by `push` itself" % (into, shown_address(r.address)))
    if not new.known(new.heads[into]):
        new.git("fetch", "--no-tags", "--no-recurse-submodules", "--", new.place, "refs/heads/" + into, seconds=300)
    return new, into, new.between([new.heads[into]], new.sha)


def slug(title):
    """A name for a branch, of a title."""
    words = re.findall(r"[a-z0-9]+", title.lower())
    return "-".join(words[:6]) or "a-change"


# ---- opening one -----------------------------------------------------------------------------------

def template(r):
    """What the project wants every pull request to begin with."""
    for page in (".github/pull_request_template.md", ".github/PULL_REQUEST_TEMPLATE.md", "PULL_REQUEST_TEMPLATE.md", "pull_request_template.md", "docs/pull_request_template.md"):
        try:
            return r.git("show", "%s:%s" % (r.sha, page)).strip("\n") + "\n"
        except Wrong:
            continue
    return ""


def outbox():
    """The folder in which an agent of the person's lays things for them: config.txt names it. "" where none is named."""
    data = os.environ.get("WEAVEROS_DATA") or os.path.join(os.path.expanduser("~"), ".weaveros")
    try:
        with open(os.path.join(data, "config.txt"), encoding="utf-8-sig", errors="replace") as f:
            named = re.findall(r"(?m)^[ \t]*outbox[ \t]*=[ \t]*(.*?)[ \t]*$", f.read())
    except OSError:
        return ""
    return named[-1].strip('"') if named else ""


def lies(r):
    """(a title, a text, the commit that they were written for) of what lies ready for this repository, or None: an agent wrote it into
    the outbox, at `pull-requests/<the repository's name at GitHub>.md`. "# The title" is its first row, "for <the commit>" the next one
    that is not empty; what follows is the text."""
    if not outbox() or not place(r):
        return None
    try:
        with open(os.path.join(outbox(), "pull-requests", place(r).split("/")[-1] + ".md"), encoding="utf-8-sig", errors="replace") as f:
            words = f.read(65536).replace("\r", "")
    except (OSError, ValueError):
        return None
    m = re.match(r"\s*#[ \t]+(\S.*)\n\s*for[ \t]+([0-9a-f]{7,40})[ \t]*\n(.*)", words, re.S)
    return (" ".join(m[1].split()), m[3].strip("\n") + "\n", m[2]) if m else None


def laid(r):
    """The title and the text of it, when they were written for just the commit that goes: one from another time is never taken by itself."""
    there = lies(r)
    return there[:2] if there and r.sha.startswith(there[2]) else None


def begun(r, commits):
    """(a title, a text) to begin with: what lies ready for it; the words of the one commit, when there is but one; and else nothing, but for
    what the project wants every text to begin with. A list of the commits is no beginning: they stand under it by themselves."""
    if not commits:
        return "", ""
    if there := laid(r):
        return there
    start = template(r)
    return (commits[0].title, (start + "\n" if start else "") + commits[0].words) if len(commits) == 1 else ("", start)


def line_of(where, base, branch, title, draft):
    """The line that opens it; its text goes in by the standard input."""
    return ["gh", "pr", "create", "--repo", where, "--base", base, "--head", branch, "--title", title, "--body-file", "-", *(["--draft"] if draft else [])]


def page_of(where, base, branch, title="", words=""):
    """GitHub's own page for a new one, with the title and the text in it as far as an address may be long."""
    at = "https://github.com/%s/compare/%s...%s?expand=1" % (where, urllib.parse.quote(base, safe="/"), urllib.parse.quote(branch, safe="/"))
    for more in ({"title": title, "body": words}, {"title": title}):
        whole = at + "".join("&%s=%s" % (k, urllib.parse.quote(v, safe="")) for k, v in more.items() if v)
        if len(whole) <= LONGEST:
            return whole
    return at


def open_one(where, base, branch, title, words, draft):
    """Opens it, by gh. Its address."""
    try:
        said = gh(*line_of(where, base, branch, title, draft)[1:], data=words)
    except (NoTool, NotSignedIn):
        raise
    except Wrong as e:
        there = re.search(r"already exists:?\s*(https://\S+)", str(e))
        if there:
            return there[1]
        raise
    m = re.search(r"https://github\.com/\S+/pull/\d+", said)
    if not m:
        raise Wrong("gh said nothing of an address: %s" % said.strip()[:300])
    return m[0]


def said_as_json(text):
    try:
        return json.loads(text)
    except (ValueError, RecursionError) as e:
        raise Wrong("what gh said cannot be read: %s" % e)
