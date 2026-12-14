# Switch games with the game loader

From 0.8.0, games of the first Switch start with nx2-flow's own **game loader** unless you choose otherwise. They are read from
their file as it is, with an overlay over the game and options LayeredFS can't give.

> [!NOTE]
> Only **64-bit** games. A 32-bit Switch game always starts through [LayeredFS](Compatibility-and-LayeredFS.md): nx2-flow knows
> which is which, and shows only what works.

## What you need

1. The [Switch modules](Switch-modules.md), taken from your own console once. nx2-flow does it for you.
2. For NSP and XCI files, your console's keys at `/switch/prod.keys`.
3. The game, as any of these:

| Kind | How it is read |
|---|---|
| NSP file | In place. Its update and its DLC can be in the same file, or as other NSP files in the same folder. |
| XCI file (a game card's dump) | In place, with the update and DLC that are on the card, or beside it. A card with several games shows each one by itself. |
| Unpacked folder (`exefs/` and `romfs.bin`) | In place, with the DLC in its `aoc/` folder. |
| The same files in parts, for FAT32 | On the card: `Game.nsp.001`, `Game.nsp.002`... The [companion](Companion-app.md) cuts them as it sends them. On a USB drive: [a folder of parts](Games-from-a-USB-drive.md#files-on-the-drive-080). |

The same files work from a [USB drive](Games-from-a-USB-drive.md) and from a [PC](Games-from-a-PC.md).

Nothing is unpacked, so a game takes the room of its file and nothing more.

A Switch game is told the screen of a Switch: 1920x1080 docked, 1280x720 in handheld. That is why a resolution patch shows 720p
in handheld: *Console mode: Docked* gives it the docked size there too.

## Game loader or LayeredFS

| | Game loader | LayeredFS |
|---|---|---|
| The game runs | From its own file | In place of a title installed on the console |
| Needs unpacking first | No | Yes |
| Overlay, frame rate, CPU cores, FSR 1 | Yes | No |
| Mods, ExeFS patches, slots of saves | Yes | Yes |
| 32-bit games | No | Yes |
| Default for | Switch games | Switch 2 games |

Each game has its own choice in **Options > Start > Start with**. The default for each console's games is in
**Settings > Starting games**: *Switch games* and *Switch 2 games*.

The same game can be used both ways: its options and slots of saves belong to the game, not to the way it starts.

## The overlay

Hold **+** and **-** for two seconds while you play. The game waits while the menu is open, and the buttons you press go only to
the menu. It works with the buttons and with the touch screen: tap a row to choose it, drag to scroll, tap **OK** or **Back**.

What you change there is kept in the game's options for the next time. It is on by default for Switch games. For Switch 2 games
you can turn it on in **Options > Overlay**: it takes about 13 MB of the game's own memory, so a game with little to spare may
stutter or close. Turn it off again if it does.

Every row is explained in [Using the menu](Using-the-menu.md#performance-and-overlay).

## Mods and patches

They go in the game's folder, `/nx2-flow/<title id>/`, the same for both ways of starting:

- **Files**: `modsets/<a name>/`, with the game's own folders inside (or a `romfs/` folder, as many mods come). Check the ones you
  want in **Options > Mods**; several can be on.
- **Patches to the code**: `exefs_patches/<a name>/`, with the `.ips` files inside. Each one is turned on or off by its name.

The companion's [Mods page](Companion-app.md#mods) puts a mod where it belongs, from a folder or a `.zip`. Code modules (`subsdk9`,
a new `main`) and cheats aren't read.

## Performance options, and what to watch for

![The Performance options, with a warning](images/options-performance.png)

Start with everything at its default. Change **one** option at a time. **Restore defaults**, at the end of the Performance page,
puts them all back.

| Option | Watch for |
|---|---|
| Frame rate: *Unlocked* or *120 Hz* | Many games count their time in frames and run too fast. No game shows more frames than the screen does: *Unlocked* on a 60 Hz screen stays at 60. *120 Hz* needs a screen that takes it. |
| CPU boost: *Always* | The GPU slows down for it. Most games lose frames. |
| CPU cores: *Six* | If the game doesn't start or crashes, set it back to *Three*. |
| Console mode: *Docked* in handheld | Only the picture changes, not the console's speeds. The larger picture may cost frames. |
| Docked speeds in handheld | Only on a charger. Docked it changes nothing. |
| Compat memory | Too little may break the graphics, or crash the game hours later. |

### Is *Docked speeds in handheld* Nintendo's Handheld Mode Boost?

No. Nintendo's is a setting of newer system versions that tells a Switch game it is docked, on the battery too. This option asks
for the speeds the console itself uses in the dock. On the battery the console answers by cutting the CPU to half, so nx2-flow
only does it while a charger is connected. To have the docked picture too, set *Console mode* to *Docked*.

It was called *Handheld boost* before 0.8.0. It is the same option, and what you had chosen is kept.

## Language

**Game language** tells the game which language the console has, without changing the console's. Set one for all games in
**Settings > Starting games**, or for one game in its options. The game must have that language.

## DLC

It is found by itself: in the game's file, in other files of the same folder, or in an unpacked game's `aoc/`. **Add-on content
(DLC)** in the game's options turns it off, for a game that doesn't start with it.

## When a game doesn't start

1. **Options > Performance > Restore defaults**.
2. Turn the mods and patches off (**Options > Mods**).
3. Turn **Add-on content** off.
4. Turn the **Overlay** off.
5. Try **LayeredFS** in *Start with*.
6. Still nothing: **Options > Troubleshooting > View crash log**, and open an issue with `log.txt` and `crash.txt` from
   `/nx2-flow/<title id>/`. See [FAQ](FAQ.md).
