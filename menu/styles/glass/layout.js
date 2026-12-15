// Glass (nx2-flow's own style): Five by three tiles, each in a frame of real glass over soft pastel light, a white glass bar at the top and a glass dock of round buttons below: in the manner of a well-known console's menu of 2012.

// An arranged style's places (style.json's "arrange"): pages side by side, each a grid; a place's middle on the screen.
function placeOf(ctx, i, cellW, cellH, top) {
  var cols = ctx.pageColumns, pp = cols * ctx.pageRows;
  var page = Math.floor(i / pp), k = i % pp, r = Math.floor(k / cols), c = k % cols;
  var x = (ctx.screenWidth - cols * cellW) / 2 + cellW / 2 + c * cellW + (page - ctx.page) * ctx.screenWidth;
  return { x: x, y: top + cellH / 2 + r * cellH, page: page };
}
// A dot for each page under the grid, the page shown in the accent.
function pageDots(ctx, out, y, color, colorOn) {
  var pp = ctx.pageColumns * ctx.pageRows, pages = Math.ceil(ctx.slots.length / pp), cur = Math.round(ctx.page);
  for (var p = 0; p < pages; p++) {
    var c = p === cur ? colorOn : color;
    out.push({ empty: true, place: -1, x: ctx.screenWidth / 2 + (p - (pages - 1) / 2) * 22, y: y, h: 8, aspect: 1,
               plate: { pad: 2, radius: 6, top: c, bottom: c }, z: 50 });
  }
}

// Glass: pages of five by three tiles. Each is the game's picture in a frame of glass (the soft light behind it seen blurred
// through it); an empty place is a bare pane. The grid is as wide as the dock under it. Hold A on a game to move it to
// another place (another page too: past the edge).
function layout(ctx) {
  var out = [];
  if (!ctx.slots) return out;
  var cell = 172, th = 128, top = 72;
  var pane = { pad: 10, radius: 27, top: '$panel/66', bottom: '$panel/30', glass: true };
  var bare = { pad: 10, radius: 27, top: '$panel/40', bottom: '$panel/18', glass: true };
  for (var i = 0; i < ctx.slots.length; i++) {
    var p = placeOf(ctx, i, cell, cell, top);
    if (p.x < -cell || p.x > ctx.screenWidth + cell) continue;
    var g = ctx.slots[i], sel = i === ctx.selectedSlot;
    if (g < 0) {
      out.push({ empty: true, place: -1, slot: i, x: p.x, y: p.y, h: th, aspect: 1, plate: bare, outline: sel && ctx.carrying < 0, z: 0 });
      continue;
    }
    var grow = sel && ctx.carrying < 0 ? 1.07 : 1;
    // (a soft shadow: two faint plates, a little lower)
    out.push({ empty: true, place: -1, x: p.x, y: p.y + 4, h: th * grow, aspect: 1,
               plate: { pad: 11, radius: 28, top: '#2A3A5000', bottom: '#2A3A5012' }, z: sel ? 9 : -1 });
    out.push({ empty: true, place: -1, x: p.x, y: p.y + 8, h: th * grow, aspect: 1,
               plate: { pad: 14, radius: 31, top: '#2A3A5000', bottom: '#2A3A500A' }, z: sel ? 9 : -1 });
    out.push({ place: g, slot: i, x: p.x, y: p.y, h: th * grow, aspect: 1, depth: 0.02, plain: true, radius: 0.13, crop: true,
               art: 'icon', reflect: false, gloss: 0.3, outline: sel && ctx.carrying < 0, plate: pane, z: sel ? 10 : 0 });
  }
  if (ctx.carrying >= 0) {
    var q = placeOf(ctx, ctx.selectedSlot, cell, cell, top);
    out.push({ place: ctx.carrying, x: q.x, y: q.y - 12 + 4 * Math.sin(ctx.time * 5), h: th * 1.12, aspect: 1, depth: 0.02,
               plain: true, radius: 0.13, crop: true, art: 'icon', reflect: false, gloss: 0.3, outline: true, plate: pane, z: 100 });
  }
  pageDots(ctx, out, 600, '$textDim/60', '$accent');
  return out;
}
