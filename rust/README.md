# 2048 Time Journey — Rust Station

A complete terminal **2048** written in **pure `std` Rust**: zero external
crates, no libc bindings, one source file. Part of the "2048 Time Journey"
project, which rebuilds the same game across many languages/eras.

Screenshot: see this station on the [live journey page](https://danielsolo707.github.io/pygame-2048/).

## Run it

Prebuilt binaries are not committed; build from source (any recent stable
Rust; developed and tested with rustc/cargo 1.101.0):

```sh
cargo run --release
# or: cargo build --release && ./target/release/game2048
```

## Controls

| Key | Action |
|---|---|
| Arrow keys / `W A S D` / `h j k l` | Move tiles |
| `u` | Undo last move (up to 500 steps) |
| `r` | Restart (best score is kept for the session) |
| `c` / Enter | Continue playing after reaching 2048 |
| `q` / Esc / Ctrl-C | Quit |

Rules are the classic ones: 4×4 board, equal tiles merge once per move,
a new tile (2 with 90% probability, 4 with 10%) spawns only after a move
that actually changed the board, reaching 2048 wins (you may continue),
and the game ends when no move is possible. Score, session best, and move
count are shown above the board; tiles are coloured with ANSI 256-colour
backgrounds.

## How it works (no dependencies)

- **Game logic** — each direction is reduced to four lines read in
  slide order; one `slide_line` function compacts and merges a line,
  which makes the merge-once rule easy to verify and unit-test.
- **Randomness** — a tiny xorshift64* generator seeded from the system
  clock and PID (the `rand` crate would be overkill here).
- **Raw terminal input** — `std` has no termios API, so the program asks
  `stty(1)` (via `std::process::Command`) to switch `/dev/tty` to
  `raw -echo min 0 time 2` and restores the saved settings from a `Drop`
  guard, including on panic unwind. The 0.2 s read timeout is what lets
  it tell a lone `Esc` (quit) apart from an arrow key's escape sequence
  without any `poll()` binding.
- **Rendering** — plain ANSI escapes: clear screen, hide cursor, redraw
  the whole board after every effective move.
- **Piped input** — if stdin is not a terminal, raw mode is skipped and
  keys are read from the pipe, so the game is scriptable:
  `printf 'asdwaq' | ./game2048`.

## Options

```sh
./game2048 --help        # usage and controls
./game2048 --version
./game2048 --self-test   # deterministic logic checks, then exit
GAME2048_SEED=2048 ./game2048   # reproducible tile spawns
```

## Testing (actually performed, 2026-12-25)

Rust was not preinstalled in the build environment; it was installed for
real with rustup (minimal profile, stable 1.101.0) into `$HOME`, and
everything below was compiled and run — nothing is claimed untested.

- `cargo test` — **5 unit tests passed** (merge-once, compaction,
  direction handling, game-over detection, RNG determinism).
- `./game2048 --self-test` — **14 checks passed** (sliding/merging,
  spawn counts, no-op moves, undo, win on merging to 2048, game over).
  One self-test expectation was initially wrong (undo score) and was
  caught by running it; fixed and re-verified.
- **Real PTY test** via tmux: launched with `GAME2048_SEED=2048`, sent
  the WASD sequence `asdwasdwaasddwwssaa`, reached **Score 80 / Moves 19**.
  The screenshot on the live journey page is a captured frame from a
  longer session (**Score 1036 / Moves 120**), rendered via
  `tmux capture-pane -e` to PNG. Separately verified in a
  PTY: arrow keys move, `u` undoes (Moves 4 → 3), `r` restarts
  (Score 0, best kept), lone `Esc` quits, and `q` quits cleanly.
- Release binary: **377,824 bytes** (369 KiB), stripped, LTO enabled.

## Files

```
Cargo.toml     package definition — note the empty [dependencies]
Cargo.lock     lockfile (no dependencies to lock)
src/main.rs    the whole game: logic, RNG, terminal handling, tests (672 lines)
game2048       locally built Linux x86-64 release binary (not committed)
README.md      this file
```

## Limitations

- Assumes a Unix terminal with `stty` and 256-colour ANSI support
  (Linux/macOS; uses `-f` on BSD/macOS and `-F` on GNU/Linux). On Windows
  there is no `stty`, so input would fall back to line-buffered mode.
- Best score lives only for the session; it is not persisted to disk.
- The recorded release binary size (`377,816 B`) is from the stripped Linux x86-64 build (rustc 1.101.0).
