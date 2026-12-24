#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Draws the app's icons: an hourglass in a palace arch at night. Original
# art, nothing from the game. Needs Pillow.
#   tools/mkicon.py

from pathlib import Path

from PIL import Image, ImageDraw

S = 16  # draw 16 times as large, then shrink
OUT = Path(__file__).resolve().parent.parent / "metadata"


def scaled(points):
    return [(x * S, y * S) for x, y in points]


def draw():
    im = Image.new("RGBA", (64 * S, 64 * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)

    def ellipse(x0, y0, x1, y1, fill):
        d.ellipse([x0 * S, y0 * S, x1 * S, y1 * S], fill=fill)

    def box(x0, y0, x1, y1, fill):
        d.rectangle([x0 * S, y0 * S, x1 * S, y1 * S], fill=fill)

    # The wall, and the pointed arch in it with the night sky.
    d.rounded_rectangle([1 * S, 1 * S, 63 * S, 63 * S], 9 * S, fill=(196, 138, 74, 255))
    for y in range(12, 60, 12):
        box(1.5, y, 62.5, y + 1, (168, 112, 56, 255))
    d.polygon(scaled([(32, 4), (47, 14), (54, 28), (54, 60), (10, 60), (10, 28), (17, 14)]), fill=(110, 66, 34, 255))
    d.polygon(scaled([(32, 8), (45, 17), (51, 29), (51, 60), (13, 60), (13, 29), (19, 17)]), fill=(24, 28, 74, 255))
    ellipse(36, 15, 45, 24, (244, 236, 200, 255))
    ellipse(33.5, 13.5, 42.5, 22.5, (24, 28, 74, 255))
    for x, y in ((21, 22), (18, 33), (46, 34), (26, 16)):
        ellipse(x, y, x + 1.4, y + 1.4, (255, 255, 255, 255))

    # The hourglass.
    glass = (150, 208, 226, 255)
    sand = (250, 204, 72, 255)
    wood = (232, 92, 48, 255)
    d.polygon(scaled([(21, 27), (43, 27), (42, 34), (33.5, 41), (42, 49), (43, 56), (21, 56), (22, 49), (30.5, 41), (22, 34)]), fill=glass)
    d.polygon(scaled([(24.2, 33), (39.8, 33), (39.4, 34), (32, 40.5), (24.6, 34)]), fill=sand)
    box(31.4, 40, 32.6, 52, sand)
    d.polygon(scaled([(32, 46.5), (40, 53), (40.4, 55), (23.6, 55), (24, 53)]), fill=sand)
    d.rounded_rectangle([18 * S, 24 * S, 46 * S, 28 * S], 1.5 * S, fill=wood)
    d.rounded_rectangle([18 * S, 55 * S, 46 * S, 59 * S], 1.5 * S, fill=wood)
    return im


if __name__ == "__main__":
    big = draw()
    for size in (16, 32, 64):
        big.resize((size, size), Image.LANCZOS).save(OUT / f"icon{size}.png")
