#!/usr/bin/env python3
"""Build docs/shots/og.png (1200x630) from docs/shots/web.png.

The journey screenshot is 1280x960 (4:3), but social cards expect roughly
1.91:1 and crop or letterbox a 4:3 image badly.  Rather than cutting the
page off, this scales the full screenshot to 630 px tall and centres it on
a 1200x630 canvas filled with the screenshot's own background colour.
"""
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SHOTS = ROOT / "docs" / "shots"
SRC = SHOTS / "web.png"
OUT = SHOTS / "og.png"
SIZE = (1200, 630)


def main() -> int:
    shot = Image.open(SRC).convert("RGB")
    bg = shot.getpixel((0, 0))
    canvas = Image.new("RGB", SIZE, bg)
    scale = SIZE[1] / shot.height
    width = round(shot.width * scale)
    resized = shot.resize((width, SIZE[1]), Image.LANCZOS)
    canvas.paste(resized, ((SIZE[0] - width) // 2, 0))
    canvas.save(OUT, optimize=True)
    print(f"wrote {OUT.relative_to(ROOT)} {SIZE[0]}x{SIZE[1]} from {SRC.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
