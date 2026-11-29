#!/usr/bin/env python3
"""Generates images/title_banner_128x40.png - the 'AFTER DARK' title banner.

The letters are drawn, not taken from a font: each one is a few strokes of a
round 5px pen (so every line is 5 pixels thick with round ends and corners),
drawn 8x oversize and scaled down so the curves come out smooth. The name sits
on two lines (AFTER / DARK), hollow (a 1px white edge with a black inside) or
solid. The banner is opaque - white on black - so the game draws it with
Sprites::drawOverwrite() and needs no mask.

    python3 tools/make_title_banner.py      (needs Pillow; then run png2sprites.py)

To add a letter, give its width and strokes in LETTERS. Edit the PNG freely
afterwards; this script is only the starting point.
"""
import os

from PIL import Image, ImageDraw

W, H = 128, 40
LINES = ["AFTER", "DARK"]
PEN = 5.0            # stroke thickness in pixels
CAP = 17             # letter height
GAP = 2              # pixels between letters
LINE_GAP = 3         # rows between the two lines
HOLLOW = True        # white edge with a black inside; False for solid white letters
SS = 8               # drawn this many times oversize, then scaled down

# Letter skeletons: width, then strokes along the pen's centre line (pixel units,
# the pen is PEN wide so 2.5 keeps it inside the letter's box).
#   ("l", [(x, y), ...])           a polyline
#   ("a", cx, cy, r, start, end)   an arc, in degrees (0 = right, clockwise)
LETTERS = {
    "A": (16, [("l", [(2.5, 14.5), (2.5, 8)]), ("l", [(13.5, 14.5), (13.5, 8)]),
               ("a", 8, 8, 5.5, 180, 360), ("l", [(2.5, 10.5), (13.5, 10.5)])]),
    "D": (15, [("l", [(6.5, 2.5), (2.5, 2.5), (2.5, 14.5), (6.5, 14.5)]), ("a", 6.5, 8.5, 6, 270, 450)]),
    "E": (13, [("l", [(10.5, 2.5), (2.5, 2.5), (2.5, 14.5), (10.5, 14.5)]), ("l", [(2.5, 8.5), (9, 8.5)])]),
    "F": (13, [("l", [(2.5, 14.5), (2.5, 2.5), (10.5, 2.5)]), ("l", [(2.5, 8.5), (9, 8.5)])]),
    "K": (14, [("l", [(2.5, 2.5), (2.5, 14.5)]), ("l", [(11.5, 2.5), (3.5, 9.5)]), ("l", [(6, 7.5), (11.5, 14.5)])]),
    "R": (14, [("l", [(2.5, 14.5), (2.5, 2.5), (7.5, 2.5)]), ("a", 7.5, 5.5, 3, 270, 450),
               ("l", [(7.5, 8.5), (2.5, 8.5)]), ("l", [(6.5, 8.5), (11.5, 14.5)])]),
    "T": (15, [("l", [(2.5, 2.5), (12.5, 2.5)]), ("l", [(7.5, 2.5), (7.5, 14.5)])]),
}


def word(text):
    """1-bit image of one line of letters."""
    w = sum(LETTERS[c][0] for c in text) + GAP * (len(text) - 1)
    im = Image.new("L", (w * SS, CAP * SS), 0)
    d = ImageDraw.Draw(im)
    r = PEN / 2 * SS

    def dot(x, y):                                   # round end / corner
        d.ellipse([x - r, y - r, x + r, y + r], fill=255)

    x0 = 0
    for c in text:
        cw, strokes = LETTERS[c]
        for s in strokes:
            if s[0] == "l":
                pts = [((x0 + x) * SS, y * SS) for x, y in s[1]]
                d.line(pts, fill=255, width=int(PEN * SS))
                for p in pts:
                    dot(*p)
            else:
                _, cx, cy, rr, a0, a1 = s
                cx, cy, rr = (x0 + cx) * SS, cy * SS, rr * SS
                d.arc([cx - rr - r, cy - rr - r, cx + rr + r, cy + rr + r], a0, a1, fill=255, width=int(PEN * SS))
        x0 += cw + GAP
    return im.resize((w, CAP), Image.BOX).point(lambda v: 255 if v >= 128 else 0)


def hollow(img):
    """Keeps only the 1px edge of each shape."""
    w, h = img.size
    src = img.load()
    out = Image.new("L", (w, h), 0)
    dst = out.load()
    for y in range(h):
        for x in range(w):
            if src[x, y] and any(not (0 <= x + dx < w and 0 <= y + dy < h) or not src[x + dx, y + dy]
                                 for dx in (-1, 0, 1) for dy in (-1, 0, 1)):
                dst[x, y] = 255
    return out


banner = Image.new("L", (W, H), 0)
y = (H - (CAP * len(LINES) + LINE_GAP * (len(LINES) - 1))) // 2
for text in LINES:
    g = word(text)
    if HOLLOW:
        g = hollow(g)
    banner.paste(g, ((W - g.width) // 2, y))
    y += CAP + LINE_GAP

dst = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "images", "title_banner_128x40.png")
banner.convert("RGB").save(dst)   # opaque: white on black
for yy in range(H):
    print("".join("#" if banner.getpixel((xx, yy)) else "." for xx in range(W)))
