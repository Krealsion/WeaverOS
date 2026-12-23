"""test_logs: what logs.py holds of a log and shows of it, with no session and no terminal.

    python kit/log/test_logs.py
"""

import io
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "checks"))
import logs  # noqa: E402
import trial  # noqa: E402


def entries(first, last, words="words %d", by="ada"):
    return [{"n": n, "at": "2026-12-23 12:00:%02d" % (n % 60), "by": by, "words": words % n if "%d" in words else words, "trouble": False} for n in range(first, last + 1)]


def shown(v, width=60, height=10):
    return [r[0] for r in v.rows(width, height)]


def main():
    check = trial.Check()
    v = logs.View("")
    v.replace(entries(1, 50))
    check.that("it stands at the last", v.chosen()["n"] == 50 and "#50" in shown(v)[-1] and len(shown(v)) == 10, shown(v))
    v.later(entries(48, 60))
    check.that("what came is added once", v.numbers() == list(range(1, 61)), v.numbers()[-15:])
    v.later(entries(900, 910), passed=(61, 899))
    check.that("what was passed over is a row of its own", any("#61 to #899 passed over" in r for r in shown(v, 80, 12)), shown(v, 80, 12))
    for n in range(911, 9000, 100):
        v.later(entries(n, n + 99))
    check.that("so many are held and no more", len(v.all) <= 2000 and v.last() == 9010, len(v.all))
    v.follow, v.at = False, 0
    first = v.chosen()["n"]
    v.later(entries(9011, 9400))
    check.that("nothing is taken from under the one who reads the first", v.chosen()["n"] == first, v.chosen()["n"])
    v.replace(entries(500, 600))
    v.at = 0
    v.earlier(entries(300, 499))
    check.that("what was before is put before, and one stays where one was", v.numbers()[0] == 300 and v.chosen()["n"] == 500, v.chosen()["n"])

    v.replace(entries(1, 1, "first line\n\x1b[2Jcleared \u202eturned\x07\n" + "a long line " * 20, by="gr\x1bace"))
    line = shown(v)[0]
    check.that("another's words steer nothing", not any(c in line + "".join(v.whole(30, 40)[0] if setattr(v, "open", 0) is None else []) for c in "\x1b\x07\u202e"), line)
    rows, count = v.whole(30, 40)
    check.that("an entry is shown whole, in lines that fit", count > 9 and all(sum(map(logs.wide, r)) <= 30 for r in rows) and "cleared" in " ".join(rows), rows)
    check.that("a wide letter is never cut in two", logs.cut("\u65e5\u672c\u8a9e", 4) == "\u65e5\u2026" and logs.wrapped("\u65e5\u672c\u8a9e", 4) == ["\u65e5\u672c", "\u8a9e"], logs.wrapped("\u65e5\u672c\u8a9e", 4))

    # Two logs: what is late for one is not shown on the other.
    real, sys.stdout = sys.stdout, io.StringIO()
    try:
        s = logs.Logs("joshua", "", None, "")
        s.size = (80, 20)
        before = s.view
        s.press("tab")
        cleared = "\x1b[2J" in sys.stdout.getvalue().split("\x1b[3J")[-2]
        s.hears(("answer", before, "first", {"ok": True, "words": "", "next": 9, "entries": entries(1, 9, "of the shared one")}))
        s.hears(("answer", before, "later", {"ok": False, "words": "of the shared one, refused"}))
        sys.stdout.truncate(0)
        s.draw()
        screen = sys.stdout.getvalue()
    finally:
        sys.stdout = real
    check.that("an answer that is late is not shown on the other log", "JOSHUA'S OWN LOG" in screen and "of the shared one" not in screen and cleared, screen[:300])
    real, sys.stdout = sys.stdout, io.StringIO()
    try:
        s = logs.Logs("joshua", "", None, "")
        s.size = (80, 20)
        s.takes("\x1b[")
        held = s.keys
        s.takes("B/ab\x7f\u00e9")
    finally:
        sys.stdout = real
    check.that("a key that comes in two parts is one", held == "\x1b[" and s.typing == "find" and s.typed == "a\u00e9", (held, s.typing, s.typed))
    return check.done()


if __name__ == "__main__":
    sys.exit(main())
