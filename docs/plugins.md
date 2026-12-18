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
| `nro` | The program, a path of the card (`/switch/<it>/<it>.nro`; `sdmc:` before it is fine). Several, `a.nro \| b.nro`: the first that is on the card (a program named one way on the Switch 2 and another on the Switch 1). When none is there, the plugin's games are in no view and L and R pass its view over; Settings > Views lists it, "(program missing)", and says which file goes where. |
| `folders` | The folders its games are in, `\|` apart: of the SD card (`/games/3ds`, `sdmc:/games/3ds`), of a USB drive (`usb:/3ds`, or as the program names one, its `usb`: `ums0:/3ds`) or of a PC (`pc:/3ds`, or under its `pc`). See [Games on a USB drive or a PC](#games-on-a-usb-drive-or-a-pc). |
| `folders_from` | `<settings file>\|<key start>`: more folders, read from the program's own settings: every key that is so, or starts so and ends in a number (`Source0`, or `roms_dir_2` after `_`). Folders of the SD card (`sdmc:/...` or `/...`) are taken, a key repeated is taken each time (a file with no `[section]`, `folder = /a` then `folder = /b`), and a USB drive's or a PC's when they start with the program's own name of it (its `usb` or `pc`: `ums0:/...`). |
| `extensions` | The endings of its games' files, `\|` apart, no dots needed. |
| `depth` | How many levels of folders inside those are looked into. 2 when not said; 0 for none. |
| `arguments` | The program's arguments after its own path. Placeholders below. |
| `read` | `disc`: read each file's header for the game's code and title (GameCube and Wii discs: iso, gcm, wbfs, ciso, rvz, wia). `3ds`: a 3DS game's name, publisher and product code from the file itself (3ds, cci, cxi, cia, 3dsx; only what isn't encrypted: a decrypted dump, a CIA whose content isn't; an encrypted one is listed by its file's name, and not at all when a decrypted copy of the same title is in the folders; an update's or a DLC's CIA isn't listed, an encrypted one neither, by the title id its header tells plainly). `none` (or not said): the file's name is its title. |
| `covers` | The GameTDB site its games' covers are on, as art.gametdb.com names it (`wii`, which has the GameCube's too; `3ds`; `ds`; `wiiu`; `ps3`; any other: its pictures are looked for as `.jpg` and `.png`, and its list of games as `gametdb.com/<site>tdb.zip`), for Settings > Covers > Download missing covers, on a Switch 2 or a Switch 1 with internet, and for the companion. A game whose code wasn't read is looked up by its name in that site's GameTDB list. |
| `case` | The shape of its games' cases on the shelf: a platform's name (the table below), or its own measures in mm, `width x height x thickness` (`case = 135x190x14`; `135x190` is as thick as a DVD case). The old form, a width as a share of the height (`0.7`), still works. When not said: the console `covers` names (`wii`, `3ds`, `ds`, `wiiu`, `ps3`), else `switch`. A case of another shape is drawn as wide as the menu's, shorter, and as thick as it really is, with no Switch case's lid crease. |
| `case_color` | Its cases' plastic, as `#RRGGBB`, over the platform's own colour (`case_color = #2a6ebe`). |
| `case_kind` | `box` (a cardboard box: printed to its edges) or `case` (a plastic case, with its rim), over the shape's own. |
| `icon` | What a game without a cover shows: `banner` (its disc's banner, moving as a Wii channel's, `read = disc`; a 3DS game's icon, `read = 3ds`: its 3D banner and its jingle then show on its launch and zoom screens), `program` (the program's own icon) or `none`. When not said: `banner` with `read = disc` or `read = 3ds`, else `program`. |
| `layout` | The layout its view opens in when the user chose none for it (Settings > Views > the view > Layout, where the user can still pick another): a built-in style's id or name (`channels`, `Coverflow`), the folder or `.zip` name of a style in `/nx2-flow/styles` (`my-style`, `my-style.zip`), or the full path of a style's folder or `.zip` anywhere on the card (`/switch/dolphin/nx2-layout` or `/switch/dolphin/nx2-layout.zip`). A layout that can't be found or read is said once, and the menu's own is used. |
| `start` | `sheet` (when not said): A opens the game's Start page, with its options and START GAME, as for the menu's own games. `direct`: A starts it at once. |
| `usb` | How the program names a USB drive's root (`ums0:`), for games the menu finds on one: their `{path}` is under it. Empty (when not said): the program can't read a USB drive, and its games on one aren't listed (the menu says so). |
| `pc` | The same for a PC's folders (`pc:`). Empty: the program can't read them. |
| `pc_arguments` | Arguments added after `arguments` for a game on a PC only, with the same placeholders: `--pc "{pc}"`. |
| `description`, `author`, `version`, `url` | Shown in the menu about the plugin; nothing else. |

Cases by platform's name (`case = ...`; spaces, hyphens and capitals don't matter). Measures are width x height x thickness, in mm, the
hinge on the left:

| `case` | Measures | Plastic |
|---|---|---|
| `switch` | 105 x 170 x 11 | the menu's own, clear |
| `switch2` | 105 x 170 x 11 | red |
| `3ds`, `2ds` | 136 x 124 x 12 | white (wider than tall) |
| `ds` | 136 x 124 x 15 | black |
| `wii` | 135 x 190 x 14 | white |
| `wiiu` | 135 x 190 x 14 | blue |
| `gamecube`, `gc` | 135 x 190 x 14 | black |
| `gamecubejp` | 107 x 149 x 17 | black (Japan's) |
| `ps1`, `playstation`, `cd` | 142 x 125 x 10 | jewel case, dark tray |
| `ps1pal` | 142 x 127 x 18 | black (Europe's) |
| `ps2` | 135 x 190 x 14 | black |
| `ps3` | 135 x 171 x 14 | clear |
| `ps4` | 135 x 171 x 13 | blue |
| `ps5` | 135 x 171 x 13 | blue |
| `psp` | 104 x 177 x 14 | clear |
| `vita` | 105 x 135 x 12 | blue |
| `xbox` | 135 x 190 x 14 | green |
| `xbox360` | 135 x 190 x 14 | lime green |
| `xboxone`, `xboxseries` | 135 x 171 x 12 | green |
| `dvd` | 135 x 190 x 14 | black |
| `bluray` | 135 x 171.5 x 12 | blue |
| `square` | 140 x 140 x 10 | the menu's own |
| `dreamcast` | 142 x 125 x 10 | jewel case, as `ps1` |
| `dreamcastpal` | 143 x 126 x 21 | black |
| `saturn`, `segacd` | 145 x 207 x 22 | black (America's long case) |
| `saturnjp` | 142 x 125 x 13 | jewel case |
| `genesis`, `megadrive` | 128 x 198 x 27 | a black clamshell |
| `gameboy`, `gb`, `gbc`, `gba` | 127 x 127 x 25 | a cardboard box |
| `gbcjp` | 98 x 126 x 21 | a cardboard box |
| `gbajp` | 135 x 84 x 21 | a cardboard box |
| `nes` | 127 x 179 x 24 | a cardboard box |
| `famicom` | 142 x 98 x 22 | a cardboard box |
| `snes` | 180 x 127 x 31 | a cardboard box, wider than tall |
| `superfamicom` | 107 x 190 x 31 | a cardboard box, taller than wide |
| `n64` | 178 x 125 x 30 | a cardboard box |
| `n64jp` | 137 x 191 x 30 | a cardboard box |
| `atari2600` | 141 x 192 x 27 | a cardboard box |
| `wonderswan` | 89 x 111 x 21 | a cardboard box |

The measures are real cases' and boxes' (as protector makers and case sellers measure them), and in the same proportions
as GameTDB's art: its 3DS covers are wider than tall, as the cases are. A cardboard box has its print to its edges, with no
plastic round it; its sides are the box's colour (`case_color`), or the cover's when none is given.

A case of another console is as wide on the shelf as the menu's own and stands on the same floor; only the menu's own has
the lid's crease. Brought forward (A on it), it is as large as fits beside its card, in the middle of that room, and the
right stick turns it while it is held. For any other platform, give its measures: `case = 128x182x14` (a box wider than
tall too: `184x127x38`) and, if it has one, `case_color = #1e1e22`. A platform's name and `case_color` together: its shape,
in that colour. `case_kind = box` draws it as a cardboard box, `case_kind = case` as a plastic case, over the shape's own.

Placeholders in `arguments`, as WiiFlow's:

| placeholder | becomes |
| --- | --- |
| `{path}` | the game's file as the program opens it: `sdmc:/games/wii/Game.rvz` |
| `{file}` | its file's name: `Game.rvz` |
| `{name}` | its file's name with no ending: `Game` |
| `{title}` | what the shelf calls it |
| `{id}` | its code (`read = disc`), else nothing |
| `{nro}` | the program, `sdmc:/...` |
| `{menu}` | this menu, `sdmc:/switch/nx2-flow/nx2-flow.nro` (on a Switch 1 `sdmc:/switch/nxflow/nxflow.nro`): for a program that can be told where to go back to |
| `{pc}` | for a game on a PC, the PC the menu read it from, `address:port` (`192.168.1.20:28380`); empty for any other game |

For a game on a USB drive or a PC, `{path}` is its file under the plugin's `usb` or `pc`: `ums0:/3ds/Game.3ds`,
`pc:/3ds/Game.3ds`.

Put quotes around a placeholder that may have spaces: arguments are cut at the spaces outside quotes. A `"` in a file's
name or title is given as `'`.

A game's title is its disc's own when the header has one in plain letters, else its file's name with what comes from the
first ` (` or ` [` on taken off and `_` as spaces (`Game_Name (USA) [v1].iso` is "Game Name").

## Options

A plugin can give its games options of the program's: the game's Start page (A, or Y on the shelf) lists them, each kept
for that game only (in its folder, `/nx2-flow/plugins/<plugin>/<code or file>/game.cfg`) and given to the program as the
game starts. Every option starts as **Program's own**: then nothing is given, and the program does as its own settings say.

An option is a group of lines `option.<key>.<what> = ...`, `<key>` any name of letters, digits and `_`:

| line | what it says |
| --- | --- |
| `option.<key>.label` | What it is called on the Start page. Needed. |
| `option.<key>.type` | `choice` (when not said), `toggle`, `number` or `text`. |
| `option.<key>.choices` | A choice's: `<shown>=<given> \| <shown>=<given> \| ...`. A toggle's: its off and on, `Off=False \| On=True` when not said. |
| `option.<key>.min`, `.max`, `.step` | A number's: from, to, and by how much left and right change it (0, 100 and 1 when not said). A types one. |
| `option.<key>.help` | Told under it. |
| `option.<key>.group` | A heading: the first option of a group has it before its label. |
| `option.<key>.ini` | `Section.Key`: written into `options_file` as `[Section]` `Key = <value>`. |
| `option.<key>.argument` | Added to the program's arguments, `{value}` its value: `--fps {value}`. |
| `option.<key>.default` | What it is when the game has nothing chosen. Not said: the program's own (nothing given). |

An option needs `ini`, `argument`, or both; one with neither is skipped. The options are listed in the order of the file.

| key | what it says |
| --- | --- |
| `options_file` | Where a game's `ini` options are written just before it starts: a path of the card, with `{id}` and `{name}` as in `arguments` (`/nx2-flow/plugins/dolphin/{id}.ini`). |
| `options_base` | A file of the program's own copied into `options_file` first, when it is there: its own settings for the game are kept, the options chosen go over them. |
| `options_arguments` | Arguments added when `options_file` was written: `{options}` is that file (`--game-config "{options}"`). |

The short form of a choice written to the file is one line, `optionN = <label> | <Section.Key> | <shown>=<given> | ...`
(`option1`, `option2`...), listed before the long ones.

What a plugin's options can be depends on its program: one that reads a settings file for a game (`ini`), one that takes
its settings in arguments (`argument`), or both. Nothing is given that the plugin doesn't say.

## Icons

A game with no cover shows an icon: with `icon = banner`, its disc's banner, the menu's own reading of the disc's
`opening.bnr`. A Wii disc's is its channel's icon, moving as the Wii's menu shows it (its layout and its animation, BRLYT
and BRLAN, drawn by the menu); a GameCube disc's is its 96 by 32 banner. It is read once and kept in the game's folder
(`banner.cache`), so the disc isn't read again.

Read from: a GameCube disc's ISO or GCM, and RVZ (zstd or none) and WIA (none) of either console. A Wii disc's ISO, WBFS
and CISO keep its files encrypted, and the key isn't the menu's to have: those show the program's icon.

## Covers

A plugin's game with a code uses the same folder as the rest: `/nx2-flow/covers/<code>.png` (or `.jpg`) for the front,
`/nx2-flow/covers/full/<code>.png` for the whole case. With `covers = wii`, Settings > Covers > Download missing covers fetches them from
`art.gametdb.com/wii/coverfull/<region>/<code>.png` and `.../cover/...`; with `covers = 3ds`, from
`art.gametdb.com/3ds/.../<code>.jpg`. A game with no cover shows its icon (above).

Settings > Covers > Cover quality says how large they are asked for: low (GameTDB's `cover`, `coverfull`), medium (`coverM`,
`coverfullM`) or high (`coverHQ`, `coverfullHQ`); a size a site doesn't have (the Wii's has no medium), the next smaller.
Medium is the Switch 1's own (less memory), high the Switch 2's.

With a SteamGridDB key (Settings > Covers > SteamGridDB key; steamgriddb.com, Preferences, API), a game's own background
comes with its cover, for the layouts that show one behind the game: SteamGridDB's "hero" picture, found by the game's name,
in `/nx2-flow/backgrounds/<title id or name>/` (or the layout's own `images` folder), as the companion puts them. A game with
a cover and no background gets one at the next download. Settings > Covers > Backgrounds turns it off.

A game's code is the one its file tells (`read = disc` or `3ds`), or one kept for it in `/nx2-flow/covers/ids.txt` as
`plugin/<plugin>/<file> = <code>`: typed in its own settings (Covers, GameTDB code), or found by its name in GameTDB's list of
that site's games (`gametdb-names-<site>.txt` beside it, downloaded once). One kept there goes before its file's own: a code
of another region, or one its file told wrongly, can be put right so.

## Views

The menu adds a view for each plugin the first time it sees it (`plugin:<id>`, named by its `name`); a view deleted by
the user is not added again. In Settings > Views a view's source can also be `Plugins` (every plugin's games)
or any one plugin. The `Everything` view has them too. Two plugins of the same platform each get their own view: give
them different names (`Nintendo 3DS` for Toronja, `Nintendo 3DS (3ds-nx)` for 3ds-nx).

## Games on a USB drive or a PC

A program that reads a USB drive or a PC itself can have its games there listed and started from them, with nothing
copied to the SD card. Its plugin says how the program names them (`usb`, `pc`), and where its games are:

- in its own folders: `folders = /switch/toronja/roms | usb:/3ds | pc:/3ds`, or the program's settings, through
  `folders_from`, when they name a USB drive's folder as the program does (`roms_dir_2 = ums0:/3ds`);
- or in a view's folders (Settings > Views > the view > Folders of games: the USB drive or the PC, left and right), in a
  view of that plugin, of `Plugins` or of `Everything`.

A plugin's view with no folders of its own then reads all its plugin's folders, the SD card's too, as it opens, on a
thread of its own as any view with folders does: what it finds is listed as it comes, a drive put in or a PC that answers
again is read again. Without folders of a USB drive or a PC, the view shows the plugin's SD games as before, with no
waiting. USB drives and the PC must be turned on in Settings > USB drive and PC; a PC is the one the menu finds, or the one
set there.

A game found there is started with its file as the program names it (`{path}`: `ums0:/3ds/Game.3ds`), and for a PC's
game with `pc_arguments` (`--pc "{pc}"`: the PC's address, so that the program reads the same PC). Its name, code and
publisher are read from the file where it is (`read = disc` or `3ds`: a few small reads); its icon is the program's or its
cover (a disc's banner and a 3DS game's 3D banner are read from the SD card only).

A plugin with no `usb` (or `pc`) keeps to the SD card: its games on a USB drive or a PC aren't listed, and its view says
why (a view of `Everything` doesn't, as most plugins' programs read the SD card only). Toronja's plugin has both; dolphin-nx's
has neither, as `dolphin-nx2.nro` has no USB drives at all.

## Example: dolphin-nx (GameCube and Wii)

[dolphin-nx](https://github.com/NaGaa95/dolphin-nx) is Dolphin for the Switch (`dolphin.nro`) and, as `dolphin-nx2.nro`, for the Switch 2
under kaiHEN, both in `/switch/dolphin/`. It starts a game given as `--game "<path>"` and keeps its own list of game folders in
`sdmc:/switch/dolphin/launcher.ini` (`Library/Source0`, `Library/Source1`, ...), which `folders_from` reads.

[`plugins/dolphin.ini`](plugins/dolphin.ini):

```ini
[PLUGIN]
name = GameCube and Wii
nro = /switch/dolphin/dolphin-nx2.nro | /switch/dolphin/dolphin.nro
folders = /games/wii|/games/gamecube|/wbfs
folders_from = /switch/dolphin/launcher.ini|Library/Source
extensions = iso|gcm|tgc|wbfs|ciso|gcz|rvz|wia|nfs|wad|dol|elf
arguments = --game "{path}"
read = disc
covers = wii
```

## Example: Toronja (Nintendo 3DS)

[Toronja](https://github.com/Olmectron/toronja) is a 3DS emulator for the Switch (`toronja.nro`) and the Switch 2
(`toronja-dekopon.nro`). Given `--game "<path>"`, it shows its own launch screen, runs the game, and quits when the game
ends (to nx2-flow, through the homebrew menu's stand-in). `--game-config "<ini>"` lays the game's options over its own
settings, for that run only. Its folders are in `sdmc:/switch/toronja/config/config.ini` (`Switch/roms_dir`,
`Switch/roms_dir_2`).

With `read = 3ds` the menu takes each game's name, publisher and icon from the file. On the launch and zoom screens, it
also shows the game's 3D banner, drawn by the CPU as a 3DS's HOME Menu draws it, and plays its jingle once. Only an
unencrypted file can be read this way (a decrypted dump, or a CIA whose content isn't encrypted). An encrypted one is
listed by its file's name, with Toronja's icon.

[`plugins/toronja.ini`](plugins/toronja.ini), the start of it (its options follow):

```ini
[PLUGIN]
name = Nintendo 3DS
nro = /switch/toronja-dekopon.nro | /switch/toronja.nro
folders = /switch/toronja/roms
folders_from = /switch/toronja/config/config.ini|Switch/roms_dir
extensions = 3ds|cci|cxi|3dsx
arguments = --game "{path}"
usb = ums0:
pc = pc:
pc_arguments = --pc "{pc}"
read = 3ds
covers = 3ds
icon = banner
case = 3ds
```

Toronja reads a USB drive (`ums0:/...`, waiting a few seconds for it) and a PC (`pc:/...`) itself, so its games there are
listed too: `--pc "<address:port>"` tells it, for that run only, the PC the menu read the game from.

## Example: 3ds-nx (Nintendo 3DS)

[3ds-nx](https://github.com/Olmectron/3ds-nx)'s NRO with no game inside (`3ds-nx-direct.nro`) runs a 3DS game from its own
file, recompiled. Given `--game "<path or title id>"`, it shows its launch screen and starts the game; `--return "<nro>"`
is where it goes when the player leaves its menus or its launch screen before a game ran; `--update on|off` and
`--dlc on|off` take the newest update and DLC found in its folders, or not; `--options` shows its own options page
first. Its folders are its own, and the ones listed in `sdmc:/3ds-nx/folders.txt` (`folder = /any/folder`, one a line).
An encrypted game is listed by its file's name: 3ds-nx offers to install a decrypted copy in `/3ds-nx/roms` before it
starts, and from then on only that copy is listed.

After a game has run, its "Close game" goes straight back to nx2-flow on a Switch 2 with its drako3d renderer. With
another renderer, on a Switch 1, or when the game is closed from HOME, the program ends its whole process (the game's
threads live in it) and so ends at HOME: it leaves the mark (`sdmc:/nx2-flow/return.txt`) first, so opening the homebrew
menu again comes back to nx2-flow with the stand-in below.

[`plugins/3ds-nx.ini`](plugins/3ds-nx.ini), the start of it (its options follow):

```ini
[PLUGIN]
name = Nintendo 3DS (3ds-nx)
nro = /switch/3ds-nx/3ds-nx-direct.nro | /switch/3ds-nx-direct.nro
folders = /3ds-nx/roms|/roms/3ds|/roms/n3ds|/3ds|/cias
folders_from = /3ds-nx/folders.txt|folder
extensions = 3ds|cci|cxi|cia
depth = 3
arguments = --game "{path}" --return "{menu}"
read = 3ds
covers = 3ds
icon = banner
case = 3ds
```

## Going back to the menu

The menu starts the program through the homebrew loader (`envSetNextLoad`) and ends. When the program ends without
naming another one, the homebrew loader opens the homebrew menu (`sdmc:/hbmenu.nro`), as after any homebrew. dolphin-nx,
after a game started with `--game`, goes on to its own launcher, and leaves to the homebrew menu from there.

So a program comes back to nx2-flow only if it can be told to: an argument naming what to start when it ends (`{menu}`).
For dolphin-nx that would be a small change of its own: an argument such as `--return "<nro>"` that, after a game started
from its arguments, starts that NRO (`envSetNextLoad`) instead of its launcher, also after its Vulkan restart and its
deko3D runtime's hand-off (both start its launcher again today).

Until then there is nx2-flow's stand-in for the homebrew menu (experimental, `menu/standin`, `make` there):

1. Move the homebrew menu: `sdmc:/hbmenu.nro` to `sdmc:/nx2-flow/hbmenu.nro`.
2. Put `menu/standin/out/hbmenu-standin.nro` in its place, as `sdmc:/hbmenu.nro`.

As it starts a plugin's program, the menu leaves its own path in `sdmc:/nx2-flow/return.txt` (only when
`sdmc:/nx2-flow/hbmenu.nro` is there). When the program ends, the homebrew loader runs the stand-in, which removes the
file and starts that menu again. Without the file (or with one more than six hours old: the console was turned off
while the program ran), it starts the homebrew menu, as before. It draws nothing; with no homebrew menu where it should
be it starts `/switch/nx2-flow/nx2-flow.nro`. To take it away, put the homebrew menu back as `sdmc:/hbmenu.nro`; a new
homebrew menu copied over it takes it away too, and plugins' programs then end in the homebrew menu again.

The mark is two lines: the menu's path (`sdmc:/switch/nx2-flow/nx2-flow.nro`), then the time it was left, as `time()`
gives it. A program that ends its whole process (to HOME) may leave it again just before, with the path it was given in
`{menu}`: the next time the homebrew menu is opened, the stand-in starts that menu instead, once.

With dolphin-nx (tried 2026-12-15): leaving the game ("Return to Dolphin launcher" in its quick menu, L+R+Plus) still
goes to its launcher; its "Exit" (B) then comes back to nx2-flow, in the view the game was started from.

## Not yet

- Games on a USB drive or a PC for a program that can't read them itself: the menu lists them only for a plugin with `usb`
  or `pc` (above). Programs run after the menu has ended, so it can't serve them their files; doing it for any program
  (the game loader starting the program and answering its SD card's reads from the drive or the PC) is for later.
  dolphin-nx's Switch 2 build (`dolphin-nx2.nro`) has no USB drives at all: its own code says kaiHEN's USB host service never
  answers there.
- Settings > USB drive and PC > Games from (the menu's own games of a USB drive or a PC) doesn't list plugins' games: a view's folders do.
- Saves and mods are the program's own; the menu gives a game only the options its plugin says.
