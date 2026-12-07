#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/app_splash.py
# =============================================================================
#  **The splash of an app, drawn out of its own icon**: the picture the system
#  puts on the glass, clean and in the middle, while the app is starting.
#
#  WHY IT EXISTS
#  -------------
#  The splash is a file of the app's folder that the manifest names
#  (`"splash": "res/splash.png"`), and an app that brings a hand-drawn one is an
#  app nobody can regenerate. What is nice in a listing is the icon, so the
#  splash is made of the icon and NOT of a frame with three lines of text in it.
#
#  It does NOT have to be the size of the glass, and since 0.179.39 it is
#  **the size of the drawing**: the system takes the colour of the page from
#  the border of the picture, drops the air around the drawing and centres what
#  is left (docs/40, docs/50). A card of 420 x 520 with a lot of white in it is
#  bytes to upload and pixels to decode for a page that would look the same; what
#  this writes is the drawing and `MARGIN` pixels of air.
#
#  **This is PaperOS's `tools/splashgen.py`, brought over with the reader**
#  (0.151.17): the icon and the splash of the EPUB app of the paper project are
#  the same artwork, and the recipe that composed them is this file. The only
#  change to the drawing is the foot, which is the name of the system it runs
#  on; `--foot PaperOS` gives the original back, byte for byte.
#
#  Use:
#     python3 tools/app_splash.py --icon apps/reader/res/icon.png --title EPUB \
#         --foot lunokOS --out apps/reader/res/splash.png
#     python3 tools/app_splash.py --icon apps/moonlight/res/icon-source.png --title Moonlight \
#         --subtitle "package manager" --foot lunokOS --out apps/moonlight/res/splash.png
# =============================================================================

import argparse
import io

from PIL import Image, ImageDraw, ImageFont, ImageOps

SERIF_BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf"
SERIF = "/usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf"
SANS_BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"

W, H = 420, 520          # the card, not the glass
ICON = 232               # how much room the icon gets
# **L'aire que el dibuix es queda al voltant, i prou** (1.0.14, l'amo: *«l'imatge ha de ser el mes petita possible i sense
# vores. splash ja centra la imatge i escull el color de fons automàticament. No malgastis espai en blanc de fons»*): the system
# already trims the uniform border of a picture and centres what is left (`splash::show`, 0.179.39), so a margin of twelve was
# twelve pixels of white to upload, decode and throw away in every splash of every app. **Two** is what is left: the border ring
# is still all paper —which is what `background_of` reads to paint the page— and no anti-aliased edge of a drawing is cut.
MARGIN = 2


def spaced(text, gap=" "):
    """`l o a d i n g . . .`: on e-ink a spaced line reads as a label."""
    return gap.join(list(text))


def draw_splash(icon_path, title, loading, foot, subtitle=""):
    img = Image.new("L", (W, H), 255)

    if icon_path:
        icon = Image.open(icon_path)
        # **Un mestre amb alfa es compon sobre el paper** (1.0.14): `convert("L")` d'una imatge transparent dona negre on no hi
        # ha res, o sigui que un dibuix de 448 amb el fons foradat sortia com una taca i no com la icona que la persona veu.
        if icon.mode in ("RGBA", "LA", "P"):
            icon = icon.convert("RGBA")
            paper = Image.new("RGBA", icon.size, (255, 255, 255, 255))
            icon = Image.alpha_composite(paper, icon)
        icon = icon.convert("L")

        if icon.size != (ICON, ICON):
            icon = icon.resize((ICON, ICON), Image.LANCZOS)

        img.paste(icon, ((W - ICON) // 2, 46))

        d = ImageDraw.Draw(img)
        d.line([(W - ICON) // 2 + 24, 46 + ICON + 26,
                (W + ICON) // 2 - 24, 46 + ICON + 26], fill=140, width=2)

    d = ImageDraw.Draw(img)

    big = ImageFont.truetype(SERIF_BOLD, 46)
    tw = d.textlength(title, font=big)
    d.text(((W - tw) / 2, 46 + ICON + 46), title, font=big, fill=0)

    # **El que és l'app, dit a sota del nom** (1.0.14, l'amo: *«Afegeix una splash a Moonlight, que quedi clar que es un package
    # manager»*): una línia espaiada com la del carregament i en la tinta del nom, o sigui que la pàgina diu **Moonlight** i
    # **package manager** abans que res, i el *loading…* queda a sota i més fluix.
    if subtitle:
        small = ImageFont.truetype(SANS_BOLD, 17)
        text = spaced(subtitle)
        sw = d.textlength(text, font=small)
        d.text(((W - sw) / 2, 46 + ICON + 112), text, font=small, fill=0)

    if loading:
        small = ImageFont.truetype(SANS_BOLD, 17)
        text = spaced(loading)
        lw = d.textlength(text, font=small)
        d.text(((W - lw) / 2, 46 + ICON + (156 if subtitle else 122)), text, font=small, fill=90)

    if foot:
        tiny = ImageFont.truetype(SERIF, 13)
        fw = d.textlength(foot, font=tiny)
        d.text(((W - fw) / 2, H - 40), foot, font=tiny, fill=150)

    return img


def crop_to_the_drawing(img, margin=MARGIN):
    """**La imatge és el dibuix i prou** (0.179.39): el sistema centra el que li donen i pinta la pàgina del fons de la
    imatge, o sigui que l'aire que envolta una targeta és bytes de pujar, píxels de descodificar i res de veure. Es retalla
    al que hi ha dibuixat, amb `MARGIN` píxels de marge perquè una lletra de la vora no quedi enganxada a la pàgina."""
    box = ImageOps.invert(img).getbbox()
    if box is None:
        return img
    # **El marge és el mateix als quatre costats, encara que el dibuix ompli la targeta** (1.0.14): cropping with the margin
    # added to the box cut the two pixels off a title as wide as the card, o sigui que el que es fa és retallar la tinta i
    # tornar-la a posar sobre el paper amb el marge escrit —la imatge de sortida és la tinta i el marge, i res més—.
    ink = img.crop(box)
    out = Image.new("L", (ink.width + 2 * margin, ink.height + 2 * margin), 255)
    out.paste(ink, (margin, margin))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--icon", default="", help="the PNG the icon came from")
    ap.add_argument("--title", required=True)
    ap.add_argument("--subtitle", default="", help="what the app is, under its name")
    ap.add_argument("--loading", default="loading...")
    ap.add_argument("--foot", default="PaperOS")
    ap.add_argument("--out", required=True)
    args = ap.parse_args()

    img = draw_splash(args.icon, args.title, args.loading, args.foot, args.subtitle)
    img = crop_to_the_drawing(img)

    out = io.BytesIO()
    img.save(out, format="PNG", optimize=True)
    data = out.getvalue()

    with open(args.out, "wb") as f:
        f.write(data)

    print("%s  %d x %d  %d B" % (args.out, img.width, img.height, len(data)))


if __name__ == "__main__":
    main()
