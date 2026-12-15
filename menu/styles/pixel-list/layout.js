// Pixel List (nx2-flow's own style): A list in big white letters on blue, as a game's own menu of 1987 was: the home menu an 8-bit console might have had.

// Pixel List: a line a game, seven lines in sight inside the frame; the chosen one on a bar of the panel's colour, its name
// in the accent's colour, a blinking block before it.
function layout(ctx) {
  var out = [], x = 165, h = 48, step = 66, top = 174, rows = 7;
  var first = Math.max(0, Math.min(ctx.position - 3, ctx.count - rows));
  var on = (ctx.time * 1.6) % 1 < 0.65; // (the cursor blinks)
  for (var i = 0; i < ctx.count; i++) {
    var y = top + (i - first) * step;
    if (y < top - step * 0.5 || y > top + (rows - 0.5) * step) continue;
    y = Math.round(y / 3) * 3; // (on the pixel grid of the font)
    var sel = i === ctx.selected;
    if (sel) {
      // (the bar, and the cursor's block)
      out.push({ empty: true, place: i, x: 640, y: y, h: 55, aspect: 1108 / 55, radius: 0,
                 plate: { pad: 1, top: '$panel', bottom: '$panel' }, z: -2 });
      if (on) {
        out.push({ empty: true, place: i, x: 111, y: y, h: 13, aspect: 1, radius: 0,
                   plate: { pad: 1, top: '$accent', bottom: '$accent' }, z: -1 });
      }
    }
    out.push({ place: i, x: x, y: y, h: h, aspect: 1, depth: 0, plain: true, radius: 0, art: 'icon', reflect: false,
               z: sel ? 1 : 0,
               label: { dx: h / 2 + 27, dy: 12, size: 27, align: 'left', accent: sel, width: 900 } });
  }
  return out;
}
