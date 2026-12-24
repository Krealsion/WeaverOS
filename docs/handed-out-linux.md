# WeaverOS, built, for Linux

This folder is WeaverOS for Linux on a 64-bit PC, ready to run. It needs no compiler, and runs from wherever you put it.
It runs on Ubuntu 24.04, Debian 13, Fedora 39, and what is newer than these.

## Start it

1. **By `install.sh`**, which came beside this, it is in your menu and `weaveros` opens it. Or put this folder where it can
   stay, such as `~/.local/opt`, and open the `weaveros` in it.
2. A card asks what your name is here. Then the session is started, and you see what there is to begin with: the tutorial, and
   where applications are to be had.
3. Choose one, or press Escape and type `help`. `get` shows them again.

`Escape` puts the terminal away, and opening it once more brings it back. In your desktop's settings, under the keyboard's own
shortcuts, let a key of your choice run `weaveros --show`: then that key does both. [The terminal](docs/terminal.md) has the
rest of it, and [the page about Linux](docs/linux.md) what is another way here than on Windows.

Larger letters, light in place of dark, sound: type `config open`, and the file in which you set them opens. [What you can
set](docs/options.md) has all of it.

After you restart your PC, open it again: all is there as it was.

When something is wrong, `python3 kit/setup/setup.py`, typed in this folder, looks at what is there, says what is missing or
broken and what would mend it, and changes nothing before you say yes. It takes Python 3.10 or newer.

**In WSL**, Linux inside Windows, its windows are on Windows' desktop, and it takes Windows 11 for that.

## What is where

| | |
|---|---|
| `weaveros` | the terminal, which you work at, and the one program to open |
| `parts` | `weaveros-keeper`, which starts the session again when it ends |
| `session` | the session's program, the dialog in which it asks you, and what these need |
| `applications` | a list of places where applications are to be had |
| `kit`, `loom_python`, `prompts`, `AGENTS.md` | what an agent comes in with; these take Python 3.10 or newer |
| `docs` | the pages. [What runs](docs/keeper.md) says what each program is that you see running, and how it ends |
| `licences`, `LICENSE`, `SOURCE.txt` | what it is licensed under, and where all of its source is |

What you make and keep is not in this folder but in `~/.weaveros`, so another folder can take this one's place at any time.

## Put something in it

A piece is something with a window that lives in your session. Somebody who made one gives you a .zip: `take
~/Downloads/counter.zip` in the terminal installs it, once the session has asked you. The first line of that question says
which of two kinds it is. A **boxed** one has its window and what it keeps, and can reach no network, start no program,
and read none of your files but those of a folder that the question names. A **native** one is a program, and can do on
your PC what you can, so take such a one only from somebody you trust. [What the box holds](docs/start.md#boxed-and-native)
has the rest, and [your applications](docs/your-applications.md) how to upgrade one, close it and take it out.

## A newer one

Install it as you did this one, or put the newer folder in this one's place. A session that runs goes on as it was: it has a
copy of its own program, in `~/.weaveros`. Open the terminal anew and type `update a newer build`: the session asks you in a
dialog, and goes on in the newer one with all it kept.

## To be rid of it

Type `stop`, then `quit`. What takes the program away is said by who put it there: `sudo apt remove weaveros` for the package,
`sh ~/.local/opt/weaveros/install.sh --remove` for `install.sh`; a folder that you put there you delete. What you made stays in
`~/.weaveros` each time. Delete that as well if you want nothing kept.
