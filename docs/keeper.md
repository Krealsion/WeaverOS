# What runs on your PC when WeaverOS runs

## Summary

This page is for whoever sees one of WeaverOS's programs in the Task Manager, or in a warning, and asks what it is. It says
what each of them does and what it does not, how you see it, and how you end it. It is about Windows.

## The programs

| In the Task Manager | Its file | What it does |
|---|---|---|
| **WeaverOS** | `weaveros.exe` | the window you type in, which `Ctrl+Alt` and the key left of the 1 bring up. It runs while it is out of sight as well, until you type `quit` |
| **WeaverOS: the session** | `living-session.exe` | your applications live in it, and it draws their windows |
| **WeaverOS keeper** | `weaveros-keeper.exe` | it waits for the session to end, and starts it again when nobody asked for that end, as after a fault. It has no window |
| **WeaverOS root** | `weaveros-root.exe` | a red window, open only while you use [`root`](terminal.md#root). Windows asks you each time before it opens |

A right click on one, and `Properties`, `Details` say the same: its name, its version, and who made it. They are not signed yet, so
Windows calls their publisher unknown.

## Where they are

What you opened is in the folder that WeaverOS was put into: with the installer `%LOCALAPPDATA%\Programs\WeaverOS`. The session
and its keeper run from a copy in the session's home, `%USERPROFILE%\.weaveros\session`, so that a newer WeaverOS can be put
in place while they go on.

## What the keeper does, all of it

- It is started by WeaverOS's window when that starts the session, as any program starts another. You see it as an entry of
  its own.
- It starts the session, and waits. When the session ends and `stop` was not typed, it starts it again, and waits longer each time when
  that does not go well.
- It writes each start and each end into `keeper.log`, in the session's home, with the reason.
- It reaches no network, reads none of your files but those in the session's home, and has no more rights than you.
- **It does not start with Windows**, and neither does anything else of WeaverOS, unless you ticked that in the installer. Then there is
  a shortcut called WeaverOS in your Startup folder. `Settings`, `Apps`, `Startup` lists it, and has a switch for it.

## To end them

Type `stop` in WeaverOS: the session puts down what your applications keep, and ends, and the keeper with it. Then `quit` closes
the window. Nothing is left running. In the Task Manager, end the keeper first, as it would start the session again.

To be rid of WeaverOS: `Settings`, `Apps`, `Installed apps`, WeaverOS, `Uninstall`. It ends all of these first.

## When a virus scanner says something

A scanner that knows a program by nobody's signature goes by what it does, and one that starts another again, as the keeper does, can look to it like one
that will not let itself be removed. If yours stops one of these programs, do not switch the scanner off, and allow nothing that you are not sure of. Compare the
file you fetched with `SHA256SUMS`, which stands beside it: the same number means that nobody changed it since it was made. Then write to whoever gave you WeaverOS what the
scanner said, with the name it gave.

## Closing summary

You should now be able to do the following:

- Say what each of WeaverOS's programs is for, and where its file is.
- See whether one starts with Windows, and switch that off.
- End all of them, in the order in which they stay ended.
- Say what to do when a virus scanner stops one.
