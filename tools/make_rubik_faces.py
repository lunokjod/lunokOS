#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/make_rubik_faces.py
# =============================================================================
#  The six colours of apps/rubik: on this glass there is no colour, so the
#  colours are six marks — solid square, hollow square, solid disc, ring, plus
#  and diamond. Every mark keeps its shape under a quarter turn, which is what
#  a sticker of a Rubik cube does when a layer turns.
#
#  Each mark is a 9 x 9 bitmap scaled to 54 px and centred in a 64 x 64
#  texture. The PNG beside the ICS1 file is the master a person edits.
#
#  Usage:
#     tools/make_rubik_faces.py
#     tools/make_rubik_faces.py --out /tmp/rubik
#
#  Needs Pillow.
# =============================================================================

import argparse
import os

try:
    from PIL import Image
except ImportError:
    raise SystemExit("Pillow is needed:  pip install Pillow")

SIZE = 64
GRID = 9
SCALE = 6

MARKS = {
    "u": [
        ".........",
        ".#######.",
        ".#######.",
        ".#######.",
        ".#######.",
        ".#######.",
        ".#######.",
        ".#######.",
        ".........",
    ],
    "d": [
        ".........",
        ".#######.",
        ".#.....#.",
        ".#.....#.",
        ".#.....#.",
        ".#.....#.",
        ".#.....#.",
        ".#######.",
        ".........",
    ],
    "l": [
        ".........",
        "..#####..",
        ".#######.",
        ".#######.",
        ".#######.",
        ".#######.",
        ".#######.",
        "..#####..",
        ".........",
    ],
    "r": [
        ".........",
        "..#####..",
        ".#######.",
        ".##...##.",
        ".##...##.",
        ".##...##.",
        ".#######.",
        "..#####..",
        ".........",
    ],
    "f": [
        ".........",
        "....#....",
        "....#....",
        "..#####..",
        "..#####..",
        "..#####..",
        "....#....",
        "....#....",
        ".........",
    ],
    "b": [
        ".........",
        "....#....",
        "...###...",
        "..#####..",
        ".#######.",
        "..#####..",
        "...###...",
        "....#....",
        ".........",
    ],
}


def levels(mark):
    """The texture's rows, 15 for paper and 0 for ink."""
    rows = [[15] * SIZE for _ in range(SIZE)]
    offset = (SIZE - GRID * SCALE) // 2
    for gy, row in enumerate(mark):
        for gx, cell in enumerate(row):
            if cell != "#":
                continue
            for y in range(offset + gy * SCALE, offset + (gy + 1) * SCALE):
                for x in range(offset + gx * SCALE, offset + (gx + 1) * SCALE):
                    rows[y][x] = 0
    return rows


def write_png(rows, path):
    image = Image.new("L", (SIZE, SIZE))
    pixels = image.load()
    for y in range(SIZE):
        for x in range(SIZE):
            pixels[x, y] = rows[y][x] * 17
    image.save(path)


def write_ics(rows, path):
    """ICS1: 'ICS1', width and height as little-endian words, two pixels a byte."""
    with open(path, "wb") as handle:
        handle.write(b"ICS1")
        handle.write(bytes([SIZE & 0xFF, SIZE >> 8, SIZE & 0xFF, SIZE >> 8]))
        for row in rows:
            line = bytearray()
            for x in range(0, SIZE, 2):
                line.append((row[x] << 4) | row[x + 1])
            handle.write(line)


def main():
    parser = argparse.ArgumentParser(description="The six marks of the Rubik app")
    parser.add_argument("--out", default="apps/rubik/res", help="where the textures are written")
    args = parser.parse_args()

    os.makedirs(args.out, exist_ok=True)
    for name, mark in MARKS.items():
        rows = levels(mark)
        write_png(rows, os.path.join(args.out, name + ".png"))
        write_ics(rows, os.path.join(args.out, name + ".ics"))
        print("wrote %s.ics and %s.png" % (name, name))


if __name__ == "__main__":
    main()
