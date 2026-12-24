import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStreamReader;
import java.util.ArrayList;
import java.util.List;
import java.util.Properties;
import java.util.Random;

/**
 * 2048 - terminal edition, written the way a university / enterprise Java
 * program of about 2012 would have been written: plain classes, no external
 * dependencies, nothing newer than Java 7 language features.
 *
 * <p>Controls: WASD or the arrow keys to slide, U undo, R restart, Q quit.</p>
 *
 * <p>On a Unix terminal the program switches the tty to raw mode with
 * {@code stty} so single key presses (including arrow keys) work. When that
 * is not possible (Windows, a pipe, an IDE console) it falls back to reading
 * one line per move.</p>
 *
 * <p>Compile and run:</p>
 * <pre>
 *   javac Main.java
 *   java Main
 * </pre>
 */
public class Main {

    private static final String VERSION = "1.0.0";

    public static void main(String[] args) {
        // The board is drawn with box-drawing characters; do not let a
        // non-UTF-8 default charset turn them into question marks.
        try {
            System.setOut(new java.io.PrintStream(System.out, true, "UTF-8"));
        } catch (java.io.UnsupportedEncodingException ignored) {
            // UTF-8 is guaranteed on every JVM; keep the default stream.
        }

        long seed = System.nanoTime();
        boolean plain = System.getenv("NO_COLOR") != null
                || "dumb".equals(System.getenv("TERM"));

        for (int i = 0; i < args.length; i++) {
            String arg = args[i];
            if ("--help".equals(arg) || "-h".equals(arg)) {
                printHelp();
                return;
            } else if ("--version".equals(arg)) {
                System.out.println("2048 (Java terminal edition) " + VERSION);
                return;
            } else if ("--plain".equals(arg)) {
                plain = true;
            } else if ("--seed".equals(arg) && i + 1 < args.length) {
                try {
                    seed = Long.parseLong(args[++i]);
                } catch (NumberFormatException e) {
                    System.err.println("Invalid seed: " + args[i]);
                    System.exit(2);
                }
            } else if ("--self-test".equals(arg)) {
                System.exit(SelfTest.run() ? 0 : 1);
            } else {
                System.err.println("Unknown argument: " + arg);
                printHelp();
                System.exit(2);
            }
        }

        Game game = new Game(new Random(seed));
        Terminal terminal = new Terminal(plain);
        try {
            terminal.run(game);
        } finally {
            terminal.close();
        }
    }

    private static void printHelp() {
        System.out.println("2048 - Java terminal edition " + VERSION);
        System.out.println();
        System.out.println("Usage: java Main [--plain] [--seed <number>]");
        System.out.println("       java Main --self-test");
        System.out.println();
        System.out.println("Controls:");
        System.out.println("  W A S D / arrow keys   slide the tiles");
        System.out.println("  U                      undo the last move");
        System.out.println("  R                      restart (asks first)");
        System.out.println("  Q                      quit");
        System.out.println();
        System.out.println("Slide equal tiles together to merge them. Reach 2048 to win;");
        System.out.println("the game ends when the board is full and nothing can merge.");
    }
}

/** The four slide directions. */
enum Direction {
    UP(-1, 0), DOWN(1, 0), LEFT(0, -1), RIGHT(0, 1);

    final int dRow;
    final int dCol;

    Direction(int dRow, int dCol) {
        this.dRow = dRow;
        this.dCol = dCol;
    }
}

/**
 * The game itself: a 4x4 board, score, win/lose detection and one level of
 * undo. It knows nothing about terminals or colours.
 */
class Game {

    static final int SIZE = 4;
    static final int WINNING_TILE = 2048;

    private final Random random;
    private int[][] board = new int[SIZE][SIZE];
    private int score;
    private int moves;
    private boolean won;
    private boolean over;

    // One-level undo snapshot, taken before each successful move.
    private int[][] undoBoard;
    private int undoScore;
    private int undoMoves;

    Game(Random random) {
        this.random = random;
        reset();
    }

    final void reset() {
        board = new int[SIZE][SIZE];
        score = 0;
        moves = 0;
        won = false;
        over = false;
        undoBoard = null;
        spawnTile();
        spawnTile();
    }

    int tileAt(int row, int col) {
        return board[row][col];
    }

    int getScore() {
        return score;
    }

    int getMoves() {
        return moves;
    }

    boolean hasWon() {
        return won;
    }

    boolean isOver() {
        return over;
    }

    int largestTile() {
        int largest = 0;
        for (int r = 0; r < SIZE; r++) {
            for (int c = 0; c < SIZE; c++) {
                largest = Math.max(largest, board[r][c]);
            }
        }
        return largest;
    }

    /**
     * Slides every tile in the given direction, merging equal neighbours at
     * most once per move. Returns true when the board actually changed; only
     * then is a new tile spawned and the move counted.
     */
    boolean move(Direction direction) {
        if (over) {
            return false;
        }
        int[][] before = copyOf(board);
        int gained = 0;

        for (int i = 0; i < SIZE; i++) {
            int[] line = readLine(i, direction);
            int[] merged = new int[SIZE];
            gained += mergeLine(line, merged);
            writeLine(i, direction, merged);
        }

        if (sameBoard(before, board)) {
            return false;
        }

        undoBoard = before;
        undoScore = score;
        undoMoves = moves;
        score += gained;
        moves++;
        if (largestTile() >= WINNING_TILE) {
            won = true;
        }
        spawnTile();
        over = !hasAnyMove();
        return true;
    }

    /** Restores the board from before the last successful move, if any. */
    boolean undo() {
        if (undoBoard == null) {
            return false;
        }
        board = undoBoard;
        score = undoScore;
        moves = undoMoves;
        undoBoard = null;
        won = largestTile() >= WINNING_TILE;
        over = !hasAnyMove();
        return true;
    }

    /**
     * Compacts one line towards index 0 and merges each pair of equal
     * neighbours once, so [2,2,4,0] becomes [4,4,0,0], never [8,0,0,0].
     * Writes the result into {@code out} and returns the points gained.
     */
    static int mergeLine(int[] line, int[] out) {
        // First compact: drop the gaps, keeping tile order.
        int[] compact = new int[SIZE];
        int count = 0;
        for (int i = 0; i < SIZE; i++) {
            if (line[i] != 0) {
                compact[count++] = line[i];
            }
        }
        // Then merge each equal pair once, left to right.
        int gained = 0;
        int write = 0;
        int i = 0;
        while (i < count) {
            if (i + 1 < count && compact[i + 1] == compact[i]) {
                out[write++] = compact[i] * 2;
                gained += compact[i] * 2;
                i += 2;
            } else {
                out[write++] = compact[i];
                i++;
            }
        }
        while (write < SIZE) {
            out[write++] = 0;
        }
        return gained;
    }

    /** Reads row/column {@code i} starting from the edge tiles slide towards. */
    private int[] readLine(int i, Direction direction) {
        int[] line = new int[SIZE];
        for (int j = 0; j < SIZE; j++) {
            int[] cell = cellOf(i, j, direction);
            line[j] = board[cell[0]][cell[1]];
        }
        return line;
    }

    private void writeLine(int i, Direction direction, int[] line) {
        for (int j = 0; j < SIZE; j++) {
            int[] cell = cellOf(i, j, direction);
            board[cell[0]][cell[1]] = line[j];
        }
    }

    /** Maps (line, position-from-target-edge) to a board cell. */
    private int[] cellOf(int line, int pos, Direction direction) {
        switch (direction) {
            case LEFT:  return new int[] { line, pos };
            case RIGHT: return new int[] { line, SIZE - 1 - pos };
            case UP:    return new int[] { pos, line };
            case DOWN:  return new int[] { SIZE - 1 - pos, line };
            default:    throw new IllegalStateException("Unknown direction");
        }
    }

    /** Drops a 2 (90%) or a 4 (10%) on a random empty cell. */
    private void spawnTile() {
        List<int[]> empty = new ArrayList<int[]>();
        for (int r = 0; r < SIZE; r++) {
            for (int c = 0; c < SIZE; c++) {
                if (board[r][c] == 0) {
                    empty.add(new int[] { r, c });
                }
            }
        }
        if (empty.isEmpty()) {
            return;
        }
        int[] cell = empty.get(random.nextInt(empty.size()));
        board[cell[0]][cell[1]] = random.nextInt(10) == 0 ? 4 : 2;
    }

    /** True while an empty cell or a mergeable pair remains. */
    boolean hasAnyMove() {
        for (int r = 0; r < SIZE; r++) {
            for (int c = 0; c < SIZE; c++) {
                if (board[r][c] == 0) {
                    return true;
                }
                if (c + 1 < SIZE && board[r][c] == board[r][c + 1]) {
                    return true;
                }
                if (r + 1 < SIZE && board[r][c] == board[r + 1][c]) {
                    return true;
                }
            }
        }
        return false;
    }

    private static int[][] copyOf(int[][] source) {
        int[][] copy = new int[SIZE][SIZE];
        for (int r = 0; r < SIZE; r++) {
            System.arraycopy(source[r], 0, copy[r], 0, SIZE);
        }
        return copy;
    }

    private static boolean sameBoard(int[][] a, int[][] b) {
        for (int r = 0; r < SIZE; r++) {
            for (int c = 0; c < SIZE; c++) {
                if (a[r][c] != b[r][c]) {
                    return false;
                }
            }
        }
        return true;
    }

    /** Test hook: replaces the board outright. Used only by the self-test. */
    void setBoardForTest(int[][] newBoard, int newScore) {
        board = copyOf(newBoard);
        score = newScore;
        moves = 0;
        won = largestTile() >= WINNING_TILE;
        over = !hasAnyMove();
        undoBoard = null;
    }
}

/**
 * ANSI terminal front end. Puts a Unix tty into raw mode via {@code stty}
 * when possible so WASD and the arrow keys react to single key presses;
 * otherwise reads whole lines. Restores the terminal on exit, including
 * Ctrl-C, through a shutdown hook.
 */
class Terminal {

    private static final String ESC = "\u001b";
    private static final int CELL_WIDTH = 10;

    private final boolean plain;
    private final BestScore bestScore = new BestScore();
    private String savedTtySettings;
    private boolean rawMode;

    Terminal(boolean plain) {
        this.plain = plain;
    }

    void run(Game game) {
        rawMode = enterRawMode();
        if (rawMode) {
            Runtime.getRuntime().addShutdownHook(new Thread(new Runnable() {
                public void run() {
                    close();
                }
            }));
        }

        String message = "Slide the tiles. Merge equals, reach 2048.";
        boolean confirmingRestart = false;
        boolean running = true;

        while (running) {
            render(game, message, confirmingRestart);
            int key = readKey();
            if (key < 0) {              // EOF: piped input ran out.
                break;
            }

            if (confirmingRestart) {
                confirmingRestart = false;
                if (key == 'y' || key == 'Y') {
                    game.reset();
                    message = "New game. Good luck!";
                } else {
                    message = "Restart cancelled.";
                }
                continue;
            }

            Direction direction = directionFor(key);
            if (direction != null) {
                if (game.isOver()) {
                    message = "Game over. Press R to restart or Q to quit.";
                } else if (game.move(direction)) {
                    bestScore.record(game.getScore());
                    message = statusMessage(game);
                } else {
                    message = "Nothing moves that way.";
                }
            } else if (key == 'q' || key == 'Q' || key == 3) {   // Q or Ctrl-C
                running = false;
            } else if (key == 'r' || key == 'R') {
                if (game.getMoves() == 0) {
                    game.reset();
                    message = "New game. Good luck!";
                } else {
                    confirmingRestart = true;
                    message = "Restart and lose this board?";
                }
            } else if (key == 'u' || key == 'U') {
                message = game.undo() ? "Undone." : "Nothing to undo.";
            }
            // Any other key simply redraws.
        }

        render(game, "Final score: " + game.getScore()
                + "   Best: " + bestScore.get() + "   Thanks for playing!", false);
        System.out.println();
    }

    private String statusMessage(Game game) {
        if (game.isOver()) {
            return "Game over - no moves left. Press R to restart or Q to quit.";
        }
        if (game.hasWon()) {
            return "2048! You win - keep going for a higher score.";
        }
        return "";
    }

    private Direction directionFor(int key) {
        switch (key) {
            case 'w': case 'W': case Key.UP:    return Direction.UP;
            case 's': case 'S': case Key.DOWN:  return Direction.DOWN;
            case 'a': case 'A': case Key.LEFT:  return Direction.LEFT;
            case 'd': case 'D': case Key.RIGHT: return Direction.RIGHT;
            default: return null;
        }
    }

    // ------------------------------------------------------------------ input

    /** Key codes for the arrow keys, kept clear of ordinary characters. */
    private static class Key {
        static final int UP = 1001;
        static final int DOWN = 1002;
        static final int LEFT = 1003;
        static final int RIGHT = 1004;
    }

    private BufferedReader lineReader;

    /**
     * Reads one key press. In raw mode this is a single byte, decoding the
     * ESC [ A/B/C/D (and ESC O ...) sequences terminals send for arrows.
     * In line mode it reads a line and uses its first character.
     * Returns -1 on end of input.
     */
    private int readKey() {
        try {
            if (!rawMode) {
                if (lineReader == null) {
                    lineReader = new BufferedReader(new InputStreamReader(System.in));
                }
                String line = lineReader.readLine();
                if (line == null) {
                    return -1;
                }
                line = line.trim();
                return line.isEmpty() ? '\n' : line.charAt(0);
            }

            int b = System.in.read();
            if (b != 27) {                      // Not an escape sequence.
                return b;
            }
            // Arrow keys arrive as one burst; a lone Esc means "quit".
            int second = readByteWithTimeout();
            if (second != '[' && second != 'O') {
                return 'q';
            }
            int third = readByteWithTimeout();
            switch (third) {
                case 'A': return Key.UP;
                case 'B': return Key.DOWN;
                case 'C': return Key.RIGHT;
                case 'D': return Key.LEFT;
                default:  return -2;            // Unknown sequence: ignore.
            }
        } catch (IOException e) {
            return -1;
        }
    }

    /** Waits briefly for the next byte of an escape sequence. */
    private int readByteWithTimeout() throws IOException {
        for (int i = 0; i < 30; i++) {
            if (System.in.available() > 0) {
                return System.in.read();
            }
            try {
                Thread.sleep(1);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
                break;
            }
        }
        return -1;
    }

    // ------------------------------------------------------------- raw terminal

    private boolean enterRawMode() {
        if (System.console() == null) {
            return false;                       // Piped or IDE console.
        }
        try {
            savedTtySettings = stty("-g");
            if (savedTtySettings == null) {
                return false;
            }
            stty("-icanon", "-echo", "min", "1", "time", "0");
            return true;
        } catch (Exception e) {
            return false;                       // e.g. Windows: line mode it is.
        }
    }

    /** Restores the tty exactly as it was found. Safe to call twice. */
    synchronized void close() {
        if (rawMode && savedTtySettings != null) {
            try {
                stty(savedTtySettings.trim());
            } catch (Exception ignored) {
                // Nothing sensible left to do while shutting down.
            }
            rawMode = false;
        }
        if (!plain) {
            System.out.print(ESC + "[0m");
            System.out.flush();
        }
    }

    private String stty(String... args) throws IOException, InterruptedException {
        String[] command = new String[args.length + 1];
        command[0] = "stty";
        System.arraycopy(args, 0, command, 1, args.length);
        Process process = new ProcessBuilder(command)
                .redirectInput(ProcessBuilder.Redirect.INHERIT)
                .redirectError(ProcessBuilder.Redirect.INHERIT)
                .start();
        StringBuilder output = new StringBuilder();
        int ch;
        while ((ch = process.getInputStream().read()) != -1) {
            output.append((char) ch);
        }
        if (process.waitFor() != 0) {
            throw new IOException("stty failed");
        }
        return output.toString();
    }

    // ----------------------------------------------------------------- output

    private void render(Game game, String message, boolean confirmingRestart) {
        StringBuilder out = new StringBuilder();
        if (!plain) {
            out.append(ESC).append("[H").append(ESC).append("[2J");
        }

        out.append('\n');
        out.append(plain ? "  2048" : "  " + ESC + "[1m2048" + ESC + "[0m")
           .append("   Java terminal edition (c. 2012)\n");
        out.append(String.format("  Score: %-8d Best: %-8d Moves: %d%n",
                game.getScore(), Math.max(bestScore.get(), game.getScore()),
                game.getMoves()));
        out.append('\n');

        appendBorder(out, "\u250c", "\u252c", "\u2510");
        for (int r = 0; r < Game.SIZE; r++) {
            for (int line = 0; line < 3; line++) {
                out.append("  ").append(borderChar("\u2502"));
                for (int c = 0; c < Game.SIZE; c++) {
                    int value = game.tileAt(r, c);
                    String text = (line == 1 && value != 0)
                            ? centre(String.valueOf(value), CELL_WIDTH)
                            : spaces(CELL_WIDTH);
                    out.append(tileCell(value, text)).append(borderChar("\u2502"));
                }
                out.append('\n');
            }
            if (r < Game.SIZE - 1) {
                appendBorder(out, "\u251c", "\u253c", "\u2524");
            }
        }
        appendBorder(out, "\u2514", "\u2534", "\u2518");

        out.append('\n');
        if (confirmingRestart) {
            out.append("  Restart? Press Y to confirm, any other key to cancel.\n");
        } else if (message != null && message.length() > 0) {
            out.append("  ").append(message).append('\n');
        } else {
            out.append('\n');
        }
        out.append("  WASD / arrows: move    U: undo    R: restart    Q: quit\n");
        if (!rawMode) {
            out.append("  (line mode: type a letter, then Enter)\n");
        }

        System.out.print(out.toString());
        System.out.flush();
    }

    private void appendBorder(StringBuilder out, String left, String mid, String right) {
        out.append("  ").append(borderChar(left));
        for (int c = 0; c < Game.SIZE; c++) {
            out.append(borderRun(CELL_WIDTH));
            out.append(borderChar(c < Game.SIZE - 1 ? mid : right));
        }
        out.append('\n');
    }

    private String borderChar(String ch) {
        return plain ? ch : ESC + "[38;5;137m" + ch + ESC + "[0m";
    }

    private String borderRun(int width) {
        StringBuilder run = new StringBuilder();
        for (int i = 0; i < width; i++) {
            run.append('\u2500');
        }
        return plain ? run.toString()
                : ESC + "[38;5;137m" + run.toString() + ESC + "[0m";
    }

    /** One tile cell: the classic 2048 palette as 256-colour ANSI codes. */
    private String tileCell(int value, String text) {
        if (plain) {
            return text;
        }
        int background;
        int foreground;
        switch (value) {
            case 0:    background = 240; foreground = 240; break;
            case 2:    background = 254; foreground = 59;  break;
            case 4:    background = 230; foreground = 59;  break;
            case 8:    background = 215; foreground = 231; break;
            case 16:   background = 209; foreground = 231; break;
            case 32:   background = 203; foreground = 231; break;
            case 64:   background = 196; foreground = 231; break;
            case 128:  background = 227; foreground = 59;  break;
            case 256:  background = 226; foreground = 59;  break;
            case 512:  background = 220; foreground = 59;  break;
            case 1024: background = 214; foreground = 231; break;
            case 2048: background = 178; foreground = 231; break;
            default:   background = 93;  foreground = 231; break;  // beyond 2048
        }
        return ESC + "[1;48;5;" + background + ";38;5;" + foreground + "m"
                + text + ESC + "[0m";
    }

    private static String centre(String text, int width) {
        int left = (width - text.length()) / 2;
        return spaces(left) + text + spaces(width - left - text.length());
    }

    private static String spaces(int count) {
        StringBuilder sb = new StringBuilder();
        for (int i = 0; i < count; i++) {
            sb.append(' ');
        }
        return sb.toString();
    }
}

/** Persists the best score in {@code ~/.java-2048.properties}. */
class BestScore {

    private final File file = new File(System.getProperty("user.home"),
            ".java-2048.properties");
    private int best;

    BestScore() {
        Properties properties = new Properties();
        FileInputStream in = null;
        try {
            in = new FileInputStream(file);
            properties.load(in);
            best = Integer.parseInt(properties.getProperty("best", "0"));
        } catch (Exception ignored) {
            best = 0;                           // First run, or unreadable.
        } finally {
            closeQuietly(in);
        }
    }

    int get() {
        return best;
    }

    void record(int score) {
        if (score <= best) {
            return;
        }
        best = score;
        Properties properties = new Properties();
        properties.setProperty("best", String.valueOf(best));
        FileOutputStream out = null;
        try {
            out = new FileOutputStream(file);
            properties.store(out, "2048 best score");
        } catch (IOException ignored) {
            // A read-only home directory must not break the game.
        } finally {
            closeQuietly(out);
        }
    }

    private static void closeQuietly(java.io.Closeable closeable) {
        if (closeable != null) {
            try {
                closeable.close();
            } catch (IOException ignored) {
                // Nothing to recover here.
            }
        }
    }
}

/**
 * Built-in checks for the merge rules, in the spirit of the unit tests an
 * enterprise codebase of the era would have had - but dependency-free, so
 * they run anywhere: {@code java Main --self-test}.
 */
class SelfTest {

    private static int failures;

    static boolean run() {
        failures = 0;

        checkMerge(new int[] { 2, 2, 0, 0 }, new int[] { 4, 0, 0, 0 }, 4);
        checkMerge(new int[] { 2, 2, 2, 2 }, new int[] { 4, 4, 0, 0 }, 8);
        checkMerge(new int[] { 2, 2, 4, 0 }, new int[] { 4, 4, 0, 0 }, 4);
        checkMerge(new int[] { 4, 2, 2, 0 }, new int[] { 4, 4, 0, 0 }, 4);
        checkMerge(new int[] { 2, 0, 2, 4 }, new int[] { 4, 4, 0, 0 }, 4);
        checkMerge(new int[] { 2, 0, 0, 2 }, new int[] { 4, 0, 0, 0 }, 4);
        checkMerge(new int[] { 2, 0, 2, 2 }, new int[] { 4, 2, 0, 0 }, 4);
        checkMerge(new int[] { 0, 0, 0, 2 }, new int[] { 2, 0, 0, 0 }, 0);
        checkMerge(new int[] { 2, 4, 8, 16 }, new int[] { 2, 4, 8, 16 }, 0);

        Game game = new Game(new Random(42L));

        // A fresh board starts with exactly two tiles.
        int tiles = 0;
        for (int r = 0; r < Game.SIZE; r++) {
            for (int c = 0; c < Game.SIZE; c++) {
                if (game.tileAt(r, c) != 0) {
                    tiles++;
                }
            }
        }
        check("new game spawns two tiles", tiles == 2);

        // Sliding left merges the pair and scores; a new tile then spawns.
        game.setBoardForTest(new int[][] {
                { 2, 2, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } }, 0);
        check("move left changes the board", game.move(Direction.LEFT));
        check("merged tile is 4", game.tileAt(0, 0) == 4);
        check("score counts the merge", game.getScore() == 4);
        check("move is counted", game.getMoves() == 1);

        // Undo restores the pre-move board and score.
        check("undo succeeds", game.undo());
        check("undo restores tiles", game.tileAt(0, 0) == 2 && game.tileAt(0, 1) == 2);
        check("undo restores score", game.getScore() == 0);

        // A move that changes nothing is rejected and spawns nothing.
        game.setBoardForTest(new int[][] {
                { 2, 4, 8, 16 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } }, 0);
        check("blocked move is rejected", !game.move(Direction.LEFT));
        check("blocked move scores nothing", game.getScore() == 0);

        // Reaching 2048 wins; play may continue.
        game.setBoardForTest(new int[][] {
                { 1024, 1024, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } }, 0);
        game.move(Direction.LEFT);
        check("reaching 2048 wins", game.hasWon() && game.tileAt(0, 0) == 2048);
        check("game continues after winning", !game.isOver());

        // A full board with no equal neighbours is game over.
        game.setBoardForTest(new int[][] {
                { 2, 4, 2, 4 }, { 4, 2, 4, 2 }, { 2, 4, 2, 4 }, { 4, 2, 4, 2 } }, 0);
        check("dead board is game over", game.isOver() && !game.hasAnyMove());

        // ...but one equal pair keeps it alive.
        game.setBoardForTest(new int[][] {
                { 2, 2, 4, 8 }, { 4, 8, 16, 32 },
                { 8, 16, 32, 64 }, { 16, 32, 64, 128 } }, 0);
        check("one mergeable pair is not game over", !game.isOver());

        if (failures == 0) {
            System.out.println("Self-test: all checks passed.");
            return true;
        }
        System.out.println("Self-test: " + failures + " check(s) FAILED.");
        return false;
    }

    private static void checkMerge(int[] line, int[] expected, int expectedGain) {
        int[] out = new int[Game.SIZE];
        int gained = Game.mergeLine(line, out);
        boolean ok = gained == expectedGain;
        for (int i = 0; i < Game.SIZE; i++) {
            ok = ok && out[i] == expected[i];
        }
        check("merge " + show(line) + " -> " + show(expected)
                + " (+" + expectedGain + ")", ok);
    }

    private static String show(int[] line) {
        StringBuilder sb = new StringBuilder("[");
        for (int i = 0; i < line.length; i++) {
            if (i > 0) {
                sb.append(',');
            }
            sb.append(line[i]);
        }
        return sb.append(']').toString();
    }

    private static void check(String name, boolean condition) {
        System.out.println((condition ? "  PASS  " : "  FAIL  ") + name);
        if (!condition) {
            failures++;
        }
    }
}
