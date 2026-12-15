# nx2-flow

> [!WARNING]
> **Experimental software. Use at your own risk.** Back up your saves before use. No warranty: the authors take no responsibility for any damage or loss (console, SD card, USB drive, saved data, account).

> [!IMPORTANT]
> **Only use dumps of games you legally own and dumped.** No games, keys, or console files are included or provided.

**nx2-flow** is a visual game launcher and library manager for Nintendo Switch 2 running **kaiHEN**. Drop your game dumps onto your SD card and play them: Switch games straight from their file with its own game loader, Switch 2 games through LayeredFS.

![nx2-flow default shelf view](docs/shelf.jpg)

| | | |
|:-:|:-:|:-:|
| [![Coverflow](docs/images/thumbs/coverflow.jpg)](docs/images/coverflow.png)<br>Coverflow | [![Channels](docs/images/thumbs/channels.jpg)](docs/images/channels.png)<br>Channels | [![Glass](docs/images/thumbs/glass.jpg)](docs/images/glass.png)<br>Glass |
| [![Boxes](docs/images/thumbs/boxes.jpg)](docs/images/boxes.png)<br>Boxes | [![Cartridges](docs/images/thumbs/cartridges.jpg)](docs/images/cartridges.png)<br>Cartridges | [![Super](docs/images/thumbs/super.jpg)](docs/images/super.png)<br>Super |
| [![Details](docs/images/thumbs/details.jpg)](docs/images/details.png)<br>Details | [![Pastel](docs/images/thumbs/pastel.jpg)](docs/images/pastel.png)<br>Pastel | [![Cards](docs/images/thumbs/cards.jpg)](docs/images/cards.png)<br>Cards |
| [![Open folder](docs/images/thumbs/folder-open.jpg)](docs/images/folder-open.png)<br>Folders | [![Styles menu](docs/images/thumbs/styles-screen.jpg)](docs/images/styles-screen.png)<br>Styles | [![Joy-Con 2 pointer](docs/images/thumbs/pointer.jpg)](docs/images/pointer.png)<br>Joy-Con 2 Pointer |

**New in 0.8:** Switch games from their `.nsp`, `.xci` or folder with nothing to unpack, [an overlay](docs/wiki/Overlay.md) over the game, mods and patches switched one by one, and games from a USB drive or a PC without a modified kaiHEN.

| | |
|:-:|:-:|
| [![The performance panel over a game](docs/wiki/images/overlay-full.jpg)](docs/wiki/Overlay.md#the-panel)<br>The performance panel | [![The overlay's menu](docs/wiki/images/overlay-menu.png)](docs/wiki/Overlay.md#the-options)<br>The overlay's menu |

<sub>The game in the picture doesn't exist, and its figures are made up.</sub>

---

## Quick Start

1. **Install kaiHEN (`20261201` or newer).** For Whole RomFS, or LayeredFS games from a USB drive / PC, also extract `kaihen-nx2-fork-20261208.1.zip`, attached to the [nx2-flow releases](https://github.com/Olmectron/nx2-flow/releases), over [SeanHeuc/kaihen `20261208.1`](https://github.com/SeanHeuc/kaihen/releases/tag/20261208.1) ([direct download](https://github.com/SeanHeuc/kaihen/releases/download/20261208.1/kaiHEN-20261208.1.zip)) (`/kaihen/bin/hen/main` and `/kaihen/bin/ro/main`). Without it the menu and the game loader work, but with LayeredFS smooth videos, quick starts and large games need it.
2. **Install nx2-flow:** Unzip `nx2-flow-<version>.zip` to the root of your SD card (**exFAT** recommended for games over 4 GB). When you update, copy all of it: `standin.nso` changes too.
3. **Add games:** Place `.nup`, `.nsp`, `.xci`, or unpacked game folders in `/nx2-flow/games/` (or send them over Wi-Fi via **Settings → Receive files from a computer**).
   - Reading `.nsp` or `.xci` files on the console requires your console's keys at `/switch/prod.keys`.
   - **Switch games (`0.8+`)** need three modules of your own console, once. nx2-flow takes them out by itself: open it over any Switch game and start one from it ([step by step](docs/wiki/Switch-modules.md)).
4. **Launch:** Hold **R** while opening an installed game to enter `hbmenu`, open **nx2-flow**, and press **A** on any game.

```text
/switch/nx2-flow/nx2-flow.nro    Menu app
/switch/nx2-flow/nx2-game.nro    Game loader
/nx2-flow/standin.nso            Service stand-in for LayeredFS (services, saves, DLC)
/nx2-flow/games/                 Game files (.nup, .nsp, .xci, or folders)
/nx2-flow/compat/                Your console's Switch modules (never share them)
/nx2-flow/movies/                Movies (.mp4, .mkv)
/nx2-flow/covers/                Custom cover art (<title-id>.jpg)
/nx2-flow/styles/                Custom themes (style.json + layout.js)
/nx2-flow/<title-id>/            Per-game saves, modsets, exefs_patches, and logs
```

---

## How Launching Works

There are two ways to start a game. Each game has its own choice (**Y → Start**), and both share its options, mods and saves.

| | Game loader (`0.8+` for Switch games) | LayeredFS |
|---|---|---|
| Default for | 64-bit Switch games | Switch 2 games and 32-bit Switch games |
| How | The game runs from its own `.nsp`, `.xci`, `.nup` or folder, nothing unpacked | kaiHEN swaps an installed game's code and files with the game's |
| In-game overlay and performance options | Yes | No |
| Mods, patches, DLC and save slots | Yes | Yes |
| Also needs | The [Switch modules](docs/wiki/Switch-modules.md), once (Switch games) | An installed title or game card of the same kind |
| Guide | [Switch games](docs/wiki/Switch-games.md) | [Compatibility & LayeredFS](docs/wiki/Compatibility-and-LayeredFS.md) |

**With LayeredFS:**

- **Choosing a donor title:** Switch 1 games run in place of an installed Switch 1 game, native Switch 2 games run in place of an installed native Switch 2 game, and Switch 2 Editions can use either (64-bit Switch 1 or Switch 2 Edition). Press **Y** on a game to pick a specific title or leave it on *Automatic*.
  - *Tip:* *Automatic* prefers the game you held **R** on when compatible, so pick a separate donor title in **Y** to keep its folder unlocked when returning to the menu.
- **One-time unpack:** On first launch, `.nup`, `.nsp` (plus any matching update `.nsp` next to it), and `.xci` dumps are unpacked once into a LayeredFS folder, and the source archive is deleted afterward (multi-game `.xci` files are kept). A `.nup`'s DLC is unpacked too; that of an `.nsp` or `.xci` isn't, so keep a copy if the file has any (the Companion App can add it). The game loader needs no unpacking.
- **Service stand-in:** By default, 64-bit games read and write saves directly in `/nx2-flow/<title-id>/` on your SD card, leaving the donor game's saves untouched. It also gives the game its DLC, answers the services the donor may not use, and takes the console's startup logo off games that don't ([details](docs/wiki/Compatibility-and-LayeredFS.md#the-service-stand-in)). If a game closes with an error on launch, set **Service stand-in** to *Off*. For 32-bit games, or when **Saves on the card** is set to *Off*, `nx2-flow` swaps saves with the donor and restores everything next time `nx2-flow` opens. Do not launch that donor game normally before reopening `nx2-flow`. Saves on the card have no journal as the console's have: a game closed in the middle of a save can leave it half written.

**With both:**

- **[Mods & patches](docs/wiki/Mods-and-patches.md):** Mod files in `/nx2-flow/<title-id>/modsets/<name>/` and `<build-id>.ips` / `.ips32` patches in `/nx2-flow/<title-id>/exefs_patches/<name>/`, each turned on or off in the game's options.
- **FAT32 cards:** Archives over 4 GB (`.nup`, `.nsp`, `.xci`) can be split into `<4 GB` numbered parts (`Game.nup.001`, `Game.nup.002`, etc., or sent via **Settings → Receive files from a computer** / the Companion App to split automatically). On FAT32, an unpacked `romfs.bin` of 4 GB or more is written as a folder of parts (requires kaiHEN `20261201+`; experimental).

---

## Features

- **[In-game overlay](docs/wiki/Overlay.md) (`0.8+`):** With the game loader, hold **+** and **-** for two seconds, or hold **L** and **Up** and press the **right stick** in (opens at once): frame rate, CPU, GPU, memory and 3D resolution, and options such as frame rate, console mode, VRR, CPU cores, FSR 1 and patches on or off.
- **25 built-in styles + custom themes:** Cycle layouts by pressing a **stick** in (coverflows, grids, 3D cartridges, console-style menus). Open **Settings → Style** and press **X** to export any built-in style to `/nx2-flow/styles/<id>-copy/`, edit `style.json` + `layout.js`, and press **Y** to reload, or install community styles from [`nx2-flow-styles`](https://github.com/Olmectron/nx2-flow-styles).
- **Gamepad, touch & Joy-Con 2 mouse:** Navigate with standard controls, touch gestures, or slide a Joy-Con 2 as a pointer.
- **Game card backup:** Dump your own physical game cards to `.xci` or directly to an unpacked LayeredFS folder.
- **USB drive & PC streaming (`0.7+`, highly experimental):** Play games directly from a [USB drive](docs/wiki/Games-from-a-USB-drive.md) or over LAN from a [PC](docs/wiki/Games-from-a-PC.md) via **Settings → Games from**: `.nsp`, `.xci` and `.nup` files with the game loader (`0.8+`), or unpacked folders with LayeredFS (requires the release's `kaihen-nx2-fork` files). Ethernet recommended for PC, best suited to Switch games. **Try it at your own risk:** it was tried on one console, with few games.
- **[Desktop Companion App](https://github.com/Olmectron/nx2-flow-companion/releases/latest):** Optional Windows/macOS/Linux app to batch-download SteamGridDB covers/icons, unpack games for LayeredFS, serve games over LAN (`0.6.0+`), put mods and patches where they belong (`0.7.0+`), repack `.nup` files with LZ4B compression, install shared styles, and send files over SD card, FTP, or Wi-Fi.
- **Performance options (`0.8+`, game loader):** *Docked speeds in handheld* on a charger (the console's own configuration, not an overclock), console mode, CPU cores and more, each with its warning and one **Restore defaults**. *Frame rate limit* (`0.8.1+`: unlocked, 30, 40, 60 or 120) and *Screen refresh rate* (60 or 120 Hz) are two rows; 120 Hz [doesn't make a game run at 120 fps](docs/wiki/Using-the-menu.md#120-hz-isnt-120-fps). **Completely experimental** (`0.8.1+`): the 3D's resolution from 360p to 4K, and a forced frame rate.
- **Also:** saves in slots with dated backups, the game's language, and a small [movie player](docs/wiki/Movies.md) in styles with a Media section.

---

## What Was Tried

On one console (system `23.0.1`, kaiHEN `20261208.1` with the `nx2` fork's files), from the SD card and only up to each game's first screens. Most games are still to be tried: this isn't a compatibility list.

| | Game loader | LayeredFS |
|---|---|---|
| 64-bit Switch games | 9 of 9, over a Switch title and over a Switch 2 title | 7 of 7 |
| Switch 2 games | 6 of 6 | 6 of 6 |

Not tried in that round: 32-bit games, the overlay by touch, and a PC over Wi-Fi. If a game doesn't start: [Switch games](docs/wiki/Switch-games.md#when-a-game-doesnt-start) or the [LayeredFS checklist](docs/wiki/Compatibility-and-LayeredFS.md#compatibility-checklist).

---

## Documentation

Full guides and format references are in [`docs/wiki/`](docs/wiki/Home.md):

| Guide | Topics |
|---|---|
| [Installation](docs/wiki/Installation.md) | SD card setup, kaiHEN requirements, file layout |
| [Using the Menu](docs/wiki/Using-the-menu.md) | Controls, game options, save slots, Wi-Fi file transfer |
| [Switch Games](docs/wiki/Switch-games.md) & [Switch Modules](docs/wiki/Switch-modules.md) | The game loader, performance options and their risks, the modules it needs |
| [The Overlay](docs/wiki/Overlay.md) | Opening it, the performance panel, every option, when it doesn't open |
| [Mods & Patches](docs/wiki/Mods-and-patches.md) | Where a mod goes, turning it on, why one has no effect |
| [Compatibility & LayeredFS](docs/wiki/Compatibility-and-LayeredFS.md) | Donor selection, `standin.nso`, SD saves, troubleshooting logs |
| [Views & Folders](docs/wiki/Views-and-folders.md) & [Settings](docs/wiki/Settings.md) | Library filters, folders, renderer and audio options |
| [USB Drive](docs/wiki/Games-from-a-USB-drive.md) & [PC Streaming](docs/wiki/Games-from-a-PC.md) | Playing games directly from USB or over LAN (experimental) |
| [Game Card Backup](docs/wiki/Game-card-backup.md) & [Companion App](docs/wiki/Companion-app.md) | Dumping cartridges and using the desktop manager |
| [Movies](docs/wiki/Movies.md) | Playing movies of the SD card in the menu |
| [Styles](docs/wiki/Styles.md) · [layout.js](docs/wiki/Style-layout-js.md) · [Assets](docs/wiki/Style-files-guide.md) · [3D Models](docs/wiki/Style-models.md) | Creating custom themes, scripts, audio, and 3D models |
| [FAQ](docs/wiki/FAQ.md) & [Internal Layout](docs/layout.md) | Common questions, `.nup` [LZ4B compression](docs/nup-lz4b.md), and on-card internals |

---

## Repository Structure & Licenses

| Path | Binary | Description | License |
|---|---|---|---|
| `menu/` | `nx2-flow.nro` | Main launcher UI, theme engine, unpacker, and Wi-Fi receiver (adapted from [toronja](https://github.com/Olmectron/toronja)) | GPL-2.0-or-later (QuickJS MIT, FFmpeg GPL-2.0-or-later, dav1d BSD) |
| `loader/` | `nx2-game.nro` | Game loader for `.nsp`, `.xci`, `.nup` and folders (began as [nx2-relink](https://github.com/Olmectron/nx2-relink)'s) | MIT (Zstd BSD, FSR 1 MIT; its USB drive reader, from `menu/source/usb/`, is GPL-2.0-or-later) |
| `menu/standin.nso` | `standin.nso` | Service stand-in module for LayeredFS ([source](https://github.com/Olmectron/kaihen/tree/nx2-usb-romfs-autoloader-20261208.1/standin)) | GPL-2.0-only |

### Building

Requires `devkitPro` (`devkitA64`), `ounce-devkit` (`libounce`), and Python 3.10+. See [`menu/README.md`](menu/README.md) and [`loader/README.md`](loader/README.md) for component build steps.

### Contributing

Pull requests and bug reports are welcome. See [`docs/help-with-an-ai.md`](docs/help-with-an-ai.md) for a step-by-step reporting and PR guide:

- Include the game's title ID, donor/host used, docked vs. handheld mode, and relevant lines from `/nx2-flow/<title-id>/layered-log.txt`, `log.txt`, `crash.txt`, or `/nx2-flow/layered-restore.txt`.
- Keep PRs focused on a single change and note any impact on other games.
- **Never** include or link to copyrighted game files, keys, or console dumps.
