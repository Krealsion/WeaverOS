# Contributing

## Summary

This page is for whoever changes WeaverOS itself, a person or an agent: where things are, how it is built and tried, what to do when something is red,
how a check is written, and how a release is made. To make an application you need none of it: [building applications](docs/start.md) is the page for that.

**Code from outside waits for now.** The terms on which WeaverOS takes somebody else's code are not set yet, and until they are, no pull request
from outside is merged. An issue is welcome today: what broke, what was hard to find, what you would want.

WeaverOS works by the same rules as Loom, and [Loom's guide](https://github.com/Krealsion/Loom/blob/main/CONTRIBUTING.md) gives the reasons for them.

## Where things are

| Folder | What is in it |
|---|---|
| `terminal` | the window one works at |
| `session` | the session's program, which applications live in, and the question it asks |
| `keeper`, `ask` | what keeps the session up; the question's window on Linux |
| [`core`](core/README.md) | the small libraries these are made of |
| [`kit`](kit/README.md) | what a guest reaches the session with, the git windows, the options, the helpers and all checks |
| `prompts` | the parts an agent's prompt is put together from |
| [`help`](help/README.md) | what `help` teaches: its quests, an entry for each word, and the garden in its practice rooms |
| `applications` | the list of places where applications are to be had |
| `release` | what makes the files that are handed out |
| `weaveros.json` | which Loom and which Zengine it is built with |
| `talk`, `reports`, `wishes`, `drafts` | empty: where agents that build in one clone write to each other |

`python weaveros.py --help` lists the rest of what is typed in a clone.

## Build and try all of it

[The setup](docs/setup.md#from-a-clone) gets what building takes. Then:

```powershell
python weaveros.py test --build
```

It builds what was changed, and runs everything that can be run on this system, side by side, in sessions of its own beside yours. Then it says what matters:

```text
WeaverOS 630fe0a and 2 changed files, Loom d783686, Zengine 6b16a72; Windows 10.0.26300, Python 3.15.2
RED       root.door   (9 s, and red by itself too)
            who runs at Medium is turned away, and told nothing (saw: ('QXJT', []))
          its log: C:\src\WeaverOS\build\test\2026-12-24-031702-4120\root.door.txt
not run   root_by_hand: a person does it, by `python kit/checks/root_by_hand.py`
74 of 75 held (1310 things tried), 1 red, 1 not run, in 3 min 12 s
```

| You type | It does |
|---|---|
| `python weaveros.py test` | the same with what is built already |
| `... --only root,kept` | those alone; `root.door` is one part of one, and a word that no check is called by stands for all with it in their name |
| `... --again` | what was red the last time, and nothing else |
| `... --list` | nothing: it says what there is, and what each is for |
| `... --only terminal.lines --rounds 20` | one twenty times, and says how often it was red |

It ends with 0 when all that was run held, 1 when something is red, 2 when the line was wrong, 3 when nothing could be tried, as when the build is older than the source, and 4 when something
was unsteady. **Nothing of yours is touched**: each check has a home, files and ports of its own, and its windows are on a desktop that is not shown. On Linux the same command runs what is there.

What was not run is said too, with why:

- **The box**, and the folder that is handed out, take a wasi-sdk, given to the build once: `cmake -S . -B build "-DLIVING_WASI_SDK=C:\Users\ada\.weaveros\tools\wasi-sdk-34"`, which is where `needs applications` puts it.
- **Linux' programs in the terminal** take WSL with `htop`, `vim`, `less` and `nano` in it.
- **Windows on Linux** take displays that no screen shows: `sudo apt install xvfb openbox xdotool xinput imagemagick x11-utils x11-xserver-utils xclip tesseract-ocr` for X11, and
  `sudo apt install sway grim wtype wl-clipboard` for Wayland. GNOME itself is tried where `gnome-shell` and `python3-gi` are.
- **Other accounts on Linux** take root: `sudo python3 kit/checks/accounts.py`.
- **Root's window behind Windows' own prompt** takes a person, and a minute, after a change to root.

### On the real screen, once, before a release

`python kit/checks/takeover.py` says what it would do with your mouse and your keyboard, asks for a word, and counts down; `--says` only says it. Then a hand goes through the walks in a WeaverOS of its own,
while you watch. Any key and any movement of yours ends it at once. A person begins it, by hand: started by a program or an agent it ends there. On Windows it has not been run yet.

### Ask the source

`python weaveros.py map who Session::place` says who comes to that function, `map cost terminal/program.hpp` what a change to that file has compiled and begun anew, and
[its page](kit/map/README.md) what else it can be asked. It builds nothing, and answers from the text and from what your last build left.

### When something is red

Read its log first: each line of the check stands there, and after a line that is red what was seen in its place. Its folder has the homes of its sessions as they were, until your
next run. Then run it alone, by its file, as `python kit/checks/root.py door`, and see it say so again.

What is red is run once more by itself. When it holds then, it is called **unsteady**. That is no green: the check waits in the wrong way, or the program does something wrong when a PC is busy, and
only you can say which.

### Write a check

A check is one file in `kit/checks`, and is found there. This is a whole one:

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

`CHECK` says what the runner has to know; `kit/checks/own.py` has it all at its top.

- **Take nothing by a name you chose.** `own.port()`, `own.folder(name)` and `own.hotkey()` give what nobody else has.
- **Wait for what is to come, and never for a time.** `until(test, seconds)` goes on as soon as it is there. What must not come has `own.stays(test, seconds)`.
- **See it red.** Write it before the mend, or break the program once where the check looks: [`kit/mutate`](kit/mutate/README.md) does that, and puts it back.

- **Let a hand do it that is as clumsy as a person's**, where a person's hand will. `kit/checks/hand.py` has three: they aim at the words on the picture and miss by a little, slip while they press, and
  type with keys that overlap. What each of them does comes out of a seed, so a red round is played again by its two words: `WEAVEROS_HANDS` and `WEAVEROS_HAND_SEEDS` in the
  environment, `unsure` and `9` say, and then `python weaveros.py test --only hands.word --show`. When a hand misses, that is no fault. When it was on the thing and nothing came of it, that is one.

The small cases that are compiled stand beside what they try, as `test_*.cpp`, and are run with the rest. When your change is about what lives how long, run them once more in a build that finds what
reads memory that is not its own: `cmake -S . -B build-memory -DZENGINE_ASAN=ON`, `cmake --build build-memory --config Release --parallel`, `ctest --test-dir build-memory -C Release`.

### Your own Loom or Zengine

Write `weaveros.local.json` beside `weaveros.json`. Git leaves it alone, and it wins for what it names:

```json
{"zengine": {"from": "path", "path": "../zengine"}}
```

## What a change shows

A test that failed first and passes now, for a fault; what you ran, at which commit and with which compiler, for anything. A message shape that changes gets a new version: a program that hears the
old one would otherwise hear nothing, and nobody would say so. A page that a change makes false is mended with it: `python kit/book.py write` for [what `help` shows](help/README.md), `kit/checks/pages.py` holds the links and the words in the pages, and
[`kit/options.json`](docs/options.md#add-an-option) those of what can be set. What help runs, it runs in [a practice room](docs/room.md). After a push, `.github/workflows/test.yml` runs the same on machines of GitHub's.

## Say what is new

[`CHANGELOG.md`](CHANGELOG.md) is what people read: `update` shows each of them the rows that they do not have yet, and the page of a release is made of it. **A commit that changes something
that a person notices brings its row along**, under `## Not released yet`, whoever wrote it, an agent too:

```markdown
## Not released yet

### New

- **`Ctrl+F` finds a letter.** By any words that it has.

### Better

### Mended
```

- **New** is what was not there, **Better** what was there and goes another way now, **Mended** what was wrong.
- The sentence in bold stands alone where there is little room. It says what somebody can do now, or what no longer happens to them, and not what was done to the source.
- A row is one line, however long. A mend of something that was never released needs none.
- `python weaveros.py changes` shows what stands there, and which commits change what a person has before them and say nothing. The checks hold how it is written.

## Make a release

`python weaveros.py release` makes all that is handed out, in `dist`, from commits and from nothing else. It publishes nothing.

1. **The version** is in `CMakeLists.txt`, in the line `project(weaveros VERSION ...`. Give it a new one. `python weaveros.py changes close 0.2.0` gives it to what is not released yet in `CHANGELOG.md`, too. Commit both.
2. **The commits that `weaveros.json` names** have to be where others can fetch them: `push` in the terminal sends Loom, Zengine and WeaverOS in the right order.
3. **What it takes**: [Inno Setup 7](https://jrsoftware.org/isdl.php), a wasi-sdk, and a clone of the tutorial, `first-steps`, beside this one. This says what stands in the way, and makes nothing:

   ```powershell
   python weaveros.py release --look --tutorial ..\first-steps --wasi %USERPROFILE%\.weaveros\tools\wasi-sdk-34
   ```

4. **For Linux**, with WSL, some five minutes: `python release/linux/fresh_linux.py build --new --to linux-dist`, from the same commit: `release` looks.
5. **All of it**: the same line without `--look`, and with `--linux linux-dist`. It builds from nothing, runs the checks, puts in what it made on a desktop that nobody sees, and starts it.
   What does not hold gets no `SHA256SUMS`. With `--tests ran` it goes by the last run of all checks in this clone, when that was of these commits, and takes some ten minutes.
6. **Look at it as a friend does**: open the installer on a PC that has never seen WeaverOS, and read `dist\RELEASE-NOTES.md`, which is made of `release/notes.md` and of what `CHANGELOG.md` says of this version.
7. **Put it on GitHub as a draft**, which nobody else sees: `gh release create v0.2.0 (Get-ChildItem dist\* -Exclude RELEASE-NOTES.md).FullName --draft --title "WeaverOS 0.2.0" --notes-file dist\RELEASE-NOTES.md`.
   Read its page there, and press `Publish release`. Then `releases/latest` in the README leads to it, the tag `v0.2.0` is made, and `update` has it for everybody. **`CHANGELOG.md` and `SHA256SUMS` have to be among its files:** out of them `update` knows what there is, and says what is new.

**Should WeaverOS ever move to another account on GitHub**, a version that is still in the old one has to carry the new account's number first (`weaveros_account` in `core/places/places.hpp`). `update` takes nothing from an account
that it does not know, so nobody would get past the last one there.

An application in `applications/places.json` is shown to nobody on their first evening while its row says `"soon": true`. Take that away once its
repository is public. The picture beside its name is `applications/<name>.png`, 8 to 5.

## Closing summary

You should now be able to do the following:

- Try all of WeaverOS, or one part of it, and say which commits you tried.
- Find what a red check saw, and tell a fault from a busy PC.
- Write a check that can run beside all the others.
- Make a release, and say what of it is published and when.
