# The Switch modules

The Switch 2 runs games of the first Switch with code of its own that stands between the game and the console. nx2-flow's
[game loader](Switch-games.md) needs three pieces of it, called modules, to run a Switch game. They are taken from **your own
console, once**, and kept on your SD card.

| File in `/nx2-flow/compat/` | Module |
|---|---|
| `compat0.nso.zst` | nnCompatTrampoline (a few KB) |
| `compat1.nso.zst` | nnCompatThin (tens of KB) |
| `compat2.nso.zst` | nnCompat (about 16 MB) |

> [!IMPORTANT]
> They are the console's code. nx2-flow doesn't come with them and nobody should give them to you: make your own, and **don't
> share, upload or attach them anywhere**. A report never needs them.

You don't need them for Switch 2 games, or for games you start through LayeredFS.

## The easy way: let nx2-flow do it

The console puts the modules in memory only while a **Switch** game is open. Over a Switch 2 game they aren't there, and nothing
can take them out.

1. If a game is open, close it: **HOME**, then **X**.
2. Start any **Switch game** (not a Switch 2 game, and not a Switch 2 Edition) holding **R**, so that the homebrew menu opens.
3. Open **nx2-flow**.
4. Start the Switch game you want to play, with *Start with* on **Game loader** (the default for Switch games).
5. nx2-flow sees that the modules are missing, takes them out, checks them and writes them. It takes a few seconds.
6. It says **Switch modules ready**. Start the game again.

That is all. From then on nx2-flow can be open over any game.

If nx2-flow is open over a Switch 2 game, it can't do it and says **Switch modules needed (only once)**: follow the steps above.
**X** there starts the game through LayeredFS instead, and keeps that choice for this game.

## The other way: nx2-compat-extract.nro

A separate program, attached to the release, does the same and shows more: which modules it found, and whether the ones on the
card are the same as your console's.

1. Copy `nx2-compat-extract.nro` to `/switch/` on the SD card.
2. Start any **Switch game** holding **R**.
3. Open **nx2-flow compat extractor** and press **A**.
4. When it says it is done, press **+**.

Use it when you want to look, or to take them out again after a system update.

## After a system update

The modules are part of the console's system, so an update may bring newer ones. The ones on your card keep working: there is no
need to take them out again. If Switch games stop starting with the game loader after an update, delete the folder
`/nx2-flow/compat/` and do the steps above once more.

## Questions

| | |
|---|---|
| Does it change the console? | No. The memory of the program that is open is read, nothing else. Only files of the SD card are written. |
| Which Switch game do I need? | Any one that you have installed or on a game card, 64-bit or not. It is only opened: nothing is done to it or to its saves. |
| *Only some of them are in this game's memory* | Try another Switch game. |
| *This game has used them already* | Close the game (HOME, X) and start it again, holding **R** until the homebrew menu opens. |
| *They couldn't be put on the card* | See that the card has some 20 MB free and isn't locked. |
| Can I copy them from another console? | Don't. They are the console's code, and taking your own is a matter of seconds. |
