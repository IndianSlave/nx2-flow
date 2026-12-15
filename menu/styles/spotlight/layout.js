// Spotlight (nx2-flow's own style): One large case, the rest small along the floor.
// layout(ctx) gives each game drawn: where its middle is, how tall, how it is turned. docs/wiki/Styles.md has the rest.

// What every one of the menu's flows shares: the places to draw, each game's distance from the selected one, and its hover.
function places(ctx, reach) {
  var out = [], c = Math.round(ctx.position);
  for (var k = -reach; k <= reach; k++) {
    var place = c + k;
    if (!ctx.loop && (place < 0 || place >= ctx.count)) continue;
    var d = place - ctx.position;
    out.push({ place: place, d: d, ad: Math.abs(d), s: d < 0 ? -1 : 1 });
  }
  return out;
}
function bob(ctx, p, H) {
  // the games that are not selected hover, each to its own beat
  var away = Math.min(p.ad, 1);
  return away * H * 0.014 * (1 + Math.sin(ctx.time * 1.7 + p.place * 1.9));
}

// On the GPU, the white spot behind the selected game: faint discs one inside another, round the middle of the floor. (The
// background's glows give it in software, where they come out brighter; on the GPU they are only its faint start.)
function halo(out, ctx, x, radius, color, rings) {
  for (var k = 1; k <= rings; k++) {
    var r = radius * k / rings;
    out.push({ empty: true, place: -1, x: x, y: ctx.floor, h: 2 * r - 2, aspect: 1, reflect: false,
               plate: { pad: 1, radius: r, top: color, bottom: color }, z: -1000 - k });
  }
}

function layout(ctx) {
  var H = ctx.caseHeight, W = H * 0.615, out = [];
  if (ctx.gpu) {
    halo(out, ctx, ctx.centerX, 540, '$accent/03', 6);
    halo(out, ctx, ctx.centerX, 380, '$text/04', 6);
  }
  var list = places(ctx, ctx.gpu ? 10 : 5);
  for (var i = 0; i < list.length; i++) {
    var p = list[i], t = Math.min(p.ad, 1), beyond = Math.max(0, p.ad - 1);
    var scale = 1.18 - 0.74 * t;
    var x = ctx.centerX + p.s * W * (1.02 * t + 0.52 * beyond);
    var h = H * scale;
    var yaw = 0;
    var shade = Math.min(0.50, 0.30 * t + 0.05 * beyond);
    var lift = 0;
    if (x < ctx.x - W || x > ctx.x + ctx.width + W) continue;
    var gap = lift + bob(ctx, p, H);
    out.push({ place: p.place, x: x, y: ctx.floor - gap - h / 2, h: h, yaw: yaw, shade: shade, z: -p.ad });
  }
  return out;
}
