# Mods and patches

A game's mods go in one place on the card, and work the same with the [game loader](Switch-games.md) and through
[LayeredFS](Compatibility-and-LayeredFS.md). The game's own files are never changed: turn everything off and the game is as it was.

**The easy way:** the companion's [Mods page](Companion-app.md#mods) takes a folder, a `.zip` or a patch as it was shared, says what
is in it, and puts it where it belongs.

## Where they go

Everything is in the game's folder, `/nx2-flow/<title id>/`. The title id is the game's 16 letters and digits. nx2-flow makes the
folder the first time the game starts; the game's options > **Troubleshooting** show its path.

```text
/nx2-flow/<title id>/
    modsets/<mod's name>/              files in place of the game's own
        Some/Folder/file.bin
        aoc/0001/Some/file.bin         files in place of its DLC's (add-on content 1)
    exefs_patches/<patch's name>/      changes to the game's code
        <build id>.ips
```

| You have | Put it in |
|---|---|
| A folder `romfs/` (*RomFS mod*) | `modsets/<a name>/`. With or without the `romfs` folder itself. |
| A file `.ips` or `.ips32` (*ExeFS patch*) | `exefs_patches/<a name>/`. Keep the file's name as it is. |
| A file `.pchtxt` | `exefs_patches/<a name>/`, as it is: the menu makes its `.ips` beside it (its `@enabled` parts) when the game's options open or the game starts, and again when the `.pchtxt` changes. The companion can make the `.ips` too. |
| A file `.nxh` | `modsets/<a name>/Code/`. Game loader only. |
| Files of a DLC's (*add-on content*) | `modsets/<a name>/aoc/<its number, 4 digits>/`: `aoc/0001/` for the first. Its number is the last 3 digits of the DLC's title id, in hexadecimal, written in decimal. Game loader only. |

## Turn them on and off

In the game's options > **Mods**, before you start the game:

- **Mods**: off leaves every mod of files out, and keeps your choice for later.
- **Mod: (name)**: check the ones you want. When two change the same file, the one later in the list wins.
- **Patch: (name)**: each patch has its own switch. The **Mods** row doesn't turn patches off.

With the game loader, patches can also be switched from the [overlay](Overlay.md) while you play. They change at the next start.

**One patch of a kind at a time.** Turning on `1440p` turns `1080p` off. nx2-flow knows the kind by the folder's name: `fps` in it is a
frame rate; `720p`, `1080p`, `1440p` or `4k` is a resolution. For any other kind, put a file `group.txt` in the folder with the
kind's name in its first line (`none`: it can be on with any other).

## It has no effect

| Check | |
|---|---|
| The version | A patch is made for one version of one game: its file's name is that version's *build id*. After an update it needs a new one. nx2-flow lists only patches for the code it finds. |
| The folder | `modsets/<name>/` must have the game's folders right inside (or in `romfs/`), not one level deeper. |
| Prepared games | (0.9.0) Through LayeredFS, a game that was *prepared* takes no mods of files, only patches: [unpack it](Compatibility-and-LayeredFS.md#preparing-or-unpacking-nup-nsp-and-xci-files). |
| Loose files | Through LayeredFS, a game unpacked as a `romfs/` folder takes no mods. Unpack it again, to get a `romfs.bin`. |
| A large mod | Textures and models may need more memory: see *Compat memory* in [Performance and Overlay](Using-the-menu.md#performance-and-overlay). |

## What isn't used

- **Code modules**: `subsdk9`, a new `main`, or a mod's `exefs/` folder.
- **Cheats.**
- `.7z` and `.rar` files: unpack them on the computer first.

> [!NOTE]
> If a game stops starting after you add a mod, turn **Mods** and every **Patch** off and start it again. Say which mods you had on if
> you report a problem.
