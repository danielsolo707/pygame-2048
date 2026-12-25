"""Score boxes must keep long SCORE/BEST values inside their 90 px box."""

from __future__ import annotations

import os

os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
os.environ.setdefault("SDL_AUDIODRIVER", "dummy")

import pygame  # noqa: E402

from game import constants as C  # noqa: E402
from game.ui import GameApp  # noqa: E402


def test_fit_score_stays_inside_box() -> None:
    app = GameApp()
    try:
        box = pygame.Rect(C.WIDTH - 105, 16, 90, 55)
        for value in (0, 2048, 12345, 99999, 123456, 1234567, 123456789, 10**12):
            surf = app._fit_score(str(value), box.width - 8)
            assert surf.get_width() <= box.width - 8
            assert surf.get_height() <= box.height - 24 - 4
    finally:
        pygame.quit()


def test_rendered_best_does_not_paint_outside_its_box() -> None:
    app = GameApp()
    try:
        app.board.grid = [[2, 4, 2, 4], [4, 2, 4, 2], [2, 4, 2, 4], [4, 2, 4, 0]]
        app.board.score = 1234567
        app.best = 1234567
        app.show_win_banner = False
        app._draw()
        # BEST box is x 395..485; no white text pixels may spill left or right of it.
        box = pygame.Rect(C.WIDTH - 105, 16, 90, 55)
        for x in list(range(380, box.left)) + list(range(box.right, 500)):
            for y in range(20, 70):
                assert app.window.get_at((x, y))[:3] != (255, 255, 255), (x, y)
    finally:
        pygame.quit()
