#!/usr/bin/env python3
"""The icon of the Phone UI app: **a phone with the rows of the structure of its screen**.

The app reads the tree of the app the phone has in front and presses the control a person names, so the icon is what a
person draws for that: the body of a phone, its screen and inside it a list of three rows —one of them indented, which is
a child of the one before—, and the mark of a press on the last one. The set of tones is the one of the other icons of
this system (docs/45).

    python3 tools/make_phoneui_icon.py                    # the master of 448 in `apps/phoneui/res/icon-source.png`
    python3 tools/make_icon.py --png apps/phoneui/res/icon-source.png \\
                               --out apps/phoneui/res/icon.png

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

    # **The body of the phone**, the same box of the icon of the Screenshot app so the two are one set.
    body_w = unit * 44 // 100
    body_h = unit * 74 // 100
    left = (unit - body_w) // 2
    top = (unit - body_h) // 2
    pen.rounded_rectangle([left, top, left + body_w, top + body_h], radius=unit * 7 // 100, fill=LIGHT, outline=INK,
                          width=edge)

    pad = unit * 5 // 100
    screen = [left + pad, top + unit * 8 // 100, left + body_w - pad, top + body_h - unit * 8 // 100]
    pen.rectangle(screen, fill=PAPER, outline=INK, width=edge)

    # **The rows of the tree**: three bars inside the screen, the second one indented —a child of the first— and the
    # third one with the box of a control that can be pressed.
    inner_w = screen[2] - screen[0]
    inner_h = screen[3] - screen[1]
    bar_h = inner_h * 14 // 100
    x0 = screen[0] + inner_w * 8 // 100
    rows = [(0, MID), (12, MID), (0, DARK)]
    for index, (indent, tone) in enumerate(rows):
        y = screen[1] + inner_h * (14 + index * 27) // 100
        x = x0 + inner_w * indent // 100
        pen.rectangle([x, y, screen[2] - inner_w * 8 // 100, y + bar_h], fill=tone, outline=INK, width=edge)

    # **The mark of the press**: a small target over the last row, which is the control that is told to click.
    y = screen[1] + inner_h * (14 + 2 * 27) // 100 + bar_h // 2
    cx = screen[0] + inner_w * 24 // 100
    dot = inner_h * 9 // 100
    pen.ellipse([cx - dot, y - dot, cx + dot, y + dot], fill=PAPER, outline=INK, width=edge)
    pen.ellipse([cx - dot // 2, y - dot // 2, cx + dot // 2, y + dot // 2], fill=DARK)

    # **The button** under the screen and the speaker over it, as in the icon of the Screenshot app.
    dot = unit * 3 // 100
    bx = unit // 2
    pen.ellipse([bx - dot, screen[3] + (top + body_h - screen[3]) // 2 - dot,
                 bx + dot, screen[3] + (top + body_h - screen[3]) // 2 + dot], fill=DARK, outline=INK, width=edge)
    pen.rounded_rectangle([bx - unit * 6 // 100, top + unit * 3 // 100, bx + unit * 6 // 100,
                           top + unit * 3 // 100 + unit * 2 // 100], radius=unit // 100, fill=DARK)

    return image.resize((size, size), Image.LANCZOS)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", default="apps/phoneui/res/icon-source.png")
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
