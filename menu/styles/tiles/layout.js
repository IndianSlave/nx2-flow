// Tiles (nx2-flow's own style): A row of square tiles over the selected game's own picture: in the manner of a well-known console's menu of 2013.

// Tiles: a row under a line of small icons, its tops even; the selected tile larger and first in line, its name and maker
// under it; the one before it dimmed at the left edge.
function layout(ctx) {
  var out = [], small = 148, big = 224, gap = 18, left = 128, top = 168;
  var x0 = left + big / 2, near = big / 2 + gap + small / 2, step = small + gap;
  for (var i = 0; i < ctx.count; i++) {
    var d = i - ctx.position, ad = Math.abs(d);
    if (d < -1.8 || d > 7.5) continue;
    var t = Math.min(ad, 1);
    var h = big + (small - big) * t;
    var x = x0 + (d < 0 ? -1 : 1) * (near * t + Math.max(0, ad - 1) * step);
    var sel = ad < 0.5;
    out.push({ place: i, x: x, y: top + h / 2, h: h, aspect: 1, depth: 0, plain: true, radius: 0.025, art: 'icon',
               reflect: false, outline: sel, shade: d < -0.5 ? 0.55 : 0,
               label: sel ? { dx: -h / 2, dy: h / 2 + 44, size: 30, align: 'left', sub: true, fields: ['kind'], lineSize: 16, width: 760 } : undefined,
               z: -ad });
  }
  return out;
}
