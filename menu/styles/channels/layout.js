// Channels (nx2-flow's own style): Four by three channels in thin light frames on white pinstripes, a curved bar with the clock and two round buttons: in the manner of a well-known home console's menu of 2006.

// An arranged style's places (style.json's "arrange"): pages side by side, each a grid; a place's middle on the screen.
function placeOf(ctx, i, cellW, cellH, top) {
  var cols = ctx.pageColumns, pp = cols * ctx.pageRows;
  var page = Math.floor(i / pp), k = i % pp, r = Math.floor(k / cols), c = k % cols;
  var x = (ctx.screenWidth - cols * cellW) / 2 + cellW / 2 + c * cellW + (page - ctx.page) * ctx.screenWidth;
  return { x: x, y: top + cellH / 2 + r * cellH, page: page };
}

// A soft shadow under a channel: two faint plates, a little lower than it.
function shadow(out, x, y, h, aspect, z) {
  out.push({ empty: true, place: -1, x: x, y: y + 3, h: h, aspect: aspect, plate: { pad: 6, radius: 24, top: '#00000010', bottom: '#00000016' }, z: z });
  out.push({ empty: true, place: -1, x: x, y: y + 6, h: h, aspect: aspect, plate: { pad: 9, radius: 27, top: '#00000006', bottom: '#0000000C' }, z: z });
}

// Channels: pages of four by three channels. Each is a wide channel in a thin light frame with the game's picture filling it
// (its middle, "crop"); an empty place is a pale bare channel. Hold A on a game to move it to another place (another page
// too: past the edge).
function layout(ctx) {
  var out = [];
  if (!ctx.slots) return out;
  var cellW = 272, cellH = 156, th = 132, top = 32, wide = 1.85;
  var frame = { pad: 4, radius: 21, top: '$textDim/5A', bottom: '$textDim/7C' };
  for (var i = 0; i < ctx.slots.length; i++) {
    var p = placeOf(ctx, i, cellW, cellH, top);
    if (p.x < -cellW || p.x > ctx.screenWidth + cellW) continue;
    var g = ctx.slots[i], sel = i === ctx.selectedSlot;
    if (g < 0) {
      out.push({ empty: true, place: -1, slot: i, x: p.x, y: p.y, h: th, aspect: wide,
                 plate: { pad: 4, radius: 21, top: '$textDim/2A', bottom: '$textDim/38' }, outline: sel && ctx.carrying < 0, z: 0 });
      continue;
    }
    var grow = sel && ctx.carrying < 0 ? 1.05 : 1;
    shadow(out, p.x, p.y, th * grow, wide, sel ? 9 : -1);
    out.push({ place: g, slot: i, x: p.x, y: p.y, h: th * grow, aspect: wide, depth: 0.01, plain: true, radius: 0.13, art: 'icon',
               crop: true, reflect: false, gloss: 0.14, outline: sel && ctx.carrying < 0, plate: frame, z: sel ? 10 : 0 });
  }
  if (ctx.carrying >= 0) {
    // the channel being moved, held above the place it would go to
    var q = placeOf(ctx, ctx.selectedSlot, cellW, cellH, top);
    var qy = q.y - 12 + 4 * Math.sin(ctx.time * 5);
    shadow(out, q.x, qy + 8, th * 1.1, wide, 99);
    out.push({ place: ctx.carrying, x: q.x, y: qy, h: th * 1.1, aspect: wide, depth: 0.01,
               plain: true, radius: 0.13, art: 'icon', crop: true, reflect: false, gloss: 0.14, outline: true, plate: frame, z: 100 });
  }
  return out;
}
