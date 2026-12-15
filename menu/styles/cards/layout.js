// Cards (nx2-flow's own style): A grid of cards, three across: each game's icon, its name, maker, version, what it is and its saved data.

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

// (the palette's colours as the cards use them, made again only when the user's colours change)
var tone = null, toneKey = '';
function tones(ctx) {
  var C = ctx.colors || {};
  var panel = (ctx.colors && ctx.colors.panel) || '#1A1638', accent = C.accent || '#8FE3FF';
  var key = panel + accent;
  if (key !== toneKey) {
    toneKey = key;
    tone = { top: panel + '70', bottom: panel + '9A', selTop: mix(panel, '#FFFFFF', 0.2, '78'), selBottom: mix(panel, '#FFFFFF', 0.1, '98'),
             accent: accent, halo: accent + '30', halo2: accent + '14' };
  }
  return tone;
}

// The row a grid shows first: the selected game's row kept in sight, the rows moving smoothly as it changes.
function firstRow(ctx, rows) {
  var lastRow = Math.floor((ctx.count - 1) / ctx.columns);
  var row = ctx.position / ctx.columns;
  return Math.max(0, Math.min(row - Math.floor(rows / 2), Math.max(0, lastRow - rows + 1)));
}

// Cards: three across, three rows in sight; a card of glass a game: its icon on the left, its facts beside it. The chosen
// card is clearer glass, lifted a little in a halo of the accent, with a thin ring.
function layout(ctx) {
  var cols = ctx.columns, rows = 3, out = [], T = tones(ctx);
  var cw = 368, chh = 148, gx = 24, gy = 22, icon = 108, top = 88, inset = (chh - icon) / 2;
  var x0 = (ctx.screenWidth - (cols * cw + (cols - 1) * gx)) / 2 + cw / 2;
  var first = firstRow(ctx, rows);
  var ring = T.accent + hex2(215 + 40 * Math.sin(ctx.time * 3));
  for (var i = 0; i < ctx.count; i++) {
    var row = Math.floor(i / cols), col = i % cols;
    var x = x0 + col * (cw + gx), y = top + chh / 2 + (row - first) * (chh + gy);
    if (y < -chh || y > 600) continue;
    var sel = i === ctx.selected;
    if (sel) {
      y -= 3;
      out.push({ empty: true, place: i, x: x, y: y, h: chh, aspect: cw / chh, z: 7, plate: { pad: 18, radius: 36, top: T.halo2, bottom: T.halo2 } });
      out.push({ empty: true, place: i, x: x, y: y, h: chh, aspect: cw / chh, z: 8, plate: { pad: 9, radius: 27, top: T.halo, bottom: T.halo } });
      out.push({ empty: true, place: i, x: x, y: y, h: chh, aspect: cw / chh, z: 9, plate: { pad: 3, radius: 21, top: ring, bottom: ring } });
    }
    out.push({ empty: true, place: i, x: x, y: y, h: chh, aspect: cw / chh, z: sel ? 10 : 0,
               plate: { pad: 0.5, radius: 18, glass: true, top: sel ? T.selTop : T.top, bottom: sel ? T.selBottom : T.bottom },
               label: { dx: -cw / 2 + inset + icon + 18, dy: -chh / 2 + 40, size: 20, align: 'left', width: cw - inset - icon - 36,
                        fields: ['publisher', 'version', 'kind', 'slot'], lineSize: 14, alpha: sel ? 1 : 0.9 } });
    out.push({ place: i, x: x - cw / 2 + inset + icon / 2, y: y, h: icon, aspect: 1, depth: 0, plain: true, radius: 0.15,
               art: 'icon', reflect: false, z: sel ? 11 : 1 });
  }
  return out;
}
