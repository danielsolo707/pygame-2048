# 2048 — C++ Terminal Edition

*Station: classic object-oriented C++, the game-programming era of circa 2010.*

A complete game of 2048 in a single `main.cpp`: small, clean classes with
clear responsibilities, no framework, nothing beyond the C++ standard
library, ANSI escape codes and POSIX `termios` raw mode. The board is drawn
with truecolor ANSI backgrounds in the original 2048 palette, three
terminal rows per tile, so it reads like the web original shrunk into your
terminal.

## Build and run

```sh
make          # g++ -std=c++11 -O2 -Wall -Wextra
./2048
```

Options:

```sh
./2048 --seed 42     # reproducible game (same spawns every run)
./2048 --self-test   # verify the merge logic, no terminal needed
./2048 --help
```

Requires a POSIX terminal (Linux/macOS) with ANSI truecolor support.
The best score is kept in `.2048-best` in the working directory.

## Controls

| Key | Action |
| --- | --- |
| Arrow keys or `W` `A` `S` `D` (also `hjkl`) | Slide the tiles |
| `R` | Restart |
| `Q` or `Esc` | Quit |
| `C` / `Enter` / `Space` | Keep going after reaching 2048 |

## Rules

- 4×4 board; every move slides all tiles until they hit a wall or another
  tile, and equal neighbours merge into their sum — at most once per move,
  so `[2, 2, 4]` becomes `[4, 4]`, never `[8]`.
- After each move that changes the board, a new tile spawns on a random
  empty cell: a 2 with 90% probability, a 4 with 10%.
- Merging adds the new tile's value to the score. Making a 2048 tile wins;
  you may keep playing for a higher score. The game ends when the board is
  full and no two neighbours match.
- The most recently spawned tile is shown in bold.

## Design

Three classes, each with one job — the way a 2010 game-programming book
would have taught it:

- **`Board`** — the grid and every rule (slide, merge, spawn, win/lose
  detection). Pure logic, no I/O, which is what makes `--self-test`
  possible. All four directions share one merge routine: each row/column is
  read as a line ordered from the edge the tiles slide towards, merged, and
  written back.
- **`Terminal`** — puts stdin into raw mode with `termios` (restored by the
  destructor), and decodes arrow-key escape sequences, WASD, `Q`, `R`, `C`.
  A lone `Esc` quits; `Esc` followed within 50 ms by `[A`/`[B`/`[C`/`[D`
  is an arrow.
- **`Game`** — the main loop, score/best/move bookkeeping, and rendering.
  Each frame is built in a string and written in one go (alternate screen,
  cursor hidden, home-and-overwrite), so there is no flicker.

## Tests

```sh
make test     # runs ./2048 --self-test
```

The self-test drives `Board` directly: pair merges, the no-chain-merge
rule, gap closing, leftmost-pair priority, right/up directions, blocked
moves, game-over and win detection, and the two-tile opening.
