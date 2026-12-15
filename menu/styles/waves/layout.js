// Waves (nx2-flow's own style): A list down the screen over a slowly waving ribbon of light: in the manner of a well-known console's menu of 2006.

// Waves: the games in a column, the selected one on a line a third of the way down, larger and brighter, its name and
// maker beside it; the others smaller and dimmer above and below it.
function layout(ctx) {
  var out = [], x = 300, ySel = 246, small = 76, big = 132, step = 94, room = 26;
  for (var i = 0; i < ctx.count; i++) {
    var d = i - ctx.position, ad = Math.abs(d);
    if (d < -3 || d > 5) continue;
    var t = Math.min(ad, 1);
    var h = big + (small - big) * t;
    // (room round the selected one, which is larger: a little more above it, as under a bar of categories)
    var y = ySel + d * step + (d < 0 ? -1.25 : 1) * ((big - small) / 2 + room) * t;
    if (y < -60 || y > 600) continue;
    var sel = ad < 0.5;
    var fade = Math.max(0, 1 - Math.max(0, ad - 1) * 0.22);
    out.push({ place: i, x: x, y: y, h: h, aspect: 1, depth: 0, plain: true, radius: 0.05, art: 'icon', reflect: false,
               shade: Math.min(0.5, 0.16 + 0.08 * ad) * t,
               plate: sel ? { pad: 9, radius: 14, top: '$accent/2A', bottom: '$accent/0A' } : undefined,
               label: { dx: h / 2 + 30, dy: sel ? -4 : 7, size: sel ? 28 : 19, align: 'left', fields: sel ? ['line'] : undefined, lineSize: 17,
                        alpha: sel ? 1 : 0.62 * fade, width: 620 },
               z: -ad });
  }
  return out;
}
