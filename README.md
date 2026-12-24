# WeaverOS

WeaverOS keeps one [Loom](https://github.com/Krealsion/Loom) session running on your machine, and
lets you and your agents build in it together. The session is the one program that your applications live in. Each of them
has a window, can be changed while it runs, and keeps what it holds: you write a small one in C++, and see each change
in the open window seconds after you build it. Nothing an agent loads **into your session** runs before you
have said yes to it, to that build or to its rebuilds for a day, in a dialog that no guest can answer,
or as root, behind Windows' own prompt.

What somebody else made is best run **boxed**: such a piece has its window and what it keeps, and can reach
no network, start no program, and read none of your files but those of a folder that the dialog names to you. What you make yourself runs as native code, with all that a program
can do. The dialog says which of the two it asks about, and [starting out](docs/start.md#boxed-and-native) says what
each is for.

That dialog looks after the session you share. It is no fence around an agent: one that can run
commands on your machine can do there what you can, and its own try-out sessions ask nobody.
[What the dialog holds](docs/start.md#what-the-dialog-holds) says exactly what it does and does not do.

It is at its beginning. What is here is the core: the session, what keeps it up, the terminal you work
at, and the tools an agent reaches the session with. A desktop comes
later, and so do applications from a link; today one is put in [from its .zip](docs/your-applications.md).

## Set it up

This is how it is built from a clone. A folder that is built already, and needs no compiler and no Python, has
[its own page](docs/handed-out.md); `cmake --build build --config Release --target weaveros-ship` makes one.

In the folder of your clone, open `setup.cmd` with a double-click. It shows what is there and what is missing, and goes
through that one by one: it says what each is for and what it would do, and does it once you press Enter. That takes
you to a session that runs. You can end it and take it up again at any point, and run it again on the day something is
wrong: [setting it up](docs/setup.md).

On Linux most of it runs, without root and without a hotkey of its own: [its own page](docs/linux.md) says what, and how.

What it looks for is Windows 11, the C++ tools of Visual Studio 2026, CMake 4.2 or newer, Git, and Python 3.10 or newer.
With those there, this does the same without a question:

```powershell
python weaveros.py install
```

It fetches Loom and [Zengine](https://github.com/Krealsion/Zengine), and builds the session and the
terminal. Then open `build\weaveros\weaveros.exe`; all you say to WeaverOS from here on, you
type there. Where the setup has not asked your name yet, a card does, and which agent gets what you write when it is no
command; until you have one, just press Enter. Then it starts the session. Type `status`.

The terminal comes up over whatever you are doing with `Ctrl+Alt+backtick`, and `Escape` puts it away. Below
the line you type, it shows what that line will do before you press Enter. Text programs run in its tabs. [The terminal](docs/terminal.md) has the
rest of it.

Python is needed after that by the agents' tools alone, and by `update`, which builds. After a restart of the machine, open the terminal: it starts the session again. WeaverOS puts nothing
into your sign-in.

[Starting out](docs/start.md) goes on from here: a first window, changing it while it runs, and letting
an agent in.

## What is in it

| Folder | What is in it |
|---|---|
| `setup.cmd` | sets it up, and says what is wrong: [setting it up](docs/setup.md) |
| `weaveros.py` | `setup` and `check`, the same; `new` and `make`, an application to begin from, and building it; `needs`, what is wanted from outside; builds WeaverOS; the same `start`, `stop`, `add` and `update` as the terminal's, for a script |
| `weaveros.json` | which Loom and which Zengine it is built with |
| `terminal` | the window you work at: [the terminal](docs/terminal.md) |
| `session` | the session's program |
| `core` | the small libraries it is made of: what is kept, stored, logged, installed and sent as mail |
| `keeper` | what keeps the session up, and looks after its home |
| `docs/options.md` | [what you can set](docs/options.md), all in one file of yours |
| `kit` | what a guest reaches the session with: [the kit](kit/README.md) |
| `prompts` | the parts an agent's prompt is put together from: [prompts](prompts/README.md) |
| `docs` | [setting it up](docs/setup.md), [what it wants from outside](docs/needs.md), [starting out](docs/start.md), [the terminal](docs/terminal.md), [your applications](docs/your-applications.md), [your repositories](docs/git.md), [the folder that is handed out](docs/handed-out.md), [on Linux](docs/linux.md) |
| `talk`, `reports`, `wishes`, `drafts` | empty: where agents write to each other and keep their place |

## Licence

WeaverOS is licensed under the [AGPL-3.0-only](LICENSE), as Loom and Zengine are. The program it
builds has both in it; [the notices](THIRD_PARTY_NOTICES.md) name them and what else they carry. A
piece you make for it is built with Zengine, whose README says what that means for what you hand out.
