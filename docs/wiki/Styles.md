# Styles

A **style** decides how the menu's library looks and moves: the background, the colours, which texts and buttons are on
screen, its sounds and music, and where every game stands each frame. nx2-flow ships 26 built-in styles, and you can add
your own. Any of them can be given other colours and fonts without making one of your own (see
[The user's colours and fonts](#the-users-colours-and-fonts)).

A style is a folder with two files:

| file | what it is |
|---|---|
| `style.json` | the look: colours, background layers, texts, buttons, cursor, 3D models, rules (all optional) |
| `layout.js` | a JavaScript function, `layout(ctx)`, called every frame, that says where each game is drawn. See [Style layout.js](Style-layout-js.md) |

Pictures the style uses (a background, a logo, button pictures, a cursor), OBJ models and WAV sounds go in the same
folder.

Related pages: [Style files guide](Style-files-guide.md) (formats, sizes, and a step-by-step tutorial: start there to make
your first style), [Style layout.js](Style-layout-js.md) (the layout API) and [Style models](Style-models.md) (3D models made
of boxes or OBJ files).

| | |
|---|---|
| ![Channels](images/style-channels.png) | ![Glass](images/style-glass.png) |
| Channels: wide framed channels on pages, a curved bar with the clock and date | Glass: tiles of real glass over soft colour, a glass top bar and a dock of round buttons |
| ![Boxes](images/style-boxes.png) | ![Cards](images/style-cards.png) |
| Boxes: near-square boxes five across, scrolling down | Cards: a grid with labels beside each icon |
| ![Pastel](images/style-pastel.png) | ![Cartridges](images/style-cartridges.png) |
| Pastel: its own panels, buttons and texts | Cartridges: a 3D model per game, pixel font |
| ![Waves](images/style-waves.png) | ![Homebrew](images/style-homebrew.png) |
| Waves: a vertical list over animated layers | Homebrew: the homebrew view's own, /switch/ and its folders as a grid |

## Where styles live

```
/nx2-flow/styles/<id>/style.json     your style (the folder's name is its id)
/nx2-flow/styles/<id>/layout.js      its layout (or another name, set by style.json's "layout")
/nx2-flow/styles/<id>/...            its pictures and models, referred to by paths relative to this folder
/nx2-flow/styles/<id>.zip            a style kept as a zip: unpacked once into /nx2-flow/cache/styles/<id>/, again when it changes
/nx2-flow/style-log.txt              why a style failed (one line per failure, appended)
/nx2-flow/arrange/<id>@<view>.txt    where each game was placed by hand in an "arrange" style
/nx2-flow/backgrounds/<title id>/    pictures of a game for a "selected" background layer (see below)
```

- Built-in styles are listed first, then the card's folders and zips in alphabetical order.
- A zip's `style.json` may be at its top or in one folder inside it. Its files are stored or deflated (as any zip tool makes
  them); paths that would leave its folder are skipped, and a zip over 64 MB, or that unpacks to over 128 MB, isn't read.
- A plugin may name a layout for its view (its `layout` key, see [plugins](../plugins.md)): a style's id or name, its folder
  or zip in `/nx2-flow/styles`, or the full path of a style's folder or zip anywhere on the card. One outside
  `/nx2-flow/styles` is listed with the others too, so it can be chosen for other views.
- A folder without `style.json` is skipped. A folder whose name is the same as a built-in's id gets the id
  `<id> (card)` and is listed next to the built-in, marked "(yours)".
- `style.json` and `layout.js` are read up to about 1 MB; anything larger is cut and will fail to parse.

## Installing a style

- **By hand:** copy the folder to `/nx2-flow/styles/<id>/` on the SD card, then open Settings > Look > Style and press **Y**
  (read again), or restart the menu.
- **With the companion:** on its Styles page, install from a `.zip` or a folder. `style.json` may be at the top of the zip
  or one folder inside it. The companion checks that `style.json` is valid JSON and that the layout file it names
  exists, and writes the files to `/nx2-flow/styles/<id>/`. The id comes from the folder (or zip) name, lower-cased, with
  anything other than letters, digits, `-` and `_` turned into `-`. Hidden files and `__MACOSX` are skipped. A
  `preview.png` (or `.jpg`, or `screenshot.*`) at the top of the folder is shown as the style's preview in the companion.
- **One that someone shared:** on the companion's Styles page, **Shared by others** lists the styles at
  [nx2-flow-styles](https://github.com/Olmectron/nx2-flow-styles) with their previews, and installs them the same way. See
  [Shared styles](Companion-app.md#shared-styles).

![The companion's Styles page](images/companion-styles.png)

## Managing styles on the console

Settings > Look > **Style** lists every style, with its description, author and folder.

![The Styles screen](images/style-screen.png)

| button | what it does |
|---|---|
| Up / Down | move through the list |
| **A** | use this style (it is also put back in the cycle) |
| Left / Right | put the style in or out of the **cycle**. The style in use always stays in it |
| **X** | copy a built-in style to `/nx2-flow/styles/<id>-copy/` (`-copy2`, `-copy3`... if taken), to start your own from |
| **Y** | read the card's styles again (after a copy, or after editing them on a computer). This also clears earlier failures |
| **B** | back to Settings |

On the shelf, pressing either **stick** in steps through the styles in the cycle, skipping any that can't be used. The menu remembers
the style in use (`menu.cfg`'s `style`, by id or name) and the styles left out of the cycle (`styles_off`, a
comma-separated list of ids). A view can keep its own style (Settings > Views, **A** on a view, its Layout row).

### Starting from a built-in

**X** on a built-in writes its `style.json` and `layout.js` to a new folder. The copy has no `"native"` key, so it is
always drawn by its `layout.js` (see [Software and GPU drawing](#software-and-gpu-drawing)). Edit the files on a computer
or over FTP, then press **Y** on the Styles screen to load your changes. X does nothing for styles already on the card.

Another way to start: keep a built-in's layout and change only the look, with `"layout": "builtin:<id>"` in your
`style.json` (for example `"builtin:grid"`).

## When a style fails

A style can't be used when:

- `style.json` isn't valid JSON;
- its layout file is missing, or `"builtin:<id>"` names a style that doesn't exist;
- `layout.js` throws an error while loading, takes longer than 500 ms to load, or defines no global `layout` function;
- `layout(ctx)` throws, or returns something that isn't an array;
- `layout(ctx)` takes longer than **40 ms** 4 frames in a row. A single slow frame is forgiven: the previous frame's
  items are drawn again, up to 3 times in a row.

The first two are found when the list is read: the style shows "can't be used" on the Styles screen with the reason.
The others are found when the style is first drawn, or while it runs: the menu writes a line to **`/nx2-flow/style-log.txt`**
(`<name> (<id>): <error>`), shows the error at the bottom of the screen, marks the style as unusable, and switches back to
the last style that worked (or the first usable one). The error text includes the JavaScript stack, so the line number is
usually there. Fix the file and press **Y** on the Styles screen to try again.

Common mistakes:

- `console.log(...)`: there is no `console` in the layout's JavaScript; it throws `ReferenceError`.
- A trailing comma or a comment in `style.json` (JSON allows neither).
- A colour with a typo inside `"colors"` becomes black. Anywhere else, a bad colour falls back to the default.
- Forgetting `"endless": false` in a vertical list (`endless` is `true` by default, except in grids: see
  [Layout and navigation](#layout-and-navigation)).

Problems with sound files (a WAV the menu can't read) are written to the same `style-log.txt`, but they don't stop the
style: that sound is simply left out.

The [Style files guide](Style-files-guide.md#common-mistakes) has a longer checklist.

## Software and GPU drawing

The menu draws with the console's GPU, or in software (Settings > Look > Renderer). Your style works in both, with these
differences:

- **Built-in styles with a `"native"` key** (Showroom, Coverflow, Shelf, Carousel, Arc, Stack, Spotlight, Bookshelf,
  Pile) are drawn by the menu's own C++ code in software mode, and their `layout.js` is not run. Their `layout.js` runs
  on the GPU, or when the pointer is in use. Card styles always run their `layout.js`.
- `ctx.gpu` tells the layout which renderer is drawing. In software, each game is drawn by the CPU: keep the number of
  items low (the built-ins draw 5 games each side in software, 10 on the GPU).
- In software, `"shapes"` layers are drawn as discs only, glows and bubbles as a few rings, wave ribbons as bands, and
  pictures with nearest-pixel scaling.

## style.json reference

Every key is optional. A colour is `"#RRGGBB"`, `"#RRGGBBAA"` (alpha last), `"#RGB"`, or `[r, g, b, a]` with numbers
0..255. Positions are in screen pixels: the screen is 1280 × 720, x to the right, y down. Numbers given outside their
range are clamped.

### Meta

| key | type | default | description |
|---|---|---|---|
| `name` | string | the folder's name | shown in the Styles list and in "Style: ..." notices |
| `author` | string | empty | shown in the Styles list's help line |
| `description` | string | empty | shown in the Styles list's help line |
| `layout` | string | `"layout.js"` | the layout file in the style's folder, or `"builtin:<id>"` to use a built-in style's layout |
| `theme` | string | `"user"` | `"dark"` or `"light"` force a theme while the style is used; anything else follows the user's setting |
| `native` | string | none | built-in styles only: the menu's own drawing used in software mode. Ignored in card styles |
| `only` | string | none | the one kind of view the style is made for: `"homebrew"`. No other view can use it (it is left out of L / R and of the other views' layouts), and a view of that kind with no layout of its own gets it. The built-in Homebrew style says `"only": "homebrew"` |

### Layout and navigation

| key | type | default | description |
|---|---|---|---|
| `endless` | bool | `true`; `false` in grids | left and right wrap round from the last game to the first. Only when Settings > Look > Endless shelf is on and there are 2+ games. When the key is left out, a style with `"navigation": {"type": "grid"}` or `"arrange"` gets `false` |
| `navigation.type` | string | `"line"` | `"line"`: left and right move one game. `"grid"`: up and down move a row, left and right one game. `"vertical"`: up, down, left and right all move one game |
| `navigation.columns` | number | `1` | games per row for `"grid"` (min 1); passed to the layout as `ctx.columns` |
| `navigation.select` | string | `"zoom"` in a line; `"start"` otherwise | what **A** on a game does: `"zoom"` brings it forward, its case large with a Start and an Options button (as WiiFlow); `"start"` starts it at once. Never `"zoom"` in an arranged style. The built-in Front, Home, Showcase, Super and Tiles say `"start"` |
| `arrange` | object | none | when present, the games sit on pages of places that the user arranges by hand (below). Replaces `navigation` |
| `arrange.columns` | number | `4` | places across a page, 1..12 |
| `arrange.rows` | number | `3` | places down a page, 1..8 |
| `folders` | bool | `false` | show the view's folders as items (only in `"grid"` or `arrange` styles) |

Other pad keys, whatever the style: ZL / ZR jump several games (3 rows in a grid, 6 in a vertical list, 5 on a line, a
page in an arranged style); X / Y jump to the next or previous first letter (not in arranged styles). With the pointer,
hovering selects in grid, vertical and arranged styles; on a line, clicking a side game brings it to the middle and
clicking the middle one starts it.

### Colours

`"colors"` is an object of role names to colours. They replace the theme's own (after `theme` is applied) on the shelf
and on the menu's screens while the style is used.

| role | used for |
|---|---|
| `background` | page background of screens and panels |
| `rail` | the drawer |
| `surface`, `surfaceHi` | rows and cards, normal and focused |
| `badge` | small fills (chips, button badges) |
| `accent`, `accentDim` | the accent (focus, outlines, highlights) |
| `text`, `textDim` | main and secondary text |
| `onAccent` | text on an accent fill |
| `error` | errors |
| `hintBar` | the bar of button hints |
| `line` | hairlines between rows |
| `focus` | the focus ring |
| `warnBg`, `warnText` | warnings |
| `wall`, `horizon` | the menu's default backdrop, top to horizon (and the default of gradient layers, see below) |
| `floorNear`, `floorFar` | the menu's default floor |

### Palette: colours by name

`"palette"` is an object of names to colours: the style's own colours, named once and used anywhere a colour is given
(in `colors`, background layers, panels, texts, buttons, the cursor, and the plates `layout.js` returns) as `"$name"`,
or `"$name/AA"` for the same colour with the alpha `AA` (two hex digits):

```json
"palette": { "background": "#1B1E25", "background2": "#111317", "accent": "#4FD1C5",
             "text": "#F2F4F8", "textDim": "#9AA3B2", "panel": "#22262E", "glow": "#4FD1C5" },
"colors": { "background": "$background", "accent": "$accent", "text": "$text", "textDim": "$textDim", "surface": "$panel" },
"background": [ { "type": "gradient", "top": "$background", "bottom": "$background2" },
                { "type": "glow", "color": "$glow", "x": 0.1, "y": 0, "radius": 520, "alpha": 0.1 } ],
"panels": [ { "x": 0, "y": 0, "w": 1280, "h": 80, "radius": 0, "color": "$panel/C0" } ]
```

Six names are the ones the user can change in every style (below): `background` (the top of the backdrop), `background2`
(its lower part), `accent`, `text`, `textDim` (secondary text) and `panel` (boxes, bars, plates). Any other name is the
style's own (`"tile"`, `"bar"`, `"folder"`...); the user can change those too. A name can be another's
(`"glow": "$accent"`, or `"$accent/60"`): it then follows that colour, the user's too, unless the user chose it apart. A name the palette hasn't got is looked up
among the roles of `colors` (`"$surface"`, `"$wall"`...). Missing standard names are filled in from `colors` and the theme.
`layout.js` gets the palette as `ctx.colors` (see [Style layout.js](Style-layout-js.md)).

The built-in styles all have a palette, so that every colour of theirs follows the user's.

### The user's colours and fonts

Any style, the built-in ones too, can be given other colours and fonts without making a style of one's own: on the console in
**Settings > Look > Colours and fonts** (for the style in use; left and right on its Layout row go through the others), or in
the companion app's **Styles** page (the palette button of each style). They are kept apart from the style, in
`/nx2-flow/style-looks.json`, so a built-in style is still updated with the menu, and a style's own files are never changed:

```json
{
  "channels": { "colors": { "accent": "#FF8A3D", "panel": "#1E2A44" }, "font": "bold", "textSize": 1.12,
                "shadow": "auto", "glass": { "on": true, "blur": 24, "tint": "#FFFFFF38" } },
  "my-style (card)": { "colors": { "background": "#0E1A3A" } }
}
```

| key | values | what it does |
|---|---|---|
| `colors` | name: colour | the palette's colours of those names. In a style without a palette, the menu finds where each is used: the accent in outlines, rings and everything of the old accent's colour; the panel in boxes, bars and plates; the background in its gradients (keeping their shading and see-through parts), checkerboards and grids; the text where the style used the old text colours |
| `font` | `menu`, `bold`, `pixel` | the shelf's font: the menu's, the menu's drawn bold, or the pixel font |
| `textSize` | `0.9`, `1.12`, `1.25`, `1.4` (0.7..1.6) | the size of every text of the style, its labels and its buttons' words |
| `shadow` | `auto`, `on`, `off` | a soft shadow under the text: `auto` only where the text would be hard to read (over a picture, or with too little contrast) |
| `glass` | `true` / `false`, or `on`, `blur` (0..64), `tint` | glass (below) for the style's panels, buttons and the plates of its games, or none at all |

A card style's look is under its id, or `"<id> (card)"` when a built-in one has the same id. Whatever the colours, the text is
kept readable: a text that would have too little contrast with what is under it (a panel, or the background at its height)
is given the user's text colour, or its light or dark counterpart. Pictures and movies of a background (`image`, `selected`)
are never replaced or covered: the colours go to what is drawn over and round them.

### Glass

Glass is a pane through which what is under it is seen blurred and tinted, with a lit edge: the backdrop, the panels and
the games drawn before it. It can be given to panels (`"glass": true` on a panel), placed buttons (`"glass": true` on a
button), the plates `layout.js` puts behind games (`plate.glass`), or all of a style's plates at once with the top-level key:

```json
"glass": { "blur": 22, "tint": "#FFFFFF30", "edge": "#FFFFFFA0", "edgeWidth": 1.5, "shine": 0.35,
           "saturation": 1.25, "plates": true, "panels": false, "buttons": false }
```

| key | default | what it does |
|---|---|---|
| `blur` | `18` | how much what is under it is blurred, 0..64 |
| `tint`, or `top` and `bottom` | white at 25% to 14% | the colour it is tinted with, from its top to its bottom (alpha: how much). A panel's or button's own colours are its tint when it is glass |
| `edge`, `edgeWidth` | white at 63%, `1.5` | its lit rim, 0..8 pixels |
| `shine` | `0.35` | a light from its top, 0..1 |
| `saturation` | `1.25` | the colour of what is seen through it, 0..3 (1: as it is) |
| `plates`, `panels`, `buttons` | `false` | every plate, panel or placed button is glass |

`"glass": true` alone makes the plates glass. On the GPU the blur is real (the screen as drawn so far, made small and blurred
once a frame); in software a cheaper copy of the backdrop is blurred, so glass over moving games looks a little less soft.
A pane needs something to blur: soft colour, glows or shapes behind it. The user can turn glass on or off for any style,
and change its blur and tint (above).

### Background layers

`"background"` is an array of layers (at most 32), drawn back to front. With no `background`, the menu draws its own
wall and floor (the `wall`, `horizon`, `floorNear` and `floorFar` colours).

Keys every layer has:

| key | type | default | description |
|---|---|---|---|
| `type` | string | `"gradient"` | `gradient`, `image`, `selected`, `waves`, `bubbles`, `particles`, `shapes`, `checker`, `scanlines`, `grid`, `bar`, `glow` |
| `alpha` | number | `1` | opacity, 0..1 |
| `pulse` | [min, max, seconds] | none | the opacity goes between `min` and `max` times `alpha`, over a period (all three numbers needed) |

| type | keys (default) | what it draws |
|---|---|---|
| `gradient` | `top`, `bottom` (the current wall and horizon colours, see note), `from` (0), `to` (1) | a vertical gradient across the screen. `from` / `to` are shares of the screen's height (0 = top, 1 = bottom) or `"floor"` (the shelf's floor line) |
| `image` | `file`, `fit` (`"cover"`), `x`, `y` (0.5), `scroll` ([0, 0]) | a PNG, JPEG or GIF of the style's folder. Animated GIFs play. `fit`: `cover` (fills the screen, edges cut), `contain` (whole picture, bands left), `center` (its own size), `tile` (repeated), anything else stretches. `x`, `y` (0..1) place a picture that doesn't fill the screen. `scroll`: [x, y] pixels per second. With `tile` the pattern moves; with any other `fit` the picture moves and wraps round the screen (what leaves one edge comes back at the other) |
| `selected` | `images` (`"/nx2-flow/backgrounds"`), `fallback` (`"cover"`), `fit` (`"cover"`), `x`, `y` (0.5), `speed` (1) | the selected game's own picture (below), faded in over 0.4 s when the selection changes. `fallback`: `"cover"` shows the game's cover when it has no picture, `"none"` shows nothing. `speed` above 0 makes the picture drift slowly sideways |
| `waves` | `color` (white), `count` (3), `y` (0.5), `amplitude` (30), `wavelength` (400, min 20), `speed` (1), `thickness` (80) | `count` soft sine ribbons across the screen around height `y` (share of the screen) |
| `bubbles` | `color`, `count` (3), `size` ([20, 60]), `speed` (1), `seed` (1) | soft discs rising from the bottom. `size` is [min, max] radius in pixels; `speed` roughly pixels per second |
| `particles` | `color`, `count` (3), `size` ([20, 60]), `speed` (1), `seed` (1) | twinkling soft dots drifting to the right |
| `shapes` | `color`, `count` (3), `size` ([20, 60]), `speed` (1), `seed` (1) | squares, diamonds and circles drifting and turning slowly (discs only in software) |
| `checker` | `color`, `top` (the current wall colour), `size` (20: the square's side, min 4), `scroll` ([0, 0]) | a moving checkerboard of `color` and `top` |
| `scanlines` | `color`, `size` (20: the gap, min 2) | a 1-pixel line every few pixels, over the layers under it |
| `grid` | `color`, `size` (20: the gap between lines, min 6), `line` (1: the lines' width in pixels, 0..40), `scroll` ([0, 0]) | thin lines across and down, like squared paper, moving with `scroll` |
| `bar` | `from` (0: where its edge is, a share of the screen's height), `amplitude` (30), `flat` (0.6), `top`, `bottom`, `color` (white), `line` (1) | a band across the screen whose edge is level in the middle and curves near the sides (below) |
| `glow` | `color`, `x`, `y` (0.5), `radius` (300) | a soft disc fading out to its edge, at (`x`, `y`) as shares of the screen |

`count` is limited to 0..400. `seed` changes the random placement. `scroll` is an array of two numbers. `size` is either
`[min, max]` or a single number (the same as `[n, n]`); for `checker`, `scanlines` and `grid` only the first number is
used.

**The bar layer.** Its edge sits at `from` × 720 in the middle part of the screen (`flat`, a share of the width, 0..1),
then curves smoothly by `amplitude` pixels towards the left and right edges: up for a bar at the bottom (a negative
`amplitude` curves down). It is filled with a gradient from `top` (at its edge) to `bottom` (at the screen's edge), and
its edge is drawn as a line of `color`, `line` pixels thick (0: no line). It rises from the bottom of the screen, unless
both `y` and `from` are below 0.5: then it hangs from the top, and the sides curve down. The Channels built-in uses one:

```json
{ "type": "bar", "from": 0.815, "amplitude": 44, "flat": 0.58,
  "top": "#F7F8F9", "bottom": "#D3D6DA", "color": "#3CB9E8", "line": 3 }
```

**Note on defaults:** when a gradient, checker or bar layer leaves out `top` / `bottom`, it takes the wall and horizon colours
that were active when the styles were read (the dark theme's at start-up), not your style's `colors`. Always give both.

**The selected game's pictures.** For a `selected` layer, the menu looks in the `images` folder (a card path when it starts
with `/`, otherwise relative to the style's folder), first by the game's title id, then by its name:

```
<images>/<title id>/*.jpg|png|gif|jpeg     a folder of pictures: one is picked at random each time the game is selected
<images>/<title id>.jpg|png|gif|jpeg       a single picture
<images>/<game name>/...                   the same, by the game's name
<images>/<game name>.jpg...
```

The companion can download these pictures for every game. The picture is read from the card when the selection changes,
so keep the files reasonably small.

### Cover

How games are drawn. `"cover"` is an object:

| key | type | default | description |
|---|---|---|---|
| `cover.case` | bool | `true` | games stand as 3D cases. `false`: flat cards. Also off when the user turns cases off in Settings |
| `cover.reflection` | bool | `true` | reflections on the floor (each layout item can also turn its own off) |
| `cover.float` | bool | `true` | the hover of side games, in the menu's own (native) drawing only. A `layout.js` makes its own hover |
| `cover.outline` | colour | the accent | the colour of the ring drawn round items with `outline: true` |
| `cover.pixelate` | number | `0` | draw the games' pictures in squares of this many pixels (0..32): a retro look |

### Text

`"text"` is an object. It controls the menu's own lines and adds your own.

| key | type | default | description |
|---|---|---|---|
| `text.header` | bool | `true` | "nx2-flow" and the view's name at the top left |
| `text.host` | bool | `true` | the console summary line at the top |
| `text.counter` | bool | `true` | "3 of 11" at the top right |
| `text.title` | bool or object | shown, `y` -126, `size` 28 | the selected game's name, centred. Object: `show` (true), `y` (a negative `y` counts up from the bottom), `size` (10..64) |
| `text.subtitle` | bool or object | shown, `y` -100, `size` 17 | the line under it: publisher, version, saved-data slot (or why the game can't start). Same keys as `title` |
| `text.clock` | bool or object | hidden | the time (HH:MM). Object: `show` (true), `x` (-1 = centred), `y` (40), `size` (20, 10..96), `color` (the text colour) |
| `text.battery` | bool or object | hidden | a battery icon with its percentage. `true` shows it where it is by default. Object: `show` (true), `x` (1180), `y` (40), `size` (18, 10..64) |
| `text.folder` | bool or object | shown | the open folder's name, with an arrow back out of it, at the top left. Object: `show` (true), `x` (32), `y` (30), `size` (24, 10..64), `color`, `background` |
| `text.shadow` | colour | none | a soft shadow of this colour under the shelf's text (the user's Colours and fonts can turn it on where it is needed) |
| `text.font` | string | the menu's font | `"pixel"`: a pixel font for the shelf's text (titles, labels, your texts, pills). Not for the menu's screens |
| `text.pixel` | number | `3` | with `"font": "pixel"`, how many screen pixels wide each font pixel is (2..8) |
| `text.texts` | array | none | your own texts (at most 16), below |

Each entry of `text.texts`:

| key | type | default | description |
|---|---|---|---|
| `text` | string | empty | the words, with placeholders (below) |
| `x` | number | `-1` | -1 centres it on the screen; otherwise where `align` puts it |
| `y` | number | `40` | its baseline |
| `size` | number | `20` | 8..96 |
| `color` | colour | the text colour | |
| `align` | string | `"left"` | `left`, `center` or `right`: which part of the text is at `x` |
| `blink` | number | `0` | seconds per blink (shown 60% of the time); 0 is steady |

Placeholders filled in every frame:

| placeholder | becomes |
|---|---|
| `{time}` | the time, 24-hour, `14:05` |
| `{time12}` | the time, 12-hour, `2:05` (no leading zero) |
| `{ampm}` | `AM` or `PM` |
| `{date}` | the date, `30/11/2026` (day/month/year) |
| `{shortdate}` | day and month, `30/11` |
| `{weekday}` | the day's short name, `Mon` |
| `{day}`, `{month}`, `{year}` | `30`, `11`, `2026` (day and month with two digits) |
| `{monthname}` | the month's short name, `Nov` |
| `{battery}` | the battery, `76%` (empty when unknown) |
| `{count}` | how many items the view shows |
| `{index}` | the selected item's number, from 1 |
| `{style}` | the style's name |
| `{source}` | where the games listed are: `SD` or `USB` (Settings > USB drive and PC > Games from) |
| `{view}` | the view's name |
| `{folder}` | the folder open: in the homebrew view a path of the card (`sdmc:/switch/Tools/`), elsewhere the folder's name |
| `{path}` | where the selected item is on the card: a homebrew program's file, a folder of the card's |
| `{star}` | `Starred` for a starred homebrew program or folder |
| `{title}`, `{publisher}` | the selected game's name and publisher |
| `{version}` | `Version 1.2.0` |
| `{size}` | its file size, `3.2 GB` |
| `{kind}` | `NUP file`, `NSP file`, `Game card dump`, `Game folder (LayeredFS)`, `Homebrew`, `Folder: N things` |
| `{id}` | `Title 0100...` |
| `{slot}` | `Saved data: <slot>` |
| `{start}` | `Starts through LayeredFS` or `Starts with the game loader` |
| `{line}` | publisher, version and size on one line |
| `{note}`, `{error}` | the game's note; why it can't be started |

An unknown placeholder becomes empty text. Day and month names are in English. Your texts are drawn under the games.
Placeholders also work in the `text` of placed buttons (below).

### Panels

`"panels"` is an array (at most 32) of boxes and pictures drawn under the games and texts: a box behind a clock, a logo.

| key | type | default | description |
|---|---|---|---|
| `type` | string | `"image"` if `file` is set, else `"box"` | `box`, `image`, or `battery` (a box with a battery gauge in it) |
| `x`, `y` | number | `0` | its top-left corner |
| `w`, `h` | number | `100`, `40` | its size |
| `radius` | number | `12` | corner roundness (box, battery) |
| `color` | colour | `#FFFFFFC0` | sets `top` (and so `bottom`) at once |
| `top`, `bottom` | colour | `color` | a vertical gradient (box, battery) |
| `file` | string | none | a picture of the style's folder, stretched to `w` × `h` (image) |
| `alpha` | number | `1` | the picture's opacity (image) |
| `shadow` | bool | `false` | a soft shadow under it |

### Buttons

The menu's buttons can be shown, hidden, relabelled and placed, but **what each one does is fixed**: an action always does
the same thing as its pad button. `"buttons"` is an object:

| key | type | default | description |
|---|---|---|---|
| `buttons.corners` | bool | `true` | the round Settings and Receive buttons at the bottom left and Exit at the bottom right. When `false`, small Exit, Settings and Options buttons are added at the top right for any of the three the style doesn't place itself |
| `buttons.pills` | bool or array | the menu's set | the row of pill buttons at the bottom. `false` (or an empty array `[]`) hides it. An array (at most 12) of `{ "action": ..., "label": ... }` sets which pills are shown and their words (`label` empty: the menu's word) |
| `buttons.startHint` | bool | `false` | a "Start" pill at the bottom right |
| `buttons.row` | object | none | a centred row of round icon buttons: `y` (560), `gap` (100, between their middles), `items` (an array of action names, at most 10) |
| `buttons.items` | array | none | buttons placed anywhere (at most 16), below |

The actions:

| action | pad button | does | pills | row | items |
|---|---|---|---|---|---|
| `play` | A | start the selected game | yes | yes | yes |
| `flip` | X | turn the selected case round | yes | yes | yes |
| `options` | Y | the game's options (a homebrew program: its views and folders) | yes | yes | yes |
| `start_settings` | ZR | the screen before a start through LayeredFS | yes | yes | yes |
| `shelf` | L R | the next style in the cycle | yes | yes | yes |
| `style` | L R | the same as `shelf` | yes | yes | yes |
| `settings` | - | Settings | yes | yes | yes |
| `transfer` | ZL | receive files from a computer | yes | yes | yes |
| `exit` | + | leave the menu | yes | yes | yes |
| `views` | V | the next view | yes | yes | yes |
| `dump` | D | back up a game card | yes | yes | yes |
| `extraction` | | the extraction screen: unpack, cut in parts, join, delete game files | yes | yes | yes |
| `source` | | the games of the SD card, or of a USB drive (experimental): Settings > USB drive and PC > Games from, switched | yes | yes | yes |
| `page_prev`, `page_next` | ZL / ZR on the games | a page back or on: in an arranged style a page, elsewhere a jump of several games, as ZL / ZR | | | yes |
| `prev`, `next` | | one game back or on (in an arranged style: a page, as `page_prev` / `page_next`) | | | yes |
| `games`, `media` | | the style's games, or its movies (only in a style with a [Media section](#media)) | | | yes |

An action a pill or the row doesn't know is left out. The menu's default pills are Play, Flip, Options, Start settings,
Style, Views. The row's icons and size are the menu's.

Each entry of `buttons.items`:

| key | type | default | description |
|---|---|---|---|
| `action` | string | none | one of the actions above |
| `x`, `y` | number | `0` | its middle |
| `size` | number | `64` | its width and height |
| `shape` | string | `"circle"` | `circle`, `rounded`, `square` |
| `background` | colour | `#FFFFFF` | its fill |
| `color` | colour | `#505050` | its icon's colour |
| `icon` | string | none | one of the menu's icons: `gear`, `power`, `link`, `info`, `shelf`, `flip`, `check`, `search`, `refresh`, `back`, `left`, `right`, `mail`, `play`, `user`, `warning` |
| `file` | string | none | a picture of the style's folder, used instead of `icon` (inset 14% from the edge) |
| `ring` | colour | none | a ring round it, of this colour |
| `ringWidth` | number | `3` | the ring's width in pixels (0..20) |
| `text` | string | none | words on it, in `color`: under the icon (or picture) when it has one, else in its middle. Placeholders work (`{time}`...) |
| `textSize` | number | `16` | the words' size (8..64) |
| `shadow` | bool | `true` | a soft shadow under it |
| `hint` | bool | `true` | read but currently not drawn |
| `activeBackground`, `activeColor` | colour | none | a `games` or `media` button's fill and words while its section is the one shown (a tab) |

A transparent `background` (`"#FFFFFF00"`) and `"shadow": false` give a bare icon, as the page arrows of Channels and
Glass:

```json
{ "action": "page_next", "x": 1250, "y": 278, "size": 52, "background": "#FFFFFF00",
  "color": "#3CB9E8", "icon": "right", "shadow": false }
```

All buttons respond to the pointer and to the pad: pressing the d-pad past the last game moves the focus onto the
buttons drawn that way, and A presses the focused one.

### Cursor

How the pointer looks (when a Joy-Con 2 is used as a mouse). Each style has its own; a style of yours on the card sets
its own the same way, in its `style.json`. `"cursor"` is an object:

| key | type | default | description |
|---|---|---|---|
| `cursor.image` | string | none | a picture of the style's folder |
| `cursor.hotspot` | [x, y] | [0, 0] | the point of the picture that points, in the picture's own pixels |
| `cursor.size` | number | `48` | the drawn size: of the picture's longer side, or of the drawn arrow or hand (8..256) |
| `cursor.shape` | string | the menu's arrow | without `image`: `"hand"` draws a pointing hand, `"arrow"` (or nothing) the arrow |
| `cursor.color` | colour | white | without `image`: the fill of the arrow or the hand |
| `cursor.outline` | colour | dark grey | without `image`: the edge round it |
| `cursor.player` | bool | `false` | a small badge by the cursor |
| `cursor.playerText` | string | `"P1"` | the badge's text |
| `cursor.playerColor` | colour | `#00B0E0` | the badge's colour |

A picture keeps its own colours: `color` and `outline` are for the drawn arrow and hand. The point of the drawn ones is
their tip; a picture's is `hotspot`. A style with no `"cursor"` shows the white arrow at 48.

```json
"cursor": {
  "shape": "hand",
  "size": 64,
  "color": "#FFE9A8",
  "outline": "#5A3A10",
  "player": true,
  "playerText": "P1",
  "playerColor": "#E04040"
}
```

A picture instead, its tip 6 pixels in from its top left corner:

```json
"cursor": {
  "image": "pointer.png",
  "hotspot": [6, 6],
  "size": 56
}
```

The built-in styles: Channels, Glass and Pastel have the hand with a P1 badge, the others the arrow.

![The hand cursor with its badge](images/style-pointer-hand.png)

### Launch screen

What the style shows once a game is chosen, before it starts. `"launch"` is an object:

| key | type | default | description |
|---|---|---|---|
| `launch.screen` | string | see below | `"banner"`: the game's own screen first (its picture, or its icon floating, its name and facts, then Back, Start and an options button); Start plays the intro. `"intro"`: the intro at once. `"zoom"`: the case brought forward (on a shelf that goes from side to side; elsewhere the intro). `"none"`: the game starts at once. Left out: zoom on a side-to-side shelf, else the intro |
| `launch.intro` | string | `"fade"` | `"fade"`, `"zoom"` (the game's face grows), `"waves"` (ribbons of light, the face and name at the left), `"hero"` (the picture full screen, a ring turning), `"insert"` (put in from above, as a cartridge, then a flash), `"flash"` (a flash, then a blink), or `"none"` |
| `launch.seconds` | number | `1.2` | the intro's length (0.2..6) |
| `launch.images` | string | `"/nx2-flow/backgrounds"` | where a game's own pictures are: `<title id or name>.jpg/.png/.gif`, or a folder of that name (one of its pictures at random). A path without a leading `/` is in the style's folder |
| `launch.fallback` | string | `"icon"` | without a picture: `"icon"` floats the game's icon, `"cover"` its cover |
| `launch.backdrop` | colour | `#000000` | around the banner's frame |
| `launch.frameTop`, `launch.frameBottom` | colour | `#F4F6F8`, `#C9D3DC` | behind the floating icon |
| `launch.border` | colour | `#E6E6E6` | the frame's edge |
| `launch.bar` | colour | `#DCDDDF` | the band the buttons are on |
| `launch.button`, `launch.buttonText` | colour | `#FFFFFF`, `#4A4A4A` | the buttons |
| `launch.ring` | colour | `#34BEED` | the focused button's ring and the arrows |
| `launch.text`, `launch.textDim` | colour | `#2E3238`, `#6A717A` | the name and facts under the floating icon |
| `launch.startLabel`, `launch.backLabel` | string | `"Start"`, `"Back"` | the buttons' words |
| `launch.arrows` | bool | `true` | arrows at the sides; L and R go to the previous and next game |
| `launch.info` | bool | `true` | the game's name and facts |
| `launch.gear` | bool | `true` | the options button (Y does the same) |
| `launch.sound` | string | `"start"` | the effect played as the intro begins |
| `launch.banner` | string | `"beside"` | a game's moving banner (a Wii disc's; a 3DS game's) on the zoom screen: `"beside"` puts it at the top of the card beside the case, over the name and facts, as WiiFlow does; `"none"` leaves it out. On the banner screen (`"screen": "banner"`) it is always the game's picture |
| `launch.bannerSound` | bool | `true` | the banner's own sound (a Wii disc's sound.bin, a 3DS game's jingle) while it is shown, on the banner screen and beside the case; the style's music is quieter meanwhile |

B on the banner goes back to the shelf; B during an intro stops it. After the intro comes the menu's own confirmation, as
before. One game can skip all of this: its options, Troubleshooting, **Launch screen: Skipped**.

![A banner, with the game's picture](images/style-launch-banner.png)

### Media

A style can have a Media section: the movies of a folder of the card, shown where the games are and as the games are (the
layout is the same; each movie's icon is a picture from its first minutes, its name is its file's name without its
extension). Its `games` and `media` buttons switch between the two; L or R also goes back to the games. `"media"` is an
object (or `true`, for the defaults):

| key | type | default | description |
|---|---|---|---|
| `media.enabled` | bool | `true` | the section is there |
| `media.folder` | string | `"/nx2-flow/movies"` | where the movies are (and in its folders, one level down) |
| `media.extensions` | array | `["mp4", "mkv"]` | the files that are movies |

The pictures are made on the console the first time the section is shown (a second or so each), and kept in
`/nx2-flow/cache/movies/`. In texts, `{items}` says `games` or `movies` (Front: `"{count} {items}"`).

A on a movie plays it (what it plays and how to use it: [Movies](Movies.md)). Movies are decoded by the console's processor (the Switch 2's video decoder can't be reached from a
homebrew program); H.264 at 1080p plays in step with its sound. The player:

| button | does |
|---|---|
| A or + | pause, play |
| Left, Right | 10 seconds back, on |
| Up, Down | a minute on, back |
| L, R (or ZL, ZR) | 5 minutes back, on |
| Y | from the start |
| X or - | what the file is (its video and sound) |
| B | back to the list (where it was left is kept, and played from there next time) |

A tap (or a click of the Joy-Con 2's pointer) shows the controls; on the line, it jumps there.

The built-in style Front has it:

```json
"media": { "folder": "/nx2-flow/movies", "extensions": ["mp4", "mkv"] }
```

### Models

`"models"` is an object of names to 3D models (at most 32), used by layout items with `model: "<name>"` instead of a case.
A model is made of boxes (`parts`) or read from an OBJ file. See [Style models](Style-models.md).

| key | type | default | description |
|---|---|---|---|
| `models.<name>.parts` | array | none | boxes, each `{ "box": [x, y, z, w, h, d], "color": ..., "label": "front" }` (at most 200) |
| `models.<name>.file` | string | none | an OBJ file of the style's folder (card styles only) |
| `models.<name>.materials` | object | none | OBJ material name to `"#RRGGBB"` or `"label"` |
| `models.<name>.labelColor` | colour | `#E0E0E0` | the label's colour when the game has no picture |

### Sounds and music

A style on the card can bring its own sound effects and music, as WAV files in its folder. Built-in styles have neither:
the menu's own effects are made by the menu itself (synthesized tones), and there is no default music.

```json
"sounds": { "move": "sfx/move.wav", "select": "sfx/select.wav", "back": "sfx/back.wav", "volume": 0.8 },
"music": { "file": "music/theme.wav", "volume": 0.6, "loop": true }
```

| key | type | default | description |
|---|---|---|---|
| `sounds.<name>` | string | the menu's own | a WAV file of the style's folder, played in place of the menu's effect of that name (names below) |
| `sounds.volume` | number | `1` | the style's effects' volume, 0..1 |
| `music` | string or object | none | a WAV file of the style's folder, played while the style is in use. A string is the file; an object has the keys below |
| `music.file` | string | none | the WAV file |
| `music.volume` | number | `0.7` | 0..1 |
| `music.loop` | bool | `true` | start again from the beginning at the end |

| effect name | played when |
|---|---|
| `move` | the selection moves to another game or place, or to another row of a screen |
| `focus` | the focus moves onto the on-screen buttons, or between them |
| `select` | a question is answered (not with B) |
| `start` | reserved: read, but not played by this version |
| `back` | a screen closes back to the shelf |
| `open` | a screen opens over the shelf (Settings, options...), or another screen opens from it |
| `close` | a question is closed with B |
| `page` | an arranged style's page turns, the view changes, or a folder opens or closes |
| `style` | the style changes |
| `carry` | a game is picked up to be moved (A held) |
| `drop` | a carried game is put down |
| `error` | an error notice, or a question that warns |
| `ask` | a question is asked |
| `toggle` | left / right on a screen's row |

One sound at a time per change: when several things change at once, the first that fits in this order is played: `ask` /
`error`, `open` / `back`, `select` / `close`, `style`, `page`, `carry` / `drop`, `move`, `focus`, `toggle`. An effect the
style doesn't name keeps the menu's own sound.

- **Format:** WAV only. 16-bit or 8-bit PCM, or IMA ADPCM (the Microsoft format, code 0x11). Mono or stereo. 8000 to
  192000 Hz; 48000 Hz plays as it is, other rates are resampled.
- **Effects** are read whole into memory, at most 10 seconds each (a longer file is cut).
- **Music** is streamed from the card while it plays, so its length doesn't matter. It starts when the style is put in
  use and stops when another style (without that music) is.
- A file that can't be read is left out, and the reason is written to `/nx2-flow/style-log.txt`.
- The user's **Settings > Sound > Sounds** and **Settings > Sound > Music** levels (Off, Low, Medium, High) are applied on top of the
  style's `volume`. Music is off when Settings > Sound > Music is Off.

See the [Style files guide](Style-files-guide.md#sounds-and-music) for sizes and how to convert files.

### Folders, arranged pages and endless shelves

- **`endless`** wraps the shelf round. It needs the user's Settings > Look > Endless shelf on, and only applies to left and
  right. It is off by default in grid and arranged styles; set `"endless": false` for vertical lists too.
- **`folders`**: the views' folders (Settings > Views) appear as items only in styles with `"folders": true`
  **and** either `"navigation": {"type": "grid"}` or `"arrange"`. Elsewhere, games in folders are listed normally. In the
  homebrew view, the folders are the card's: those of `/switch/`, as the homebrew menu shows them (see
  [Views and folders](Views-and-folders.md#the-homebrew-view-and-the-cards-folders)); their folder picture is drawn in the
  palette's `folder` colour when the style has one, on a tile of its `folderTile` colour (else the folder's colour, very
  light).
  A folder item's `{kind}` is `Folder: N things`; A opens it, B goes back out. Its picture is
  `/nx2-flow/folders/<name>.png` or `.jpg` when there is one (see [Views and folders](Views-and-folders.md#a-folders-picture)).
- **`arrange`**: the games sit on pages of `columns` × `rows` places, with empty places, and an empty page always at the
  end. Hold **A** half a second on a game to pick it up, move, then **A** to put it down (swapping with the game there)
  or **B** to cancel. ZL / ZR change page. The places are saved in `/nx2-flow/arrange/<style id>@<view>.txt`, one line
  per game: `<place>\t<game's path>`. Games not listed fill the first empty places. The layout gets `ctx.slots` and
  the related fields (see [Style layout.js](Style-layout-js.md#arranged-styles)).
- **`arrange` with `"folders": true`**: **A** on an empty place makes a new folder there (its name is asked at once),
  and a carried game put down on a folder goes into it.

### What is drawn, in order

1. background layers (or the menu's wall and floor)
2. panels, then your texts and the battery
3. header, counter, clock, host line
4. the games from `layout.js`: reflections, then plates, outlines and games by `z`, then labels
5. the title and subtitle
6. pills, button row, placed buttons, start hint, corner buttons
7. the cursor

## A minimal style

`style.json`:

```json
{
  "name": "My Row",
  "author": "me",
  "description": "Flat covers in a row on a dark gradient.",
  "endless": true,
  "theme": "dark",
  "colors": { "accent": "#FF8A3D" },
  "background": [
    { "type": "gradient", "top": "#101418", "bottom": "#26303A", "from": 0, "to": "floor" },
    { "type": "gradient", "top": "#26303A", "bottom": "#0A0C0E", "from": "floor", "to": 1 },
    { "type": "particles", "color": "#FFFFFF", "count": 30, "size": [1, 2.5], "speed": 6, "alpha": 0.5 }
  ],
  "cover": { "case": false, "outline": "#FF8A3D" },
  "text": { "host": false, "clock": { "x": 1180, "y": 40 } },
  "buttons": { "pills": [ { "action": "play", "label": "Start" }, { "action": "shelf", "label": "Style" } ] }
}
```

`layout.js`: see the first example in [Style layout.js](Style-layout-js.md#a-minimal-layout).

## The built-in styles

| id | what it is | layout |
|---|---|---|
| `showroom` | a row of cases, each turned towards the one in the middle (the default) | native in software |
| `coverflow` | side covers turned away and closed up | native in software |
| `shelf` | upright cases, the outer ones turned a little | native in software |
| `carousel` | flat, shrinking with distance | native in software |
| `arc` | flat, rising towards the sides | native in software |
| `stack` | a fanned hand of cards | native in software |
| `spotlight` | one large case, the rest small along the floor | native in software |
| `bookshelf` | a row of spines; the selected game lifted out and turned | native in software |
| `pile` | cases lying in a pile; the selected one stood up beside it | native in software |
| `channels` | wide framed "channels", four by three on pages, page arrows at the sides; a curved bar below with the clock and date, two big round buttons (Settings, Receive) and small ones. Inspired by a well-known home console's menu of 2006 | arranged, folders |
| `waves` | a vertical list over a waving ribbon of light | vertical |
| `tiles` | square tiles in a row over the selected game's picture | line |
| `glass` | tiles in frames of real glass (see [Glass](#glass)), five by three, over soft colour and slow light; a glass top bar with the selected game's name, the time and the battery, and a glass dock of 8 round buttons below. Inspired by a well-known console's menu of 2012 | arranged, folders |
| `pastel` | tiles in white frames over pastel light, the time, battery and title on frosted glass, the buttons down both sides | arranged, folders |
| `home` | a row of square tiles, round buttons under them, time and battery at the top | line |
| `list` | one game a line: icon, name, publisher and version | vertical |
| `grid` | the covers in rows, six across | grid, folders |
| `cards` | cards three across: icon, name and facts | grid, folders |
| `details` | wide rows with facts on the right | vertical |
| `showcase` | the selected game large with its facts, a strip of icons below | line |
| `cartridges` | 8-bit cartridges (a box model) in a grid, pixel font, blinking text | grid |
| `pixel-list` | a pixel-font list in white on blue, with scanlines | vertical |
| `super` | wide 16-bit cartridges (a box model) over a moving checkerboard | line |
| `boxes` | near-square boxes five across, scrolling down with no pages: in each, the picture, then the name, publisher, version and kind | grid, folders |
| `front` | dark and cinematic: the selected game's picture behind its big title, a row of small tiles at the top, Games and Media tabs, Play and Options buttons. Inspired by a well-known console's home of 2020 | line, media |
| `homebrew` | the homebrew view's own, and only its: `/switch/` as the homebrew menu shows it, its folders and programs as square icons in a grid, the selected one's name, author, version and path under them. In the manner of the homebrew menu | grid, folders, homebrew view only |

The sources are in the repository under `menu/styles/<id>/`, and any of them can be copied to the card with **X**.

## Limits

| what | limit |
|---|---|
| `style.json`, `layout.js`, an OBJ file | read up to about 1 MB |
| any picture file | 48 MB |
| background pictures (`image`, `selected`) | reduced by a whole factor until the longer side is at most 1920 px (a 2000 px picture becomes 1000 px) |
| animated GIFs | longer side at most 1280 px, first 240 frames |
| panel and button pictures | longer side at most 512 px |
| cursor picture | longer side at most 256 px |
| picture formats | PNG, JPEG, GIF |
| background layers / panels / texts / placed buttons / row buttons / pills | 32 / 32 / 16 / 16 / 10 / 12 |
| particles, bubbles, shapes (`count`) | 400 per layer |
| models / boxes per model / OBJ faces | 32 / 200 / 20000 |
| `layout(ctx)` | 40 ms per frame (3 slow frames in a row forgiven), 400 items, 12 label fields an item, 32 MB of JavaScript memory |
| `layout.js` loading | 500 ms |
| sounds | WAV (PCM 16/8-bit or IMA ADPCM), mono or stereo, 8000..192000 Hz; an effect at most 10 s; music streamed, any length |

Decoded pictures take 4 bytes per pixel in memory (a 1920 × 1080 background is about 8 MB, and every GIF frame counts),
so prefer a few modest pictures.
