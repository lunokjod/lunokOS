#!/usr/bin/env python3
"""La icona de l'app Contacts: **una fitxa amb la cara d'una persona i les seves tres línies**.

Aquest dibuix **no és clipart** i s'ha de dir: la resta d'icones d'aquest disc surten de Font Awesome 5.15.4
(`tools/iconart.py`, `tools/make_map_icon.py`), i aquesta màquina no té la font. El que fa aquest fitxer és el
dibuix de la casa amb les seves eines —les cantonades rodones, els tons de `make_map_icon.py` i un sol pas de
reducció—, i prou perquè l'app tingui cara i el disc no quedi amb un forat. El dia que l'amo doni el clipart
(`address-card` o `user`), aquest fitxer es canvia i la icona surt del glif com les altres (docs/45, docs/92).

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

    # **La fitxa**: el paper de la targeta amb el contorn de la tinta, que és el que fa que una icona d'aquest disc
    # es llegeixi sobre el paper del llançador (docs/92).
    card = Image.new("L", (unit, unit), PAPER)
    pen = ImageDraw.Draw(card)
    pen.rounded_rectangle(box(0.12, 0.20, 0.76, 0.60), radius=int(unit * 0.06),
                          fill=PAPER, outline=INK, width=int(unit * 0.028))
    image.paste(INK, (0, 0), card.point(lambda v: 255 if v < PAPER else 0))

    # **La cara**: un cap rodó i les espatlles, en el to fosc, que és el mateix dibuix que la fitxa porta a sobre.
    person = Image.new("L", (unit, unit), 0)
    pen = ImageDraw.Draw(person)
    pen.ellipse(box(0.245, 0.275, 0.145, 0.145), fill=255)
    pen.pieslice(box(0.19, 0.42, 0.255, 0.30), start=180, end=360, fill=255)
    image.paste(DARK, (0, 0), person)

    # **Les tres línies de la fitxa**: el nom, el telèfon i el poble, en dos tons.
    lines = Image.new("L", (unit, unit), 0)
    pen = ImageDraw.Draw(lines)
    pen.rounded_rectangle(box(0.46, 0.30, 0.30, 0.045), radius=int(unit * 0.02), fill=255)
    pen.rounded_rectangle(box(0.46, 0.385, 0.24, 0.045), radius=int(unit * 0.02), fill=255)
    pen.rounded_rectangle(box(0.46, 0.47, 0.27, 0.045), radius=int(unit * 0.02), fill=255)
    image.paste(MID, (0, 0), lines)

    # **El contorn de la targeta, un pèl més gruixut a les cantonades** (el que fa `make_map_icon.py` amb el mapa).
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
