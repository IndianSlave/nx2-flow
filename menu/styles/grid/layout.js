// Grid (nx2-flow's own style): The covers in rows, six across.

// A colour between two '#RRGGBB' colours (t from 0 to 1), with an alpha ('80') if given.
function mix(a, b, t, alpha) {
  var x = parseInt(a.slice(1, 7), 16), y = parseInt(b.slice(1, 7), 16), s = '#';
  for (var k = 16; k >= 0; k -= 8) {
    var u = (x >> k) & 255, v = (y >> k) & 255, w = Math.round(u + (v - u) * t);
    s += (w < 16 ? '0' : '') + w.toString(16);
  }
  return s + (alpha || '');
}
function hex2(n) { n = Math.max(0, Math.min(255, Math.round(n))); return (n < 16 ? '0' : '') + n.toString(16); }

// The row a grid shows first: the selected game's row kept in sight, the rows moving smoothly as it changes.
function firstRow(ctx, rows) {
  var lastRow = Math.floor((ctx.count - 1) / ctx.columns);
  var row = ctx.position / ctx.columns;
  return Math.max(0, Math.min(row - Math.floor(rows / 2), Math.max(0, lastRow - rows + 1)));
}

// Grid: six cases across, two rows in sight; each stands on a soft shadow, the chosen one lifted in a warm halo and ringed.
function layout(ctx) {
  var cols = ctx.columns, rows = 2, out = [];
  // (the halo and ring take the palette's accent; with ctx.colors.panel unused, the user's panel colour is kept off them)
  var C = ctx.colors || {};
  var accent = C.accent || '#FFB453', text = C.text || '#F7F3EC', bg = C.background || '#1C1A20', bg2 = C.background2 || '#0C0B0E';
  var ch = 212, cw = ch * 0.615, gx = 50, gy = 34;
  var gridW = cols * cw + (cols - 1) * gx;
  var x0 = (ctx.screenWidth - gridW) / 2 + cw / 2, y0 = 92 + ch / 2;
  var first = firstRow(ctx, rows);
  var ring = accent + hex2(215 + 40 * Math.sin(ctx.time * 3));
  for (var i = 0; i < ctx.count; i++) {
    var row = Math.floor(i / cols), col = i % cols;
    var y = y0 + (row - first) * (ch + gy);
    if (y < -ch || y > 600) continue;
    var sel = i === ctx.selected;
    var x = x0 + col * (cw + gx);
    var h = ch * (sel ? 1.06 : 1), lift = sel ? 8 : 0, cy = y - lift;
    if (col === 0) {
      // (the row's shelf: a lit edge, and the shade under it)
      var sy = y + ch / 2 + 4, sw = gridW + 72, at = mix(bg, bg2, sy / 720);
      out.push({ empty: true, place: -1, x: ctx.screenWidth / 2, y: sy, h: 2, aspect: 1, z: -2,
                 plate: { padX: sw / 2, padY: 0.5, radius: 1.5, top: mix(at, text, 0.2), bottom: mix(at, text, 0.1) } });
      out.push({ empty: true, place: -1, x: ctx.screenWidth / 2, y: sy + 12, h: 20, aspect: 1, z: -3,
                 plate: { padX: sw / 2 - 10, padY: 0.5, radius: 3, top: '#00000060', bottom: '#00000000' } });
    }
    // (its shadow on the shelf under it: wider and softer when lifted)
    out.push({ empty: true, place: i, x: x, y: y + ch / 2 + 7, h: 6, aspect: (cw * (sel ? 0.95 : 0.85)) / 6, z: 0,
               plate: { padX: 6, padY: 3, radius: 6, top: sel ? '#00000070' : '#00000050', bottom: '#00000000' } });
    if (sel) {
      out.push({ empty: true, place: i, x: x, y: cy, h: h, aspect: 0.615, z: 7, plate: { pad: 24, radius: 32, top: accent + '18', bottom: accent + '0A' } });
      out.push({ empty: true, place: i, x: x, y: cy, h: h, aspect: 0.615, z: 8, plate: { pad: 12, radius: 20, top: accent + '30', bottom: accent + '18' } });
      out.push({ empty: true, place: i, x: x, y: cy, h: h, aspect: 0.615, z: 9, plate: { pad: 5, radius: 11, top: ring, bottom: ring } });
    }
    out.push({ place: i, x: x, y: cy, h: h, yaw: sel ? 0.05 * Math.sin(ctx.time * 1.4) : 0, depth: 0.06,
               reflect: false, shade: sel ? 0 : 0.16, z: sel ? 10 : 1 });
  }
  return out;
}
