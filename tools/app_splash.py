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
# **The air that the drawing keeps around it, and that is it** (1.0.14, the owner: *«the image has to be as small as possible and without
# edges. splash already centres the image and chooses the background colour automatically. Do not waste space on background white»*): the system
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
        # **A master with alpha is composed over the paper** (1.0.14): `convert("L")` of a transparent image gives black where there
        # is nothing, so a drawing of 448 with the background punched out came out as a blot and not as the icon the person sees.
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

    # **What the app is, said under the name** (1.0.14, the owner: *«Add a splash to Moonlight, so that it is clear that it is a package
    # manager»*): a line spaced like the one of the loading and in the ink of the name, so the page says **Moonlight** and
    # **package manager** before anything else, and the *loading…* stays below and fainter.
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
    """**The image is the drawing and that is it** (0.179.39): the system centres what it is given and paints the page of the background of the
    image, so the air that surrounds a card is bytes to upload, pixels to decode and nothing to see. It is cropped
    to what is drawn, with `MARGIN` pixels of margin so that a letter at the edge does not stay stuck to the page."""
    box = ImageOps.invert(img).getbbox()
    if box is None:
        return img
    # **The margin is the same on the four sides, even if the drawing fills the card** (1.0.14): cropping with the margin
    # added to the box cut the two pixels off a title as wide as the card, so what is done is to crop the ink and
    # put it back on the paper with the margin written —the output image is the ink and the margin, and nothing else—.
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
