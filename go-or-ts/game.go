package main

import "math/rand"

// Direction is a slide direction on the board.
type Direction int

const (
	Up Direction = iota
	Down
	Left
	Right
)

// Size is the board edge length.
const Size = 4

// Game holds the full state of one 2048 session. It has no terminal
// dependencies so the rules can be unit-tested directly.
type Game struct {
	Board     [Size][Size]int
	Score     int
	Best      int
	Moves     int
	Won       bool // a 2048 tile has been created at least once
	Over      bool // no legal move remains
	KeepGoing bool // player chose to continue after winning

	rng       *rand.Rand
	LastSpawn [2]int // row, col of the most recently spawned tile (-1 = none)
}

// NewGame starts a fresh game with two tiles. A seed of 0 is fine for
// casual play; pass a fixed seed for reproducible boards.
func NewGame(seed int64, best int) *Game {
	g := &Game{Best: best, rng: rand.New(rand.NewSource(seed)), LastSpawn: [2]int{-1, -1}}
	g.spawn()
	g.spawn()
	return g
}

// Reset clears the board and score, keeping the best score and RNG stream.
func (g *Game) Reset() {
	best, rng := g.Best, g.rng
	*g = Game{Best: best, rng: rng, LastSpawn: [2]int{-1, -1}}
	g.spawn()
	g.spawn()
}

// spawn drops a 2 (90%) or 4 (10%) on a random empty cell.
// It reports false when the board is full.
func (g *Game) spawn() bool {
	var empty [][2]int
	for r := 0; r < Size; r++ {
		for c := 0; c < Size; c++ {
			if g.Board[r][c] == 0 {
				empty = append(empty, [2]int{r, c})
			}
		}
	}
	if len(empty) == 0 {
		g.LastSpawn = [2]int{-1, -1}
		return false
	}
	cell := empty[g.rng.Intn(len(empty))]
	value := 2
	if g.rng.Intn(10) == 0 {
		value = 4
	}
	g.Board[cell[0]][cell[1]] = value
	g.LastSpawn = cell
	return true
}

// slideLine compacts one line toward index 0, merging equal neighbours
// at most once per tile (the classic 2048 rule: [2 2 2 2] -> [4 4 0 0],
// never [8 0 0 0]). It returns the new line and the score gained.
func slideLine(line [Size]int) ([Size]int, int) {
	var tiles []int
	for _, v := range line {
		if v != 0 {
			tiles = append(tiles, v)
		}
	}
	var out [Size]int
	gained, w := 0, 0
	for i := 0; i < len(tiles); i++ {
		if i+1 < len(tiles) && tiles[i] == tiles[i+1] {
			out[w] = tiles[i] * 2
			gained += out[w]
			i++ // consume the merged partner
		} else {
			out[w] = tiles[i]
		}
		w++
	}
	return out, gained
}

// lineCoords returns the cells of the i-th line for a direction, ordered
// from the edge tiles slide toward.
func lineCoords(dir Direction, i int) [Size][2]int {
	var coords [Size][2]int
	for j := 0; j < Size; j++ {
		switch dir {
		case Left:
			coords[j] = [2]int{i, j}
		case Right:
			coords[j] = [2]int{i, Size - 1 - j}
		case Up:
			coords[j] = [2]int{j, i}
		case Down:
			coords[j] = [2]int{Size - 1 - j, i}
		}
	}
	return coords
}

// Move slides the whole board in dir. If nothing changed it is a no-op
// (no spawn, no score) and returns false. Otherwise it spawns a tile,
// updates score/win/over state, and returns true.
func (g *Game) Move(dir Direction) bool {
	if g.Over {
		return false
	}
	changed, gained := false, 0
	for i := 0; i < Size; i++ {
		coords := lineCoords(dir, i)
		var line [Size]int
		for j, rc := range coords {
			line[j] = g.Board[rc[0]][rc[1]]
		}
		slid, g2 := slideLine(line)
		gained += g2
		for j, rc := range coords {
			if g.Board[rc[0]][rc[1]] != slid[j] {
				changed = true
			}
			g.Board[rc[0]][rc[1]] = slid[j]
		}
	}
	if !changed {
		return false
	}
	g.Score += gained
	if g.Score > g.Best {
		g.Best = g.Score
	}
	g.Moves++
	if !g.Won && g.maxTile() >= 2048 {
		g.Won = true
	}
	g.spawn()
	g.Over = !g.canMove()
	return true
}

func (g *Game) maxTile() int {
	max := 0
	for _, row := range g.Board {
		for _, v := range row {
			if v > max {
				max = v
			}
		}
	}
	return max
}

// canMove reports whether any slide would change the board: an empty
// cell exists, or two orthogonal neighbours are equal.
func (g *Game) canMove() bool {
	for r := 0; r < Size; r++ {
		for c := 0; c < Size; c++ {
			v := g.Board[r][c]
			if v == 0 {
				return true
			}
			if r+1 < Size && g.Board[r+1][c] == v {
				return true
			}
			if c+1 < Size && g.Board[r][c+1] == v {
				return true
			}
		}
	}
	return false
}
