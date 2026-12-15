// Details (nx2-flow's own style): A list of wide rows: each game's icon, name and maker on the left, what it is, its version, size and saved data on the right.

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

// (the palette's colours as the rows use them, made again only when the user's colours change)
var tone = null, toneKey = '';
function tones(ctx) {
  var C = ctx.colors || {};
  var panel = (ctx.colors && ctx.colors.panel) || '#182024', accent = C.accent || '#2DD4BF', text = C.text || '#EEF2F4';
  var bg = C.background || '#121619', bg2 = C.background2 || '#080A0C';
  var key = panel + accent + text + bg + bg2;
  if (key !== toneKey) {
    toneKey = key;
    tone = { selTop: mix(panel, accent, 0.16), selBottom: mix(panel, accent, 0.10), accent: accent, lineTop: mix(mix(bg, panel, 0.75), text, 0.08), lineBottom: mix(mix(bg2, panel, 0.65), text, 0.08),
             halo: accent + '14' };
  }
  return tone;
}

// Details: a row a game across a sheet, seven in sight, in columns under the sheet's headings (style.json's texts): the
// name and maker, what it is (and its saved data), the version and size. The chosen row is tinted with the accent and ringed.
function layout(ctx) {
  var out = [], T = tones(ctx);
  var rw = 1120, rh = 60, step = 68, icon = 42, top = 132, shown = 7;
  var cx = ctx.screenWidth / 2, left = cx - rw / 2;
  var first = Math.max(0, Math.min(ctx.position - Math.floor(shown / 2), ctx.count - shown));
  var ring = T.accent + hex2(200 + 55 * Math.sin(ctx.time * 3));
  for (var i = 0; i < ctx.count; i++) {
    var y = top + rh / 2 + (i - first) * step;
    if (y < top - step / 2 || y > top + (shown - 0.5) * step) continue;
    var sel = i === ctx.selected;
    var fade = sel ? 1 : 0.82;
    if (sel) {
      out.push({ empty: true, place: i, x: cx, y: y, h: rh, aspect: rw / rh, z: 8, plate: { pad: 7, radius: 21, top: T.halo, bottom: T.halo } });
      out.push({ empty: true, place: i, x: cx, y: y, h: rh, aspect: rw / rh, z: 9, plate: { pad: 2, radius: 16, top: ring, bottom: ring } });
      out.push({ empty: true, place: i, x: cx, y: y, h: rh, aspect: rw / rh, z: 10, plate: { pad: 0.5, radius: 14, top: T.selTop, bottom: T.selBottom } });
    } else if (i + 1 !== ctx.selected && i + 1 < ctx.count && y + step / 2 < top + (shown - 0.5) * step) {
      // (a hairline between rows, but not next to the lit one: opaque, the sheet's colour at its height lightened)
      var hair = mix(T.lineTop, T.lineBottom, (y + step / 2) / 720);
      out.push({ empty: true, place: i, x: cx, y: y + step / 2, h: 1, aspect: 1, z: 1,
                 plate: { padX: (rw - 24) / 2, padY: 0.5, radius: 1, top: hair, bottom: hair } });
    }
    out.push({ place: i, x: left + 14 + icon / 2, y: y, h: icon, aspect: 1, depth: 0, plain: true, radius: 0.2,
               art: 'icon', reflect: false, shade: sel ? 0 : 0.1, z: sel ? 11 : 2,
               label: { dx: icon / 2 + 24, dy: -5, size: 18, align: 'left', width: 520, fields: ['publisher'], lineSize: 14, alpha: fade } });
    // (the columns: what it is and its saved data; the version and size at the right end)
    out.push({ empty: true, place: i, x: 740, y: y, h: 1, aspect: 1, z: 12,
               label: { dx: 0, dy: -5, align: 'left', title: false, width: 300, fields: ['kind', 'slot'], lineSize: 15, alpha: fade } });
    out.push({ empty: true, place: i, x: left + rw - 12, y: y, h: 1, aspect: 1, z: 12,
               label: { dx: 0, dy: -5, align: 'right', title: false, width: 150, fields: ['version', 'size'], lineSize: 15, alpha: fade } });
  }
  return out;
}
