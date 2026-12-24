#!/usr/bin/env python3
"""Drive the built Blood 2048 binary in a real PTY, assert it plays,
and render the final terminal frame to a PNG screenshot."""
import fcntl
import os
import pty
import re
import select
import struct
import sys
import termios
import time

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
BIN = os.path.join(HERE, "game2048")
SHOT = os.path.join(HERE, "..", "shots", "blood.png")
COLS, ROWS = 50, 26


class Screen:
    def __init__(self):
        self.cells = [[[" ", None, None, False] for _ in range(COLS)] for _ in range(ROWS)]
        self.r = self.c = 0
        self.fg = self.bg = None
        self.bold = False

    def feed(self, data: bytes):
        text = data.decode("utf-8", "replace")
        i = 0
        while i < len(text):
            ch = text[i]
            if ch == "\x1b" and i + 1 < len(text) and text[i + 1] == "[":
                m = re.match(r"\x1b\[([0-9;?]*)([A-Za-z])", text[i:])
                if m:
                    params, final = m.group(1), m.group(2)
                    self.csi(params, final)
                    i += m.end()
                    continue
            elif ch == "\r":
                self.c = 0
            elif ch == "\n":
                self.r = min(self.r + 1, ROWS - 1)
            elif ch >= " ":
                if 0 <= self.r < ROWS and 0 <= self.c < COLS:
                    self.cells[self.r][self.c] = [ch, self.fg, self.bg, self.bold]
                self.c += 1
            i += 1

    def csi(self, params, final):
        nums = [int(p) if p else 0 for p in params.lstrip("?").split(";")] if params.lstrip("?") else []
        if final == "H":
            self.r = (nums[0] - 1) if len(nums) > 0 and nums[0] else 0
            self.c = (nums[1] - 1) if len(nums) > 1 and nums[1] else 0
        elif final == "J":
            for r in range(self.r, ROWS):
                start = self.c if r == self.r else 0
                for c in range(start, COLS):
                    self.cells[r][c] = [" ", None, None, False]
        elif final == "K":
            for c in range(self.c, COLS):
                self.cells[self.r][c] = [" ", None, None, False]
        elif final == "m":
            if not nums:
                nums = [0]
            j = 0
            while j < len(nums):
                n = nums[j]
                if n == 0:
                    self.fg = self.bg = None
                    self.bold = False
                elif n == 1:
                    self.bold = True
                elif n in (38, 48) and j + 2 < len(nums) and nums[j + 1] == 5:
                    if n == 38:
                        self.fg = nums[j + 2]
                    else:
                        self.bg = nums[j + 2]
                    j += 2
                j += 1

    def text(self):
        return "\n".join("".join(cell[0] for cell in row).rstrip() for row in self.cells)


def color256(n, default):
    if n is None:
        return default
    base = [(0,0,0),(128,0,0),(0,128,0),(128,128,0),(0,0,128),(128,0,128),
            (0,128,128),(192,192,192),(128,128,128),(255,0,0),(0,255,0),
            (255,255,0),(0,0,255),(255,0,255),(0,255,255),(255,255,255)]
    if n < 16:
        return base[n]
    if n >= 232:
        v = 8 + (n - 232) * 10
        return (v, v, v)
    n -= 16
    conv = lambda x: 0 if x == 0 else 55 + x * 40
    return (conv(n // 36), conv((n // 6) % 6), conv(n % 6))


def render_png(screen, path):
    cw, chh = 14, 27
    img = Image.new("RGB", (COLS * cw + 24, ROWS * chh + 24), (24, 22, 20))
    d = ImageDraw.Draw(img)
    font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf", 19)
    for r, row in enumerate(screen.cells):
        for c, (ch, fg, bg, _bold) in enumerate(row):
            x, y = 12 + c * cw, 12 + r * chh
            if bg is not None:
                d.rectangle([x, y, x + cw - 1, y + chh - 1], fill=color256(bg, (24, 22, 20)))
            if ch != " ":
                d.text((x + 1, y + 3), ch, font=font, fill=color256(fg, (238, 228, 218)))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.save(path)


def main():
    pid, fd = pty.fork()
    if pid == 0:
        os.execv(BIN, [BIN])
    fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack("HHHH", ROWS, COLS, 0, 0))
    screen = Screen()
    raw = b""

    def drain(wait=0.35):
        nonlocal raw
        end = time.time() + wait
        while time.time() < end:
            r, _, _ = select.select([fd], [], [], 0.05)
            if r:
                try:
                    data = os.read(fd, 65536)
                except OSError:
                    break
                if not data:
                    break
                raw += data
                screen.feed(data)
                end = time.time() + 0.12

    drain(0.8)
    initial = screen.text()
    assert "2048" in initial and "Score:" in initial, initial
    assert "Moves: 0" in initial, initial

    # WASD + arrow keys, then restart, then play a real sequence.
    for key in [b"a", b"s", b"d", b"w", b"\x1b[D", b"\x1b[C"]:
        os.write(fd, key)
        drain()
    os.write(fd, b"r")
    drain()
    assert "Moves: 0" in screen.text(), screen.text()
    for key in [b"a", b"a", b"s", b"d", b"s", b"a", b"w", b"a",
                b"s", b"d", b"d", b"s", b"a", b"\x1b[B", b"\x1b[D", b"s"]:
        os.write(fd, key)
        drain(0.22)
    final = screen.text()
    print(final)
    m = re.search(r"Moves: (\d+)", final)
    assert m and int(m.group(1)) >= 5, final
    tiles = [int(t) for t in re.findall(r"\b(2|4|8|16|32|64|128|256|512|1024|2048)\b", final)]
    assert len(tiles) >= 3, final

    render_png(screen, SHOT)
    print("screenshot:", os.path.abspath(SHOT))

    os.write(fd, b"q")
    drain(0.8)
    _, status = os.waitpid(pid, 0)
    assert os.WIFEXITED(status) and os.WEXITSTATUS(status) == 0, status
    assert b"Thanks for playing!" in raw
    print("PTY TEST OK: exit 0, moves =", m.group(1), ", tiles on board =", len(tiles))


if __name__ == "__main__":
    sys.exit(main())
