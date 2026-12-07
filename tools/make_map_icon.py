#!/usr/bin/env python3
"""La icona de l'app Map: **un mapa i una gota de cap per avall**.

L'amo, quan la va veure: *«l'icona no està gens alineada amb la resta d'icones. No te la personlitat de les altres. Usa un mapa i una
icona de posició en forma de gota al revés.... no se com es diuen»* —un **mapa plegat** i un **marcador de posició**, que és el nom
que buscava—. La primera era un dibuix de la casa i no s'assemblava a res del disc; aquesta és **clipart**, com les cinc marques del
panell de sistema (`tools/iconart.py`) i les lletres del rellotge (`tools/make_keys.py`): el glif `map` i el glif `map-marker-alt`
de **Font Awesome Free 5.15.4**, rasteritzats grans i reduïts d'una sola passada perquè les vores portin els grisos del paper i no
una escala de píxels.

El joc de tons i el truc són els de la resta: el contorn del negre del vidre, un gris clar per al cos del mapa, un de fosc per al
marcador, i **el paper entre el marcador i el mapa**, que és el mateix que fa la icona del temps entre el sol i el núvol —una cosa
enganxada a sobre d'una altra es llegeix si hi ha un forat entremig— (docs/45, docs/92).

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

# **On viu el clipart**: els mateixos camins que `tools/iconart.py`, perquè una màquina que dibuixa les marques del sistema i una que
# dibuixa aquesta icona no poden buscar la font en llocs diferents. Si no n'hi ha cap, el fitxer s'atura en comptes de dibuixar una
# altra cosa.
FONTS = (
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "fontawesome", "fa-solid-900.ttf"),
    "/home/sharek/mnt/node0_bak/node0/public/external/fontawesome-free-5.15.4-web/webfonts/fa-solid-900.ttf",
    "/usr/share/fonts/truetype/fontawesome/fa-solid-900.ttf",
)

# **Els dos glifs**: el mapa plegat i el marcador de posició. Els codis són els de Font Awesome 5 i no canvien de família.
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

    # **El mapa**: el glif a tres quartes parts de la caixa, amb el contorn fet créixer el dibuix i no un segon dibuix més gran —el
    # que esbufa ho fa igual pertot, i escalar el glif deixava el traç més prim a les cantonades que al mig— (docs/45, docs/92).
    body = a_glyph(font_path, MAP, unit, unit * 0.72, 0, 0)
    image.paste(INK, (0, 0), body.filter(ImageFilter.MaxFilter(int(unit * 0.020) * 2 + 1)))
    image.paste(LIGHT, (0, 0), body)

    # **El marcador a sobre i amb el paper entremig**: és una gota amb un forat, i el que la separa del mapa és el mateix buit blanc que
    # la icona del temps deixa entre el sol i el núvol (docs/45).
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
