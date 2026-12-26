# How it looks

## Summary

The terminal has seven looks, and any number of your own. `theme` lists them, `theme ember` puts one on, and `theme new mine` begins one of yours from what you see at that moment: a file with
every colour and what it is for. What you save in it is seen at once.

## Put one on

| You type | It does |
|---|---|
| `theme` | lists what there is, and which one it is now. A click on one of them puts its word onto your line |
| `theme ember` | puts that one on, and it stays, also when the window opens again |
| `theme dark` | goes back |

`colors = ember` in [your file](options.md) says it for good, and no program writes there for you. What you put on by hand goes before it, until you write another one there.

| Name | How it is |
|---|---|
| `dark` | as it is by itself: dark and calm, each thing on a ground of its own, blue only where you are |
| `light`, `contrast` | dark letters on light, as on paper; white on black, with a line at every edge |
| `ember`, `slate`, `night` | dark as well: warm and brown; grey and softer, for a room with light in it; almost black, for late hours |
| `dark-before` | dark as it was until 25 December 2026, on one ground with thin lines between |

## Change a colour where you see it

`F4`, and a right click on what is to be another colour. It asks which of those that stand there: the place, its words, the bar beside them. Then `l` and `d` make it lighter and darker, `m` and `g` stronger and
greyer, `h` goes round the hues, each for as long as you hold it, and a click takes one of the colours in the row. `c` lists all of them, without the mouse. All of the window shows it at once.

- **One that came with WeaverOS stays as it is.** The first change begins a theme of your own from it, `dark-mine`, and puts it on. Each change is written into its file, in the row where that colour stands, and whatever else you wrote there stays.
- **`z` takes it back**, and so does `Alt+Shift+Z` later on, among [what you did to the places](terminal.md#the-whole-screen).
- **It goes no further than words can be read.**

## Make one of your own

`theme new mine` writes `themes\mine.theme` in your WeaverOS folder, opens it and puts it on. `theme open mine` opens it again. These few rows are a whole theme:

```text
theme Moss
ground: #0b0f0b
panel: #171d17
accent: #9ccf6a
chosen: panel mixed accent 0.2    # the row that is chosen
```

| Name | What it is for |
|---|---|
| `ground`, `panel`, `title`, `chosen`, `field`, `raised`, `key` | what things stand on, from the back to the front: the window, a place, the row with its name, the chosen row, where you type, a button or a menu, the cap of a key |
| `line`, `rim` | between two things; around a button and around where you type |
| `text`, `faint`, `on-key` | words; words that are only said beside others; the letter on a key's cap |
| `accent`, `on-accent` | where you are: what is chosen, and what has the keys; words on it |
| `theirs`, `ask`, `good`, `danger` | the bar beside what somebody else wrote; what waits for you; done; wrong |
| `rounded` | how round the corners are, from 0 to 16 |

- **What you do not say is as in `dark`**, and what is worked out there follows you: with another `accent` the chosen row is another one too. `from ember.theme` begins from another one instead.
- **A colour** is `#rrggbb`, or as the web writes it (`rgb(...)`, `hsl(...)`, `oklch(0.7 0.1 250)`), or another name's, changed: `faded 0.5`, `mixed panel 0.8`, `lighter 0.1`, `darker 0.1`, `lightness 0.8`, `chroma 0.05`, `hue 120`, `rotated 60`. `readable(accent)` is black or white, whichever can be read on it.
- **Places are told apart by `panel` on `ground`.** Where the two are as good as the same, there is a line between places instead.
- How large the letters are is no theme's: that is `letters` in your file. `text-size` and `font`, which the older kit's themes have, do nothing here, and neither do names such as `calendar.today`.

## What a theme cannot do

A theme may come from anybody, so it can do nothing but colour.

- **Every word can be read, whatever it says.** Words have 4.5 to 1 on all that they stand on, and the bar beside somebody else's words 3 to 1 ([WCAG's numbers](https://www.w3.org/TR/WCAG22/#contrast-minimum)). What has less is brought up, as far as it takes, and you are told what became of it: `` `faint` is #9b979f here and not #3a3344 ``.
- **It names no file outside its folder.** `from` finds what lies in `themes`, or one of those that came with WeaverOS. A path, and a link that lies there, are not followed.
- **A mistake costs only its own row.** It is said with its number, as in `config.txt`, and what the row was to say is as in `dark` meanwhile.
- A program in a tab, root's window and what the session asks you have colours of their own, which no theme changes.

## Closing summary

You should now be able to do the following:

- Put on a look, and go back to the one before.
- Change a colour where you see it, and take that back.
- Make one of your own, and see each change as you save it.
- Say what happens to a word that could not be read, and to a row with a mistake in it.
- Take a theme from somebody else, and know what it can do.
