// Pile (nx2-flow's own style): Cases lying flat one on another; the selected game is drawn out of the pile and stood up beside it.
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

function jitter(i, salt) {
  var h = Math.imul(i, 374761393) + Math.imul(salt, 668265263);
  h = Math.imul(h ^ (h >>> 13), 1274126177);
  return (((h ^ (h >>> 16)) & 0xFFFF) / 65535) * 2 - 1;
}
// On the GPU, the soft light behind the game that stands (and a fainter one on the pile): faint discs one inside another,
// round a point of the floor. (The background's glows give it in software, where they come out brighter.)
function halo(out, ctx, x, radius, color, rings) {
  for (var k = 1; k <= rings; k++) {
    var r = radius * k / rings;
    out.push({ empty: true, place: -1, x: x, y: ctx.floor, h: 2 * r - 2, aspect: 1, reflect: false,
               plate: { pad: 1, radius: r, top: color, bottom: color }, z: -2000 - k });
  }
}

function mix(a, b, t) { return a + (b - a) * t; }
function layout(ctx) {
  var H = ctx.caseHeight, out = [];
  if (ctx.gpu) {
    halo(out, ctx, ctx.x + ctx.width * 0.24, 340, '$text/02', 4);
    halo(out, ctx, ctx.x + ctx.width * 0.62, 460, '$accent/05', 6);
    halo(out, ctx, ctx.x + ctx.width * 0.62, 270, '$text/03', 5);
  }
  var list = places(ctx, ctx.gpu ? 14 : 9);
  var len = H * 0.80, thick = len * 0.105;
  // (on a shelf that ends, the first game is the bottom of the pile and lies on the floor)
  var drop = ctx.loop ? 0 : Math.max(0, 4 - ctx.position);
  for (var i = 0; i < list.length; i++) {
    var p = list[i], t = Math.min(p.ad, 1), ease = t * t * (3 - 2 * t);
    // its height in the pile: the cases above the one drawn out settle into the gap it leaves
    var slot = p.d + 4 - Math.max(0, Math.min(1, p.d + 0.5)) - drop;
    if (p.ad > 0.5 && slot < -0.4) continue; // under the floor: the pile goes on, out of sight
    var sway = Math.sin(ctx.time * 1.2 + p.place * 2.1), k = 1 - ease;
    var lyingX = ctx.x + ctx.width * 0.24 + jitter(p.place, 1) * 12;
    var lyingY = ctx.floor - thick / 2 - slot * (thick + 1.5);
    out.push({ place: p.place, x: mix(lyingX, ctx.x + ctx.width * 0.62, k), y: mix(lyingY, ctx.floor - H / 2, k),
               h: mix(len, H, k), yaw: mix(-Math.PI / 2 + jitter(p.place, 2) * 0.05, -0.40 + 0.03 * sway, k),
               roll: mix(-Math.PI / 2, 0, k), pitch: mix(0.17, 0.05, k), shade: mix(Math.min(0.40, 0.04 + 0.03 * p.ad), 0, k),
               reflect: p.ad < 0.5, z: p.ad < 0.5 ? 1000 : p.place }); // (only the one standing is seen in the floor)
  }
  return out;
}
