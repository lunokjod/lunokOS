#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/make_tamagotchi_tiles.py
# =============================================================================
#  Cuts every tileset in `apps/tamagotchi/res/source/` into one TPK2 pack per
#  creature under `res/tiles/<variant>.tpk`, with RLE4 frames. The source atlas
#  is 500 x 800 per frame with shared content, sixteen grey levels and an alpha
#  channel, so each frame is cropped to the union of all frames of that atlas,
#  fitted to the display size, composited over paper and quantised to the
#  sixteen levels of the glass. The mask is a full pixel where the alpha is at
#  least half.
#
#  RLE4 is the four-bit extension of the RLE2 format of the dungeon packs: the
#  colour has the sixteen levels of the glass and transparent runs are their own
#  token.
#
#  Usage:
#     python3 tools/make_tamagotchi_tiles.py
#     python3 tools/tamagotchi_card.py      # copies the packs to the card
#     python3 tools/make_icon.py --png apps/tamagotchi/res/icon-source.png \
#                                --out apps/tamagotchi/res/icon.png
#
#  Needs Pillow.
# =============================================================================

import argparse
import json
import os
import re
import struct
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


def frame_image(atlas, frame, box):
    crop = atlas.crop((frame["x"], frame["y"], frame["x"] + frame["width"], frame["y"] + frame["height"]))
    crop = crop.crop(box)

    grey = Image.alpha_composite(Image.new("RGBA", crop.size, PAPER), crop).convert("L")
    alpha = crop.split()[3]

    grey = sixteen_levels(fit(grey, SIZE, 255))
    mask = fit(alpha, SIZE, 0).point(lambda v: 255 if v >= ALPHA_CUT else 0)
    grey = Image.composite(grey, Image.new("L", (SIZE, SIZE), 255), mask)

    return Image.merge("LA", (grey, mask))


def rle4_image(image):
    """A four-bit RLE picture: eight-byte header, then rows of levels and transparency.

    A row is 0 (all transparent), 1 (same as the previous row) or 2 followed by
    tokens until token 0. A token with a high nibble 1..15 is a run of that
    many opaque pixels and the low nibble is its level 0..15. A token with high
    nibble 0 is a transparent run of 1..14 pixels, and 0x0F followed by a byte
    is a transparent run of 1..255. Trailing transparent pixels are left out.
    """
    width, height = image.size
    grey, alpha = image.split()
    g = grey.tobytes()
    a = alpha.tobytes()
    out = bytearray(b"RLE4") + struct.pack("<HH", width, height)
    previous = None
    for y in range(height):
        base = y * width
        row = [None if a[base + x] < ALPHA_CUT else g[base + x] // 17 for x in range(width)]
        if all(value is None for value in row):
            out.append(0)
            previous = row
            continue
        if previous is not None and row == previous:
            out.append(1)
            continue
        out.append(2)
        runs = []
        last = row[0]
        length = 1
        for value in row[1:]:
            if value == last:
                length += 1
            else:
                runs.append((last, length))
                last = value
                length = 1
        runs.append((last, length))
        if runs and runs[-1][0] is None:
            runs.pop()
        for value, length in runs:
            if value is None:
                while length > 0:
                    if length >= 15:
                        take = 255 if length > 255 else length
                        out.append(0x0F)
                        out.append(take)
                        length -= take
                    else:
                        out.append(length)
                        length = 0
            else:
                while length > 0:
                    take = 15 if length > 15 else length
                    out.append((take << 4) | value)
                    length -= take
        out.append(0)
        previous = row
    return bytes(out)


def fnv1a(name):
    value = 2166136261
    for byte in name.encode("ascii"):
        value = ((value ^ byte) * 16777619) & 0xFFFFFFFF
    return value


def pack_sprites(payloads, path):
    """Write the frames as a TPK2 pack with a hash directory and RLE4 payloads."""
    names = sorted(payloads)
    if not names or len(names) > 0xFFFF:
        raise SystemExit("the pack needs one to 65535 sprites")
    buckets = 1
    while buckets < len(names) * 2:
        buckets *= 2
    encoded = []
    for name in names:
        if len(name) >= 48 or not name.isascii():
            raise SystemExit("sprite name does not fit the pack directory: %s" % name)
        encoded.append(payloads[name])
    directory_offset = 16 + buckets * 2
    data_offset = directory_offset + len(names) * 56
    entries = []
    at = data_offset
    for name, payload in zip(names, encoded):
        entries.append((name, at, len(payload)))
        at += len(payload)
    table = [0] * buckets
    for index, name in enumerate(names):
        bucket = fnv1a(name) % buckets
        while table[bucket] != 0:
            bucket = (bucket + 1) % buckets
        table[bucket] = index + 1
    out = bytearray(b"TPK2")
    out += struct.pack("<HHHHI", 1, len(names), buckets, 0, directory_offset)
    for value in table:
        out += struct.pack("<H", value)
    for name, offset, size in entries:
        out += name.encode("ascii").ljust(48, b"\0")
        out += struct.pack("<II", offset, size)
    for payload in encoded:
        out += payload
    if len(out) != at:
        raise SystemExit("pack size mismatch: %d against %d" % (len(out), at))
    with open(path, "wb") as handle:
        handle.write(out)
    return len(out)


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
    parser.add_argument("--out", default=OUT, help="folder for the creature tile packs")
    parser.add_argument("--icon", default=os.path.join(APP, "res", "icon-source.png"),
                        help="where to write the 448 x 448 icon master")
    args = parser.parse_args()

    documents = load_documents(args.source)
    os.makedirs(args.out, exist_ok=True)
    for old in sorted(os.listdir(args.out)):
        path = os.path.join(args.out, old)
        if os.path.isdir(path):
            for child in os.listdir(path):
                if child.endswith(".png"):
                    os.remove(os.path.join(path, child))
            if not os.listdir(path):
                os.rmdir(path)
        elif old.endswith(".png") or old.endswith(".tpk"):
            os.remove(path)

    icon_variant = ICON_VARIANT if any(item[0] == ICON_VARIANT for item in documents) else documents[0][0]
    total = 0
    for variant, _name, document in documents:
        atlas = Image.open(os.path.join(args.source, document["imatge"])).convert("RGBA")
        frames = document["frames"]
        box = union_box(atlas, frames)
        payloads = {}
        for frame in frames:
            payloads[frame["id"]] = rle4_image(frame_image(atlas, frame, box))
        pack_path = os.path.join(args.out, variant + ".tpk")
        packed = pack_sprites(payloads, pack_path)
        total += packed
        print("%s: %d frames, %d bytes" % (os.path.relpath(pack_path, ROOT), len(frames), packed))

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


if __name__ == "__main__":
    main()
