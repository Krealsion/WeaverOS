# Core

The small libraries the session is made of, each a folder with its own cases. A piece may link any of
them by its target's name.

| Folder | Target | What it is |
|---|---|---|
| `held` | `living-held` | a weave's state put down on disk and picked up again, so that what ran comes back after a restart; nothing is asked of the weave (`held.hpp`) |
| `store` | `living-store` | a private space on disk for each guest and each piece, each value whole or not there (`space.hpp`), and a piece's way to its own (`store.hpp`) |
| `mail` | `living-mail` | the letters: their shapes (`mail.hpp`) and the post office that keeps them |
| `log` | `living-log` | the logs: their shapes (`log.hpp`) and the file each is kept in |
| `apps` | `living-apps` | the applications that are installed, each version whole or not there though the power go (`folder.hpp`), what each kept before another build came (`copies.hpp`) and what of it that one knows nothing of (`missing.hpp`), and a .zip read with nothing of the system's (`zip.hpp`) |
| `fetch` | `living-fetch` | one question to one https address, by what the system has for it: WinHTTP on Windows, libcurl on Linux (`fetch.hpp`) |
| `places` | `living-places` | where applications are to be had: the list, a repository on GitHub, and what its newest release says and has (`places.hpp`) |
| `options` | `living-options` | what the person set in their `config.txt`, and what counts where they said nothing (`options.hpp`; [the page](../docs/options.md)) |
| `theme` | `living-theme` | colours, sizes and words found by name in a text that anybody wrote, each colour in any standard way or worked out from another (`theme.hpp`, `colour.hpp`); the terminal's look is made of it ([the page](../docs/themes.md)) |
| `who` | `living-who` | who may say what to the session: what is a person's alone, a row each, and what is everybody's (`who.hpp`) |
| `home` | `living-home` | which session's home a piece runs in, and that session's own copy of a file (`home.hpp`) |

## When what a piece keeps changes its shape

What is picked up goes through Loom's gate. When a weave's state has another shape than what was kept,
the kept file is moved aside as `<name>.held.refused-<time>` and the weave starts as new; nothing is
lost. A weave can carry the old shape along and say how it becomes the new one (`held/upgrade.hpp`):

```cpp
namespace v1 { struct Book { /* ... */ ZEN_SHAPE(Book, 1, ZEN_FIELDS(/* ... */)); }; }
LIVING_UPGRADE(bytes) {
  return living::upgrade_from<v1::Book>(bytes, [](const v1::Book& old) { Book b; /* ... */ return b; });
}
```

A Zengine piece needs none of this: what `ZEN_KEEP` names is found again by its member's name. A name that is another one now is
not found, and no gate refuses it: [what a maker does then](../docs/start.md#when-you-rename-what-is-kept). Whatever it is, the session
sets aside what was kept before another build has it (`apps/copies.hpp`).
