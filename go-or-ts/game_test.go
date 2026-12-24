package main

import "testing"

func TestSlideLine(t *testing.T) {
	cases := []struct {
		in     [Size]int
		want   [Size]int
		gained int
	}{
		{[Size]int{2, 2, 2, 2}, [Size]int{4, 4, 0, 0}, 8}, // merge once, never chain to 8
		{[Size]int{2, 2, 4, 0}, [Size]int{4, 4, 0, 0}, 4}, // fresh 4 must not merge again
		{[Size]int{4, 4, 8, 8}, [Size]int{8, 16, 0, 0}, 24},
		{[Size]int{0, 2, 0, 2}, [Size]int{4, 0, 0, 0}, 4},   // gaps close before merging
		{[Size]int{2, 4, 8, 16}, [Size]int{2, 4, 8, 16}, 0}, // nothing to do
		{[Size]int{0, 0, 0, 0}, [Size]int{0, 0, 0, 0}, 0},
		{[Size]int{1024, 1024, 0, 0}, [Size]int{2048, 0, 0, 0}, 2048},
	}
	for _, tc := range cases {
		got, gained := slideLine(tc.in)
		if got != tc.want || gained != tc.gained {
			t.Errorf("slideLine(%v) = %v, +%d; want %v, +%d", tc.in, got, gained, tc.want, tc.gained)
		}
	}
}

func emptyGame() *Game {
	g := NewGame(42, 0)
	g.Board = [Size][Size]int{}
	g.Score, g.Moves = 0, 0
	return g
}

func countTiles(g *Game) int {
	n := 0
	for _, row := range g.Board {
		for _, v := range row {
			if v != 0 {
				n++
			}
		}
	}
	return n
}

func TestMoveMergesAndSpawns(t *testing.T) {
	g := emptyGame()
	g.Board[0] = [Size]int{2, 2, 0, 0}
	if !g.Move(Left) {
		t.Fatal("Move(Left) on [2 2 0 0] reported no change")
	}
	if g.Board[0][0] != 4 {
		t.Errorf("merged tile = %d, want 4", g.Board[0][0])
	}
	if g.Score != 4 || g.Moves != 1 {
		t.Errorf("score/moves = %d/%d, want 4/1", g.Score, g.Moves)
	}
	if n := countTiles(g); n != 2 {
		t.Errorf("tiles after merge+spawn = %d, want 2 (4 + spawned)", n)
	}
}

func TestMoveDirections(t *testing.T) {
	// A lone 2 in the centre must travel to the correct edge each way.
	for dir, want := range map[Direction][2]int{
		Left: {1, 0}, Right: {1, 3}, Up: {0, 1}, Down: {3, 1},
	} {
		g := emptyGame()
		g.Board[1][1] = 2
		if !g.Move(dir) {
			t.Fatalf("Move(%v) reported no change", dir)
		}
		if g.Board[want[0]][want[1]] != 2 {
			t.Errorf("Move(%v): tile not at %v, board=%v", dir, want, g.Board)
		}
	}
}

func TestNoOpMoveDoesNotSpawn(t *testing.T) {
	g := emptyGame()
	g.Board[0] = [Size]int{2, 4, 8, 16}
	if g.Move(Left) {
		t.Fatal("Move(Left) on packed distinct row reported a change")
	}
	if n := countTiles(g); n != 4 {
		t.Errorf("tiles = %d, want 4 (no spawn on a no-op)", n)
	}
	if g.Moves != 0 {
		t.Errorf("moves = %d, want 0", g.Moves)
	}
}

func TestWinAndGameOver(t *testing.T) {
	g := emptyGame()
	g.Board[0] = [Size]int{1024, 1024, 0, 0}
	g.Move(Left)
	if !g.Won {
		t.Error("creating 2048 did not set Won")
	}

	// Full checkerboard: no empties, no equal neighbours -> game over.
	g = emptyGame()
	for r := 0; r < Size; r++ {
		for c := 0; c < Size; c++ {
			if (r+c)%2 == 0 {
				g.Board[r][c] = 2
			} else {
				g.Board[r][c] = 4
			}
		}
	}
	if g.canMove() {
		t.Error("full checkerboard reported a legal move")
	}
	g.Board[0][1] = 2 // now two adjacent 2s can merge
	if !g.canMove() {
		t.Error("adjacent equal tiles not detected as a legal move")
	}
}

func TestSeededGameIsReproducible(t *testing.T) {
	a, b := NewGame(7, 0), NewGame(7, 0)
	if a.Board != b.Board {
		t.Errorf("same seed, different boards: %v vs %v", a.Board, b.Board)
	}
	if n := countTiles(a); n != 2 {
		t.Errorf("new game has %d tiles, want 2", n)
	}
}
