# What you can set

## Summary

WeaverOS is as it is without a word from you. This page is for when you want something otherwise: larger letters, another
key, sound. You write that into one file, `config.txt`, which is made for you with every option already in it. The page
begins with the ten that most people want, says how the file works and what happens when something in it is wrong, and
then lists everything there is, in groups. What only somebody who builds with WeaverOS wants is at its end.

## The first ten

Type `config open` in the terminal. Your file opens. Find the row, take the `#` in front of it away, change what stands
after the `=`, and save:

<!-- made from kit/options.json: first -->

| You want | You write |
|---|---|
| larger or smaller letters | `letters = 20` |
| dark letters on light, as on paper, or other colours | `colors = light` and `colors = ember` |
| another key that brings the terminal up | `hotkey = Alt+Space` |
| it at the bottom of the screen | `opens = bottom` |
| it on half of the screen, or on all of it | `height = 50` |
| it narrower, or beside your other windows | `width = 50` and `opens = right` |
| it on the main screen, wherever the mouse is | `screen = main` |
| it to go behind a window that you click | `stays_above = no` |
| to hear nothing of the games and the other applications | `sound = no` |
| nothing to run until you type `start` | `start_session = no` |

<!-- to here -->

Most of it is so at once, in the terminal that is open. For the rest the terminal says when, as you save.

## The file

It is `config.txt` in the folder `.weaveros` of your own folder: on Windows `C:\Users\<you>\.weaveros\config.txt`. A
part of it, as it is made:

```text
# How large the letters are, in the terminal and in its tabs.
# From 10 to 40. Counts at once.
#letters = 16
```

A row with a `#` in front of it does nothing. It shows what counts as long as you say nothing else, so to go back you put
the `#` there again, or take the row out. It does not matter in which order the rows stand, nor whether you write large or
small letters.

**The file is yours.** The terminal makes it when there is none. After that no program writes into it. What a program
notes for itself, such as your name when you type it, is in files of its own.

### When something in it is wrong

Nothing stops. The row is passed over, and as you save the terminal says which row it is, what was perhaps meant, and what
counts meanwhile:

```text
config.txt, row 14: `letters = 200`: it goes from 10 to 40. 16 counts meanwhile.
config.txt, row 19: there is no option `colours`. `colors` perhaps?
config.txt, row 31: `height = 60` stands behind a #, so it does nothing. Take the # away if you mean it.
```

### What `config` says

| You type | It does |
|---|---|
| `config` | lists every option with what counts now, whether that comes from your file, and what is wrong in it |
| `config letters` | says all about one |
| `config open` | opens the file, and makes it when there is none |
| `config renew` | makes the file anew when WeaverOS has options that it does not have yet. All that you set is in it, and the one before is kept beside it |

From a shell in a clone, `python weaveros.py config` says the same.

### What goes before what

A switch goes before a word of the environment, that before your file, and your file before what an option is by itself.
`config letters` says where the value that counts comes from.

## Every option

Each counts at once, as you save, where nothing else stands there.

<!-- made from kit/options.json: options -->

### How it looks

| Option | By itself | It may be | What it does |
|---|---|---|---|
| `letters` | `16` | 10 to 40 | How large the letters are, in the terminal and in its tabs, on a screen at 100 %. At 150 % they are half as large again, so that they look the same. |
| `colors` | `dark` | `dark`, `light`, `contrast`, `ember`, `slate`, `night`, `dark-before`, or one of yours | How the terminal looks: one of those that come with it, or one of your own, a file in your folder `themes`. `theme` shows them, and `theme new mine` begins one. What you put on by `theme` goes before this until you change it here. A program in a tab has its own colours. |

### Where the terminal comes up

| Option | By itself | It may be | What it does |
|---|---|---|---|
| `hotkey` | `Ctrl+Alt+W` | keys, with `+` between them | The keys that bring the terminal up over whatever you are doing, and put it away again when you see it. Ctrl, Alt, Shift or Win, and a letter, a digit, F1 to F24, Space or backtick. On Windows alone. |
| `opens` | `top` | `top`, `bottom`, `left`, `right`, `middle` | At which edge of the screen the terminal comes up, or in its middle. |
| `height` | `40` | 20 to 100 | How much of the screen's height it takes, in hundredths. 50 is half of it, 100 is all of it but for the taskbar. |
| `width` | `100` | 30 to 100 | How much of the screen's width it takes, in hundredths. |
| `screen` | `mouse` | `mouse`, `main`, `1`, `2`, `3`, `4` | With more than one screen: the one that the mouse is on, always the main one, or one by its number. They are counted from the left, and those above one another from the top. |
| `full_screen` | `no` | `yes`, `no` | Whether the terminal comes up over a whole screen, with other things beside your line and below all other windows, and not as a strip. The key F11 goes there and back meanwhile. |
| `stays_above` | `yes` | `yes`, `no` | Whether the strip stays in front of the other windows until you put it away. With no, a window that you click lies over it. Over the whole screen it lies below all others, whatever stands here. |

### The session

| Option | By itself | It may be | What it does |
|---|---|---|---|
| `outbox` | nothing | a folder's whole path | A folder in which an agent of yours keeps what it does and what it asks you, as status.json and questions.json. The places Decisions, Agents and Status show it. Without one they show what the session knows. `update` looks there for a newer WeaverOS, too. |
| `table` | nothing | a folder's whole path | The folder of a maker's table, a program of its own. `open` lays the text of an application on it. Without one your own editor opens that text. What you change there counts in the running application at once, either way. |
| `alerts` | nothing | words | Who may call you: an agent can mark a letter as an alert, and a red button at the top of the terminal shows it until you saw it. Their names, with commas between them, or nobody. While none is named it is the agent that your sentences go to. Everybody else's alert is a letter like any other. |
| `newer_from_web` | `no` | `yes`, `no` | Whether WeaverOS asks the web by itself, at most four times a day, if there is a newer one, and says so beside your name. GitHub hears the address of your network then, and nothing else of you. With no, it is asked only when you type `update`. You are asked about this at the first start. |
| `sound` | `yes` | `yes`, `no` | Whether you hear the sounds of what runs in WeaverOS, such as a game's. Counts after `restart`. |
| `start_session` | `yes` | `yes`, `no` | Whether the terminal starts the session when it opens and none runs, as after your PC was off. With no, you type start when you want it. Counts the next time it opens. |

### What you type

| Option | By itself | It may be | What it does |
|---|---|---|---|
| `typed_lines` | `1000` | 0 to 100000 | How many of the lines you typed the terminal still knows when it opens again, for the Up key. They stand in history.txt. With 0 none is written down, and what stands there is deleted. Counts the next time it opens. |

<!-- to here -->

## What is not an option, on purpose

A program that runs as you can write into your files, and an agent may be such a program. So nothing in `config.txt`
decides who may do what. These are asked, typed or shown to you where they are decided:

<!-- made from kit/options.json: left_out -->

| What | Why, and where it is decided |
|---|---|
| developer mode | With it whatever a guest loads runs unasked. It stays a word in `session.args`. |
| who may come in, and who is a person | `add` and `guests.json`. |
| what may run, and what it may say | The session's dialog, and root. |
| the port of the session's door | It stands in `guests.json` beside the secrets that are told to it. |
| where the desk is | It is a program, and `desk` starts it. `desk-is` says where it is, and who else can write there is said before you press Enter. |
| which shell a line of the desk's goes to, and in which folder programs begin | Both decide which program runs. They are the system's own. |
| how long root stays open, and what its door asks | For a check's session alone. |
| whether the dialog on Linux takes what a program presses | `presses`, after its warning was seen. |

<!-- to here -->

## For who builds with it

### The files

<!-- made from kit/options.json: files -->

| File | What it is |
|---|---|
| `.weaveros/config.txt` | Yours: the options above. |
| `.weaveros/terminal/aliases.txt` | Yours: words of your own for the terminal, and keys for them. [The terminal](terminal.md#aliases) says how a row is written. |
| `.weaveros/terminal/settings.json` | The terminal's own notes: your name, which agent gets what you write, and where the desk is. `call-me`, `prose-to` and `desk-is` change them. |
| `.weaveros/session/settings/<name>.txt` | Yours: what you set of an application, a row for each thing. `config <name> open` opens it, and what you save counts at once. |
| `.weaveros/session/guests.json` | Who may come into the session, each with a secret, and the port of its door. `add` writes it. |
| `.weaveros/session/session.args` | More words for the session's program, one a row, for who builds with it: those that `living-session --help` lists. |
| `weaveros.local.json` | In a clone: a Loom or a Zengine of your own to build with. It is not there in what is handed out. |

<!-- to here -->

### Words of the environment

<!-- made from kit/options.json: environment -->

| Word | What it does |
|---|---|
| `WEAVEROS_SET_<OPTION>` | Any of the options above, for what is started with it: `WEAVEROS_SET_LETTERS=20`. |
| `WEAVEROS_DATA` | The folder of what you make and keep, in place of `.weaveros` in your own. |
| `WEAVEROS_HOME` | The session's home, in place of `session` in that folder. |
| `GUEST_AS` | The guest tool and the logs: who you are, where `--as` does not say it. |
| `GUEST_HOME` | The guest tool: whose session, where `--home` does not say it. |
| `LOOM_AS` | The agents' harness: who it speaks as, where `--as` does not say it. |
| `LOOM_SHARED` | The agents' harness: the home of the session it shares, where `--shared` does not say it. |
| `LIVING_HOME` | A piece that you run by itself: the home in which it keeps files of its own. |
| `WEAVEROS_ANY_DOOR` | With 1 the agents' tools tell a guest's secret to a door that another account of this machine opened. Say it only when that account is yours too. |
| `LIVING_WASI_SDK` | Where a wasi-sdk is, for `needs` and `make`, when it is not where `needs` puts it. |
| `NO_COLOR` | `setup` writes without colours. |
| `LIVING_WASI_SDK` | Where a wasi-sdk is, for `make` and `needs`, when it is not where `needs` puts one. |
| `CMAKE_BUILD_PARALLEL_LEVEL` | How many files are compiled at once, for who builds. |

<!-- to here -->

### Switches

These are the ones that a person may want. Each program lists all of its own with `--help`.

<!-- made from kit/options.json: switches -->

| Switch | What it does |
|---|---|
| `weaveros --set <option>=<value>` | An option for this once. It goes before the environment and the file. |
| `weaveros --show` | Brings up the terminal that is open, or puts it away when it is in front, as the hotkey does. For a key of your desktop's own on Linux. |
| `weaveros --out-of-sight` | Opens it, put away until you call it. The shortcut that the installer makes for the sign-in, when it was ticked, says this. |
| `weaveros --run <program>` | A text program in a window of its own, as `open` does it. |
| `living-session --sound` | The option `sound`, for who starts the session by hand. |
| `living-session --headless` | No window is shown: for a session that only agents use. |
| `living-session --developer` | What a guest loads runs without asking you. For a home with your own work in progress and nothing else in it. |
| `living-session --home <folder>` | Where the session keeps everything. |

<!-- to here -->

### CMake's options

They are given to the first command of a build, as `-DZENGINE_ASAN=ON`.

<!-- made from kit/options.json: cmake -->

| Option | What it does |
|---|---|
| `LIVING_BOX_COMMON` | Where that lies which every boxed application has in it, made beforehand. `weaveros.py make` makes it in `build/quick` of WeaverOS, and says it. Without it each build makes its own. |
| `LIVING_WASI_SDK` | Where a wasi-sdk is, with which [boxed pieces](start.md#boxed-and-native) are made. Without one they are native alone. |
| `WEAVEROS_FIRST_STEPS` | The tutorial as a .zip, to go into what is handed out. |
| `WEAVEROS_OWN_SDL` | On Linux, SDL is built from its source along with WeaverOS, also where the system has one. What is handed out is made so. |
| `WEAVEROS_REPEATABLE` | The same source gives the same programs, byte for byte. `weaveros.py release` says it. |
| `ZENGINE_ASAN` | Memory is checked in all that is built. |

<!-- to here -->

### For tests alone

You never need these. They are here so that nobody has to wonder.

<!-- made from kit/options.json: for_tests -->

| Word | What it does |
|---|---|
| `WEAVEROS_TERMINAL_TOLD` | The terminal writes what it shows into this file. |
| `WEAVEROS_ASK_TOLD` | The dialog on Linux does. |
| `WEAVEROS_CHECK` | A check knows by it that it was started by the runner. |
| `WEAVEROS_CHECK_ON` | Which display a check of the terminal takes on Linux: `x11` or `wayland`. |
| `WEAVEROS_CHECK_PATIENCE` | How many times as long as usual a check waits for what is to come. |
| `WEAVEROS_CHECK_GITHUB` | Where a stand-in for GitHub listens, so that a check asks nobody on the web. |
| `WEAVEROS_HANDS` | Which hands do the checks of `hands`: perfect, steady, hurried, unsure. |
| `WEAVEROS_HAND_SEEDS` | Which rounds each of these hands does, as 1-20. The same number is the same round again. |
| `WEAVEROS_HAND_OTHER` | What is different in a hand for once, to find out what went wrong. |
| `WEAVEROS_HAND_KEEP` | The folder in which each round of a hand leaves what it did, with its picture. |
| `WEAVEROS_CHECK_KEYS` | `each`: also longer words come to the terminal letter by letter in a check, each with its key, as somebody types them. It takes longer. |
| `WEAVEROS_MAY_END_WITH_ME` | Who starts a session where all that is started is held, as in an agent's shell, knows that it ends with that. |
| `WEAVEROS_NEEDS_LIST` | Another list than `needs.json` for `needs`. |
| `WEAVEROS_CHECK_ROOM` | The check of help: a Python program that speaks as a practice room does, in its place. |
| `WEAVEROS_CHECK_TOUR` | The check of the house tour: a file with its rooms, in the place of `help/tour.json`. |
| `WEAVEROS_CHECK_PORTS` | The ports that the runner gave to a check. |
| `WEAVEROS_TEST_PORTS` | Among which ports the runner finds some: `21000-21899`. |
| `WEAVEROS_CHECK_GH` | The check of the git windows: a stand-in for GitHub's own program, `gh`. |
| `WEAVEROS_CHECK_GH_STATE` | What that stand-in has been told so far. |
| `WEAVEROS_CHANCE` | How many seconds the check that presses at random in the git windows goes on, and the number it begins with: `240,41`. |
| `WEAVEROS_NEEDS_LIST` | Another list than `kit/needs/needs.json`, for the check of the helper. |
| `WEAVEROS_DOOR` | What the terminal tells the desk that it starts: where their pipe is. Nobody sets it. |
| `LIVING_SESSION_CORE` | What the session's program tells the core it loads: which file that is. Nobody sets it. |
| `LIVING_SESSION_SINCE` | The same: since when the process runs. Nobody sets it. |

<!-- to here -->

### Add an option

Each has one home, a row in [`kit/options.json`](../kit/options.json): its name, what it may be, what it is by itself, and its sentence. The
file that is made, what `config` says and the tables here all come from there. A program reads it by
[`kit/options.py`](../kit/options.py) or `core/options`, and `python kit/options.py page` writes the tables anew.
`python weaveros.py test --only options` is red for an option without its sentence, for one that nothing reads, and for a
page or a file that is not as the list has it.

## Closing summary

You should now be able to do the following:

- Change the letters, the [colours](themes.md), the key and the place of the terminal, and go back again.
- Say what happens when a row of your file is wrong, and find that row.
- See what counts now, and where it comes from.
- Say why some things are no option, and where they are decided.
