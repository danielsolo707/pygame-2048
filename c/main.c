/*
 * 2048.c -- the 2048 sliding-tile game for a plain Unix terminal.
 *
 * Written the way a small freeware game would have been written around
 * 2006: one C file, termios for raw keyboard input, ANSI escape codes
 * for colour and cursor control, no libraries beyond libc.  (ncurses
 * would have been the usual choice of the era, but it is not required:
 * see README.md.)
 *
 * Build:  make            (or: gcc -O2 -Wall -o 2048 main.c)
 * Play:   ./2048          arrows / WASD to move, R restart, Q quit
 * Test:   ./2048 --test   run the merge-logic self tests and exit
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <termios.h>
#include <unistd.h>

#define SIZE 4
#define WIN_TILE 2048

static int board[SIZE][SIZE];
static long score;
static long best;
static int won;        /* player reached 2048 at least once this game */
static int game_over;

/* ------------------------------------------------------------------ */
/* small helpers                                                       */
/* ------------------------------------------------------------------ */

static void load_best(void)
{
    char path[512];
    const char *home = getenv("HOME");
    FILE *f;
    best = 0;
    if (!home)
        return;
    snprintf(path, sizeof path, "%s/.2048_best", home);
    f = fopen(path, "r");
    if (f) {
        if (fscanf(f, "%ld", &best) != 1)
            best = 0;
        fclose(f);
    }
}

static void save_best(void)
{
    char path[512];
    const char *home = getenv("HOME");
    FILE *f;
    if (!home || score <= best)
        return;
    best = score;
    snprintf(path, sizeof path, "%s/.2048_best", home);
    f = fopen(path, "w");
    if (f) {
        fprintf(f, "%ld\n", best);
        fclose(f);
    }
}

/* Drop a 2 (90%) or a 4 (10%) on a random empty cell. */
static void spawn_tile(void)
{
    int empty[SIZE * SIZE][2];
    int n = 0, i, j, pick;
    for (i = 0; i < SIZE; i++)
        for (j = 0; j < SIZE; j++)
            if (board[i][j] == 0) {
                empty[n][0] = i;
                empty[n][1] = j;
                n++;
            }
    if (n == 0)
        return;
    pick = rand() % n;
    board[empty[pick][0]][empty[pick][1]] = (rand() % 10 == 0) ? 4 : 2;
}

static void new_game(void)
{
    memset(board, 0, sizeof board);
    score = 0;
    won = 0;
    game_over = 0;
    spawn_tile();
    spawn_tile();
}

/* ------------------------------------------------------------------ */
/* core move logic                                                     */
/* ------------------------------------------------------------------ */

/*
 * Slide one line of 4 cells towards index 0, merging equal neighbours.
 * Each tile merges at most once per move: [2,2,2,2] -> [4,4,0,0] and
 * [2,2,4,0] -> [4,4,0,0] (the fresh 4 does not merge again).
 * Returns the points gained; *changed is set if the line moved.
 */
static long slide_merge(int line[SIZE], int *changed)
{
    int out[SIZE] = {0, 0, 0, 0};
    int n = 0, i;
    long gained = 0;

    for (i = 0; i < SIZE; i++)
        if (line[i] != 0)
            out[n++] = line[i];

    for (i = 0; i + 1 < n; i++) {
        if (out[i] == out[i + 1]) {
            out[i] *= 2;
            gained += out[i];
            memmove(&out[i + 1], &out[i + 2],
                    (SIZE - i - 2) * sizeof(int));
            out[SIZE - 1] = 0;
            n--;
            /* do not re-examine out[i]: it must not merge twice */
        }
    }

    *changed = 0;
    for (i = 0; i < SIZE; i++)
        if (line[i] != out[i])
            *changed = 1;
    memcpy(line, out, sizeof out);
    return gained;
}

/* dir: 0 = left, 1 = right, 2 = up, 3 = down.  Returns 1 if moved. */
static int move_board(int dir)
{
    int i, j, changed = 0;
    long gained = 0;

    for (i = 0; i < SIZE; i++) {
        int line[SIZE], line_changed = 0;
        for (j = 0; j < SIZE; j++) {
            switch (dir) {
            case 0: line[j] = board[i][j]; break;
            case 1: line[j] = board[i][SIZE - 1 - j]; break;
            case 2: line[j] = board[j][i]; break;
            default: line[j] = board[SIZE - 1 - j][i]; break;
            }
        }
        gained += slide_merge(line, &line_changed);
        if (line_changed)
            changed = 1;
        for (j = 0; j < SIZE; j++) {
            switch (dir) {
            case 0: board[i][j] = line[j]; break;
            case 1: board[i][SIZE - 1 - j] = line[j]; break;
            case 2: board[j][i] = line[j]; break;
            default: board[SIZE - 1 - j][i] = line[j]; break;
            }
        }
    }
    score += gained;
    return changed;
}

static int any_moves_left(void)
{
    int i, j;
    for (i = 0; i < SIZE; i++)
        for (j = 0; j < SIZE; j++) {
            if (board[i][j] == 0)
                return 1;
            if (j + 1 < SIZE && board[i][j] == board[i][j + 1])
                return 1;
            if (i + 1 < SIZE && board[i][j] == board[i + 1][j])
                return 1;
        }
    return 0;
}

static int has_won(void)
{
    int i, j;
    for (i = 0; i < SIZE; i++)
        for (j = 0; j < SIZE; j++)
            if (board[i][j] >= WIN_TILE)
                return 1;
    return 0;
}

/* ------------------------------------------------------------------ */
/* terminal drawing (ANSI escapes, xterm 256-colour palette)           */
/* ------------------------------------------------------------------ */

/* Background colour approximating the original 2048 web palette. */
static int tile_bg(int v)
{
    switch (v) {
    case 0:    return 187;  /* empty cell  #cdc1b4 */
    case 2:    return 230;  /* #eee4da */
    case 4:    return 223;  /* #ede0c8 */
    case 8:    return 216;  /* #f2b179 */
    case 16:   return 209;  /* #f59563 */
    case 32:   return 210;  /* #f67c5f */
    case 64:   return 203;  /* #f65e3b */
    case 128:  return 221;  /* #edcf72 */
    case 256:  return 220;  /* #edcc61 */
    case 512:  return 214;  /* #edc850 */
    case 1024: return 208;  /* #edc53f */
    case 2048: return 214;  /* #edc22e */
    default:   return 237;  /* beyond 2048: near black */
    }
}

static int tile_fg(int v)
{
    return (v == 0 || v == 2 || v == 4) ? 95 : 231; /* brown / white */
}

static void draw(void)
{
    int i, j, row;
    /* home cursor, clear screen */
    printf("\033[H\033[2J");
    printf("\033[1m  2048\033[0m          SCORE %-8ld BEST %ld\n",
           score, best > score ? best : score);
    printf("  Join the tiles, get to 2048!\n\n");

    for (i = 0; i < SIZE; i++) {
        for (row = 0; row < 3; row++) {
            printf("  ");
            for (j = 0; j < SIZE; j++) {
                int v = board[i][j];
                printf("\033[48;5;%dm\033[38;5;%dm\033[1m",
                       tile_bg(v), tile_fg(v));
                if (row == 1 && v != 0) {
                    char num[16];
                    int len = snprintf(num, sizeof num, "%d", v);
                    int left = (8 - len) / 2;
                    printf("%*s%s%*s", left, "", num, 8 - len - left, "");
                } else
                    printf("        ");
                printf("\033[0m ");
            }
            printf("\n");
        }
        printf("\n");
    }

    if (game_over)
        printf("  \033[1;31mGAME OVER!\033[0m  Press R to play again, Q to quit.\n");
    else if (won)
        printf("  \033[1;32mYou made 2048!\033[0m  Keep going -- R restart, Q quit.\n");
    else
        printf("  Arrows / WASD move    R restart    Q quit\n");
    fflush(stdout);
}

/* ------------------------------------------------------------------ */
/* raw keyboard input                                                  */
/* ------------------------------------------------------------------ */

static struct termios saved_termios;
static int termios_saved;

static void restore_terminal(void)
{
    if (termios_saved) {
        tcsetattr(STDIN_FILENO, TCSANOW, &saved_termios);
        termios_saved = 0;
    }
    printf("\033[?25h\033[0m\n");   /* show cursor again */
    fflush(stdout);
}

static void setup_terminal(void)
{
    struct termios raw;
    if (tcgetattr(STDIN_FILENO, &saved_termios) == 0) {
        raw = saved_termios;
        raw.c_lflag &= ~(ICANON | ECHO);
        raw.c_cc[VMIN] = 1;
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
        termios_saved = 1;
    }
    printf("\033[?25l");            /* hide cursor */
    fflush(stdout);
}

/* Read one key; returns a direction 0-3, 'r', 'q', or -1 for other/EOF. */
static int read_key(void)
{
    int c = getchar();
    if (c == EOF)
        return 'q';
    if (c == 27) {                  /* ESC [ A/B/C/D  or  ESC O A/... */
        int c2 = getchar();
        int c3 = getchar();
        if (c2 == '[' || c2 == 'O') {
            switch (c3) {
            case 'A': return 2;
            case 'B': return 3;
            case 'C': return 1;
            case 'D': return 0;
            }
        }
        return -1;
    }
    switch (c) {
    case 'a': case 'A': case 'h': return 0;
    case 'd': case 'D': case 'l': return 1;
    case 'w': case 'W': case 'k': return 2;
    case 's': case 'S': case 'j': return 3;
    case 'r': case 'R': return 'r';
    case 'q': case 'Q': case 3: return 'q';   /* q or Ctrl-C */
    default: return -1;
    }
}

/* ------------------------------------------------------------------ */
/* self tests (--test): merge logic, directions, win/lose detection    */
/* ------------------------------------------------------------------ */

static int tests_run, tests_failed;

static void check_line(const char *name, int in[SIZE],
                       int want[SIZE], long want_gain)
{
    int line[SIZE], changed = 0, i, ok = 1;
    long gained;
    memcpy(line, in, sizeof line);
    gained = slide_merge(line, &changed);
    for (i = 0; i < SIZE; i++)
        if (line[i] != want[i])
            ok = 0;
    if (gained != want_gain)
        ok = 0;
    tests_run++;
    if (!ok) {
        tests_failed++;
        printf("FAIL %s: got [%d %d %d %d] +%ld, want [%d %d %d %d] +%ld\n",
               name, line[0], line[1], line[2], line[3], gained,
               want[0], want[1], want[2], want[3], want_gain);
    }
}

static void check_true(const char *name, int cond)
{
    tests_run++;
    if (!cond) {
        tests_failed++;
        printf("FAIL %s\n", name);
    }
}

static int run_tests(void)
{
    check_line("pair",        (int[]){2,2,0,0}, (int[]){4,0,0,0}, 4);
    check_line("two pairs",   (int[]){2,2,2,2}, (int[]){4,4,0,0}, 8);
    check_line("no chain",    (int[]){2,2,4,0}, (int[]){4,4,0,0}, 4);
    check_line("triple",      (int[]){4,4,4,0}, (int[]){8,4,0,0}, 8);
    check_line("gap merge",   (int[]){2,0,0,2}, (int[]){4,0,0,0}, 4);
    check_line("blocked",     (int[]){2,4,8,16}, (int[]){2,4,8,16}, 0);
    check_line("slide only",  (int[]){0,0,2,4}, (int[]){2,4,0,0}, 0);
    check_line("big merge",   (int[]){1024,1024,0,0}, (int[]){2048,0,0,0}, 2048);
    check_line("mixed",       (int[]){2,4,4,8}, (int[]){2,8,8,0}, 8);

    /* direction handling on a real board */
    memset(board, 0, sizeof board);
    score = 0;
    board[0][0] = 2; board[0][3] = 2;      /* top row, far apart */
    check_true("move right merges", move_board(1) == 1);
    check_true("right result", board[0][3] == 4 && board[0][0] == 0);
    check_true("score after merge", score == 4);

    memset(board, 0, sizeof board);
    board[0][1] = 8; board[3][1] = 8;      /* same column */
    check_true("move up merges", move_board(2) == 1);
    check_true("up result", board[0][1] == 16 && board[3][1] == 0);
    check_true("move down slides", move_board(3) == 1);
    check_true("down result", board[3][1] == 16 && board[0][1] == 0);
    check_true("no-op move reports 0", move_board(3) == 0);

    /* lose detection: full board, no equal neighbours */
    {
        int i, j;
        for (i = 0; i < SIZE; i++)
            for (j = 0; j < SIZE; j++)
                board[i][j] = ((i + j) % 2) ? 4 : 2;
        check_true("checkerboard is lost", any_moves_left() == 0);
        board[0][1] = 2;
        check_true("equal neighbours can move", any_moves_left() == 1);
        board[0][1] = 0;
        check_true("empty cell can move", any_moves_left() == 1);
    }

    /* win detection */
    memset(board, 0, sizeof board);
    check_true("no win yet", has_won() == 0);
    board[2][2] = 2048;
    check_true("2048 wins", has_won() == 1);

    printf("%d/%d tests passed\n", tests_run - tests_failed, tests_run);
    return tests_failed ? 1 : 0;
}

/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    int i;
    unsigned seed = (unsigned)time(NULL) ^ (unsigned)getpid();

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--test") == 0)
            return run_tests();
        else if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc)
            seed = (unsigned)strtoul(argv[++i], NULL, 10);
        else {
            fprintf(stderr, "usage: %s [--seed N] [--test]\n", argv[0]);
            return 2;
        }
    }

    srand(seed);
    load_best();
    new_game();
    setup_terminal();
    atexit(restore_terminal);

    for (;;) {
        int key;
        draw();
        key = read_key();
        if (key == 'q')
            break;
        if (key == 'r') {
            save_best();
            new_game();
            continue;
        }
        if (key >= 0 && key <= 3 && !game_over) {
            if (move_board(key)) {
                spawn_tile();
                if (!won && has_won())
                    won = 1;        /* celebrate, but play continues */
                if (!any_moves_left())
                    game_over = 1;
                save_best();
            }
        }
    }
    save_best();
    return 0;
}
