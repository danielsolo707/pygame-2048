# 2048 — Java Terminal Edition

The **Java station** of the *2048 Time Journey*: the same game rebuilt in the
idiom of each era. This stop is the university / enterprise Java world of
about **2012** — plain classes with Javadoc, no build tool, no external
dependencies, and nothing newer than Java 7 language features (no lambdas,
no `var`, no text blocks).

Screenshot: see this station on the [live journey page](https://danielsolo707.github.io/pygame-2048/).

## Build and run

You need a JDK (7 or newer; tested on Amazon Corretto 17, an OpenJDK
build — see *Testing* below).

```sh
javac Main.java
java Main
```

That is all. There is no Maven/Gradle project to configure and nothing to
download: the whole game is the single file `Main.java`, containing a
handful of clean classes:

| Class      | Responsibility                                                        |
|------------|-----------------------------------------------------------------------|
| `Main`     | Entry point and command-line options                                  |
| `Game`     | Board, sliding/merging, score, win/lose detection, one-level undo     |
| `Terminal` | ANSI rendering and keyboard input (raw tty mode, line-mode fallback)  |
| `BestScore`| Persists the best score in `~/.java-2048.properties`                  |
| `SelfTest` | Dependency-free checks of the merge rules (`--self-test`)             |

## How to play

Slide all tiles with **W A S D** or the **arrow keys**. Equal tiles that
collide merge into one tile worth double, at most once per move
(`2 2 4` becomes `4 4`, never `8`). After every successful move a new
`2` (90%) or `4` (10%) appears. Reach **2048** to win — you may keep
playing for a higher score. The game ends when the board is full and no
two neighbouring tiles can merge.

| Key            | Action                                   |
|----------------|------------------------------------------|
| `W`/`A`/`S`/`D` or arrows | Slide up / left / down / right |
| `U`            | Undo the last move                       |
| `R`            | Restart (asks for confirmation first)    |
| `Q` or `Esc`   | Quit                                     |

## Terminal handling

Java has no portable raw-terminal API, so on Unix the program puts the tty
into raw mode by calling `stty` (saving the previous settings and restoring
them on exit, including Ctrl-C, via a shutdown hook). That is what makes
single key presses and arrow keys work. If raw mode is unavailable —
Windows, a pipe, an IDE console — the game falls back to line mode: type a
letter and press Enter.

Tiles are drawn with 256-colour ANSI background codes in the classic 2048
palette. For a monochrome terminal use `--plain` (also honoured:
`NO_COLOR`, `TERM=dumb`).

## Options

```
java Main [--plain] [--seed <number>]   play (seed = reproducible tile spawns)
java Main --self-test                   run the built-in rule checks
java Main --help | --version
```

## Testing

The build machine had no JDK installed, so a portable Amazon Corretto
17.0.21.1 JDK was downloaded and used for real compilation and runs:

- `javac -Xlint:all Main.java` compiles with no warnings. It also compiles
  with `-source 7 -target 7` (only the expected "source 7 is obsolete"
  warnings from the newer compiler), matching the c. 2012 target.
- `java Main --self-test` — all 22 checks pass: merge rules (including gap
  merges and the no-double-merge rule), spawning, scoring, undo, blocked
  moves, the win condition, and game-over detection.
- The game was driven interactively through a pseudo-terminal: a seeded
  160-move game (WASD mixed with arrow keys) reaching a 256 tile and a
  score of 2188, plus undo, restart cancel/confirm, quit, and Ctrl-C —
  with the tty settings (canonical mode + echo) verified restored after
  both quit and Ctrl-C. Line mode over a pipe was tested too.
- The screenshot on the live journey page is rendered from the actual
  ANSI bytes captured from that pseudo-terminal run (seed 361, after
  move 160) — not a mock-up.
