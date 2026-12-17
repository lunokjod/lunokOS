#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/make_tamagotchi_tiles.py
# =============================================================================
#  Cuts every tileset in `apps/tamagotchi/res/source/` into the PNG frames
#  the app draws, one folder per creature under `res/tiles/<variant>/`. The
#  source atlas is 500 x 800 per frame with shared content, sixteen grey levels
#  and an alpha channel, so each frame is cropped to the union of all frames of
#  that atlas, fitted to the display size, composited over paper and quantised
#  to the sixteen levels of the glass. The mask is a full pixel where the alpha
#  is at least half, which is what the system's PNG reader keeps as
#  transparency.
#
#  The frames travel as PNGs rather than an RLE2 tile pack because this art is
#  shaded: the pack has two levels and would flatten it.
#
#  Usage:
#     python3 tools/make_tamagotchi_tiles.py
#     python3 tools/make_icon.py --png apps/tamagotchi/res/icon-source.png \
#                                --out apps/tamagotchi/res/icon.png
#
#  Needs Pillow.
# =============================================================================

import argparse
import io
import json
import os
import re
import sys
import unicodedata

try:
    from PIL import Image
except ImportError:
    sys.exit("Pillow is needed:  pip install Pillow")

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = os.path.join(ROOT, "apps", "tamagotchi")
SOURCE = os.path.join(APP, "res", "source")
OUT = os.path.join(APP, "res", "tiles")

SIZE = 264          # the pet box in the view: about 28 mm on the 540 x 892 screen
ICON_SIZE = 448
ICON_VARIANT = "brotet"
ICON_FRAME = "happy"
PAPER = (255, 255, 255, 255)
ALPHA_CUT = 128     # the system keeps a mask pixel at alpha >= 136; half is the line


def slugify(name):
    """The folder name of a creature, in ASCII."""
    ascii_name = unicodedata.normalize("NFKD", name).encode("ascii", "ignore").decode("ascii")
    slug = re.sub(r"[^a-z0-9]+", "_", ascii_name.lower()).strip("_")
    return slug or "pet"


def union_box(atlas, frames):
    """The shared crop of all frames, in the coordinates of one frame."""
    left = top = 10**9
    right = bottom = -1
    frame_width = frame_height = 0
    for frame in frames:
        frame_width = frame["width"]
        frame_height = frame["height"]
        crop = atlas.crop((frame["x"], frame["y"], frame["x"] + frame["width"], frame["y"] + frame["height"]))
        visible = crop.split()[3].point(lambda v: 255 if v >= ALPHA_CUT else 0)
        box = visible.getbbox()
        if box is None:
            continue
        left = min(left, box[0])
        top = min(top, box[1])
        right = max(right, box[2])
        bottom = max(bottom, box[3])
    if right <= left or bottom <= top:
        raise SystemExit("the atlas has no visible pixels")
    pad = 8
    return (max(0, left - pad), max(0, top - pad),
            min(frame_width, right + pad), min(frame_height, bottom + pad))


def fit(image, side, paper):
    """The picture fitted inside a square of `side`, centred on the paper."""
    scale = min(side / image.width, side / image.height)
    width = max(1, int(round(image.width * scale)))
    height = max(1, int(round(image.height * scale)))
    scaled = image.resize((width, height), Image.LANCZOS)
    square = Image.new(image.mode, (side, side), paper)
    square.paste(scaled, ((side - width) // 2, (side - height) // 2))
    return square


def sixteen_levels(grey):
    """The sixteen greys of the panel, so the reader's dither leaves them as they are."""
    return grey.point(lambda v: int(round(v * 15 / 255.0)) * 17)


def frame_png(atlas, frame, box):
    crop = atlas.crop((frame["x"], frame["y"], frame["x"] + frame["width"], frame["y"] + frame["height"]))
    crop = crop.crop(box)

    grey = Image.alpha_composite(Image.new("RGBA", crop.size, PAPER), crop).convert("L")
    alpha = crop.split()[3]

    grey = sixteen_levels(fit(grey, SIZE, 255))
    mask = fit(alpha, SIZE, 0).point(lambda v: 255 if v >= ALPHA_CUT else 0)
    grey = Image.composite(grey, Image.new("L", (SIZE, SIZE), 255), mask)

    out = Image.merge("LA", (grey, mask))
    buffer = io.BytesIO()
    out.save(buffer, "PNG", optimize=True)
    return buffer.getvalue()


def icon_source(atlas, frame, box):
    crop = atlas.crop((frame["x"], frame["y"], frame["x"] + frame["width"], frame["y"] + frame["height"]))
    crop = crop.crop(box)
    grey = Image.alpha_composite(Image.new("RGBA", crop.size, PAPER), crop).convert("L")
    return fit(grey, ICON_SIZE, 255)


def load_documents(source):
    names = sorted(name for name in os.listdir(source) if name.endswith(".json"))
    if not names:
        raise SystemExit("%s has no JSON of an atlas" % source)
    documents = []
    seen = set()
    for name in names:
        document = json.load(open(os.path.join(source, name), encoding="utf-8"))
        variant = slugify(document.get("criatura") or os.path.splitext(name)[0])
        if variant in seen:
            raise SystemExit("%s has two atlases of the creature '%s'" % (source, variant))
        seen.add(variant)
        documents.append((variant, name, document))
    documents.sort(key=lambda item: item[0])
    return documents


def main():
    parser = argparse.ArgumentParser(description="The pet frames of apps/tamagotchi")
    parser.add_argument("--source", default=SOURCE, help="folder with the atlases and their JSON")
    parser.add_argument("--out", default=OUT, help="folder for the creature frame folders")
    parser.add_argument("--icon", default=os.path.join(APP, "res", "icon-source.png"),
                        help="where to write the 448 x 448 icon master")
    args = parser.parse_args()

    documents = load_documents(args.source)
    os.makedirs(args.out, exist_ok=True)
    for old in os.listdir(args.out):
        path = os.path.join(args.out, old)
        if os.path.isfile(path) and old.endswith(".png"):
            os.remove(path)

    icon_variant = ICON_VARIANT if any(item[0] == ICON_VARIANT for item in documents) else documents[0][0]
    total = 0
    for variant, name, document in documents:
        atlas = Image.open(os.path.join(args.source, document["imatge"])).convert("RGBA")
        frames = document["frames"]
        box = union_box(atlas, frames)
        folder = os.path.join(args.out, variant)
        os.makedirs(folder, exist_ok=True)
        for old in os.listdir(folder):
            if old.endswith(".png"):
                os.remove(os.path.join(folder, old))

        variant_total = 0
        for frame in frames:
            data = frame_png(atlas, frame, box)
            path = os.path.join(folder, "%s.png" % frame["id"])
            with open(path, "wb") as handle:
                handle.write(data)
            variant_total += len(data)
            print("%s: %d x %d, %d bytes" % (os.path.relpath(path, ROOT), SIZE, SIZE, len(data)))
        total += variant_total
        print("%s: %d frames, %d bytes" % (variant, len(frames), variant_total))

        if variant == icon_variant:
            chosen = next((frame for frame in frames if frame["id"] == ICON_FRAME), frames[0])
            icon_source(atlas, chosen, box).save(args.icon, "PNG", optimize=True)
            print("%s: %d x %d, %d bytes" % (os.path.relpath(args.icon, ROOT), ICON_SIZE, ICON_SIZE,
                                             os.path.getsize(args.icon)))

    for old in sorted(os.listdir(args.out)):
        path = os.path.join(args.out, old)
        if os.path.isdir(path) and not os.listdir(path):
            os.rmdir(path)
    print("%d tilesets in %s, %d bytes" % (len(documents), os.path.relpath(args.out, ROOT), total))


main()
