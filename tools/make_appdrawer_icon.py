#!/usr/bin/env python3
"""The icon of the App Drawer app: **a grid of four apps**.

The drawer lists the apps of the phone in a grid and the icon says the same as the page: cells, each one with its app, one
of them darker as if it were the one under the finger. The set of tones is the one of the other icons of this system: the
outline of the black of the screen, two greys for the body and its light, and a darker tone for the details (docs/45).

    python3 tools/make_appdrawer_icon.py            # el mestre de 448 a `apps/appdrawer/res/icon-source.png`
    python3 tools/make_icon.py --png apps/appdrawer/res/icon-source.png \\
                               --out apps/appdrawer/res/icon.png

Needs Pillow, like every tool of the icons here.
"""

import argparse

from PIL import Image, ImageDraw

INK = 31
DARK = 59
MID = 87
LIGHT = 156
PAPER = 255

SUPERSAMPLE = 4


def draw(size):
    unit = size * SUPERSAMPLE
    image = Image.new("L", (unit, unit), PAPER)
    pen = ImageDraw.Draw(image)
    edge = max(1, unit // 150)

    # **The four cells**: the drawer of a phone, two columns and two rows, with the air of the grid of the page between
    # them. The third one is darker —the one that a finger has pressed— and the rest carry a light body.
    side = unit * 30 // 100
    gap = unit * 8 // 100
    total = 2 * side + gap
    left = (unit - total) // 2
    top = left
    fills = [LIGHT, LIGHT, MID, LIGHT]
    for row in range(2):
        for col in range(2):
            x = left + col * (side + gap)
            y = top + row * (side + gap)
            fill = fills[row * 2 + col]
            pen.rounded_rectangle([x, y, x + side, y + side], radius=unit * 6 // 100, fill=fill, outline=INK, width=edge)
            # **And the app of the cell**: its mark above and the bar of its name below, which is what a cell of a drawer
            # carries and what makes the box an app and not an empty square (docs/45).
            inside = side * 42 // 100
            cx = x + side // 2
            cy = y + side * 40 // 100
            pen.rounded_rectangle([cx - inside // 2, cy - inside // 2, cx + inside // 2, cy + inside // 2],
                                  radius=inside // 5, fill=DARK if fill != MID else INK)
            pen.ellipse([cx - inside // 5, cy - inside // 5, cx, cy], fill=LIGHT)
            bar_w = side * 52 // 100
            bar_h = unit * 3 // 100
            by = y + side * 78 // 100
            pen.rounded_rectangle([cx - bar_w // 2, by - bar_h // 2, cx + bar_w // 2, by + bar_h // 2], radius=bar_h // 2,
                                  fill=DARK if fill != MID else INK)

    return image.resize((size, size), Image.LANCZOS)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", default="apps/appdrawer/res/icon-source.png")
    parser.add_argument("--size", type=int, default=448)
    parser.add_argument("--preview", action="store_true")
    args = parser.parse_args()

    image = draw(args.size)
    if args.preview:
        image.show()
        return
    image.save(args.out)
    print("written " + args.out)


if __name__ == "__main__":
    main()
