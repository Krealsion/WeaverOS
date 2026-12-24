# Contributing

**Code from outside waits for now.** The terms on which WeaverOS takes somebody else's code are not
set yet, and until they are, no pull request from outside is merged. An issue is welcome today: what
broke, what was hard to find, what you would want.

WeaverOS works by the same rules as Loom, and
[Loom's guide](https://github.com/Krealsion/Loom/blob/main/CONTRIBUTING.md) gives the reasons for them.

## Build and test

```powershell
cmake -S . -B build
```
```powershell
cmake --build build --config Release --parallel
```
```powershell
ctest --test-dir build -C Release --output-on-failure
```

`ctest` runs the libraries' own small cases, what a line typed in the terminal means and what the dialog's
buttons mean, and nothing else. What
matters most is in the checks, which you run yourself. Each starts a session of its own, in a fresh home
and with no windows, tries it end to end, and says at its top which files it is for. They can run side by
side:

| Check | What it tries |
|---|---|
| `kit/checks/minimal.py` | a session with nothing in it, set up as a newcomer would |
| `kit/checks/approvals.py` | that only the person decides what runs |
| `kit/checks/whose.py` | whose an answer is, and what it covers |
| `kit/checks/kept.py` | that what is kept stays kept, and a home is one session's |
| `kit/checks/kept_up.py` | the keeper and `weaveros.py`: a piece that crashes, a program that cannot be put in place, one that never gets going |
| `kit/checks/setup.py` | [the setup](docs/setup.md), against homes that are empty, half set up and broken, each in its own way; and `setup.cmd`, with Python and without. Build `weaveros-ship` first |
| `kit/checks/ship.py` | the folder that is handed out, as a stranger has it: with no Python to be found, from its first questions to a newer one in its place. Build `weaveros-ship` first |
| `kit/checks/boxed.py` | a piece in Loom's box: what it is let say, what it cannot do, that it is told what day it is, and that what it asks the session for is no way around that. Build `boxed-piece-box` and `check-piece-box` first, with a [wasi-sdk](docs/start.md#hand-a-piece-to-somebody) |
| `kit/checks/named.py` | that the weave that brought the session down is named, whatever way it did |
| `kit/checks/files.py` | a piece's pictures and sounds as whoever makes it changes them, native and boxed, watched and not. Build `boxed-piece-box` first, or it tries the native one alone |
| `kit/checks/words.py` | what the guest tool and the session answer to a line that is wrong: what is wrong with it, and what to type |
| `kit/checks/project.py` | a piece's own project, as [starting out](docs/start.md) has it and as `weaveros.py new` makes it, and a library that a piece stands on. `--build` builds them too |
| `kit/checks/apps.py` | whole lives of applications in the terminal's words, boxed and native: put in, upgraded, refused, closed, taken back and out; the session ended before each change to the disk; and .zips that are broken or mean harm. Build `boxed-piece-box` first |
| `kit/checks/new_core.py` | a new core put into a running session, and one that cannot be loaded |
| `kit/checks/stand_ins.py` | that one weave cannot use what is another's |
| `kit/checks/letters.py`, `lock.py` | the mail and the lock |
| `kit/checks/dialog.py` | the session's real dialog, on a desktop that is not shown: Enter decides nothing, its buttons do, and it goes when root decides |
| `kit/checks/asking.py` | the dialog on Linux: under X11 and on Wayland, on displays that no screen shows ([`unseen.py`](kit/checks/unseen.py) says what they need), by real presses; at double size, with a screen that is off, and with none. `approvals.py --on wayland` answers so too |
| `kit/checks/gnome.py` | the terminal and the dialog on GNOME itself, without a screen: which has the keyboard, and what may come forward |
| `kit/checks/root.py` | root: who is let in, what a line does before and after Enter, what each may say, and every way it closes. `root_by_hand.py` is the same with Windows' own prompt, for a person to do |
| `kit/checks/passes.py` | a guest from another Windows account, and that a secret that was changed ends at once |
| `kit/checks/accounts.py` | on Linux, by root: what a session keeps from two other accounts, which it makes and takes away |
| `kit/checks/terminal.py` | the terminal, from its first questions on, in real windows that no screen shows: what a line sends, a preview that changed, the logs, a hold |
| `kit/checks/programs.py` | text programs in its tabs and windows, and `logs`; the same screens compared with a real console of Windows', letter for letter. What is Linux's needs WSL with `htop`, `vim`, `less` and `nano` |
| `kit/checks/programs_linux.py` | the same on Linux, by real keys, under X11 and with `--on wayland`; the same screens compared with `tmux`; what a tab started when the terminal is ended or killed. It wants `htop`, `vim`, `less`, `nano`, `tmux`, `xclip`, `wtype` and `wl-clipboard`. `terminal.py` runs there too, on Wayland with `WEAVEROS_CHECK_ON=wayland` |
| `kit/mcp/test_docs.py`, `test_house.py`, `kit/wake/test_wake.py`, `kit/log/test_logs.py`, `kit/setup/test_setup.py` | the parts that need no session |

`kit/mcp/test_mcp.py` and `test_universe.py` want a session of yours to try against; each says which.

On [Linux](docs/linux.md) there is one kind of build in a folder, so `cmake -S . -B build -G Ninja`, `cmake --build build`
and `ctest --test-dir build` do, and these checks run there: `minimal`, `approvals`, `whose`, `kept`, `kept_up`, `named`,
`boxed`, `files`, `words`, `apps`, `new_core`, `asking`, `terminal`, `programs_linux`, `gnome`, `stand_ins`, `letters`, `lock`, `passes`, and the parts that need no session. A change to
what the session or its keeper asks of the system has a half for each, in the files that end in `_windows.cpp` and
`_linux.cpp`, and is run on both.

`ctest` finds what reads memory that is not its own in a build folder made for that:

```powershell
cmake -S . -B build-memory -DZENGINE_ASAN=ON
```

To build with a Loom or a Zengine of your own, write `weaveros.local.json` beside `weaveros.json`. Git
leaves it alone, and it wins for what it names:

```json
{"zengine": {"from": "path", "path": "../zengine"}}
```

## What a change shows

A test that failed first and passes now, for a fault; what you ran, at which commit and with which
compiler, for anything. A message shape that changes gets a new version: a program that hears the old
one would otherwise hear nothing, and nobody would say so.
