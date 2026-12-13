#!/usr/bin/env python3
"""The eighteen icons of the sky of the Weather app, **ink on paper and not a black plate**.

The owner, when he saw them in the Now tab: *«Do the weather images on the left side of the temperature come out inverted in colour?
can you make the icons yourself? use fontawesome for the base of icons.»* —and he was right: what there was were the PNGs of OpenWeatherMap
—a **white** cloud with a grey shadow and alpha—, which on the paper of this page could not be seen, and the turn that was given
(0.200.37) was to paint them over a **plate of ink**: the drawing came out there, but the other way round from what the whole page does, which is
ink on paper (docs/30).

These are **clipart like the rest of the house** ([make_map_icon.py](make_map_icon.py), [iconart.py](iconart.py)): the glyphs of
**Font Awesome Free 5.15.4 (Solid)** rasterised big, composed when the service asks for a thing the family does not have —one cloud
behind another, a bolt in front of a cloud— and reduced in a single pass. **What is saved is alpha**: the drawing is ink (black)
where the glyph is and **transparent** where it is not, so the paper of the page goes through the hole and no plate is needed.

The eighteen names are the ones of the API of the service (`01d` … `50n`), which is the `icon` field of the response and the name of the file the app
looks for: there is no table in between (docs/40).

    python3 tools/make_weather_icons.py          # the eighteen in `apps/weather/res/`

Needs Pillow, like every tool of the icons here. The Font Awesome icons are CC BY 4.0 and the font SIL OFL 1.1: the attribution lives
in docs/45, with the one of the rest of the house.
"""

import argparse
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

# **Where the clipart lives**: the same paths as `tools/iconart.py` and `tools/make_map_icon.py`, because a machine that draws
# the marks of the system and one that draws these cannot look for the font in different places.
FONTS = (
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "fontawesome", "fa-solid-900.ttf"),
    "/home/sharek/mnt/node0_bak/node0/public/external/fontawesome-free-5.15.4-web/webfonts/fa-solid-900.ttf",
    "/usr/share/fonts/truetype/fontawesome/fa-solid-900.ttf",
)

# **The glyphs of Font Awesome 5**, by the names of the family and not by a number written by hand: the codes are the ones of its `icons.json`
# (5.15.4) and do not change inside the family.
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

# **The eighteen of the service, with their recipe**: a list of parts `(glyph, size, dx, dy)`, the first one behind and the last one
# in front, with the `dy` downwards. A part in front opens a **hole of paper** around it inside the ones behind, which is the
# same trick the icon of the map does between the marker and the map: two things stuck together are read if there is a hole
# entremig (docs/45, docs/92).
#
# 01 clear sky · 02 few clouds (sun or moon with cloud) · 03 scattered clouds · 04 covered sky · 09 showers · 10 rain · 11 storm ·
# 13 snow · 50 fog. The night hours are the same drawing: the service separates them because it speaks of them, not because the sky is
# different there, and what really changes is 01, 02 and 10, which carry a moon (docs/40).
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
    # **The hole that separates two parts**: two pixels of the final drawing, which is what makes a bolt readable in front of a cloud at the
    # size this page paints them (some ninety pixels) (docs/45).
    gap = int(unit * 0.022) * 2 + 1
    paper = Image.new("L", (unit, unit), 0)
    for i, (glyph, size, dx, dy) in enumerate(recipe):
        shape = a_glyph(font_path, glyph, unit, unit * size, unit * dx, unit * dy)
        if i == 0:
            # **The one behind, whole**: it has nothing to make room for.
            paper.paste(255, (0, 0), shape)
        else:
            # **The one in front opens its hole in what is already painted** and then goes in: two things stuck together are read if
            # hi ha un forat de paper entremig (docs/45, docs/92).
            paper.paste(0, (0, 0), shape.filter(ImageFilter.MaxFilter(gap)))
            paper.paste(255, (0, 0), shape)
    # **The drawing is ink and what is not drawing is a hole**: the alpha carries the coverage of the glyph, and the colour is the black of the
    # screen, so on the paper of the page the result is ink on paper and not a plate (docs/30).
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
        # **The ink of the screen** and the alpha of the drawing: a pixel the glyph does not touch does not exist for the page.
        icon.putalpha(alpha)
        out = os.path.join(args.out_dir, name + ".png")
        icon.save(out)
        print("%s: %d x %d, %d bytes" % (out, icon.width, icon.height, os.path.getsize(out)))


if __name__ == "__main__":
    main()
