// Cartridges (nx2-flow's own style): Grey cartridges on black, a blinking PUSH START and big pixels: the home menu an 8-bit console of 1985 might have had.

// The row a grid shows first: the selected game's row kept in sight, the rows moving smoothly as it changes.
function firstRow(ctx, rows) {
  var lastRow = Math.floor((ctx.count - 1) / ctx.columns);
  var row = ctx.position / ctx.columns;
  return Math.max(0, Math.min(row - Math.floor(rows / 2), Math.max(0, lastRow - rows + 1)));
}

// Cartridges: five across, three rows; each game a grey cartridge (the style's own model, "cart8" in style.json) with its
// picture on the label, on a grid of 3-pixel steps; the chosen one hops in steps, the others a little dimmer.
function layout(ctx) {
  var cols = ctx.columns, rows = 3, out = [];
  var cw = 204, ch = 150, tall = 126, top = 102;
  var x0 = (ctx.screenWidth - cols * cw) / 2 + cw / 2;
  var first = firstRow(ctx, rows);
  for (var i = 0; i < ctx.count; i++) {
    var row = Math.floor(i / cols), col = i % cols;
    var y = top + ch / 2 + (row - first) * ch;
    if (y < top - ch / 2 || y > top + (rows - 0.5) * ch) continue;
    var sel = i === ctx.selected;
    // (the hop in whole steps of 3 pixels, as a sprite would)
    var hop = sel ? 3 * Math.round(Math.abs(Math.sin(ctx.time * 5)) * 2) : 0;
    out.push({ place: i, x: x0 + col * cw, y: Math.round(y / 3) * 3 - hop, h: tall * (sel ? 1.1 : 1), model: 'cart8', aspect: 0.87,
               outline: sel, art: 'icon', reflect: false, shade: sel ? 0 : 0.22,
               yaw: sel ? 0.22 * Math.sin(ctx.time * 1.5) : 0.08, pitch: -0.08, z: sel ? 10 : 0 });
  }
  return out;
}
