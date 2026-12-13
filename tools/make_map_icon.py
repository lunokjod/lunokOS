#!/usr/bin/env python3
"""The icon of the Map app: **a map and an upside-down drop**.

The owner, when he saw it: *«the icon is not at all aligned with the rest of the icons. It does not have the personality of the others. Use a map and a
position icon in the shape of an upside-down drop.... I do not know what they are called»* —a **folded map** and a **position marker**, which is the name
he was looking for—. The first one was a drawing of the house and looked like nothing on the disk; this one is **clipart**, like the five marks of the
panel of the system (`tools/iconart.py`) and the letters of the clock (`tools/make_keys.py`): the glyph `map` and the glyph `map-marker-alt`
of **Font Awesome Free 5.15.4**, rasterised big and reduced in a single pass so that the edges carry the greys of the paper and not
a stair of pixels.

The set of tones and the trick are the ones of the rest: the outline of the black of the screen, a light grey for the body of the map, a dark one for the
marker, and **the paper between the marker and the map**, which is the same as the icon of the weather does between the sun and the cloud —one thing
stuck on top of another is read if there is a hole in between— (docs/45, docs/92).

    python3 tools/make_map_icon.py            # el mestre de 448 a `apps/map/res/icon-source.png`
    python3 tools/make_icon.py --png apps/map/res/icon-source.png \\
                               --out apps/map/res/icon.png

Needs Pillow, like every tool of the icons here.
"""

import argparse
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

INK = 31
DARK = 59
MID = 87
LIGHT = 156
PAPER = 255

# **Where the clipart lives**: the same paths as `tools/iconart.py`, because a machine that draws the marks of the system and one that
# draws this icon cannot look for the font in different places. If there is none, the file stops instead of drawing a
# altra cosa.
FONTS = (
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "fontawesome", "fa-solid-900.ttf"),
    "/home/sharek/mnt/node0_bak/node0/public/external/fontawesome-free-5.15.4-web/webfonts/fa-solid-900.ttf",
    "/usr/share/fonts/truetype/fontawesome/fa-solid-900.ttf",
)

# **The two glyphs**: the folded map and the position marker. The codes are the ones of Font Awesome 5 and do not change family.
MAP = "\uf279"
MARKER = "\uf3c5"

SUPERSAMPLE = 4
SIZE = 448


def the_font():
    for path in FONTS:
        if os.path.exists(path):
            return path
    sys.exit("make_map_icon: fa-solid-900.ttf is not here: the map icon is clipart and not a drawing of this file")


def a_glyph(font_path, code, unit, size, dx, dy):
    """The glyph as a mask of `unit` pixels, its middle in the middle of the box plus `dx`, `dy`."""
    font = ImageFont.truetype(font_path, int(size))
    mask = Image.new("L", (unit, unit), 0)
    pen = ImageDraw.Draw(mask)
    box = pen.textbbox((0, 0), code, font=font)
    pen.text((unit / 2 - (box[0] + box[2]) / 2 + dx, unit / 2 - (box[1] + box[3]) / 2 + dy), code, font=font, fill=255)
    return mask


def paint(mask, level, unit):
    layer = Image.new("L", (unit, unit), PAPER)
    layer.paste(level, (0, 0), mask)
    return layer


def draw(size):
    unit = size * SUPERSAMPLE
    image = Image.new("L", (unit, unit), PAPER)
    font_path = the_font()

    # **The map**: the glyph at three quarters of the box, with the outline grown out of the drawing and not a second bigger drawing —the
    # one that puffs does it the same everywhere, and scaling the glyph left the stroke thinner at the corners than in the middle— (docs/45, docs/92).
    body = a_glyph(font_path, MAP, unit, unit * 0.72, 0, 0)
    image.paste(INK, (0, 0), body.filter(ImageFilter.MaxFilter(int(unit * 0.020) * 2 + 1)))
    image.paste(LIGHT, (0, 0), body)

    # **The marker on top and with the paper in between**: it is a drop with a hole, and what separates it from the map is the same white gap that
    # the icon of the weather leaves between the sun and the cloud (docs/45).
    pin = a_glyph(font_path, MARKER, unit, unit * 0.44, unit * 0.10, unit * -0.076)
    image.paste(PAPER, (0, 0), pin.filter(ImageFilter.MaxFilter(int(unit * 0.017) * 2 + 1)))
    image.paste(DARK, (0, 0), pin)

    return image.resize((size, size), Image.LANCZOS)


def main():
    parser = argparse.ArgumentParser(description="The icon of the Map app, from the clipart.")
    parser.add_argument("--out", default="apps/map/res/icon-source.png")
    args = parser.parse_args()
    icon = draw(SIZE)
    icon.save(args.out)
    print("%s: %d x %d, %d bytes" % (args.out, icon.width, icon.height, os.path.getsize(args.out)))


if __name__ == "__main__":
    main()
