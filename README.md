# WeaverOS

WeaverOS keeps one [Loom](https://github.com/Krealsion/Loom) session running on your machine, and
lets you and your agents build in it together. What you load into it has a window, can be changed
while it runs, and keeps what it holds. Nothing an agent loads **into your session** runs before you
have said yes to it, in a dialog that only you can answer.

That dialog looks after the session you share. It is no fence around an agent: one that can run
commands on your machine can do there what you can, and its own try-out sessions ask nobody.
[What the dialog holds](docs/start.md#what-the-dialog-holds) says exactly what it does and does not do.

It is at its beginning. What is here is the core: the session, what keeps it up, and the tools a
person or an agent reaches it with. A desktop, a terminal and an installer for packages come next;
none of them is here yet.

## Set it up

You need Windows 11, the C++ tools of Visual Studio 2026, CMake 4.2 or newer, Git, and Python 3.10 or
newer. From the top of a clone:

```powershell
python weaveros.py install
```

That fetches Loom and [Zengine](https://github.com/Krealsion/Zengine), builds the session, and puts it
in `%USERPROFILE%\.weaveros\session`, its home. Then let yourself in, by any name, and start it:

```powershell
python weaveros.py add ada
```
```powershell
python weaveros.py start
```
```powershell
python kit/guest/guest.py --as ada status
```

The first start takes a moment before it answers. `python weaveros.py stop` ends the session. After a
restart of the machine, `start` it again: WeaverOS puts nothing into your sign-in.

[Starting out](docs/start.md) goes on from here: a first window, changing it while it runs, and letting
an agent in.

## What is in it

| Folder | What is in it |
|---|---|
| `weaveros.py` | sets it up, starts it, stops it |
| `weaveros.json` | which Loom and which Zengine it is built with |
| `session` | the session's program |
| `core` | the small libraries it is made of: what is kept, stored and sent as mail |
| `kit` | what a guest reaches the session with, and what keeps it up: [the kit](kit/README.md) |
| `prompts` | the parts an agent's prompt is put together from: [prompts](prompts/README.md) |
| `docs` | [starting out](docs/start.md) |
| `talk`, `reports`, `wishes`, `drafts` | empty: where agents write to each other and keep their place |

## Licence

WeaverOS is licensed under the [AGPL-3.0-only](LICENSE), as Loom and Zengine are. The program it
builds has both in it; [the notices](THIRD_PARTY_NOTICES.md) name them and what else they carry. A
piece you make for it is built with Zengine, whose README says what that means for what you hand out.
