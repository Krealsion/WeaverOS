# WeaverOS, built

This folder is WeaverOS for Windows 11 on a 64-bit PC, ready to run. It needs no compiler and no Python. From the .zip it
runs from wherever you put it, and nothing else on your PC is changed. The installer adds an entry to your start menu, and what you ticked.

## Start it

1. Put the whole folder where it can stay, such as `C:\WeaverOS`. The programs in it need each other.
2. Open `weaveros.exe`. **Windows may stop it**, since it is not signed: it says that it protected your PC.
   `More info`, then `Run anyway`, if you got this folder from where [`SOURCE.txt`](SOURCE.txt) says.
3. A card asks what your name is here. Then the session is started, and you see what there is to begin with: the tutorial, and
   where applications are to be had.
4. Choose one, or press Escape and type `help`. `get` shows them again.

`Ctrl+Alt+backtick` brings the terminal up over whatever you are doing, and `Escape` puts it away. [The
terminal](docs/terminal.md) has the rest of it.

Larger letters, light in place of dark, another key, sound: type `config open`, and the file in which you set them opens.
[What you can set](docs/options.md) has all of it.

After you restart your PC, open WeaverOS again, from the start menu or by `weaveros.exe`: all is there as it was.

When something is wrong, open `setup.cmd`: it looks at what is there, says what is missing or broken and what would mend
it, and changes nothing before you say yes. [Setting it up](docs/setup.md) has what it may find. Without Python on your PC
it has a shorter look.

## What is where

| | |
|---|---|
| `weaveros.exe` | the terminal, which you work at, and the one program to open |
| `setup.cmd` | what is there, and what is wrong: for the day something is |
| `parts` | two programs that it starts itself: `weaveros-root.exe`, its window for [root](docs/terminal.md#root), before which Windows asks you, and `weaveros-keeper.exe`, which starts the session again when it ends |
| `session` | the session's program |
| `kit`, `loom_python`, `prompts`, `AGENTS.md` | what an agent comes in with; these take [Python](https://www.python.org) 3.10 or newer |
| `source`, `tools` | only from the installer for builders: WeaverOS's source, and what an application is built with. [`AGENTS.md`](AGENTS.md) says how |
| `docs` | the pages. [What runs](docs/keeper.md) says what each program is that you see in the Task Manager, and how it ends |
| `licences`, `LICENSE`, `SOURCE.txt` | what it is licensed under, and where all of its source is |

What you make and keep is not in this folder but in `%USERPROFILE%\.weaveros`, and the source of applications that you build in
`%USERPROFILE%\weaveros-applications`. So another folder can take this one's place at any time.

## Put something in it

A piece is something with a window that lives in your session. In the terminal, `apps` shows what you could have, and `get realm` fetches one
of these from GitHub. Or somebody who made one gives you a .zip: `take "C:\...\counter.zip"` installs that. Either way a window asks you first, and says what it is, where it is from and what it can do.
There are two kinds. A **boxed** one has its window and what it keeps, and can reach no network, start no program,
and read none of your files but those of a folder that the question names. A **native** one is a program, and can do on
your PC what you can, so take such a one only from somebody you trust. [What the box holds](docs/start.md#boxed-and-native)
has the rest, and [your applications](docs/your-applications.md) how to upgrade one, close it and take it out. To make one
yourself, or to have an agent make it, takes the installer for builders, which has the source and what builds it. [`AGENTS.md`](AGENTS.md)
has the way on one page, and [starting out](docs/start.md) the rest.

## A newer one

**From the installer:** open the newer installer, also while WeaverOS runs. What you made stays, and what is open stays open. The
terminal then says that a newer one is there: `restart` goes on in it.

**From the .zip:** put the newer folder beside this one, `quit` the terminal, and open the newer `weaveros.exe`. Then type `update a
newer build`: a window asks you, and the session goes on in the newer one with all it kept. After that you can
delete the older folder.

## To be rid of it

**From the installer:** Windows' Settings, Apps, Installed apps, WeaverOS, Uninstall. It closes all of it, says where what you made is and how
large that is, and asks whether you want to keep it.

**From the .zip:** type `stop`, then `quit`. Delete this folder, and `%USERPROFILE%\.weaveros` if you want nothing kept.
