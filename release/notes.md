# WeaverOS {version} (pre-alpha)

WeaverOS is a seed. The beginning of a network. The start of a dream.

The hope is to give you a place you can own and control. Security, privacy. But this place should also empower. Let you inspire with your fine craftsmanship, or rapidly develop to prove new ideas.

There is much to work on. Much is yet to be tested by human hands, even. But from this spot, with the program that you download today never truly shutting down, a forest will grow. An environment you call home because it's furnished the way you want it, look, feel, security, power.

Use this first glance to give feedback: better hotkeys, new commands (or kinds of requests you'd want automated like commands), new windows, visual customization options, or any way you'd like to be able to express yourself. Think both personal and private as well, as a public profile and a personally shared experience might be very different.

I welcome the most outrageous ideas of how to use this to encourage productivity, inspiration, and love.
{new}
## Install it

This section is for Windows. You don't need administrator rights. For Linux, see below.

**On Windows 10?** Come in. We made and tested it on Windows 11, and nobody has told us yet how it runs on 10. The installer says so and lets you go on. Something may look or work differently, and you can remove it at any time. Please tell us how it went.

1. Download **`weaveros-{version}-windows-x64-setup.exe`** from the files at the end of this page.
2. **Your browser will warn you**, because hardly anyone has downloaded this file yet.
   - **Edge:** point at the file in the download list, click `...`, then `Keep`, `Show more` and `Keep anyway`.
   - **Chrome:** click the arrow next to the file, then `Keep`.
   - **Firefox:** click the arrow next to the file, then `Allow download`.
3. Open the file. **Windows says "Windows protected your PC"**, as it does for every program it doesn't know. This one is not signed yet. Click `More info`, then `Run anyway`.
4. The last page of the installer lists what it will do. Click `Install` if you agree.

**Please do this only if someone you know told you to expect this file.** To check your download, run `Get-FileHash <the file>` in PowerShell and compare the result with its line in `SHA256SUMS`.

**Do you want to build apps, or have your agent build them?** Then take `weaveros-{version}-windows-x64-builder-setup.exe` instead. It is the same, plus the source and the build tools. It needs Python, and offers to get it for you.

### If something stops you

- **"Smart App Control blocked an app that may be unsafe":** there is no way past this one until WeaverOS is signed. Please don't turn Smart App Control off for it. Just let us know.
- **Your antivirus stops one of the programs:** don't allow anything you are unsure about. Tell whoever sent you here, with the exact words it uses. WeaverOS runs three programs: `weaveros.exe` is the window you type in, `living-session.exe` runs your apps, and `weaveros-keeper.exe` starts that again if it ever crashes. They are separate on purpose: closing the window, or a crash in it, never takes your apps down.

## Your first five minutes

1. WeaverOS opens as a dark strip across the top of your screen and asks for your name. Enter takes the name your PC suggests.
2. It asks whether it may tell you when there is a newer version. Enter means yes.
3. It shows what you can start with. Pick **Grow a plant**: six small steps, and you know how everything works. Or type `tour`, and it shows you around in ten minutes.
4. Before anything from someone else runs, WeaverOS asks you. Click `Yes, put it in`.
5. `Escape` puts the strip away, and `Ctrl+Alt+W` brings it back.

While you type, the row under your line tells you what Enter will do. If you lose something you typed, `Ctrl+Z` brings it back.

Apps can make sound. To mute the plant, click `Sound on` at the top of its window. To mute everything, type `config open`, change `#sound = yes` to `sound = no`, save, and type `restart`.

Close it, shut your PC down, or even let it crash: WeaverOS is in your Start menu, and everything comes back as you left it. After a crash, the last 15 seconds may be missing.

## What you can do with it now (pre-alpha)

| Press or type | What it does |
|---|---|
| `Ctrl+Alt+W` | One hotkey to your terminal, from anywhere. It's basic for now, but your tools, your creations, your downloads and a shell are all one line away: `shell` for PowerShell, `run bash` if you have bash |
| `F3` | Help you learn by doing: small quests in a practice room where you can't break anything |
| `F11` | WeaverOS on the whole screen, and back to the strip |
| `theme` | Seven color themes. `theme ember` tries one, and you can make your own |
| `live field` | See what a running app remembers, and change it while it runs |
| `add grace` | Let an AI agent in, under a name you choose. You need the agent itself first, such as Claude Code or Codex (`needs agents` helps with that), and it needs one line of setup on its side. `agents.md` in the `docs` folder has the line for each, and says what an agent can and can't do |

## Demo Games

These are the currently publicly available packages that I am personally offering. None of them are hand-made, and most serve purely as demos and examples.

The Field and The Realm are downloaded from their own GitHub pages when you pick them.

- `begin` shows **Grow a plant**, a small game that teaches you the basics.
- `get field` brings you **The Field**, a tower defense: hire recruits, send them where the enemies come through, and hold the keep.
- `get realm` brings you **The Realm**: four heroes, a keep and a dark land. You plan each turn, then watch it play out second by second.

## Update, repair or remove it

- **Update:** type `update` and press Enter. You see what is new, and another Enter installs it. Everything you made stays.
- **Repair:** run the same installer again.
- **Remove:** open Windows `Settings`, `Apps`, `Installed apps`, find WeaverOS and choose `Uninstall`. It asks whether to keep what you made, which is in the `.weaveros` folder in your user folder.

## Anything you or your agent builds

A list, a timer, a scoreboard for your card night. All of it is yours. Tools for isolating a piece of it, and sharing it back into the project as you choose, are being worked on.

## What is still missing

- **A signature.** That is why your browser and Windows warn you.
- **macOS.** Linux works, with less around it.
- **Automatic updates.** WeaverOS never updates by itself. Type `update` to see what is new, and press Enter to install it.
- **Many testers.** It was built and tested on one PC. Yours may show something nobody has seen yet, so please tell us.

## Linux

It's made for 64-bit PCs with Ubuntu 24.04, Debian 13, Fedora 39 or newer. Anywhere else, the installer tells you what speaks against it, and lets you try.

1. Download `install.sh`. It fetches the rest itself.
2. Run `sh install.sh`. It shows what it would do, and does it when you press Enter.
3. Type `weaveros`.

Linux support is newer than Windows support. So far only test machines have run it, so your eyes count double here. Some things are different:

- Help's quests can be read but not played, because there is no practice room yet.
- No key brings the strip back by itself. You can set one in your desktop's settings that runs `weaveros --show`.
- `update` tells you where to get a newer version, but doesn't install it.

## The files

| File | What it is |
|---|---|
| `weaveros-{version}-windows-x64-setup.exe` | WeaverOS for Windows. This is the one most people want |
| `weaveros-{version}-windows-x64-builder-setup.exe` | The same, for building apps |
| `weaveros-{version}-windows-x64.zip` | Windows without an installer: unpack it and open `weaveros.exe` |
| `install.sh`, `weaveros_{version}_amd64.deb`, `weaveros-{version}-linux-x64.tar.gz` | WeaverOS for Linux |
| `weaveros-{version}-source.zip` | The complete source, under the AGPL-3.0 |
| `CHANGELOG.md` | What is new in each version |
| `SHA256SUMS` | Checksums of all files |

## How it was built and tested

{commits}

{tried} On Windows it was tested with an NVIDIA graphics card only.
