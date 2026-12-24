"""Words on their way to a screen: made harmless, measured in cells, cut and wrapped; and times, said shortly."""
import datetime
import difflib
import re
import time
import unicodedata

STEERS = ("Cc", "Cf", "Cs", "Co", "Cn", "Zl", "Zp")   # what would steer a screen, hide, or turn letters round
# What shows nothing though it counts as a letter or a mark: joiners, selectors, fillers, an empty cell of Braille.
UNSEEN = re.compile("[\u034f\u115f\u1160\u17b4\u17b5\u180b-\u180f\u2800\u3164\ufe00-\ufe0d\uffa0\U000e0000-\U000e0fff]")
MOST_ON_TOP = 2                                        # so many marks may stand on one letter


def plain(words, lines=False):
    """Another's words with nothing in them that steers a screen. With `lines`, ends of lines are left."""
    words = str(words)
    if words.isascii() and words.isprintable():
        return words
    out, on_top = [], 0
    for c in words.replace("\r\n", "\n"):
        if c == "\n":
            out.append("\n" if lines else " ")
        elif c == "\t":
            out.append("    ")
        elif " " <= c <= "~":
            out.append(c)
        elif c in "\ufe0e\ufe0f":
            continue   # asks for another look of the letter before it, of which terminals differ in width
        elif unicodedata.category(c) in STEERS or UNSEEN.match(c):
            out.append("\u00b7")
        elif unicodedata.combining(c) or unicodedata.category(c) in ("Mn", "Me"):
            on_top += 1
            if on_top <= MOST_ON_TOP and out:
                out.append(c)
            continue
        else:
            out.append(c)
        on_top = 0
    return "".join(out)


def wide(c):
    """How many cells a letter takes: 0 when it stands on the one before, 1, or 2."""
    if c < "\u0300":
        return 1
    if unicodedata.combining(c) or unicodedata.category(c) in ("Mn", "Me"):
        return 0
    return 2 if unicodedata.east_asian_width(c) in "WF" else 1


def cells(words):
    return len(words) if words.isascii() else sum(map(wide, words))


def cut(words, most):
    """As much as fits, with a sign when that is not all."""
    if most <= 0:
        return ""
    if cells(words) <= most:
        return words
    if words.isascii():
        return words[:most - 1] + "\u2026"
    out, n = [], 0
    for c in words:
        w = wide(c)
        if n + w > most - 1:
            break
        out.append(c)
        n += w
    return "".join(out) + "\u2026"


def end_of(words, most):
    """The end of it, as much as fits, with a sign before it when that is not all: for a path."""
    if cells(words) <= most:
        return words
    n, i = 1, len(words)
    while i > 0 and n + wide(words[i - 1]) <= most:
        i -= 1
        n += wide(words[i])
    return "\u2026" + words[i:] if most > 0 else ""


def ends_of(words, most, last=6):
    """Its beginning and its last letters, when it does not fit: for names that differ at their end."""
    if cells(words) <= most or most < last + 4 or not words.isascii():
        return cut(words, most)
    return words[:most - last - 1] + "\u2026" + words[-last:]


def wrapped(words, most, after=""):
    """Its lines, none wider than `most` cells, broken between words where there are any. Those that go on begin with
    `after`."""
    return [line for _, line in wraps(words, most, after)]


def wraps(words, most, after=""):
    """The same, each line with where it begins in the words: [(its first letter's place, the line)]."""
    most, out, first = max(most, 4), [], 0
    for line in words.split("\n"):
        begin, at, end, narrow = "", 0, len(line), line.isascii()   # it is gone through once, however long it is
        while True:
            room, i = most - len(begin), at
            if narrow:
                i = min(at + room, end)
            else:
                while i < end and room >= (w := wide(line[i])):
                    room, i = room - w, i + 1
            if i == end:
                break
            space = line.rfind(" ", at, i + 1)
            i = space if space - at > most // 3 else max(i, at + 1)
            out.append((first + at, begin + line[at:i]))
            while i < end and line[i] == " ":
                i += 1
            at, begin = i, after
        out.append((first + at, begin + line[at:]))
        first += len(line) + 1
    return out


def pieces(words, most):
    """All of it, spaces too, in pieces of at most so many cells."""
    out, begin, n = [], 0, 0
    for i, c in enumerate(words):
        w = wide(c)
        if n + w > most:
            out.append(words[begin:i])
            begin, n = i, 0
        n += w
    return out + [words[begin:]]


def differences(was, to, around=2):
    """[(kind, words)] of what changed between two texts, kind being "+", "-", "@" or " "."""
    lines = list(difflib.unified_diff(was.splitlines(), to.splitlines(), lineterm="", n=around))[2:]   # the first two are its head
    return [("@", l) if l[0] == "@" else (l[0], l[1:]) for l in lines]


# ---- times -----------------------------------------------------------------------------------------

def lasted(seconds):
    """How long, in as few letters as say it."""
    s = max(int(seconds), 0)
    if s < 60:
        return "%d s" % s
    if s < 3600:
        return "%d min" % (s // 60)
    if s < 48 * 3600:
        return "%d h %02d" % (s // 3600, s % 3600 // 60)
    return "%d days" % (s // 86400)


def clock(at, now=None):
    """When it was: the time of day; with the day, when that was not today nor in this night."""
    if not at:
        return ""
    now = time.time() if now is None else now
    t, n = time.localtime(at), time.localtime(now)
    if t[:3] == n[:3] or 0 <= now - at < 12 * 3600:
        return time.strftime("%H:%M", t)
    if 0 < now - at < 6 * 86400:
        return time.strftime("%a %H:%M", t)
    return time.strftime("%d %b" if t[0] == n[0] else "%Y-%m-%d", t).lstrip("0")


def moment(words):
    """The time that a program wrote down, as seconds: `2026-12-23 23:10:05` as this machine's own, or with a zone;
    0 when it is no time, or none that this machine can say."""
    words = str(words or "").strip().replace("T", " ")
    try:
        if words.endswith("Z"):
            words = words[:-1] + "+00:00"
        at = datetime.datetime.fromisoformat(words).timestamp()
        time.localtime(at)
        return at
    except (ValueError, OverflowError, OSError):
        return 0.0


def size(n):
    """So many bytes, as one says it."""
    return many(n, "byte") if n < 1000 else "%d KB" % round(n / 1000) if n < 999500 else "%.1f MB" % (n / 1e6)


def many(n, one, more=None):
    return "%d %s" % (n, one if n == 1 else more or one + "s")


def one_of(name, known):
    """A name as it is written where it belongs, whatever capitals it has here; "" when none is it. `known` is [(name, whether that
    one is there now)]: of two that differ in capitals alone, the one that is there, and then the one that is written just so."""
    return max(((here, other == name, other) for other, here in known if other.casefold() == name.casefold()), default=(0, 0, ""))[2]
