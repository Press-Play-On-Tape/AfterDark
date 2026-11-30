#!/usr/bin/env python3
"""Converts every PNG in ../images into ../src/Images.h (Arduboy Sprites format).

	python3 tools/png2sprites.py          (needs Pillow: pip3 install pillow)

PNG conventions
  * File name:  <name>_<W>x<H>.png  - frames are W x H, laid out left to right,
    and in further rows top to bottom if the sheet is more than one frame high
    (numbered across each row, then down: in a 2-wide sheet the left column is
    frames 0, 2, 4...).
  * H should be a multiple of 8 (smaller frames are padded with transparency).
  * Colours:    light opaque pixel -> white, dark opaque pixel -> black,
				transparent pixel (alpha < 128) -> not drawn.

All arrays are placed in namespace Images, named in PascalCase from the file
name, e.g. lamp_big_20x48.png -> Images::LampBig.

Output per PNG, e.g. lamp_big_20x48.png:
  LampBig        width, height, then image frames      (Sprites format)
  LampBig_Mask   one mask frame per image frame        (only if the PNG has
														transparency)
Images with a mask are drawn with Sprites::drawExternalMask(); fully opaque
images with Sprites::drawOverwrite().

Animated sheets (more than one row of frames) where only part of each frame
changes from row to row, and the outline (mask) never does, are split to save
space, e.g. car_big_44x24.png in a 2 x 4 grid:
  CarBig, CarBig_Mask           the first row only (frames 0, 1)
  CarBigAnim, CarBigAnim_Mask   just the part that changes, every frame (0..7)
  CarBigAnimX, CarBigAnimY      where that part sits in the frame
Draw frame f as frame f % columns of CarBig, then frame f of CarBigAnim on
top at (x + CarBigAnimX, y + CarBigAnimY).

Files named hit_*.png are hit-test shapes, not graphics: only their opaque
pixels are kept, as a mask-format array (no header), e.g. hit_window_13x16.png
-> HitWindow.
"""
import os
import re
import sys

try:
	from PIL import Image
except ImportError:
	sys.exit("png2sprites: Pillow is required (pip3 install pillow)")

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
IMG_DIR = os.path.join(ROOT, "images")
OUT = os.path.join(ROOT, "src", "Images.h")
NAME_RE = re.compile(r"^(.+)_(\d+)x(\d+)\.png$")


def pack(bits, w, h):
	"""Per 8-row page, one byte per column, least significant bit = top row."""
	out = []
	for page in range(h // 8):
		for x in range(w):
			b = 0
			for bit in range(8):
				if bits[page * 8 + bit][x]:
					b |= 1 << bit
			out.append(b)
	return out


def array(name, data, comment):
	rows = ["\t\t" + ", ".join("0x%02X" % v for v in data[i:i + 16]) for i in range(0, len(data), 16)]
	return "\t// %s\n\tconst uint8_t %s[] PROGMEM = {\n%s\n\t};\n\n" % (comment, name, ",\n".join(rows))


def convert(path, fname):
	m = NAME_RE.match(fname)
	if not m:
		print("skipping %s (name must be <name>_<W>x<H>.png)" % fname)
		return "", 0
	name = "".join(part.capitalize() for part in m.group(1).split("_"))  # car_big -> CarBig
	w, h = int(m.group(2)), int(m.group(3))
	im = Image.open(path).convert("RGBA")
	if im.width % w or im.height < h or (im.height > h and im.height % h):
		sys.exit("%s: image is %dx%d, not a grid of %dx%d frames" % (fname, im.width, im.height, w, h))
	cols = im.width // w
	frames = cols * (im.height // h)
	ph = (h + 7) // 8 * 8                      # padded height

	transparent = ph > h
	whites, solids = [], []
	for f in range(frames):
		white = [[False] * w for _ in range(ph)]
		solid = [[False] * w for _ in range(ph)]
		for y in range(h):
			for x in range(w):
				r, g, b, a = im.getpixel((f % cols * w + x, f // cols * h + y))
				if a < 128:
					transparent = True
					continue
				solid[y][x] = True
				white[y][x] = (r * 299 + g * 587 + b * 114) / 1000 >= 128
		whites.append(white)
		solids.append(solid)

	desc = "%s: %d frame(s) of %dx%d" % (fname, frames, w, ph)
	if fname.startswith("hit_"):
		msk = sum((pack(s, w, ph) for s in solids), [])
		return array(name, msk, desc + " (hit-test shape only)"), len(msk)

	# animated sheet: find what changes between rows (each frame vs the first row)
	anim = None
	if frames > cols and all(solids[f] == solids[f % cols] for f in range(frames)):
		diff = [(x, y) for f in range(cols, frames) for y in range(ph) for x in range(w)
				if whites[f][y][x] != whites[f % cols][y][x]]
		if diff:
			ax0, ax1 = min(x for x, _ in diff), max(x for x, _ in diff)
			ay0, ay1 = min(y for _, y in diff), max(y for _, y in diff)
			aw, ah = ax1 - ax0 + 1, (ay1 - ay0 + 8) // 8 * 8
			if aw * ah * frames < w * ph * (frames - cols):  # only if it saves space
				anim = (ax0, ay0, aw, ah)

	def sheet(nm, fr, crop, comment):
		x0, y0, cw, ch = crop
		img, msk = [], []
		for f in fr:
			grid = lambda g: [[g[y0 + y][x0 + x] if y0 + y < ph else False for x in range(cw)] for y in range(ch)]
			img += pack(grid(whites[f]), cw, ch)
			msk += pack(grid(solids[f]), cw, ch)
		text = array(nm, [cw, ch] + img, comment)
		size = len(img) + 2
		if transparent:
			text += array(nm + "_Mask", msk, "mask for " + nm)
			size += len(msk)
		return text, size

	if not anim:
		return sheet(name, range(frames), (0, 0, w, ph), desc)
	ax0, ay0, aw, ah = anim
	text, size = sheet(name, range(cols), (0, 0, w, ph), desc + ": the first row (frames 0..%d); the rest is %sAnim" % (cols - 1, name))
	t2, s2 = sheet(name + "Anim", range(frames), anim, "%s: the part that changes, %dx%d at (%d, %d), all %d frames" % (fname, aw, ah, ax0, ay0, frames))
	text += t2 + "\tconstexpr uint8_t %sAnimX = %d;\n\tconstexpr uint8_t %sAnimY = %d;\n\n" % (name, ax0, name, ay0)
	return text, size + s2


def main():
	files = sorted(f for f in os.listdir(IMG_DIR) if f.lower().endswith(".png"))
	out = ["// Generated by tools/png2sprites.py from images/*.png - do not edit by hand.\n"
		   "#pragma once\n\n#include <Arduino.h>\n\nnamespace Images {\n\n"]
	total = 0
	for fname in files:
		text, size = convert(os.path.join(IMG_DIR, fname), fname)
		out.append(text)
		total += size
	out.append("}  // namespace Images\n")
	with open(OUT, "w") as fh:
		fh.write("".join(out))
	print("wrote src/Images.h: %d images, %d bytes" % (len(files), total))


if __name__ == "__main__":
	main()
