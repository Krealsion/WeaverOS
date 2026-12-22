#!/usr/bin/env python3
"""Prove a case would catch a defect: put a mutation into a source file, build, expect the case to
fail; put the file back, build, expect it to pass again. The file is always put back, byte for
byte, whatever happens.

  python kit/mutate/mutate.py --file core/held/held.cpp \
      --find "<some words of it>" --replace "<other words>" \
      --build "cmake --build build --config Release --target test-living-held" \
      --run "build/core/held/Release/test-living-held.exe"

Exit codes: 0 red with the mutation and green again without it; 1 the mutation survived (the case
passed with it); 2 the file was put back but the case is not green again; 3 the tool could not do
what was asked (the text is not there exactly once, the build failed, ...).

Why it waits: MSBuild decides what to rebuild by time stamps, and a file put back within the same
second as the mutant's build can be taken for unchanged, leaving the mutant's binary in place. So
before the build that follows the restore it waits two seconds and touches the file.
"""
import argparse
import os
import shlex
import subprocess
import sys
import time


def words_of(command):
    """The command as a list, its program's path in this system's spelling. No shell runs it: on
    Windows cmd reads `build/x.exe` as `build` with a switch, and its "not recognized" would look
    like a red case."""
    words = shlex.split(command)
    if words and (os.sep in words[0] or "/" in words[0]):
        words[0] = os.path.normpath(words[0])
    return words


def run(command, log):
    with open(log, "w", encoding="utf-8", errors="replace") as out:
        try:
            return subprocess.run(words_of(command), stdout=out, stderr=subprocess.STDOUT).returncode
        except OSError as e:
            out.write(f"could not be started: {e}\n")
            return None


def tail(log, n=8):
    try:
        with open(log, encoding="utf-8", errors="replace") as f:
            return "".join(f.readlines()[-n:])
    except OSError:
        return ""


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--file", required=True, help="the source file to mutate")
    a.add_argument("--find", required=True, help="text that occurs exactly once in it")
    a.add_argument("--replace", required=True, help="what to put in its place")
    a.add_argument("--build", required=True, help="the command that builds what the case runs")
    a.add_argument("--run", required=True, help="the command that runs the case; 0 is green")
    a.add_argument("--logs", default=".", help="folder for mutant-build.log, mutant-run.log, ...")
    o = a.parse_args()

    os.makedirs(o.logs, exist_ok=True)
    log = lambda name: os.path.join(o.logs, name)
    with open(o.file, "rb") as f:
        original = f.read()
    find, replace = o.find.encode(), o.replace.encode()
    if original.count(find) != 1:
        print(f"refused: the text occurs {original.count(find)} times in {o.file}, not once")
        return 3

    # The case has to run, and pass, before a mutation can say anything.
    if run(o.build, log("before-build.log")) != 0:
        print("refused: it does not build as it is\n" + tail(log("before-build.log")))
        return 3
    before = run(o.run, log("before-run.log"))
    if before != 0:
        print(f"refused: the case is not green before the mutation (exit {before})\n" + tail(log("before-run.log")))
        return 3

    verdict = 3
    try:
        with open(o.file, "wb") as f:
            f.write(original.replace(find, replace))
        if run(o.build, log("mutant-build.log")) != 0:
            print("refused: the mutant did not build; a mutation must compile to say anything\n" + tail(log("mutant-build.log")))
            return 3
        red = run(o.run, log("mutant-run.log"))
        if red is None:
            print("refused: the case could not be started with the mutation\n" + tail(log("mutant-run.log")))
            return 3
        print(f"with the mutation: the case exited {red}" + (" (red, as it should)" if red else " (green: the mutation SURVIVED)"))
        if red:
            print(tail(log("mutant-run.log"), 4), end="")
        verdict = 0 if red else 1
    finally:
        with open(o.file, "wb") as f:
            f.write(original)
    time.sleep(2)
    os.utime(o.file, None)
    with open(o.file, "rb") as f:
        if f.read() != original:
            print(f"FAILED: {o.file} is not as it was")
            return 3
    if run(o.build, log("restored-build.log")) != 0:
        print("FAILED: the restored file does not build\n" + tail(log("restored-build.log")))
        return 2
    green = run(o.run, log("restored-run.log"))
    print(f"put back: the case exited {green}" + (" (green again)" if green == 0 else " (NOT green)"))
    if green:
        return 2
    return verdict


if __name__ == "__main__":
    sys.exit(main())
