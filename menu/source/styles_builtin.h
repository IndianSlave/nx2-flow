// Made by tools/embed_styles.py from styles/: not to be edited.
#pragma once

struct BuiltinStyle {
    const char* id;
    const char* json;
    const char* layout;
};

inline const BuiltinStyle kBuiltinStyles[] = {
    {"showroom",
     R"NX2STYLE({
  "name": "Showroom",
  "author": "nx2-flow",
  "description": "3D cases angled toward the center, in a dark studio with a soft light behind the selected game.",
  "native": "showroom",
  "endless": true,
  "theme": "dark",
  "palette": {
    "background": "#24272D",
    "background2": "#0A0B0D",
    "accent": "#7AB6FF",
    "text": "#F4F6F9",
    "textDim": "#9CA4AF",
    "panel": "#23262C",
    "panelHi": "#2C3037",
    "badge": "#41464F",
    "line": "#3A3F47",
    "accentDim": "#2B4566",
    "onAccent": "#0B1220"
  },
  "colors": {
    "background": "$background2",
    "rail": "$panel",
    "surface": "$panel",
    "surfaceHi": "$panelHi",
    "badge": "$badge",
    "accent": "$accent",
    "accentDim": "$accentDim",
    "onAccent": "$onAccent",
    "text": "$text",
    "textDim": "$textDim",
    "line": "$line",
    "focus": "$accent",
    "hintBar": "$background2"
  },
  "background": [
    { "type": "gradient", "top": "$background2", "bottom": "$background", "from": 0, "to": "floor" },
    { "type": "gradient", "top": "$background2", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "gradient", "top": "$accent/00", "bottom": "$accent/0E", "from": 0.15, "to": "floor" },
    { "type": "glow", "color": "$accent", "x": 0.5, "y": 0.605, "radius": 560, "alpha": 0.06 },
    { "type": "glow", "color": "$text", "x": 0.5, "y": 0.605, "radius": 330, "alpha": 0.05 },
    { "type": "gradient", "top": "$background/B0", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "gradient", "top": "$background2/00", "bottom": "$background2/70", "from": 0.84, "to": 1 }
  ],
  "cover": {
    "outline": "$accent"
  },
  "text": {
    "shadow": "$background2/90",
    "title": { "y": -122, "size": 30 },
    "subtitle": { "y": -94, "size": 17, "color": "$textDim" }
  },
  "launch": {
    "screen": "zoom",
    "intro": "zoom",
    "seconds": 0.9
  }
}
)NX2STYLE",
     R"NX2STYLE(// Showroom (nx2-flow's own style): A row of cases, each turned towards the one in the middle.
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

// On the GPU, the soft light behind the selected game: faint discs one inside another, round the middle of the floor. (The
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
    halo(out, ctx, ctx.centerX, 560, '$accent/04', 6);
    halo(out, ctx, ctx.centerX, 330, '$text/03', 5);
  }
  var list = places(ctx, ctx.gpu ? 7 : 3);
  for (var i = 0; i < list.length; i++) {
    var p = list[i], t = Math.min(p.ad, 1), ease = t * t * (3 - 2 * t), beyond = Math.max(0, p.ad - 1);
    var sway = Math.sin(ctx.time * 1.2 + p.place * 2.1);
    var h = H * (1 - 0.20 * ease);
    var x = ctx.centerX + p.s * W * (0.98 * ease + 0.80 * beyond);
    if (x < ctx.x - h || x > ctx.x + ctx.width + h) continue;
    out.push({ place: p.place, x: x, y: ctx.floor - h / 2 - t * H * 0.012 * (1 + sway), h: h,
               yaw: p.s * 0.66 * ease + 0.05 * sway * t, pitch: 0.06 * t,
               shade: Math.min(0.50, 0.07 * t + 0.10 * beyond), z: -p.ad });
  }
  return out;
}
)NX2STYLE"},
    {"coverflow",
     R"NX2STYLE({
  "name": "Coverflow",
  "author": "nx2-flow",
  "description": "3D angled cover flow on a glossy floor, under a cool night-blue sky.",
  "native": "coverflow",
  "endless": true,
  "theme": "dark",
  "palette": {
    "background": "#14284A",
    "background2": "#040913",
    "accent": "#7EE0FF",
    "text": "#F1F7FF",
    "textDim": "#93A8C6",
    "panel": "#11203A",
    "panelHi": "#18294A",
    "badge": "#294066",
    "line": "#263B5E",
    "accentDim": "#1B4D6E",
    "onAccent": "#03121E"
  },
  "colors": {
    "background": "$background2",
    "rail": "$panel",
    "surface": "$panel",
    "surfaceHi": "$panelHi",
    "badge": "$badge",
    "accent": "$accent",
    "accentDim": "$accentDim",
    "onAccent": "$onAccent",
    "text": "$text",
    "textDim": "$textDim",
    "line": "$line",
    "focus": "$accent",
    "hintBar": "$background2"
  },
  "background": [
    { "type": "gradient", "top": "$background2", "bottom": "$background", "from": 0, "to": "floor" },
    { "type": "gradient", "top": "$background2", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "particles", "color": "$text", "count": 46, "size": [0.8, 1.8], "speed": 2, "alpha": 0.45, "seed": 7 },
    { "type": "gradient", "top": "$accent/00", "bottom": "$accent/12", "from": 0.2, "to": "floor" },
    { "type": "glow", "color": "$accent", "x": 0.5, "y": 0.605, "radius": 580, "alpha": 0.07 },
    { "type": "glow", "color": "$text", "x": 0.5, "y": 0.605, "radius": 330, "alpha": 0.05 },
    { "type": "gradient", "top": "$background/B0", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "gradient", "top": "$background2/00", "bottom": "$background2/70", "from": 0.84, "to": 1 }
  ],
  "cover": {
    "outline": "$accent"
  },
  "text": {
    "shadow": "$background2/90",
    "title": { "y": -122, "size": 30 },
    "subtitle": { "y": -94, "size": 17, "color": "$textDim" }
  },
  "launch": {
    "screen": "zoom",
    "intro": "zoom",
    "seconds": 0.9
  }
}
)NX2STYLE",
     R"NX2STYLE(// Coverflow (nx2-flow's own style): The side covers turn away from you and close ranks.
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

// On the GPU, the soft light behind the selected game: faint discs one inside another, round the middle of the floor. (The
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
    halo(out, ctx, ctx.centerX, 580, '$accent/05', 6);
    halo(out, ctx, ctx.centerX, 330, '$text/03', 5);
  }
  var list = places(ctx, ctx.gpu ? 10 : 5);
  for (var i = 0; i < list.length; i++) {
    var p = list[i], t = Math.min(p.ad, 1), beyond = Math.max(0, p.ad - 1);
    var x = ctx.centerX + p.s * W * (1.02 * t + 0.50 * beyond);
    var h = H * (1 - 0.14 * t);
    var yaw = -p.s * 1.15 * t;
    var shade = Math.min(0.60, 0.12 * t + 0.10 * beyond);
    var lift = 0;
    if (x < ctx.x - W || x > ctx.x + ctx.width + W) continue;
    var gap = lift + bob(ctx, p, H);
    out.push({ place: p.place, x: x, y: ctx.floor - gap - h / 2, h: h, yaw: yaw, shade: shade, z: -p.ad });
  }
  return out;
}
)NX2STYLE"},
    {"shelf",
     R"NX2STYLE({
  "name": "Shelf",
  "author": "nx2-flow",
  "description": "Upright 3D cases on a reflective floor, in warm graphite with an amber light.",
  "native": "shelf",
  "endless": true,
  "theme": "dark",
  "palette": {
    "background": "#2C2825",
    "background2": "#0C0B0A",
    "accent": "#FFB24A",
    "text": "#F8F3EC",
    "textDim": "#B1A79B",
    "panel": "#29251F",
    "panelHi": "#34302A",
    "badge": "#4C453C",
    "line": "#443D35",
    "accentDim": "#6B4A20",
    "onAccent": "#231504"
  },
  "colors": {
    "background": "$background2",
    "rail": "$panel",
    "surface": "$panel",
    "surfaceHi": "$panelHi",
    "badge": "$badge",
    "accent": "$accent",
    "accentDim": "$accentDim",
    "onAccent": "$onAccent",
    "text": "$text",
    "textDim": "$textDim",
    "line": "$line",
    "focus": "$accent",
    "hintBar": "$background2"
  },
  "background": [
    { "type": "gradient", "top": "$background2", "bottom": "$background", "from": 0, "to": "floor" },
    { "type": "gradient", "top": "$background2", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "gradient", "top": "$accent/00", "bottom": "$accent/10", "from": 0.15, "to": "floor" },
    { "type": "glow", "color": "$accent", "x": 0.5, "y": 0.605, "radius": 560, "alpha": 0.075 },
    { "type": "glow", "color": "$text", "x": 0.5, "y": 0.605, "radius": 330, "alpha": 0.05 },
    { "type": "gradient", "top": "$background/B0", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "gradient", "top": "$background2/00", "bottom": "$background2/70", "from": 0.84, "to": 1 }
  ],
  "cover": {
    "outline": "$accent"
  },
  "text": {
    "shadow": "$background2/90",
    "title": { "y": -122, "size": 30 },
    "subtitle": { "y": -94, "size": 17, "color": "$textDim" }
  },
  "launch": {
    "screen": "zoom",
    "intro": "zoom",
    "seconds": 0.9
  }
}
)NX2STYLE",
     R"NX2STYLE(// Shelf (nx2-flow's own style): Upright cases side by side, the outer ones turned a little towards the middle.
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

// On the GPU, the soft light behind the selected game: faint discs one inside another, round the middle of the floor. (The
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
    halo(out, ctx, ctx.centerX, 560, '$accent/05', 6);
    halo(out, ctx, ctx.centerX, 330, '$text/03', 5);
  }
  var list = places(ctx, ctx.gpu ? 10 : 5);
  for (var i = 0; i < list.length; i++) {
    var p = list[i], t = Math.min(p.ad, 1), beyond = Math.max(0, p.ad - 1);
    var x = ctx.centerX + p.s * W * (0.96 * t + 0.70 * beyond);
    var h = H * (1 - 0.20 * t);
    var yaw = -p.s * 0.75 * t;
    var shade = Math.min(0.45, 0.06 * t + 0.10 * beyond);
    var lift = 0;
    if (x < ctx.x - W || x > ctx.x + ctx.width + W) continue;
    var gap = lift + bob(ctx, p, H);
    out.push({ place: p.place, x: x, y: ctx.floor - gap - h / 2, h: h, yaw: yaw, shade: shade, z: -p.ad });
  }
  return out;
}
)NX2STYLE"},
    {"carousel",
     R"NX2STYLE({
  "name": "Carousel",
  "author": "nx2-flow",
  "description": "Flat covers scaled by distance, on a deep violet stage lit from above.",
  "native": "carousel",
  "endless": true,
  "theme": "dark",
  "palette": {
    "background": "#2B1B4A",
    "background2": "#0A0615",
    "accent": "#BC98FF",
    "text": "#F7F3FF",
    "textDim": "#AA9DC6",
    "panel": "#22183A",
    "panelHi": "#2D2249",
    "badge": "#45366B",
    "line": "#3C2F60",
    "accentDim": "#4A3478",
    "onAccent": "#160A2C"
  },
  "colors": {
    "background": "$background2",
    "rail": "$panel",
    "surface": "$panel",
    "surfaceHi": "$panelHi",
    "badge": "$badge",
    "accent": "$accent",
    "accentDim": "$accentDim",
    "onAccent": "$onAccent",
    "text": "$text",
    "textDim": "$textDim",
    "line": "$line",
    "focus": "$accent",
    "hintBar": "$background2"
  },
  "background": [
    { "type": "gradient", "top": "$background2", "bottom": "$background", "from": 0, "to": "floor" },
    { "type": "gradient", "top": "$background2", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "gradient", "top": "$accent/16", "bottom": "$accent/00", "from": 0, "to": 0.32 },
    { "type": "glow", "color": "$accent", "x": 0.5, "y": 0.605, "radius": 560, "alpha": 0.07 },
    { "type": "glow", "color": "$text", "x": 0.5, "y": 0.605, "radius": 320, "alpha": 0.05 },
    { "type": "gradient", "top": "$background/B0", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "gradient", "top": "$background2/00", "bottom": "$background2/70", "from": 0.84, "to": 1 }
  ],
  "cover": {
    "outline": "$accent"
  },
  "text": {
    "shadow": "$background2/90",
    "title": { "y": -122, "size": 30 },
    "subtitle": { "y": -94, "size": 17, "color": "$textDim" }
  },
  "launch": {
    "screen": "zoom",
    "intro": "zoom",
    "seconds": 0.9
  }
}
)NX2STYLE",
     R"NX2STYLE(// Carousel (nx2-flow's own style): Flat, shrinking with distance.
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

// On the GPU, the soft light behind the selected game: faint discs one inside another, round the middle of the floor. (The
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
    halo(out, ctx, ctx.centerX, 560, '$accent/05', 6);
    halo(out, ctx, ctx.centerX, 320, '$text/03', 5);
  }
  var list = places(ctx, ctx.gpu ? 10 : 5);
  for (var i = 0; i < list.length; i++) {
    var p = list[i], t = Math.min(p.ad, 1), beyond = Math.max(0, p.ad - 1);
    var scale = Math.max(0.42, 1 - 0.20 * p.ad);
    var x = ctx.centerX + p.s * W * (0.94 * t + 0.74 * beyond);
    var h = H * scale;
    var yaw = 0;
    var shade = Math.min(0.55, 0.16 * p.ad);
    var lift = 0;
    if (x < ctx.x - W || x > ctx.x + ctx.width + W) continue;
    var gap = lift + bob(ctx, p, H);
    out.push({ place: p.place, x: x, y: ctx.floor - gap - h / 2, h: h, yaw: yaw, shade: shade, z: -p.ad });
  }
  return out;
}
)NX2STYLE"},
    {"arc",
     R"NX2STYLE({
  "name": "Arc",
  "author": "nx2-flow",
  "description": "Flat covers in a curved row, rising towards the sides, in deep teal water light.",
  "native": "arc",
  "endless": true,
  "theme": "dark",
  "palette": {
    "background": "#0F3036",
    "background2": "#031012",
    "accent": "#54E3C9",
    "text": "#EFFBF9",
    "textDim": "#8FB6B1",
    "panel": "#0E2A2E",
    "panelHi": "#15363B",
    "badge": "#21504F",
    "line": "#1F4747",
    "accentDim": "#17564E",
    "onAccent": "#02201A"
  },
  "colors": {
    "background": "$background2",
    "rail": "$panel",
    "surface": "$panel",
    "surfaceHi": "$panelHi",
    "badge": "$badge",
    "accent": "$accent",
    "accentDim": "$accentDim",
    "onAccent": "$onAccent",
    "text": "$text",
    "textDim": "$textDim",
    "line": "$line",
    "focus": "$accent",
    "hintBar": "$background2"
  },
  "background": [
    { "type": "gradient", "top": "$background2", "bottom": "$background", "from": 0, "to": "floor" },
    { "type": "gradient", "top": "$background2", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "waves", "color": "$accent/1C", "count": 2, "y": 0.16, "amplitude": 16, "wavelength": 1100, "speed": 0.2, "thickness": 110 },
    { "type": "glow", "color": "$accent", "x": 0.5, "y": 0.605, "radius": 580, "alpha": 0.06 },
    { "type": "glow", "color": "$text", "x": 0.5, "y": 0.605, "radius": 330, "alpha": 0.05 },
    { "type": "gradient", "top": "$background/B0", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "gradient", "top": "$background2/00", "bottom": "$background2/70", "from": 0.84, "to": 1 }
  ],
  "cover": {
    "outline": "$accent"
  },
  "text": {
    "shadow": "$background2/90",
    "title": { "y": -122, "size": 30 },
    "subtitle": { "y": -94, "size": 17, "color": "$textDim" }
  },
  "launch": {
    "screen": "zoom",
    "intro": "zoom",
    "seconds": 0.9
  }
}
)NX2STYLE",
     R"NX2STYLE(// Arc (nx2-flow's own style): Flat, rising towards the sides like the rim of a bowl.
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

// On the GPU, the soft light behind the selected game: faint discs one inside another, round the middle of the floor. (The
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
    halo(out, ctx, ctx.centerX, 580, '$accent/04', 6);
    halo(out, ctx, ctx.centerX, 330, '$text/03', 5);
  }
  var list = places(ctx, ctx.gpu ? 10 : 5);
  for (var i = 0; i < list.length; i++) {
    var p = list[i], t = Math.min(p.ad, 1), beyond = Math.max(0, p.ad - 1);
    var scale = Math.max(0.46, 1 - 0.16 * p.ad);
    var x = ctx.centerX + p.s * W * (0.86 * t + 0.62 * beyond);
    var h = H * scale;
    var yaw = 0;
    var shade = Math.min(0.50, 0.12 * p.ad);
    // the rim rises quickly near the middle, then levels off, so the outer covers stay clear of the header
    var lift = H * 0.75 * (1 - 1 / (1 + 0.12 * p.ad * p.ad));
    if (x < ctx.x - W || x > ctx.x + ctx.width + W) continue;
    var gap = lift + bob(ctx, p, H);
    // (only the covers near the floor are seen in it: the high ones' reflections would fall on the title)
    out.push({ place: p.place, x: x, y: ctx.floor - gap - h / 2, h: h, yaw: yaw, shade: shade, reflect: p.ad < 2.5, z: -p.ad });
  }
  return out;
}
)NX2STYLE"},
    {"stack",
     R"NX2STYLE({
  "name": "Stack",
  "author": "nx2-flow",
  "description": "A fanned hand of cards on dark wine velvet, a rose light behind the top card.",
  "native": "stack",
  "endless": true,
  "theme": "dark",
  "palette": {
    "background": "#35151F",
    "background2": "#0E0508",
    "accent": "#FF8099",
    "text": "#FFF3F5",
    "textDim": "#C39AA4",
    "panel": "#2D141E",
    "panelHi": "#391B28",
    "badge": "#562839",
    "line": "#4B2333",
    "accentDim": "#6E2A3C",
    "onAccent": "#2A0611"
  },
  "colors": {
    "background": "$background2",
    "rail": "$panel",
    "surface": "$panel",
    "surfaceHi": "$panelHi",
    "badge": "$badge",
    "accent": "$accent",
    "accentDim": "$accentDim",
    "onAccent": "$onAccent",
    "text": "$text",
    "textDim": "$textDim",
    "line": "$line",
    "focus": "$accent",
    "hintBar": "$background2"
  },
  "background": [
    { "type": "gradient", "top": "$background2", "bottom": "$background", "from": 0, "to": "floor" },
    { "type": "gradient", "top": "$background2", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "gradient", "top": "$accent/00", "bottom": "$accent/0E", "from": 0.15, "to": "floor" },
    { "type": "glow", "color": "$accent", "x": 0.5, "y": 0.605, "radius": 520, "alpha": 0.07 },
    { "type": "glow", "color": "$text", "x": 0.5, "y": 0.605, "radius": 300, "alpha": 0.05 },
    { "type": "gradient", "top": "$background/B0", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "gradient", "top": "$background2/00", "bottom": "$background2/70", "from": 0.84, "to": 1 }
  ],
  "cover": {
    "outline": "$accent"
  },
  "text": {
    "shadow": "$background2/90",
    "title": { "y": -122, "size": 30 },
    "subtitle": { "y": -94, "size": 17, "color": "$textDim" }
  },
  "launch": {
    "screen": "zoom",
    "intro": "fade",
    "seconds": 0.9
  }
}
)NX2STYLE",
     R"NX2STYLE(// Stack (nx2-flow's own style): A fanned hand of cards.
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

// On the GPU, the soft light behind the selected game: faint discs one inside another, round the middle of the floor. (The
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
    halo(out, ctx, ctx.centerX, 520, '$accent/05', 6);
    halo(out, ctx, ctx.centerX, 300, '$text/03', 5);
  }
  var list = places(ctx, ctx.gpu ? 10 : 5);
  for (var i = 0; i < list.length; i++) {
    var p = list[i], t = Math.min(p.ad, 1), beyond = Math.max(0, p.ad - 1);
    var scale = Math.max(0.50, 1 - 0.10 * p.ad);
    var x = ctx.centerX + p.s * W * (0.46 * t + 0.20 * beyond);
    var h = H * scale;
    var yaw = 0;
    var shade = Math.min(0.70, 0.22 * p.ad);
    var lift = 0;
    if (x < ctx.x - W || x > ctx.x + ctx.width + W) continue;
    var gap = lift + bob(ctx, p, H);
    out.push({ place: p.place, x: x, y: ctx.floor - gap - h / 2, h: h, yaw: yaw, shade: shade, z: -p.ad });
  }
  return out;
}
)NX2STYLE"},
    {"spotlight",
     R"NX2STYLE({
  "name": "Spotlight",
  "author": "nx2-flow",
  "description": "One large case under a white spot on a black stage, the rest small along the floor.",
  "native": "spotlight",
  "endless": true,
  "theme": "dark",
  "palette": {
    "background": "#1C1C1F",
    "background2": "#050506",
    "accent": "#FFFFFF",
    "text": "#FFFFFF",
    "textDim": "#A4A4AA",
    "panel": "#1D1D20",
    "panelHi": "#29292D",
    "badge": "#3E3E44",
    "line": "#37373C",
    "accentDim": "#55555C",
    "onAccent": "#101012"
  },
  "colors": {
    "background": "$background2",
    "rail": "$panel",
    "surface": "$panel",
    "surfaceHi": "$panelHi",
    "badge": "$badge",
    "accent": "$accent",
    "accentDim": "$accentDim",
    "onAccent": "$onAccent",
    "text": "$text",
    "textDim": "$textDim",
    "line": "$line",
    "focus": "$accent",
    "hintBar": "$background2"
  },
  "background": [
    { "type": "gradient", "top": "$background2", "bottom": "$background", "from": 0, "to": "floor" },
    { "type": "gradient", "top": "$background2", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "glow", "color": "$accent", "x": 0.5, "y": 0.605, "radius": 540, "alpha": 0.045 },
    { "type": "glow", "color": "$text", "x": 0.5, "y": 0.605, "radius": 380, "alpha": 0.05 },
    { "type": "glow", "color": "$text", "x": 0.5, "y": 0.605, "radius": 230, "alpha": 0.05 },
    { "type": "gradient", "top": "$background/B0", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "gradient", "top": "$background2/00", "bottom": "$background2/80", "from": 0.84, "to": 1 }
  ],
  "cover": {
    "outline": "$accent"
  },
  "text": {
    "shadow": "$background2/90",
    "title": { "y": -122, "size": 30 },
    "subtitle": { "y": -94, "size": 17, "color": "$textDim" }
  },
  "launch": {
    "screen": "zoom",
    "intro": "zoom",
    "seconds": 0.9
  }
}
)NX2STYLE",
     R"NX2STYLE(// Spotlight (nx2-flow's own style): One large case, the rest small along the floor.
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
)NX2STYLE"},
    {"bookshelf",
     R"NX2STYLE({
  "name": "Bookshelf",
  "author": "nx2-flow",
  "description": "A row of 3D spines in a green library with a brass lamp; the selected case pulls out.",
  "native": "bookshelf",
  "endless": true,
  "theme": "dark",
  "palette": {
    "background": "#182C21",
    "background2": "#050C08",
    "accent": "#D8B872",
    "text": "#F6F2E7",
    "textDim": "#A9B3A2",
    "panel": "#16251C",
    "panelHi": "#1F3026",
    "badge": "#304738",
    "line": "#2B4033",
    "accentDim": "#5C4E2C",
    "onAccent": "#1E1606"
  },
  "colors": {
    "background": "$background2",
    "rail": "$panel",
    "surface": "$panel",
    "surfaceHi": "$panelHi",
    "badge": "$badge",
    "accent": "$accent",
    "accentDim": "$accentDim",
    "onAccent": "$onAccent",
    "text": "$text",
    "textDim": "$textDim",
    "line": "$line",
    "focus": "$accent",
    "hintBar": "$background2"
  },
  "background": [
    { "type": "gradient", "top": "$background2", "bottom": "$background", "from": 0, "to": "floor" },
    { "type": "gradient", "top": "$background2", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "gradient", "top": "$accent/00", "bottom": "$accent/12", "from": 0.1, "to": "floor" },
    { "type": "glow", "color": "$accent", "x": 0.5, "y": 0.605, "radius": 600, "alpha": 0.08 },
    { "type": "glow", "color": "$text", "x": 0.5, "y": 0.605, "radius": 400, "alpha": 0.045 },
    { "type": "gradient", "top": "$background/B0", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "gradient", "top": "$background2/00", "bottom": "$background2/70", "from": 0.84, "to": 1 }
  ],
  "cover": {
    "outline": "$accent"
  },
  "text": {
    "shadow": "$background2/90",
    "title": { "y": -122, "size": 30 },
    "subtitle": { "y": -94, "size": 17, "color": "$textDim" }
  },
  "launch": {
    "screen": "zoom",
    "intro": "zoom",
    "seconds": 0.9
  }
}
)NX2STYLE",
     R"NX2STYLE(// Bookshelf (nx2-flow's own style): A row of spines that never moves aside; the selected game is lifted out and turned to show its front.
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

// On the GPU, the lamp's soft light behind the selected game: faint discs one inside another, round the middle of the floor.
// (The background's glows give it in software, where they come out brighter; on the GPU they are only its faint start.)
function halo(out, ctx, x, radius, color, rings) {
  for (var k = 1; k <= rings; k++) {
    var r = radius * k / rings;
    out.push({ empty: true, place: -1, x: x, y: ctx.floor, h: 2 * r - 2, aspect: 1, reflect: false,
               plate: { pad: 1, radius: r, top: color, bottom: color }, z: -1000 - k });
  }
}

function mix(a, b, t) { return a + (b - a) * t; }
function layout(ctx) {
  var H = ctx.caseHeight, out = [];
  if (ctx.gpu) {
    halo(out, ctx, ctx.centerX, 600, '$accent/05', 6);
    halo(out, ctx, ctx.centerX, 400, '$text/03', 5);
  }
  var list = places(ctx, 26);
  var seen = H * 0.80, nearer = 3.4 / (3.4 - 0.615 / 2), thick = seen * 0.105;
  for (var i = 0; i < list.length; i++) {
    var p = list[i], t = Math.min(p.ad, 1), ease = t * t * (3 - 2 * t);
    var sway = Math.sin(ctx.time * 1.2 + p.place * 2.1);
    // in its slot, a spine; out of it, held above the row, its front to the room
    var x = ctx.centerX + p.d * (thick + 3);
    if (x < ctx.x - H || x > ctx.x + ctx.width + H) continue;
    var slotY = ctx.floor - seen / 2, slotH = seen / nearer;
    var outH = H * 0.92, outY = ctx.floor - outH / 2 - seen * 0.42 - H * 0.006 * (1 + sway);
    var k = 1 - ease;
    out.push({ place: p.place, x: x, y: mix(slotY, outY, k), h: mix(slotH, outH, k), yaw: mix(-Math.PI / 2, 0, k),
               // (the spines fall into the shadow towards the ends of the row, out of the lamp's light)
               shade: mix(Math.min(0.55, 0.04 + 0.026 * p.ad), 0, k), z: -p.ad });
  }
  return out;
}
)NX2STYLE"},
    {"pile",
     R"NX2STYLE({
  "name": "Pile",
  "author": "nx2-flow",
  "description": "Cases lying in a pile on a slate desk; the selected one stands beside it in a coral light.",
  "native": "pile",
  "endless": false,
  "theme": "dark",
  "palette": {
    "background": "#1F2833",
    "background2": "#07090C",
    "accent": "#FF8F6B",
    "text": "#F4F6F8",
    "textDim": "#9EA9B5",
    "panel": "#1E252E",
    "panelHi": "#28303A",
    "badge": "#3B4552",
    "line": "#36404C",
    "accentDim": "#6A3A2C",
    "onAccent": "#2A1007"
  },
  "colors": {
    "background": "$background2",
    "rail": "$panel",
    "surface": "$panel",
    "surfaceHi": "$panelHi",
    "badge": "$badge",
    "accent": "$accent",
    "accentDim": "$accentDim",
    "onAccent": "$onAccent",
    "text": "$text",
    "textDim": "$textDim",
    "line": "$line",
    "focus": "$accent",
    "hintBar": "$background2"
  },
  "background": [
    { "type": "gradient", "top": "$background2", "bottom": "$background", "from": 0, "to": "floor" },
    { "type": "gradient", "top": "$background2", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "glow", "color": "$text", "x": 0.24, "y": 0.605, "radius": 340, "alpha": 0.04 },
    { "type": "glow", "color": "$accent", "x": 0.62, "y": 0.605, "radius": 460, "alpha": 0.07 },
    { "type": "glow", "color": "$text", "x": 0.62, "y": 0.605, "radius": 270, "alpha": 0.05 },
    { "type": "gradient", "top": "$background/B0", "bottom": "$background2", "from": "floor", "to": 1 },
    { "type": "gradient", "top": "$background2/00", "bottom": "$background2/70", "from": 0.84, "to": 1 }
  ],
  "cover": {
    "outline": "$accent"
  },
  "text": {
    "shadow": "$background2/90",
    "title": { "y": -122, "size": 30 },
    "subtitle": { "y": -94, "size": 17, "color": "$textDim" }
  },
  "launch": {
    "screen": "zoom",
    "intro": "fade",
    "seconds": 0.9
  }
}
)NX2STYLE",
     R"NX2STYLE(// Pile (nx2-flow's own style): Cases lying flat one on another; the selected game is drawn out of the pile and stood up beside it.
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
)NX2STYLE"},
    {"channels",
     R"NX2STYLE({
  "folders": true,
  "name": "Channels",
  "author": "nx2-flow",
  "description": "Four by three channels on pages, white pinstripes, a curved bar with the clock: in the manner of a well-known home console's menu of 2006.",
  "endless": false,
  "arrange": {
    "columns": 4,
    "rows": 3
  },
  "theme": "light",
  "palette": {
    "background": "#FCFCFD",
    "background2": "#EEF0F2",
    "accent": "#34BEED",
    "text": "#50555B",
    "textDim": "#8F959B",
    "panel": "#EDEEF0"
  },
  "colors": {
    "background": "$background",
    "surface": "$panel",
    "surfaceHi": "#FFFFFF",
    "accent": "$accent",
    "focus": "$accent",
    "text": "$text",
    "textDim": "$textDim",
    "badge": "$textDim/40",
    "line": "$textDim/50",
    "hintBar": "$panel"
  },
  "background": [
    {
      "type": "gradient",
      "top": "$background",
      "bottom": "$background2",
      "from": 0,
      "to": 1
    },
    {
      "type": "scanlines",
      "color": "$textDim/22",
      "size": 4
    },
    {
      "type": "bar",
      "from": 0.8,
      "amplitude": 50,
      "flat": 0.56,
      "top": "$panel",
      "bottom": "$panel",
      "color": "$accent",
      "line": 3
    },
    {
      "type": "gradient",
      "top": "$text/00",
      "bottom": "$text/2C",
      "from": 0.8,
      "to": 1
    }
  ],
  "cover": {
    "reflection": false,
    "float": false,
    "case": false,
    "outline": "$accent"
  },
  "text": {
    "header": false,
    "host": false,
    "counter": false,
    "battery": false,
    "title": {
      "show": true,
      "y": 546,
      "size": 20,
      "color": "$textDim"
    },
    "subtitle": false,
    "clock": {
      "show": true,
      "y": 650,
      "size": 60,
      "color": "$textDim/C0"
    },
    "texts": [
      {
        "text": "{weekday} {shortdate}",
        "x": 640,
        "y": 696,
        "size": 23,
        "color": "$textDim",
        "align": "center"
      }
    ]
  },
  "buttons": {
    "pills": false,
    "corners": false,
    "items": [
      {
        "action": "settings",
        "x": 112,
        "y": 640,
        "size": 108,
        "shape": "circle",
        "background": "$background",
        "color": "$accent",
        "ring": "$textDim/70",
        "ringWidth": 4,
        "text": "nx2",
        "textSize": 30,
        "shadow": true
      },
      {
        "action": "transfer",
        "x": 1168,
        "y": 640,
        "size": 108,
        "shape": "circle",
        "background": "$background",
        "color": "$accent",
        "ring": "$textDim/70",
        "ringWidth": 4,
        "icon": "mail",
        "shadow": true
      },
      {
        "action": "shelf",
        "x": 228,
        "y": 684,
        "size": 42,
        "background": "$background",
        "color": "$textDim",
        "icon": "shelf",
        "ring": "$textDim/48",
        "ringWidth": 2
      },
      {
        "action": "views",
        "x": 284,
        "y": 684,
        "size": 42,
        "background": "$background",
        "color": "$textDim",
        "icon": "search",
        "ring": "$textDim/48",
        "ringWidth": 2
      },
      {
        "action": "source",
        "x": 346,
        "y": 684,
        "w": 60,
        "h": 36,
        "shape": "rounded",
        "background": "$background",
        "color": "$textDim",
        "text": "{source}",
        "textSize": 16,
        "ring": "$textDim/48",
        "ringWidth": 2
      },
      {
        "action": "start_settings",
        "x": 934,
        "y": 684,
        "size": 42,
        "background": "$background",
        "color": "$textDim",
        "icon": "check",
        "ring": "$textDim/48",
        "ringWidth": 2
      },
      {
        "action": "options",
        "x": 996,
        "y": 684,
        "size": 42,
        "background": "$background",
        "color": "$textDim",
        "icon": "info",
        "ring": "$textDim/48",
        "ringWidth": 2
      },
      {
        "action": "exit",
        "x": 1052,
        "y": 684,
        "size": 42,
        "background": "$background",
        "color": "$textDim",
        "icon": "power",
        "ring": "$textDim/48",
        "ringWidth": 2
      },
      {
        "action": "page_prev",
        "x": 38,
        "y": 270,
        "size": 56,
        "background": "#FFFFFF00",
        "color": "$accent",
        "icon": "left",
        "shadow": false
      },
      {
        "action": "page_next",
        "x": 1242,
        "y": 270,
        "size": 56,
        "background": "#FFFFFF00",
        "color": "$accent",
        "icon": "right",
        "shadow": false
      }
    ]
  },
  "cursor": {
    "shape": "hand",
    "size": 72,
    "player": true,
    "playerText": "P1",
    "playerColor": "$accent"
  },
  "launch": {
    "screen": "banner",
    "intro": "fade",
    "seconds": 1.0,
    "backdrop": "#000000",
    "frameTop": "$background",
    "frameBottom": "$background2",
    "border": "$textDim/60",
    "bar": "$panel",
    "button": "$background",
    "buttonText": "$text",
    "ring": "$accent",
    "text": "$text",
    "textDim": "$textDim"
  }
}
)NX2STYLE",
     R"NX2STYLE(// Channels (nx2-flow's own style): Four by three channels in thin light frames on white pinstripes, a curved bar with the clock and two round buttons: in the manner of a well-known home console's menu of 2006.

// An arranged style's places (style.json's "arrange"): pages side by side, each a grid; a place's middle on the screen.
function placeOf(ctx, i, cellW, cellH, top) {
  var cols = ctx.pageColumns, pp = cols * ctx.pageRows;
  var page = Math.floor(i / pp), k = i % pp, r = Math.floor(k / cols), c = k % cols;
  var x = (ctx.screenWidth - cols * cellW) / 2 + cellW / 2 + c * cellW + (page - ctx.page) * ctx.screenWidth;
  return { x: x, y: top + cellH / 2 + r * cellH, page: page };
}

// A soft shadow under a channel: two faint plates, a little lower than it.
function shadow(out, x, y, h, aspect, z) {
  out.push({ empty: true, place: -1, x: x, y: y + 3, h: h, aspect: aspect, plate: { pad: 6, radius: 24, top: '#00000010', bottom: '#00000016' }, z: z });
  out.push({ empty: true, place: -1, x: x, y: y + 6, h: h, aspect: aspect, plate: { pad: 9, radius: 27, top: '#00000006', bottom: '#0000000C' }, z: z });
}

// Channels: pages of four by three channels. Each is a wide channel in a thin light frame with the game's picture filling it
// (its middle, "crop"); an empty place is a pale bare channel. Hold A on a game to move it to another place (another page
// too: past the edge).
function layout(ctx) {
  var out = [];
  if (!ctx.slots) return out;
  var cellW = 272, cellH = 156, th = 132, top = 32, wide = 1.85;
  var frame = { pad: 4, radius: 21, top: '$textDim/5A', bottom: '$textDim/7C' };
  for (var i = 0; i < ctx.slots.length; i++) {
    var p = placeOf(ctx, i, cellW, cellH, top);
    if (p.x < -cellW || p.x > ctx.screenWidth + cellW) continue;
    var g = ctx.slots[i], sel = i === ctx.selectedSlot;
    if (g < 0) {
      out.push({ empty: true, place: -1, slot: i, x: p.x, y: p.y, h: th, aspect: wide,
                 plate: { pad: 4, radius: 21, top: '$textDim/2A', bottom: '$textDim/38' }, outline: sel && ctx.carrying < 0, z: 0 });
      continue;
    }
    var grow = sel && ctx.carrying < 0 ? 1.05 : 1;
    shadow(out, p.x, p.y, th * grow, wide, sel ? 9 : -1);
    out.push({ place: g, slot: i, x: p.x, y: p.y, h: th * grow, aspect: wide, depth: 0.01, plain: true, radius: 0.13, art: 'icon',
               crop: true, reflect: false, gloss: 0.14, outline: sel && ctx.carrying < 0, plate: frame, z: sel ? 10 : 0 });
  }
  if (ctx.carrying >= 0) {
    // the channel being moved, held above the place it would go to
    var q = placeOf(ctx, ctx.selectedSlot, cellW, cellH, top);
    var qy = q.y - 12 + 4 * Math.sin(ctx.time * 5);
    shadow(out, q.x, qy + 8, th * 1.1, wide, 99);
    out.push({ place: ctx.carrying, x: q.x, y: qy, h: th * 1.1, aspect: wide, depth: 0.01,
               plain: true, radius: 0.13, art: 'icon', crop: true, reflect: false, gloss: 0.14, outline: true, plate: frame, z: 100 });
  }
  return out;
}
)NX2STYLE"},
    {"waves",
     R"NX2STYLE({
  "name": "Waves",
  "author": "nx2-flow",
  "description": "A vertical list over a deep blue gradient and slow ribbons of light.",
  "endless": false,
  "navigation": {
    "type": "vertical"
  },
  "theme": "dark",
  "palette": {
    "background": "#0A2463",
    "background2": "#2464C8",
    "accent": "#FFFFFF",
    "text": "#FFFFFF",
    "textDim": "#B4CAEC",
    "panel": "#123A86"
  },
  "colors": {
    "background": "$background",
    "wall": "$background",
    "horizon": "$background2",
    "text": "$text",
    "textDim": "$textDim",
    "accent": "$accent",
    "focus": "$accent",
    "onAccent": "$background",
    "surface": "$panel",
    "surfaceHi": "$panel/C8",
    "badge": "$text/2C",
    "line": "$text/30",
    "hintBar": "$background"
  },
  "background": [
    {
      "type": "gradient",
      "top": "$background",
      "bottom": "$background2",
      "from": 0,
      "to": 0.6
    },
    {
      "type": "gradient",
      "top": "$background2",
      "bottom": "$background",
      "from": 0.6,
      "to": 1
    },
    {
      "type": "selected",
      "alpha": 0.4,
      "fit": "cover",
      "images": "/nx2-flow/backgrounds",
      "fallback": "none"
    },
    {
      "type": "waves",
      "color": "$accent/26",
      "count": 3,
      "y": 0.6,
      "amplitude": 46,
      "wavelength": 1150,
      "speed": 0.22,
      "thickness": 170
    },
    {
      "type": "waves",
      "color": "$accent/60",
      "count": 4,
      "y": 0.61,
      "amplitude": 52,
      "wavelength": 1300,
      "speed": 0.3,
      "thickness": 7
    },
    {
      "type": "particles",
      "color": "$accent",
      "count": 28,
      "size": [
        0.8,
        1.8
      ],
      "speed": 3,
      "alpha": 0.35
    }
  ],
  "cover": {
    "reflection": false,
    "float": false,
    "case": false,
    "outline": "$accent"
  },
  "text": {
    "header": false,
    "host": false,
    "counter": false,
    "title": false,
    "subtitle": false,
    "clock": false,
    "shadow": "#00000050",
    "texts": [
      {
        "text": "{shortdate}   {time}",
        "x": 1232,
        "y": 52,
        "size": 21,
        "align": "right",
        "color": "$text"
      }
    ]
  },
  "buttons": {
    "pills": [
      {
        "action": "play",
        "label": "Start"
      },
      {
        "action": "options",
        "label": "Options"
      },
      {
        "action": "shelf",
        "label": "Style"
      }
    ],
    "corners": false,
    "items": [
      {
        "action": "settings",
        "x": 1170,
        "y": 667,
        "size": 38,
        "shape": "circle",
        "background": "$panel/C8",
        "color": "$text",
        "icon": "gear",
        "shadow": false
      },
      {
        "action": "exit",
        "x": 1218,
        "y": 667,
        "size": 38,
        "shape": "circle",
        "background": "$panel/C8",
        "color": "$text",
        "icon": "power",
        "shadow": false
      }
    ]
  },
  "launch": {
    "screen": "intro",
    "intro": "waves",
    "seconds": 1.8
  }
}
)NX2STYLE",
     R"NX2STYLE(// Waves (nx2-flow's own style): A list down the screen over a slowly waving ribbon of light: in the manner of a well-known console's menu of 2006.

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
)NX2STYLE"},
    {"tiles",
     R"NX2STYLE({
  "name": "Tiles",
  "author": "nx2-flow",
  "description": "A row of square tiles over the selected game's picture, deep blue.",
  "endless": false,
  "navigation": {
    "type": "line",
    "select": "start"
  },
  "theme": "dark",
  "palette": {
    "background": "#081634",
    "background2": "#153A7A",
    "accent": "#FFFFFF",
    "text": "#FFFFFF",
    "textDim": "#A8BAD8",
    "panel": "#16294C"
  },
  "colors": {
    "background": "$background",
    "wall": "$background",
    "horizon": "$background2",
    "text": "$text",
    "textDim": "$textDim",
    "accent": "$accent",
    "focus": "$accent",
    "onAccent": "$background",
    "surface": "$panel",
    "surfaceHi": "$panel/D0",
    "badge": "$text/2C",
    "line": "$text/30",
    "hintBar": "$background"
  },
  "background": [
    {
      "type": "gradient",
      "top": "$background",
      "bottom": "$background2",
      "from": 0,
      "to": 1
    },
    {
      "type": "selected",
      "alpha": 0.6,
      "y": 0.35,
      "fit": "cover",
      "images": "/nx2-flow/backgrounds",
      "fallback": "cover"
    },
    {
      "type": "gradient",
      "top": "$background/B0",
      "bottom": "$background/00",
      "from": 0,
      "to": 0.2
    },
    {
      "type": "gradient",
      "top": "$background/30",
      "bottom": "$background/F2",
      "from": 0.3,
      "to": 0.82
    },
    {
      "type": "gradient",
      "top": "$background/F2",
      "bottom": "$background2",
      "from": 0.82,
      "to": 1
    },
    {
      "type": "waves",
      "color": "$accent/1E",
      "count": 3,
      "y": 0.8,
      "amplitude": 30,
      "wavelength": 900,
      "speed": 0.25,
      "thickness": 90
    },
    {
      "type": "waves",
      "color": "$accent/48",
      "count": 2,
      "y": 0.8,
      "amplitude": 36,
      "wavelength": 1100,
      "speed": 0.3,
      "thickness": 5
    },
    {
      "type": "particles",
      "color": "$accent",
      "count": 22,
      "size": [
        0.8,
        1.8
      ],
      "speed": 5,
      "alpha": 0.3
    }
  ],
  "cover": {
    "reflection": false,
    "float": false,
    "case": false,
    "outline": "$accent"
  },
  "text": {
    "header": false,
    "host": false,
    "counter": false,
    "title": false,
    "subtitle": false,
    "clock": false,
    "shadow": "#00000070",
    "texts": [
      {
        "text": "{time}",
        "x": 1152,
        "y": 72,
        "size": 24,
        "align": "right",
        "color": "$text"
      }
    ]
  },
  "buttons": {
    "pills": [
      {
        "action": "play",
        "label": "Start"
      },
      {
        "action": "flip",
        "label": "Flip"
      },
      {
        "action": "options",
        "label": "Options"
      },
      {
        "action": "shelf",
        "label": "Style"
      }
    ],
    "corners": false,
    "items": [
      {
        "action": "settings",
        "x": 150,
        "y": 64,
        "size": 44,
        "shape": "circle",
        "background": "$text/00",
        "color": "$textDim",
        "icon": "gear",
        "shadow": false
      },
      {
        "action": "transfer",
        "x": 206,
        "y": 64,
        "size": 44,
        "shape": "circle",
        "background": "$text/00",
        "color": "$textDim",
        "icon": "link",
        "shadow": false
      },
      {
        "action": "exit",
        "x": 1206,
        "y": 64,
        "size": 44,
        "shape": "circle",
        "background": "$text/00",
        "color": "$textDim",
        "icon": "power",
        "shadow": false
      }
    ]
  },
  "launch": {
    "screen": "intro",
    "intro": "hero",
    "seconds": 1.6
  }
}
)NX2STYLE",
     R"NX2STYLE(// Tiles (nx2-flow's own style): A row of square tiles over the selected game's own picture: in the manner of a well-known console's menu of 2013.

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
)NX2STYLE"},
    {"glass",
     R"NX2STYLE({
  "folders": true,
  "name": "Glass",
  "author": "nx2-flow",
  "description": "Five by three tiles in frames of real glass over soft colour, a white glass bar at the top and a dock of round buttons: in the manner of a well-known console's menu of 2012.",
  "endless": false,
  "arrange": {
    "columns": 5,
    "rows": 3
  },
  "theme": "light",
  "palette": {
    "background": "#F8FAFC",
    "background2": "#E4E9F0",
    "accent": "#1FB2EE",
    "text": "#353D46",
    "textDim": "#76808B",
    "panel": "#FFFFFF",
    "rose": "#FFC2DD",
    "lilac": "#C8B9FF",
    "mint": "#A4EED6"
  },
  "colors": {
    "background": "$background",
    "surface": "$panel",
    "surfaceHi": "#FFFFFF",
    "accent": "$accent",
    "focus": "$accent",
    "text": "$text",
    "textDim": "$textDim",
    "badge": "$textDim/40",
    "line": "$textDim/50",
    "hintBar": "$background2"
  },
  "glass": {
    "blur": 24,
    "tint": "#FFFFFF40",
    "edge": "#FFFFFFE0",
    "edgeWidth": 1.5,
    "shine": 0.45,
    "saturation": 1.4,
    "plates": false,
    "panels": false,
    "buttons": false
  },
  "background": [
    {
      "type": "gradient",
      "top": "$background",
      "bottom": "$background2",
      "from": 0,
      "to": 1
    },
    {
      "type": "glow",
      "color": "$accent",
      "x": 0.14,
      "y": 0.3,
      "radius": 526,
      "alpha": 0.24
    },
    {
      "type": "glow",
      "color": "$rose",
      "x": 0.86,
      "y": 0.24,
      "radius": 481,
      "alpha": 0.34
    },
    {
      "type": "glow",
      "color": "$lilac",
      "x": 0.66,
      "y": 0.84,
      "radius": 582,
      "alpha": 0.31
    },
    {
      "type": "glow",
      "color": "$mint",
      "x": 0.24,
      "y": 0.88,
      "radius": 448,
      "alpha": 0.31
    },
    {
      "type": "waves",
      "color": "#FFFFFF",
      "count": 3,
      "y": 0.56,
      "amplitude": 46,
      "wavelength": 960,
      "speed": 0.35,
      "thickness": 130,
      "alpha": 0.6
    }
  ],
  "panels": [
    {
      "type": "box",
      "x": 0,
      "y": 0,
      "w": 1280,
      "h": 64,
      "radius": 0,
      "top": "$panel/D0",
      "bottom": "$panel/B8",
      "glass": true,
      "shadow": true
    },
    {
      "type": "box",
      "x": 222,
      "y": 622,
      "w": 836,
      "h": 84,
      "radius": 42,
      "top": "$panel/78",
      "bottom": "$panel/50",
      "glass": true,
      "shadow": true
    }
  ],
  "cover": {
    "reflection": false,
    "float": false,
    "case": false,
    "outline": "$accent"
  },
  "text": {
    "header": false,
    "host": false,
    "counter": false,
    "battery": {
      "show": true,
      "x": 1176,
      "y": 41,
      "size": 16
    },
    "title": {
      "show": true,
      "y": 41,
      "size": 24,
      "color": "$text"
    },
    "subtitle": false,
    "folder": {
      "x": 84,
      "y": 10,
      "size": 22
    },
    "texts": [
      {
        "text": "{time}",
        "x": 1156,
        "y": 41,
        "size": 21,
        "color": "$textDim",
        "align": "right"
      }
    ]
  },
  "buttons": {
    "pills": false,
    "corners": false,
    "items": [
      {
        "action": "views",
        "x": 40,
        "y": 32,
        "size": 44,
        "background": "$panel",
        "color": "$textDim",
        "icon": "user",
        "ring": "$textDim/40",
        "ringWidth": 2,
        "shadow": true
      },
      {
        "action": "options",
        "x": 290,
        "y": 664,
        "size": 60,
        "background": "$panel",
        "color": "$textDim",
        "icon": "info",
        "ring": "$textDim/30",
        "ringWidth": 2,
        "shadow": true
      },
      {
        "action": "start_settings",
        "x": 390,
        "y": 664,
        "size": 60,
        "background": "$panel",
        "color": "$textDim",
        "icon": "check",
        "ring": "$textDim/30",
        "ringWidth": 2,
        "shadow": true
      },
      {
        "action": "views",
        "x": 490,
        "y": 664,
        "size": 60,
        "background": "$panel",
        "color": "$textDim",
        "icon": "search",
        "ring": "$textDim/30",
        "ringWidth": 2,
        "shadow": true
      },
      {
        "action": "shelf",
        "x": 590,
        "y": 664,
        "size": 60,
        "background": "$panel",
        "color": "$textDim",
        "icon": "shelf",
        "ring": "$textDim/30",
        "ringWidth": 2,
        "shadow": true
      },
      {
        "action": "transfer",
        "x": 690,
        "y": 664,
        "size": 60,
        "background": "$panel",
        "color": "$textDim",
        "icon": "link",
        "ring": "$textDim/30",
        "ringWidth": 2,
        "shadow": true
      },
      {
        "action": "dump",
        "x": 790,
        "y": 664,
        "size": 60,
        "background": "$panel",
        "color": "$textDim",
        "icon": "refresh",
        "ring": "$textDim/30",
        "ringWidth": 2,
        "shadow": true
      },
      {
        "action": "settings",
        "x": 890,
        "y": 664,
        "size": 60,
        "background": "$panel",
        "color": "$textDim",
        "icon": "gear",
        "ring": "$textDim/30",
        "ringWidth": 2,
        "shadow": true
      },
      {
        "action": "exit",
        "x": 990,
        "y": 664,
        "size": 60,
        "background": "$panel",
        "color": "$textDim",
        "icon": "power",
        "ring": "$textDim/30",
        "ringWidth": 2,
        "shadow": true
      },
      {
        "action": "page_prev",
        "x": 92,
        "y": 330,
        "size": 48,
        "background": "#FFFFFF00",
        "color": "$textDim",
        "icon": "left",
        "shadow": false
      },
      {
        "action": "page_next",
        "x": 1188,
        "y": 330,
        "size": 48,
        "background": "#FFFFFF00",
        "color": "$textDim",
        "icon": "right",
        "shadow": false
      }
    ]
  },
  "cursor": {
    "shape": "hand",
    "size": 64,
    "player": true,
    "playerText": "P1",
    "playerColor": "$accent"
  },
  "launch": {
    "screen": "banner",
    "intro": "fade",
    "seconds": 1.0,
    "frameTop": "$background",
    "frameBottom": "$background2",
    "border": "$textDim/50",
    "bar": "$background2",
    "button": "$panel",
    "buttonText": "$text",
    "ring": "$accent",
    "text": "$text",
    "textDim": "$textDim"
  }
}
)NX2STYLE",
     R"NX2STYLE(// Glass (nx2-flow's own style): Five by three tiles, each in a frame of real glass over soft pastel light, a white glass bar at the top and a glass dock of round buttons below: in the manner of a well-known console's menu of 2012.

// An arranged style's places (style.json's "arrange"): pages side by side, each a grid; a place's middle on the screen.
function placeOf(ctx, i, cellW, cellH, top) {
  var cols = ctx.pageColumns, pp = cols * ctx.pageRows;
  var page = Math.floor(i / pp), k = i % pp, r = Math.floor(k / cols), c = k % cols;
  var x = (ctx.screenWidth - cols * cellW) / 2 + cellW / 2 + c * cellW + (page - ctx.page) * ctx.screenWidth;
  return { x: x, y: top + cellH / 2 + r * cellH, page: page };
}
// A dot for each page under the grid, the page shown in the accent.
function pageDots(ctx, out, y, color, colorOn) {
  var pp = ctx.pageColumns * ctx.pageRows, pages = Math.ceil(ctx.slots.length / pp), cur = Math.round(ctx.page);
  for (var p = 0; p < pages; p++) {
    var c = p === cur ? colorOn : color;
    out.push({ empty: true, place: -1, x: ctx.screenWidth / 2 + (p - (pages - 1) / 2) * 22, y: y, h: 8, aspect: 1,
               plate: { pad: 2, radius: 6, top: c, bottom: c }, z: 50 });
  }
}

// Glass: pages of five by three tiles. Each is the game's picture in a frame of glass (the soft light behind it seen blurred
// through it); an empty place is a bare pane. The grid is as wide as the dock under it. Hold A on a game to move it to
// another place (another page too: past the edge).
function layout(ctx) {
  var out = [];
  if (!ctx.slots) return out;
  var cell = 172, th = 128, top = 72;
  var pane = { pad: 10, radius: 27, top: '$panel/66', bottom: '$panel/30', glass: true };
  var bare = { pad: 10, radius: 27, top: '$panel/40', bottom: '$panel/18', glass: true };
  for (var i = 0; i < ctx.slots.length; i++) {
    var p = placeOf(ctx, i, cell, cell, top);
    if (p.x < -cell || p.x > ctx.screenWidth + cell) continue;
    var g = ctx.slots[i], sel = i === ctx.selectedSlot;
    if (g < 0) {
      out.push({ empty: true, place: -1, slot: i, x: p.x, y: p.y, h: th, aspect: 1, plate: bare, outline: sel && ctx.carrying < 0, z: 0 });
      continue;
    }
    var grow = sel && ctx.carrying < 0 ? 1.07 : 1;
    // (a soft shadow: two faint plates, a little lower)
    out.push({ empty: true, place: -1, x: p.x, y: p.y + 4, h: th * grow, aspect: 1,
               plate: { pad: 11, radius: 28, top: '#2A3A5000', bottom: '#2A3A5012' }, z: sel ? 9 : -1 });
    out.push({ empty: true, place: -1, x: p.x, y: p.y + 8, h: th * grow, aspect: 1,
               plate: { pad: 14, radius: 31, top: '#2A3A5000', bottom: '#2A3A500A' }, z: sel ? 9 : -1 });
    out.push({ place: g, slot: i, x: p.x, y: p.y, h: th * grow, aspect: 1, depth: 0.02, plain: true, radius: 0.13, crop: true,
               art: 'icon', reflect: false, gloss: 0.3, outline: sel && ctx.carrying < 0, plate: pane, z: sel ? 10 : 0 });
  }
  if (ctx.carrying >= 0) {
    var q = placeOf(ctx, ctx.selectedSlot, cell, cell, top);
    out.push({ place: ctx.carrying, x: q.x, y: q.y - 12 + 4 * Math.sin(ctx.time * 5), h: th * 1.12, aspect: 1, depth: 0.02,
               plain: true, radius: 0.13, crop: true, art: 'icon', reflect: false, gloss: 0.3, outline: true, plate: pane, z: 100 });
  }
  pageDots(ctx, out, 600, '$textDim/60', '$accent');
  return out;
}
)NX2STYLE"},
    {"pastel",
     R"NX2STYLE({
  "folders": true,
  "name": "Pastel",
  "author": "nx2-flow",
  "description": "Five by three tiles in soft white frames over pastel light, the time, battery and title on frosted glass, the buttons down both sides.",
  "endless": false,
  "arrange": {
    "columns": 5,
    "rows": 3
  },
  "theme": "light",
  "palette": {
    "background": "#F7F4FB",
    "background2": "#E7E9F8",
    "accent": "#6C7BF0",
    "text": "#33364A",
    "textDim": "#777B93",
    "panel": "#FFFFFF",
    "rose": "#FFB3CF",
    "sky": "#A9CCFF",
    "peach": "#FFD3AE",
    "mint": "#A6E8CC",
    "pink": "#E8679A",
    "green": "#2FAE7C"
  },
  "colors": {
    "background": "$background",
    "surface": "$panel",
    "surfaceHi": "#FFFFFF",
    "accent": "$accent",
    "focus": "$accent",
    "text": "$text",
    "textDim": "$textDim",
    "badge": "$textDim/40",
    "line": "$textDim/50",
    "hintBar": "$background"
  },
  "glass": {
    "blur": 20,
    "tint": "#FFFFFF60",
    "edge": "#FFFFFFE6",
    "edgeWidth": 1.5,
    "shine": 0.3,
    "saturation": 1.3
  },
  "background": [
    {
      "type": "gradient",
      "top": "$background",
      "bottom": "$background2",
      "from": 0,
      "to": 1
    },
    {
      "type": "glow",
      "color": "$rose",
      "x": 0.08,
      "y": 0.12,
      "radius": 420,
      "alpha": 0.29
    },
    {
      "type": "glow",
      "color": "$peach",
      "x": 0.62,
      "y": 0.02,
      "radius": 320,
      "alpha": 0.23
    },
    {
      "type": "glow",
      "color": "$sky",
      "x": 0.94,
      "y": 0.72,
      "radius": 460,
      "alpha": 0.29
    },
    {
      "type": "glow",
      "color": "$mint",
      "x": 0.18,
      "y": 0.96,
      "radius": 360,
      "alpha": 0.26
    },
    {
      "type": "shapes",
      "color": "$panel",
      "count": 16,
      "size": [
        30,
        90
      ],
      "speed": 5,
      "alpha": 0.5
    }
  ],
  "cover": {
    "reflection": false,
    "float": false,
    "case": false,
    "outline": "$accent"
  },
  "text": {
    "header": false,
    "host": false,
    "counter": false,
    "title": false,
    "subtitle": false,
    "folder": {
      "x": 196,
      "y": 20,
      "size": 24,
      "background": "$panel/D8"
    },
    "texts": [
      {
        "text": "{time}",
        "x": 99,
        "y": 48,
        "size": 26,
        "align": "center",
        "color": "$text"
      },
      {
        "text": "{weekday} {shortdate}",
        "x": 99,
        "y": 67,
        "size": 13,
        "align": "center",
        "color": "$textDim"
      },
      {
        "text": "{battery}",
        "x": 1181,
        "y": 66,
        "size": 14,
        "align": "center",
        "color": "$textDim"
      },
      {
        "text": "{title}",
        "y": 653,
        "size": 22,
        "color": "$text"
      }
    ]
  },
  "panels": [
    {
      "x": 24,
      "y": 14,
      "w": 150,
      "h": 64,
      "radius": 20,
      "top": "$panel/C0",
      "bottom": "$panel/98",
      "glass": true,
      "shadow": true
    },
    {
      "type": "battery",
      "x": 1106,
      "y": 14,
      "w": 150,
      "h": 64,
      "radius": 20,
      "top": "$panel/C0",
      "bottom": "$panel/98",
      "glass": true,
      "shadow": true
    },
    {
      "x": 400,
      "y": 622,
      "w": 480,
      "h": 46,
      "radius": 23,
      "top": "$panel/C8",
      "bottom": "$panel/A0",
      "glass": true,
      "shadow": true
    }
  ],
  "buttons": {
    "pills": false,
    "corners": false,
    "sides": true,
    "items": [
      {
        "action": "style",
        "icon": "shelf",
        "x": 54,
        "y": 262,
        "size": 66,
        "shape": "rounded",
        "background": "$panel",
        "color": "$accent"
      },
      {
        "action": "options",
        "icon": "info",
        "x": 54,
        "y": 352,
        "size": 66,
        "shape": "rounded",
        "background": "$panel",
        "color": "$textDim"
      },
      {
        "action": "settings",
        "icon": "gear",
        "x": 54,
        "y": 442,
        "size": 66,
        "shape": "rounded",
        "background": "$panel",
        "color": "$textDim"
      },
      {
        "action": "transfer",
        "icon": "link",
        "x": 1226,
        "y": 262,
        "size": 66,
        "shape": "rounded",
        "background": "$panel",
        "color": "$pink"
      },
      {
        "action": "exit",
        "icon": "power",
        "x": 1226,
        "y": 352,
        "size": 66,
        "shape": "rounded",
        "background": "$panel",
        "color": "$textDim"
      },
      {
        "action": "start_settings",
        "icon": "check",
        "x": 1226,
        "y": 442,
        "size": 66,
        "shape": "rounded",
        "background": "$panel",
        "color": "$green"
      }
    ]
  },
  "cursor": {
    "shape": "hand",
    "size": 64,
    "player": true,
    "playerText": "P1",
    "playerColor": "$accent"
  },
  "launch": {
    "screen": "banner",
    "intro": "zoom",
    "seconds": 1.0,
    "frameTop": "#FFF7FB",
    "frameBottom": "#EEDDF0",
    "border": "$textDim/40",
    "bar": "$background2",
    "button": "$panel",
    "buttonText": "$text",
    "ring": "$accent",
    "text": "$text",
    "textDim": "$textDim"
  }
}
)NX2STYLE",
     R"NX2STYLE(// Pastel (nx2-flow's own style): Light tiles in soft white frames on pages over pastel light, soft shapes drifting behind, the buttons down both sides and the time, battery and title on frosted glass: a style that places its own buttons and boxes (style.json's panels and buttons.items).

// An arranged style's places (style.json's "arrange"): pages side by side, each a grid; a place's middle on the screen.
function placeOf(ctx, i, cellW, cellH, top) {
  var cols = ctx.pageColumns, pp = cols * ctx.pageRows;
  var page = Math.floor(i / pp), k = i % pp, r = Math.floor(k / cols), c = k % cols;
  var x = (ctx.screenWidth - cols * cellW) / 2 + cellW / 2 + c * cellW + (page - ctx.page) * ctx.screenWidth;
  return { x: x, y: top + cellH / 2 + r * cellH, page: page };
}
// A dot for each page under the grid, the page shown in the accent.
function pageDots(ctx, out, y, color, colorOn) {
  var pp = ctx.pageColumns * ctx.pageRows, pages = Math.ceil(ctx.slots.length / pp), cur = Math.round(ctx.page);
  for (var p = 0; p < pages; p++) {
    var c = p === cur ? colorOn : color;
    out.push({ empty: true, place: -1, x: ctx.screenWidth / 2 + (p - (pages - 1) / 2) * 22, y: y, h: 8, aspect: 1,
               plate: { pad: 2, radius: 6, top: c, bottom: c }, z: 50 });
  }
}

// Pastel: pages of five by three tiles in soft white frames, each with a faint shadow; empty places stay as frosted frames;
// dots for the pages. Hold A on a game to move it (another page too: past the edge).
function layout(ctx) {
  var out = [];
  if (!ctx.slots) return out;
  var cell = 168, th = 132, top = 98;
  var frame = { pad: 8, radius: 29, top: '$panel', bottom: '$panel/E8' };
  for (var i = 0; i < ctx.slots.length; i++) {
    var p = placeOf(ctx, i, cell, cell, top);
    if (p.x < -cell || p.x > ctx.screenWidth + cell) continue;
    var g = ctx.slots[i], sel = i === ctx.selectedSlot;
    if (g < 0) {
      out.push({ empty: true, place: -1, slot: i, x: p.x, y: p.y, h: th, aspect: 1,
                 plate: { pad: 8, radius: 29, top: '$panel/5C', bottom: '$panel/30', glass: true }, outline: sel && ctx.carrying < 0, z: 0 });
      continue;
    }
    var grow = sel && ctx.carrying < 0 ? 1.06 : 1;
    // (a soft shadow: two faint plates, a little lower)
    out.push({ empty: true, place: -1, x: p.x, y: p.y + 4, h: th * grow, aspect: 1,
               plate: { pad: 9, radius: 30, top: '#4A4F8A00', bottom: '#4A4F8A16' }, z: sel ? 9 : -1 });
    out.push({ empty: true, place: -1, x: p.x, y: p.y + 8, h: th * grow, aspect: 1,
               plate: { pad: 12, radius: 33, top: '#4A4F8A00', bottom: '#4A4F8A0C' }, z: sel ? 9 : -1 });
    out.push({ place: g, slot: i, x: p.x, y: p.y, h: th * grow, aspect: 1, depth: 0, plain: true, radius: 0.16, art: 'icon', reflect: false,
               outline: sel && ctx.carrying < 0, plate: frame, z: sel ? 10 : 0 });
  }
  if (ctx.carrying >= 0) {
    var q = placeOf(ctx, ctx.selectedSlot, cell, cell, top);
    out.push({ place: ctx.carrying, x: q.x, y: q.y - 10 + 4 * Math.sin(ctx.time * 5), h: th * 1.1, aspect: 1, depth: 0,
               plain: true, radius: 0.16, art: 'icon', reflect: false, outline: true, plate: frame, z: 100 });
  }
  pageDots(ctx, out, 694, '$textDim/50', '$accent');
  return out;
}
)NX2STYLE"},
    {"home",
     R"NX2STYLE({
  "name": "Home",
  "author": "nx2-flow",
  "description": "One row of large square tiles on flat charcoal, a bright ring round the chosen one and its name over it, round buttons under them: in the manner of a well-known hybrid console's home screen of 2017.",
  "endless": false,
  "navigation": {
    "type": "line",
    "select": "start"
  },
  "theme": "dark",
  "palette": {
    "background": "#2D2E30",
    "background2": "#28292B",
    "accent": "#1FC6EE",
    "text": "#F2F3F5",
    "textDim": "#A4A7AD",
    "panel": "#45474B",
    "avatar": "#F0A23A",
    "red": "#F2605C",
    "orange": "#F6A53C",
    "green": "#5CC883"
  },
  "colors": {
    "background": "$background",
    "surface": "$panel",
    "surfaceHi": "#53565B",
    "accent": "$accent",
    "focus": "$accent",
    "text": "$text",
    "textDim": "$textDim",
    "badge": "#5A5D62",
    "line": "$textDim/40",
    "hintBar": "$background2",
    "wall": "$background",
    "horizon": "$background",
    "floorNear": "$background2",
    "floorFar": "$background2"
  },
  "background": [
    {
      "type": "gradient",
      "top": "$background",
      "bottom": "$background2",
      "from": 0,
      "to": 1
    }
  ],
  "panels": [
    {
      "type": "box",
      "x": 32,
      "y": 642,
      "w": 1216,
      "h": 1,
      "radius": 0,
      "color": "$textDim/48"
    }
  ],
  "cover": {
    "reflection": false,
    "float": false,
    "case": false,
    "outline": "$accent"
  },
  "text": {
    "header": false,
    "host": false,
    "counter": false,
    "title": false,
    "subtitle": false,
    "clock": {
      "show": true,
      "x": 1062,
      "y": 56,
      "size": 22,
      "color": "$text"
    },
    "battery": {
      "show": true,
      "x": 1146,
      "y": 55,
      "size": 18
    }
  },
  "buttons": {
    "pills": false,
    "corners": false,
    "startHint": true,
    "items": [
      {
        "action": "views",
        "x": 64,
        "y": 48,
        "size": 54,
        "background": "$avatar",
        "color": "#FFFFFF",
        "icon": "user",
        "ring": "$text",
        "ringWidth": 3,
        "shadow": false
      },
      {
        "action": "options",
        "x": 400,
        "y": 500,
        "size": 68,
        "background": "$panel",
        "color": "$accent",
        "icon": "info",
        "shadow": false
      },
      {
        "action": "transfer",
        "x": 496,
        "y": 500,
        "size": 68,
        "background": "$panel",
        "color": "$orange",
        "icon": "link",
        "shadow": false
      },
      {
        "action": "style",
        "x": 592,
        "y": 500,
        "size": 68,
        "background": "$panel",
        "color": "$red",
        "icon": "shelf",
        "shadow": false
      },
      {
        "action": "start_settings",
        "x": 688,
        "y": 500,
        "size": 68,
        "background": "$panel",
        "color": "$green",
        "icon": "check",
        "shadow": false
      },
      {
        "action": "settings",
        "x": 784,
        "y": 500,
        "size": 68,
        "background": "$panel",
        "color": "$text",
        "icon": "gear",
        "shadow": false
      },
      {
        "action": "exit",
        "x": 880,
        "y": 500,
        "size": 68,
        "background": "$panel",
        "color": "$text",
        "icon": "power",
        "shadow": false
      }
    ]
  },
  "launch": {
    "screen": "intro",
    "intro": "zoom",
    "seconds": 0.9
  }
}
)NX2STYLE",
     R"NX2STYLE(// Home (nx2-flow's own style): One row of large square tiles on flat charcoal, a bright ring round the chosen one (a little apart from it) and its name over it, round buttons under them, the user at the top left and the time and the battery at the top right: in the manner of a well-known hybrid console's home screen of 2017.

// Home: one row of square tiles from the left; the chosen one moves along the first four, then the row moves on under it.
// The ring is an empty item behind the chosen tile, sliding with the selection: its plate is the background's colour (the
// gap), the ring is drawn round that. Its face is small so that the ring stays thin.
function layout(ctx) {
  var out = [], tile = 256, gap = 12, step = tile + gap, left = 112, y = 266, shown = 4, apart = 3;
  var scroll = Math.max(0, Math.min(ctx.position - (shown - 1), ctx.count - shown));
  if (ctx.count > 0) {
    var rx = left + tile / 2 + (ctx.position - scroll) * step, face = 96, pad = (tile - face) / 2 + apart;
    for (var k = 0; k < 1; k++) {
      out.push({ empty: true, place: -1, x: rx, y: y, h: face, aspect: 1, outline: true,
                 plate: { pad: pad, radius: 3, top: '$background', bottom: '$background' }, z: -1 });
    }
  }
  for (var i = 0; i < ctx.count; i++) {
    var x = left + tile / 2 + (i - scroll) * step;
    if (x < -tile || x > ctx.screenWidth + tile) continue;
    var sel = i === ctx.selected;
    out.push({ place: i, x: x, y: y, h: tile, aspect: 1, depth: 0, plain: true, radius: 0.0, art: 'icon', crop: true, reflect: false,
               z: sel ? 2 : 0,
               label: sel ? { dx: -tile / 2, dy: -tile / 2 - 18, size: 22, align: 'left', accent: true, width: tile * 2 } : undefined });
  }
  return out;
}
)NX2STYLE"},
    {"list",
     R"NX2STYLE({
  "name": "List",
  "author": "nx2-flow",
  "description": "A calm vertical list: icon, name, maker and version, the chosen line lit on a midnight backdrop.",
  "endless": false,
  "navigation": {
    "type": "vertical"
  },
  "theme": "dark",
  "palette": {
    "background": "#151624",
    "background2": "#0A0B12",
    "accent": "#9B8CFF",
    "text": "#F2F2F8",
    "textDim": "#9A9CB4",
    "panel": "#1F2134",
    "glow": "#3A7BD5",
    "badge": "#2C2F47",
    "line": "#2A2C40"
  },
  "colors": {
    "background": "$background",
    "rail": "$panel",
    "surface": "$panel",
    "surfaceHi": "$badge",
    "badge": "$badge",
    "accent": "$accent",
    "accentDim": "$accent/80",
    "focus": "$accent",
    "text": "$text",
    "textDim": "$textDim",
    "onAccent": "#14122B",
    "line": "$line",
    "hintBar": "$background",
    "wall": "$background",
    "horizon": "$background2"
  },
  "cover": {
    "reflection": false,
    "float": false,
    "case": false,
    "outline": "$accent"
  },
  "background": [
    {
      "type": "gradient",
      "top": "$background",
      "bottom": "$background2",
      "from": 0,
      "to": 1
    },
    {
      "type": "glow",
      "color": "$accent",
      "x": 0.06,
      "y": 0.0,
      "radius": 660,
      "alpha": 0.09
    },
    {
      "type": "glow",
      "color": "$glow",
      "x": 1.0,
      "y": 1.0,
      "radius": 640,
      "alpha": 0.08
    },
    {
      "type": "particles",
      "color": "#FFFFFF",
      "count": 22,
      "size": [1, 2],
      "speed": 4,
      "seed": 7,
      "alpha": 0.2
    }
  ],
  "text": {
    "header": true,
    "host": true,
    "counter": true,
    "title": false,
    "subtitle": false,
    "shadow": "#00000050"
  },
  "launch": {
    "screen": "intro",
    "intro": "fade",
    "seconds": 0.8,
    "ring": "$accent"
  }
}
)NX2STYLE",
     R"NX2STYLE(// List (nx2-flow's own style): One game a line: its icon, its name, its maker and version.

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
)NX2STYLE"},
    {"grid",
     R"NX2STYLE({
  "folders": true,
  "name": "Grid",
  "author": "nx2-flow",
  "description": "The covers as cases, six across, in a dim gallery lit warm from above; the chosen one lifted and ringed.",
  "endless": false,
  "navigation": {
    "type": "grid",
    "columns": 6
  },
  "theme": "dark",
  "palette": {
    "background": "#1C1A20",
    "background2": "#0C0B0E",
    "accent": "#FFB453",
    "text": "#F7F3EC",
    "textDim": "#A8A096",
    "panel": "#26232B",
    "glow": "#FF8A3D",
    "glow2": "#5A6BD8",
    "badge": "#36323C",
    "line": "#34303A"
  },
  "colors": {
    "background": "$background",
    "rail": "$panel",
    "surface": "$panel",
    "surfaceHi": "$badge",
    "badge": "$badge",
    "accent": "$accent",
    "accentDim": "$accent/80",
    "focus": "$accent",
    "text": "$text",
    "textDim": "$textDim",
    "onAccent": "#241605",
    "line": "$line",
    "hintBar": "$background",
    "wall": "$background",
    "horizon": "$background2"
  },
  "background": [
    {
      "type": "gradient",
      "top": "$background",
      "bottom": "$background2",
      "from": 0,
      "to": 1
    },
    {
      "type": "gradient",
      "top": "$glow/1C",
      "bottom": "$glow/00",
      "from": 0,
      "to": 0.6
    },
    {
      "type": "glow",
      "color": "$glow",
      "x": 0.5,
      "y": -0.2,
      "radius": 640,
      "alpha": 0.06
    },
    {
      "type": "glow",
      "color": "$glow2",
      "x": 0.0,
      "y": 1.05,
      "radius": 560,
      "alpha": 0.07
    },
    {
      "type": "particles",
      "color": "$accent",
      "count": 18,
      "size": [1, 2.5],
      "speed": 5,
      "seed": 3,
      "alpha": 0.25
    }
  ],
  "cover": {
    "reflection": false,
    "float": false,
    "case": true,
    "outline": "$accent"
  },
  "text": {
    "header": true,
    "host": true,
    "counter": true,
    "title": {
      "show": true,
      "y": -110,
      "size": 24
    },
    "subtitle": {
      "show": true,
      "y": -84,
      "size": 15
    },
    "shadow": "#00000060"
  },
  "launch": {
    "screen": "intro",
    "intro": "zoom",
    "seconds": 0.8,
    "ring": "$accent"
  }
}
)NX2STYLE",
     R"NX2STYLE(// Grid (nx2-flow's own style): The covers in rows, six across.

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

// The row a grid shows first: the selected game's row kept in sight, the rows moving smoothly as it changes.
function firstRow(ctx, rows) {
  var lastRow = Math.floor((ctx.count - 1) / ctx.columns);
  var row = ctx.position / ctx.columns;
  return Math.max(0, Math.min(row - Math.floor(rows / 2), Math.max(0, lastRow - rows + 1)));
}

// Grid: six cases across, two rows in sight; each stands on a soft shadow, the chosen one lifted in a warm halo and ringed.
function layout(ctx) {
  var cols = ctx.columns, rows = 2, out = [];
  // (the halo and ring take the palette's accent; with ctx.colors.panel unused, the user's panel colour is kept off them)
  var C = ctx.colors || {};
  var accent = C.accent || '#FFB453', text = C.text || '#F7F3EC', bg = C.background || '#1C1A20', bg2 = C.background2 || '#0C0B0E';
  var ch = 212, cw = ch * 0.615, gx = 50, gy = 34;
  var gridW = cols * cw + (cols - 1) * gx;
  var x0 = (ctx.screenWidth - gridW) / 2 + cw / 2, y0 = 92 + ch / 2;
  var first = firstRow(ctx, rows);
  var ring = accent + hex2(215 + 40 * Math.sin(ctx.time * 3));
  for (var i = 0; i < ctx.count; i++) {
    var row = Math.floor(i / cols), col = i % cols;
    var y = y0 + (row - first) * (ch + gy);
    if (y < -ch || y > 600) continue;
    var sel = i === ctx.selected;
    var x = x0 + col * (cw + gx);
    var h = ch * (sel ? 1.06 : 1), lift = sel ? 8 : 0, cy = y - lift;
    if (col === 0) {
      // (the row's shelf: a lit edge, and the shade under it)
      var sy = y + ch / 2 + 4, sw = gridW + 72, at = mix(bg, bg2, sy / 720);
      out.push({ empty: true, place: -1, x: ctx.screenWidth / 2, y: sy, h: 2, aspect: 1, z: -2,
                 plate: { padX: sw / 2, padY: 0.5, radius: 1.5, top: mix(at, text, 0.2), bottom: mix(at, text, 0.1) } });
      out.push({ empty: true, place: -1, x: ctx.screenWidth / 2, y: sy + 12, h: 20, aspect: 1, z: -3,
                 plate: { padX: sw / 2 - 10, padY: 0.5, radius: 3, top: '#00000060', bottom: '#00000000' } });
    }
    // (its shadow on the shelf under it: wider and softer when lifted)
    out.push({ empty: true, place: i, x: x, y: y + ch / 2 + 7, h: 6, aspect: (cw * (sel ? 0.95 : 0.85)) / 6, z: 0,
               plate: { padX: 6, padY: 3, radius: 6, top: sel ? '#00000070' : '#00000050', bottom: '#00000000' } });
    if (sel) {
      out.push({ empty: true, place: i, x: x, y: cy, h: h, aspect: 0.615, z: 7, plate: { pad: 24, radius: 32, top: accent + '18', bottom: accent + '0A' } });
      out.push({ empty: true, place: i, x: x, y: cy, h: h, aspect: 0.615, z: 8, plate: { pad: 12, radius: 20, top: accent + '30', bottom: accent + '18' } });
      out.push({ empty: true, place: i, x: x, y: cy, h: h, aspect: 0.615, z: 9, plate: { pad: 5, radius: 11, top: ring, bottom: ring } });
    }
    out.push({ place: i, x: x, y: cy, h: h, yaw: sel ? 0.05 * Math.sin(ctx.time * 1.4) : 0, depth: 0.06,
               reflect: false, shade: sel ? 0 : 0.16, z: sel ? 10 : 1 });
  }
  return out;
}
)NX2STYLE"},
    {"cards",
     R"NX2STYLE({
  "folders": true,
  "name": "Cards",
  "author": "nx2-flow",
  "description": "Cards of smoked glass, three across, over slow colour: each game's icon, name and facts.",
  "endless": false,
  "navigation": {
    "type": "grid",
    "columns": 3
  },
  "theme": "dark",
  "palette": {
    "background": "#1B1447",
    "background2": "#08142C",
    "accent": "#8FE3FF",
    "text": "#FFFFFF",
    "textDim": "#CFCBEA",
    "panel": "#1A1638",
    "glowA": "#D946EF",
    "glowB": "#2563EB",
    "glowC": "#FB7185",
    "glowD": "#14B8A6",
    "badge": "#2E2A57",
    "line": "#3A3566"
  },
  "colors": {
    "background": "$background",
    "rail": "$panel",
    "surface": "$panel",
    "surfaceHi": "$badge",
    "badge": "$badge",
    "accent": "$accent",
    "accentDim": "$accent/80",
    "focus": "$accent",
    "text": "$text",
    "textDim": "$textDim",
    "onAccent": "#0B1A2A",
    "line": "$line",
    "hintBar": "$panel",
    "wall": "$background",
    "horizon": "$background2"
  },
  "background": [
    {
      "type": "gradient",
      "top": "$background",
      "bottom": "$background2",
      "from": 0,
      "to": 1
    },
    {
      "type": "glow",
      "color": "$glowA",
      "x": 0.1,
      "y": 0.18,
      "radius": 560,
      "alpha": 0.42
    },
    {
      "type": "glow",
      "color": "$glowB",
      "x": 0.88,
      "y": 0.1,
      "radius": 600,
      "alpha": 0.42
    },
    {
      "type": "glow",
      "color": "$glowC",
      "x": 0.62,
      "y": 1.0,
      "radius": 520,
      "alpha": 0.32
    },
    {
      "type": "glow",
      "color": "$glowD",
      "x": 0.22,
      "y": 0.95,
      "radius": 420,
      "alpha": 0.3
    },
    {
      "type": "bubbles",
      "color": "#FFFFFF",
      "count": 6,
      "size": [90, 180],
      "speed": 6,
      "seed": 4,
      "alpha": 0.06
    }
  ],
  "glass": {
    "blur": 24,
    "tint": "$panel/70",
    "edge": "#FFFFFF60",
    "edgeWidth": 1.2,
    "shine": 0.22,
    "saturation": 1.35,
    "plates": false,
    "panels": false,
    "buttons": false
  },
  "cover": {
    "reflection": false,
    "float": false,
    "case": false,
    "outline": "$accent"
  },
  "text": {
    "header": true,
    "host": false,
    "counter": true,
    "title": false,
    "subtitle": false,
    "shadow": "#00000060"
  },
  "launch": {
    "screen": "intro",
    "intro": "fade",
    "seconds": 0.8,
    "ring": "$accent"
  }
}
)NX2STYLE",
     R"NX2STYLE(// Cards (nx2-flow's own style): A grid of cards, three across: each game's icon, its name, maker, version, what it is and its saved data.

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

// (the palette's colours as the cards use them, made again only when the user's colours change)
var tone = null, toneKey = '';
function tones(ctx) {
  var C = ctx.colors || {};
  var panel = (ctx.colors && ctx.colors.panel) || '#1A1638', accent = C.accent || '#8FE3FF';
  var key = panel + accent;
  if (key !== toneKey) {
    toneKey = key;
    tone = { top: panel + '70', bottom: panel + '9A', selTop: mix(panel, '#FFFFFF', 0.2, '78'), selBottom: mix(panel, '#FFFFFF', 0.1, '98'),
             accent: accent, halo: accent + '30', halo2: accent + '14' };
  }
  return tone;
}

// The row a grid shows first: the selected game's row kept in sight, the rows moving smoothly as it changes.
function firstRow(ctx, rows) {
  var lastRow = Math.floor((ctx.count - 1) / ctx.columns);
  var row = ctx.position / ctx.columns;
  return Math.max(0, Math.min(row - Math.floor(rows / 2), Math.max(0, lastRow - rows + 1)));
}

// Cards: three across, three rows in sight; a card of glass a game: its icon on the left, its facts beside it. The chosen
// card is clearer glass, lifted a little in a halo of the accent, with a thin ring.
function layout(ctx) {
  var cols = ctx.columns, rows = 3, out = [], T = tones(ctx);
  var cw = 368, chh = 148, gx = 24, gy = 22, icon = 108, top = 88, inset = (chh - icon) / 2;
  var x0 = (ctx.screenWidth - (cols * cw + (cols - 1) * gx)) / 2 + cw / 2;
  var first = firstRow(ctx, rows);
  var ring = T.accent + hex2(215 + 40 * Math.sin(ctx.time * 3));
  for (var i = 0; i < ctx.count; i++) {
    var row = Math.floor(i / cols), col = i % cols;
    var x = x0 + col * (cw + gx), y = top + chh / 2 + (row - first) * (chh + gy);
    if (y < -chh || y > 600) continue;
    var sel = i === ctx.selected;
    if (sel) {
      y -= 3;
      out.push({ empty: true, place: i, x: x, y: y, h: chh, aspect: cw / chh, z: 7, plate: { pad: 18, radius: 36, top: T.halo2, bottom: T.halo2 } });
      out.push({ empty: true, place: i, x: x, y: y, h: chh, aspect: cw / chh, z: 8, plate: { pad: 9, radius: 27, top: T.halo, bottom: T.halo } });
      out.push({ empty: true, place: i, x: x, y: y, h: chh, aspect: cw / chh, z: 9, plate: { pad: 3, radius: 21, top: ring, bottom: ring } });
    }
    out.push({ empty: true, place: i, x: x, y: y, h: chh, aspect: cw / chh, z: sel ? 10 : 0,
               plate: { pad: 0.5, radius: 18, glass: true, top: sel ? T.selTop : T.top, bottom: sel ? T.selBottom : T.bottom },
               label: { dx: -cw / 2 + inset + icon + 18, dy: -chh / 2 + 40, size: 20, align: 'left', width: cw - inset - icon - 36,
                        fields: ['publisher', 'version', 'kind', 'slot'], lineSize: 14, alpha: sel ? 1 : 0.9 } });
    out.push({ place: i, x: x - cw / 2 + inset + icon / 2, y: y, h: icon, aspect: 1, depth: 0, plain: true, radius: 0.15,
               art: 'icon', reflect: false, z: sel ? 11 : 1 });
  }
  return out;
}
)NX2STYLE"},
    {"details",
     R"NX2STYLE({
  "name": "Details",
  "author": "nx2-flow",
  "description": "A table of wide rows on a graphite sheet: name and maker, what it is, version and size.",
  "endless": false,
  "navigation": {
    "type": "vertical"
  },
  "theme": "dark",
  "palette": {
    "background": "#121619",
    "background2": "#080A0C",
    "accent": "#2DD4BF",
    "text": "#EEF2F4",
    "textDim": "#8E9AA4",
    "panel": "#182024",
    "glow": "#1E6F86",
    "badge": "#26313A",
    "line": "#2A353D"
  },
  "colors": {
    "background": "$background",
    "rail": "$panel",
    "surface": "$panel",
    "surfaceHi": "$badge",
    "badge": "$badge",
    "accent": "$accent",
    "accentDim": "$accent/80",
    "focus": "$accent",
    "text": "$text",
    "textDim": "$textDim",
    "onAccent": "#06201C",
    "line": "$line",
    "hintBar": "$background",
    "wall": "$background",
    "horizon": "$background2"
  },
  "background": [
    {
      "type": "gradient",
      "top": "$background",
      "bottom": "$background2",
      "from": 0,
      "to": 1
    },
    {
      "type": "glow",
      "color": "$glow",
      "x": 0.92,
      "y": -0.05,
      "radius": 700,
      "alpha": 0.12
    },
    {
      "type": "glow",
      "color": "$accent",
      "x": 0.05,
      "y": 1.0,
      "radius": 520,
      "alpha": 0.06
    }
  ],
  "panels": [
    {
      "type": "box",
      "x": 64,
      "y": 74,
      "w": 1152,
      "h": 548,
      "radius": 20,
      "top": "$panel/C8",
      "bottom": "$panel/A0",
      "shadow": true
    },
    {
      "type": "box",
      "x": 64,
      "y": 118,
      "w": 1152,
      "h": 1,
      "radius": 0,
      "color": "$line"
    }
  ],
  "cover": {
    "reflection": false,
    "float": false,
    "case": false,
    "outline": "$accent"
  },
  "text": {
    "header": true,
    "host": true,
    "counter": true,
    "title": false,
    "subtitle": false,
    "shadow": "#00000040",
    "texts": [
      { "text": "NAME", "x": 160, "y": 102, "size": 13, "color": "$textDim", "align": "left" },
      { "text": "TYPE", "x": 740, "y": 102, "size": 13, "color": "$textDim", "align": "left" },
      { "text": "VERSION  /  SIZE", "x": 1188, "y": 102, "size": 13, "color": "$textDim", "align": "right" }
    ]
  },
  "launch": {
    "screen": "intro",
    "intro": "fade",
    "seconds": 0.8,
    "ring": "$accent"
  }
}
)NX2STYLE",
     R"NX2STYLE(// Details (nx2-flow's own style): A list of wide rows: each game's icon, name and maker on the left, what it is, its version, size and saved data on the right.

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
)NX2STYLE"},
    {"showcase",
     R"NX2STYLE({
  "name": "Showcase",
  "author": "nx2-flow",
  "description": "The chosen game large under a soft light, its facts on a pane of glass, every game in a glass dock below.",
  "endless": false,
  "navigation": {
    "type": "line",
    "select": "start"
  },
  "theme": "dark",
  "palette": {
    "background": "#18131D",
    "background2": "#08070A",
    "accent": "#FF8C7A",
    "text": "#FFFFFF",
    "textDim": "#C4BAC6",
    "panel": "#1E1824",
    "glow": "#7C5CFF",
    "badge": "#342B3B",
    "line": "#3A3140"
  },
  "colors": {
    "background": "$background",
    "rail": "$panel",
    "surface": "$panel",
    "surfaceHi": "$badge",
    "badge": "$badge",
    "accent": "$accent",
    "accentDim": "$accent/80",
    "focus": "$accent",
    "text": "$text",
    "textDim": "$textDim",
    "onAccent": "#2A0E09",
    "line": "$line",
    "hintBar": "$background",
    "wall": "$background",
    "horizon": "$background2"
  },
  "background": [
    {
      "type": "gradient",
      "top": "$background",
      "bottom": "$background2",
      "from": 0,
      "to": 1
    },
    {
      "type": "selected",
      "alpha": 0.42,
      "fit": "cover",
      "speed": 0,
      "images": "/nx2-flow/backgrounds",
      "fallback": "cover"
    },
    {
      "type": "gradient",
      "top": "$background/90",
      "bottom": "$background2/F0",
      "from": 0,
      "to": 1
    },
    {
      "type": "glow",
      "color": "$glow",
      "x": 0.75,
      "y": 0.2,
      "radius": 560,
      "alpha": 0.14
    },
    {
      "type": "glow",
      "color": "$accent",
      "x": 0.235,
      "y": 0.42,
      "radius": 330,
      "alpha": 0.16
    }
  ],
  "glass": {
    "blur": 28,
    "tint": "$panel/60",
    "edge": "#FFFFFF48",
    "edgeWidth": 1.2,
    "shine": 0.2,
    "saturation": 1.3,
    "plates": false,
    "panels": false,
    "buttons": false
  },
  "panels": [
    {
      "type": "box",
      "x": 548,
      "y": 92,
      "w": 668,
      "h": 320,
      "radius": 24,
      "glass": true,
      "top": "$panel/58",
      "bottom": "$panel/90"
    },
    {
      "type": "box",
      "x": 584,
      "y": 206,
      "w": 596,
      "h": 1,
      "radius": 0,
      "color": "$text/22"
    },
    {
      "type": "box",
      "x": 64,
      "y": 512,
      "w": 1152,
      "h": 96,
      "radius": 26,
      "glass": true,
      "top": "$panel/50",
      "bottom": "$panel/88"
    }
  ],
  "cover": {
    "reflection": false,
    "float": true,
    "case": true,
    "outline": "$accent"
  },
  "text": {
    "header": true,
    "host": false,
    "counter": true,
    "title": false,
    "subtitle": false,
    "shadow": "#00000060",
    "texts": [
      { "text": "{kind}", "x": 584, "y": 136, "size": 14, "color": "$accent", "align": "left" }
    ]
  },
  "launch": {
    "screen": "intro",
    "intro": "hero",
    "seconds": 1.2,
    "ring": "$accent"
  }
}
)NX2STYLE",
     R"NX2STYLE(// Showcase (nx2-flow's own style): The chosen game large on the left, everything known of it on the right, the rest in a strip below.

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
)NX2STYLE"},
    {"cartridges",
     R"NX2STYLE({
  "name": "Cartridges",
  "author": "nx2-flow",
  "description": "8-bit cartridges in a grid on a starry night, pixel font.",
  "endless": false,
  "navigation": {
    "type": "grid",
    "columns": 5
  },
  "theme": "dark",
  "palette": {
    "background": "#000000",
    "background2": "#0A0A26",
    "accent": "#E40058",
    "text": "#FCFCFC",
    "textDim": "#A4A4B8",
    "panel": "#0C0C20"
  },
  "colors": {
    "background": "$background",
    "wall": "$background",
    "horizon": "$background2",
    "text": "$text",
    "textDim": "$textDim",
    "accent": "$accent",
    "accentDim": "$accent/80",
    "focus": "$accent",
    "onAccent": "$text",
    "surface": "$panel",
    "surfaceHi": "$panel",
    "badge": "$textDim/40",
    "line": "$textDim/60",
    "hintBar": "$background"
  },
  "background": [
    {
      "type": "gradient",
      "top": "$background",
      "bottom": "$background2",
      "from": 0,
      "to": 1
    },
    {
      "type": "particles",
      "color": "$text",
      "count": 56,
      "size": [
        0.8,
        1.5
      ],
      "speed": 0,
      "alpha": 0.55,
      "seed": 3
    },
    {
      "type": "particles",
      "color": "$text",
      "count": 10,
      "size": [
        1.8,
        2.6
      ],
      "speed": 0,
      "alpha": 0.85,
      "seed": 11
    },
    {
      "type": "gradient",
      "top": "#00000000",
      "bottom": "#00000070",
      "from": 0.8,
      "to": 1
    },
    {
      "type": "scanlines",
      "color": "#00000066",
      "size": [
        3,
        3
      ]
    }
  ],
  "panels": [
    {
      "type": "box",
      "x": 336,
      "y": 558,
      "w": 608,
      "h": 102,
      "radius": 0,
      "color": "$text"
    },
    {
      "type": "box",
      "x": 342,
      "y": 564,
      "w": 596,
      "h": 90,
      "radius": 0,
      "color": "$panel"
    }
  ],
  "cover": {
    "reflection": false,
    "float": false,
    "case": false,
    "outline": "$accent",
    "pixelate": 6
  },
  "models": {
    "cart8": {
      "parts": [
        {
          "box": [
            0,
            -0.075,
            0,
            0.87,
            0.79,
            0.13
          ],
          "color": "#7C7C7C"
        },
        {
          "box": [
            -0.2825,
            0.405,
            0,
            0.305,
            0.17,
            0.13
          ],
          "color": "#7C7C7C"
        },
        {
          "box": [
            0.1525,
            0.39,
            0,
            0.565,
            0.14,
            0.13
          ],
          "color": "#7C7C7C"
        },
        {
          "box": [
            0,
            -0.485,
            0,
            0.8,
            0.03,
            0.12
          ],
          "color": "#7C7C7C"
        },
        {
          "box": [
            0.4225,
            0.42,
            0,
            0.025,
            0.08,
            0.1
          ],
          "color": "#4C4C4C"
        },
        {
          "box": [
            -0.095,
            -0.07,
            -0.067,
            0.012,
            0.8,
            0.004
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.22,
            -0.445,
            -0.066,
            0.25,
            0.014,
            0.004
          ],
          "color": "#4C4C4C"
        },
        {
          "box": [
            -0.22,
            -0.413,
            -0.066,
            0.25,
            0.014,
            0.004
          ],
          "color": "#4C4C4C"
        },
        {
          "box": [
            -0.22,
            -0.381,
            -0.066,
            0.25,
            0.014,
            0.004
          ],
          "color": "#4C4C4C"
        },
        {
          "box": [
            -0.22,
            -0.349,
            -0.066,
            0.25,
            0.014,
            0.004
          ],
          "color": "#4C4C4C"
        },
        {
          "box": [
            -0.215,
            -0.31,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            -0.27,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            -0.23,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            -0.19,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            -0.15,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            -0.11,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            -0.07,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            -0.03,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            0.01,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            0.05,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            0.09,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            0.13,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            0.17,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            0.21,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            0.25,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            0.29,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            0.33,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            0.37,
            -0.069,
            0.24,
            0.022,
            0.008
          ],
          "color": "#626262"
        },
        {
          "box": [
            -0.215,
            0.46,
            -0.07,
            0.24,
            0.05,
            0.01
          ],
          "color": "#7C7C7C"
        },
        {
          "box": [
            0.18,
            -0.115,
            -0.068,
            0.47,
            0.69,
            0.004
          ],
          "color": "#2A2A2A"
        },
        {
          "box": [
            0.18,
            -0.115,
            -0.071,
            0.43,
            0.65,
            0.004
          ],
          "color": "#F0F0F0",
          "label": "front"
        },
        {
          "box": [
            0.06,
            0.305,
            -0.069,
            0.1,
            0.016,
            0.006
          ],
          "color": "#4C4C4C"
        },
        {
          "box": [
            0.06,
            0.321,
            -0.069,
            0.07,
            0.016,
            0.006
          ],
          "color": "#4C4C4C"
        },
        {
          "box": [
            0.06,
            0.337,
            -0.069,
            0.045,
            0.016,
            0.006
          ],
          "color": "#4C4C4C"
        },
        {
          "box": [
            0.06,
            0.353,
            -0.069,
            0.02,
            0.016,
            0.006
          ],
          "color": "#4C4C4C"
        }
      ],
      "labelColor": "#202020"
    }
  },
  "text": {
    "font": "pixel",
    "pixel": 3,
    "header": false,
    "host": false,
    "counter": false,
    "title": {
      "show": true,
      "y": 603,
      "size": 30
    },
    "subtitle": false,
    "texts": [
      {
        "text": "SELECT A GAME",
        "y": 72,
        "size": 30,
        "color": "$text"
      },
      {
        "text": "{index}/{count}",
        "x": 1188,
        "y": 72,
        "size": 21,
        "align": "right",
        "color": "$textDim"
      },
      {
        "text": "PUSH START",
        "y": 639,
        "size": 21,
        "color": "$accent",
        "blink": 1.2
      }
    ]
  },
  "buttons": {
    "pills": false,
    "corners": false,
    "items": [
      {
        "action": "settings",
        "x": 96,
        "y": 609,
        "size": 48,
        "shape": "square",
        "background": "$panel",
        "color": "$text",
        "icon": "gear",
        "ring": "$textDim",
        "ringWidth": 3,
        "shadow": false
      },
      {
        "action": "transfer",
        "x": 162,
        "y": 609,
        "size": 48,
        "shape": "square",
        "background": "$panel",
        "color": "$text",
        "icon": "link",
        "ring": "$textDim",
        "ringWidth": 3,
        "shadow": false
      },
      {
        "action": "options",
        "x": 1118,
        "y": 609,
        "size": 48,
        "shape": "square",
        "background": "$panel",
        "color": "$text",
        "icon": "info",
        "ring": "$textDim",
        "ringWidth": 3,
        "shadow": false
      },
      {
        "action": "exit",
        "x": 1184,
        "y": 609,
        "size": 48,
        "shape": "square",
        "background": "$panel",
        "color": "$text",
        "icon": "power",
        "ring": "$textDim",
        "ringWidth": 3,
        "shadow": false
      }
    ]
  },
  "launch": {
    "screen": "intro",
    "intro": "insert",
    "seconds": 1.4
  }
}
)NX2STYLE",
     R"NX2STYLE(// Cartridges (nx2-flow's own style): Grey cartridges on black, a blinking PUSH START and big pixels: the home menu an 8-bit console of 1985 might have had.

// The row a grid shows first: the selected game's row kept in sight, the rows moving smoothly as it changes.
function firstRow(ctx, rows) {
  var lastRow = Math.floor((ctx.count - 1) / ctx.columns);
  var row = ctx.position / ctx.columns;
  return Math.max(0, Math.min(row - Math.floor(rows / 2), Math.max(0, lastRow - rows + 1)));
}

// Cartridges: five across, three rows; each game a grey cartridge (the style's own model, "cart8" in style.json) with its
// picture on the label, on a grid of 3-pixel steps; the chosen one hops in steps, the others a little dimmer.
function layout(ctx) {
  var cols = ctx.columns, rows = 3, out = [];
  var cw = 204, ch = 150, tall = 126, top = 102;
  var x0 = (ctx.screenWidth - cols * cw) / 2 + cw / 2;
  var first = firstRow(ctx, rows);
  for (var i = 0; i < ctx.count; i++) {
    var row = Math.floor(i / cols), col = i % cols;
    var y = top + ch / 2 + (row - first) * ch;
    if (y < top - ch / 2 || y > top + (rows - 0.5) * ch) continue;
    var sel = i === ctx.selected;
    // (the hop in whole steps of 3 pixels, as a sprite would)
    var hop = sel ? 3 * Math.round(Math.abs(Math.sin(ctx.time * 5)) * 2) : 0;
    out.push({ place: i, x: x0 + col * cw, y: Math.round(y / 3) * 3 - hop, h: tall * (sel ? 1.1 : 1), model: 'cart8', aspect: 0.87,
               outline: sel, art: 'icon', reflect: false, shade: sel ? 0 : 0.22,
               yaw: sel ? 0.22 * Math.sin(ctx.time * 1.5) : 0.08, pitch: -0.08, z: sel ? 10 : 0 });
  }
  return out;
}
)NX2STYLE"},
    {"pixel-list",
     R"NX2STYLE({
  "name": "Pixel List",
  "author": "nx2-flow",
  "description": "A pixel-font game list in white on blue, framed, with scanlines.",
  "endless": false,
  "navigation": {
    "type": "vertical"
  },
  "theme": "dark",
  "palette": {
    "background": "#0A2AA8",
    "background2": "#07209A",
    "accent": "#FCE4A0",
    "text": "#FCFCFC",
    "textDim": "#9CB2F6",
    "panel": "#2448E0"
  },
  "colors": {
    "background": "$background",
    "wall": "$background",
    "horizon": "$background2",
    "text": "$text",
    "textDim": "$textDim",
    "accent": "$accent",
    "accentDim": "$accent/80",
    "focus": "$accent",
    "onAccent": "$background",
    "surface": "$panel",
    "surfaceHi": "$panel",
    "badge": "$background",
    "line": "$textDim",
    "hintBar": "$background"
  },
  "background": [
    {
      "type": "gradient",
      "top": "$background",
      "bottom": "$background2",
      "from": 0,
      "to": 1
    },
    {
      "type": "gradient",
      "top": "#00000038",
      "bottom": "#00000000",
      "from": 0,
      "to": 0.14
    },
    {
      "type": "gradient",
      "top": "#00000000",
      "bottom": "#00000040",
      "from": 0.84,
      "to": 1
    },
    {
      "type": "scanlines",
      "color": "#00000048",
      "size": [
        3,
        3
      ]
    }
  ],
  "panels": [
    {
      "type": "box",
      "x": 27,
      "y": 15,
      "w": 1226,
      "h": 6,
      "radius": 0,
      "color": "$text"
    },
    {
      "type": "box",
      "x": 27,
      "y": 699,
      "w": 1226,
      "h": 6,
      "radius": 0,
      "color": "$text"
    },
    {
      "type": "box",
      "x": 27,
      "y": 15,
      "w": 6,
      "h": 690,
      "radius": 0,
      "color": "$text"
    },
    {
      "type": "box",
      "x": 1247,
      "y": 15,
      "w": 6,
      "h": 690,
      "radius": 0,
      "color": "$text"
    },
    {
      "type": "box",
      "x": 39,
      "y": 27,
      "w": 1202,
      "h": 3,
      "radius": 0,
      "color": "$textDim"
    },
    {
      "type": "box",
      "x": 39,
      "y": 690,
      "w": 1202,
      "h": 3,
      "radius": 0,
      "color": "$textDim"
    },
    {
      "type": "box",
      "x": 39,
      "y": 27,
      "w": 3,
      "h": 666,
      "radius": 0,
      "color": "$textDim"
    },
    {
      "type": "box",
      "x": 1238,
      "y": 27,
      "w": 3,
      "h": 666,
      "radius": 0,
      "color": "$textDim"
    },
    {
      "type": "box",
      "x": 42,
      "y": 117,
      "w": 1196,
      "h": 3,
      "radius": 0,
      "color": "$textDim"
    },
    {
      "type": "box",
      "x": 42,
      "y": 624,
      "w": 1196,
      "h": 3,
      "radius": 0,
      "color": "$textDim"
    }
  ],
  "cover": {
    "reflection": false,
    "float": false,
    "case": false,
    "outline": "$accent",
    "pixelate": 6
  },
  "text": {
    "font": "pixel",
    "pixel": 3,
    "header": false,
    "host": false,
    "counter": false,
    "title": false,
    "subtitle": false,
    "texts": [
      {
        "text": "GAME SELECT",
        "y": 84,
        "size": 30,
        "color": "$accent"
      },
      {
        "text": "{time}",
        "x": 84,
        "y": 84,
        "size": 21,
        "color": "$textDim"
      },
      {
        "text": "{index}/{count}",
        "x": 1196,
        "y": 84,
        "size": 21,
        "align": "right",
        "color": "$textDim"
      }
    ]
  },
  "buttons": {
    "pills": [
      {
        "action": "play",
        "label": "START"
      },
      {
        "action": "options",
        "label": "OPTIONS"
      },
      {
        "action": "shelf",
        "label": "STYLE"
      }
    ],
    "corners": false,
    "items": [
      {
        "action": "settings",
        "x": 87,
        "y": 668,
        "size": 36,
        "shape": "square",
        "background": "$panel",
        "color": "$text",
        "icon": "gear",
        "shadow": false
      },
      {
        "action": "exit",
        "x": 1193,
        "y": 668,
        "size": 36,
        "shape": "square",
        "background": "$panel",
        "color": "$text",
        "icon": "power",
        "shadow": false
      }
    ]
  },
  "launch": {
    "screen": "intro",
    "intro": "flash",
    "seconds": 1.0
  }
}
)NX2STYLE",
     R"NX2STYLE(// Pixel List (nx2-flow's own style): A list in big white letters on blue, as a game's own menu of 1987 was: the home menu an 8-bit console might have had.

// Pixel List: a line a game, seven lines in sight inside the frame; the chosen one on a bar of the panel's colour, its name
// in the accent's colour, a blinking block before it.
function layout(ctx) {
  var out = [], x = 165, h = 48, step = 66, top = 174, rows = 7;
  var first = Math.max(0, Math.min(ctx.position - 3, ctx.count - rows));
  var on = (ctx.time * 1.6) % 1 < 0.65; // (the cursor blinks)
  for (var i = 0; i < ctx.count; i++) {
    var y = top + (i - first) * step;
    if (y < top - step * 0.5 || y > top + (rows - 0.5) * step) continue;
    y = Math.round(y / 3) * 3; // (on the pixel grid of the font)
    var sel = i === ctx.selected;
    if (sel) {
      // (the bar, and the cursor's block)
      out.push({ empty: true, place: i, x: 640, y: y, h: 55, aspect: 1108 / 55, radius: 0,
                 plate: { pad: 1, top: '$panel', bottom: '$panel' }, z: -2 });
      if (on) {
        out.push({ empty: true, place: i, x: 111, y: y, h: 13, aspect: 1, radius: 0,
                   plate: { pad: 1, top: '$accent', bottom: '$accent' }, z: -1 });
      }
    }
    out.push({ place: i, x: x, y: y, h: h, aspect: 1, depth: 0, plain: true, radius: 0, art: 'icon', reflect: false,
               z: sel ? 1 : 0,
               label: { dx: h / 2 + 27, dy: 12, size: 27, align: 'left', accent: sel, width: 900 } });
  }
  return out;
}
)NX2STYLE"},
    {"super",
     R"NX2STYLE({
  "name": "Super",
  "author": "nx2-flow",
  "description": "Wide 16-bit cartridges in a row over a moving lavender check.",
  "endless": true,
  "navigation": {
    "type": "line",
    "select": "start"
  },
  "theme": "light",
  "palette": {
    "background": "#E4E1EF",
    "background2": "#D5D0E6",
    "accent": "#6A48C0",
    "text": "#34226A",
    "textDim": "#6C5CA0",
    "panel": "#F7F6FB",
    "line": "#B9B1D6"
  },
  "colors": {
    "background": "$background",
    "wall": "$background",
    "horizon": "$background2",
    "text": "$text",
    "textDim": "$textDim",
    "accent": "$accent",
    "accentDim": "$accent/80",
    "focus": "$accent",
    "onAccent": "#FFFFFF",
    "surface": "$panel",
    "surfaceHi": "$line/70",
    "badge": "$line",
    "line": "$line",
    "hintBar": "$background"
  },
  "background": [
    {
      "type": "checker",
      "color": "$background2",
      "top": "$background",
      "size": [
        48,
        48
      ],
      "scroll": [
        16,
        10
      ]
    },
    {
      "type": "gradient",
      "top": "$background2/00",
      "bottom": "$background2/C0",
      "from": 0.5,
      "to": 0.9
    }
  ],
  "panels": [
    {
      "type": "box",
      "x": 0,
      "y": 0,
      "w": 1280,
      "h": 110,
      "radius": 0,
      "top": "$panel",
      "bottom": "$panel",
      "shadow": true
    },
    {
      "type": "box",
      "x": 0,
      "y": 110,
      "w": 1280,
      "h": 3,
      "radius": 0,
      "color": "$line"
    },
    {
      "type": "box",
      "x": 0,
      "y": 626,
      "w": 1280,
      "h": 3,
      "radius": 0,
      "color": "$line"
    },
    {
      "type": "box",
      "x": 0,
      "y": 629,
      "w": 1280,
      "h": 91,
      "radius": 0,
      "top": "$panel",
      "bottom": "$panel"
    },
    {
      "type": "box",
      "x": 352,
      "y": 496,
      "w": 576,
      "h": 90,
      "radius": 12,
      "color": "$accent",
      "shadow": true
    },
    {
      "type": "box",
      "x": 356,
      "y": 500,
      "w": 568,
      "h": 82,
      "radius": 9,
      "top": "$panel",
      "bottom": "$panel"
    }
  ],
  "cover": {
    "reflection": false,
    "float": false,
    "case": false,
    "outline": "$accent",
    "pixelate": 4
  },
  "models": {
    "cart16": {
      "parts": [
        {
          "box": [
            0,
            0,
            0,
            0.96,
            1.0,
            0.2
          ],
          "color": "#B9B9C1"
        },
        {
          "box": [
            -0.595,
            0.04,
            0.02,
            0.23,
            0.92,
            0.16
          ],
          "color": "#AEAEB7"
        },
        {
          "box": [
            0.595,
            0.04,
            0.02,
            0.23,
            0.92,
            0.16
          ],
          "color": "#AEAEB7"
        },
        {
          "box": [
            0,
            -0.27,
            -0.102,
            0.88,
            0.42,
            0.004
          ],
          "color": "#1E1E22"
        },
        {
          "box": [
            0.0,
            -0.27,
            -0.105,
            0.84,
            0.38,
            0.004
          ],
          "color": "#F4F4F4",
          "label": "front"
        },
        {
          "box": [
            0,
            0.255,
            -0.096,
            0.8,
            0.38,
            0.004
          ],
          "color": "#8E8E98"
        },
        {
          "box": [
            0,
            0.27,
            -0.098,
            0.76,
            0.32,
            0.004
          ],
          "color": "#B9B9C1"
        },
        {
          "box": [
            -0.133,
            0.27,
            -0.099,
            0.01,
            0.32,
            0.004
          ],
          "color": "#8E8E98"
        },
        {
          "box": [
            0.133,
            0.27,
            -0.099,
            0.01,
            0.32,
            0.004
          ],
          "color": "#8E8E98"
        },
        {
          "box": [
            -0.595,
            -0.29,
            -0.061,
            0.23,
            0.012,
            0.004
          ],
          "color": "#8E8E98"
        },
        {
          "box": [
            -0.595,
            -0.12,
            -0.061,
            0.23,
            0.012,
            0.004
          ],
          "color": "#8E8E98"
        },
        {
          "box": [
            -0.595,
            0.05,
            -0.061,
            0.23,
            0.012,
            0.004
          ],
          "color": "#8E8E98"
        },
        {
          "box": [
            -0.595,
            0.22,
            -0.061,
            0.23,
            0.012,
            0.004
          ],
          "color": "#8E8E98"
        },
        {
          "box": [
            -0.595,
            0.38,
            -0.061,
            0.23,
            0.012,
            0.004
          ],
          "color": "#8E8E98"
        },
        {
          "box": [
            -0.64,
            0.43,
            -0.062,
            0.035,
            0.035,
            0.004
          ],
          "color": "#62626C"
        },
        {
          "box": [
            -0.64,
            0.43,
            -0.064,
            0.016,
            0.016,
            0.004
          ],
          "color": "#C8C8A0"
        },
        {
          "box": [
            0.595,
            -0.29,
            -0.061,
            0.23,
            0.012,
            0.004
          ],
          "color": "#8E8E98"
        },
        {
          "box": [
            0.595,
            -0.12,
            -0.061,
            0.23,
            0.012,
            0.004
          ],
          "color": "#8E8E98"
        },
        {
          "box": [
            0.595,
            0.05,
            -0.061,
            0.23,
            0.012,
            0.004
          ],
          "color": "#8E8E98"
        },
        {
          "box": [
            0.595,
            0.22,
            -0.061,
            0.23,
            0.012,
            0.004
          ],
          "color": "#8E8E98"
        },
        {
          "box": [
            0.595,
            0.38,
            -0.061,
            0.23,
            0.012,
            0.004
          ],
          "color": "#8E8E98"
        },
        {
          "box": [
            0.64,
            0.43,
            -0.062,
            0.035,
            0.035,
            0.004
          ],
          "color": "#62626C"
        },
        {
          "box": [
            0.64,
            0.43,
            -0.064,
            0.016,
            0.016,
            0.004
          ],
          "color": "#C8C8A0"
        },
        {
          "box": [
            0,
            0.505,
            0,
            0.8,
            0.012,
            0.14
          ],
          "color": "#62626C"
        }
      ],
      "labelColor": "#202024"
    }
  },
  "text": {
    "font": "pixel",
    "pixel": 2,
    "header": false,
    "host": false,
    "counter": false,
    "title": {
      "show": true,
      "y": 532,
      "size": 30
    },
    "subtitle": {
      "show": true,
      "y": 564,
      "size": 20,
      "color": "$textDim"
    },
    "texts": [
      {
        "text": "GAME  SELECT",
        "x": 642,
        "y": 76,
        "size": 40,
        "align": "center",
        "color": "$text/C0"
      },
      {
        "text": "GAME  SELECT",
        "x": 640,
        "y": 74,
        "size": 40,
        "align": "center",
        "color": "$accent"
      },
      {
        "text": "{index} / {count}",
        "x": 1220,
        "y": 70,
        "size": 20,
        "align": "right",
        "color": "$textDim"
      },
      {
        "text": "{time}",
        "x": 60,
        "y": 70,
        "size": 20,
        "color": "$textDim"
      }
    ]
  },
  "buttons": {
    "pills": [
      {
        "action": "play",
        "label": "START"
      },
      {
        "action": "options",
        "label": "OPTIONS"
      },
      {
        "action": "flip",
        "label": "FLIP"
      },
      {
        "action": "shelf",
        "label": "STYLE"
      }
    ],
    "corners": true
  },
  "launch": {
    "screen": "intro",
    "intro": "insert",
    "seconds": 1.4
  }
}
)NX2STYLE",
     R"NX2STYLE(// Super (nx2-flow's own style): Wide grey cartridges in a row over a moving lavender check, purple words in pixels: the home menu a 16-bit console of 1990 might have had.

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
)NX2STYLE"},
    {"boxes",
     R"NX2STYLE({
  "folders": true,
  "name": "Boxes",
  "author": "nx2-flow",
  "description": "White boxes five across on a soft daylight backdrop, scrolling down: the picture, then name, maker, version and kind.",
  "endless": false,
  "navigation": {
    "type": "grid",
    "columns": 5
  },
  "theme": "light",
  "palette": {
    "background": "#F5F7FC",
    "background2": "#E3E8F2",
    "accent": "#3D7BFA",
    "text": "#1E2330",
    "textDim": "#687083",
    "panel": "#FFFFFF",
    "shadow": "#1C2B4F",
    "glow2": "#FFD6E5",
    "badge": "#E2E7F0",
    "line": "#D5DBE6"
  },
  "colors": {
    "background": "$background",
    "rail": "$panel",
    "surface": "$panel",
    "surfaceHi": "$panel",
    "badge": "$badge",
    "accent": "$accent",
    "accentDim": "$accent/80",
    "focus": "$accent",
    "text": "$text",
    "textDim": "$textDim",
    "onAccent": "#FFFFFF",
    "line": "$line",
    "hintBar": "$badge",
    "wall": "$background",
    "horizon": "$background2"
  },
  "background": [
    {
      "type": "gradient",
      "top": "$background",
      "bottom": "$background2",
      "from": 0,
      "to": 1
    },
    {
      "type": "glow",
      "color": "$accent",
      "x": 0.05,
      "y": 0.0,
      "radius": 640,
      "alpha": 0.2
    },
    {
      "type": "glow",
      "color": "$glow2",
      "x": 0.98,
      "y": 0.95,
      "radius": 600,
      "alpha": 0.3
    },
    {
      "type": "glow",
      "color": "$panel",
      "x": 0.55,
      "y": 0.45,
      "radius": 520,
      "alpha": 0.35
    }
  ],
  "cover": {
    "reflection": false,
    "float": false,
    "case": false,
    "outline": "$accent"
  },
  "text": {
    "header": true,
    "host": false,
    "counter": true,
    "title": false,
    "subtitle": false
  },
  "launch": {
    "screen": "intro",
    "intro": "zoom",
    "seconds": 0.8,
    "ring": "$accent"
  }
}
)NX2STYLE",
     R"NX2STYLE(// Boxes (nx2-flow's own style): A grid of near-square boxes, five across, going down without pages: in each, the game's picture and under it its name, maker, version and what it is.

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
)NX2STYLE"},
    {"front",
     R"NX2STYLE({
  "folders": false,
  "name": "Front",
  "author": "nx2-flow",
  "description": "Dark and cinematic: the chosen game's picture fills the screen, a row of small tiles at the top, its big title at the left with Play: in the manner of a well-known console's home screen of 2020.",
  "endless": false,
  "navigation": {
    "type": "line",
    "select": "start"
  },
  "theme": "dark",
  "palette": {
    "background": "#07090D",
    "background2": "#040507",
    "accent": "#F4F6FA",
    "text": "#F4F6FA",
    "textDim": "#A9AFBB",
    "panel": "#1B1F27",
    "avatar": "#3D7FE6",
    "deep": "#16306A",
    "dusk": "#2D1B58"
  },
  "colors": {
    "background": "$background",
    "surface": "$panel",
    "surfaceHi": "#2A303C",
    "accent": "$accent",
    "focus": "$accent",
    "text": "$text",
    "textDim": "$textDim",
    "badge": "#3A4150",
    "line": "#3A4150",
    "hintBar": "#12151B"
  },
  "glass": {
    "blur": 22,
    "tint": "#FFFFFF24",
    "edge": "#FFFFFF60",
    "edgeWidth": 1,
    "shine": 0.2,
    "saturation": 1.2
  },
  "background": [
    {
      "type": "gradient",
      "top": "$background",
      "bottom": "$background2",
      "from": 0,
      "to": 1
    },
    {
      "type": "glow",
      "color": "$deep",
      "x": 0.78,
      "y": 0.22,
      "radius": 640,
      "alpha": 0.55
    },
    {
      "type": "glow",
      "color": "$dusk",
      "x": 0.32,
      "y": 0.95,
      "radius": 520,
      "alpha": 0.4
    },
    {
      "type": "selected",
      "fit": "cover",
      "fallback": "cover",
      "alpha": 1,
      "speed": 0
    },
    {
      "type": "gradient",
      "top": "$background/50",
      "bottom": "$background/50",
      "from": 0,
      "to": 1
    },
    {
      "type": "gradient",
      "top": "$background/C8",
      "bottom": "$background/00",
      "from": 0,
      "to": 0.36
    },
    {
      "type": "glow",
      "color": "$background",
      "x": 0.0,
      "y": 0.68,
      "radius": 820,
      "alpha": 0.75
    },
    {
      "type": "gradient",
      "top": "$background/00",
      "bottom": "$background",
      "from": 0.46,
      "to": 1
    }
  ],
  "cover": {
    "reflection": false,
    "float": false,
    "case": false,
    "outline": "$accent"
  },
  "text": {
    "header": false,
    "host": false,
    "counter": false,
    "battery": false,
    "title": {
      "show": true,
      "x": 72,
      "y": 430,
      "size": 54,
      "align": "left",
      "width": 640,
      "lines": 2,
      "color": "$text"
    },
    "subtitle": false,
    "texts": [
      {
        "text": "{time12} {ampm}",
        "x": 1240,
        "y": 55,
        "size": 25,
        "color": "$text",
        "align": "right"
      },
      {
        "text": "{publisher}",
        "x": 74,
        "y": 362,
        "size": 18,
        "color": "$textDim"
      },
      {
        "text": "{count} {items}",
        "x": 74,
        "y": 692,
        "size": 16,
        "color": "$textDim"
      }
    ]
  },
  "buttons": {
    "pills": false,
    "corners": false,
    "x": "start_settings",
    "y": "options",
    "items": [
      {
        "action": "games",
        "x": 111,
        "y": 46,
        "w": 100,
        "h": 40,
        "shape": "rounded",
        "background": "#00000000",
        "color": "$textDim",
        "activeBackground": "$text/18",
        "activeColor": "$text",
        "text": "Games",
        "textSize": 25,
        "hint": false,
        "shadow": false
      },
      {
        "action": "media",
        "x": 223,
        "y": 46,
        "w": 100,
        "h": 40,
        "shape": "rounded",
        "background": "#00000000",
        "color": "$textDim",
        "activeBackground": "$text/18",
        "activeColor": "$text",
        "text": "Media",
        "textSize": 25,
        "hint": false,
        "shadow": false
      },
      {
        "action": "views",
        "x": 924,
        "y": 46,
        "size": 44,
        "background": "#00000000",
        "color": "$text",
        "icon": "search",
        "shadow": false
      },
      {
        "action": "settings",
        "x": 984,
        "y": 46,
        "size": 44,
        "background": "#00000000",
        "color": "$text",
        "icon": "gear",
        "shadow": false
      },
      {
        "action": "exit",
        "x": 1044,
        "y": 46,
        "size": 40,
        "background": "#00000000",
        "color": "$textDim",
        "icon": "power",
        "shadow": false
      },
      {
        "action": "shelf",
        "x": 1104,
        "y": 46,
        "size": 40,
        "shape": "circle",
        "background": "$avatar",
        "color": "#FFFFFF",
        "icon": "user",
        "ring": "$text/50",
        "ringWidth": 2,
        "shadow": false
      },
      {
        "action": "play",
        "x": 184,
        "y": 548,
        "w": 224,
        "h": 52,
        "size": 52,
        "shape": "circle",
        "background": "$text",
        "color": "$background",
        "text": "Play",
        "textSize": 22,
        "shadow": false
      },
      {
        "action": "options",
        "x": 338,
        "y": 548,
        "size": 52,
        "shape": "circle",
        "background": "$text/2A",
        "color": "$text",
        "icon": "more",
        "glass": true,
        "shadow": false
      }
    ]
  },
  "music": {
    "perGame": true,
    "volume": 0.6
  },
  "cursor": {
    "shape": "arrow"
  },
  "media": {
    "folder": "/nx2-flow/movies",
    "extensions": [
      "mp4",
      "mkv"
    ]
  },
  "launch": {
    "screen": "intro",
    "intro": "hero",
    "seconds": 1.6
  }
}
)NX2STYLE",
     R"NX2STYLE(// Front (nx2-flow's own style): A row of small rounded tiles at the top, the chosen one larger with its name beside it; its own picture fills the screen under a dark veil, its big title at the left with a wide Play button: in the manner of a well-known console's home screen of 2020.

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
)NX2STYLE"},
    {"homebrew",
     R"NX2STYLE({
  "name": "Homebrew",
  "author": "nx2-flow",
  "description": "The homebrew view's own: the card's /switch in the manner of a well-known homebrew launcher, calm dark grey, its folders and programs as a grid of square icons.",
  "only": "homebrew",
  "folders": true,
  "endless": false,
  "navigation": {
    "type": "grid",
    "columns": 6
  },
  "theme": "dark",
  "palette": {
    "background": "#2B2D32",
    "background2": "#222428",
    "accent": "#4CC9F0",
    "text": "#F1F2F4",
    "textDim": "#9DA3AC",
    "panel": "#363940",
    "folder": "#E8AE45",
    "folderTile": "#3D4047"
  },
  "colors": {
    "background": "$background",
    "rail": "$panel",
    "surface": "$panel",
    "surfaceHi": "#42464E",
    "badge": "#42464E",
    "accent": "$accent",
    "accentDim": "$accent/80",
    "focus": "$accent",
    "text": "$text",
    "textDim": "$textDim",
    "onAccent": "#0B1B22",
    "line": "#41444B",
    "hintBar": "$background2",
    "wall": "$background",
    "horizon": "$background2"
  },
  "background": [
    { "type": "gradient", "top": "$background", "bottom": "$background2", "from": 0, "to": 1 }
  ],
  "panels": [
    { "type": "box", "x": 48, "y": 26, "w": 34, "h": 34, "radius": 9, "top": "$accent", "bottom": "$accent/D0" },
    { "type": "box", "x": 57, "y": 35, "w": 7, "h": 7, "radius": 2, "color": "$background" },
    { "type": "box", "x": 66, "y": 35, "w": 7, "h": 7, "radius": 2, "color": "$background" },
    { "type": "box", "x": 57, "y": 44, "w": 7, "h": 7, "radius": 2, "color": "$background" },
    { "type": "box", "x": 66, "y": 44, "w": 7, "h": 7, "radius": 2, "color": "$background/90" },
    { "type": "box", "x": 48, "y": 646, "w": 1184, "h": 1, "radius": 0, "color": "$textDim/50" },
    { "type": "box", "x": 783, "y": 672, "w": 22, "h": 22, "radius": 11, "color": "$text" },
    { "type": "box", "x": 865, "y": 672, "w": 22, "h": 22, "radius": 11, "color": "$text" },
    { "type": "box", "x": 970, "y": 672, "w": 34, "h": 22, "radius": 11, "color": "$text" },
    { "type": "box", "x": 1073, "y": 672, "w": 22, "h": 22, "radius": 11, "color": "$text" },
    { "type": "box", "x": 1179, "y": 672, "w": 22, "h": 22, "radius": 11, "color": "$text" }
  ],
  "cover": {
    "reflection": false,
    "float": false,
    "case": false,
    "outline": "$accent"
  },
  "text": {
    "header": false,
    "host": false,
    "counter": false,
    "title": false,
    "subtitle": false,
    "folder": { "x": 258, "y": 24, "size": 18, "color": "$text", "background": "$panel" },
    "clock": { "x": 1074, "y": 52, "size": 24 },
    "battery": { "x": 1152, "y": 52, "size": 18 },
    "texts": [
      { "text": "Homebrew", "x": 98, "y": 53, "size": 28, "color": "$text" },
      { "text": "{index} / {count}", "x": 1232, "y": 146, "size": 18, "color": "$textDim", "align": "right" },
      { "text": "{folder}", "x": 48, "y": 689, "size": 16, "color": "$textDim" },
      { "text": "A", "x": 794, "y": 688, "size": 13, "color": "$background", "align": "center" },
      { "text": "Y", "x": 876, "y": 688, "size": 13, "color": "$background", "align": "center" },
      { "text": "L R", "x": 987, "y": 688, "size": 12, "color": "$background", "align": "center" },
      { "text": "-", "x": 1084, "y": 689, "size": 16, "color": "$background", "align": "center" },
      { "text": "+", "x": 1190, "y": 689, "size": 16, "color": "$background", "align": "center" }
    ]
  },
  "buttons": {
    "corners": false,
    "pills": false,
    "items": [
      { "action": "play", "x": 827.5, "y": 683, "w": 48, "h": 30, "shape": "rounded", "background": "#00000000", "color": "$text", "text": "Start", "textSize": 16, "shadow": false, "hint": false },
      { "action": "options", "x": 921, "y": 683, "w": 71, "h": 30, "shape": "rounded", "background": "#00000000", "color": "$text", "text": "Options", "textSize": 16, "shadow": false, "hint": false },
      { "action": "views", "x": 1031, "y": 683, "w": 57, "h": 30, "shape": "rounded", "background": "#00000000", "color": "$text", "text": "Views", "textSize": 16, "shadow": false, "hint": false },
      { "action": "settings", "x": 1129.5, "y": 683, "w": 72, "h": 30, "shape": "rounded", "background": "#00000000", "color": "$text", "text": "Settings", "textSize": 16, "shadow": false, "hint": false },
      { "action": "exit", "x": 1219.5, "y": 683, "w": 40, "h": 30, "shape": "rounded", "background": "#00000000", "color": "$text", "text": "Exit", "textSize": 16, "shadow": false, "hint": false }
    ]
  },
  "launch": {
    "screen": "intro",
    "intro": "zoom",
    "seconds": 0.6,
    "fallback": "icon",
    "ring": "$accent"
  }
}
)NX2STYLE",
     R"NX2STYLE(// Homebrew (nx2-flow's own style, for the homebrew view only): the card's /switch in the manner of a well-known homebrew
// launcher. The selected one's name and facts under the header, its folders and programs below as square icons, six
// across and two rows in sight, scrolling down a row at a time.

var COLS = 6, ROWS = 2;
var LEFT = 48, TOP = 236;           // the grid's top-left corner (its plates'), on the screen's 48-pixel margins
var CELL = 174, GX = 28, GY = 28;   // a plate's side, and the gaps between plates
var PAD = 8;                        // a plate's frame round its icon
var INFO_Y = 146;                   // the selected one's name (its baseline)

// The first row in sight: moved only when the selection leaves the rows shown, eased (its own easing, so that moving
// along a row never scrolls the grid).
var first = null, lastTime = 0;
function firstRow(ctx) {
  var lastRow = Math.floor((ctx.count - 1) / COLS);
  var selRow = Math.floor(Math.max(0, ctx.selected) / COLS);
  var maxFirst = Math.max(0, lastRow - ROWS + 1);
  if (first === null || first > maxFirst + 0.001) first = Math.min(maxFirst, Math.max(0, selRow - ROWS + 1));
  var want = Math.round(first);
  if (selRow < want) want = selRow;
  if (selRow > want + ROWS - 1) want = selRow - ROWS + 1;
  want = Math.max(0, Math.min(maxFirst, want));
  var dt = Math.max(0, Math.min(0.1, ctx.time - lastTime));
  lastTime = ctx.time;
  first += (want - first) * (1 - Math.exp(-dt * 16));
  if (Math.abs(want - first) < 0.002) first = want;
  return first;
}

function layout(ctx) {
  var out = [];
  if (ctx.count <= 0) return out;
  var top = firstRow(ctx), icon = CELL - 2 * PAD;
  var x0 = LEFT + CELL / 2, y0 = TOP + CELL / 2, stepX = CELL + GX, stepY = CELL + GY;
  var r0 = Math.max(0, Math.floor(top) - 1), r1 = Math.ceil(top) + ROWS;
  for (var row = r0; row <= r1; row++) {
    var r = row - top;
    // (a row sliding out of sight shrinks away instead of crossing the facts or the bar)
    var away = r < 0 ? -r : r > ROWS - 1 ? r - (ROWS - 1) : 0;
    var s = 1 - away * 1.9;
    if (s <= 0.08) continue;
    for (var col = 0; col < COLS; col++) {
      var i = row * COLS + col;
      if (i >= ctx.count) break;
      var sel = i === ctx.selected;
      var x = x0 + col * stepX, y = y0 + r * stepY;
      var h = icon * s * (sel ? 1.04 : 1);
      if (sel) {
        // (the chosen one: a pulsing ring of the accent clear of its icon, in a faint glow of it)
        out.push({ empty: true, place: i, x: x, y: y, h: h, aspect: 1, z: 8,
                   plate: { pad: 22, radius: 36, top: '$accent/40', bottom: '$accent/1C' } });
      }
      out.push({ place: i, x: x, y: y, h: h, aspect: 1, depth: 0, plain: true, art: 'icon', crop: true, radius: 0.08,
                 reflect: false, outline: sel, z: sel ? 10 : 0,
                 plate: sel ? { pad: 6, radius: 19, top: '$background', bottom: '$background' }
                            : { pad: PAD * s, radius: 20 * s, top: '$panel', bottom: '$panel' } });
    }
  }
  // the selected one's name and facts, under the header, and "Starred" over the name when it is
  if (ctx.selected >= 0) {
    out.push({ empty: true, place: ctx.selected, x: LEFT, y: INFO_Y, h: 1, aspect: 1, z: 20,
               label: { dx: 0, dy: 0, align: 'left', size: 34, gap: 10, fields: ['line', 'note'], lineSize: 18, width: 1000 } });
    out.push({ empty: true, place: ctx.selected, x: LEFT, y: INFO_Y - 44, h: 1, aspect: 1, z: 20,
               label: { dx: 0, dy: 0, align: 'left', title: false, fields: ['star'], lineSize: 14, dimColor: '$accent', width: 300 } });
  }
  return out;
}
)NX2STYLE"},
};
