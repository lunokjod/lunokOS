#!/usr/bin/env python3
"""The icon of the Contacts app: **a card with the face of a person and its three lines**.

This drawing **is not clipart** and it has to be said: the rest of the icons of this disk come from Font Awesome 5.15.4
(`tools/iconart.py`, `tools/make_map_icon.py`), and this machine does not have the font. What this file does is the
drawing of the house with its tools —the rounded corners, the tones of `make_map_icon.py` and a single step of
reduction—, and enough for the app to have a face and the disk not to be left with a hole. The day the owner gives the clipart
(`address-card` or `user`), this file is changed and the icon comes out of the glyph like the others (docs/45, docs/92).

    python3 tools/make_contacts_icon.py            # el mestre de 448 a `apps/contacts/res/icon-source.png`
    python3 tools/make_icon.py --png apps/contacts/res/icon-source.png \\
                               --out apps/contacts/res/icon.png

Needs Pillow, like every tool of the icons here.
"""

import argparse
import os

from PIL import Image, ImageDraw, ImageFilter

INK = 31
DARK = 59
MID = 87
LIGHT = 156
PAPER = 255

SIZE = 448
SUPERSAMPLE = 4


def draw(size):
    unit = size * SUPERSAMPLE
    image = Image.new("L", (unit, unit), PAPER)

    def box(x, y, w, h):
        return [int(unit * x), int(unit * y), int(unit * (x + w)), int(unit * (y + h))]

    # **The card**: the paper of the card with the outline in ink, which is what makes an icon of this disk
    # readable on the paper of the launcher (docs/92).
    card = Image.new("L", (unit, unit), PAPER)
    pen = ImageDraw.Draw(card)
    pen.rounded_rectangle(box(0.12, 0.20, 0.76, 0.60), radius=int(unit * 0.06),
                          fill=PAPER, outline=INK, width=int(unit * 0.028))
    image.paste(INK, (0, 0), card.point(lambda v: 255 if v < PAPER else 0))

    # **The face**: a round head and the shoulders, in the dark tone, which is the same drawing the card carries on top.
    person = Image.new("L", (unit, unit), 0)
    pen = ImageDraw.Draw(person)
    pen.ellipse(box(0.245, 0.275, 0.145, 0.145), fill=255)
    pen.pieslice(box(0.19, 0.42, 0.255, 0.30), start=180, end=360, fill=255)
    image.paste(DARK, (0, 0), person)

    # **The three lines of the card**: the name, the phone and the town, in two tones.
    lines = Image.new("L", (unit, unit), 0)
    pen = ImageDraw.Draw(lines)
    pen.rounded_rectangle(box(0.46, 0.30, 0.30, 0.045), radius=int(unit * 0.02), fill=255)
    pen.rounded_rectangle(box(0.46, 0.385, 0.24, 0.045), radius=int(unit * 0.02), fill=255)
    pen.rounded_rectangle(box(0.46, 0.47, 0.27, 0.045), radius=int(unit * 0.02), fill=255)
    image.paste(MID, (0, 0), lines)

    # **The outline of the card, a hair thicker at the corners** (what `make_map_icon.py` does with the map).
    return image.filter(ImageFilter.SMOOTH).resize((size, size), Image.LANCZOS)


def main():
    parser = argparse.ArgumentParser(description="The icon of the Contacts app.")
    parser.add_argument("--out", default="apps/contacts/res/icon-source.png")
    args = parser.parse_args()
    icon = draw(SIZE)
    icon.save(args.out)
    print("%s: %d x %d, %d bytes" % (args.out, icon.width, icon.height, os.path.getsize(args.out)))


if __name__ == "__main__":
    main()
