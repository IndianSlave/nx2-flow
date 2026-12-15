// Pastel (nx2-flow's own style): Light tiles in soft white frames on pages over pastel light, soft shapes drifting behind, the buttons down both sides and the time, battery and title on frosted glass: a style that places its own buttons and boxes (style.json's panels and buttons.items).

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

// Pastel: pages of five by three tiles in soft white frames, each with a faint shadow; empty places stay as frosted frames;
// dots for the pages. Hold A on a game to move it (another page too: past the edge).
function layout(ctx) {
  var out = [];
  if (!ctx.slots) return out;
  var cell = 168, th = 132, top = 98;
  var frame = { pad: 8, radius: 29, top: '$panel', bottom: '$panel/E8' };
  for (var i = 0; i < ctx.slots.length; i++) {
    var p = placeOf(ctx, i, cell, cell, top);
    if (p.x < -cell || p.x > ctx.screenWidth + cell) continue;
    var g = ctx.slots[i], sel = i === ctx.selectedSlot;
    if (g < 0) {
      out.push({ empty: true, place: -1, slot: i, x: p.x, y: p.y, h: th, aspect: 1,
                 plate: { pad: 8, radius: 29, top: '$panel/5C', bottom: '$panel/30', glass: true }, outline: sel && ctx.carrying < 0, z: 0 });
      continue;
    }
    var grow = sel && ctx.carrying < 0 ? 1.06 : 1;
    // (a soft shadow: two faint plates, a little lower)
    out.push({ empty: true, place: -1, x: p.x, y: p.y + 4, h: th * grow, aspect: 1,
               plate: { pad: 9, radius: 30, top: '#4A4F8A00', bottom: '#4A4F8A16' }, z: sel ? 9 : -1 });
    out.push({ empty: true, place: -1, x: p.x, y: p.y + 8, h: th * grow, aspect: 1,
               plate: { pad: 12, radius: 33, top: '#4A4F8A00', bottom: '#4A4F8A0C' }, z: sel ? 9 : -1 });
    out.push({ place: g, slot: i, x: p.x, y: p.y, h: th * grow, aspect: 1, depth: 0, plain: true, radius: 0.16, art: 'icon', reflect: false,
               outline: sel && ctx.carrying < 0, plate: frame, z: sel ? 10 : 0 });
  }
  if (ctx.carrying >= 0) {
    var q = placeOf(ctx, ctx.selectedSlot, cell, cell, top);
    out.push({ place: ctx.carrying, x: q.x, y: q.y - 10 + 4 * Math.sin(ctx.time * 5), h: th * 1.1, aspect: 1, depth: 0,
               plain: true, radius: 0.16, art: 'icon', reflect: false, outline: true, plate: frame, z: 100 });
  }
  pageDots(ctx, out, 694, '$textDim/50', '$accent');
  return out;
}
