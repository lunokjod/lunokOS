#!/usr/bin/env python3
"""The icon of the «Splash» app, which is the one of the images the system paints.

**Why a new one is made** (0.192.27, the owner: *«Use the icon of the Splash app in this new app and make a new one for the app
Splash (remember that it is to see the images of the system events) so as not to confuse the user»*): the frame with the
mountains and the sun is the drawing the image viewer has always had —`tools/icons/ImageViewer.png` carries it and it is the one now
had by the `images` app—, and what the Splash app shows are not photos of anybody but **the images the system paints** in its
moments: the start, the current switched off, the restart, the cable, the sleep, the battery that has run out and the error.

**The drawing**: the same frame of the viewer —the ink outline, the paper inside and the grey foot— and, in the middle, the power symbol
(the circle with a gap at the top and the handle) instead of the mountains. It is the same set of five tones as the rest of
`tools/icons/` and it is recognised beside the viewer without being mistaken for it: one is a photo, the other is the screen of the system.

    python3 tools/make_splash_icon.py

Writes `tools/icons/Splash.png`, and from there `tools/make_icon.py` makes the icon of the app.
"""
import argparse
import os

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "icons", "Splash.png")

# **The five tones of the house**, the same ones as `tools/icons/ImageViewer.png`: paper, body, shadow, detail and ink (docs/45).
PAPER = 255
BODY = 221
SHADOW = 187
DETAIL = 170
INK = 68

SIZE = 448
SUPERSAMPLE = 4

# **The frame, measured on the master of the viewer** and not invented: the box is 344 x 280 at 52,84 of the drawing of 448, the outline is
# sixteen pixels and the corners forty-four. The power symbol is the one of the system (`draw_icon`, the mark `poweroff`): a
# ring with a gap at the top and a handle that goes into it, and on the icon it is a hundred and forty pixels in diameter.
FRAME = (52, 84, 396, 364)
STROKE = 16
CORNER = 44
GLYPH = 140
GLYPH_STROKE = 22


def ring(pen, cx, cy, radius, thickness, top_gap_deg, colour):
    """Un anell amb una escletxa a dalt, dibuixat com un pastís i no com dues corbes."""
    box = [cx - radius, cy - radius, cx + radius, cy + radius]
    start = -90 + top_gap_deg / 2
    pen.arc(box, start=start, end=start + 360 - top_gap_deg, fill=colour, width=thickness)


def draw(size):
    image = Image.new("L", (size * SUPERSAMPLE, size * SUPERSAMPLE), PAPER)
    pen = ImageDraw.Draw(image)
    unit = size * SUPERSAMPLE

    def at(value):
        return value * unit // SIZE

    left, top, right, bottom = (at(value) for value in FRAME)
    stroke = at(STROKE)
    corner = at(CORNER)

    # **The frame**: the ink outside, the body and the paper inside, and a shadow of two pixels at the bottom which is what makes the
    # frame read as something that has thickness and not as an empty rectangle (the same trick of the viewer).
    pen.rounded_rectangle([left, top, right, bottom], radius=corner, fill=INK)
    pen.rounded_rectangle([left + stroke, top + stroke, right - stroke, bottom - stroke - at(6)],
                          radius=corner - stroke, fill=BODY)
    inner = stroke + at(18)
    pen.rounded_rectangle([left + inner, top + inner, right - inner, bottom - inner - at(6)],
                          radius=max(1, corner - inner), fill=PAPER)

    # **The power symbol in the middle of the paper**: the circle with the gap at the top, the handle that goes into it and nothing else. What
    # the app shows are the moments in which the system switches the board on, off or restarts it.
    cx = (left + right) // 2
    cy = (top + bottom) // 2 - at(6)
    radius = at(GLYPH) // 2
    ring(pen, cx, cy + radius // 5, radius, at(GLYPH_STROKE), 62, INK)
    pen.rounded_rectangle([cx - at(GLYPH_STROKE) // 2, cy - radius, cx + at(GLYPH_STROKE) // 2, cy + radius // 5],
                          radius=at(GLYPH_STROKE) // 2, fill=INK)

    # **And the foot of the frame in detail**, which is the line under the viewer: it says that the frame has a background.
    pen.rounded_rectangle([left + stroke, bottom - stroke - at(34), right - stroke, bottom - stroke - at(10)],
                          radius=at(8), fill=DETAIL)

    return image.resize((size, size), Image.LANCZOS)


def main(argv):
    parser = argparse.ArgumentParser(description="La icona de l'app Splash.")
    parser.add_argument("--out", default=OUT, help="where the 448 drawing goes")
    parser.add_argument("--preview", action="store_true", help="also write a copy at icon size")
    args = parser.parse_args(argv[1:])

    image = draw(SIZE)
    image.save(args.out)
    print(args.out)
    if args.preview:
        small = image.resize((94, 94), Image.LANCZOS)
        small.save("/tmp/splash-icon-94.png")
        print("/tmp/splash-icon-94.png")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(__import__("sys").argv))
