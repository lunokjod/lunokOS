#!/usr/bin/env python3
"""Les divuit icones del cel de l'app Weather, **tinta sobre el paper i no una placa negra**.

L'amo, quan les va veure a la pestanya Now: *«Les imatges de weather al costat esquerra de la temperatura surten invertits de color?
pots fer les icones tu? usa fonawesome per la base d'icones.»* —i tenia raó: el que hi havia eren els PNG d'OpenWeatherMap
—un núvol **blanc** amb una ombra grisa i alfa—, que sobre el paper d'aquesta pàgina no es veien, i la volta que es va donar
(0.200.37) va ser pintar-los damunt d'una **placa de tinta**: el dibuix hi sortia, però al revés del que fa tota la pàgina, que és
tinta sobre paper (docs/30).

Aquestes són **clipart com la resta de la casa** ([make_map_icon.py](make_map_icon.py), [iconart.py](iconart.py)): els glifs de
**Font Awesome Free 5.15.4 (Solid)** rasteritzats grans, compostos quan el servei demana una cosa que la família no té —un núvol
darrere un altre, un llamp davant d'un núvol— i reduïts d'una sola passada. **El que es desa és alfa**: el dibuix és tinta (negre)
on el glif hi és i **transparent** on no, o sigui que el paper de la pàgina passa pel forat i no cal cap placa.

Els divuit noms són els de l'API del servei (`01d` … `50n`), que és el camp `icon` de la resposta i el nom del fitxer que l'app
busca: no hi ha cap taula al mig (docs/40).

    python3 tools/make_weather_icons.py          # els divuit a `apps/weather/res/`

Needs Pillow, like every tool of the icons here. Les icones de Font Awesome són CC BY 4.0 i la font SIL OFL 1.1: l'atribució viu
a docs/45, amb la de la resta de la casa.
"""

import argparse
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

# **On viu el clipart**: els mateixos camins que `tools/iconart.py` i `tools/make_map_icon.py`, perquè una màquina que dibuixa
# les marques del sistema i una que dibuixa aquestes no poden buscar la font en llocs diferents.
FONTS = (
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "fontawesome", "fa-solid-900.ttf"),
    "/home/sharek/mnt/node0_bak/node0/public/external/fontawesome-free-5.15.4-web/webfonts/fa-solid-900.ttf",
    "/usr/share/fonts/truetype/fontawesome/fa-solid-900.ttf",
)

# **Els glifs de Font Awesome 5**, pels noms de la família i no per un número escrit a mà: els codis són els del seu `icons.json`
# (5.15.4) i no canvien dins de la família.
SUN = "\uf185"
MOON = "\uf186"
CLOUD = "\uf0c2"
CLOUD_SUN = "\uf6c4"
CLOUD_MOON = "\uf6c3"
CLOUD_SHOWERS = "\uf740"
CLOUD_SUN_RAIN = "\uf743"
CLOUD_MOON_RAIN = "\uf73c"
BOLT = "\uf0e7"
SNOW = "\uf2dc"
SMOG = "\uf75f"

SIZE = 96
SUPERSAMPLE = 4

# **Les divuit del servei, amb la seva recepta**: una llista de parts `(glif, mida, dx, dy)`, la primera al darrere i l'última
# al davant, amb el `dy` cap avall. Una part de davant obre un **buit de paper** al voltant seu dins de les de darrere, que és el
# mateix truc que la icona del mapa fa entre el marcador i el mapa: dues coses enganxades es llegeixen si hi ha un forat
# entremig (docs/45, docs/92).
#
# 01 cel clar · 02 poques ulls (sol o lluna amb núvol) · 03 núvols escampats · 04 cel cobert · 09 ruixats · 10 pluja · 11 tempesta ·
# 13 neu · 50 boira. Les hores de nit són el mateix dibuix: el servei les separa perquè en parla, no perquè el cel hi sigui
# diferent, i el que canvia de debò és el 01, el 02 i el 10, que porten lluna (docs/40).
ICONS = {
    "01d": [(SUN, 0.86, 0.00, 0.00)],
    "01n": [(MOON, 0.80, 0.02, 0.00)],
    "02d": [(CLOUD_SUN, 0.98, 0.00, 0.02)],
    "02n": [(CLOUD_MOON, 0.98, 0.00, 0.02)],
    "03d": [(CLOUD, 0.94, 0.00, 0.02)],
    "03n": [(CLOUD, 0.94, 0.00, 0.02)],
    "04d": [(CLOUD, 0.78, -0.08, 0.14), (CLOUD, 0.58, 0.24, -0.22)],
    "04n": [(CLOUD, 0.78, -0.08, 0.14), (CLOUD, 0.58, 0.24, -0.22)],
    "09d": [(CLOUD_SHOWERS, 0.96, 0.00, -0.02)],
    "09n": [(CLOUD_SHOWERS, 0.96, 0.00, -0.02)],
    "10d": [(CLOUD_SUN_RAIN, 0.98, 0.00, 0.00)],
    "10n": [(CLOUD_MOON_RAIN, 0.98, 0.00, 0.00)],
    "11d": [(CLOUD, 0.82, 0.00, -0.18), (BOLT, 0.46, 0.02, 0.26)],
    "11n": [(CLOUD, 0.82, 0.00, -0.18), (BOLT, 0.46, 0.02, 0.26)],
    "13d": [(SNOW, 0.84, 0.00, 0.00)],
    "13n": [(SNOW, 0.84, 0.00, 0.00)],
    "50d": [(SMOG, 0.96, 0.00, 0.00)],
    "50n": [(SMOG, 0.96, 0.00, 0.00)],
}


def the_font():
    for path in FONTS:
        if os.path.exists(path):
            return path
    sys.exit("make_weather_icons: fa-solid-900.ttf is not here: these icons are clipart and not a drawing of this file")


def a_glyph(font_path, code, unit, size, dx, dy):
    """The glyph as a mask of `unit` pixels, its middle in the middle of the box plus `dx`, `dy`."""
    font = ImageFont.truetype(font_path, int(size))
    mask = Image.new("L", (unit, unit), 0)
    pen = ImageDraw.Draw(mask)
    box = pen.textbbox((0, 0), code, font=font)
    pen.text((unit / 2 - (box[0] + box[2]) / 2 + dx, unit / 2 - (box[1] + box[3]) / 2 + dy), code, font=font, fill=255)
    return mask


def draw(recipe):
    """The recipe as an alpha mask of `SIZE` pixels: tinta on the glyph, nothing anywhere else."""
    unit = SIZE * SUPERSAMPLE
    font_path = the_font()
    # **El buit que separa dues parts**: dos píxels del dibuix final, que és el que fa llegible un llamp davant d'un núvol a la
    # mida que aquesta pàgina els pinta (uns noranta píxels) (docs/45).
    gap = int(unit * 0.022) * 2 + 1
    paper = Image.new("L", (unit, unit), 0)
    for i, (glyph, size, dx, dy) in enumerate(recipe):
        shape = a_glyph(font_path, glyph, unit, unit * size, unit * dx, unit * dy)
        if i == 0:
            # **La del darrere, sencera**: no té res a què fer lloc.
            paper.paste(255, (0, 0), shape)
        else:
            # **La de davant obre el seu buit al que ja hi ha pintat** i després s'hi posa: dues coses enganxades es llegeixen si
            # hi ha un forat de paper entremig (docs/45, docs/92).
            paper.paste(0, (0, 0), shape.filter(ImageFilter.MaxFilter(gap)))
            paper.paste(255, (0, 0), shape)
    # **El dibuix és tinta i el que no és dibuix és forat**: l'alfa el porta la cobertura del glif, i el color és el negre del
    # vidre, o sigui que sobre el paper de la pàgina el resultat és tinta sobre paper i no una placa (docs/30).
    alpha = paper.resize((SIZE, SIZE), Image.LANCZOS)
    return alpha


def main():
    parser = argparse.ArgumentParser(description="The eighteen sky icons of the Weather app, from the clipart.")
    parser.add_argument("--out-dir", default=os.path.join("apps", "weather", "res"))
    args = parser.parse_args()
    if not os.path.isdir(args.out_dir):
        sys.exit("make_weather_icons: %s is not a folder" % args.out_dir)

    for name in sorted(ICONS):
        alpha = draw(ICONS[name])
        icon = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
        # **La tinta del vidre** i l'alfa del dibuix: un píxel que el glif no toca no existeix per a la pàgina.
        icon.putalpha(alpha)
        out = os.path.join(args.out_dir, name + ".png")
        icon.save(out)
        print("%s: %d x %d, %d bytes" % (out, icon.width, icon.height, os.path.getsize(out)))


if __name__ == "__main__":
    main()
