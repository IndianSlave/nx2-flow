// Boxes (nx2-flow's own style): A grid of near-square boxes, five across, going down without pages: in each, the game's picture and under it its name, maker, version and what it is.

// (shadow plates: [pad, drop, colour, on the GPU only]; outermost first)
var SHADOW = [[9, 9, '$shadow/05', true], [5, 5, '$shadow/08', true], [1.5, 2, '$shadow/12', false]];
var SHADOW_LIFTED = [[16, 18, '$shadow/05', false], [11, 13, '$shadow/07', false], [6, 8, '$shadow/0A', false], [2, 4, '$shadow/12', false]];

function hex2(n) { n = Math.max(0, Math.min(255, Math.round(n))); return (n < 16 ? '0' : '') + n.toString(16); }

// The row a grid shows first: the selected game's row kept in sight, the rows moving smoothly as it changes.
function firstRow(ctx, rows) {
  var lastRow = Math.floor((ctx.count - 1) / ctx.columns);
  var row = ctx.position / ctx.columns;
  return Math.max(0, Math.min(row - Math.floor(rows / 2), Math.max(0, lastRow - rows + 1)));
}

// Boxes: five across, two rows in sight, going down without pages; each box a white card ($panel) on a soft shadow
// ($shadow), its picture at the top and its facts under it. The chosen box is lifted, its shadow deeper, ringed in the accent.
function layout(ctx) {
  var cols = ctx.columns, rows = 2, out = [];
  var accent = (ctx.colors && ctx.colors.accent) || '#3D7BFA';
  var bw = 212, bh = 250, gx = 24, gy = 24, pic = 128, top = 82, inset = 16;
  var x0 = (ctx.screenWidth - (cols * bw + (cols - 1) * gx)) / 2 + bw / 2;
  var first = firstRow(ctx, rows);
  var ring = accent + hex2(235 + 20 * Math.sin(ctx.time * 3));
  var a = bw / bh;
  for (var i = 0; i < ctx.count; i++) {
    var row = Math.floor(i / cols), col = i % cols;
    var x = x0 + col * (bw + gx), y = top + bh / 2 + (row - first) * (bh + gy);
    if (y < -bh / 2 || y - bh / 2 > 600) continue;
    var sel = i === ctx.selected;
    // (a soft shadow: a few plates, each wider, lower and fainter than the one before)
    var layers = sel ? SHADOW_LIFTED : SHADOW;
    if (sel) {
      y -= 6;
    }
    for (var k = 0; k < layers.length; k++) {
      var L = layers[k];
      if (L[3] && !ctx.gpu) continue;
      out.push({ empty: true, place: i, x: x, y: y + L[1], h: bh, aspect: a, z: sel ? 4 + k : 0,
                 plate: { pad: L[0], radius: 18 + L[0], top: L[2], bottom: L[2] } });
    }
    if (sel) {
      out.push({ empty: true, place: i, x: x, y: y, h: bh, aspect: a, z: 8, plate: { pad: 3.5, radius: 21.5, top: ring, bottom: ring } });
    }
    out.push({ empty: true, place: i, x: x, y: y, h: bh, aspect: a, z: sel ? 10 : 1,
               plate: { pad: 0.5, radius: 18, top: '$panel', bottom: '$panel' },
               label: { dx: 0, dy: -bh / 2 + inset + pic + 27, size: 16, align: 'center', width: bw - 28,
                        fields: ['publisher', 'version', 'kind'], lineSize: 13, alpha: sel ? 1 : 0.92 } });
    out.push({ place: i, x: x, y: y - bh / 2 + inset + pic / 2, h: pic, aspect: 1, depth: 0, plain: true, radius: 0.14,
               art: 'icon', crop: true, reflect: false, z: sel ? 11 : 2 });
  }
  return out;
}
