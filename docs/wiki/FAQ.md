# FAQ

## Getting started

### The homebrew menu doesn't open over my game.

Hold **R** while you start the game from the HOME menu. The first time with a game, the game starts as usual; from the second
time on, the homebrew menu opens. It opens over a Switch 2 game, a Switch 2 Edition or, with a recent kaiHEN (tried with
20261208.1), a Switch game. kaiHEN must be running: see kaiHEN's own pages.

### The shelf says "No games here yet".

- Your games must be in the games folder: `/nx2-flow/games/` unless you picked another in **Settings > Games folder**.
- Folders inside it are looked into, three levels deep.
- After copying games with the card in a computer, use **Settings > Look for games again**.
- The view in use may hide them. Press **L** or **R** for another view, or see [Views and folders](Views-and-folders.md).

### How do I open Settings, a game's options, or exit?

Move past the games with the D-pad (for example down from the shelf). The focus moves onto the buttons at the bottom. Choose
one and press **A**. You can also tap them, or click them with a Joy-Con 2 used as a mouse. See
[Using the menu](Using-the-menu.md).

### Which kaiHEN do I need?

**20261128.1 or later** to start games through LayeredFS. In Settings, the help of **Switch 2 games** says whether this kaiHEN
has LayeredFS. With an older kaiHEN, games start with the game loader only.

## Games

### It says "The console's keys are needed".

NSP and XCI files are opened with your own console's keys. Dump them yourself (for example with Lockpick_RCM) and put them
at `/switch/prod.keys`. The menu reads them on the console only. The [companion program](Companion-app.md)'s Unpack page can
also use your own copy on the PC, and can send it to your own card or console (into `/switch/prod.keys`) when you press
**Send**; it never sends it anywhere else.

### Why is my NUP (or NSP, XCI) file gone?

The first time you start it through LayeredFS, the menu unpacks it into a game folder and deletes the file once the folder is
whole. It asks first. To keep a NUP file as it is, set the game's options > **Start with** to *Game loader* before you
start it: the loader reads NUP, NSP and XCI files as they are.

### The same game is on the card twice.

Its game folder and its file are shown as one game. Starting it asks whether to delete the file. **Settings > Check for
duplicates** lists them all, to delete at once. See [Settings](Settings.md#check-for-duplicates).

### My card is FAT32 and the game is larger than 4 GB.

- A NUP file can be kept in parts, and starts with the game loader. See [Installation](Installation.md#a-nup-file-in-parts-fat32).
- On a **FAT32** card, a game folder's `romfs.bin` of 4 GB or more is written as a folder of parts (kaiHEN 20261201 or later; not tried on a FAT32 card yet). exFAT is best.

### Can I play games from a USB drive, or from my computer?

From 0.7.0 (a pre-release), yes: **Settings > USB drive and PC** (turn one on, then **Games from**). It is **highly experimental and at your own risk**. With the
game loader (0.8.0) any kaiHEN does; LayeredFS needs the nx2 fork's files (two files, in a zip with the release). See
[Games from a USB drive](Games-from-a-USB-drive.md) and [Games from a PC](Games-from-a-PC.md). It suits games of the first
Switch above all; some Switch 2 games work, loading slowly.

### "Games from" won't change to USB drive or PC.

First, turn it on: **Settings > USB drive and PC**, **USB drive** or **PC on the network**. Games from passes over the ones
that are off. From 0.8.0 the nx2 fork's two files (`/kaihen/bin/hen/main` and `/kaihen/bin/ro/main`) are needed only to
start those games through LayeredFS; before 0.8.0, to list them at all. Restart the console after you copy them. See [the fork's files](Games-from-a-USB-drive.md#the-nx2-forks-kaihen-files-needed-for-layeredfs).

### How do I delete a game?

The menu doesn't delete games. Delete its file or folder from the games folder (with the card in a computer, or a file
manager), then **Settings > Look for games again**. Its saves and settings stay in `/nx2-flow/<title id>/`.

### A game doesn't start, or the screen stays black.

1. Open nx2-flow again: what the start moved is put back.
2. Look at the game's logs:
   - Through LayeredFS: `/nx2-flow/<title id>/layered-log.txt`, and `/nx2-flow/layered-restore.txt`.
   - With the game loader: `/nx2-flow/<title id>/log.txt`, and `crash.txt` when a run ended badly. A game's options show them
     on the console (**View crash log** or **View last log**).
3. Try another title in the game's options > **In place of** (LayeredFS), or the other way in **Start with**.
4. Read [Compatibility and LayeredFS](Compatibility-and-LayeredFS.md).

### What is "In place of"?

Through LayeredFS, the console starts a title that is installed on it, and kaiHEN gives it your game's code and files. That
title is the one the game runs "in place of". It must be of the same kind as the game. See
[Compatibility and LayeredFS](Compatibility-and-LayeredFS.md).

### How do I open the overlay?

Hold **+** and **-** for two seconds in a game started with the game loader. If nothing happens, see
[It doesn't open](Overlay.md#it-doesnt-open).

### Where do mods go, and why does mine do nothing?

See [Mods and patches](Mods-and-patches.md).

### The Nintendo logo stays over the game, or a game closes at its start with 2002-6400.

Through LayeredFS, with a `standin.nso` older than 0.8.0. Copy the one of the latest release's zip to `/nx2-flow/`, and leave
**Service stand-in** and **Saves on the card** on.

### Can I choose how a game starts?

Yes. Switch games start with the [game loader](Switch-games.md) and Switch 2 games through LayeredFS unless you say otherwise: in
**Settings > Starting games** for all of them, or in a game's options > **Start with** for one. A 32-bit Switch game only has
LayeredFS.

### It says *Switch modules needed*

The game loader runs Switch games with three files of your own console, taken out once. nx2-flow does it when it is open over a
Switch game: see [Switch modules](Switch-modules.md).

## Saves

### Where are my saves?

In the game's folder, `/nx2-flow/<title id>/`:

- Through LayeredFS: `lfs-save/<user>/`, and `lfs-saves/<slot>/<user>/` for other slots. In place of `<user>`, `device` is the
  save some games keep for the whole console.
- With the game loader: `save/`, and `saves/<slot>/` for other slots.

The saves of the titles games ran in place of are kept once in `/nx2/.donor-saves/<title>/`.

### Are my saves safe?

**Back up your saves before you use nx2-flow.** By default, a game started through LayeredFS saves straight in its slot on the card,
and the saves of the title it runs in place of aren't touched. A 32-bit game, or one with *Saves on the card* off, saves into that
title instead: the next time nx2-flow opens, the game's saves go back to its slot and the title's own are put back. So:

- Open nx2-flow again after playing.
- Don't play the title the game ran in place of, as itself, before that.

### It says "Not everything could be put back".

Putting back an earlier LayeredFS start failed in part. Read what the message says. `/nx2-flow/layered-restore.txt` has the
details. Send it with a report.

### I had saves from an earlier version (the game loader).

Open the game's options > **Saved data** > **Use the game loader's saves**. They are copied into the slot in use, for each
user.

## The menu

### The menu is slow, or draws in software.

Look at **Settings > Renderer**. *Automatic* uses the GPU, unless it stopped the menu before; then it draws in software. Set
it to *GPU* to try again. The change takes effect the next time nx2-flow opens. **Show frame rate** shows which one draws.

### A cursor appears on the screen.

A Joy-Con 2 slid on a table works as a mouse. The cursor hides after 8 seconds without moving, or when you use the D-pad. See
[Using the menu](Using-the-menu.md#joy-con-2-as-a-mouse).

### The Joy-Con 2 mouse does nothing.

Older builds never showed the cursor on the console: update nx2-flow. If it still does nothing, turn on **Settings > Show
frame rate**: the line under it says what the menu reads. *mouse: no Joy-Con 2*: the Joy-Cons give no mouse. *in hand*:
the Joy-Con hasn't slid on a surface yet. *on table*: the cursor should show. *unavailable*: the system didn't give the
menu the mouse.

### The style doesn't change.

A stick pressed in on the shelf changes the style; L and R go through the views. While a Joy-Con 2 is used as a mouse, its L, R, ZL and ZR are its clicks. Also, a style can be left out of L and R in
**Settings > Style** (press **A** on the row, then left or right on a style). See [Styles](Styles.md).

### Covers don't download.

- The console needs internet access.
- Only games with a line in `/nx2-flow/covers/ids.txt` are downloaded (`<title id>=<GameTDB code>`).
- Only the games of the view in use are looked at.
- You can also put covers on the card by hand. See [Installation](Installation.md#covers).

### How do I copy games without taking the card out?

Use the receiver: the signal button on the shelf, or **Settings > Receive files from a computer**. It listens on port
**28302**. Send from the [Companion app](Companion-app.md) or any program that sends to Toronja Transfer.

### How do I put a game in a folder?

Select the game, open its **Options**, and press **A** on **Views and folders**. In the arranged styles (Channels, Glass,
Pastel), you can also pick the game up (hold **A**) and put it down on a folder, and press **A** on an empty place to make
a new folder. See [Views and folders](Views-and-folders.md#putting-things-in-a-view-or-a-folder).

### How do I give a folder a picture?

Put a square PNG or JPEG, best 256 × 256, at `/nx2-flow/folders/<folder name>.png` (or `.jpg`). See
[Views and folders](Views-and-folders.md#a-folders-picture).

### The menu makes no sound, or a style's music doesn't play.

- Check **Settings > Sounds** and **Settings > Music**: Off is silent. If the console's audio output can't be used, the
  help of these rows says why.
- No built-in style has music: only a style on the card that names a WAV file has.
- A WAV file the menu can't read is skipped, and the reason is in `/nx2-flow/style-log.txt`. See
  [Style files guide](Style-files-guide.md#sounds-and-music) for the formats it reads.

### How do I make my own style?

Start with the [Style files guide](Style-files-guide.md): it lists the formats and sizes of every file a style can have,
and walks through making one from a copy of a built-in.

## Reports

### How do I report a problem?

Open an issue at <https://github.com/Olmectron/nx2-flow/issues>. Say the nx2-flow and kaiHEN versions, the game by its title
id, the host, and attach `crash.txt`, `log.txt` or `layered-log.txt`. No game file, key or console file, and no link to one.
[`docs/help-with-an-ai.md`](https://github.com/Olmectron/nx2-flow/blob/main/docs/help-with-an-ai.md) has the steps.
