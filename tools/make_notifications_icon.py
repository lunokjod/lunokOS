#!/usr/bin/env python3
"""The icon of the Notifications app: **a bell with its clapper**.

The page lists the notifications the phone has and the icon is the one every phone of the world uses for them: a bell
with a clapper and its small crown. The set of tones is the one of the other icons of this system: the outline of the
black of the screen, two greys for the body and its light, and a darker tone for the details (docs/45).

    python3 tools/make_notifications_icon.py            # el mestre de 448 a `apps/notifications/res/icon-source.png`
    python3 tools/make_icon.py --png apps/notifications/res/icon-source.png \\
                               --out apps/notifications/res/icon.png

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

    # **The crown**: a small ring on the top of the bell, where the handle of a bell is.
    crown = unit * 5 // 100
    cx = unit // 2
    top = unit * 18 // 100
    pen.ellipse([cx - crown, top - crown, cx + crown, top + crown], fill=DARK, outline=INK, width=edge)

    # **The body**: the dome of the bell, drawn from a rounded box whose upper half is the arch and whose lower half is
    # straight down to the rim.
    body_w = unit * 56 // 100
    body_top = top + crown // 2
    rim_y = unit * 74 // 100
    left = cx - body_w // 2
    right = cx + body_w // 2
    pen.rounded_rectangle([left, body_top, right, rim_y], radius=body_w // 2, fill=LIGHT, outline=INK, width=edge)
    # **And the lower part squared**: a box over the bottom of the dome takes the round corners away and leaves the walls
    # of the bell straight, which is what a bell is (docs/45).
    pen.rectangle([left, body_top + body_w // 2, right, rim_y], fill=LIGHT)
    pen.line([left + edge // 2, body_top + body_w // 2, left + edge // 2, rim_y], fill=INK, width=edge)
    pen.line([right - edge // 2, body_top + body_w // 2, right - edge // 2, rim_y], fill=INK, width=edge)
    # **The light of the dome**, on the left and narrow, which is what makes it read as something round.
    pen.arc([left + unit * 6 // 100, body_top + unit * 5 // 100, left + body_w // 2, body_top + body_w // 2],
            start=110, end=185, fill=MID, width=max(1, unit // 90))

    # **The rim**: a bar wider than the body, and the clapper under it.
    rim_h = unit * 9 // 100
    pen.rounded_rectangle([left - unit * 5 // 100, rim_y - rim_h // 2, right + unit * 5 // 100, rim_y + rim_h // 2],
                          radius=rim_h // 2, fill=MID, outline=INK, width=edge)
    clapper = unit * 7 // 100
    cy = rim_y + rim_h // 2 + clapper * 3 // 4
    pen.ellipse([cx - clapper, cy - clapper, cx + clapper, cy + clapper], fill=DARK, outline=INK, width=edge)

    return image.resize((size, size), Image.LANCZOS)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", default="apps/notifications/res/icon-source.png")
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
