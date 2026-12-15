# Plugins (experimental)

A plugin tells the menu about another program on the card, an emulator or an app, so that its games are on the shelf with
the others and start from there, as WiiFlow's plugins do. The menu lists the program's game files, shows their covers, and
starts the program with the game named in its arguments, the way the homebrew menu starts a program.

Nothing of the program is changed or bundled: the plugin is one small text file.

## Where

```
/nx2-flow/plugins/<id>.ini      one file a plugin; <id> is its name for the menu (views.txt says plugin:<id>)
```

The menu reads them at each scan (when it opens, and after Settings > Rescan library).

## The file

Lines of `key = value`. Lines starting with `#`, lines with no `=`, and a `[PLUGIN]` line (as WiiFlow's) are skipped.

| key | what it says |
| --- | --- |
| `name` | What its games are: their kind on the shelf, and the name of the view the menu adds for them. |
| `nro` | The program, a path of the card (`/switch/<it>/<it>.nro`; `sdmc:` before it is fine). |
| `folders` | The folders its games are in, `\|` apart. |
| `folders_from` | `<settings file>\|<key start>`: more folders, read from the program's own settings: every key that starts so and ends in a number. Only folders of the SD card (`sdmc:/...`) are taken. |
| `extensions` | The endings of its games' files, `\|` apart, no dots needed. |
| `depth` | How many levels of folders inside those are looked into. 2 when not said; 0 for none. |
| `arguments` | The program's arguments after its own path. Placeholders below. |
| `read` | `disc`: read each file's header for the game's code and title (GameCube and Wii discs: iso, gcm, wbfs, ciso, rvz, wia). `none` (or not said): the file's name is its title. |
| `covers` | The GameTDB site its games' covers are on (`wii`, which has the GameCube's too), for Settings > Download covers. Only for games whose code was read. |

Placeholders in `arguments`, as WiiFlow's:

| placeholder | becomes |
| --- | --- |
| `{path}` | the game's file as the program opens it: `sdmc:/games/wii/Game.rvz` |
| `{file}` | its file's name: `Game.rvz` |
| `{name}` | its file's name with no ending: `Game` |
| `{title}` | what the shelf calls it |
| `{id}` | its code (`read = disc`), else nothing |
| `{nro}` | the program, `sdmc:/...` |
| `{menu}` | this menu, `sdmc:/switch/nx2-flow/nx2-flow.nro`: for a program that can be told where to go back to |

Put quotes around a placeholder that may have spaces: arguments are cut at the spaces outside quotes. A `"` in a file's
name or title is given as `'`.

A game's title is its disc's own when the header has one in plain letters, else its file's name with what comes from the
first ` (` or ` [` on taken off and `_` as spaces (`Game_Name (USA) [v1].iso` is "Game Name").

## Covers

A plugin's game with a code uses the same folder as the rest: `/nx2-flow/covers/<code>.png` (or `.jpg`) for the front,
`/nx2-flow/covers/full/<code>.png` for the whole case. With `covers = wii`, Settings > Download covers fetches them from
`art.gametdb.com/wii/coverfull/<region>/<code>.png` and `.../cover/...`. A game with no cover shows its program's icon.

## Views

The menu adds a view for each plugin the first time it sees it (`plugin:<id>`, named by its `name`); a view deleted by
the user is not added again. In Settings > Views and folders a view's source can also be `Plugins` (every plugin's games)
or any one plugin. The `Everything` view has them too.

## Example: dolphin-nx (GameCube and Wii)

[dolphin-nx](https://github.com/NaGaa95/dolphin-nx) is Dolphin for the Switch and, as `dolphin-nx2.nro`, for the Switch 2
under kaiHEN. It starts a game given as `--game "<path>"` and keeps its own list of game folders in
`sdmc:/switch/dolphin/launcher.ini` (`Library/Source0`, `Library/Source1`, ...), which `folders_from` reads.

[`plugins/dolphin.ini`](plugins/dolphin.ini):

```ini
[PLUGIN]
name = GameCube and Wii
nro = /switch/dolphin/dolphin-nx2.nro
folders = /games/wii|/games/gamecube|/wbfs
folders_from = /switch/dolphin/launcher.ini|Library/Source
extensions = iso|gcm|tgc|wbfs|ciso|gcz|rvz|wia|nfs|wad|dol|elf
arguments = --game "{path}"
read = disc
covers = wii
```

## Going back to the menu

The menu starts the program through the homebrew loader (`envSetNextLoad`) and ends. When the program ends without
naming another one, the homebrew loader opens the homebrew menu (`sdmc:/hbmenu.nro`), as after any homebrew. dolphin-nx,
after a game started with `--game`, goes on to its own launcher, and leaves to the homebrew menu from there.

So a program comes back to nx2-flow only if it can be told to: an argument naming what to start when it ends (`{menu}`).
For dolphin-nx that would be a small change of its own: an argument such as `--return "<nro>"` that, after a game started
from its arguments, starts that NRO (`envSetNextLoad`) instead of its launcher, also after its Vulkan restart and its
deko3D runtime's hand-off (both start its launcher again today).

## Not yet

- Games on a USB drive or a PC (Settings > Games from): only the SD card's folders are listed. dolphin-nx reads USB drives
  itself (`ums0:/...` in its settings), which the menu skips.
- Per-game options (the Y menu) don't apply to a plugin's game; saves, mods and settings are the program's.
