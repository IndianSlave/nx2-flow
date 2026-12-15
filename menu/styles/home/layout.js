// Home (nx2-flow's own style): One row of large square tiles on flat charcoal, a bright ring round the chosen one (a little apart from it) and its name over it, round buttons under them, the user at the top left and the time and the battery at the top right: in the manner of a well-known hybrid console's home screen of 2017.

// Home: one row of square tiles from the left; the chosen one moves along the first four, then the row moves on under it.
// The ring is an empty item behind the chosen tile, sliding with the selection: its plate is the background's colour (the
// gap), the ring is drawn round that. Its face is small so that the ring stays thin.
function layout(ctx) {
  var out = [], tile = 256, gap = 12, step = tile + gap, left = 112, y = 266, shown = 4, apart = 3;
  var scroll = Math.max(0, Math.min(ctx.position - (shown - 1), ctx.count - shown));
  if (ctx.count > 0) {
    var rx = left + tile / 2 + (ctx.position - scroll) * step, face = 96, pad = (tile - face) / 2 + apart;
    for (var k = 0; k < 1; k++) {
      out.push({ empty: true, place: -1, x: rx, y: y, h: face, aspect: 1, outline: true,
                 plate: { pad: pad, radius: 3, top: '$background', bottom: '$background' }, z: -1 });
    }
  }
  for (var i = 0; i < ctx.count; i++) {
    var x = left + tile / 2 + (i - scroll) * step;
    if (x < -tile || x > ctx.screenWidth + tile) continue;
    var sel = i === ctx.selected;
    out.push({ place: i, x: x, y: y, h: tile, aspect: 1, depth: 0, plain: true, radius: 0.0, art: 'icon', crop: true, reflect: false,
               z: sel ? 2 : 0,
               label: sel ? { dx: -tile / 2, dy: -tile / 2 - 18, size: 22, align: 'left', accent: true, width: tile * 2 } : undefined });
  }
  return out;
}
