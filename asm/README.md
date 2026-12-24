# 2048 — pure x86-64 assembly

A complete 2048 game for the Linux terminal, written in pure x86-64
assembly (GNU assembler syntax) with **direct syscalls only** — no libc,
no ncurses, no libraries at all. The standalone binary is a few kilobytes.

## Build & run

```sh
make        # as --64 + ld, produces ./2048
./2048
```

Requires only GNU binutils (`as`, `ld`) on x86-64 Linux and a terminal
with ANSI truecolor support.

## Controls

| Key | Action |
| --- | --- |
| Arrow keys / WASD | Move tiles |
| R | Restart |
| C | Continue after reaching 2048 |
| Q / Esc / Ctrl-C | Quit |

## Features

- 4×4 board with the original 2048 tile palette (truecolor ANSI)
- Score, persistent best score (`.2048-best` in the working directory),
  and move counter
- Raw terminal mode via `ioctl(TCGETS/TCSETS)`, restored on exit
- Random tiles from the `getrandom` syscall (90% two, 10% four)
- Flicker-free rendering: each frame is built in memory and emitted with
  a single `write` syscall
- Spawn/merge pop animation, win detection at 2048 with continue option,
  game-over detection when no moves remain

## How it works

The board is 16 bytes of exponents (0 = empty, 1 = 2, 2 = 4, …,
11 = 2048). One generic move routine handles all four directions through
a table of line index orderings: gather a line edge-first, compact, merge
equal neighbours once, scatter back. Rendering appends ANSI escapes and
text into a frame buffer with tiny helper routines.

## Test mode

```sh
printf 'board:2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0\nL\n' | ./2048 --test
# board:4,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0
# score:8
```

`--test` applies one pure move (no random spawn) so merge logic can be
verified automatically.
