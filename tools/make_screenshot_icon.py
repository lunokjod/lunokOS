#!/usr/bin/env python3
"""The icon of the Screenshot app: **a phone with a picture on its screen**.

The app takes a picture of the screen of the phone the board drives, and the icon is what a person draws for that: the
body of a phone, its screen and inside it the two marks of a picture —a hill and a sun—. The set of tones is the one of
the other icons of this system: the outline of the black of the screen, a grey for the body and a darker one for the
details (docs/45).

    python3 tools/make_screenshot_icon.py                 # the master of 448 in `apps/screenshot/res/icon-source.png`
    python3 tools/make_icon.py --png apps/screenshot/res/icon-source.png \\
                               --out apps/screenshot/res/icon.png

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

    # **The body of the phone**, a rounded box standing on its short side.
    body_w = unit * 44 // 100
    body_h = unit * 74 // 100
    left = (unit - body_w) // 2
    top = (unit - body_h) // 2
    pen.rounded_rectangle([left, top, left + body_w, top + body_h], radius=unit * 7 // 100, fill=LIGHT, outline=INK,
                          width=edge)

    # **The screen**: the paper inside the body, with the top and the bottom of the phone left for the speaker and the
    # button.
    pad = unit * 5 // 100
    screen = [left + pad, top + unit * 8 // 100, left + body_w - pad, top + body_h - unit * 8 // 100]
    pen.rectangle(screen, fill=PAPER, outline=INK, width=edge)

    # **The picture on the screen**: a hill and a sun, which is what any person reads as «a photo».
    inner_w = screen[2] - screen[0]
    inner_h = screen[3] - screen[1]
    hill = [screen[0] + edge, screen[3] - inner_h // 2, screen[0] + inner_w // 2 + inner_w // 8,
            screen[3] - edge]
    pen.polygon([(hill[0], hill[3]), (screen[0] + inner_w * 62 // 100, hill[1] - inner_h // 8),
                 (screen[2] - edge, hill[3])], fill=MID, outline=INK)
    sun = inner_w * 13 // 100
    cx = screen[0] + inner_w * 68 // 100
    cy = screen[1] + inner_h * 24 // 100
    pen.ellipse([cx - sun, cy - sun, cx + sun, cy + sun], fill=DARK, outline=INK, width=edge)

    # **The button** under the screen and the speaker over it.
    dot = unit * 3 // 100
    bx = unit // 2
    pen.ellipse([bx - dot, screen[3] + (top + body_h - screen[3]) // 2 - dot,
                 bx + dot, screen[3] + (top + body_h - screen[3]) // 2 + dot], fill=DARK, outline=INK, width=edge)
    pen.rounded_rectangle([bx - unit * 6 // 100, top + unit * 3 // 100, bx + unit * 6 // 100,
                           top + unit * 3 // 100 + unit * 2 // 100], radius=unit // 100, fill=DARK)

    return image.resize((size, size), Image.LANCZOS)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", default="apps/screenshot/res/icon-source.png")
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
