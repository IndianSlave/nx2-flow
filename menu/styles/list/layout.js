// List (nx2-flow's own style): One game a line: its icon, its name, its maker and version.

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

// (the palette's colours as the plates use them, made again only when the user's colours change)
var tone = null, toneKey = '';
function tones(ctx) {
  var C = ctx.colors || {};
  var panel = (ctx.colors && ctx.colors.panel) || '#1F2134', text = C.text || '#F2F2F8', accent = C.accent || '#9B8CFF';
  var bg = C.background || '#151624', bg2 = C.background2 || '#0A0B12';
  var key = panel + text + accent + bg + bg2;
  if (key !== toneKey) {
    toneKey = key;
    tone = { rowTop: mix(panel, text, 0.07), rowBottom: panel, accent: accent, lineTop: mix(bg, text, 0.09), lineBottom: mix(bg2, text, 0.09),
             halo: accent + '16', halo2: accent + '0A' };
  }
  return tone;
}

// List: a line a game in a centred column, seven in sight, the chosen one lit on a plate with a thin ring of the accent.
function layout(ctx) {
  var out = [], T = tones(ctx);
  var rw = 860, rh = 66, step = 74, icon = 50, top = 84, shown = 7;
  var cx = ctx.screenWidth / 2, left = cx - rw / 2;
  var first = Math.max(0, Math.min(ctx.position - Math.floor(shown / 2), ctx.count - shown));
  var ring = T.accent + hex2(200 + 55 * Math.sin(ctx.time * 3));
  for (var i = 0; i < ctx.count; i++) {
    var y = top + rh / 2 + (i - first) * step;
    if (y < top - step / 2 || y > top + (shown - 0.5) * step) continue;
    var sel = i === ctx.selected;
    if (sel) {
      // (a soft halo, the ring, then the lit plate)
      out.push({ empty: true, place: i, x: cx, y: y, h: rh, aspect: rw / rh, z: 7, plate: { pad: 12, radius: 28, top: T.halo2, bottom: T.halo2 } });
      out.push({ empty: true, place: i, x: cx, y: y, h: rh, aspect: rw / rh, z: 8, plate: { pad: 6, radius: 22, top: T.halo, bottom: T.halo } });
      out.push({ empty: true, place: i, x: cx, y: y, h: rh, aspect: rw / rh, z: 9, plate: { pad: 2, radius: 18, top: ring, bottom: ring } });
      out.push({ empty: true, place: i, x: cx, y: y, h: rh, aspect: rw / rh, z: 10, plate: { pad: 0.5, radius: 16, top: T.rowTop, bottom: T.rowBottom } });
    } else if (i + 1 !== ctx.selected && i + 1 < ctx.count && y + step / 2 < top + (shown - 0.5) * step) {
      // (a hairline under the line, from the name on, but not next to the lit one: opaque, the backdrop's colour at its height
      // lightened, so that it looks the same in software)
      var hair = mix(T.lineTop, T.lineBottom, (y + step / 2) / 720);
      out.push({ empty: true, place: i, x: cx + (icon + 22) / 2, y: y + step / 2, h: 1, aspect: 1, z: 1,
                 plate: { padX: (rw - icon - 22) / 2, padY: 0.5, radius: 1, top: hair, bottom: hair } });
    }
    out.push({ place: i, x: left + 18 + icon / 2, y: y, h: icon, aspect: 1, depth: 0, plain: true, radius: 0.2, art: 'icon',
               reflect: false, shade: sel ? 0 : 0.12, z: sel ? 11 : 2,
               label: { dx: icon / 2 + 20, dy: -4, size: 20, align: 'left', sub: true, width: rw - icon - 200,
                        alpha: sel ? 1 : 0.78 } });
    // (what it is, at the line's right end)
    out.push({ empty: true, place: i, x: left + rw - 22, y: y, h: 1, aspect: 1, z: 12,
               label: { dx: 0, dy: 5, align: 'right', title: false, fields: ['kind'], lineSize: 14, width: 150, alpha: sel ? 1 : 0.7 } });
  }
  return out;
}
