# WeaverOS for Windows

A place on your PC for small applications of your own. This folder is all of it, for a 64-bit PC. It needs no
administrator, and nothing else on your PC. It is made and tried on Windows 11; on Windows 10 it may well run, and nobody has tried it yet. What
you will see there for certain: the title bars of its windows keep Windows' own colours.

## Open it

**From your Start menu**, if you used the installer. **From the .zip:** unpack all of it to where it can stay, such as
`C:\WeaverOS`, and open `weaveros.exe`. When Windows says that it protected your PC, press `More info` and `Run anyway`, if you
have it from somebody you know.

It asks your name, and shows what there is to begin with. **A tour of the house** shows you around in ten minutes, with one
game; **Grow a plant** teaches you slowly. Say yes when WeaverOS asks: nothing from others runs here before you do. `Escape` puts the window away, `Ctrl+Alt+W` brings it back, and `help` in it has the words you need first.
`F3` has small quests, by which you learn it as you do it. After your PC was off, open it again: all is there as it was.

## Where to go from here

| You want to | Read |
|---|---|
| have applications, get newer ones, be rid of them | [Your applications](docs/your-applications.md) |
| know the window you type in | [The terminal](docs/terminal.md) |
| have larger letters, another key, sound | [What you can set](docs/options.md), or type `config open` |
| have it look otherwise | [How it looks](docs/themes.md), or type `theme` |
| know what a program is that you see running, or what to do when something is wrong | [What runs](docs/keeper.md) |
| let an agent in, and know what it can do and what it cannot | [Agents, and what asks you](docs/agents.md) |
| build an application, or have your agent build it | [`AGENTS.md`](AGENTS.md). It takes the installer for builders, which brings the folders `source` and `tools` |

## A newer one

**With the installer:** type `update` in WeaverOS and press Enter. It asks GitHub whether there is a newer one, and says what is new in it. Another Enter fetches the installer, holds it
against the sum that is published with it, and lets it put the newer one into this one's place. Then WeaverOS closes for some seconds and comes back as the newer one, with what was open. What
you made stays.

- GitHub is asked when you type `update`. It is asked by itself, at most four times a day, only if you said yes to that at the first start; then WeaverOS says beside your name that there is a newer one.
  It hears the address of your network, and nothing else of you. `newer_from_web` in [your file](docs/options.md) changes your answer.
- What comes is from the account on GitHub that WeaverOS is from. Its number is in the program, and stays the same when the account is called otherwise. When the page is another account's, `update` says so and takes
  nothing from there. When GitHub does not say whose it is, as when it has answered too many from your network, `update` tells you: Enter looks again, and `y` has it all the same.
- You can also fetch the newer installer yourself and open it, while WeaverOS runs. WeaverOS then says that a newer one is there, and `restart` goes on in it.

**From the .zip:** put the newer folder beside this one, `quit`, open the newer `weaveros.exe`, and type `update a newer build`. It asks
you, and goes on in the newer one with all it kept. Then you can delete the older folder.

## To be rid of it

**With the installer:** Windows' `Settings`, `Apps`, `Installed apps`, WeaverOS, `Uninstall`. It closes all of it, says how large
what you made is, and asks whether you want to keep that.

**From the .zip:** type `stop`, then `quit`, and delete this folder.

What you made is not in here but in `%USERPROFILE%\.weaveros`, and the source of what you build in
`%USERPROFILE%\weaveros-applications`. Delete those only if you want nothing kept.

[`SOURCE.txt`](SOURCE.txt) says where the source of all this is, and [`LICENSE`](LICENSE) under which licence.
