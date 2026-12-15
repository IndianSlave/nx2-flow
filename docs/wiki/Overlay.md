# The overlay

A menu and a performance panel over the game, while you play. It is part of nx2-flow's **game loader** (0.8.0), so it is there for
games started that way. A game started through LayeredFS has no overlay.

![The panel over a game](images/overlay-full.jpg)

*The games in this page's pictures don't exist, and their figures are made up.*

## Open it

**Hold + and - together for two seconds.** Or hold **L** and **Up** and press the **right stick** in: that one opens at once.

| In the menu | |
|---|---|
| Up / Down | Move through the rows. |
| Left / Right, or **A** | Change the row, or open its page. |
| **B** or **+** | Back, or close the menu. |

![The overlay's menu](images/overlay-menu.png)

At the left, how the game was running just before you opened the menu. At the right, the options; what the chosen one does is written
under them.

The game waits while the menu is open, and none of the buttons you press there reach it. A touch works too: tap a row, drag to
scroll, tap **OK** or **Back** (touch hasn't been tried on a console yet).

What you change is kept for the next time, in the game's own options.

**To use other buttons:** in nx2-flow, **Settings > Overlay buttons**. There can be up to eight combinations, each of two buttons or
more, held for as long as you say (from at once to 10 seconds).

## Turn it on or off

| | By default | Change it |
|---|---|---|
| Switch games | On | The game's options > **Overlay** |
| Switch 2 games | Off | The same place. Read the warning first |

> [!WARNING]
> In a **Switch 2 game** the overlay takes about 13 MB of the game's own memory. A game with little to spare may stutter or close. If it
> does, turn it off again.

## The panel

A small box at the top left with how the game is running. Turn it on with **Performance panel**, and choose what it shows in
**Panel settings**. A tap on the panel takes the next mode.

| Mode | Shows |
|---|---|
| Frame rate | Only the frames a second. |
| Compact | Frame rate, CPU, GPU and memory, on one line. |
| Full | A line for each: those, the resolution, and docked or handheld. |
| Graphs | The same, with the last 30 seconds drawn. |
| Custom | What you chose, row by row. |

| | |
|:-:|:-:|
| ![Compact](images/overlay-compact.jpg)<br>Compact | ![Graphs, 50% opacity](images/overlay-graphs.jpg)<br>Graphs, with *Opacity* at 50% |
| ![Custom, a box behind each line](images/overlay-lines.jpg)<br>Custom, with *Background* on *Behind each line* and *Opacity* at 75% | ![Panel settings](images/overlay-menu-panel.png)<br>**Panel settings** |

How to read it:

- **Frame rate.** Green: near the most this game shows. Yellow or red: well under it. A game made for 30 turns green at 30, after a
  minute or so.
- **CPU.** A bar for each core, the clock, and the speeds the console is on (*Docked speeds* or *Handheld speeds*).
- **GPU.** How much of the time it works. Near 100% means the GPU is what holds the game back.
- **RAM.** What the game has used since it started, of all it can use. Memory it gave back still counts, so it only goes up.
- **Resolution.** `3D 1440x810 > 1920x1080`: the size the game draws at, then the size it shows. One size alone: the picture's.

**Opacity** lets the game show through the panel. It costs a little, and what is under the panel is seen a frame late.
**Background** makes the box only as wide as each line, so it covers less of the game.

## The options

Start with everything at its default and change **one** thing at a time. To put them all back: in nx2-flow, the game's options >
Performance > **Restore defaults**.

| Row | What it does | Watch for |
|---|---|---|
| Frame rate limit | The most frames a second: *Unlocked*, *30*, *40*, *60* or *120*. | Many games run too fast or too slow. A game held lower by its own clock stays there. |
| Screen refresh rate | (Switch games) *Automatic*, *60 Hz* or *120 Hz*: the screen's, not the game's fps ([what it does](Using-the-menu.md#120-hz-isnt-120-fps)). | A screen without 120 Hz stays at 60. |
| Experimental (unstable) | A page of its own: **3D resolution** (360p to 4K) and **Force frame rate** (60, 90 or 120). A choice opens a list with **A**; one that may not work with this game is red, and the riskiest ask for **A** twice. | **Completely experimental:** either may crash the game or break its picture or speed. The 3D resolution waits for a restart. |
| Console mode | The game is told it is docked or in handheld. | Only the picture changes, not the console's speeds. |
| Variable refresh (VRR) | The screen follows the game's frame rate. | Most TVs don't have it; some screens flicker. |
| CPU boost | The boost made for loading screens, all the time. | The GPU slows down: most games **lose** frames. |
| Docked speeds in handheld | In handheld **on a charger**, the speeds the console uses docked. | More heat. Nothing on the battery, nor docked. |
| More CPU cores | (Switch games) The game may use three cores more. | If the game crashes, turn it off. |
| FSR 1 | (Switch games) A 720p picture made 1080p and sharpened; a 1080p one only sharpened. | It costs some GPU. |
| Compat memory | (Switch games) How much is kept for the Switch 2's own code that runs the game. | Too little may crash the game, even hours later. |
| Patches | The game's patches, each on or off. | See [Mods and patches](Mods-and-patches.md). |

*Not available* means this game can't have that one. Every row, in detail:
[Performance and Overlay](Using-the-menu.md#performance-and-overlay).

### Changes that need a restart

**Patches**, **Compat memory** and **3D resolution** are read as the game starts. Once changed, a red notice says *Restart to apply changes*: close the
game from HOME and start it again. Put the choice back and the notice goes.

| | |
|:-:|:-:|
| ![The patches page](images/overlay-menu-patches.png)<br>**Patches**: *1440p* turned on, so *1080p* goes off, both at the next start | ![The notice in the panel](images/overlay-restart.jpg)<br>The notice in the panel, until then |

## It doesn't open

| Check | |
|---|---|
| How the game starts | The game's options > **Start with** must say *Game loader*. A 32-bit Switch game can't have the overlay. |
| The overlay's own switch | The game's options > **Overlay**: *On*. |
| The buttons | Hold both for the whole two seconds. See **Settings > Overlay buttons** for the ones in use. |
| The game | If it is still loading, wait for its first pictures. |

If a game that opened before closes or stutters with the overlay, turn it off in that game's options, and
[report it](https://github.com/Olmectron/nx2-flow/issues) with its `log.txt`.
