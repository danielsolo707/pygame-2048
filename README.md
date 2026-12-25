# 2048: A Time Journey

[![CI](https://github.com/danielsolo707/pygame-2048/actions/workflows/python-package.yml/badge.svg)](https://github.com/danielsolo707/pygame-2048/actions/workflows/python-package.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![Play in browser](https://img.shields.io/badge/play-GitHub%20Pages-brightgreen)](https://danielsolo707.github.io/pygame-2048/)
![Stations](https://img.shields.io/badge/stations-9-blue)

**▶ [Play the web station in your browser](https://danielsolo707.github.io/pygame-2048/)** — no install, just open it and slide.

[![The 2048 Time Journey on GitHub Pages](docs/shots/web.png)](https://danielsolo707.github.io/pygame-2048/)

**Contents:** [The heart of the journey](#the-heart-of-the-journey) ·
[The nine stations](#the-nine-stations) · [Travelling the line](#travelling-the-line) ·
[How to play](#how-to-play-every-station) · [Testing](#an-honest-note-on-testing) ·
[Repository map](#repository-map) · [License](#license)

What if I had learned to program forty years ago? Twenty years ago?
Ten years ago — or next year?

Same person. Same first game. Nine different answers.

This repository holds one small game — 2048, the sliding-tile puzzle —
rebuilt nine times, each time in the tools and idiom of a different era.
Not ports in the strict sense: each station asks *how would this game
have been written by someone learning to program then?* A tarball and a
Makefile. A university Java course. A single HTML file. A language so new
it warns you not to use it.

The rules never change. Slide the tiles, merge equal neighbours once per
move, a new 2 (90%) or 4 (10%) appears, reach 2048 if you can. Everything
else — the language, the terminal tricks, the size of the binary, the
shape of the code — is the era talking.

## The heart of the journey

One of these nine is not a reconstruction. It's the real thing.

The **Python + Pygame** version in the root of this repository
([`main.py`](https://github.com/danielsolo707/pygame-2048/blob/main/main.py) and [`game/`](https://github.com/danielsolo707/pygame-2048/tree/main/game)) is the first program I
ever wrote — built by hand, without AI assistance, back when every bug
was mine and every fix felt like a small victory.

> **This is where I started.**

Every other station in this journey orbits that one. The assembly version
asks how far down the machine goes. The Rust and Blood versions ask where
things are heading. But the Python game is the origin point: proof that
the journey began with one person, one editor, and a grid of numbers that
finally merged the way they were supposed to.

## The nine stations

| # | Era | Language | Lines | Size | Station |
|---|-----|----------|------:|-----:|---------|
| 1 | The deep past | x86-64 Assembly | 1,172 | 13,104 B | [`asm/`](asm/) |
| 2 | c. 2006 | C | 458 | 21,768 B | [`c/`](c/) |
| 3 | c. 2010 | C++ | 660 | 45,696 B | [`cpp/`](cpp/) |
| 4 | c. 2012 | Java | 858 | 24,637 B | [`java/`](java/) |
| 5 | c. 2016 | JavaScript + Canvas | 635 | 26,154 B | [`web/`](web/) |
| 6 | c. 2022 | Python + Pygame | 471 | 14,825 B | [`main.py`](https://github.com/danielsolo707/pygame-2048/blob/main/main.py) + [`game/`](https://github.com/danielsolo707/pygame-2048/tree/main/game) |
| 7 | The modern era | Go | 456 + 129 | 1,605,784 B | [`go-or-ts/`](go-or-ts/) |
| 8 | 2026 | Rust | 683 | 377,816 B | [`rust/`](rust/) |
| 9 | 2026, pre-alpha | Blood 0.0.23 | 377 | 243,976 B | [`blood/`](blood/) |

Line counts are `wc -l` of the main source file(s), tests included
except Go, where they are listed separately (456 + 129). Sizes are
measured from the actual source files and builds, and they are not all
measuring the same thing — that is rather the point. Assembly and Go
are fully static; C, C++, Rust and Blood are native binaries that still
lean on the system libc. Java's number is just its compiled classes; the JVM it needs is not counted.
The web version is one self-contained HTML file. Python's is source code,
with the interpreter and Pygame living outside it. Go ships its runtime
inside a single static binary, and you can see exactly what that costs —
and what it buys.

In a hurry? [Play station 5 in the browser](https://danielsolo707.github.io/pygame-2048/),
then read station 6 — the original. Screenshots of every station live on that same page.

## Travelling the line

### 1. Assembly — the deep past

No libc. No libraries. Direct syscalls, a board of sixteen bytes, and
1,172 lines to earn a 12.8 KiB binary. This is programming with nothing
between you and the machine: raw terminal mode via `ioctl`, randomness
from `getrandom`, each frame built in memory and sent out in a single
`write`. Everything later stations get for free, this one builds by hand.

Needs GNU binutils (`as` and `ld`) and `make`, on x86-64 Linux.

```sh
cd asm && make && ./2048
```

### 2. C — c. 2006

The freeware Unix program of its day: one `.c` file, a Makefile, ANSI
colour, a best score in a dotfile in your home directory. You downloaded
a tarball, ran `make`, and played. (An honest footnote: ncurses would
have been the canonical choice, but its development headers weren't
available in the build environment, so this station uses the other
period-correct approach — ANSI escapes plus `termios` raw mode. The
folder's README tells the whole story.)

Needs a C compiler (`gcc`) and `make`.

```sh
cd c && make && ./2048
```

### 3. C++ — c. 2010

The game-programming book era: small clean classes, each with one job —
`Board`, terminal and game become objects, and the terminal restores
itself in its destructor. No framework. The board is drawn three terminal rows per tile in truecolor, like the web
original shrunk into your terminal. Object orientation as it was taught:
structure first, and the structure is what makes the logic testable.

Needs a C++ compiler (`g++`) and `make`.

```sh
cd cpp && make && ./2048
```

### 4. Java — c. 2012

The university / enterprise stop. Plain classes with Javadoc, no build
tool, nothing newer than Java 7. It runs anywhere the JVM runs — and
quietly reveals the era's bargain: 24,637 B of classes, plus an entire
virtual machine underneath. Java has no portable raw-terminal API, so
single keypresses are coaxed out of `stty`, with a line-mode fallback
when that isn't possible.

Needs a JDK (Java 7 or newer).

```sh
cd java && javac Main.java && java Main
```

### 5. JavaScript + Canvas — c. 2016

The mid-2010s web: one HTML file, vanilla JavaScript, a `<canvas>`, no
libraries, no build step, no network requests. Tiles became objects with
identity, so they could *slide* and *pop* instead of teleporting. This is
also the version you can play right now, with nothing installed:
**[play it in your browser](https://danielsolo707.github.io/pygame-2048/)**.
Arrow keys/WASD/hjkl or swipe on touch; `U` (or `Z`) undoes the last move
up to 20 steps back, `R` restarts. The page works down to 320 px wide.

Needs only a web browser.

```sh
# open web/index.html in any browser — that's the whole install
```

### 6. Python + Pygame — c. 2022 · where I started

The heart of the journey, and the only station that isn't a
reconstruction. 457 lines, 14,168 B of source, written by a beginner
with no AI to ask — just documentation, trial, error, and the particular
joy of a merge finally working. If you read one version to understand
what this repository is about, read this one.

Needs Python and Pygame.

```sh
pip install pygame
python main.py   # from the repository root
```

### 7. Go — the modern era

Standard library only, zero dependencies, one static binary you can copy
anywhere and run. The folder is named `go-or-ts` because that was the
honest question at the start — Go or TypeScript? Go won because a real
toolchain could be fetched and the game genuinely built and tested with
it. The 1.53 MiB binary is the receipt for that convenience: the runtime
travels with you.

Needs a Go toolchain. Prebuilt binaries are not committed to this
repository, so build it yourself:

```sh
cd go-or-ts && make && ./2048
```

### 8. Rust — 2026

Pure `std`, zero crates, one source file. The modern systems answer:
memory safety without a garbage collector, and a compiler that argues
with you until the code is right. Even here there are hand-rolled parts —
a tiny xorshift generator instead of the `rand` crate, `stty` for raw
mode because `std` has no termios API — but the safety net underneath is
new, and you feel it.

Needs `cargo` (the Rust toolchain). Prebuilt binaries are not
committed to this repository, so build it with:

```sh
cd rust && cargo run --release
```

### 9. Blood — 2026, just released, pre-alpha

The last station isn't history yet. Blood is a brand-new systems
language (written on v0.0.22, verified on **v0.0.23**), explicitly
pre-alpha: no backward compatibility promised, not for production. 377
lines, tests included — the fewest on the journey — and a 238 KiB
binary (up from 142.7 KiB in v0.0.22 as the pre-alpha toolchain evolved). Building a
complete game in a language this young means meeting its rough edges personally. That's
the point of ending here: the journey doesn't stop at the present, it
leans into whatever comes next.

Needs the Blood toolchain (and Clang 16+ on Linux x86-64); see
[`blood/README.md`](blood/README.md) for install instructions. Prebuilt
binaries are not committed to this repository.

```sh
cd blood && blood build -o ./game2048 && ./game2048
```

## How to play (every station)

Arrow keys or **WASD** slide the tiles. Equal tiles merge into one worth
double, at most once per move — `[2, 2, 4]` becomes `[4, 4]`, never
`[8]`. A new tile appears after every move that changes the board.
Reach **2048** to win, then keep going if you like. The game ends when
the board is full and no two neighbours match. Most stations add `R` to
restart and `Q` to quit; each folder's README lists its exact controls.

## An honest note on testing

Every station here was actually built and actually played — not just
written. The terminal versions were driven in a real pseudo-terminal
(arrow keys, WASD, restart, quit) and their merge logic checked with
built-in self-tests or unit tests: the no-double-merge rule, all four
directions, win and game-over detection, spawn behaviour. The web
version's logic was tested under Node and played through with a stubbed
DOM. That browser logic now lives in one file, `web/core.js`; the
journey page and the standalone `web/index.html` both embed it verbatim
(checked in CI by `tools/embed_logic.py --check` and `tests/js/`), so
there is only one copy to edit. GitHub Actions also builds and
self-tests the C, C++, Go, Java and Rust stations on every push; the
Python suite runs on three Python versions. Where a station hit a real
limitation — missing ncurses headers, a Go toolchain that had to be
fetched first, a pre-alpha language — its README says so plainly
instead of papering over it.

That honesty is part of the exhibit. These are small programs, and none
of them pretends to be more than it is. But each one runs, each one
plays a complete game of 2048, and each one shows its era's idea of what
"a program" is: a few kilobytes of syscalls, a dotfile in your home
directory, a virtual machine, a single HTML file, a static binary, a
borrow checker, a language that hasn't reached 1.0.

And in the middle of the line, where the journey really began, a Python
file written by someone who was just starting — and kept going.

## Repository map

```text
main.py, game/, tests/   the original Python + Pygame version (station 6)
asm/  c/  cpp/  java/    the compiled-era stations (1-4)
web/                     the standalone playable HTML file (station 5)
web/core.js              the one copy of the browser 2048 rules, embedded into
                         web/index.html and docs/index.html
go-or-ts/  rust/  blood/ the modern and future stations (7-9)
docs/                    the GitHub Pages journey site (index.html + shots/)
tools/                   update_stats.py (keeps README/site numbers honest),
                         embed_logic.py (syncs core.js into both pages),
                         make_og.py (rebuilds the 1200x630 social preview)
tests/                   pytest for the Python game; tests/js/ for web/core.js
.github/workflows/       CI (pytest, Node logic tests, station builds, stats
                         check) and Pages deploy
```

Each station folder has its own short README: what it is, what it needs,
how to build and play it. The journey page at
<https://danielsolo707.github.io/pygame-2048/> is generated from the same
repository, with a screenshot and the measured size of every station.

## License

MIT — see [`LICENSE`](LICENSE) in the root of this repository. Play it,
fork it, rebuild it in the language of *your* era.
