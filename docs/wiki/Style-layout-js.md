# Style layout.js

A style's `layout.js` says where every game is drawn. It defines one global function, `layout(ctx)`, which the menu calls
**every frame** with the state of the shelf, and which returns an array of items: one per game (or plate, or label)
to draw. Everything else about the look is in `style.json` (see [[Styles]]); 3D models are in [[Style models]].

The script runs in QuickJS-ng (modern JavaScript: `let`, `const`, arrow functions, `Math`, `JSON`, `Date` all work).
There is no DOM, no `console`, no file or network access, and no timers: the function gets numbers and returns objects.

## How it runs

- The file is evaluated once when the style is first drawn (500 ms allowed). It must define a global function named
  `layout`. Top-level variables keep their values between frames until the style is changed or the styles are read
  again (Y on the Styles screen), so you can keep your own state there.
- `layout(ctx)` then runs each frame the shelf is drawn, with a budget of **40 ms**. A call that takes longer is stopped
  (this also stops endless loops). One slow frame is forgiven: the menu draws the previous frame's items again, up to 3
  frames in a row. The 4th stopped call in a row counts as a failure (below).
- The JavaScript memory limit is 32 MB and the stack 256 KB.
- Built-in styles with a `"native"` key are drawn by the menu's own code in software mode, without running their
  `layout.js`. Your own styles always run it (see [Styles](Styles.md#software-and-gpu-drawing)).

### What happens on an error

If loading fails, `layout` is missing, the call throws, the result isn't an array, or the 40 ms budget is exceeded 4
frames in a row (or on the very first frame, when there is no earlier frame to reuse), the menu:

1. appends `<name> (<id>): <error>` to `/nx2-flow/style-log.txt` (with the JavaScript stack, so the line is usually
   given);
2. shows the error at the bottom of the screen;
3. marks the style as unusable ("can't be used" on the Styles screen) and switches to the last style that worked.

Fix the file and press **Y** on Settings > Look > Style to read it again.

Bad values inside items don't cause errors: a field of the wrong type is ignored and its default used. Note that booleans
must be `true` / `false` (`outline: 1` is ignored), and numbers must be numbers (`h: "100"` is ignored).

## ctx: what the layout gets

| field | type | description |
|---|---|---|
| `count` | number | how many items the view has (games, homebrew, folders) |
| `position` | number | the eased place of the selected item: fractional while the shelf moves. On an endless shelf it keeps counting past `count` (and below 0) as you go round |
| `selected` | number | the selected item's place, a whole number to compare with `place`. On an endless shelf it is in the same range as `position`, so it can be outside `0..count-1`. In an arranged style: the game in the selected place, or -1 for an empty place |
| `loop` | bool | the shelf is endless: places outside `0..count-1` are valid and wrap round |
| `time` | number | seconds since the menu started: use it for animation |
| `flip` | number | 0..1: how far the selected case is turned round (X). The menu already turns the selected item; this is for extra effects |
| `x`, `y`, `width`, `height` | number | the shelf's area on screen (currently 0, 58, 1280, 498) |
| `centerX` | number | the middle of that area (640) |
| `caseHeight` | number | the menu's height for a case in the middle (about 289) |
| `floor` | number | the y of the floor line games stand on and are reflected in (about 436) |
| `columns` | number | `navigation.columns` of style.json (1 when not set) |
| `screenWidth`, `screenHeight` | number | 1280, 720 |
| `gpu` | bool | the GPU is drawing. In software keep fewer items (the built-ins draw 5 each side instead of 10) |
| `colors` | object | the style's palette as it stands with the user's colours: `ctx.colors.accent`, `ctx.colors.panel`, its own names... as `"#RRGGBB"` (or `"#RRGGBBAA"`) strings |

Colours the layout returns (a plate's `top` and `bottom`) can also be `"$name"` or `"$name/AA"` of the style's palette, as in
style.json: they follow the user's colours without reading `ctx.colors`.

### Arranged styles

With `"arrange"` in style.json, these are added:

| field | type | description |
|---|---|---|
| `slots` | array of numbers | every place on every page, in order: the game's place (0..count-1) in it, or -1 when empty. Page `p` holds `slots[p * pageColumns * pageRows ...]` |
| `selectedSlot` | number | the index in `slots` of the selected place |
| `carrying` | number | the game being moved (held A), or -1. While it is carried its own place reads -1 |
| `page` | number | the page shown, eased (fractional while turning) |
| `pageColumns`, `pageRows` | number | `arrange.columns` and `arrange.rows` |

Without `"arrange"`, `ctx.slots` is undefined.

## Items: what the layout returns

An array (at most 400 items) of objects. Items are drawn from the lowest `z` to the highest. An item with `h` of 0 or
less, or with `x` or `y` not a finite number, is dropped. On a shelf that isn't endless, a non-empty item whose `place` is
outside `0..count-1` is dropped.

| field | type | default | description |
|---|---|---|---|
| `place` | number | `0` | which game: its place (rounded). On an endless shelf it wraps round `count` |
| `x`, `y` | number | `0` | the middle of its face on screen |
| `h` | number | `ctx.caseHeight` | its height on screen; the width is `h * aspect` |
| `yaw`, `pitch`, `roll` | number | `0` | turns, in radians, applied in that order. `yaw` turns about the vertical axis |
| `shade` | number | `0` | 0..1: darkened towards black (dark theme) or the horizon colour (light theme) |
| `aspect` | number | `0.615` | width as a share of the height (0.05..40). `1` for square icons; also sizes plates, outlines and the pointer's target |
| `depth` | number | `0.105` | thickness as a share of the height (0..1). `0` for a flat card |
| `plain` | bool | `false` | a plain card: no case rim, hinge or seams. Always plain when `cover.case` is false |
| `radius` | number | `0.024` | corner roundness, as a share of the height (0..0.5) |
| `art` | string | cover | `"icon"`: the face shows the game's icon (and its first letter when it has none) instead of its cover |
| `crop` | bool | `false` | the picture keeps its own shape and fills the face: its middle is shown, the edges that don't fit are cut off (front face only; not for a whole-wrap cover). Without it, the picture is stretched to the face |
| `gloss` | number | `0` | 0..1: a glassy shine over the top half of the face |
| `outline` | bool | `false` | a pulsing ring round it (round its plate when it has one), in `cover.outline`'s colour |
| `reflect` | bool | `true` | its reflection on the floor (when `cover.reflection` is on). Reflections mirror about `ctx.floor` |
| `z` | number | its index | draw order: lower first |
| `plate` | object | none | a rounded panel behind it, below |
| `label` | object | none | the game's name and facts written beside it, below |
| `empty` | bool | `false` | draw only its plate (and outline, label): a card background, an empty place, a page dot |
| `slot` | number | `-1` | in an arranged style, the index in `ctx.slots`: makes the item a target for the pointer |
| `model` | string | none | a model of style.json's `models` instead of a case (see [[Style models]]). An unknown name draws the normal case |

The item whose `place` equals `ctx.selected` (and isn't `empty`) is the selected one: the menu turns it round when the
user flips it, and brings it forward when the user zooms in. Your layout doesn't need to handle either.

### plate

| field | type | default | description |
|---|---|---|---|
| `pad` | number | `6` | how far it reaches out from the face, on every side |
| `padX`, `padY` | number | `pad` | the same, sideways and up/down |
| `radius` | number | auto | corner radius in pixels; 0 or absent: the face's roundness plus the padding |
| `top`, `bottom` | colour | `#FFFFFF60`, `top` | a vertical gradient. Colours as in style.json (`'#RRGGBBAA'`, `[r, g, b, a]`, `'$panel'`) |
| `glass` | bool | `false` | the plate is a pane of glass: what is under it blurred, tinted with `top` to `bottom` (see [Styles](Styles.md#glass)) |

### label

The text is drawn after all the games, so it is always on top. Positions are relative to the item's middle; `dy` is
the first line's baseline.

| field | type | default | description |
|---|---|---|---|
| `dx`, `dy` | number | `0` | where the text starts, from the item's middle |
| `align` | string | `"center"` | `left`, `center` or `right`: which end of each line is at `dx` |
| `size` | number | `18` | the title's size (8..64) |
| `title` | bool | `true` | write the game's name first. `false`: only the fields |
| `accent` | bool | `false` | the name in the accent colour |
| `color`, `dimColor` | colour | the text colours | the name's colour, and the facts' |
| `gap` | number | a quarter of `size` | pixels from the name's line to the first fact's |
| `sub` | bool | `false` | a line under the name: publisher and version, at 3/4 size, dimmer |
| `fields` | array | none | more lines, one per fact (at most 12): `title`, `publisher`, `version`, `size`, `kind`, `id`, `slot`, `start`, `line`, `note`, `error`, `path` (a homebrew program's file or a card folder's path), `star` (`Starred`). Facts a game hasn't got are skipped. `error` is red. A folder's `note` is how many things are in it |
| `lineSize` | number | `15` | the fields' size (8..48) |
| `width` | number | `560` | longer lines are cut with "..." |
| `alpha` | number | `1` | opacity, 0..1 |

What each field shows is the same as the placeholders in [Styles](Styles.md#text) (`kind` is "NUP file", "Homebrew",
"Folder: N things"...).

A label needs a valid `place`. To write facts in a column of their own, add an `empty` item with `h: 1` and a `label`
(as the Details and Showcase built-ins do).

## Pointer and touch

Each drawn item (and each empty item with a `slot`) is a target for the pointer: the rectangle of its face plus its
plate's padding. In grid, vertical and arranged styles, hovering selects; on a line, a click on a side game brings it to
the middle and a click on the middle one starts it. The mouse wheel moves the selection.

## Time and animation

There are no callbacks: animate from `ctx.time` and `ctx.position`.

- `ctx.position` is already eased by the menu, so placing items by `place - ctx.position` gives smooth sliding.
- `Math.sin(ctx.time * speed + place * k)` gives each game its own beat (bobbing, swaying).
- For a one-off effect, keep a top-level variable: for example the time the selection last changed.

```js
var lastSelected = null, changedAt = 0;
function layout(ctx) {
  if (ctx.selected !== lastSelected) { lastSelected = ctx.selected; changedAt = ctx.time; }
  var pop = Math.min(1, (ctx.time - changedAt) / 0.25); // 0 to 1 over a quarter second
  // ... use pop to grow the selected item
}
```

## Helpers

The menu provides no helper functions, but the built-in styles share a few that you can copy.

```js
// The places to draw on a line: the selected one and `reach` each side, with each one's distance.
function places(ctx, reach) {
  var out = [], c = Math.round(ctx.position);
  for (var k = -reach; k <= reach; k++) {
    var place = c + k;
    if (!ctx.loop && (place < 0 || place >= ctx.count)) continue;
    var d = place - ctx.position;
    out.push({ place: place, d: d, ad: Math.abs(d), s: d < 0 ? -1 : 1 });
  }
  return out;
}

// The hover of the games that are not selected, each to its own beat.
function bob(ctx, p, H) {
  var away = Math.min(p.ad, 1);
  return away * H * 0.014 * (1 + Math.sin(ctx.time * 1.7 + p.place * 1.9));
}

// The first row a grid shows: the selected game's row kept in sight, scrolling smoothly.
function firstRow(ctx, rows) {
  var lastRow = Math.floor((ctx.count - 1) / ctx.columns);
  var row = ctx.position / ctx.columns;
  return Math.max(0, Math.min(row - Math.floor(rows / 2), Math.max(0, lastRow - rows + 1)));
}

// Arranged styles: the middle of place i on the screen (pages side by side, sliding with ctx.page).
function placeOf(ctx, i, cellW, cellH, top) {
  var cols = ctx.pageColumns, pp = cols * ctx.pageRows;
  var page = Math.floor(i / pp), k = i % pp, r = Math.floor(k / cols), c = k % cols;
  var x = (ctx.screenWidth - cols * cellW) / 2 + cellW / 2 + c * cellW + (page - ctx.page) * ctx.screenWidth;
  return { x: x, y: top + cellH / 2 + r * cellH, page: page };
}

// Arranged styles: a dot per page, the current one in another colour (empty items with only a plate).
function pageDots(ctx, out, y, color, colorOn) {
  var pp = ctx.pageColumns * ctx.pageRows, pages = Math.ceil(ctx.slots.length / pp), cur = Math.round(ctx.page);
  for (var p = 0; p < pages; p++) {
    var c = p === cur ? colorOn : color;
    out.push({ empty: true, place: -1, x: ctx.screenWidth / 2 + (p - (pages - 1) / 2) * 24, y: y, h: 8, aspect: 1,
               plate: { pad: 3, radius: 7, top: c, bottom: c }, z: 50 });
  }
}

function mix(a, b, t) { return a + (b - a) * t; }
```

## A minimal layout

Cases in a row on the floor, shrinking with distance, the middle one ringed. Works with `"navigation"` left out (a line)
and `"endless": true`.

```js
function layout(ctx) {
  var out = [];
  var H = ctx.caseHeight, W = H * 0.615;
  var reach = ctx.gpu ? 8 : 4;
  var c = Math.round(ctx.position);
  for (var k = -reach; k <= reach; k++) {
    var place = c + k;
    if (!ctx.loop && (place < 0 || place >= ctx.count)) continue;
    var d = place - ctx.position;           // distance from the middle, fractional while moving
    var ad = Math.abs(d);
    var h = H * Math.max(0.5, 1 - 0.15 * ad);
    out.push({
      place: place,
      x: ctx.centerX + d * W * 1.1,
      y: ctx.floor - h / 2,                 // standing on the floor
      h: h,
      yaw: -0.4 * Math.max(-1, Math.min(1, d)),
      shade: Math.min(0.5, 0.12 * ad),
      outline: ad < 0.5,
      z: -ad                                // the middle one drawn last
    });
  }
  return out;
}
```

## A grid with labels

Square icons, four across, two rows in sight, the name under each. In `style.json`:

```json
{
  "name": "Icon Grid",
  "endless": false,
  "navigation": { "type": "grid", "columns": 4 },
  "folders": true,
  "cover": { "reflection": false, "case": false },
  "text": { "title": false, "subtitle": false }
}
```

`layout.js`:

```js
function firstRow(ctx, rows) {
  var lastRow = Math.floor((ctx.count - 1) / ctx.columns);
  var row = ctx.position / ctx.columns;
  return Math.max(0, Math.min(row - Math.floor(rows / 2), Math.max(0, lastRow - rows + 1)));
}

function layout(ctx) {
  var cols = ctx.columns, rows = 2, out = [];
  var tile = 150, gx = 70, gy = 80, top = 110;
  var x0 = (ctx.screenWidth - (cols * tile + (cols - 1) * gx)) / 2 + tile / 2;
  var first = firstRow(ctx, rows);
  for (var i = 0; i < ctx.count; i++) {
    var row = Math.floor(i / cols), col = i % cols;
    var y = top + tile / 2 + (row - first) * (tile + gy);
    if (y < -tile || y > 600) continue;     // off screen: not drawn
    var sel = i === ctx.selected;
    out.push({
      place: i, x: x0 + col * (tile + gx), y: y, h: sel ? tile * 1.08 : tile,
      aspect: 1, depth: 0, plain: true, radius: 0.12, art: 'icon', reflect: false,
      outline: sel, shade: sel ? 0 : 0.2, z: sel ? 10 : 0,
      plate: { pad: 8, radius: 22, top: '#FFFFFF20', bottom: '#FFFFFF08' },
      label: { dy: tile / 2 + 34, size: 17, alpha: sel ? 1 : 0.6, width: tile + gx - 10 }
    });
  }
  return out;
}
```

For arranged pages, see the Channels, Glass and Pastel built-ins (`menu/styles/<id>/layout.js`): they use `placeOf`,
draw empty places as `empty` items with a `slot`, draw the carried game above the selected place, and add `pageDots`.

## Tips

- Skip items that are off screen: fewer items means faster frames, above all in software.
- Give the selected item a higher `z` so its outline and plate are not covered.
- `aspect` must match what you draw: it sizes the outline, the plate and the pointer's target, also for models.
- A loop over every game (`for (i = 0; i < ctx.count; i++)`) is fine for hundreds of games, but skip the drawing work
  for those not in sight.
