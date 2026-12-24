"""ctest: the small cases that are compiled: of the libraries, of what a line typed in the terminal means, of the cells it
shows and of what the dialog's buttons mean.
"""
CHECK = {"seconds": 60}

import os
import subprocess
import sys
import xml.etree.ElementTree as xml

import own


def main():
    c, said = own.Check(), os.path.join(own.folder("ctest"), "said.xml")
    r = subprocess.run(["ctest", "--test-dir", os.path.join(own.REPO, "build"), "-C", "Release", "--no-tests=error", "--output-on-failure", "--parallel", "4", "--output-junit", said],
                       capture_output=True, text=True, encoding="utf-8", errors="replace")
    if not os.path.exists(said):
        c.that("ctest ran", False, r.stdout + r.stderr)
        return c.done()
    for each in xml.parse(said).getroot().iter("testcase"):
        c.that(each.get("name"), each.get("status") == "run", "%s: %s" % (each.get("status"), (each.findtext("system-out") or "")[-1500:]))
    c.that("and ctest itself says so", (r.returncode == 0) == (c.failed == 0), r.stdout[-600:] + r.stderr)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
