# Your repositories

`push` shows what your repositories have that was not sent yet, and sends it after your yes. `commits` shows what is new in
them, to read. Both are text programs in a tab of [the terminal](terminal.md), take Python and Git, and run in any terminal:

```powershell
python kit/git/repos.py push
```

## Which repositories

`+` names a folder: every repository in it, up to four folders deep, stands in the list from then on. What was built or fetched is passed
over (`build`, `node_modules` and their like). The repository that you start it in is there by itself, and WeaverOS's own source as long as
you have named none. The folders are kept in `.weaveros\git\repositories.json` in your own folder.

Each has a letter. Its row says the branch you are on, where that goes, how many commits would go, and below it what is in the way:
something newer there, files that are not committed, no place to go to. Where one line of Git would help, it stands there for you to type.

## Sending

1. Press the letters of those that are to go, or `*` for all that can.
2. `Enter` goes into one: its commits, folded under the merges that brought them, its files, what is not committed, and what to look at
   first. `Enter` again opens a commit or a file, and `Escape` goes back.
3. `p` shows **all that will be done**: the lines of Git as they are run, the address, the branch, and each commit by its name.
4. `y` sends it. One goes after another, and each says how it ended.

**Nothing goes by force**, and there is no switch for it: where something newer is there, Git refuses, and you are told. The line names
one commit and one branch, so no tag goes along, no other branch, and nothing that was committed after you looked: what moved in between
is shown again before anything is sent.

**One that needs another waits for it.** When `weaveros.json` names a commit of Zengine that is not there yet, Zengine goes first. If it
does not arrive, WeaverOS is not sent, as nobody else could build it.

**A sign-in** is Git's own. When a place wants one, `l` runs the line in the terminal itself, where Git asks you, or opens its window.
Nothing that you type there is seen or kept by WeaverOS.

## What is looked for before

What is sent is not taken back. So every commit that would go is looked at, not only the last: what one put in and a later one took out
goes along all the same.

| It finds | How |
|---|---|
| Secrets | private keys, tokens of GitHub, GitLab, Slack, Amazon, Google, Anthropic, OpenAI and others by their form; a password in an address; `token = "..."` with something drawn by lot in it |
| Files of keys | by their name: `id_ed25519`, `.env`, `*.pem`, `*.pfx`, `guests.json` and their like |
| Large files | over 5 MB; GitHub takes none over 100 MB |
| This PC | a path that is really here, and the PC's name |
| Whose it is | another author than you, by the mail that Git has of you; a line that credits an AI, or names a co-author |
| What is not done | the marks of a merge, and a title that begins with `fixup!` or `wip` |
| What nobody else could get | a commit of another repository that is named in it and is not there |

Each says its file and row, and a secret is never shown. Then `y` is not enough: `s` asks for a word. It finds what has a form. A password
in a sentence, or a name that should not be told, it does not.

## A pull request

`o` on a repository that goes to GitHub opens one: your commits go to a branch of their own there, and into `main` once somebody has
looked. The window begins with a title and a text made of your commits, and `t` and `w` write them over. `b` names the branch, `e` the one
that it should go into, and `d` makes it a draft. Both lines that will run stand there, and `y` runs them. Then you have its address, to
open or to copy.

The title and the text are looked at as commits are, since the merge writes both into the history: a line that credits an AI, or names a
co-author, is held.

It is opened by GitHub's own tool `gh`, with your sign-in there: `needs git` in the terminal gets it, and `gh auth login` signs you in, once.
Without it the branch is sent all the same, and GitHub's own page opens in your browser with the title and the text in it.

**A repository that is not at GitHub yet**: `m` shows the two lines that make a place for it, one private and one public. That choice is
yours, and nothing here makes it. As soon as the place is there, the list says so.

## What is new

`commits` shows the same, to read: since each was last sent, or with `s` since a time or a commit. `commits --since yesterday` and
`commits --since "9 hours ago"` begin there. In a commit `n` and `b` go to the next one and the one before.

`python kit/git/repos.py push --plain` says as text what would be done, and does nothing.
