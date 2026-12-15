// Front (nx2-flow's own style): A row of small rounded tiles at the top, the chosen one larger with its name beside it; its own picture fills the screen under a dark veil, its big title at the left with a wide Play button: in the manner of a well-known console's home screen of 2020.

// Front: the chosen game always at the left of the row, large, its name beside it; the rest small after it; the ones before it
// gone to the left. (Its picture, its title, its buttons: style.json.)
function layout(ctx) {
  var out = [];
  var left = 72, top = 92, big = 124, small = 88, gap = 14, step = small + 10;
  for (var i = 0; i < ctx.count; i++) {
    var d = i - ctx.position;
    if (d < -1.2) continue;
    var t = Math.max(0, Math.min(1, Math.abs(d)));      // (0 the chosen one, 1 a small one)
    var size = big + (small - big) * t;
    var x;
    if (d <= 0) x = left + big / 2 + d * (big + gap + 80);    // (going off to the left, out of sight)
    else if (d < 1) x = left + big / 2 + d * (big / 2 + gap + small / 2);
    else x = left + big + gap + small / 2 + (d - 1) * step;
    if (x > ctx.screenWidth + small) continue;
    var sel = i === ctx.selected;
    if (sel && t < 0.3) {
      // (its ring, a little apart from it: an empty item behind it, its plate dark (the gap), the ring round that; its face
      // small so that the ring stays thin)
      var face = 40, pad = (size - face) / 2 + 3;
      for (var k = 0; k < 1; k++) {
        out.push({ empty: true, place: -1, x: x, y: top + size / 2, h: face, aspect: 1, outline: true,
                   plate: { pad: pad, radius: size * 0.12 + 3, top: '$background/E0', bottom: '$background/E0' }, z: 9 });
      }
    }
    var item = { place: i, x: x, y: top + size / 2, h: size, aspect: 1, depth: 0, plain: true, radius: 0.12, art: 'icon',
                 crop: true, reflect: false, shade: d < 0 ? Math.min(0.85, -d) : 0.08 * t, z: sel ? 10 : 0 };
    if (sel && t < 0.5) {
      // (its name beside it, under the small ones)
      item.label = { dx: big / 2 + gap + 2, dy: big / 2 - 8, size: 18, align: 'left', sub: false, width: 700 };
    }
    out.push(item);
  }
  return out;
}
