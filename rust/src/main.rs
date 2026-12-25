//! 2048 Time Journey — Rust station.
//!
//! A complete terminal 2048 written in pure `std` Rust: zero external
//! crates, no libc bindings. Raw terminal mode is obtained by invoking
//! `stty(1)` through `std::process::Command` (and restored on exit via
//! a `Drop` guard); rendering is plain ANSI escape sequences; randomness
//! is a small xorshift64* generator seeded from the system clock.
//!
//! Controls: arrow keys or WASD (hjkl also works), `u` undo, `r` restart,
//! `c` continue after reaching 2048, `q` / Esc / Ctrl-C quit.
//!
//! `game2048 --self-test` runs deterministic logic checks and exits;
//! `GAME2048_SEED=<u64>` makes tile spawns reproducible.

use std::env;
use std::io::{self, IsTerminal, Read, Write};
use std::process::Command;
use std::time::{SystemTime, UNIX_EPOCH};

const SIZE: usize = 4;
type Board = [[u32; SIZE]; SIZE];

// ---------------------------------------------------------------- RNG

/// xorshift64* — tiny, fast, good enough for spawning tiles.
struct Rng(u64);

impl Rng {
    fn new(seed: u64) -> Self {
        // xorshift must never be seeded with 0.
        Rng(if seed == 0 { 0x9E37_79B9_7F4A_7C15 } else { seed })
    }

    fn from_clock() -> Self {
        if let Ok(s) = env::var("GAME2048_SEED") {
            if let Ok(seed) = s.trim().parse::<u64>() {
                return Rng::new(seed);
            }
        }
        let nanos = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .map(|d| d.as_nanos() as u64)
            .unwrap_or(0x2545_F491_4F6C_DD1D);
        let pid = std::process::id() as u64;
        Rng::new(nanos ^ (pid << 32) ^ 0x9E37_79B9_7F4A_7C15)
    }

    fn next_u64(&mut self) -> u64 {
        let mut x = self.0;
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        self.0 = x;
        x.wrapping_mul(0x2545_F491_4F6C_DD1D)
    }

    /// Uniform-ish value in `0..n` (n is tiny here; modulo bias is moot).
    fn below(&mut self, n: usize) -> usize {
        (self.next_u64() % n as u64) as usize
    }
}

// ---------------------------------------------------------------- game

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
enum Dir {
    Left,
    Right,
    Up,
    Down,
}

/// Slide one line toward index 0, merging each pair at most once.
/// Returns the new line and the score gained from merges.
fn slide_line(line: [u32; SIZE]) -> ([u32; SIZE], u64) {
    let tiles: Vec<u32> = line.into_iter().filter(|&v| v != 0).collect();
    let mut out = [0u32; SIZE];
    let mut gained = 0u64;
    let mut write = 0usize;
    let mut read = 0usize;
    while read < tiles.len() {
        if read + 1 < tiles.len() && tiles[read] == tiles[read + 1] {
            out[write] = tiles[read] * 2;
            gained += out[write] as u64;
            read += 2;
        } else {
            out[write] = tiles[read];
            read += 1;
        }
        write += 1;
    }
    (out, gained)
}

/// Coordinates of line `i` (row or column) in slide order for `dir`:
/// index 0 of the returned array is the edge tiles move toward.
fn line_coords(dir: Dir, i: usize) -> [(usize, usize); SIZE] {
    match dir {
        Dir::Left => [(i, 0), (i, 1), (i, 2), (i, 3)],
        Dir::Right => [(i, 3), (i, 2), (i, 1), (i, 0)],
        Dir::Up => [(0, i), (1, i), (2, i), (3, i)],
        Dir::Down => [(3, i), (2, i), (1, i), (0, i)],
    }
}

fn board_can_move(board: &Board) -> bool {
    for r in 0..SIZE {
        for c in 0..SIZE {
            if board[r][c] == 0 {
                return true;
            }
            if c + 1 < SIZE && board[r][c] == board[r][c + 1] {
                return true;
            }
            if r + 1 < SIZE && board[r][c] == board[r + 1][c] {
                return true;
            }
        }
    }
    false
}

struct Snapshot {
    board: Board,
    score: u64,
    moves: u64,
    won: bool,
    win_ack: bool,
}

struct Game {
    board: Board,
    score: u64,
    best: u64,
    moves: u64,
    won: bool,
    win_ack: bool,
    over: bool,
    history: Vec<Snapshot>,
}

impl Game {
    fn new(rng: &mut Rng) -> Self {
        let mut game = Game {
            board: [[0; SIZE]; SIZE],
            score: 0,
            best: 0,
            moves: 0,
            won: false,
            win_ack: false,
            over: false,
            history: Vec::new(),
        };
        game.spawn(rng);
        game.spawn(rng);
        game
    }

    fn restart(&mut self, rng: &mut Rng) {
        self.board = [[0; SIZE]; SIZE];
        self.score = 0;
        self.moves = 0;
        self.won = false;
        self.win_ack = false;
        self.over = false;
        self.history.clear();
        self.spawn(rng);
        self.spawn(rng);
    }

    /// Place a 2 (90%) or 4 (10%) on a random empty cell.
    fn spawn(&mut self, rng: &mut Rng) {
        let empty: Vec<(usize, usize)> = (0..SIZE)
            .flat_map(|r| (0..SIZE).map(move |c| (r, c)))
            .filter(|&(r, c)| self.board[r][c] == 0)
            .collect();
        if empty.is_empty() {
            return;
        }
        let (r, c) = empty[rng.below(empty.len())];
        self.board[r][c] = if rng.below(10) == 0 { 4 } else { 2 };
    }

    /// Apply a move. Returns true iff the board changed (only then does
    /// a new tile spawn, per the rules of 2048).
    fn apply_move(&mut self, dir: Dir, rng: &mut Rng) -> bool {
        let mut next = [[0u32; SIZE]; SIZE];
        let mut gained = 0u64;
        for i in 0..SIZE {
            let coords = line_coords(dir, i);
            let line = [
                self.board[coords[0].0][coords[0].1],
                self.board[coords[1].0][coords[1].1],
                self.board[coords[2].0][coords[2].1],
                self.board[coords[3].0][coords[3].1],
            ];
            let (slid, g) = slide_line(line);
            gained += g;
            for (k, &(r, c)) in coords.iter().enumerate() {
                next[r][c] = slid[k];
            }
        }
        if next == self.board {
            return false;
        }

        if self.history.len() >= 500 {
            self.history.remove(0);
        }
        self.history.push(Snapshot {
            board: self.board,
            score: self.score,
            moves: self.moves,
            won: self.won,
            win_ack: self.win_ack,
        });

        self.board = next;
        self.score += gained;
        if self.score > self.best {
            self.best = self.score;
        }
        self.moves += 1;
        self.spawn(rng);

        if !self.won && self.board.iter().flatten().any(|&v| v >= 2048) {
            self.won = true;
        }
        self.over = !board_can_move(&self.board);
        true
    }

    fn undo(&mut self) -> bool {
        match self.history.pop() {
            Some(s) => {
                self.board = s.board;
                self.score = s.score;
                self.moves = s.moves;
                self.won = s.won;
                self.win_ack = s.win_ack;
                self.over = false;
                true
            }
            None => false,
        }
    }
}

// ------------------------------------------------------- raw terminal

/// RAII guard: puts the tty into raw-ish mode (via `stty`) and restores
/// the saved settings on drop — including on panic unwind. When stdin is
/// not a terminal (piped input), it is a no-op and input is read as-is.
struct RawGuard {
    saved: Option<String>,
    via_dev_tty: bool,
}

impl RawGuard {
    fn new() -> Self {
        if !io::stdin().is_terminal() {
            return RawGuard { saved: None, via_dev_tty: false };
        }
        // Prefer addressing /dev/tty explicitly; fall back to stdin.
        for via_dev_tty in [true, false] {
            if let Some(saved) = stty_get(via_dev_tty) {
                // raw: no echo, no line buffering, no signal chars.
                // min 0 time 2: read() times out after 0.2s with no
                // input, which lets us tell a lone Esc from an arrow
                // key's escape sequence without any libc poll().
                if stty_set(via_dev_tty, &["raw", "-echo", "min", "0", "time", "2"]) {
                    return RawGuard { saved: Some(saved), via_dev_tty };
                }
            }
        }
        RawGuard { saved: None, via_dev_tty: false }
    }
}

impl Drop for RawGuard {
    fn drop(&mut self) {
        if let Some(saved) = self.saved.take() {
            let _ = stty_set(self.via_dev_tty, &[saved.as_str()]);
        }
    }
}

fn stty_command(via_dev_tty: bool) -> Command {
    let mut cmd = Command::new("stty");
    if via_dev_tty {
        // BSD/macOS stty uses -f; GNU/Linux stty uses -F.
        let flag = if cfg!(any(
            target_os = "macos",
            target_os = "freebsd",
            target_os = "openbsd",
            target_os = "netbsd"
        )) {
            "-f"
        } else {
            "-F"
        };
        cmd.args([flag, "/dev/tty"]);
    }
    cmd
}

fn stty_get(via_dev_tty: bool) -> Option<String> {
    let out = stty_command(via_dev_tty).arg("-g").output().ok()?;
    if !out.status.success() {
        return None;
    }
    let s = String::from_utf8_lossy(&out.stdout).trim().to_string();
    if s.is_empty() { None } else { Some(s) }
}

fn stty_set(via_dev_tty: bool, args: &[&str]) -> bool {
    stty_command(via_dev_tty)
        .args(args)
        .stdout(std::process::Stdio::null())
        .stderr(std::process::Stdio::null())
        .status()
        .map(|s| s.success())
        .unwrap_or(false)
}

// ---------------------------------------------------------------- input

#[derive(Clone, Copy, PartialEq, Eq)]
enum Action {
    Move(Dir),
    Restart,
    Undo,
    Continue,
    Quit,
    Ignore,
    Timeout,
}

enum ByteRead {
    Byte(u8),
    Timeout,
    Eof,
}

fn read_byte(input: &mut impl Read, is_tty: bool) -> ByteRead {
    let mut buf = [0u8; 1];
    match input.read(&mut buf) {
        Ok(1) => ByteRead::Byte(buf[0]),
        Ok(_) => {
            if is_tty {
                ByteRead::Timeout
            } else {
                ByteRead::Eof
            }
        }
        Err(e) if e.kind() == io::ErrorKind::Interrupted => ByteRead::Timeout,
        Err(_) => ByteRead::Eof,
    }
}

fn read_action(input: &mut impl Read, is_tty: bool) -> Action {
    let byte = match read_byte(input, is_tty) {
        ByteRead::Byte(b) => b,
        ByteRead::Timeout => return Action::Timeout,
        ByteRead::Eof => return Action::Quit,
    };
    match byte {
        3 => Action::Quit, // Ctrl-C arrives as a byte in raw mode
        b'q' | b'Q' => Action::Quit,
        b'r' | b'R' => Action::Restart,
        b'u' | b'U' => Action::Undo,
        b'c' | b'C' | b'\r' | b'\n' => Action::Continue,
        b'w' | b'W' | b'k' | b'K' => Action::Move(Dir::Up),
        b's' | b'S' | b'j' | b'J' => Action::Move(Dir::Down),
        b'a' | b'A' | b'h' | b'H' => Action::Move(Dir::Left),
        b'd' | b'D' | b'l' | b'L' => Action::Move(Dir::Right),
        0x1b => {
            // Escape sequence (arrows) or a lone Esc (= quit). The tty
            // read timeout distinguishes them; piped input just blocks
            // for the next byte, which is fine for scripted keys.
            match read_byte(input, is_tty) {
                ByteRead::Timeout | ByteRead::Eof => Action::Quit,
                ByteRead::Byte(b'[') | ByteRead::Byte(b'O') => {
                    match read_byte(input, is_tty) {
                        ByteRead::Byte(b'A') => Action::Move(Dir::Up),
                        ByteRead::Byte(b'B') => Action::Move(Dir::Down),
                        ByteRead::Byte(b'C') => Action::Move(Dir::Right),
                        ByteRead::Byte(b'D') => Action::Move(Dir::Left),
                        _ => Action::Ignore,
                    }
                }
                ByteRead::Byte(_) => Action::Ignore,
            }
        }
        _ => Action::Ignore,
    }
}

// ------------------------------------------------------------- rendering

/// (background, foreground) as ANSI 256-colour parameters per tile value.
fn tile_style(value: u32) -> (&'static str, &'static str) {
    match value {
        0 => ("48;5;236", "38;5;240"),
        2 => ("48;5;223", "38;5;238"),
        4 => ("48;5;222", "38;5;238"),
        8 => ("48;5;215", "1;38;5;231"),
        16 => ("48;5;209", "1;38;5;231"),
        32 => ("48;5;203", "1;38;5;231"),
        64 => ("48;5;196", "1;38;5;231"),
        128 => ("48;5;220", "1;38;5;238"),
        256 => ("48;5;214", "1;38;5;231"),
        512 => ("48;5;208", "1;38;5;231"),
        1024 => ("48;5;202", "1;38;5;231"),
        2048 => ("48;5;226", "1;38;5;238"),
        _ => ("48;5;201", "1;38;5;231"),
    }
}

fn cell(value: u32, label: bool) -> String {
    let (bg, fg) = tile_style(value);
    let text = if !label {
        String::new()
    } else if value == 0 {
        "·".to_string()
    } else {
        value.to_string()
    };
    let width = 8usize;
    let len = text.chars().count();
    let left = (width - len) / 2;
    let right = width - len - left;
    format!("\x1b[{bg};{fg}m{}{text}{}\x1b[0m", " ".repeat(left), " ".repeat(right))
}

fn render(game: &Game) -> String {
    let mut s = String::new();
    s.push_str("\x1b[H\x1b[2J"); // home + clear
    s.push_str("\x1b[1;38;5;214m  2048\x1b[0m \x1b[1mTIME JOURNEY\x1b[0m");
    s.push_str("  \x1b[38;5;245m· Rust station · pure std, zero crates\x1b[0m\r\n");
    s.push_str(&format!(
        "  Score \x1b[1m{}\x1b[0m   Best \x1b[1m{}\x1b[0m   Moves \x1b[1m{}\x1b[0m\r\n",
        game.score, game.best, game.moves
    ));

    let border = |left: &str, mid: &str, right: &str| -> String {
        let seg = "─".repeat(8);
        format!("  {left}{seg}{mid}{seg}{mid}{seg}{mid}{seg}{right}\r\n")
    };
    s.push_str(&border("┌", "┬", "┐"));
    for r in 0..SIZE {
        for sub in 0..3 {
            s.push_str("  │");
            for c in 0..SIZE {
                s.push_str(&cell(game.board[r][c], sub == 1));
                s.push('│');
            }
            s.push_str("\r\n");
        }
        if r + 1 < SIZE {
            s.push_str(&border("├", "┼", "┤"));
        }
    }
    s.push_str(&border("└", "┴", "┘"));

    if game.over {
        s.push_str("  \x1b[1;38;5;196mGAME OVER\x1b[0m — no moves left. ");
        s.push_str("\x1b[1mr\x1b[0m restart · \x1b[1mu\x1b[0m undo · \x1b[1mq\x1b[0m quit\r\n");
    } else if game.won && !game.win_ack {
        s.push_str("  \x1b[1;38;5;226m★ YOU MADE 2048! ★\x1b[0m ");
        s.push_str("\x1b[1mc\x1b[0m continue · \x1b[1mr\x1b[0m restart · \x1b[1mq\x1b[0m quit\r\n");
    } else {
        s.push_str(
            "  \x1b[38;5;245mArrows / WASD move · u undo · r restart · q quit\x1b[0m\r\n",
        );
    }
    s
}

// -------------------------------------------------------------- self-test

fn self_test() -> i32 {
    let mut checks = 0;
    let mut check = |name: &str, ok: bool| {
        checks += 1;
        println!("[{}] {name}", if ok { "PASS" } else { "FAIL" });
        assert!(ok, "self-test failed: {name}");
    };

    check("slide merges a pair once", slide_line([2, 2, 2, 2]) == ([4, 4, 0, 0], 8));
    check("slide does not chain-merge", slide_line([4, 4, 8, 0]) == ([8, 8, 0, 0], 8));
    check("slide compacts gaps", slide_line([0, 2, 0, 2]) == ([4, 0, 0, 0], 4));
    check("slide keeps distinct tiles", slide_line([2, 4, 8, 16]) == ([2, 4, 8, 16], 0));
    check("slide empty line", slide_line([0, 0, 0, 0]) == ([0, 0, 0, 0], 0));

    let full_dead: Board = [
        [2, 4, 2, 4],
        [4, 2, 4, 2],
        [2, 4, 2, 4],
        [4, 2, 4, 2],
    ];
    check("checkerboard is game over", !board_can_move(&full_dead));
    let mut full_alive = full_dead;
    full_alive[0][1] = 2;
    check("adjacent pair can move", board_can_move(&full_alive));

    let mut rng = Rng::new(42);
    let mut game = Game::new(&mut rng);
    let tiles = game.board.iter().flatten().filter(|&&v| v != 0).count();
    check("new game spawns exactly two tiles", tiles == 2);

    // Deterministic move: a lone pair must merge left and score 4.
    game.board = [[0; SIZE]; SIZE];
    game.board[0][2] = 2;
    game.board[0][3] = 2;
    game.score = 0;
    let changed = game.apply_move(Dir::Left, &mut rng);
    check("move left merges and scores", changed && game.board[0][0] == 4 && game.score == 4);
    let after = game.board.iter().flatten().filter(|&&v| v != 0).count();
    check("a tile spawns after a real move", after == 2);

    // A move that changes nothing must not spawn or score.
    game.board = [[0; SIZE]; SIZE];
    game.board[0][0] = 2;
    let changed = game.apply_move(Dir::Left, &mut rng);
    check("no-op move changes nothing", !changed && game.board[0][0] == 2);

    // Undo restores the pre-move board and score (the no-op move above
    // pushed no snapshot, so this undoes the merging move).
    check("undo works", game.undo());
    check(
        "undo restores board and score",
        game.score == 0 && game.board[0][2] == 2 && game.board[0][3] == 2,
    );

    // Reaching 2048 sets the win flag.
    game.board = [[0; SIZE]; SIZE];
    game.board[0][0] = 1024;
    game.board[0][1] = 1024;
    game.won = false;
    game.apply_move(Dir::Left, &mut rng);
    check("merging to 2048 wins", game.won && game.board[0][0] == 2048);

    println!("self-test: all {checks} checks passed");
    0
}

// ------------------------------------------------------------------ main

fn print_help() {
    println!("2048 Time Journey — Rust station (pure std, zero dependencies)");
    println!();
    println!("USAGE: game2048 [--help | --version | --self-test]");
    println!();
    println!("CONTROLS:");
    println!("  Arrow keys / WASD / hjkl   move tiles");
    println!("  u                          undo last move");
    println!("  r                          restart");
    println!("  c                          continue after reaching 2048");
    println!("  q / Esc / Ctrl-C           quit");
    println!();
    println!("ENVIRONMENT:");
    println!("  GAME2048_SEED=<u64>        reproducible tile spawns");
}

fn main() {
    let args: Vec<String> = env::args().skip(1).collect();
    match args.first().map(|s| s.as_str()) {
        Some("--help") | Some("-h") => return print_help(),
        Some("--version") | Some("-V") => {
            return println!("game2048 {}", env!("CARGO_PKG_VERSION"));
        }
        Some("--self-test") => std::process::exit(self_test()),
        Some(other) => {
            eprintln!("unknown argument: {other} (try --help)");
            std::process::exit(2);
        }
        None => {}
    }

    let mut rng = Rng::from_clock();
    let mut game = Game::new(&mut rng);
    let is_tty = io::stdin().is_terminal();
    let guard = RawGuard::new();
    let mut input = io::stdin().lock();
    let mut out = io::stdout().lock();

    let _ = write!(out, "\x1b[?25l"); // hide cursor
    let _ = write!(out, "{}", render(&game));
    let _ = out.flush();

    loop {
        let action = read_action(&mut input, is_tty);
        let mut dirty = true;
        match action {
            Action::Timeout | Action::Ignore => dirty = false,
            Action::Quit => break,
            Action::Restart => game.restart(&mut rng),
            Action::Undo => dirty = game.undo(),
            Action::Continue => {
                if game.won && !game.win_ack {
                    game.win_ack = true;
                } else {
                    dirty = false;
                }
            }
            Action::Move(dir) => {
                if game.over || (game.won && !game.win_ack) {
                    dirty = false;
                } else {
                    dirty = game.apply_move(dir, &mut rng);
                }
            }
        }
        if dirty {
            let _ = write!(out, "{}", render(&game));
            let _ = out.flush();
        }
    }

    let _ = write!(out, "\x1b[?25h\r\n"); // show cursor again
    let _ = out.flush();
    drop(guard); // restore terminal before the farewell line
    println!(
        "Final score: {} (best {}, {} moves). Thanks for travelling through time!",
        game.score, game.best, game.moves
    );
}

// ------------------------------------------------------------------ tests

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn slide_merges_once() {
        assert_eq!(slide_line([2, 2, 2, 2]), ([4, 4, 0, 0], 8));
        assert_eq!(slide_line([2, 2, 4, 4]), ([4, 8, 0, 0], 12));
        assert_eq!(slide_line([4, 4, 8, 0]), ([8, 8, 0, 0], 8));
    }

    #[test]
    fn slide_compacts() {
        assert_eq!(slide_line([0, 0, 2, 0]), ([2, 0, 0, 0], 0));
        assert_eq!(slide_line([0, 2, 0, 2]), ([4, 0, 0, 0], 4));
    }

    #[test]
    fn directions_slide_to_the_right_edge() {
        let mut rng = Rng::new(7);
        let mut game = Game::new(&mut rng);
        game.board = [[0; SIZE]; SIZE];
        game.board[1][0] = 2;
        game.board[1][1] = 2;
        assert!(game.apply_move(Dir::Right, &mut rng));
        assert_eq!(game.board[1][3], 4);

        game.board = [[0; SIZE]; SIZE];
        game.board[0][2] = 8;
        game.board[1][2] = 8;
        assert!(game.apply_move(Dir::Down, &mut rng));
        assert_eq!(game.board[3][2], 16);
    }

    #[test]
    fn game_over_detection() {
        let dead: Board = [[2, 4, 2, 4], [4, 2, 4, 2], [2, 4, 2, 4], [4, 2, 4, 2]];
        assert!(!board_can_move(&dead));
        let mut alive = dead;
        alive[3][3] = 0;
        assert!(board_can_move(&alive));
    }

    #[test]
    fn rng_is_deterministic_per_seed() {
        let mut a = Rng::new(123);
        let mut b = Rng::new(123);
        for _ in 0..100 {
            assert_eq!(a.next_u64(), b.next_u64());
        }
    }
}
