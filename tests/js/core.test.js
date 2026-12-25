// Tests for the shared browser logic in web/core.js (run with: node --test tests/js/).
"use strict";
const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const Logic = require("../../web/core.js");

const ROOT = path.resolve(__dirname, "..", "..");

function seeded(seed) {
  let s = seed >>> 0;
  return function () {
    s = (Math.imul(s, 1664525) + 1013904223) >>> 0;
    return s / 4294967296;
  };
}

test("slideLine merges equal neighbours once and scores the merged value", () => {
  assert.deepEqual(Logic.slideLine([2, 2, 4, 0]), { line: [4, 4, 0, 0], gained: 4 });
  assert.deepEqual(Logic.slideLine([2, 2, 2, 2]), { line: [4, 4, 0, 0], gained: 8 });
  assert.deepEqual(Logic.slideLine([0, 2, 0, 2]), { line: [4, 0, 0, 0], gained: 4 });
  assert.deepEqual(Logic.slideLine([4, 4, 8, 8]), { line: [8, 16, 0, 0], gained: 24 });
  assert.deepEqual(Logic.slideLine([2, 4, 8, 16]), { line: [2, 4, 8, 16], gained: 0 });
  assert.deepEqual(Logic.slideLine([0, 0, 0, 2]), { line: [2, 0, 0, 0], gained: 0 });
  assert.deepEqual(Logic.slideLine([0, 0, 0, 0]), { line: [0, 0, 0, 0], gained: 0 });
});

test("a freshly merged tile does not merge again in the same move", () => {
  // [4,4,8,0] -> [8,8,0,0], never 16.
  assert.deepEqual(Logic.slideLine([4, 4, 8, 0]), { line: [8, 8, 0, 0], gained: 8 });
  // [2,2,4,4]: two separate pairs, not a cascade.
  assert.deepEqual(Logic.slideLine([2, 2, 4, 4]), { line: [4, 8, 0, 0], gained: 12 });
  // [2,2,2,0]: first pair merges, the third 2 is left alone.
  assert.deepEqual(Logic.slideLine([2, 2, 2, 0]), { line: [4, 2, 0, 0], gained: 4 });
});

test("moveBoard handles all four directions and leaves input untouched", () => {
  const board = [
    [2, 2, 0, 0],
    [4, 0, 0, 4],
    [0, 0, 0, 0],
    [2, 0, 2, 0],
  ];
  const snapshot = JSON.stringify(board);
  const left = Logic.moveBoard(board, "left");
  assert.deepEqual(left.board, [
    [4, 0, 0, 0],
    [8, 0, 0, 0],
    [0, 0, 0, 0],
    [4, 0, 0, 0],
  ]);
  assert.equal(left.gained, 4 + 8 + 4);
  assert.equal(left.moved, true);
  assert.equal(JSON.stringify(board), snapshot, "moveBoard must not mutate its input");

  const right = Logic.moveBoard(board, "right");
  assert.deepEqual(right.board, [
    [0, 0, 0, 4],
    [0, 0, 0, 8],
    [0, 0, 0, 0],
    [0, 0, 0, 4],
  ]);
  assert.equal(right.gained, 16);

  const up = Logic.moveBoard(board, "up");
  assert.deepEqual(up.board, [
    [2, 2, 2, 4],
    [4, 0, 0, 0],
    [2, 0, 0, 0],
    [0, 0, 0, 0],
  ]);
  assert.equal(up.gained, 0);
  assert.equal(up.moved, true);

  const down = Logic.moveBoard(board, "down");
  assert.deepEqual(down.board, [
    [0, 0, 0, 0],
    [2, 0, 0, 0],
    [4, 0, 0, 0],
    [2, 2, 2, 4],
  ]);
  assert.equal(down.gained, 0);

  const stuck = [[2, 4, 2, 4], [4, 2, 4, 2], [2, 4, 2, 4], [4, 2, 4, 2]];
  assert.equal(Logic.moveBoard(stuck, "left").moved, false);
  assert.deepEqual(Logic.moveBoard(board, "sideways").moved, false);
});

test("canMove and hasWon", () => {
  const full = [[2, 4, 2, 4], [4, 2, 4, 2], [2, 4, 2, 4], [4, 2, 4, 2]];
  assert.equal(Logic.canMove(full), false);
  assert.equal(Logic.canMove([[2, 4, 2, 4], [4, 2, 4, 2], [2, 4, 2, 4], [4, 2, 0, 2]]), true);
  const mergeable = [[2, 4, 2, 4], [4, 2, 4, 2], [2, 4, 2, 4], [4, 2, 4, 4]];
  assert.equal(Logic.canMove(mergeable), true);
  assert.equal(Logic.hasWon([[2048, 0, 0, 0], [0, 0, 0, 0], [0, 0, 0, 0], [0, 0, 0, 0]]), true);
  assert.equal(Logic.hasWon(mergeable), false);
});

test("addRandomTile spawns 2 (90%) or 4 (10%) on an empty cell", () => {
  const b = Logic.emptyBoard();
  const cell = Logic.addRandomTile(b, seeded(7));
  assert.ok(cell && b[cell.r][cell.c] !== 0);
  assert.ok([2, 4].includes(b[cell.r][cell.c]));
  const full = [[2, 4, 2, 4], [4, 2, 4, 2], [2, 4, 2, 4], [4, 2, 4, 2]];
  assert.equal(Logic.addRandomTile(full, seeded(1)), null);
});

test("random play: tile sum is conserved, powers of two only, moved flag honest", () => {
  const dirs = ["left", "right", "up", "down"];
  const rng = seeded(20261225);
  let moves = 0;
  for (let game = 0; game < 40; game++) {
    let board = Logic.emptyBoard();
    Logic.addRandomTile(board, rng);
    Logic.addRandomTile(board, rng);
    for (let step = 0; step < 150; step++) {
      const before = board.flat().reduce((a, v) => a + v, 0);
      const dir = dirs[Math.floor(rng() * 4)];
      const res = Logic.moveBoard(board, dir);
      assert.equal(res.moved, res.board.flat().some((v, i) => v !== board.flat()[i]));
      // A move only slides and merges equal pairs, so the tile sum is conserved.
      const after = res.board.flat().reduce((a, v) => a + v, 0);
      assert.equal(after, before);
      for (const v of res.board.flat()) {
        assert.ok(v === 0 || (v >= 2 && (v & (v - 1)) === 0), "not a power of two: " + v);
      }
      // moved is false exactly when the board comes back unchanged.
      assert.equal(res.moved, JSON.stringify(res.board) !== JSON.stringify(board));
      if (!res.moved) continue;
      moves++;
      board = res.board;
      Logic.addRandomTile(board, rng);
      if (!Logic.canMove(board)) break;
    }
  }
  assert.ok(moves > 1000, "expected a real game simulation, got " + moves + " moves");
});

test("web/index.html and docs/index.html both embed web/core.js verbatim", () => {
  const core = fs.readFileSync(path.join(ROOT, "web", "core.js"), "utf8");
  const begin = "/* ==== embedded from web/core.js (generated by tools/embed_logic.py) ==== */\n";
  const end = "/* ==== end of embedded web/core.js ==== */\n";
  const expected = begin + core + end;
  for (const page of ["web/index.html", "docs/index.html"]) {
    const html = fs.readFileSync(path.join(ROOT, page), "utf8");
    const a = html.indexOf(begin);
    assert.notEqual(a, -1, page + " has no embed markers");
    const b = html.indexOf(end, a);
    const block = html.slice(a, b + end.length);
    assert.equal(block, expected, page + " is out of sync with web/core.js");
    assert.equal(html.indexOf(begin, a + 1), -1, page + " embeds the logic twice");
  }
});
