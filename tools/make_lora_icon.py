#!/usr/bin/env python3
"""The icon of the LoRa app: an antenna that listens.

The owner asked for a **monitor and sniffer of LoRa** (*«Make a Monitor/Sniffer LORA app. It has to look for signals»*) and the icon has to
say the same as the page: an antenna and the waves that arrive, and **no arrow pointing out** —this radio does not talk (docs/30,
docs/50). The set of tones is the one of the other icons of this system: the outline of the black of the screen, two greys for the body and
its light, and a darker tone for the details (docs/45, docs/92).

    python3 tools/make_lora_icon.py            # el mestre de 448 a `apps/lora/res/icon-source.png`
    python3 tools/make_icon.py --png apps/lora/res/icon-source.png \\
                               --out apps/lora/res/icon.png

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

    # **The mast**: a column that reaches neither the top nor the very bottom, with the right half darker, which is what makes
    # es llegeixi com un tub i no com una barra.
    mast_w = unit * 11 // 100
    cx = unit * 38 // 100
    top = unit * 14 // 100
    bottom = unit * 84 // 100
    pen.rounded_rectangle([cx - mast_w // 2, top, cx + mast_w // 2, bottom], radius=mast_w // 2, fill=LIGHT, outline=INK,
                          width=edge)
    pen.rectangle([cx + mast_w // 10, top + mast_w // 2, cx + mast_w // 2 - edge, bottom - mast_w // 2], fill=MID)

    # **The base**: a wide plinth that plants it on the ground, with a light line on top.
    base_w = unit * 30 // 100
    base_h = unit * 7 // 100
    pen.rounded_rectangle([cx - base_w // 2, bottom - base_h // 2, cx + base_w // 2, bottom + base_h // 2], radius=base_h // 2,
                          fill=MID, outline=INK, width=edge)
    pen.line([cx - base_w // 2 + edge * 2, bottom - base_h // 6, cx + base_w // 2 - edge * 2, bottom - base_h // 6], fill=LIGHT,
             width=max(1, unit // 320))

    # **The tip**, which is the detail that says «an antenna»: a small disc at the very top with a light.
    tip = mast_w // 2 + unit * 1 // 100
    pen.ellipse([cx - tip, top - tip, cx + tip, top + tip], fill=DARK, outline=INK, width=edge)
    pen.ellipse([cx - tip // 3, top - tip // 2, cx + tip // 6, top + tip // 6], fill=LIGHT)

    # **The waves that arrive**: three concentric arcs on the right, each one with its outline, and the closest one with a second arc of
    # light inside. The arcs do not close the circle —it would be a sports drawing and not a radio— and they begin and end where an antenna
    # draws its field (docs/45).
    for i, radius in enumerate((unit * 17 // 100, unit * 27 // 100, unit * 37 // 100)):
        box = [cx - radius, top - radius + unit * 2 // 100, cx + radius, top - radius + unit * 2 // 100 + 2 * radius]
        pen.arc(box, -55, 55, fill=INK, width=max(edge, unit // 90))
        if i == 0:
            inner = radius - unit * 2 // 100
            pen.arc([cx - inner, top - inner + unit * 2 // 100, cx + inner, top - inner + unit * 2 // 100 + 2 * inner], -50, 50,
                    fill=LIGHT, width=max(1, unit // 220))

    # **A second source of signal on the left**: two short arcs, which is what keeps the drawing from falling to one side.
    for radius in (unit * 15 // 100, unit * 24 // 100):
        box = [cx - radius, top - radius + unit * 2 // 100, cx + radius, top - radius + unit * 2 // 100 + 2 * radius]
        pen.arc(box, 145, 215, fill=MID, width=max(1, unit // 130))

    # **And the drawing is cropped to its ink and centred**: the same air on each side as the other icons of this house,
    # or the antenna would fall in a corner of the cell (docs/45, docs/92).
    box = Image.eval(image, lambda v: 255 - v).getbbox()
    if box is not None:
        art = image.crop(box)
        room = size * 88 // 100
        scale = room / max(art.size[0], art.size[1], 1)
        art = art.resize((max(1, int(art.size[0] * scale)), max(1, int(art.size[1] * scale))), Image.LANCZOS)
        out = Image.new("L", (size, size), PAPER)
        out.paste(art, ((size - art.size[0]) // 2, (size - art.size[1]) // 2))
        return out
    return image.resize((size, size), Image.LANCZOS)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--size", type=int, default=448, help="el costat del mestre, en píxels")
    ap.add_argument("--out", default="apps/lora/res/icon-source.png")
    args = ap.parse_args()
    draw(args.size).save(args.out)
    print("%s: %d x %d" % (args.out, args.size, args.size))


if __name__ == "__main__":
    main()
