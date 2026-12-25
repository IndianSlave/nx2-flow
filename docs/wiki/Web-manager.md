# Web manager

The menu serves a page of its own on the local network: the games and the SD card run from the browser of any computer
(Windows, macOS, Linux) or phone, with nothing to install, for as long as the menu is open. It works with the menu as it is,
so what is changed there is seen at once, and the menu's own files aren't written over when it closes.

It is not the [companion](Companion-app.md), and doesn't do its work (pictures, styles, the layout editor, unpacking for
LayeredFS): it is for what is only known on the console, and the work of every day.

## Turning it on

**Settings > Transfer > Web manager**: *On*. The row shows the address to open, for example `http://192.168.1.20:8080`, and
**Web manager password** the password (six digits, made up the first time; **A** types another). The console and the
computer or phone need to be on the same network; the console needs no internet.

`menu.cfg`: `web=on`, `web_port=8080`, `web_password=...`. Each login, change and error goes to `/nx2-flow/web-log.txt`.

## The pages

| Page | What it does |
| --- | --- |
| **Home** | The menu's version, the card's free room and kind (FAT32 or exFAT), how many games there are, and the games whose last run ended badly (their `crash.txt`, with the console's error), each a click away. |
| **Library** | The games as the menu lists them, with their icons, and a search. |
| Game > **Settings** | `game.cfg` as a form: the settings of the game's options, with the values they take, and the others as text (kept as they are, changed, or added). **Save** writes only what changed. |
| Game > **Patches** | The folders of `exefs_patches/`, turned on or off as in the menu (renamed `.off`). A `.ips`, `.ips32` or `.pchtxt` sent to a folder, new or not. |
| Game > **Logs** | `crash.txt`, `log.txt`, `log.prev.txt` and `layered-log.txt`, seen on the page (the last 2 MB of a long one) or taken whole. The detailed log on or off. |
| Game > **Saves** | Each slot of saved data on the card (the game loader's and LayeredFS's), taken as a `.zip`. |
| **Send games** | NUP, NSP and XCI files dropped on the page (or chosen) go to the games folder, one after another, with their speed. In pieces of 8 MB: a send cut short (the page closed, the network gone) goes on from where it was when the same file is sent again. On a FAT32 card a file of 4 GB or more goes in parts (`Game.nsp.001`, `.002`...) as the menu and the companion cut them. Nothing is written over. The menu looks for games again by itself. |
| **Files** | The card's folders: files taken (with ranges, so a download can go on) and sent, folders made, renamed and deleted (asked first; twice for a folder). |

The page is in English and Spanish, by the browser's language or as chosen at its top.

## How it is kept to you

- Off unless turned on.
- Only computers of a local network are answered (addresses 10.x, 172.16-31.x, 192.168.x, 169.254.x).
- Nothing but the login without the password. A login is a cookie of the page alone (`HttpOnly`, `SameSite=Strict`); a new
  password logs every page out. After five wrong passwords each try waits longer.
- Everything that changes something needs a header that a page of another site can't send.
- The console's keys (`/switch/prod.keys`, `/switch/title.keys`) are never sent from the card. The card's top and the
  menu's, kaiHEN's and Atmosphère's own folders can't be deleted from here as a whole.
- It is plain HTTP, as on any local network with no internet: use it only on a network of your own.
