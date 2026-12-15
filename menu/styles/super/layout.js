// Super (nx2-flow's own style): Wide grey cartridges in a row over a moving lavender check, purple words in pixels: the home menu a 16-bit console of 1990 might have had.

// Super: wide cartridges in a row, the chosen one in the middle, larger and lifted, the others smaller to the sides; a soft
// shadow under each on the check.
function layout(ctx) {
  var out = [], c = Math.round(ctx.position), mid = 300, step = 262;
  for (var k = -4; k <= 4; k++) {
    var place = c + k;
    if (!ctx.loop && (place < 0 || place >= ctx.count)) continue;
    var d = place - ctx.position, ad = Math.abs(d), t = Math.min(ad, 1);
    var tall = 164 - 58 * t;
    var x = ctx.centerX + d * step - (d < 0 ? -1 : 1) * 24 * Math.max(0, ad - 1);
    if (x < -200 || x > ctx.screenWidth + 200) continue;
    var lift = 18 * (1 - t) + 3 * Math.sin(ctx.time * 2 + place);
    var y = mid + 16 * t - lift;
    var sel = ad < 0.5;
    // (the shadow: a flat soft plate on the check, smaller as the cartridge lifts)
    var sw = tall * 1.3 * (1 - lift / 90);
    out.push({ empty: true, place: place, x: x, y: mid + 16 * t + tall / 2 + 22, h: 12, aspect: sw / 12,
               plate: { pad: 2, radius: 8, top: '#2A1A5A22', bottom: '#2A1A5A10' }, z: -20 - ad });
    // (the style's own model, "cart16" in style.json: a wide grey cartridge, its picture on the label)
    out.push({ place: place, x: x, y: y, h: tall, model: 'cart16', aspect: 1.42, outline: sel, art: 'icon', reflect: false,
               yaw: -d * 0.2 + (sel ? 0.1 * Math.sin(ctx.time * 1.2) : 0), pitch: -0.1,
               shade: Math.min(0.3, 0.14 * ad), z: -ad });
  }
  return out;
}
