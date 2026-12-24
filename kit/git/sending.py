"""sending: what `push` does, as the very lines of git, and the doing of it after a yes.

A line sends one commit, by its number, to one branch, by its name. So nothing goes along that came since, no tag and no other branch,
and git refuses it when something newer is there. There is no way to send by force, and `line_of` lets none through."""
import os
import re
import shutil
import subprocess

import pulls
from repository import SIGN_IN, Repository, SignIn, Wrong, environment, git, shown_address, system

NOT_FROM_HERE = ("-f", "--force", "--mirror", "--delete", "-d", "--tags", "--all", "--branches", "--prune", "--follow-tags")
HOURS = 3600


def as_typed(words):
    """A line as one would type it."""
    return " ".join('"%s"' % w if not w or any(c in w for c in " &()'`$;") else w for w in words)


class Step:
    """One repository's part of it."""

    def __init__(self, repository, after=()):
        r = self.repository = repository
        self.after = list(after)      # those that have to be there before it
        self.what = (r.branch, r.sha, r.remote, tuple(r.addresses), r.to, r.now)
        # As it is shown and said yes to: the repository itself may be looked at anew meanwhile.
        self.fresh, self.commits, self.files, self.loose, self.unasked = r.fresh, list(r.commits), list(r.files), len(r.loose), r.heads is None
        self.addresses, self.to, self.now, self.sha = list(r.addresses), r.to, r.now, r.sha
        self.line = line_of(r)
        self.then = ["git", "-C", r.folder, "branch", "--set-upstream-to=%s/%s" % (r.remote, r.to), r.branch] if r.setting("branch.%s.merge" % r.branch) == "" and r.place == r.remote else None
        self.state, self.said, self.began, self.ended = "waits", "", 0.0, 0.0      # waits, goes, sent, there, failed, sign-in, not tried

    def name(self):
        return self.repository.name


def cannot(r):
    """Why this one is not sent as it stands, or ""."""
    if r.wrong:
        return r.wrong
    if not r.sha:
        return "there is no commit in it yet"
    if not r.branch:
        return "it stands on a commit and not on a branch, and only a branch is sent"
    if r.holds:
        return "%s is not finished in it: finish it first" % r.holds
    if not r.remotes:
        return "it has no place to go to yet: no remote is named in it. `m` says how one is made"
    if not r.remote:
        return "it has %d places to go to (%s), and none is said for this branch: `t` chooses one of them, and `m` says how one is made on GitHub" % (len(r.remotes), ", ".join(r.remotes))
    if r.mirror:
        return "its remote is set up as a mirror, for which git sends everything there is, by force. That is not done from here"
    if r.missing:
        return "there is no repository at %s yet, or you may not see it. `m` says how one is made; it goes on by itself once it is there" % shown_address(r.address)
    if r.behind:
        n = "something newer is" if r.behind < 0 else "%d newer commit%s" % (r.behind, " is" if r.behind == 1 else "s are")
        return "%s there that you do not have here: bring that in first, and look again with `r`" % n
    if not r.commits:
        return "all of it is there already" + (", on another branch" if r.fresh else "")
    return ""


def homeless(r):
    """Whether it has no place to go to where others could be, so that one says how it is made."""
    return bool(r.sha) and not r.wrong and (not r.remotes or r.missing or not r.remote)


def making(r):
    """How a place for it is made on GitHub: [(what it does, the line)]. Who may see it is the person's to choose, so both stand there."""
    at = pulls.place(r)
    name = at or re.sub(r"[^\w.-]", "-", r.name)
    more = "" if at else " --source %s --remote %s" % (as_typed([r.folder]), "origin" if "origin" not in r.remotes else "github")
    return [("Private: you see it, and whom you let in", "gh repo create %s --private%s" % (name, more)), ("Public: everybody sees it, and what was seen is not taken back", "gh repo create %s --public%s" % (name, more))]


def mend(r):
    """The line that would help one that cannot be sent, to be typed by the person; or ""."""
    words = None
    if r.wrong or not r.sha:
        pass
    elif not r.branch:
        words = ["switch", "-c", "<a name for the branch>"]
    elif r.holds:
        words = ["status"]
    elif not r.remotes:
        words = ["remote", "add", "origin", "<the address of one that is there already>"]
    elif r.behind and not r.loose:
        words = ["pull", "--rebase" if r.commits else "--ff-only"]
    elif r.behind:
        words = ["pull", "--rebase", "--autostash"] if r.commits else ["pull", "--ff-only"]
    return "git -C %s %s" % (as_typed([r.folder]), " ".join(words)) if words else ""


def line_of(r):
    """The line that sends it. An AssertionError is a fault of this program."""
    line = ["git", "-C", r.folder, "push", "--no-follow-tags", "--recurse-submodules=no", r.remote, "%s:refs/heads/%s" % (r.sha, r.to)]
    assert len(r.sha) in (40, 64) and not r.remote.startswith("-") and not any(w in NOT_FROM_HERE or w.startswith(("+", "--force")) for w in line[3:]), line
    return line


def moved(step, now):
    """Looks at it anew, here and there; what is another than was shown, in words, or ""."""
    old, r = step.repository, Repository(step.repository.folder).look()
    if r.wrong:
        return r.wrong
    if old.remote != r.remote:      # it was chosen in the window
        r.aim(old.remote)
        r.count()
    if old.to != r.to:              # and so was the name there
        r.name_there(old.to)
    if not step.unasked:
        r.ask(now)
        if r.not_asked:
            return "%s could not be asked again: %s" % (shown_address(r.address), r.not_asked.splitlines()[-1])
    names = ("the branch that you are on", "the last commit", "the remote", "the address of the remote", "the branch there", "what is there")
    what = [n for n, a, b in zip(names, step.what, (r.branch, r.sha, r.remote, tuple(r.addresses), r.to, r.now)) if a != b]
    if r.sha == step.what[1] == r.now:
        return "there"
    return " and ".join(what) + (" is" if len(what) == 1 else " are") + " another than when you looked" if what else ""


def in_words(said):
    """What git, or the other side, says when it did not take it, for one who does not read that every day."""
    small = said.lower()
    if "fetch first" in small or "non-fast-forward" in small or "stale info" in small:
        return "Something newer is there now, so nothing was sent."
    if "gh013" in small or "push protection" in small or "secret" in small and "push" in small:
        return "GitHub found a secret in it, and takes none. Nothing was sent."
    if "protected branch" in small or "gh006" in small or "pull request" in small and "must be" in small:
        return "That branch is protected there: it takes changes by a pull request. Nothing was sent. `o` in the list opens one."
    if "gh001" in small or "large files" in small or "exceeds" in small and "size" in small:
        return "A file in it is larger than GitHub takes. Nothing was sent."
    if "repository not found" in small or "does not appear to be a git repository" in small or "http 404" in small:
        return "There is no such repository there, or you may not see it as who you are signed in as."
    if "403" in small or "write access" in small or "permission to" in small:
        return "You are signed in as somebody who may not write there."
    if "could not resolve host" in small or "unable to access" in small or "could not read from remote" in small or "timed out" in small or "connection" in small:
        return "It could not be reached."
    if "pre-push" in small or "hook" in small:
        return "A hook refused it."
    if "pre-receive" in small or "remote rejected" in small:
        return "The other side refused it."
    return "Git did not do it."


def send(step, line=None):
    """One of them, now. Sets its state and what was said."""
    r = step.repository
    try:
        program = shutil.which("git")
        done = subprocess.run([program, *(line or step.line)[1:]], stdin=subprocess.DEVNULL, capture_output=True, timeout=6 * HOURS, env=environment(own_ssh=r.setting("core.sshcommand")), **system.NO_WINDOW)
        said = (done.stderr + b"\n" + done.stdout).decode("utf-8", "replace").strip()
    except (OSError, subprocess.TimeoutExpired) as e:
        step.state, step.said = "failed", str(e)
        return step
    if done.returncode:
        step.state, step.said = "sign-in" if SIGN_IN.search(said) else "failed", said
        return step
    step.state, step.said = "sent", ""
    return after(step)


def after(step):
    """What the other side says that it has, now that git says it is there; and the branch learns where it goes."""
    r = step.repository
    try:
        has = r.git("ls-remote", "--heads", "--", r.place, "refs/heads/" + r.to, seconds=45).split("\t")[0]
        if has != r.sha:
            step.said += "It has %s there now: somebody else sent something right after." % (has[:9] or "nothing")
    except SignIn:
        pass
    except Wrong as e:
        step.said += "\nIt could not be asked afterwards: %s" % e
    if step.then:
        try:
            git(r.folder, *step.then[3:])
        except Wrong as e:
            step.said += "\nThe branch did not learn where it goes: %s" % e
    return step


def go(steps, now, tell=lambda: None, stop=lambda: False, there=()):
    """All of them, one after another; `tell` is called whenever something is another. Before the first, all are looked at anew:
    what is another than was shown, {step: words}, is given back, and nothing was sent. `there`: others that went before."""
    changed = {}
    for s in steps:
        what = moved(s, now())
        if what == "there":
            s.state = "there"
        elif what:
            changed[s] = what
    if changed:
        return changed
    for s in steps:
        if s.state != "waits":
            continue
        missing = [b for b in {*steps, *there} if b.repository in s.after and b.state not in ("sent", "there")]
        if missing:
            s.state, s.said = "not tried", "%s has to be there before it, and is not" % " and ".join(b.name() for b in missing)
        elif stop():
            s.state, s.said = "not tried", "you stopped it before this one"
        else:
            s.state, s.began = "goes", now()
            tell()
            send(s)
            s.ended = now()
        tell()
    return {}


def by_hand(step):
    """The same line for the terminal itself, where git asks for the sign-in: (the program and its words, its surroundings)."""
    return [shutil.which("git"), *step.line[1:]], environment(asks=True)
