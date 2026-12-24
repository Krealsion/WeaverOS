# Contributing

**Code from outside waits for now.** The terms on which WeaverOS takes somebody else's code are not
set yet, and until they are, no pull request from outside is merged. An issue is welcome today: what
broke, what was hard to find, what you would want.

WeaverOS works by the same rules as Loom, and
[Loom's guide](https://github.com/Krealsion/Loom/blob/main/CONTRIBUTING.md) gives the reasons for them.

## Build and test

You need Windows 11 with the C++ tools of Visual Studio 2026, or [Linux](docs/linux.md); CMake 4.2 or newer, Git, and
Python 3.10 or newer. From the folder of your clone:

```powershell
python weaveros.py test --build
```

That builds it and tries all of it, in sessions of its own and beside yours, and says in a few lines what is red and where
its log is. `--only <names>` runs some, `--again` what was red, and `--list` says what there is and what each is for.
[Trying WeaverOS](docs/testing.md) has the rest: what to do when something is red, and how a check is written.

The first configure fetches Loom and Zengine at the commits in `weaveros.json`. The checks of the box take a
[wasi-sdk](docs/start.md#hand-a-piece-to-somebody); without one they are said not to be run.

### Memory

What reads memory that is not its own may well pass every test. When your change is about what lives how long, run the
compiled cases once more in a build that finds it:

```powershell
cmake -S . -B build-memory -DZENGINE_ASAN=ON
```
```powershell
cmake --build build-memory --config Release --parallel
```
```powershell
ctest --test-dir build-memory -C Release --output-on-failure
```

### Your own Loom or Zengine

To build with a Loom or a Zengine of your own, write `weaveros.local.json` beside `weaveros.json`. Git
leaves it alone, and it wins for what it names:

```json
{"zengine": {"from": "path", "path": "../zengine"}}
```

## What a change shows

A test that failed first and passes now, for a fault; what you ran, at which commit and with which
compiler, for anything. A message shape that changes gets a new version: a program that hears the old
one would otherwise hear nothing, and nobody would say so.
