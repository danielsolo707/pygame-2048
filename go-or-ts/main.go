// Command 2048 is a complete terminal implementation of the 2048
// sliding-tile game: pure Go, standard library only, ANSI rendering,
// raw-mode keyboard input (arrow keys and WASD).
package main

import (
	"flag"
	"fmt"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"syscall"
	"time"
	"unsafe"
)

// --- raw terminal (Linux termios via ioctl, no external dependency) ---

type termios struct {
	Iflag, Oflag, Cflag, Lflag uint32
	Line                       byte
	Cc                         [32]byte
	Ispeed, Ospeed             uint32
}

const (
	tcgets = 0x5401
	tcsets = 0x5402
	icanon = 0x0002
	echo   = 0x0008
	isig   = 0x0001
	vmin   = 6
	vtime  = 5
)

func ioctlTermios(fd uintptr, request uintptr, t *termios) error {
	_, _, errno := syscall.Syscall(syscall.SYS_IOCTL, fd, request, uintptr(unsafe.Pointer(t)))
	if errno != 0 {
		return errno
	}
	return nil
}

// makeRaw switches stdin to raw mode and returns a restore function.
// If stdin is not a terminal it returns a no-op restore and the game
// still works in cooked/pipe mode.
func makeRaw() func() {
	fd := os.Stdin.Fd()
	var old termios
	if err := ioctlTermios(fd, tcgets, &old); err != nil {
		return func() {}
	}
	raw := old
	raw.Lflag &^= icanon | echo | isig
	raw.Cc[vmin] = 1
	raw.Cc[vtime] = 0
	if err := ioctlTermios(fd, tcsets, &raw); err != nil {
		return func() {}
	}
	return func() { _ = ioctlTermios(fd, tcsets, &old) }
}

// --- best-score persistence (~/.2048-best) ---

func bestPath() string {
	home, err := os.UserHomeDir()
	if err != nil {
		return ""
	}
	return filepath.Join(home, ".2048-best")
}

func loadBest() int {
	data, err := os.ReadFile(bestPath())
	if err != nil {
		return 0
	}
	n, _ := strconv.Atoi(strings.TrimSpace(string(data)))
	return n
}

func saveBest(best int) {
	if p := bestPath(); p != "" {
		_ = os.WriteFile(p, []byte(strconv.Itoa(best)+"\n"), 0o644)
	}
}

// --- rendering ---

// tileStyle maps a tile value to an ANSI 256-colour background/foreground.
func tileStyle(v int) (bg, fg int) {
	switch v {
	case 2:
		return 223, 240
	case 4:
		return 222, 240
	case 8:
		return 215, 231
	case 16:
		return 209, 231
	case 32:
		return 203, 231
	case 64:
		return 196, 231
	case 128:
		return 221, 240
	case 256:
		return 220, 240
	case 512:
		return 214, 240
	case 1024:
		return 208, 231
	case 2048:
		return 226, 16
	default: // 4096 and beyond
		return 129, 231
	}
}

func render(g *Game) string {
	var b strings.Builder
	b.WriteString("\x1b[H") // cursor home; alternate screen avoids scrollback spam
	b.WriteString("\x1b[1m  2048\x1b[0m   the Go station of the time journey\r\n")
	fmt.Fprintf(&b, "  Score: %-8d Best: %-8d Moves: %d\x1b[K\r\n\r\n", g.Score, g.Best, g.Moves)

	border := func(left, mid, right string) {
		b.WriteString("  " + left + strings.Repeat("──────"+mid, Size-1) + "──────" + right + "\r\n")
	}
	border("┌", "┬", "┐")
	for r := 0; r < Size; r++ {
		b.WriteString("  │")
		for c := 0; c < Size; c++ {
			v := g.Board[r][c]
			if v == 0 {
				b.WriteString("\x1b[48;5;236m\x1b[38;5;240m   ·  \x1b[0m│")
				continue
			}
			bg, fg := tileStyle(v)
			bold := ""
			if g.LastSpawn == [2]int{r, c} {
				bold = "\x1b[1m" // highlight the tile that just spawned
			}
			fmt.Fprintf(&b, "\x1b[48;5;%dm\x1b[38;5;%dm%s%6d\x1b[0m│", bg, fg, bold, v)
		}
		b.WriteString("\r\n")
		if r < Size-1 {
			border("├", "┼", "┤")
		}
	}
	border("└", "┴", "┘")

	switch {
	case g.Over:
		fmt.Fprintf(&b, "\r\n  \x1b[1;31mGame over!\x1b[0m Final score: %d   [R] restart   [Q] quit\x1b[K\r\n", g.Score)
	case g.Won && !g.KeepGoing:
		b.WriteString("\r\n  \x1b[1;32mYou made 2048 — you win!\x1b[0m   [C] continue   [R] restart   [Q] quit\x1b[K\r\n")
	default:
		b.WriteString("\r\n  Arrows / WASD / HJKL: move   [R] restart   [Q] quit\x1b[K\r\n")
	}
	return b.String()
}

// --- input ---

type action int

const (
	actNone action = iota
	actMove
	actRestart
	actQuit
	actContinue
)

// parseKey decodes one keypress from buf, returning the action, the
// direction (for actMove) and how many bytes were consumed.
func parseKey(buf []byte) (action, Direction, int) {
	if len(buf) == 0 {
		return actNone, 0, 0
	}
	// Arrow keys: ESC [ A/B/C/D or ESC O A/B/C/D.
	if buf[0] == 0x1b {
		if len(buf) >= 3 && (buf[1] == '[' || buf[1] == 'O') {
			switch buf[2] {
			case 'A':
				return actMove, Up, 3
			case 'B':
				return actMove, Down, 3
			case 'C':
				return actMove, Right, 3
			case 'D':
				return actMove, Left, 3
			}
			return actNone, 0, 3
		}
		return actQuit, 0, 1 // bare Esc
	}
	switch buf[0] {
	case 3: // Ctrl-C (ISIG is off in raw mode)
		return actQuit, 0, 1
	case 'q', 'Q':
		return actQuit, 0, 1
	case 'r', 'R':
		return actRestart, 0, 1
	case 'c', 'C':
		return actContinue, 0, 1
	case 'w', 'W', 'k', 'K':
		return actMove, Up, 1
	case 's', 'S', 'j', 'J':
		return actMove, Down, 1
	case 'a', 'A', 'h', 'H':
		return actMove, Left, 1
	case 'd', 'D', 'l', 'L':
		return actMove, Right, 1
	}
	return actNone, 0, 1
}

func main() {
	seed := flag.Int64("seed", 0, "RNG seed for a reproducible board (0 = current time)")
	flag.Parse()
	if *seed == 0 {
		*seed = time.Now().UnixNano()
	}

	g := NewGame(*seed, loadBest())

	restore := makeRaw()
	// Alternate screen + hide cursor; always undo on the way out.
	fmt.Print("\x1b[?1049h\x1b[?25l\x1b[2J")
	defer func() {
		fmt.Print("\x1b[?25h\x1b[?1049l")
		restore()
		saveBest(g.Best)
		fmt.Printf("2048 — final score %d, best %d. Bye!\n", g.Score, g.Best)
	}()

	fmt.Print(render(g))
	buf := make([]byte, 64)
	for {
		n, err := os.Stdin.Read(buf)
		if err != nil || n == 0 {
			return // EOF / closed stdin
		}
		keys := buf[:n]
		for len(keys) > 0 {
			act, dir, used := parseKey(keys)
			keys = keys[used:]
			switch act {
			case actQuit:
				return
			case actRestart:
				g.Reset()
			case actContinue:
				if g.Won {
					g.KeepGoing = true
				}
			case actMove:
				if g.Won && !g.KeepGoing {
					continue // wait for C / R / Q on the win screen
				}
				g.Move(dir)
			}
			fmt.Print(render(g))
		}
	}
}
