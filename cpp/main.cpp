// 2048 -- a terminal edition in classic object-oriented C++.
//
// Written in the spirit of the classic game-programming era (circa 2010):
// small, clean classes with clear responsibilities, no framework, nothing
// but the standard library, ANSI escape codes and termios raw mode.
//
//   Board     -- the 4x4 grid and every rule of the game (pure logic)
//   Terminal  -- raw-mode input and key decoding
//   Game      -- the main loop: input, state, rendering
//
// Build:  make            (or: g++ -std=c++11 -O2 -Wall -o 2048 main.cpp)
// Run:    ./2048          (--seed N for a reproducible game,
//                          --self-test to verify the merge logic)

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <sstream>
#include <fstream>
#include <iostream>

#include <termios.h>
#include <unistd.h>
#include <sys/select.h>

// ---------------------------------------------------------------------------
// Directions and keys
// ---------------------------------------------------------------------------

enum Direction { DIR_LEFT, DIR_RIGHT, DIR_UP, DIR_DOWN };

enum Key {
    KEY_NONE, KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN,
    KEY_QUIT, KEY_RESTART, KEY_CONTINUE
};

// ---------------------------------------------------------------------------
// Board: the grid and the rules. No I/O lives here, so the logic can be
// unit-tested on its own (see runSelfTest below).
// ---------------------------------------------------------------------------

class Board {
public:
    static const int SIZE = 4;

    Board() { reset(); }

    void reset() {
        for (int r = 0; r < SIZE; ++r)
            for (int c = 0; c < SIZE; ++c)
                cells_[r][c] = 0;
        score_ = 0;
        lastSpawnRow_ = -1;
        lastSpawnCol_ = -1;
        spawn();
        spawn();
    }

    // Replace the grid wholesale (used by the self-test).
    void load(const int grid[SIZE][SIZE]) {
        for (int r = 0; r < SIZE; ++r)
            for (int c = 0; c < SIZE; ++c)
                cells_[r][c] = grid[r][c];
        score_ = 0;
        lastSpawnRow_ = -1;
        lastSpawnCol_ = -1;
    }

    int at(int row, int col) const { return cells_[row][col]; }
    int score() const { return score_; }
    bool isLastSpawn(int row, int col) const {
        return row == lastSpawnRow_ && col == lastSpawnCol_;
    }

    // Slide every tile in the given direction, merging equal neighbours
    // exactly once per move. Returns true if the board changed; only then
    // is a new tile spawned.
    bool move(Direction dir) {
        int before[SIZE][SIZE];
        std::memcpy(before, cells_, sizeof(cells_));

        for (int i = 0; i < SIZE; ++i) {
            int line[SIZE];
            readLine(dir, i, line);
            score_ += mergeLine(line);
            writeLine(dir, i, line);
        }

        if (std::memcmp(before, cells_, sizeof(cells_)) == 0)
            return false;
        spawn();
        return true;
    }

    bool hasWon() const {
        for (int r = 0; r < SIZE; ++r)
            for (int c = 0; c < SIZE; ++c)
                if (cells_[r][c] >= 2048)
                    return true;
        return false;
    }

    // The game is over when the board is full and no two neighbours match.
    bool canMove() const {
        for (int r = 0; r < SIZE; ++r) {
            for (int c = 0; c < SIZE; ++c) {
                if (cells_[r][c] == 0)
                    return true;
                if (c + 1 < SIZE && cells_[r][c] == cells_[r][c + 1])
                    return true;
                if (r + 1 < SIZE && cells_[r][c] == cells_[r + 1][c])
                    return true;
            }
        }
        return false;
    }

private:
    int cells_[SIZE][SIZE];
    int score_;
    int lastSpawnRow_;
    int lastSpawnCol_;

    // A new tile appears on a random empty cell: 90% a 2, 10% a 4.
    void spawn() {
        int empty[SIZE * SIZE][2];
        int count = 0;
        for (int r = 0; r < SIZE; ++r)
            for (int c = 0; c < SIZE; ++c)
                if (cells_[r][c] == 0) {
                    empty[count][0] = r;
                    empty[count][1] = c;
                    ++count;
                }
        if (count == 0)
            return;
        int pick = std::rand() % count;
        lastSpawnRow_ = empty[pick][0];
        lastSpawnCol_ = empty[pick][1];
        cells_[lastSpawnRow_][lastSpawnCol_] = (std::rand() % 10 == 0) ? 4 : 2;
    }

    // Extract row/column i as a line ordered from the edge the tiles slide
    // towards, so one merge routine serves all four directions.
    void readLine(Direction dir, int i, int line[SIZE]) const {
        for (int j = 0; j < SIZE; ++j) {
            switch (dir) {
                case DIR_LEFT:  line[j] = cells_[i][j];            break;
                case DIR_RIGHT: line[j] = cells_[i][SIZE - 1 - j]; break;
                case DIR_UP:    line[j] = cells_[j][i];            break;
                case DIR_DOWN:  line[j] = cells_[SIZE - 1 - j][i]; break;
            }
        }
    }

    void writeLine(Direction dir, int i, const int line[SIZE]) {
        for (int j = 0; j < SIZE; ++j) {
            switch (dir) {
                case DIR_LEFT:  cells_[i][j]            = line[j]; break;
                case DIR_RIGHT: cells_[i][SIZE - 1 - j] = line[j]; break;
                case DIR_UP:    cells_[j][i]            = line[j]; break;
                case DIR_DOWN:  cells_[SIZE - 1 - j][i] = line[j]; break;
            }
        }
    }

    // Compact, then merge each equal pair once, then compact again.
    // [2,2,4,0] -> [4,4,0,0]  (the fresh 4 does not chain-merge)
    // [2,2,2,2] -> [4,4,0,0]
    // Returns the points earned by the merges.
    static int mergeLine(int line[SIZE]) {
        int compacted[SIZE] = {0, 0, 0, 0};
        int n = 0;
        for (int j = 0; j < SIZE; ++j)
            if (line[j] != 0)
                compacted[n++] = line[j];

        int points = 0;
        for (int j = 0; j + 1 < SIZE; ++j) {
            if (compacted[j] != 0 && compacted[j] == compacted[j + 1]) {
                compacted[j] *= 2;
                points += compacted[j];
                compacted[j + 1] = 0;
                ++j;  // a tile merges at most once per move
            }
        }

        n = 0;
        for (int j = 0; j < SIZE; ++j)
            line[j] = 0;
        for (int j = 0; j < SIZE; ++j)
            if (compacted[j] != 0)
                line[n++] = compacted[j];
        return points;
    }
};

// ---------------------------------------------------------------------------
// Terminal: raw mode via termios, restored on destruction, plus key decoding
// for arrows / WASD / Q / R / C.
// ---------------------------------------------------------------------------

class Terminal {
public:
    Terminal() : active_(false) {
        if (tcgetattr(STDIN_FILENO, &original_) != 0)
            return;
        struct termios raw = original_;
        raw.c_lflag &= ~(ICANON | ECHO);
        raw.c_cc[VMIN] = 1;
        raw.c_cc[VTIME] = 0;
        if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0)
            active_ = true;
    }

    ~Terminal() {
        if (active_)
            tcsetattr(STDIN_FILENO, TCSANOW, &original_);
    }

    Key readKey() {
        char ch;
        if (read(STDIN_FILENO, &ch, 1) != 1)
            return KEY_QUIT;  // EOF: leave cleanly

        switch (ch) {
            case 'q': case 'Q': return KEY_QUIT;
            case 'r': case 'R': return KEY_RESTART;
            case 'c': case 'C': case '\n': case '\r': case ' ':
                return KEY_CONTINUE;
            case 'a': case 'A': case 'h': return KEY_LEFT;
            case 'd': case 'D': case 'l': return KEY_RIGHT;
            case 'w': case 'W': case 'k': return KEY_UP;
            case 's': case 'S': case 'j': return KEY_DOWN;
            case 3:  return KEY_QUIT;  // Ctrl-C (ISIG is left on, but be safe)
            case 27: return readEscape();
            default: return KEY_NONE;
        }
    }

private:
    struct termios original_;
    bool active_;

    // ESC alone quits; ESC [ A/B/C/D and ESC O A/B/C/D are the arrow keys.
    Key readEscape() {
        char seq[2];
        if (!readWithTimeout(&seq[0]))
            return KEY_QUIT;
        if (seq[0] != '[' && seq[0] != 'O')
            return KEY_NONE;
        if (!readWithTimeout(&seq[1]))
            return KEY_NONE;
        switch (seq[1]) {
            case 'A': return KEY_UP;
            case 'B': return KEY_DOWN;
            case 'C': return KEY_RIGHT;
            case 'D': return KEY_LEFT;
            default:  return KEY_NONE;
        }
    }

    bool readWithTimeout(char* out) {
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(STDIN_FILENO, &fds);
        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 50000;  // 50 ms: long enough for an escape sequence
        if (select(STDIN_FILENO + 1, &fds, NULL, NULL, &tv) <= 0)
            return false;
        return read(STDIN_FILENO, out, 1) == 1;
    }
};

// ---------------------------------------------------------------------------
// Game: owns the board, the score bookkeeping and the frame renderer.
// ---------------------------------------------------------------------------

class Game {
public:
    Game() : best_(loadBest()), moves_(0), wonAcknowledged_(false) {}

    void run() {
        Terminal terminal;
        std::cout << "\033[?1049h\033[?25l";  // alternate screen, hide cursor
        render();

        bool running = true;
        while (running) {
            Key key = terminal.readKey();
            switch (key) {
                case KEY_QUIT:
                    running = false;
                    break;
                case KEY_RESTART:
                    board_.reset();
                    moves_ = 0;
                    wonAcknowledged_ = false;
                    break;
                case KEY_CONTINUE:
                    if (board_.hasWon())
                        wonAcknowledged_ = true;
                    break;
                case KEY_LEFT:  tryMove(DIR_LEFT);  break;
                case KEY_RIGHT: tryMove(DIR_RIGHT); break;
                case KEY_UP:    tryMove(DIR_UP);    break;
                case KEY_DOWN:  tryMove(DIR_DOWN);  break;
                default:
                    break;
            }
            if (running)
                render();
        }

        saveBest();
        std::cout << "\033[?25h\033[?1049l";  // show cursor, leave alt screen
        std::cout << "2048 -- final score " << board_.score()
                  << " in " << moves_ << " moves. Thanks for playing!\n";
    }

private:
    Board board_;
    int best_;
    int moves_;
    bool wonAcknowledged_;

    void tryMove(Direction dir) {
        if (!board_.canMove())
            return;                                   // game over
        if (board_.hasWon() && !wonAcknowledged_)
            return;                                   // waiting on C / R / Q
        if (board_.move(dir)) {
            ++moves_;
            if (board_.score() > best_)
                best_ = board_.score();
        }
    }

    // -- best-score persistence (.2048-best in the working directory) ------

    static int loadBest() {
        std::ifstream in(".2048-best");
        int value = 0;
        if (in >> value && value > 0)
            return value;
        return 0;
    }

    void saveBest() const {
        std::ofstream out(".2048-best");
        if (out)
            out << best_ << "\n";
    }

    // -- rendering ----------------------------------------------------------
    // The whole frame is built in a string and written in one go, so the
    // terminal never shows a half-drawn board.

    static std::string color(int r, int g, int b, bool background) {
        std::ostringstream oss;
        oss << "\033[" << (background ? 48 : 38) << ";2;"
            << r << ';' << g << ';' << b << 'm';
        return oss.str();
    }

    // The original 2048 palette.
    static void tileColors(int value, int& bgR, int& bgG, int& bgB,
                           int& fgR, int& fgG, int& fgB) {
        fgR = 0xf9; fgG = 0xf6; fgB = 0xf2;          // light text
        switch (value) {
            case 0:    bgR = 0xcd; bgG = 0xc1; bgB = 0xb4; break;
            case 2:    bgR = 0xee; bgG = 0xe4; bgB = 0xda;
                       fgR = 0x77; fgG = 0x6e; fgB = 0x65; break;
            case 4:    bgR = 0xed; bgG = 0xe0; bgB = 0xc8;
                       fgR = 0x77; fgG = 0x6e; fgB = 0x65; break;
            case 8:    bgR = 0xf2; bgG = 0xb1; bgB = 0x79; break;
            case 16:   bgR = 0xf5; bgG = 0x95; bgB = 0x63; break;
            case 32:   bgR = 0xf6; bgG = 0x7c; bgB = 0x5f; break;
            case 64:   bgR = 0xf6; bgG = 0x5e; bgB = 0x3b; break;
            case 128:  bgR = 0xed; bgG = 0xcf; bgB = 0x72; break;
            case 256:  bgR = 0xed; bgG = 0xcc; bgB = 0x61; break;
            case 512:  bgR = 0xed; bgG = 0xc8; bgB = 0x50; break;
            case 1024: bgR = 0xed; bgG = 0xc5; bgB = 0x3f; break;
            case 2048: bgR = 0xed; bgG = 0xc2; bgB = 0x2e; break;
            default:   bgR = 0x3c; bgG = 0x3a; bgB = 0x32; break;  // super tile
        }
    }

    static std::string pad(const std::string& text, int width) {
        if ((int)text.size() >= width)
            return text;
        return text + std::string(width - text.size(), ' ');
    }

    static std::string center(const std::string& text, int width) {
        int left = (width - (int)text.size()) / 2;
        if (left < 0) left = 0;
        std::string out(left, ' ');
        out += text;
        return pad(out, width);
    }

    void render() const {
        const int CELL_W = 9;
        const int WIDTH = 2 + 1 + Board::SIZE * (CELL_W + 1) + 1;  // 45

        const std::string pageBg = color(0xfa, 0xf8, 0xef, true);
        const std::string ink    = color(0x77, 0x6e, 0x65, false);
        const std::string boardBg = color(0xbb, 0xad, 0xa0, true);
        const std::string reset = "\033[0m";

        std::ostringstream frame;
        frame << "\033[H";  // home; the frame below overwrites the old one

        // Header: title on the left, score boxes on the right.
        std::ostringstream scoreLine;
        scoreLine << "SCORE " << board_.score()
                  << "   BEST " << best_
                  << "   MOVES " << moves_;
        frame << pageBg << ink << "\033[1m"
              << pad("  2048", WIDTH) << reset << "\r\n";
        frame << pageBg << ink
              << pad("  Join the numbers and get to the 2048 tile!", WIDTH)
              << reset << "\r\n";
        frame << pageBg << ink << "\033[1m"
              << pad("  " + scoreLine.str(), WIDTH) << reset << "\r\n";
        frame << pageBg << std::string(WIDTH, ' ') << reset << "\r\n";

        // Board: three terminal rows per tile row, one-column gutters.
        for (int r = 0; r < Board::SIZE; ++r) {
            for (int sub = 0; sub < 3; ++sub) {
                frame << pageBg << "  " << boardBg << ' ';
                for (int c = 0; c < Board::SIZE; ++c) {
                    int value = board_.at(r, c);
                    int bgR, bgG, bgB, fgR, fgG, fgB;
                    tileColors(value, bgR, bgG, bgB, fgR, fgG, fgB);
                    frame << color(bgR, bgG, bgB, true)
                          << color(fgR, fgG, fgB, false);
                    if (board_.isLastSpawn(r, c))
                        frame << "\033[1m";
                    if (sub == 1 && value != 0) {
                        std::ostringstream num;
                        num << value;
                        frame << center(num.str(), CELL_W);
                    } else {
                        frame << std::string(CELL_W, ' ');
                    }
                    frame << reset << boardBg << ' ';
                }
                frame << pageBg << ' ' << reset << "\r\n";
            }
            if (r + 1 < Board::SIZE) {
                frame << pageBg << "  " << boardBg
                      << std::string(WIDTH - 3, ' ')
                      << pageBg << ' ' << reset << "\r\n";
            }
        }

        // Footer: status banner (win / game over) or the key help.
        frame << pageBg << std::string(WIDTH, ' ') << reset << "\r\n";
        std::string status;
        if (!board_.canMove()) {
            std::ostringstream oss;
            oss << "  Game over! Score " << board_.score()
                << " -- R restart, Q quit";
            status = oss.str();
        } else if (board_.hasWon() && !wonAcknowledged_) {
            status = "  You made 2048! C keep going, R restart, Q quit";
        } else {
            status = "  Arrows / WASD move    R restart    Q quit";
        }
        frame << pageBg << ink << "\033[1m" << pad(status, WIDTH)
              << reset << "\r\n";
        frame << "\033[J";  // clear anything left below the frame

        std::cout << frame.str() << std::flush;
    }
};

// ---------------------------------------------------------------------------
// Self-test: exercises the merge rules directly against Board, no terminal.
// ---------------------------------------------------------------------------

namespace {

int failures = 0;

void expectRow(const char* name, const Board& board, int row,
               int a, int b, int c, int d, int expectedScore) {
    bool ok = board.at(row, 0) == a && board.at(row, 1) == b &&
              board.at(row, 2) == c && board.at(row, 3) == d &&
              board.score() == expectedScore;
    std::cout << (ok ? "  ok   " : "  FAIL ") << name << "\n";
    if (!ok) {
        std::cout << "       got [" << board.at(row, 0) << ' '
                  << board.at(row, 1) << ' ' << board.at(row, 2) << ' '
                  << board.at(row, 3) << "] score " << board.score()
                  << ", expected [" << a << ' ' << b << ' ' << c << ' ' << d
                  << "] score " << expectedScore << "\n";
        ++failures;
    }
}

void expectTrue(const char* name, bool condition) {
    std::cout << (condition ? "  ok   " : "  FAIL ") << name << "\n";
    if (!condition)
        ++failures;
}

// A board whose only tiles sit in the first row, so a horizontal move is
// fully determined except for the one spawned tile (kept out of row 0 by
// filling rows 1..3 with a checkerboard that cannot merge sideways... in
// fact the spawn lands in row 0's empty cells, so assertions target the
// merged prefix and the score, which the spawn never touches).
Board boardWithRow(int a, int b, int c, int d) {
    const int grid[Board::SIZE][Board::SIZE] = {
        {a, b, c, d},
        {2, 4, 2, 4},
        {4, 2, 4, 2},
        {2, 4, 2, 4}
    };
    Board board;
    board.load(grid);
    return board;
}

}  // namespace

int runSelfTest() {
    std::srand(12345);
    std::cout << "2048 self-test (merge logic)\n";

    {   // [2,2,2,2] -> [4,4,.,.] and +8 points
        Board b = boardWithRow(2, 2, 2, 2);
        b.move(DIR_LEFT);
        expectRow("[2,2,2,2] left  -> [4,4]", b, 0, 4, 4,
                  b.at(0, 2), b.at(0, 3), 8);
        expectTrue("  spawned tile is 2 or 4",
                   (b.at(0, 2) == 0 || b.at(0, 2) == 2 || b.at(0, 2) == 4) &&
                   (b.at(0, 3) == 0 || b.at(0, 3) == 2 || b.at(0, 3) == 4));
    }
    {   // [2,2,4,0] -> [4,4,.,.] : no chain merge into 8
        Board b = boardWithRow(2, 2, 4, 0);
        b.move(DIR_LEFT);
        expectRow("[2,2,4,0] left  -> [4,4] (no chain)", b, 0, 4, 4,
                  b.at(0, 2), b.at(0, 3), 4);
    }
    {   // [4,2,2,0] -> [4,4,.,.]
        Board b = boardWithRow(4, 2, 2, 0);
        b.move(DIR_LEFT);
        expectRow("[4,2,2,0] left  -> [4,4]", b, 0, 4, 4,
                  b.at(0, 2), b.at(0, 3), 4);
    }
    {   // [2,0,2,4] -> [4,4,.,.] : gap closes before merging
        Board b = boardWithRow(2, 0, 2, 4);
        b.move(DIR_LEFT);
        expectRow("[2,0,2,4] left  -> [4,4]", b, 0, 4, 4,
                  b.at(0, 2), b.at(0, 3), 4);
    }
    {   // [2,2,2,0] -> [4,2,.,.] : leftmost pair merges first
        Board b = boardWithRow(2, 2, 2, 0);
        b.move(DIR_LEFT);
        expectRow("[2,2,2,0] left  -> [4,2]", b, 0, 4, 2,
                  b.at(0, 2), b.at(0, 3), 4);
    }
    {   // Right mirrors left: [2,2,2,2] -> [.,.,4,4]
        Board b = boardWithRow(2, 2, 2, 2);
        b.move(DIR_RIGHT);
        expectRow("[2,2,2,2] right -> [4,4] at right edge", b, 0,
                  b.at(0, 0), b.at(0, 1), 4, 4, 8);
    }
    {   // Vertical: column [2,2,4,4] up -> [4,8,.,.]
        const int grid[Board::SIZE][Board::SIZE] = {
            {2, 4, 2, 4},
            {2, 2, 4, 2},
            {4, 4, 2, 4},
            {4, 2, 4, 2}
        };
        Board b;
        b.load(grid);
        b.move(DIR_UP);
        expectTrue("[2,2,4,4] up    -> column [4,8], score 12",
                   b.at(0, 0) == 4 && b.at(1, 0) == 8 && b.score() == 12);
    }
    {   // A move that changes nothing spawns nothing and scores nothing.
        const int grid[Board::SIZE][Board::SIZE] = {
            {2, 4, 8, 16},
            {4, 8, 16, 32},
            {8, 16, 32, 64},
            {16, 32, 64, 128}
        };
        Board b;
        b.load(grid);
        expectTrue("blocked move returns false", !b.move(DIR_LEFT));
        expectTrue("full board, no equal neighbours: game over",
                   !b.canMove());
    }
    {   // Win detection.
        const int grid[Board::SIZE][Board::SIZE] = {
            {1024, 1024, 0, 0},
            {0, 0, 0, 0},
            {0, 0, 0, 0},
            {0, 0, 0, 0}
        };
        Board b;
        b.load(grid);
        expectTrue("no win before the merge", !b.hasWon());
        b.move(DIR_LEFT);
        expectTrue("1024+1024 makes 2048: win", b.hasWon() && b.at(0, 0) == 2048);
    }
    {   // A fresh board starts with exactly two tiles.
        Board b;
        int tiles = 0;
        for (int r = 0; r < Board::SIZE; ++r)
            for (int c = 0; c < Board::SIZE; ++c)
                if (b.at(r, c) != 0)
                    ++tiles;
        expectTrue("new game starts with two tiles", tiles == 2);
    }

    if (failures == 0) {
        std::cout << "All tests passed.\n";
        return 0;
    }
    std::cout << failures << " test(s) FAILED.\n";
    return 1;
}

// ---------------------------------------------------------------------------

int main(int argc, char* argv[]) {
    unsigned seed = (unsigned)std::time(NULL) ^ (unsigned)getpid();

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--self-test") == 0) {
            return runSelfTest();
        } else if (std::strcmp(argv[i], "--seed") == 0 && i + 1 < argc) {
            seed = (unsigned)std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--help") == 0 ||
                   std::strcmp(argv[i], "-h") == 0) {
            std::cout << "2048 -- terminal edition\n"
                      << "Usage: " << argv[0] << " [--seed N] [--self-test]\n"
                      << "Keys: arrows / WASD move, R restart, Q quit,\n"
                      << "      C keep going after reaching 2048.\n";
            return 0;
        } else {
            std::cerr << "Unknown option: " << argv[i]
                      << " (try --help)\n";
            return 2;
        }
    }

    std::srand(seed);
    Game game;
    game.run();
    return 0;
}
