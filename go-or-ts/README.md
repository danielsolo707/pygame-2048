# 2048 — Go station

A complete terminal implementation of **2048** in pure Go: standard library
only, zero external dependencies, ANSI 256-colour rendering, raw-mode
keyboard input.

Screenshot: see this station on the [live journey page](https://danielsolo707.github.io/pygame-2048/).

## Which language, honestly?

This station was "Go **or** TypeScript". The build machine had Node 24 but
**no Go toolchain**, so a real, limited install was attempted first: the
official Go 1.23.4 linux/amd64 tarball (71 MB) was downloaded from go.dev
(~105 s on this link) and unpacked into `/tmp`. It worked
(`go version go1.23.4 linux/amd64`), so the game is written in **Go**, not
TypeScript. Nothing was faked: the binary in this folder was compiled by
that toolchain, and `go test` below ran on it too.

## Play

```sh
./2048            # run the binary you just built
./2048 -seed 42   # reproducible board (same seed = same spawns)
```

Or build it yourself (any Go ≥ 1.21):

```sh
go build -trimpath -ldflags="-s -w" -o 2048 .
# or simply: make
```

### Controls

| Key | Action |
|---|---|
| Arrow keys, `WASD`, or `HJKL` | Slide tiles |
| `R` | Restart |
| `C` | Continue playing after reaching 2048 |
| `Q`, `Esc`, `Ctrl-C` | Quit |

Rules are the classic ones: 4×4 board, equal tiles merge once per move
(`[2 2 2 2]` → `[4 4]`, never `[8]`), a new 2 (90%) or 4 (10%) spawns after
every effective move, score is the sum of merged tiles. Making 2048 shows a
win screen (continue or restart); a full board with no equal neighbours is
game over. The best score persists in `~/.2048-best`. The freshly spawned
tile is drawn bold.

## Layout

| File | What |
|---|---|
| `game.go` | Pure game logic (board, slide/merge, spawn, win/lose) — no terminal code |
| `main.go` | Terminal UI: raw mode via Linux `termios` ioctls, ANSI rendering, key parsing |
| `game_test.go` | Unit tests for merge rules, directions, no-op moves, win/lose, seeded boards |
| `2048` | Built locally by `make` (linux/amd64 static binary, stripped, ~1.6 MB; not committed) |

Raw mode is done by hand with `TCGETS`/`TCSETS` ioctls instead of
`golang.org/x/term`, which keeps the module dependency-free. If stdin is not
a terminal, the game still runs in cooked/pipe mode.

## Tests (actually run)

```sh
go vet ./...    # clean
go test -v ./...  # 6/6 PASS: slide/merge table, merge+spawn, 4 directions,
                  # no-op move spawns nothing, win + game-over, seeded board
```

Plus a PTY drive of the real binary: arrow keys and WASD moved the board
(move counter 0→6), `R` reset it to 0, and `Q`, `Esc`, and `Ctrl-C` each
exited cleanly with code 0. The screenshot on the live journey page is a
real captured ANSI frame (Score 652, Moves 82, max tile 64), rendered to
PNG with its original 256-colour palette.

## Limitations

- Raw-mode termios struct is Linux-specific (tested on linux/amd64); on
  other platforms it falls back to cooked input rather than failing.
- No slide animation — the board redraws instantly each move.
- Best score is a plain file in `$HOME`; no config, no undo, no themes.
