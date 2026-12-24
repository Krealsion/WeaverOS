# On Linux

## Summary

WeaverOS is made for Windows, and part of it runs on Linux: the session, what keeps it up, and the tools by which an
agent and a program reach it. There is no terminal there yet, no hotkey, no dialog and no root. So it is of use for
work of your own and of agents you trust, and for trying a piece on both systems; it is not yet where you decide what
somebody else's native code may do. This page says how to set it up, what is not there, and what it guards less well.
It assumes that you have read [starting out](start.md).

## Set it up

It is built and tried on Ubuntu 26.04 with GCC 15.2, CMake 4.2 and SDL 3.4, on x86-64. GCC 14 is the oldest that
has a chance, and no other processor has one.

```bash
sudo apt install g++ cmake ninja-build git python3 libsdl3-dev libdecor-0-plugin-1-gtk
```
```bash
python3 weaveros.py install
```
```bash
python3 weaveros.py add ada --person
```

The session's home is `~/.weaveros/session`. `session.args` in it holds more words for the session, one a line. Until there
is a dialog, `--developer` is the word with which your own work runs, and all that any guest loads with it; `--headless`
leaves out the windows, for a machine that has no desktop.

```bash
echo --developer > ~/.weaveros/session/session.args
```
```bash
python3 weaveros.py start
```

What you would type in the terminal is said to [the guest tool](../kit/guest/README.md), and
[the harness](../kit/mcp/README.md) works for an agent as it does on Windows:

```bash
python3 kit/guest/guest.py --as ada load counter ~/counter/build/counter.so --watch
```

## What is there, and what is not

| Part | On Linux |
|---|---|
| The session: native and boxed pieces, weaves, what they keep, mail, the lock, the log, a new core | as on Windows. A boxed piece is the same file there and here |
| [Applications](your-applications.md) | as on Windows, through the guest tool: `take`, `launch`, `close`, `back`, `drop`. A .zip with a boxed one is the same file there and here |
| Windows of pieces | on X11 and on Wayland |
| The keeper, `weaveros.py`, the guest tool, the harness, `logs.py` | as on Windows |
| The dialog | none: what nobody has decided on waits, and does not run. The log and `approvals list` say so |
| Root | none. `lift`, `allow` and `revoke` are root's, so **a hold or a denial cannot be taken back from inside**: end the session, and take the line out of `~/.weaveros/session.decisions.json` |
| The terminal, its tabs, the hotkey | none |
| A folder that is handed out built, and [the setup](setup.md) | none |
| Waking a Claude Code session for a letter | written, and tried with a program that stands in for it alone |

## What it guards, where that differs

| | On Windows | On Linux |
|---|---|---|
| The home, with every guest's secret | the access list of your own folder | its mode: the session closes its home to other accounts as it starts, and says so when it cannot, as on a disk of Windows' in WSL |
| A pass for another account | a file in the home that this account may open | one in `/tmp`, in a folder that this account alone may enter, by an access list, as it cannot enter your home |
| A secret said on a command line, `--credential` | seen by you and by administrators | seen by every account of the machine while it runs, unless `/proc` is mounted to hide it. Leave it in `guests.json` or in a pass |
| That a window is boxed | its title says it | its title says it where windows have titles. On Wayland some desktops leave that to the program, which needs `libdecor` for it: **without that a boxed window has no title at all**. `SDL_VIDEO_DRIVER=x11` gives it one |
| Who can end the session | a program that runs as you | the same, and it is asked first: at `SIGTERM` it puts down what is kept, and ends |
| The end of your login | the session ends | the session ends with your last login, as systemd's part of it does, unless you `loginctl enable-linger` |

In WSL the session's door is Windows' `127.0.0.1` as well, at the same port. Give it another than a session on Windows
has: `--listen` at the first `add`, or `listen` in `guests.json`.

A piece that brings the session down is named on both; Linux names one also when it used up the stack or ended the
program itself, which Windows does not.
