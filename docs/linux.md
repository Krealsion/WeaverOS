# On Linux

## Summary

WeaverOS is made for Windows first, and nearly all of it runs on Linux too. There is no root there yet, and no key that WeaverOS takes for
itself. This page says how you have it there, what is another way than on Windows, and what it guards less well. What is not here is
as the other pages say.

## Set it up

What is handed out is built for 64-bit PCs with an Intel or AMD processor, and a Linux with glibc 2.38 and the C++ library of GCC 13, or newer
ones: Ubuntu from 24.04 on, Debian from 13, Fedora from 39. Elsewhere `install.sh` says what speaks against it, and puts it in for you alone if you want to try all the
same; to build it [from a clone](#from-a-clone) is the better way there, and nobody has tried that on another processor yet. Its windows are tried on GNOME 46 and 50, on sway, and under X11 with
openbox, on displays that no screen shows, and not at a desk yet.

### Built already

Three files are handed out for Linux: `install.sh`, and beside it `weaveros_<version>_amd64.deb` and
`weaveros-<version>-linux-x64.tar.gz`. Put them in one folder, and type there:

```bash
sh install.sh
```

It says what it would do on your system, with the very lines, and does it once you press Enter:

| | It takes | What it does | To undo it |
|---|---|---|---|
| On Ubuntu and Debian, if you may be the administrator | the .deb | `apt` puts it into `/opt/weaveros`, for everybody | `sudo apt remove weaveros` |
| Elsewhere, and by `sh install.sh --for-me` | the .tar.gz | puts it into `~/.local/opt/weaveros`, for you | `sh ~/.local/opt/weaveros/install.sh --remove` |

Then `weaveros` opens the terminal, and so does your desktop's menu. `--dry-run` shows all of it and does nothing.

What you make is in `~/.weaveros`, which neither touches. A session that runs while a newer one is put over it goes on as it was,
in its own copy: `update a newer build` in the terminal has it go on in the newer one.

### From a clone

It takes GCC 14 or newer, CMake, Ninja and SDL 3. The setup gets what is missing, once you say yes: by your system's own packages,
and CMake from its maker where your system's is too old.

```bash
python3 weaveros.py setup
```

It goes through the rest one by one, [as on Windows](setup.md), and names the program to open at its end:
`build/weaveros/weaveros` in your clone. Ubuntu 24.04 has no SDL 3; there it is built along, from the source that
`weaveros.json` names.

An application of your own is built by `python3 weaveros.py make <folder>`, which finds what the setup got. That is not on your `PATH`:
on Ubuntu 24.04 the compiler is called `g++-14`, and what came from its maker lies in `~/.weaveros/tools`. For CMake by hand, as in
[a project by hand](start.md#a-project-by-hand), this tells the shell that you are in, from the folder of your clone:

```bash
eval "$(python3 weaveros.py needs --shell)"
```

### In WSL

WeaverOS runs in WSL on Windows 11, and its windows come up on Windows' desktop. That was tried on a display that nobody sees,
and not on the desktop itself. The .deb puts it into Windows' Start menu too, under the name of your Linux.

WSL puts a Linux to sleep some seconds after the last window or shell of it is closed, and the session ends then: what is kept is
put down first. Opening the terminal starts it again.

### Where it is

The session's home is `~/.weaveros/session`. `session.args` in it holds more words for the session, one a line:
`--headless` leaves out the windows of pieces, for a machine that has no desktop. Without it a session that
finds no display does not begin, and its keeper tries again, at least once a minute. Under X11 it ends when the display
goes, once what is kept is put down; on Wayland it goes on without windows until its next start.

## What is there, and what is not

| Part | On Linux |
|---|---|
| [Applications](your-applications.md) | as on Windows: `get`, `take`, `launch`, `close`, `back`, `drop`. A .zip with a boxed one is the same file there and here. `get` fetches by libcurl, which most systems have; where it is not there, `get` says so, and all else goes on |
| The windows of applications | on X11 and on Wayland |
| The keeper, `weaveros.py`, the agents' tools, the git windows | as on Windows |
| The dialog | the same questions, words and answers, in a window of its own ([below](#the-dialog)) |
| Root | none. `allow` and `revoke` are root's, and cannot be said. `lift grace` is a person's to say, in the terminal or by the guest tool, and the dialog asks you whether it is to be |
| [The terminal](terminal.md), its tabs and windows, and [the setup](setup.md) | the same words; [below](#the-terminal) is what differs |
| Waking a Claude Code session for a letter | written, and tried with a program that stands in for it alone |

## What it guards, where that differs

| | On Windows | On Linux |
|---|---|---|
| The home, with every guest's secret | the access list of your own folder | its mode: the session closes its home to other accounts as it starts, and says so when it cannot, as on a disk of Windows' in WSL. It does not start in a folder of another account's, nor where one put something in while it was open |
| A pass for another account | a file in the home that this account may open | one in `/tmp`, in a folder that this account alone may enter, by an access list, as it cannot enter your home |
| The session's port, while the session is down | any account may listen there. A guest asks Windows which process it is and when that began, and holds it against the session's own word in its home, which another account sees in a folder beside its pass | any account may listen there too. A guest, the terminal too, asks Linux whose program took its connection |
| A secret said on a command line, `--credential` | seen by you and by administrators | seen by every account of the machine while it runs, unless `/proc` is mounted to hide it. Leave it in `guests.json` or in a pass |
| That a window is boxed | its title says it | its title says it too; and on Wayland, where a window may have none, `BOXED` and the piece's name stand in its upper left corner, over whatever the piece draws |
| The dialog, against a program that runs as you | none: it can press it | none: on X11 it can cover it, on both it can change the files behind it |
| Who can end the session | a program that runs as you | the same, and it is asked first: at `SIGTERM` it puts down what is kept, and ends |
| The end of its keeper | the session goes on, and a keeper that is started waits on it | where systemd keeps it, the session ends too, and puts down what is kept; a keeper that was killed comes back, and starts it again |
| The end of your login | the session ends | the session ends with your last login, as systemd's part of it does, unless you `loginctl enable-linger` |

An account that comes in by a pass has to be able to read your clone, and a home folder is closed to it on Ubuntu and
Fedora. Give it a clone of its own, or keep yours where others may read, in `/srv` say.

## The terminal

`build/weaveros/weaveros` opens it. What [its page](terminal.md) says holds, but for this:

- **A key to bring it up.** No program takes one for itself here. In your desktop's settings, under the keyboard's own
  shortcuts, let a key of your choice run `<your clone>/build/weaveros/weaveros --show`: it brings the terminal up, and puts
  it away when it is in front. The option `hotkey` does nothing here.
- **Where it stands.** On X11 it lies across the top of the screen the mouse is on, as on Windows, or where [your options](options.md) say. On
  Wayland the desktop places every window, so it is one like any other there, with a frame, and those options do nothing. Closing it puts it away, and a second start shows it
  again; `quit` ends it, and so does the system when it asks, by `SIGTERM`.
- **Programs.** `run bash`, `run htop`, `run vim notes.txt`. A program is found on your `PATH`, never in the folder it runs
  in, and is started as it is: words may stand in `'...'` and `"..."`, and `~/` is your own folder. What a shell would do,
  as in `ls *.c | wc -l`, is said under the line and not done; `run sh -c 'ls *.c | wc -l'` does it.
- **Keys in a tab.** `Ctrl+Shift+V` pastes and `Ctrl+Shift+C` copies, since `Ctrl+V` and `Ctrl+C` are the program's. What you
  choose with the mouse is there for the middle button, here and in other windows.
- **A [block of steps](terminal.md#a-block-is-one-thing), and `Escape` in a shell that is done, want bash.** Its prompt tells
  WeaverOS where it stands and how the last line went, also with what your `.bashrc` and most tools put around it. A shell that
  does not tell, such as zsh or fish, or a bash whose prompt a tool replaces each time, gets no step typed, and the row under
  the tab says so. A block with a `<<` or a `case` in it is no thing: what stands in those looks like lines of the shell's.
- **What a tab started ends with it**, also what puts itself in the background, and also when the terminal is killed. It is
  told first (`SIGHUP`), and ended a second later. What is to stay you start with `systemd-run --user`, or `open` it in a
  window of its own. Out of reach is what runs as another account by then, as with `sudo`: it is told, and may not listen.
- **Letters.** Dead keys, AltGr and input methods work. Of these last, `ibus` with Korean was tried, under X11.
  Chinese and Japanese are drawn where `fonts-droid-fallback` is, and Korean where `fonts-nanum` is; Noto's, which most
  desktops come with, Zengine cannot read.

**Whoever can press keys in it speaks as you**, as on Windows. On X11 that is every program that may open a window, one in a
sandbox too; on Wayland none, unless you or your compositor let it.

## The dialog

It comes up by itself, over what you are doing, and works with the keyboard alone: Tab goes from one answer to the next,
Enter takes the one that is marked, Escape puts it off. It begins at Cancel, so that no one key allows anything, and
hears nothing in its first moment nor while somebody goes on typing. When its words do not fit, Page Down shows the
rest, and nothing can be allowed before. What you put in by `get` or `take` is asked about in few words, as on Windows, with the rest behind "More about it".

When nobody can see it, as there is no display or its screen is gone, what waits goes on waiting. `approvals list` says
so, and why, and it is tried again, at least once a minute. A session that was started where there is no display, or
whose display is gone since, finds the one of your desktop.

What it holds against is what [Windows' does](agents.md#what-asks-you): no guest and no boxed piece can answer it.
Against a program that runs as you it is no fence, on either system. An agent whose word you would not take for yours has
an account of its own: `pass`. Know what differs:

- **On Wayland** no program presses or reads it, unless you let one, in your desktop's own dialog; a window of another
  may come to lie over it. A few compositors, sway among them, let any program of yours type into others. The dialog
  takes Wayland where there is one.
- **On X11** every program that may open a window can press, read and cover all others, also one in a sandbox. The dialog
  can tell a press that a program makes as `xdotool` does. The first time nothing of it is taken, and a red warning says
  what that means: [below](#when-a-program-presses). That tells you of an agent that worked your desktop to get on. It
  stops nobody who means harm: such a program can press in your keyboard's own name, which X11 lets it, or make itself a
  keyboard as `ydotool` does, and nothing tells that from you.

A screen reader hears of the question by the desktop's notification, for which there is `libnotify-bin`; it cannot read
the dialog itself yet.

### When a program presses

Such a press may be yours. A program that carries your keys over from another machine, or shows you keys on the screen,
presses as any other does, and nobody can tell the two apart. So the dialog warns you, once, and takes them all as soon as
you say that you have seen it:

- **At this machine**, by the button in the warning, with its keyboard or its mouse. Another press on it counts for nothing.
- **From elsewhere**, by `presses allow`: in the terminal, or by the guest tool, `python3 kit/guest/guest.py --as ada presses allow`.
  It is a person's word alone, and is taken after a warning only. It is no proof that it was you: a program that runs as you
  can type in the terminal too, or read your secret. But none comes in by a press in the dialog, or by mistake: it has to
  read the warning, and to say in your name that you did.

From then on any program's press in the dialog is an answer of yours, in this home and after restarts; it is written down
beside the home, in `<home>.decisions.json`, with who said so and when. The log has each answer that was given so as a program's,
and so has the decision. `presses` says how it stands, and `presses refuse` takes it back: then the next one is warned of again.

## Good to know

In WSL the session's door is Windows' `127.0.0.1` as well, at the same port. Give it another than a session on Windows
has: `--listen` at the first `add`, or `listen` in `guests.json`.

## Closing summary

You should now be able to do the following:

- Have WeaverOS on your Linux or in WSL, get a newer one, and be rid of it.
- Bring its window up by a key of your desktop's.
- Say what differs from Windows, and what a program that runs as you could do to the question.
