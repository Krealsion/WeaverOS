# What runs on your PC, and when something is wrong

## Summary

This page is for whoever sees one of WeaverOS's programs in the Task Manager, or in a warning, and asks what it is; and for the day something
does not work. It says what each program does and what it does not, where its files are, how you end all of it, and what to do about what may
go wrong. It tells it as it is on Windows; [on Linux](linux.md) little of it differs.

## The programs

| In the Task Manager | Its file | What it does |
|---|---|---|
| **WeaverOS** | `weaveros.exe` | the window you type in, which `Ctrl+Alt+W` brings up. It runs while it is out of sight as well, until you type `quit` |
| **WeaverOS: the session** | `living-session.exe` | your applications live in it, and it draws their windows |
| **WeaverOS keeper** | `weaveros-keeper.exe` | it waits for the session to end, and starts it again when nobody asked for that end, as after a fault. It has no window |
| **WeaverOS root** | `weaveros-root.exe` | a red window, open only while you use [`root`](terminal.md#root). Windows asks you each time before it opens |

A right click on one, and `Properties`, `Details` say the same: its name, its version, and who made it. They are not signed yet, so
Windows calls their publisher unknown.

What you opened is in the folder that WeaverOS was put into: with the installer `%LOCALAPPDATA%\Programs\WeaverOS`. The session and its
keeper run from a copy in the session's home, `%USERPROFILE%\.weaveros\session`, so that a newer WeaverOS can be put in place while they go on.

**The keeper**, as scanners ask about it most: WeaverOS's window starts it, as any program starts another. It starts the session, waits, and
starts it again when it ended and `stop` was not typed, after a longer wait each time that this does not go well. It writes each start and each end into
`keeper.log`, with the reason. It reaches no network, reads none of your files but those in the session's home, and has no more rights than you.

**Nothing of WeaverOS starts with Windows**, unless you ticked that in the installer. Then there is a shortcut called WeaverOS in your Startup folder.
`Settings`, `Apps`, `Startup` lists it, and has a switch for it.

## To end them

Type `stop`: the session puts down what your applications keep, and ends, and the keeper with it. Then `quit` closes the window. Nothing is left
running. In the Task Manager, end the keeper first, as it would start the session again. After `stop`, only `start` starts the session again.

To be rid of WeaverOS: `Settings`, `Apps`, `Installed apps`, WeaverOS, `Uninstall`. It ends all of these first.

## Where your things are

All that you make and keep is in `%USERPROFILE%\.weaveros`: [`config.txt`](options.md) with what you set, `terminal` with what the window notes for itself, and `session`,
the session's home:

| In `session` | What it holds |
|---|---|
| `apps` | [your applications](your-applications.md), each version in a folder of its own |
| `held`, `saves`, `store`, `mail` | what each of them keeps, and the letters |
| `copies` | [what each of them kept](your-applications.md#a-newer-one) before another build of it came |
| `session.log` | the shared log: what happened, and what agents noted in it for each other |
| `private` | your own log: what you typed, what came of it, and letters to you |
| `keeper.log`, `session.out` | each start and end with its reason, and the session's last words |
| `guests.json` | who may come in, each with a secret of their own, and who of them is a person |
| `loom-authority.json`, `approvals.json` | what you decided may run |

Beside it, `session.decisions.json` says whom you hold and what you denied, so that an older copy of `session`, put back, does not undo either.

## When something is wrong

**First type `status`.** It names what is in trouble, and `notes <name>` says what that said. When nothing answers there, open `setup.cmd` in WeaverOS's folder: it
looks at everything, says what is missing or broken and what would mend it, and changes nothing before you say yes ([what it may find](setup.md#when-something-is-wrong)).

**An application went wrong.** A boxed one begins again by itself, with what it kept. A native one takes the session down, and every window with it: the keeper starts the session
again within seconds, WeaverOS names the one that did it, and everything comes back with what it kept, up to fifteen seconds old. One that does so twice within an
hour is left out until it is another build. `launch <name>` tries it once more, and [`back`](your-applications.md#a-newer-one) returns to the one before.

**Everything stands still**, and `status` gets no answer: a native application is in a loop that never ends. `restart now` ends that session, and begins it with what was kept.
A boxed one that takes too long is ended by the box, and holds up nobody.

**A virus scanner stops one of the programs.** A scanner that knows a program by nobody's signature goes by what it does, and one that starts another again, as the keeper does, can look
to it like one that will not let itself be removed. Do not switch the scanner off, and allow nothing that you are not sure of. Compare the
file you fetched with `SHA256SUMS`, which stands beside it: the same number means that nobody changed it since it was made. Then write to whoever gave you WeaverOS what the
scanner said, with the name it gave. Until then the session goes on without its keeper, and WeaverOS says so; `start` puts the keeper back. What was taken stands in Windows Security, under "Protection history".

## Closing summary

You should now be able to do the following:

- Say what each of WeaverOS's programs is for, and where its file is.
- See whether one starts with Windows, and switch that off.
- End all of them, in the order in which they stay ended.
- Find what you made and what you decided.
- Say what to do when an application, the session or a virus scanner stops something.
