# 2048 — the C station (c. 2006)

One game, many eras. This is the **C** stop of the "2048 Time Journey":
the sliding-tile game as a small freeware Unix program of about **2006**
would have been written — a single `.c` file, a Makefile, raw terminal
input, ANSI colour, and a best score kept in a dotfile in your home
directory. No engine, no framework, no dependencies beyond libc.

Screenshot: see this station on the [live journey page](https://danielsolo707.github.io/pygame-2048/).

## Build and run

```sh
make            # gcc -O2 -Wall -Wextra -std=c99 -o 2048 main.c
./2048
```

That is all. If you don't have `make`, the one gcc line above is the
whole build.

## How to play

| Key | Action |
|---|---|
| Arrow keys or `W` `A` `S` `D` (also `hjkl`) | slide the tiles |
| `R` | restart |
| `Q` (or Ctrl-C) | quit |

Standard 2048 rules: tiles slide as far as they can, equal tiles merge
into one worth double (each tile merges at most once per move), and a
new 2 (90%) or 4 (10%) appears after every successful move. Reach the
**2048** tile and the game congratulates you — and lets you keep going.
The game ends when the board is full and no two neighbours match.
Your best score is saved in `~/.2048_best`, the way programs of the era
kept their state.

Extras: `./2048 --seed N` plays a reproducible game, and
`./2048 --test` runs the built-in merge-logic self tests.

## The feel of the era

Around 2006 this is exactly how a terminal game shipped: you downloaded
a tarball, ran `make`, and played in xterm or GNOME Terminal. Input is
read character by character by putting the terminal into raw mode with
`termios`; the screen is redrawn with ANSI escape codes; colour comes
from the xterm 256-colour palette (new and exciting at the time),
approximating the cream-and-orange tiles of the original web 2048.
There is no animation — the board simply redraws, instantly, the way
terminal games always had. The whole game is about 460 lines of C in
one file, and the compiled binary is roughly 22 KB.

## An honest note about ncurses

ncurses would have been the canonical library for this in 2006, and it
was the first choice here. In the environment this station was built
in, however, only the ncurses *runtime* library was present
(`libncurses.so.6`); the development headers (`ncurses.h`) were not
installed, `apt-get install libncurses-dev` could not locate the
package, and `apt-get update` did not complete. Rather than fake it,
the game uses the other period-correct approach: pure ANSI escapes
plus `termios`, which needs nothing beyond libc and runs in any
terminal. On a machine with ncurses headers the game would look and
play the same; only the plumbing would differ.

## Testing

- `./2048 --test` — 22 self tests covering merge rules (including
  no-chain-merge cases like `[2,2,4,0] -> [4,4,0,0]`), all four move
  directions, score accounting, and win/lose detection.
- The game was also driven end-to-end through a pseudo-terminal:
  arrow keys and WASD, a full heuristic game to game-over (score
  1940, best tile 128), `R` restart, and a clean `Q` exit with the
  terminal restored. The screenshot on the live journey page is a real
  frame from that session, rendered from the game's own ANSI output.
