"""pace: a second in a piece is a second, on a screen of any pace. No screen is needed: `--screen <n>` has the windows of a test
session wait as for one that shows so many pictures a second. For session/pace.hpp, whose own test does the same by numbers.
"""
CHECK = {"seconds": 40}

import os
import sys
import time

from trial import Check, Trial, own, system, until, where

TICKS = os.path.join(where.checks(), system.library("check-ticks"))


def seconds(s):
    """(what it shows, when that was)"""
    before = time.perf_counter()
    said = next((w for w in s.guest("read", "ticks").splitlines() if w.startswith("Seconds: ")), "Seconds: nan")
    return float(said.split(": ")[1]), (before + time.perf_counter()) / 2


def main():
    c, port = Check(), own.port()
    for rate in (0, 60, 75, 144):
        s = Trial("pace", port=port)
        try:
            s.start(*(["--screen", str(rate)] if rate else []))
            s.guest("load", "ticks", TICKS)
            until(lambda: seconds(s)[0] > 0.5, 10)  # noqa: B023
            shown, at = seconds(s)
            time.sleep(6)
            then, now = seconds(s)
            fast = (then - shown) / (now - at)
            c.that("%s it is %.3f s in a piece for each that goes by" % ("before a screen of %d pictures a second" % rate if rate else "with no screen", fast), 0.95 < fast < 1.05, fast)
        finally:
            s.stop()
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
