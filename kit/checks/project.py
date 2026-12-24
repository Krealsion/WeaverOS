"""project: a piece's own project, made as docs/start.md says, word for word: it configures, and what `ctest` runs in
it is the piece's own.

    python kit/checks/project.py [--build]

With `--build` it is built too, which takes a minute or two, and its test is run. It needs no session. For the
CMakeLists.txt files, and the page.
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402

TEST = """#include "counter.cpp"
#include <zengine/rehearsal.hpp>

ZEN_TEST("a click counts") {
  zen::Rehearsal<Counter> game;
  game.click("Count one more");
  ZEN_CHECK(game.sees("Count: 1"));
}
"""


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--build", action="store_true")
    a = p.parse_args()
    c = trial.Check()
    with open(os.path.join(trial.REPO, "docs", "start.md"), encoding="utf-8") as f:
        page = f.read()
    files = {n: re.search(r"`%s`.*?:\n\n```\w+\n(.*?)```" % re.escape(n), page, re.S) for n in ("counter.cpp", "CMakeLists.txt")}
    c.that("the page has both files", all(files.values()), files)
    more = re.search(r"```cmake\n(enable_testing\(\)\n.*?)```", page, re.S)
    c.that("and says how a test is added", more, page[:0])
    if not (all(files.values()) and more):
        return c.done()
    folder = tempfile.mkdtemp(prefix="weaveros-project-check-")
    print("project: " + folder)
    made = files["CMakeLists.txt"].group(1).replace("${CMAKE_CURRENT_SOURCE_DIR}/../WeaverOS", trial.REPO.replace("\\", "/")) + "\n" + more.group(1)
    made = made.replace("\n\n", "\n\nenable_testing()\n", 1)  # as many have it, before anything else
    for name, words in (("counter.cpp", files["counter.cpp"].group(1)), ("CMakeLists.txt", made), ("test.cpp", TEST)):
        with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
            f.write(words)

    def run(*args):
        r = subprocess.run(args, cwd=folder, capture_output=True, text=True, encoding="utf-8", errors="replace")
        return r.returncode, r.stdout + r.stderr
    code, said = run("cmake", "-S", ".", "-B", "build")
    c.that("it configures", code == 0, said[-1500:])
    code, said = run("ctest", "--test-dir", "build", "-C", "Release", "-N")
    tests = re.findall(r"Test +#\d+: (\S+)", said)
    c.that("its tests are its own, and none of WeaverOS's or Zengine's", tests == ["test-counter"], said)
    if a.build:
        code, said = run("cmake", "--build", "build", "--config", "Release", "--parallel", "4", "--target", "counter", "test-counter")
        c.that("it builds", code == 0, said[-1500:])
        code, said = run("ctest", "--test-dir", "build", "-C", "Release", "--output-on-failure")
        c.that("and its tests pass", code == 0 and "100% tests passed" in said, said)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
