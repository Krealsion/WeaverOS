# WeaverOS for Linux

A place on your PC for small applications of your own. This folder is all of it, for a 64-bit PC with Ubuntu 24.04, Debian 13,
Fedora 39, or a newer one of these.

## Open it

**From your menu, or by typing `weaveros`**, if you used `install.sh` or the package. Or put this folder where it can stay, such
as `~/.local/opt`, and open the `weaveros` in it.

It asks your name, and shows what there is to begin with. Take **Grow a plant**, and say yes when WeaverOS asks: nothing from others runs here before
you do. `Escape` puts the window away, and opening it once more brings it back; `help` in it has the words you need first. To have a key for
that, let your desktop's own keyboard shortcuts run `weaveros --show`. After your PC was off, open it again: all is there as it was.

## Where to go from here

| You want to | Read |
|---|---|
| have applications, get newer ones, be rid of them | [Your applications](docs/your-applications.md) |
| know the window you type in | [The terminal](docs/terminal.md) |
| know what is another way here than on Windows, and in WSL | [On Linux](docs/linux.md) |
| have larger letters, sound | [What you can set](docs/options.md), or type `config open` |
| have it look otherwise | [How it looks](docs/themes.md), or type `theme` |
| know what a program is that you see running, or what to do when something is wrong | [What runs](docs/keeper.md) |
| let an agent in, and know what it can do and what it cannot | [Agents, and what asks you](docs/agents.md) |
| build an application, or have your agent build it | It takes WeaverOS's source: [`SOURCE.txt`](SOURCE.txt) says where that is |

## A newer one

`update` in WeaverOS asks GitHub whether there is a newer one, and says where. Install it as you did this one, or put the newer folder in this one's place. What runs goes on as it was, in its own copy. Open
WeaverOS anew and type `update a newer build`: it asks you, and goes on in the newer one with all it kept.

## To be rid of it

Type `stop`, then `quit`. Then `sudo apt remove weaveros` for the package, or `sh ~/.local/opt/weaveros/install.sh --remove` for
`install.sh`; a folder that you put there you delete.

What you made is not in here but in `~/.weaveros`. Delete that only if you want nothing kept.

[`SOURCE.txt`](SOURCE.txt) says where the source of all this is, and [`LICENSE`](LICENSE) under which licence.
