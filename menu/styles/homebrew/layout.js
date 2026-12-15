// Homebrew (nx2-flow's own style, for the homebrew view only): the card's /switch in the manner of a well-known homebrew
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
