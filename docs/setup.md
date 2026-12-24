# Setting it up, and what is wrong

## Summary

This page is about one command that takes you from a folder of WeaverOS to a session that runs, and that says what is
wrong on the day it does not. It works in a clone, where WeaverOS is built first, and in a
folder that was handed out, where all is built already; [the front page](../README.md) of yours says which of the two it is.

Open `setup.cmd`, with a double-click. In a clone, `python weaveros.py setup` in PowerShell is the same.

## What it does

It looks at what is there, and shows it as a list:

```text
WeaverOS: what is here

  ✓  This PC       Windows 11, 64-bit
  ✓  Python        3.15.2
  ✓  Git           2.56.1
  ○  Compiler      none is here
  ✓  CMake         4.5.1
  ✓  Sources       to be had
  ○  Programs      not built yet
  ○  Session home  not made yet
  ○  Your name     not said yet
  ○  The session   not running
  ○  The terminal  it comes with the programs
  ·  An agent      none yet, and none is needed
```

What it takes to build is shown and got by [the helper](needs.md), all in one go and after one yes. The rest it takes one by one. For each it says in a sentence what that is for, and what it would do about
it, with the very line where it runs one. **Nothing is done before you answer:**

| You type | What happens |
|---|---|
| Enter | it does what it said. Where only you can do it, it looks again |
| `s` | it passes this by |
| `q`, or Ctrl+C | it ends. What was done stays done |

You can end it at any point and run it again: it remembers nothing, looks anew, and goes on from what it finds. Once
all is there, it says what to try first, and can open the terminal for you.

An agent is the one thing it offers and you do not need. When you name one, it lets that one in and says the line that
tells Claude Code about it.

## When something is wrong

Run it again. `python weaveros.py check`, or `setup.cmd --check`, only looks: it changes nothing, and ends with 1 when
something is not as it should be, for a script.

| It says | What it is | What it offers |
|---|---|---|
| `... is here, and ... is wanted` | a program that is too old | [the helper](needs.md) gets a newer one |
| `Zengine cannot be fetched` | no network, or its repository is not public | your own copy of it, which it writes into `weaveros.local.json` |
| `built in another place` | the clone was moved after it was built | sets `build` aside, and builds anew |
| `built in part` | the build did not come to its end | builds; what went wrong first is said, and `build\setup.log` has the rest |
| `not whole: ... is missing` | the folder has lost a file | nothing: open the installer again, or unpack the .zip again, by which you had it |
| `guests.json cannot be read`, and the like | a file in the session's home is broken | sets it aside, and says what goes with it |
| `it holds something else` | `WEAVEROS_HOME` names a folder with other files in it | nothing: name another |
| `its program is not whole` | a part of the session is gone from its home | copies it there again |
| `... is not let in` | the terminal has a name that the session does not know | lets it in |
| `its port is taken by ...` | another program listens there | another port |
| `not running`, `stopped` | your PC was off, or you typed `stop` | starts it |
| `it does not get going` | it ends as soon as it starts | says its last words, and tries again |
| `it runs, and does not answer` | something in it does not come to an end | nothing: `restart now` in the terminal, which ends it and begins it anew |
| `... has trouble` | something that is loaded went wrong | nothing: `notes <name>` in the terminal says what |

**What it sets aside is still there**, beside where it was, with the time in its name: `guests.json.before-20261223-141500`.
It ends no program, deletes nothing of yours, and does not answer the session's dialog.

## Without Python

The list above is a Python program, as the tools of an agent are, and wants 3.10 or newer. `setup.cmd` looks for one.
When there is none:

- **In a folder that was handed out** you need none. `setup.cmd` then has a shorter look of its own: whether the folder is
  whole, whether the session runs, and what to type when it does not. The terminal asks your name and starts the session
  itself.
- **In a clone** [the helper](needs.md) shows what building WeaverOS takes, Python among it, and gets it once you say yes. The setup then goes on.

## An application of your own

```powershell
python weaveros.py new mine
```

In a clone, that makes a folder `mine` beside it, with a window and a button in it to begin from, and says the line that
builds it, `python weaveros.py make mine`. `--in <folder>` puts it somewhere else. [What building takes](needs.md#building-with-it) is
less than for WeaverOS itself, and [starting out](start.md#your-first-piece) has what is in one.

## The tutorial

`first-steps` is WeaverOS's tutorial, and itself an application in it. When it came with your folder, as
`pieces\first-steps.zip`, the setup says at its end how to take it in. [Your applications](your-applications.md) has how
to close it, open it again, and be rid of it.

## Another home, another port

`--home <folder>`, or `WEAVEROS_HOME`, has it look at another session's home, and `--listen <port>` names the port of a
session that has none yet. Without, that is the first free one from 7766.

## On Linux

There is no `setup.cmd`: in a clone it is `python3 weaveros.py setup`, which shows the same rows and asks the same questions.
What it asks of the system is in one file for each, `kit/setup/windows.py` and `kit/setup/linux.py`. What else is another way
there [has its own page](linux.md).

## Closing summary

You should now be able to do the following:

- Take WeaverOS from its folder to a session that runs, in one go or in several.
- Say what is wrong with one that does not run, without changing anything.
- Find again what the setup has set aside.
- Say what of it takes Python, and what does not.
