# Views and folders

A **view** decides what the shelf shows: your games, your homebrew programs, both, or only the ones you pick. A **folder**
groups games inside a view, in the grid styles made for it.

![A view's name shown as it changes](images/views.png)

## Changing the view on the shelf

- Press **L** or **R**: the previous or next view.
- Or focus the **Views** button and press **A**.

A note shows the view's name and how many things it has. The top left of the shelf shows the view in use. The view is
remembered the next time nx2-flow opens.

## The views you start with

| View | Shows |
|---|---|
| All games | Every game: NUP, NSP, XCI files and game folders. |
| Switch 2 | Switch 2 games and Switch 2 Editions. |
| Switch 1 | Switch games. |
| Homebrew | Homebrew programs (`.nro` files). |
| Everything | Games and homebrew. |

### Homebrew programs

The menu finds `.nro` files in `/switch/` and in the folders directly inside it (`/switch/<folder>/<name>.nro`). nx2-flow's
own two files are left out. Each shows its own icon and name.

**A** on a program starts it, as the homebrew menu would. nx2-flow closes.

## The views screen

Open it from **Settings > Views and folders**.

The screen has one row for each view, then **New view**, then one row for each folder of the view in use, then
**New folder**.

| On a row | Button | What it does |
|---|---|---|
| A view | **A** | Use this view. |
| A view | Left / Right | Change what it shows: *All games*, *This console's games*, *The earlier console's games*, *Homebrew programs*, *Games and homebrew*, *The ones you pick*. |
| A view | **Y** | The view keeps its own style (the one in use now), or not. Switching to the view then switches the style too. |
| A view | **X** | Delete the view. The games and programs stay. The last view can't be deleted. |
| New view | **A** | Asks for a name. The new view shows *The ones you pick*. |
| A folder | **A** | Open the folder on the shelf. |
| A folder | **X** | Delete the folder. What was in it goes back to the view's top. |
| New folder | **A** | Asks for a name, and makes a folder in the view in use. |
| Any | **B** | Save and go back to Settings. |

The views are kept in `/nx2-flow/views.txt`.

## Folders

Folders show only in the grid styles made for them (for example Channels, Glass, Boxes, Pastel, Grid and Cards). In other
styles, the games of a folder show at the view's top like any other.

- A folder stands on the shelf like a game, with how many things it has.
- **A** opens it. The top left shows the view and the folder's name.
- **B** (or a right click) closes it, and selects the folder again.
- A game is in one folder of a view at a time.

### Making a folder on the shelf

In the styles that keep games in places on pages (Channels, Glass, Pastel), you can make and fill folders without
leaving the shelf:

1. Select an **empty place** and press **A**.
2. Type the folder's name. The folder is made in that place, in the view in use.
3. To put a game in it: hold **A** on the game for half a second to pick it up, move onto the folder, and press **A**.
   The game goes into the folder.

![A folder made in an empty place](images/folder-made.png)

![A game put into the folder](images/folder-dropped.png)

This works on the view's top level (not inside an open folder). Two folders of a view can't have the same name.

### A folder's picture

A folder shows its first letter, unless it has a picture of its own:

```
/nx2-flow/folders/<folder name>.png
/nx2-flow/folders/<folder name>.jpg
```

- The picture must be **square**. 256 × 256 is best; a larger one is made smaller, by a whole step, to fit 256.
- The characters `/ \ : * ? " < > |` in the folder's name become `_` in the file's name. A folder named `A/B` uses
  `/nx2-flow/folders/A_B.png`.
- When the folder is made, a note on the shelf shows the path to use.

## Putting things in a view or a folder

For a **game** or a **homebrew program**:

1. Select it on the shelf.
2. A game: focus **Options**, press **A**, then **A** on the **Views and folders** row. A homebrew program: focus
   **Options** and press **A**.
3. The screen lists the views that show *The ones you pick*, and the folders of the view in use.
4. **A** (or left / right) puts it in that view or folder, or takes it out. Putting it in a folder takes it out of the
   view's other folders.
5. **B** goes back. The shelf is made again.

In an arranged style, carrying a game onto a folder also puts it in (see above).

You can also edit `/nx2-flow/views.txt` by hand (below).

### views.txt

One line per entry, the fields separated by a **tab**:

```
view	<name>	<what it shows>	[<style id>]
pick	<path of a game or program>
folder	<name>
in	<path of a game or program>
```

- `<what it shows>` is one of `games`, `switch2`, `switch1`, `homebrew`, `all`, `picks`.
- `pick` lines follow their `view` line (for a view that shows `picks`).
- `in` lines follow their `folder` line.
- A path is the path on the card, as the menu lists it. For example `/nx2-flow/games/My Game.nup`,
  `/nx2-flow/games/My Game` (a game folder), or `/switch/app/app.nro`.

An example (the gaps are tabs):

```
view	Favourites	picks
pick	/nx2-flow/games/My Game
pick	/switch/app/app.nro
view	All games	games
folder	Racing
in	/nx2-flow/games/Fast Game
```

Edit it with nx2-flow closed: the menu writes the file again when you leave the views screen.
