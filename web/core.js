/* Single source of truth for the web 2048 rules.
   Embedded verbatim into web/index.html and docs/index.html by tools/embed_logic.py.
   Edit this file, then run: python3 tools/embed_logic.py */
/* ================================================================
   2048 — pure game logic (no DOM). Exported for Node tests.
   Board model for logic helpers: 4x4 array of numbers (0 = empty).
   The animated game below uses tile objects and the same rules.
   ================================================================ */
var SIZE = 4;
var DIRS = {
  left:  { dx: -1, dy: 0 },
  right: { dx:  1, dy: 0 },
  up:    { dx:  0, dy: -1 },
  down:  { dx:  0, dy:  1 }
};

function emptyBoard() {
  var b = [], r, c;
  for (r = 0; r < SIZE; r++) { b.push([]); for (c = 0; c < SIZE; c++) b[r].push(0); }
  return b;
}
function cloneBoard(b) { return b.map(function (row) { return row.slice(); }); }
function emptyCells(b) {
  var cells = [], r, c;
  for (r = 0; r < SIZE; r++) for (c = 0; c < SIZE; c++)
    if (b[r][c] === 0) cells.push({ r: r, c: c });
  return cells;
}
/* Spawn a 2 (90%) or 4 (10%) on a random empty cell. Returns cell or null. */
function addRandomTile(b, rng) {
  rng = rng || Math.random;
  var cells = emptyCells(b);
  if (!cells.length) return null;
  var cell = cells[Math.min(cells.length - 1, Math.floor(rng() * cells.length))];
  b[cell.r][cell.c] = rng() < 0.9 ? 2 : 4;
  return cell;
}
/* Slide one line toward index 0, merging equal neighbours once.
   [2,2,2,2] -> [4,4,0,0] gained 8 ; [2,2,4,0] -> [4,4,0,0] gained 4
   (the fresh 4 must NOT merge again in the same move). */
function slideLine(line) {
  var vals = line.filter(function (v) { return v !== 0; });
  var out = [], gained = 0, i;
  for (i = 0; i < vals.length; i++) {
    if (i + 1 < vals.length && vals[i] === vals[i + 1]) {
      out.push(vals[i] * 2); gained += vals[i] * 2; i++;
    } else out.push(vals[i]);
  }
  while (out.length < SIZE) out.push(0);
  return { line: out, gained: gained };
}
function boardsEqual(a, b) {
  for (var r = 0; r < SIZE; r++) for (var c = 0; c < SIZE; c++)
    if (a[r][c] !== b[r][c]) return false;
  return true;
}
/* Move a numeric board. Returns {board, gained, moved}. Input untouched. */
function moveBoard(board, dir) {
  if (!DIRS[dir]) return { board: cloneBoard(board), gained: 0, moved: false };
  var out = emptyBoard(), gained = 0, i, j, res, line;
  for (i = 0; i < SIZE; i++) {
    line = [];
    for (j = 0; j < SIZE; j++) {
      if (dir === "left")       line.push(board[i][j]);
      else if (dir === "right") line.push(board[i][SIZE - 1 - j]);
      else if (dir === "up")    line.push(board[j][i]);
      else if (dir === "down")  line.push(board[SIZE - 1 - j][i]);
    }
    res = slideLine(line); gained += res.gained;
    for (j = 0; j < SIZE; j++) {
      if (dir === "left")       out[i][j] = res.line[j];
      else if (dir === "right") out[i][SIZE - 1 - j] = res.line[j];
      else if (dir === "up")    out[j][i] = res.line[j];
      else if (dir === "down")  out[SIZE - 1 - j][i] = res.line[j];
    }
  }
  return { board: out, gained: gained, moved: !boardsEqual(board, out) };
}
function canMove(b) {
  if (emptyCells(b).length) return true;
  var r, c;
  for (r = 0; r < SIZE; r++) for (c = 0; c < SIZE; c++) {
    if (c + 1 < SIZE && b[r][c] === b[r][c + 1]) return true;
    if (r + 1 < SIZE && b[r][c] === b[r + 1][c]) return true;
  }
  return false;
}
function hasWon(b) {
  for (var r = 0; r < SIZE; r++) for (var c = 0; c < SIZE; c++)
    if (b[r][c] >= 2048) return true;
  return false;
}
var Logic = {
  SIZE: SIZE, DIRS: DIRS, emptyBoard: emptyBoard, cloneBoard: cloneBoard,
  emptyCells: emptyCells, addRandomTile: addRandomTile, slideLine: slideLine,
  moveBoard: moveBoard, canMove: canMove, hasWon: hasWon, boardsEqual: boardsEqual
};
if (typeof module !== "undefined" && module.exports) module.exports = Logic;
if (typeof window !== "undefined") window.Game2048Logic = Logic;
