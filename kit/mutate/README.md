# kit/mutate: prove a case would catch a defect

A case that has never been seen to fail has not been shown to test anything. `mutate.py` first
builds and runs the case as it is, and refuses unless it is green; then puts one mutation into a
source file, builds, and expects the case to fail; then puts the file back, byte
for byte, builds again, and expects it to pass. The file is put back whatever happens.

Prerequisites: Python 3.10 or newer, a configured build tree.

```
python kit/mutate/mutate.py --file core/held/held.cpp --find "<some words of it>" --replace "<other words>" \
    --build "cmake --build build --config Release --target test-living-held" \
    --run "build/core/held/Release/test-living-held.exe" --logs build/logs/mutate
```

What to expect: two lines, `with the mutation: the case exited 1 (red, as it should)` and `put
back: the case exited 0 (green again)`, and exit 0. Exit 1: the mutation survived. Exit 2: the
file is back but the case is not green. Exit 3: it could not do what was asked (the text is not
there exactly once, the case is not green before, a build failed, the case could not be started).
Commands run without a shell, so a program's path may be written with `/` on Windows too. The builds' and runs' output is in `--logs`.

It waits two seconds and touches the file before the build that follows the restore: MSBuild
judges by time stamps, and a file put back in the same second as the mutant's build has twice been
taken for unchanged here, leaving the mutant's binary in place.

To reset: nothing; it leaves the source as it found it. The logs are the only thing it writes.
