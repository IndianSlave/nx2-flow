// Showcase (nx2-flow's own style): The chosen game large on the left, everything known of it on the right, the rest in a strip below.

function hex2(n) { n = Math.max(0, Math.min(255, Math.round(n))); return (n < 16 ? '0' : '') + n.toString(16); }

// Showcase: the chosen game as a case, turning a little over its shadow, its facts on the glass pane beside it (style.json's
// panels); a strip of every game's icon in the glass dock below, the chosen one raised and ringed.
function layout(ctx) {
  var out = [], sel = ctx.selected;
  // (the ring takes the palette's accent; with ctx.colors.panel unused, the user's panel colour is kept off it)
  var accent = (ctx.colors && ctx.colors.accent) || '#FF8C7A';
  if (sel >= 0 && sel < ctx.count) {
    var H = 350, cx = 300, cy = 290;
    out.push({ empty: true, place: sel, x: cx, y: cy + H / 2 + 10, h: 8, aspect: (H * 0.615 * 0.92) / 8, z: 1,
               plate: { padX: 10, padY: 5, radius: 9, top: '#00000090', bottom: '#00000000' } });
    out.push({ place: sel, x: cx, y: cy, h: H, yaw: 0.2 * Math.sin(ctx.time * 0.6), z: 10, reflect: false });
    out.push({ empty: true, place: sel, x: 584, y: 184, h: 1, aspect: 1, z: 11,
               label: { dx: 0, dy: 0, size: 34, align: 'left', width: 596,
                        fields: ['publisher', 'version', 'size', 'id', 'slot', 'start', 'error'], lineSize: 18 } });
  }
  var strip = 60, gap = 14, y = 560, shown = 15;
  var n = Math.min(shown, ctx.count);
  var x0 = 64 + (1152 - (n * (strip + gap) - gap)) / 2 + strip / 2;
  var first = Math.max(0, Math.min(ctx.position - Math.floor(shown / 2), ctx.count - shown));
  var ring = accent + hex2(215 + 40 * Math.sin(ctx.time * 3));
  for (var i = 0; i < ctx.count; i++) {
    var x = x0 + (i - first) * (strip + gap);
    if (x < 64 + strip / 2 - 1 || x > 1216 - strip / 2 + 1) continue;
    var on = i === sel;
    var h = on ? strip * 1.12 : strip, iy = y - (on ? 4 : 0);
    if (on) {
      out.push({ empty: true, place: i, x: x, y: iy, h: h, aspect: 1, z: 20, plate: { pad: 3, radius: h * 0.2 + 3, top: ring, bottom: ring } });
    }
    out.push({ place: i, x: x, y: iy, h: h, aspect: 1, depth: 0, plain: true, radius: 0.2,
               art: 'icon', reflect: false, shade: on ? 0 : 0.3, z: on ? 22 : 21 });
  }
  return out;
}
