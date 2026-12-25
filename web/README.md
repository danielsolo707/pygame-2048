# 2048 — Web Station (JavaScript + HTML5 Canvas, c. 2016)

Part of the **2048 Time Journey**: the same game rebuilt in the tools of
different eras. This station is the mid-2010s web — one self-contained
HTML file, vanilla JavaScript, an HTML5 `<canvas>` board, no libraries,
no build step, no network requests.

Screenshot: see this station on the [live journey page](https://danielsolo707.github.io/pygame-2048/).

## Run

Open `index.html` in any browser (double-click it, or serve the folder
with any static server). That is all — CSS and JS are inline.

## How to play

- **Arrow keys** or **WASD** (also `hjkl`) to slide all tiles.
- **Swipe** on touch screens, or drag with the mouse.
- `U` or `Z` (also `Ctrl/Cmd+Z`) or the **Undo** button takes back the
  last move, up to 20 moves deep. Undo also revives a lost or won board.
- `R` or the **New Game** button restarts.
- Two tiles with the same number merge into one; reach **2048** to win,
  then keep going if you like. The game ends when the board is full and
  no two neighbours match.
- Score is shown live with a floating `+N` on merges; the best score is
  kept in `localStorage`.
- Layout adapts down to 320 CSS px; swipe gestures work on touch screens.

## Implementation notes

- The board is drawn on a HiDPI-aware canvas (backing store scaled by
  `devicePixelRatio`), sized responsively up to 500 CSS px.
- Tiles are objects with identity, so each one animates from its old
  cell to its new cell (110 ms ease-out slide); a merging tile slides
  into its target, which then pops with the doubled value, and the newly
  spawned tile (2 with 90% probability, 4 with 10%) scales in.
- Classic 2048 palette (`#faf8ef` page, `#bbada0` board, the original
  tile colours, dark "super" tiles beyond 2048).
- The pure game logic (`slideLine`, `moveBoard`, `addRandomTile`,
  `canMove`, `hasWon`, …) is DOM-free at the top of the script and is
  exported via `module.exports` when present, so it can be unit-tested
  under Node by extracting the `<script>` block — the browser game uses
  the same rules over animated tile objects.

## Tests performed

- **Node logic tests** (script extracted from `index.html`): line
  sliding/merging incl. the no-double-merge rule (`[2,2,4] → [4,4]`),
  moves in all four directions with exact boards and gained score,
  input-board immutability, no-op detection, win/lose detection,
  deterministic spawn (position and 2-vs-4) plus a 2,000-sample spawn
  distribution check (~10% fours), and 50 random playouts asserting
  tile-sum preservation across moves and power-of-two tiles throughout.
- **Node DOM-stub playthrough**: the actual browser code path (canvas
  context, keyboard handler, `requestAnimationFrame`, `localStorage`)
  was stubbed and a full game was played by dispatching key events
  until the game-over overlay appeared, then restarted via the
  New Game handler — verifying two starting tiles, sane tile counts,
  score/best updates, and a clean restart.
- **HTML validation (basic)**: parsed with Python's `html.parser` —
  doctype present, all tags balanced, canvas present, zero external
  references.
