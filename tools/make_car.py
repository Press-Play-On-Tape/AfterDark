#!/usr/bin/env python3
"""Generates the passing car: images/car_small_16x8.png and images/car_big_44x24.png.

Each sheet has two frames: 0 drives left, 1 drives right. The car is white line
art with a black body, and gets a 1px black outline (like the other street
sprites), so the game draws it with drawExternalMask() at TX(x) - 1, TY(y) - 1.

    python3 tools/make_car.py      (needs Pillow; then run png2sprites.py)

Edit the PNGs freely afterwards; this script is only the starting point.
"""
import os

from PIL import Image

# Facing right. '#' white, '.' black, ' ' transparent (outside the car).
# Small: 14 x 5 (the car's size in the world).
SMALL = [
    "   ######     ",
    "  #.#..#.#    ",
    "##############",
    "#..##....##..#",
    " ..##.  .##.  ",
]


def big():
    """42 x 15: the small car at the scope's 3x zoom, with more detail."""
    W, H = 42, 15
    g = [[" "] * W for _ in range(H)]

    def put(x, y, c="#"):
        if 0 <= x < W and 0 <= y < H:
            g[y][x] = c

    # body silhouette (black), then the cab on top of it
    for y in range(5, 12):
        for x in range(W):
            put(x, y, ".")
    for y in range(0, 5):
        x0 = 13 - y if y < 5 else 8   # rear window slope
        x1 = 27 + y + (y > 2)         # windscreen slope
        for x in range(x0, x1 + 1):
            put(x, y, ".")

    # cab outline: roof, rear pillar, windscreen
    for x in range(13, 28):
        put(x, 0)
    for y in range(1, 5):
        put(13 - y, y)
        put(27 + y + (y > 2), y)
        if y > 2:
            put(27 + y, y)
    # windows: 50% dither glass, split by the door pillar
    for y in range(2, 5):
        for x in range(14 - y + 1, 27 + y):
            if x not in (20, 21) and (x + y) & 1:
                put(x, y)
    for y in range(1, 5):
        put(20, y)

    # body: beltline, rounded bumpers, sill
    for x in range(1, W - 1):
        put(x, 5)
    for y in range(6, 11):
        put(0, y)
        put(W - 1, y)
    # headlight (front, right) and tail light (rear, left)
    for y in (6, 7):
        put(W - 2, y)
        put(W - 3, y)
    put(1, 6)
    put(1, 7)
    # door shut lines and handles
    for y in range(6, 11):
        put(20, y)
        put(30, y)
    put(16, 7)
    put(17, 7)
    put(26, 7)
    put(27, 7)

    # wheels with arches: centres at x 9 and 32, on the bottom row
    for cx in (9, 32):
        for x in range(cx - 5, cx + 6):
            for y in range(6, 15):
                d2 = (x - cx) ** 2 + (y - 11) ** 2
                if d2 <= 3.6 ** 2:
                    put(x, y, "#" if d2 >= 2.6 ** 2 or d2 <= 0.8 else ".")  # tyre, hub
                elif d2 <= 5 ** 2 and y <= 11:
                    put(x, y, ".")                                      # arch gap
                elif y > 11:
                    put(x, y, " ") if g[y][x] == "." else None
    # sill between and beyond the wheels
    for x in list(range(1, 4)) + list(range(15, 27)) + list(range(38, W - 1)):
        put(x, 11)
    for y in range(12, 15):
        for x in range(W):
            if g[y][x] == "." and not any(abs(x - cx) <= 4 for cx in (9, 32)):
                g[y][x] = " "
    return ["".join(r) for r in g]


def sheet(rows, fw, fh):
    """Two frames (left, right) with a 1px black outline round the car."""
    h, w = len(rows), len(rows[0])
    im = Image.new("RGBA", (fw * 2, fh), (0, 0, 0, 0))
    for f, flip in enumerate((True, False)):
        src = [r[::-1] if flip else r for r in rows]
        for y in range(h):
            for x in range(w):
                c = src[y][x]
                if c != " ":
                    continue
                # outline: transparent pixels next to the car turn black
            pass
        for y in range(-1, h + 1):
            for x in range(-1, w + 1):
                inside = 0 <= y < h and 0 <= x < w and src[y][x] != " "
                near = any(0 <= y + dy < h and 0 <= x + dx < w and src[y + dy][x + dx] != " "
                           for dx in (-1, 0, 1) for dy in (-1, 0, 1))
                if inside:
                    col = (255, 255, 255, 255) if src[y][x] == "#" else (0, 0, 0, 255)
                elif near:
                    col = (0, 0, 0, 255)
                else:
                    continue
                im.putpixel((f * fw + x + 1, y + 1), col)
    return im


def show(im):
    for y in range(im.height):
        print("".join(" " if im.getpixel((x, y))[3] < 128 else ("#" if im.getpixel((x, y))[0] else ".")
                      for x in range(im.width)))


here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "images")
small = sheet(SMALL, 16, 8)
large = sheet(big(), 44, 24)
small.save(os.path.join(here, "car_small_16x8.png"))
large.save(os.path.join(here, "car_big_44x24.png"))
show(small)
show(large)
