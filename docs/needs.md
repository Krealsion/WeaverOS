# What WeaverOS wants from outside

## Summary

WeaverOS runs on Windows 11 with nothing from outside. For more than that, such as an agent, the git windows or an
application of your own, it takes programs that others make. This page says which, for what, and how they are got: by one
word, which shows all of it before anything is done.

## The word

| Where you are | What you type |
|---|---|
| in WeaverOS's terminal | `needs` |
| in a folder of WeaverOS, with a double-click | `needs.cmd` in `kit\needs`; on Linux `sh kit/needs/needs.sh` |
| in a clone | `python weaveros.py needs` |

None of them takes Python, as that is one of the things it gets. By itself it shows everything and what it is good for. With
a word after it, it is about that alone:

| You type | It is for |
|---|---|
| `needs agents` | having an agent in WeaverOS, such as Claude Code |
| `needs git` | the git windows: `push`, `commit`, pull requests |
| `needs applications` | building applications of your own that run in the box |
| `needs native` | building native ones, which can do what you can |
| `needs build` | building WeaverOS itself |

## What it does

It looks at what is there, and shows what is missing: what each thing is for, what does not work without it, whom it comes
from, how large it is, its licence, and the exact line or address. **Nothing has changed until then.** Below that it says
how much it is together, and whether Windows will ask you for an administrator. On a new Linux it can only say `at least`: the
system knows what else comes along once its lists are fetched, which is the first of the lines.

- `Enter` gets all of it.
- A number leaves that row out, or takes it in again.
- `n`, `Escape`, or closing the window changes nothing.

What was got is looked at once more, and said with how it goes again. When something goes wrong half way, it says what is
there now and what is not, and the next run gets the rest. It gets nothing that is there already, and takes nothing away.

`--dry-run` shows all of it and does nothing. `--yes` does it without a question, for a script, and says aloud what it does.
`--only cmake,ninja` and `--without gh` choose rows by their names; `--json` says it all to a program.

## What there is

| What | For | How much | Administrator |
|---|---|---|---|
| Python, 3.10 or newer | agents, the git windows, `new` | 33 MB | no |
| Claude Code | an agent | 240 MB | no |
| Git | the git windows, building WeaverOS | 75 MB | no |
| `gh`, GitHub's own tool | pull requests | 15 MB | no |
| CMake, 4.2 or newer | building anything | 57 MB | no |
| Ninja | building for the box | 1 MB | no |
| wasi-sdk 34, the compiler for the box | building for the box | 619 MB to fetch, 200 MB kept | no |
| Visual Studio's build tools 2026 | building native applications, and WeaverOS | 1.3 GB to fetch, 3.9 GB on the disk, about 15 minutes | yes, once |

The installer for builders brings CMake, Ninja and the wasi-sdk along, so there only Python is missing. **An application for the box takes no Visual Studio** and no administrator. The last column is Windows'; on Linux what
the system's own installer brings takes your password once.

## Where it comes from

- **Python, Git and Claude Code** by `winget`, Windows' own installer of programs. Where there is none, or it fails, Python and Git come
  from their makers' own pages. A Windows account that has never signed in at the screen has no `winget`.
- **CMake, Ninja, `gh` and the wasi-sdk** always from their makers' own pages, into `%USERPROFILE%\.weaveros\tools`. They are not
  put on the PATH: WeaverOS's own words find them there. To be rid of one, delete its folder.
- **Visual Studio's build tools** by `winget`, or by Microsoft's own installer: the compiler and one Windows SDK, and nothing more.
- **On Linux** by the system's own installer (`apt`, `dnf`, `pacman` or `zypper`). Where that has too old a CMake, as Debian 13 has, CMake comes from its maker.

What comes from a maker's page is opened only when its SHA-256 is the one that the maker published, and an installer only
when it carries the maker's signature as well. Visual Studio's has a new sum every few weeks, and is held to its signature alone.

## Building with it

```powershell
python weaveros.py new mine
```
```powershell
python weaveros.py make mine
```
```powershell
python weaveros.py try mine "click:A name" type:Ada press:Enter
```

The first makes a folder with a small application in it; the second builds it for the box and says how it is opened. After a change, say
the second again: with `--watch`, the open window changes. The third begins it where no screen shows it, does what a player does, and says what is on its
window then and where a picture of it is. `--native` makes a native one. `--as grace` puts it into the session too, as that guest;
the session asks its person, as always.

## For whoever changes it

`kit/needs/needs.json` is the one list; the setup, the installer and this helper read it. On Windows all is done by `needs.ps1`, on Linux by
`needs.py`. `kit/checks/needs.py` tries both with stand-ins for every package manager and maker. The real thing is tried by hand, on a system that
has none of it: `needs applications --yes`, then `new` and `make`. After a newer version is named in the list, its `bytes` and `sha256` are the maker's
own, `top` is the one folder in its archive, and `take` what of it is wanted. `release/brought.py` puts that into the installer for builders.

## Closing summary

You should now be able to do the following:

- See what is missing for what you want to do, without changing anything.
- Get it with one yes, or leave a row out.
- Say where each came from, and be rid of it again.
- Build an application for the box without Visual Studio.
