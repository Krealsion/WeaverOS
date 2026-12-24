# Trying WeaverOS

## Summary

This page is for whoever changes WeaverOS, a person or an agent. One command tries all of it on your PC, beside a
session of yours that goes on: what is compiled, and each check of `kit/`, which sets up a session of its own and uses it
from outside. The page says what you type and what you see, what to do when something is red, and how to write a check.

## Try all of it

From the folder of your clone:

```powershell
python weaveros.py test --build
```

It builds what was changed, and runs everything that can be run on this system, side by side, in a few minutes. Then
it says what matters:

```text
WeaverOS 630fe0a and 2 changed files, Loom d783686, Zengine 6b16a72; Windows 10.0.26300, Python 3.15.2
red: root.door, after 9 s
by itself: root.door
RED       root.door   (9 s, and red by itself too)
            who runs at Medium is turned away, and told nothing (saw: ('QXJT', []))
          its log: C:\src\WeaverOS\build\test\2026-12-24-031702-4120\root.door.txt
          its folder: C:\Users\ada\AppData\Local\Temp\weaveros-test-k7pa5xhz\root.door
not run   root_by_hand: a person does it, by `python kit/checks/root_by_hand.py`
74 of 75 held (1310 things tried), 1 red, 1 not run, in 3 min 12 s
```

| You type | It does |
|---|---|
| `python weaveros.py test` | the same with what is built already |
| `... --only root,kept` | those alone; `root.door` is one part of one, and a word that no check is called by stands for all with it in their name |
| `... --again` | what was red the last time, and nothing else |
| `... --list` | nothing: it says what there is, and what each is for |
| `python kit/checks/root.py door` | that one, with every line it says as it comes |

It ends with 0 when all that was run held, 1 when something is red, 2 when the line was wrong, 3 when nothing could be
tried, and 4 when something was [unsteady](#what-is-red-and-then-is-not). `--json` says all of it for a program.

**Nothing of yours is touched.** Each check has a home, a folder for its files and ports that are its own, and nothing of
your environment but what the system and the compilers need. Its windows are on a desktop that is not shown. Two runs can
go side by side, also in two clones. When it ends, or you end it with Ctrl+C, so does all that it started, and no other
program.

## What was tried

The first line says it: the commit of each of the three sources, how many files are not as that commit has them, and
the system. When the build is older than the source nothing is tried, as that would say nothing of what you changed:

```text
weaveros test: nothing was tried, as it would say nothing of this source.
  the session, its keeper and the terminal: built from another source than the one that is here now
`python weaveros.py test --build` builds first; that is quick where there is little to do.
```

What was not run is said too, with why. These are not on every PC:

- **The box.** Its checks take a wasi-sdk, which you [give to the build once](start.md#hand-a-piece-to-somebody):
  `cmake -S . -B build "-DLIVING_WASI_SDK=C:\src\wasi-sdk-34.0-x86_64-windows"`.
- **Linux' programs in the terminal** take WSL with `htop`, `vim`, `less` and `nano` in it.
- **The dialog and the terminal on Linux** take displays that no screen shows: `sudo apt install xvfb openbox xdotool xinput
  imagemagick x11-utils x11-xserver-utils xclip` for X11, and `sudo apt install sway grim wtype wl-clipboard` for Wayland.
  What runs in the terminal's tabs there is `htop`, `vim`, `less`, `nano` and `tmux`. GNOME itself is tried where
  `gnome-shell` and `python3-gi` are.
- **Other accounts on Linux** take root, as three of them are made and taken away again: `sudo python3 kit/checks/accounts.py`.
- **Root's window behind Windows' own prompt** takes a person. After a change to root, do it: it is a minute.

## When something is red

Read its log first: each line of the check stands there, and after a line that is red what was seen in its place. Its
folder has the homes of its sessions as they were, with their `session.log`, until your next run. Then run it alone, by its
file, and see it say so again.

### What is red, and then is not

What is red is run once more by itself. When it holds then, it is called **unsteady**. That is no green: the check waits in
the wrong way, or the program does something wrong when a PC is busy, and only you can say which. This tries one twenty
times, and says how often it was red:

```powershell
python weaveros.py test --only terminal.lines --rounds 20
```

What is waited for is given six times what it takes on a PC with nothing else to do. A line of the log that begins with
`late` says what took longer than it should. Where the PC was not busy, something became slow. One that begins with `vain`
says what never came, though nothing was red for it: the check waits for the wrong thing there.

## Write a check

A check is one file in `kit/checks`, and is found there: no list has to be changed. This is a whole one:

```python
"""greeting: a session says who is in it. Run it after changing what `status` says."""
CHECK = {"seconds": 10}

import sys

from trial import Check, Trial


def main():
    c, s = Check(), Trial("greeting")
    try:
        c.that("the session starts", s.start())
        c.that("it says who is in it", "guests connected: ada" in s.guest("status"), s.guest("status"))
    finally:
        s.stop()
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
```

`CHECK` says what the runner has to know: `seconds`, which it takes at most on a PC with nothing else to do; `needs`, for
what may not be there; and `parts`, for what can go side by side. `kit/checks/own.py` has them all at its top.

- **Take nothing by a name you chose.** `own.port()`, `own.folder(name)` and `own.hotkey()` give what nobody else has. A
  pipe, a program that you look for or a window's title gets something of the folder's name into it.
- **Wait for what is to come, and never for a time.** `until(test, seconds)` goes on as soon as it is there. What must
  not come has `own.stays(test, seconds)`. Where a guest says something to the session, `trial.settled` ends once all that
  it set in motion is done.
- **See it red.** Write it before the mend, or break the program once where the check looks: [`kit/mutate`](../kit/mutate/README.md)
  does that, and puts it back.

The small cases that are compiled stand beside what they try, as `test_*.cpp`, and are run with the rest. A check of
[memory](../CONTRIBUTING.md#memory) has a build of its own.

## On Linux

The same command runs what is there on Linux, and says of the rest that it is about Windows. A change to what the session
or its keeper asks of the system has a half for each, in the files that end in `_windows.cpp` and `_linux.cpp`, and is
tried on both.

## On GitHub

`.github/workflows/test.yml` types the same line on a Windows and on a Linux that nobody watches. `--lacks wsl,person` names
what is missing there. What cannot be run for want of anything else is red, so that nothing is passed over in silence when
their machines change.

## Closing summary

You should now be able to do the following:

- Try all of WeaverOS, or one part of it, and say which commits and which build you tried.
- Find what a red check saw, and the home it saw it in.
- Tell a fault from a busy PC, and not take the one for the other.
- Write a check that can run beside all the others.
