# Your repositories

## Summary

Four words in WeaverOS's terminal are windows on Git, for all of your repositories at once. This page says what each does, and what is looked at before
anything leaves your PC.

| You type | It shows |
|---|---|
| `commits` | what is new in them, to read |
| `commit` | what you changed, and takes it into a commit |
| `push` | what was not sent yet, and sends it after your yes |
| `pulls` | the pull requests that are open, to read, answer and merge |

The keys that count stand in the last row of each. What you do beside them in a shell stands in them, and what you do in them is there for Git. They take
Python and Git, and `needs git` gets what is missing. In another terminal the same is `python kit/git/repos.py push`, from WeaverOS's folder; `--plain` behind it says as text what would be done, and does nothing.

## Which repositories

`+` names a folder: every repository in it, up to four folders deep, stands in the list from then on. What was built or fetched is passed
over (`build`, `node_modules` and their like). The repository that you start it in is there by itself, and WeaverOS's own source as long as
you have named none. The folders are kept in `.weaveros\git\repositories.json` in your own folder.

Each has a letter. Its row says the branch you are on, where that goes, how many commits would go, and below it what is in the way:
something newer there, files that are not committed, no place to go to. Where one line of Git would help, it stands there for you to type.

## A commit

`commit` lists what you changed and is in no commit yet. In a repository each file has a letter, which takes it into the commit or leaves
it, and `*` does so with all. `Enter` opens a file in the places that changed, each with a letter of its own, so that two matters in one
file become two commits. The files themselves are never changed.

`m` writes the message: a title that says what holds from now on, an empty row, and why. It is kept as you type, also when you close the
window. Under it stands what the project says about commits in its `CONTRIBUTING.md`, and what of yours is not so.

`p` shows the whole commit, who it is by, and what one would not want in it ([the same as before sending](#what-is-looked-for-before)). `y` commits it. A hook of
yours is heard as always. `push` sends it.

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

`p` sends your commits straight to their branch. `o` opens a pull request instead: they go to a branch of their own at GitHub, GitHub tries
them there, and they are in `main` once you merge it.

**It speaks to people.** Its page asks for four things, in the order in which somebody reads them who did not follow the work: `1` a title,
`2` what gets better, and for whom, `3` what stays as it was, `4` how it was seen to hold. Begin with `1`, and one leads to the next. The
commits stand below, folded; `f` opens them. They tell their own story, so a list of them is no text: a text that says nothing, or only
that, and a title that is one commit's, are asked about before your `y`. `w` opens the whole text as it goes out. What you write is kept
until it is open, also when you close the window.

**An agent can lay it ready.** In the folder that `outbox` in `config.txt` names, `pull-requests/garden.md` is for the repository
`garden` at GitHub: `# The title` in its first row, `for <the commit>` in the next, and then the text. The page begins with that when
you stand on just that commit, says that an agent of yours wrote it, and you read and change it before your `y`. One for another commit
is never taken by itself: the page says that it lies there, and for which, and `a` takes it.

`b` names the branch, `e` the one that it should go into, and `d` makes it a draft. Both lines that will run stand there.

**What comes next** stands on the page that follows, as a list that ticks itself off: GitHub tries it, which takes about ten minutes for a
project that is built on Windows and on Linux; then `g` merges it, with a merge commit. When something is in the way, it says what: a check
that is red, by its name, or that still runs. You can close the window meanwhile. `Tab` in the list of `push`, or `pulls`, shows all that
are open.

**When you committed something more**, `o` again sends that on top of the one that is open.

**Several that need each other** go one after the other: press their letters, and then `o`. The list has them in their order, says of each
where it stands, and `Enter` does what comes next: opens it, or goes to it to merge it. After a merge, one line of Git brings it to your PC;
it stands there for you to copy.

The title and the text are looked at as commits are, since the merge writes both into the history: a line that credits an AI, or names a
co-author, is held.

It is opened by GitHub's own tool `gh`, with your sign-in there: `gh auth login` signs you in, once.
Without it the branch is sent all the same, and GitHub's own page opens in your browser with the title and the text in it.

**A repository that is not at GitHub yet**: `m` shows the two lines that make a place for it, one private and one public. That choice is
yours, and nothing here makes it. As soon as the place is there, the list says so.

## Looking at somebody's pull request

`pulls` lists what is open at GitHub in all of your repositories: who wrote it, how large it is, what the checks say, and whether somebody
answered. A letter goes into one, and `Tab` through it: what it says and its checks, all that it changes, its commits.

In the change, `Enter` at a row says something there. It stays with you, also when you close the window, until you send it: `v` is your
answer to the whole. `1` takes it, `2` asks for changes, `3` only says something, and all that you said at its rows goes along in one go.
GitHub lets nobody take a pull request of their own.

Under each stands what is in the way of its merge, or that nothing is. `g` merges it. Before that you see what the checks say, whether somebody asked for changes, and how it goes in: as a merge commit, which
keeps each commit as it is, as one new commit, or each made anew. Where another repository of yours names one of its commits, only the first
keeps that one, and it is said.

An answer and a merge are always about the very commit that you looked at. If something was added meanwhile, nothing is sent, and you see it
first. This takes `gh` too.

## What is new

`commits` shows the same, to read: since each was last sent, or with `s` since a time or a commit. `commits --since yesterday` and
`commits --since "9 hours ago"` begin there. In a commit `n` and `b` go to the next one and the one before.

## Closing summary

You should now be able to do the following:

- Read what is new in all of your repositories, and commit a part of what you changed.
- See every line that will run before something is sent, and what would better not go.
- Open a pull request, and read, answer and merge somebody's.
