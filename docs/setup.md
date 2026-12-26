# Setting it up from its source, and what it wants from outside

## Summary

With an installer, or with the .zip, WeaverOS is ready as it is, and wants nothing from outside. This page is for two more things. It takes you from a
clone of its source to a WeaverOS that runs. And it says which programs of others are wanted for more than that, such as an agent, the git windows or
applications of your own, and how one word gets them. What the setup says when something is wrong stands here too, for a clone and for what was
installed.

## From a clone

Open `setup.cmd`, with a double-click; in PowerShell `python weaveros.py setup` is the same, on Linux `python3 weaveros.py setup`. It looks at what is there, and shows it as a list:

```text
WeaverOS: what is here

  ✓  This PC       Windows 11, 64-bit
  ✓  Python        3.15.2
  ○  Compiler      none is here
  ✓  CMake         4.5.1
  ✓  Sources       to be had
  ○  Programs      not built yet
  ○  Your name     not said yet
  ·  An agent      none yet, and none is needed
```

Then it goes through what is missing. For each it says what that is for and what it would do about it, with the very line where it runs one, and **does nothing before
you answer**: Enter does it, `s` passes it by, `q` ends. You can end it at any point and run it again: it remembers nothing, looks anew, and goes on from what it finds.
Once all is there it says what to try first. The program to open is `build\weaveros\weaveros.exe`.

For a script, or for who knows what they want: `python weaveros.py install` does the same without a question, `python weaveros.py check` only looks, and ends with 1 when
something is not as it should be. `update` in the terminal shows [what is newer](terminal.md#a-newer-weaveros), and also what you changed or pulled yourself. It builds that, and puts it in the running session's
place once you allow it. Everything comes back with what it kept, and a new core that cannot be loaded gives way to the one before it.

`--home <folder>` has it look at another session's home, and `--listen <port>` names the port of one that has none yet; without, that is the first free one from 7766.

## What it wants from outside

`needs` in WeaverOS's terminal shows it, and gets what is missing; so does `python weaveros.py needs`, and `needs.cmd` in `kit\needs` with a double-click (on Linux `sh kit/needs/needs.sh`). It takes
no Python itself, as that is one of the things it gets. By itself it shows everything. With a word after it, it is about that alone:

| You type | It is for | It gets |
|---|---|---|
| `needs agents` | an agent in WeaverOS | Python 3.10 or newer (33 MB), Claude Code (240 MB) |
| `needs git` | the git windows, and pull requests | Python, Git (75 MB), GitHub's `gh` (15 MB) |
| `needs applications` | building applications for the box | Python, CMake (57 MB), Ninja (1 MB), the wasi-sdk (619 MB to fetch, 200 MB kept) |
| `needs native` | building native ones | the same, and Visual Studio's build tools (1.3 GB to fetch, 3.9 GB on the disk, 15 minutes, an administrator) |
| `needs build` | building WeaverOS itself | the same, and Git |

It shows what is missing: what each thing is for, what does not work without it, whom it comes from, how large it is, its licence, and the exact line or address. **Nothing has changed until
then.** `Enter` gets all of it, a number leaves that row out, and `n`, `Escape` or closing the window changes nothing. Only Visual Studio's tools want an administrator, once. When something goes
wrong half way, it says what is there now and what is not, and the next run gets the rest. At its end it says how each goes again.

`--dry-run` shows all of it and does nothing. `--yes` does it without a question, for a script, and says aloud what it does. `--only cmake,ninja` and `--without gh`
choose rows by their names, and `--json` says it all to a program.

- **Python, Git and Claude Code** come by `winget`, Windows' own installer of programs, and where there is none, Python and Git from their makers' own pages.
- **CMake, Ninja, `gh` and the wasi-sdk** come from their makers' own pages, into `%USERPROFILE%\.weaveros\tools`, and are not put on the PATH. To be rid of one, delete its folder. The
  installer for builders brings the three that build.
- **On Linux** the system's own installer brings what it has. On a new one it can only say `at least` how much that is, until its lists are fetched.

What comes from a maker's page is opened only when its SHA-256 is the one that the maker published, and an installer only when it carries the maker's signature as well.

## When something is wrong

Run the setup again: `setup.cmd` in WeaverOS's folder. What was installed has it too, and where there is no Python it has a shorter look of its own.

| It says | What it is | What it offers |
|---|---|---|
| `... is here, and ... is wanted` | a program that is too old | [`needs`](#what-it-wants-from-outside) gets a newer one |
| `Zengine cannot be fetched` | no network, or its repository is not public | your own copy of it, which it writes into `weaveros.local.json` |
| `built in another place` | the clone was moved after it was built | sets `build` aside, and builds anew |
| `built in part` | the build did not come to its end | builds; what went wrong first is said, and `build\setup.log` has the rest |
| `not whole: ... is missing` | the folder has lost a file | nothing: open the installer again, or unpack the .zip again |
| `guests.json cannot be read`, and the like | a file in the session's home is broken | sets it aside, and says what goes with it |
| `it holds something else` | `WEAVEROS_HOME` names a folder with other files in it | nothing: name another |
| `its program is not whole` | a part of the session is gone from its home | copies it there again |
| `... is not let in` | the terminal has a name that the session does not know | lets it in |
| `its port is taken by ...` | another program listens there | another port |
| `not running`, `stopped` | your PC was off, or you typed `stop` | starts it |
| `it does not get going` | it ends as soon as it starts | says its last words, and tries again |
| `it runs, and does not answer` | something in it does not come to an end | nothing: `restart now` in the terminal |
| `... has trouble` | something that is open went wrong | nothing: `notes <name>` in the terminal says what |

**What it sets aside is still there**, beside where it was, with the time in its name: `guests.json.before-20261223-141500`.
It ends no program, deletes nothing of yours, and does not answer the session's question.

## Closing summary

You should now be able to do the following:

- Take WeaverOS from a clone to a session that runs, in one go or in several, and put a newer one in its place.
- See what is missing for what you want to do, get it with one yes, and be rid of it again.
- Say what is wrong with a WeaverOS that does not run, without changing anything.
