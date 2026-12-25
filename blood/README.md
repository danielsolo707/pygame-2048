# 2048 in Blood

A complete terminal 2048 game written in [Blood](https://github.com/anomalyco/blood),
the new systems language from the OpenCode/Anomaly team.

> **Warning: Blood is early pre-alpha** (released 2026-12-22, no backward
> compatibility before 1.0, unaudited crypto/TLS — do not use in production).
> Originally written with Blood v0.0.22 and rebuilt/verified on **Blood
> v0.0.23**; expect the language and its tooling to keep shifting under it.

Screenshot: see this station on the [live journey page](https://danielsolo707.github.io/pygame-2048/).

## Play

Controls: **WASD** or **arrow keys** to slide, **R** to restart, **Q**
(or Ctrl-C) to quit. Merge equal tiles to reach 2048; you can keep playing
after winning. Score, session best, and move count are shown above the board.

## Build and run

Blood needs Clang 16+ on Linux x86-64. Install it (the installer verifies
SHA-256 checksums and installs into `~/.blood`):

```sh
curl -fsSLO https://github.com/anomalyco/blood/raw/HEAD/tools/install/install.sh
sh install.sh
export PATH="$HOME/.blood/bin:$PATH"
blood --version   # blood 0.0.22
```

> Tip from this build: if `/tmp` is a small tmpfs, the download fails with
> `curl: (23) Failure writing output to destination`. Point `TMPDIR` at a
> roomy private directory first, e.g. `mkdir -p ~/.blood-tmp && chmod 700
> ~/.blood-tmp && TMPDIR=$HOME/.blood-tmp sh install.sh`.

Then, in this directory:

```sh
blood check          # type/ownership check
blood test           # 6 unit tests (merge rules, win, game over, keys)
blood lint           # 0 findings
blood build -o ./game2048
./game2048
```

`pty_test.py` drives the built binary in a real PTY (WASD, arrow keys,
restart, quit), asserts the game state, and writes the final frame to
`blood/blood.png` (the live journey page embeds a WebP copy of the
captured frame):

```sh
python3 pty_test.py
```

## Implementation notes

- One file, `main.blood` (376 lines including tests). The board is a flat
  `Vec<u64>` of 16 cells; one `slide(dir)` handles all four directions by
  mapping each line's positions through `cell_index`, so merge rules exist
  exactly once.
- Raw terminal mode comes from the standard library
  (`std.sys.Tty.raw_mode` / `restore`), input is read byte-by-byte via
  `std.sys.Stdio.read_in`, and a tiny state machine reassembles split
  `ESC [ X` arrow-key sequences. Rendering is hand-written ANSI 256-colour.
- Random spawns use `std.rand.seeded(std.sys.Clock.now())`; a new tile is
  a 4 with 10% probability, otherwise a 2.
- No external packages: an earlier experiment with `pkg/terminal` was
  dropped — `std.sys.Tty` in std was all this game needed.
- Built binary: 243,976 bytes (238 KiB), stripped x86-64 ELF (rebuilt and
  verified with Blood v0.0.23 and Clang 18 on Linux x86-64; foreground
  contrast for `8` and `128+` is fixed in `main.blood`). Previously
  146,112 B on Blood v0.0.22.

## Blood first impressions (v0.0.22)

- `blood guide` / `blood guide language|std|ui` plus `blood map --sig` and
  `blood show --docs` were enough to learn the language in-session; the
  shipped `skills/blood/SKILL.md` matches.
- Effects are explicit and pleasant: `main() needs { std.sys.Stdio,
  std.sys.Tty, std.sys.Clock }` says exactly what the program touches.
- `let` is mutable by default (no `let mut`); ownership errors come with
  concrete fixes ("write `move` on that parameter, or `.clone()` it").
- Gotchas hit: `move` is a keyword (a method cannot be named `move`),
  untyped integer literals are refused in some positions (`assert 1 + 1 == 2`
  needs `1u64` suffixes), and `blood lint` flags test-only helpers as
  unwired exports.
