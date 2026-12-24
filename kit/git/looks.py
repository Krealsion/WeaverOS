"""looks: what one would want to know before commits are sent, as what is sent is not taken back.

Every commit that would go is looked at, not only the last: what one of them put in and a later one took out is sent with them.
Only rows that were put in are read. What is found says where it stands; a secret itself is never shown, nor kept."""
import math
import os
import re
import socket

from repository import Wrong, shown_address

MOST_READ = 200 << 20       # letters of changes that are read
LARGE, TOO_LARGE = 5 << 20, 100 << 20      # GitHub takes no file over 100 MB
MOST_EACH = 200             # of one kind, that are held

SECRETS = [(name, re.compile(form)) for name, form in (
    ("a private key", r"-----BEGIN (?:[A-Z0-9]+ )*PRIVATE KEY(?: BLOCK)?-----|PuTTY-User-Key-File-\d"),
    ("a key of Amazon's", r"\b(?:AKIA|ASIA)[0-9A-Z]{16}\b"),
    ("a token of GitHub's", r"\b(?:gh[pousr]_[A-Za-z0-9]{36,}|github_pat_[A-Za-z0-9_]{60,})\b"),
    ("a token of GitLab's", r"\bglpat-[A-Za-z0-9_-]{20,}"),
    ("a token of Slack's", r"\bxox[abeoprs]-[A-Za-z0-9-]{10,}|hooks\.slack\.com/services/T\w+/B\w+/\w{20,}"),
    ("a webhook of Discord's", r"discord(?:app)?\.com/api/webhooks/\d+/[\w-]{40,}"),
    ("a key of Google's", r"\bAIza[0-9A-Za-z_-]{35}\b"),
    ("a key of Anthropic's", r"\bsk-ant-[A-Za-z0-9_-]{20,}"),
    ("a key of OpenAI's", r"\bsk-(?:proj-|svcacct-)?[A-Za-z0-9_-]{40,}"),
    ("a key of Stripe's", r"\b[rs]k_live_[A-Za-z0-9]{20,}"),
    ("a token of npm's", r"\bnpm_[A-Za-z0-9]{36}\b"),
    ("a token of PyPI's", r"\bpypi-AgEI[A-Za-z0-9_-]{40,}"),
    ("a signed token", r"\beyJ[A-Za-z0-9_-]{10,}\.eyJ[A-Za-z0-9_-]{10,}\.[A-Za-z0-9_-]{10,}"),
    ("a key of Azure's", r"AccountKey=[A-Za-z0-9+/=]{40,}"),
    ("a name and a password in an address", r"\b[a-z][a-z0-9+.-]*://[^\s:/@\"'<>{}$()\[\]?*\\]+:(?!\*|x{3}|<|\$|%s|\{|pass|secret|token)[^\s/@\"'<>{}$()\[\]?*\\]{6,}@\w"),
)]
NAMED = re.compile(r"(?i)(?:secret|token|passw(?:or)?d|pwd|api[_-]?key|access[_-]?key|credential|client[_-]?secret)[\w-]*[\"']?\s*[:=]\s*[\"']([^\"'\s]{12,200})[\"']")
MADE_UP = re.compile(r"(?i)secret-of|example|placeholder|dummy|sample|changeme|change-me|your|xxx|\.\.\.|\$\{|\{\{|%s|<|test|fake|hunter2|correct.horse|0000|1234567")
KEY_FILES = re.compile(r"(?i)(?:^|/)(?:id_(?:rsa|dsa|ecdsa|ed25519)|\.env(?:\.(?!example|sample|template)\w+)?|\.netrc|\.git-credentials|\.pgpass|\.npmrc|\.pypirc|credentials(?:\.json)?|"
                       r"secrets?\.(?:json|ya?ml|toml|txt)|guests\.json|[^/]+\.(?:pem|key|pfx|p12|jks|keystore|kdbx|ppk|asc|pass))$")
MACHINES = r"claude|anthropic|copilot|chatgpt|openai|codex|gemini|cursor(?:agent)?|devin|aider|windsurf|\bgpt\b|\bllm\b|\bai\b"
CREDIT = re.compile(r"(?im)^\s*(?:(?:co-authored-by|assisted-by|generated-by|co-developed-by)\s*:.*(?:%s).*|\W*(?:generated|co-written|written|made|created|authored)\s+(?:with|by|using)\s+\[?(?:%s).*|.*generated with \[claude code\].*|.*claude\.com/claude-code.*|.*cursor\.com/(?:agents/|background-agent).*|<!--.*CURSOR_AGENT_PR_BODY_BEGIN.*|(?:claude|copilot|codex|cursor|gemini|chatgpt)-session\s*:.*|.*\bnoreply@anthropic\.com\b.*|.*\bclaude\.ai/code/.*)$" % (MACHINES, MACHINES))
OTHERS = re.compile(r"(?im)^\s*co-(?:authored|developed)-by\s*:.*$")
IN_WORDS = re.compile(r"(?i)[a-z]+(?:[-_.][a-z]+)*(?:[-_.][a-z]{0,3}\d{1,4})?(?:[-_.][a-z]+)*")      # `the-first-of-the-two-names-1`: words, and no lot
HALF = re.compile(r"(?i)^(?:fixup!|squash!|amend!|wip\b|temp\b|tmp\b)")
CONFLICT = re.compile(r"^(?:<{7} |>{7} |={7}$)")
OF_WINDOWS = {"windows", "program files", "program files (x86)", "programdata", "users", "perflogs", "$recycle.bin", "system volume information", "recovery", "documents and settings", "msys64", "temp"}
PATH = re.compile(r"(?<![A-Za-z0-9])([A-Za-z]):(?:\\\\|[\\/])([^\\/\s\"'`<>|:*?;,()\[\]{}]+)(?:\\\\|[\\/])([^\\/\s\"'`<>|:*?;,()\[\]{}]+)")
HOME = re.compile(r"/(?:home|Users)/([a-z_][\w.-]*)/")


class Look:
    """One thing to look at. `grave`: what should hardly ever be sent."""
    __slots__ = ("kind", "words", "where", "commit", "grave", "times")

    def __init__(self, kind, words, where="", commit="", grave=False):
        self.kind, self.words, self.where, self.commit, self.grave, self.times = kind, words, where, commit, grave, 1


def much(words):
    """How little can be guessed of a letter of it: under 3 for words, over 3.5 for what was drawn by lot."""
    return -sum(n / len(words) * math.log2(n / len(words)) for n in (words.count(c) for c in set(words))) if words else 0.0


def hidden(words):
    """Enough of a secret to find it by, and no more."""
    return words[:4] + "\u2026" + " (%d letters)" % len(words)


class ThisPC:
    """What of a row tells of this PC: folders that are really here, and its name."""

    def __init__(self):
        name = os.environ.get("COMPUTERNAME") or socket.gethostname().split(".")[0]
        self.name = re.compile(r"(?i)(?<![\w-])%s(?![\w-])" % re.escape(name)) if len(name) > 5 and name.lower() not in ("localhost", "desktop", "laptop", "windows") else None
        self.seen = {}
        try:
            self.homes = set(os.listdir("/home")) if os.name != "nt" else set()
        except OSError:
            self.homes = set()

    def there(self, drive, first, second):
        """Whether such a folder is here. What every Windows has is no sign of this one."""
        key = drive.lower(), first.lower(), second.lower()
        if key not in self.seen:
            special = first.lower() in OF_WINDOWS and not (first.lower() == "users" and second.lower() not in ("public", "default", "all users", "default user"))
            self.seen[key] = os.name == "nt" and drive.lower() == "c" and not special and os.path.isdir("%s:/%s/%s" % key)
        return self.seen[key]

    def in_row(self, row):
        """What of it tells of this PC, or ""."""
        if ":" in row:
            for m in PATH.finditer(row):
                if self.there(*m.groups()):
                    return m[0]
        if self.homes and "/home/" in row:
            m = next((m for m in HOME.finditer(row) if m[1] in self.homes), None)
            if m:
                return m[0]
        m = self.name and self.name.search(row)
        return m[0] if m else ""


def secret_in(row):
    """(what it is, the secret) in a row, or None."""
    for name, form in SECRETS:
        m = form.search(row)
        if m:
            return name, m[0]
    m = NAMED.search(row)
    if m and not MADE_UP.search(m[1]) and not IN_WORDS.fullmatch(m[1]) and much(m[1]) > 3.4 and re.search(r"\d", m[1]) and re.search(r"[A-Za-z]", m[1]) and not re.search(r"[(){}]|::|->", m[1]):
        return "what looks like a secret", m[1]
    return None


def read_rows(rows, pc, add, stop=lambda: False):
    """Goes through a change, row by row as git writes it, and adds what is found. Whether that was all of it; None when it was stopped."""
    path = commit = ""
    row_n = left = 0      # `left`: rows of this place that are still to come, whatever they look like
    for row in rows:
        if row is None:
            return False
        if stop():
            return None
        first = row[:1]
        if left > 0 and first in "+-":
            left -= 1
            if first == "-":
                continue
        elif first == "\x01":
            commit, path = row[1:], ""
        elif row.startswith(("+++ ", "--- ")) and not row.startswith(("+++ b/", "--- a/")) and row[4:] != "/dev/null" and not row[4:].startswith('"'):
            continue
        elif row.startswith("+++ "):
            path = row[6:].rstrip("\t").strip('"') if row[4:] != "/dev/null" else ""
            m = path and KEY_FILES.search(path)
            if m:
                add("a file that is called like one of keys", path, path, commit, True, key=path)
            continue
        elif first == "@":
            m = re.search(r"^@@ -\d+(?:,(\d+))? \+(\d+)(?:,(\d+))? @@", row) or re.search(r"()\+(\d+)(?:,(\d+))? @@", row)
            row_n, left = int(m[2]) - 1 if m else 0, sum(int(n if n is not None else 1) for n in (m[1], m[3])) if m and m[1] != "" else 0
            continue
        if first == "+" and path or first == " " and path and row[1:2] == "+":
            row_n += 1
            words, where = row[1:20000], "%s:%d" % (path, row_n)
            s = secret_in(words)
            if s:
                add(s[0], hidden(s[1]), where, commit, True, key=(path, s[1]))
            here = pc.in_row(words)
            if here:
                add("a path or the name of this PC", here, where, commit, key=(path, here))
            if CONFLICT.match(words) and not path.endswith((".md", ".rst", ".txt")):
                add("a merge that is not done", words[:40], where, commit, True, key=(path, "conflict"))
    return True


def gathered():
    """({what it is known by: Look}, the function that adds one). Of each kind so many are held and no more."""
    found, count = {}, {}

    def add(kind, words, where="", commit="", grave=False, key=None):
        key = kind, key or (words, where)
        if key in found:
            found[key].times += 1
        else:
            count[kind] = count.get(kind, 0) + 1
            if count[kind] <= MOST_EACH:
                found[key] = Look(kind, words, where, commit, grave)
            elif count[kind] == MOST_EACH + 1:
                found[kind, "more"] = Look(kind, "and more of these")
    return found, add


def in_change(change, pc=None):
    """[Look] of one change that is not committed yet."""
    found, add = gathered()
    read_rows(change.split("\n"), pc or ThisPC(), add)
    return sorted(found.values(), key=lambda f: not f.grave)


def is_me(mail, name, me):
    """Whether a commit is the person's, by its mail: one of theirs, or the one that GitHub writes for what they do on its pages."""
    mail = mail.lower()
    m = re.fullmatch(r"(?:\d+\+)?([\w-]+)@users\.noreply\.github\.com", mail)
    return mail in me or bool(m) and m[1] == name.lower()


def through(repository, me, pc=None, stop=lambda: False):
    """[Look] of all commits that `repository` would send, the gravest first. `me`: {the mails of the person's}, small."""
    pc, (found, add) = pc or ThisPC(), gathered()
    have = repository.have()
    for c in repository.commits:
        m = CREDIT.search(c.title + "\n" + c.words)
        if m:
            add("a line that credits an AI", m[0].strip()[:160], commit=c.sha, key=c.sha)
        elif OTHERS.search(c.words):
            add("a line that names another author", OTHERS.search(c.words)[0].strip()[:160], commit=c.sha, key=c.sha)
        for name, mail, how in ((c.author, c.mail, "written"), (c.by, c.by_mail, "committed")):
            if me and not is_me(mail, repository.setting("user.name"), me) and not (how == "committed" and mail.lower() == "noreply@github.com"):      # by GitHub's own button
                add("another author than you", "%s by %s <%s>" % (how, name, mail), commit=c.sha, key=(name, mail, how))
        if HALF.search(c.title):
            add("a commit that says it is not done", c.title, commit=c.sha, key=c.sha)
    whole = read_rows(repository.patch(have, MOST_READ), pc, add, stop)
    if whole is None:
        return []
    for size, path in repository.larger(have, LARGE):
        add("a file that GitHub does not take" if size > TOO_LARGE else "a large file", "%s, %d MB" % (path, size >> 20), path, grave=size > TOO_LARGE)
    if not whole:
        add("not all of it was looked at", "there is more than %d MB of changes, and only so much was read" % (MOST_READ >> 20))
    return sorted(found.values(), key=lambda f: not f.grave)


def links(repository, all_, at=None, way=()):
    """Every commit of another that this one names, and that those name in their turn, however deep:
    [(the repositories that have that commit here, the commit, where it is named, the way there)]."""
    out, names = [], repository.names(at)
    for sha, where in names.items():
        having = [r for r in all_ if not r.wrong and r.sha and r.inside != repository.inside and r not in way and r.known(sha)]
        if having:
            out.append((having, sha, where, way))
            out += links(having[0], all_, sha, (*way, having[0]))
    return out


def named(repository, all_, picked):
    """What has to be there before this one: ([the repositories that go before it], [Look] of each link that would lead nowhere).
    `picked`: those that are sent in the same go."""
    first, found = [], []
    try:
        for having, sha, where, way in links(repository, all_):
            if any(r.has_there(sha) for r in having):
                continue
            along = next((r for r in having if r in picked and r.in_it(sha)), None)
            if along:
                if along not in first:
                    first.append(along)
                continue
            other = having[0]
            why = "it is not on the branch that goes, %s" % (other.branch or "as it stands on none") if other in picked else "%s is not among what you send" % other.name
            by = "" if not way else ", which %s names," % way[-1].name
            found.append(Look("a commit that nobody else can get", "%s of %s%s is not at %s yet: %s" % (sha[:9], other.name, by, shown_address(other.address) or "any place", why),
                              where if not way else "%s: %s" % (way[-1].name, where), grave=True))
    except Wrong as e:
        return first, [*found, Look("what it is built with was not looked at", str(e))]
    return first, found


def in_order(picked, first):
    """Those that are picked, each after what it needs: [repository]. `first`: {repository: those before it}."""
    out, way = [], []

    def add(r):
        if r in out or r in way:
            return
        way.append(r)
        for before in first.get(r, ()):
            if before in picked:
                add(before)
        way.remove(r)
        out.append(r)
    for r in picked:
        add(r)
    return out
