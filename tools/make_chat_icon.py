#!/usr/bin/env python3
"""The icon of the Chat app: **a bubble of speech with three dots**.

A conversation is a bubble, and the three dots inside it are the model writing. The set of tones is the one of the other
icons of this system: the outline of the black of the screen, a grey for the body and a darker one for the marks
(docs/45).

    python3 tools/make_chat_icon.py                     # el mestre de 448 a `apps/chat/res/icon-source.png`
    python3 tools/make_icon.py --png apps/chat/res/icon-source.png \\
                               --out apps/chat/res/icon.png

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

    # **The body of the bubble**: a rounded box and its tail at the bottom left, which is what makes a box a speech.
    left = unit * 16 // 100
    right = unit * 84 // 100
    top = unit * 20 // 100
    bottom = unit * 68 // 100
    pen.rounded_rectangle([left, top, right, bottom], radius=unit * 12 // 100, fill=LIGHT, outline=INK, width=edge)
    # **The tail**: its mouth is inside the box —two edges above the line of the bottom— so the fill covers the outline
    # there and the two sides are drawn from the line down to the tip, which is what joins them (docs/45).
    mouth_l = left + unit * 13 // 100
    mouth_r = left + unit * 31 // 100
    tip = (left + unit * 9 // 100, unit * 86 // 100)
    pen.polygon([(mouth_l, bottom - 2 * edge), tip, (mouth_r, bottom - 2 * edge)], fill=LIGHT)
    pen.line([(mouth_l, bottom - edge), tip], fill=INK, width=edge)
    pen.line([tip, (mouth_r, bottom - edge)], fill=INK, width=edge)

    # **The light of the bubble**, on the top left and narrow: what makes it read as round.
    pen.arc([left + unit * 5 // 100, top + unit * 5 // 100, left + unit * 34 // 100, top + unit * 30 // 100],
            start=185, end=265, fill=MID, width=max(1, unit // 90))

    # **The three dots of the model writing**, in a row in the middle of the bubble.
    dot = unit * 5 // 100
    cy = (top + bottom) // 2
    for at in (-1, 0, 1):
        cx = unit // 2 + at * unit * 16 // 100
        pen.ellipse([cx - dot, cy - dot, cx + dot, cy + dot], fill=DARK, outline=INK, width=edge)

    return image.resize((size, size), Image.LANCZOS)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", default="apps/chat/res/icon-source.png")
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
