# WeaverOS {version}

A place on your PC for small applications of your own. Each has a window, goes on tomorrow where it was today, and can be
changed while it is open: have one that somebody made, or say what you want and watch an agent such as Claude Code build it.

It is young. Expect rough edges, and tell the one who gave it to you about them.

## Put it onto your PC

You need Windows 11. You need no administrator, and nothing else.

1. Take **`weaveros-{version}-windows-x64-setup.exe`**. (Do you want to build applications yourself, or have your agent do it? Then take
   `weaveros-{version}-windows-x64-builder-setup.exe`: the same, with the source and the tools that build them. It also wants Python, and
   offers to get it.)
2. **Your browser warns you.** Nobody has fetched this file before you, and that is all it knows. In Edge: rest the mouse on the file in the list of downloads, press `...`,
   then `Keep`, then `Show more`, `Keep anyway`. In Chrome: the arrow beside the file, then `Keep`. In Firefox: the arrow beside the file, then `Allow download`.
3. Open the file. **Windows shows a blue window: "Windows protected your PC".** It says so of every program whose maker it does not know, and this one is not signed yet.
   Press `More info`, then `Run anyway`.
4. The installer tells you on its last page what it will do. Press `Install` when you agree.

**Do this only if you have the file from somebody you know**, who told you to expect it. `SHA256SUMS` has the number of each file: in PowerShell,
`Get-FileHash <the file>` says the number of yours, and the two are the same when nobody changed it on the way.

**If Windows says "Smart App Control blocked an app that may be unsafe"**, there is no `Run anyway`. Some PCs that came with Windows 11 are set up so. Do not switch it off for our sake: WeaverOS has to be signed before it runs there.
Please say so to whoever gave you the file.

**If your virus scanner stops one of its programs**, do not allow what you are not sure of. Write to whoever gave you this, with the scanner's exact words. WeaverOS runs three programs, in the folder that you put it in or in `.weaveros` in your own folder: `weaveros.exe`, the strip you type in; `living-session.exe`, which your applications run in; and `weaveros-keeper.exe`, which starts that again should it ever fall over. Once it is in, its folder `docs` has more about them, in `keeper.md`.

## Your first five minutes

1. WeaverOS opens as a dark strip across the top of your screen, and asks your name. Enter takes the one that your PC calls you by.
2. It shows what there is to begin with. Choose **Grow a plant**: six small things to do, and you know how it all works.
3. WeaverOS asks you before anything new runs. Press `Yes, put it in`.
   {sound}
4. `Escape` puts the strip away, and `Ctrl+Alt` with the key left of the `1` brings it back. Whatever you typed there and lost, `Ctrl+Z` brings back.

Tomorrow it is in your Start menu: type `weaver`, and press Enter. All is there as it was.

{games}

## A newer one, and away with it

- **A newer one:** open its installer, also while WeaverOS runs. All that you made stays.
- **Something is missing or broken:** open the same installer again. It puts each file there anew.
- **Away with it:** `Settings`, `Apps`, `Installed apps`, WeaverOS, `Uninstall`. What you made stays in `.weaveros` in your own folder until you say otherwise, and it asks you.

## Which file is which

| File | For |
|---|---|
| `weaveros-{version}-windows-x64-setup.exe` | who uses it |
| `weaveros-{version}-windows-x64-builder-setup.exe` | who builds applications, and their agent |
| `weaveros-{version}-windows-x64.zip` | who wants no installer: unpack all of it, and open `weaveros.exe` |
| `weaveros-{version}-source.zip` | the source of all of it, as its licence, the AGPL-3.0, gives it to you |
| `SHA256SUMS` | the number of each file |

## On Linux

{linux}

On Linux the two games are not on the first card: `get field` and `get realm` bring them.

## For whoever builds: what it is made of, and how it was tried

{commits}

{tried}
