#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/make_dungeon_o_clock_tiles.py
# =============================================================================
#  Builds the 2-bit RLE packs of Dungeon o'Clock from the generated 2x sheets
#  under `res/source/`: the zone pack of every zone (forest, castle, abbey,
#  catacombs and the eight new wings) with the zone's generated tiles and the
#  shared heart and sign sprites, one `creatures` pack shared by all of them
#  with the knight, the sixteen townsfolk and every monster of the game, one
#  `items` pack shared by all of them with the 128 item and mission objects,
#  one `trees` pack shared by every zone with the sixteen mature trees of
#  `prompt_trees.png` and the ground of the wood (the fallen log and the stump
#  of the forest sheet) and one `bushes` pack with the three shrubs (the bush
#  of the forest and the lilac and the rose of the garden).
#  Every sprite is cut to its ink: the AABB is trimmed and its placement box
#  follows the cut, and the box (w, h, anchor x, anchor y) is written into the
#  directory entry of the sprite in its pack (`TPK2` version 2), so the anchor
#  travels in the same file as the picture and the app asks the kernel for it.
#  The trimmed sprites of a pack are packed side by side in
#  RLE2 atlases (`build_atlases`): a sprite's directory payload is a `CRP2`
#  descriptor that names the atlas and the sprite's rectangle in it, the kernel
#  cuts it out at draw time, and two names of the same drawing share the
#  descriptor. An atlas is stored compressed with LZ4 (`LZ4A`, the same RLE2
#  inside an LZ4 block) when that makes it smaller, so the pack keeps the
#  compressed atlas on the card and in memory and unpacks it when a sprite is
#  cut. The packs stay under the 1 MiB preload ceiling the kernel gives
#  to a board with PSRAM; a board with no extra memory keeps the 512 KiB one
#  and reads the rest from the card.
#
#  Every pack also gets a `<pack>.png` contact sheet of the sprites it carries, so the sprites can
#  be looked at as an image: they go to `build/rooms/tiles/sheets/`, never to the card, which carries
#  the `.tpk` files and nothing else. `--sheets-only` redraws the sheets from the packs already on the
#  card without rebuilding them, and `--atlas-png` writes the RLE2 atlases themselves as
#  `<pack>-atlas.png` (ink black, paper white, empty in grey) to debug a crop.
#
#  Usage:
#     tools/make_dungeon_o_clock_tiles.py
#     tools/make_dungeon_o_clock_tiles.py --sheets-only
#     tools/make_dungeon_o_clock_tiles.py --atlas-png
#
#  Needs Pillow.
# =============================================================================

import argparse
import os
import struct
import sys

import lz4_block

try:
    from PIL import Image, ImageChops, ImageDraw, ImageFont
except ImportError:
    raise SystemExit("Pillow is needed:  pip install Pillow")

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = os.path.join(ROOT, "apps", "dungeon_o_clock")
SOURCE = os.path.join(APP, "res", "source")
# **The packs go to the card and nowhere else**: they are megabytes together and the board's littlefs is
# 12,4, so the app carries none. The emulator's card directory is where a build puts them, and **only the `.tpk`
# files**: the pictures that let a pack be looked at are debug output and stay out of the card, under `build/`.
OUT = os.path.join(ROOT, "emulator", "sd", "data", "dungeon_o_clock")
SHEETS = os.path.join(ROOT, "build", "rooms", "tiles", "sheets")
# **No pack is parked any more** (see `PARKED_PACKS` of `dungeon_new_tiles.py`): every tile a sheet draws lives in
# the pack of its zone, and the layouts of the abbey and the garden place all of them.
PARKED = ()
CREATURES_PACK = "creatures"
ITEMS_PACK = "items"
TREES_PACK = "trees"
BUSH_PACK = "bushes"

# **How an atlas is packed**: the screens of one pack are trimmed and laid side by side in shelves this wide,
# and an atlas is closed before its RLE2 payload passes the cap. The cap is small on purpose: the kernel
# walks the rows of an atlas up to the sprite when it cuts one out, and less than sixteen kilobytes of
# tokens is what keeps a draw of the room short.
ATLAS_WIDTH = 1024
ATLAS_CAP = 16 << 10
ATLAS_SIDE = 4096
# `CRP2`: magic, atlas offset u32, atlas size u32, x, y, w, h u16, erase count u16, reserved u16.
CRP2_HEADER = 24
CRP2_ERASE_MAX = 4
# `LZ4A`: the atlas compressed with LZ4 — magic, plain size u32, width u16, height u16, then the LZ4 block of
# the RLE2 picture. An atlas is stored as plain RLE2 when LZ4 does not make it smaller.
LZ4A_HEADER = 12

CHAR_W, CHAR_H = 240, 180
CHAR_X, CHAR_Y = 120, 128
# The sign over the head of a person with something to say: 9 mm of the paper, the smallest thing a finger may touch.
TALK_SIZE = 84
# The medallion round the minimap: its hole is 29% of the side, so 224 px leaves the plan a 66 px radius.
MINIMAP_FRAME_SIZE = 224
MINIMAP_FRAME_SHEET = os.path.join(SOURCE, "Ornate Grayscale Celtic Medallion Frame.png")
PACK_PRELOAD_LIMIT = 1024 << 10

KNIGHT_DIRECTIONS = ("se", "sw", "ne", "nw")
KNIGHT_2X_SHEET = os.path.join(SOURCE, "prompt_player_knight.png")
KNIGHT_2X_SCALE = 84.0 / 150.0
KNIGHT_2X_ROWS = (("idle", None), ("walk", 0), ("walk", 1), ("attack", 0),
                  ("attack", 2), ("hit", 0), ("death", 0), ("death", 2))


def knight_2x_spans(counts, threshold):
    out = []
    start = None
    for i, value in enumerate(counts):
        if value > threshold:
            if start is None:
                start = i
        elif start is not None:
            out.append((start, i - 1))
            start = None
    if start is not None:
        out.append((start, len(counts) - 1))
    return out


def knight_2x_bitmap(crop, alpha_min=128):
    """Trim the transparent RGBA crop and reduce it to ink, paper and alpha."""
    w, h = crop.size
    px = crop.load()
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    op = out.load()
    for y in range(h):
        for x in range(w):
            red, green, blue, alpha = px[x, y]
            if alpha >= alpha_min:
                grey = (red * 299 + green * 587 + blue * 114) // 1000
                op[x, y] = (0, 0, 0, 255) if grey < 140 else (255, 255, 255, 255)
    return out


def knight_2x_frame(art):
    w = max(1, int(round(art.width * KNIGHT_2X_SCALE)))
    h = max(1, int(round(art.height * KNIGHT_2X_SCALE)))
    small = art.resize((w, h), Image.LANCZOS)
    sp = small.load()
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    op = out.load()
    for y in range(h):
        for x in range(w):
            red, green, blue, alpha = sp[x, y]
            if alpha >= 128:
                op[x, y] = (0, 0, 0, 255) if red < 140 else (255, 255, 255, 255)
    frame = Image.new("RGBA", (CHAR_W, CHAR_H), (0, 0, 0, 0))
    x = CHAR_X - w // 2
    y = CHAR_Y + 6 - h
    if x < 0 or y < 0 or x + w > CHAR_W or y + h > CHAR_H:
        raise SystemExit("a knight_2x frame does not fit the sprite box: %d,%d %dx%d" % (x, y, w, h))
    frame.alpha_composite(out, (x, y))
    return frame


def build_knight_2x_frames(path):
    sheet = Image.open(path).convert("RGBA")
    w, h = sheet.size
    mask = sheet.getchannel("A").point(lambda v: 255 if v >= 128 else 0)
    raw = mask.tobytes()
    row_counts = [raw.count(255, y * w, (y + 1) * w) for y in range(h)]
    row_bands = knight_2x_spans(row_counts, 2)
    if len(row_bands) != len(KNIGHT_2X_ROWS):
        raise SystemExit("the knight sheet needs %d rows, found %d" % (len(KNIGHT_2X_ROWS), len(row_bands)))
    made = {}
    for ri, (y0, y1) in enumerate(row_bands):
        action, index = KNIGHT_2X_ROWS[ri]
        col_counts = [0] * w
        for y in range(y0, y1 + 1):
            base = y * w
            for x in range(w):
                if raw[base + x]:
                    col_counts[x] += 1
        col_bands = knight_2x_spans(col_counts, 1)
        if len(col_bands) != len(KNIGHT_DIRECTIONS):
            raise SystemExit("row %d needs %d poses, found %d" % (ri + 1, len(KNIGHT_DIRECTIONS), len(col_bands)))
        for ci, (x0, x1) in enumerate(col_bands):
            direction = KNIGHT_DIRECTIONS[ci]
            crop = sheet.crop((x0, y0, x1 + 1, y1 + 1))
            bbox = crop.getchannel("A").point(lambda v: 255 if v >= 128 else 0).getbbox()
            if bbox is None:
                raise SystemExit("empty knight pose at row %d column %d" % (ri + 1, ci + 1))
            frame = knight_2x_frame(knight_2x_bitmap(crop.crop(bbox)))
            if action == "idle":
                name = "knight_2x_idle_" + direction
            else:
                name = "knight_2x_%s_%s_%d" % (action, direction, index)
            made[name] = frame
    # **The walk is three poses**: the two strides of the sheet and, between them, the feet together of the idle row.
    # Two open-legged poses one after the other read as a leap and not as a step.
    for direction in KNIGHT_DIRECTIONS:
        made["knight_2x_walk_%s_2" % direction] = made["knight_2x_walk_%s_1" % direction]
        made["knight_2x_walk_%s_1" % direction] = made["knight_2x_idle_" + direction]
    return made


NPC_2X_NAMES = (
    "farmer", "farmwoman", "blacksmith", "merchant", "carpenter", "tavern_keeper",
    "monk", "monk_fat", "monk_old", "nobleman", "gardener", "town_guard", "castle_knight",
    "horse", "sheep", "dog", "cat", "prisoner",
)
# The watchman's spear over a full-size body makes the guard 100 px; the fat monk is deliberately short.
NPC_2X_TARGET = {"monk_fat": 80, "town_guard": 100, "horse": 76, "sheep": 52, "dog": 42, "cat": 32}
NPC_2X_ROWS = (("idle", 0), ("walk", 0), ("walk", 1))
NPC_2X_ACTIONS = {
    "monk": (("idle", 0), ("walk", 0), ("walk", 1), ("pray", 0), ("sit", 0), ("sleep", 0)),
    "monk_fat": (("idle", 0), ("walk", 0), ("walk", 1), ("pray", 0), ("sit", 0), ("sleep", 0)),
    "monk_old": (("idle", 0), ("walk", 0), ("walk", 1), ("pray", 0), ("sit", 0), ("sleep", 0)),
}
NPC_2X_ALPHA = {"monk_old": 200}
SKELETON_2X_ROWS = (("idle", 0), ("walk", 0), ("walk", 1), ("attack", 0),
                    ("attack", 2), ("hit", 0), ("death", 0), ("death", 2))
def character_2x_frame(crop, target_h, label, scale=None, alpha_min=128):
    bbox = crop.getchannel("A").point(lambda v: 255 if v >= alpha_min else 0).getbbox()
    if bbox is None:
        raise SystemExit("empty character pose: %s" % label)
    art = knight_2x_bitmap(crop.crop(bbox), alpha_min)
    if scale is None:
        scale = float(target_h) / max(1, art.height)
    w = max(1, int(round(art.width * scale)))
    h = max(1, int(round(art.height * scale)))
    small = art.resize((w, h), Image.LANCZOS)
    sp = small.load()
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    op = out.load()
    for y in range(h):
        for x in range(w):
            red, green, blue, alpha = sp[x, y]
            if alpha >= 128:
                op[x, y] = (0, 0, 0, 255) if red < 140 else (255, 255, 255, 255)
    frame = Image.new("RGBA", (CHAR_W, CHAR_H), (0, 0, 0, 0))
    x = CHAR_X - w // 2
    y = CHAR_Y + 6 - h
    if x < 0 or y < 0 or x + w > CHAR_W or y + h > CHAR_H:
        raise SystemExit("%s does not fit the sprite box: %d,%d %dx%d" % (label, x, y, w, h))
    frame.alpha_composite(out, (x, y))
    return frame


def sheet_bands(sheet, rows, columns, label, alpha_min=128):
    w, h = sheet.size
    mask = sheet.getchannel("A").point(lambda v: 255 if v >= alpha_min else 0)
    raw = mask.tobytes()
    row_counts = [raw.count(255, y * w, (y + 1) * w) for y in range(h)]
    row_bands = knight_2x_spans(row_counts, 2)
    col_counts = [0] * w
    for y in range(h):
        base = y * w
        for x in range(w):
            if raw[base + x]:
                col_counts[x] += 1
    col_bands = knight_2x_spans(col_counts, 2)
    if len(row_bands) != rows or len(col_bands) != columns:
        raise SystemExit("%s needs %d rows and %d columns, found %d and %d" %
                         (label, rows, columns, len(row_bands), len(col_bands)))
    return row_bands, col_bands


def build_npc_2x_frames(name, path):
    sheet = Image.open(path).convert("RGBA")
    rows = NPC_2X_ACTIONS.get(name, NPC_2X_ROWS)
    alpha_min = NPC_2X_ALPHA.get(name, 128)
    target = NPC_2X_TARGET.get(name, 88)
    row_bands, col_bands = sheet_bands(sheet, len(rows), 4, path, alpha_min)
    scale = None
    if name in NPC_2X_ACTIONS:
        y0, y1 = row_bands[0]
        x0, x1 = col_bands[0]
        cell = sheet.crop((x0, y0, x1 + 1, y1 + 1))
        bbox = cell.getchannel("A").point(lambda v: 255 if v >= alpha_min else 0).getbbox()
        if bbox is None:
            raise SystemExit("empty character pose: %s idle se" % name)
        scale = float(target) / max(1, bbox[3] - bbox[1])
    made = {}
    for ri, (action, index) in enumerate(rows):
        y0, y1 = row_bands[ri]
        for ci, direction in enumerate(KNIGHT_DIRECTIONS):
            x0, x1 = col_bands[ci]
            cell = sheet.crop((x0, y0, x1 + 1, y1 + 1))
            label = "%s %s %s" % (name, action, direction)
            frame = character_2x_frame(cell, target, label, scale, alpha_min)
            made["npc_%s_%s_%s_%d" % (name, action, direction, index)] = frame
    return made


def build_npc_2x_sheets():
    made = {}
    for name in NPC_2X_NAMES:
        path = os.path.join(SOURCE, "prompt_npc_%s.png" % name)
        made.update(build_npc_2x_frames(name, path))
    return made


def cast_npc_frames(all_frames):
    """The cast in full: the sheet of every name carries the idle and the two walk poses of the four sides, and
    the routines of the hours walk them across the room."""
    selected = {}
    for name, frame in all_frames.items():
        if ("_idle_" in name or "_walk_" in name or "_pray_" in name or
                "_sit_" in name or "_sleep_" in name):
            selected[name] = frame
    return selected


def make_heart(size, outline):
    """A small two-colour heart for the lives counter: full or empty outline."""
    stroke = 8
    big = size * stroke
    mask = Image.new("L", (big, big), 0)
    draw = ImageDraw.Draw(mask)
    radius = 0.24 * big
    draw.ellipse([0.10 * big, 0.10 * big, 0.10 * big + 2 * radius, 0.10 * big + 2 * radius], fill=255)
    draw.ellipse([0.90 * big - 2 * radius, 0.10 * big, 0.90 * big, 0.10 * big + 2 * radius], fill=255)
    draw.polygon([(0.10 * big, 0.32 * big), (0.90 * big, 0.32 * big), (0.50 * big, 0.94 * big)], fill=255)
    if outline:
        inner = Image.new("L", (big, big), 0)
        inner_draw = ImageDraw.Draw(inner)
        inset = 0.68
        off_x = big * (1.0 - inset) / 2.0 - big * 0.012
        off_y = big * (1.0 - inset) / 2.0 - big * 0.012
        radius = 0.24 * big * inset
        inner_draw.ellipse([off_x + 0.10 * big * inset, off_y + 0.10 * big * inset,
                            off_x + 0.10 * big * inset + 2 * radius,
                            off_y + 0.10 * big * inset + 2 * radius], fill=255)
        inner_draw.ellipse([off_x + 0.90 * big * inset - 2 * radius, off_y + 0.10 * big * inset,
                            off_x + 0.90 * big * inset, off_y + 0.10 * big * inset + 2 * radius], fill=255)
        inner_draw.polygon([(off_x + 0.10 * big * inset, off_y + 0.32 * big * inset),
                            (off_x + 0.90 * big * inset, off_y + 0.32 * big * inset),
                            (off_x + 0.50 * big * inset, off_y + 0.94 * big * inset)], fill=255)
        mask = ImageChops.subtract(mask, inner)
    mask = mask.resize((size, size), Image.LANCZOS)
    out = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    pixels = out.load()
    for y in range(size):
        for x in range(size):
            if mask.getpixel((x, y)) > 110:
                pixels[x, y] = (0, 0, 0, 255)
    return out


def make_talk_bubble(size):
    """A speech bubble with an exclamation mark: paper inside, ink rim, ink tail and ink sign."""
    big = size * 8
    b = float(big)
    body = Image.new("L", (big, big), 0)
    ImageDraw.Draw(body).rounded_rectangle([0.08 * b, 0.04 * b, 0.92 * b, 0.70 * b],
                                           radius=0.16 * b, fill=255)
    inner = Image.new("L", (big, big), 0)
    inset = 0.06 * b
    ImageDraw.Draw(inner).rounded_rectangle([0.08 * b + inset, 0.04 * b + inset,
                                             0.92 * b - inset, 0.70 * b - inset],
                                             radius=0.10 * b, fill=255)
    ink = ImageChops.subtract(body, inner)
    draw = ImageDraw.Draw(ink)
    draw.polygon([(0.26 * b, 0.64 * b), (0.48 * b, 0.64 * b), (0.30 * b, 0.92 * b)], fill=255)
    draw.rectangle([0.455 * b, 0.14 * b, 0.545 * b, 0.44 * b], fill=255)
    draw.ellipse([0.455 * b, 0.50 * b, 0.545 * b, 0.60 * b], fill=255)
    rim = ink.resize((size, size), Image.LANCZOS)
    face = inner.resize((size, size), Image.LANCZOS)
    out = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    pixels = out.load()
    for y in range(size):
        for x in range(size):
            if rim.getpixel((x, y)) > 110:
                pixels[x, y] = (0, 0, 0, 255)
            elif face.getpixel((x, y)) > 110:
                pixels[x, y] = (255, 255, 255, 255)
    return out


def make_minimap_frame(path, size):
    """The medallion of the minimap in two colours: ink where it is dark, paper where it is light."""
    art = Image.open(path).convert("RGBA")
    box = art.getchannel("A").point(lambda v: 255 if v > 8 else 0).getbbox()
    if box is None:
        raise SystemExit("the medallion frame has no ink: %s" % path)
    small = art.crop(box).resize((size, size), Image.LANCZOS)
    out = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    source, target = small.load(), out.load()
    for y in range(size):
        for x in range(size):
            red, green, blue, alpha = source[x, y]
            if alpha < 128:
                continue
            grey = (red * 299 + green * 587 + blue * 114) // 1000
            target[x, y] = (0, 0, 0, 255) if grey < 150 else (255, 255, 255, 255)
    return out


def trim_box(art, box):
    """The drawing cut to its ink, and the box whose anchor follows the cut so it stays drawn in place."""
    w, h, ax, ay = box
    if art.size != (w, h):
        raise SystemExit("the art and its box disagree: %dx%d against %dx%d" % (w, h, art.size[0], art.size[1]))
    bbox = art.getchannel("A").point(lambda v: 255 if v >= 128 else 0).getbbox()
    if bbox is None:
        raise SystemExit("a sprite to trim has no ink")
    x0, y0, x1, y1 = bbox
    if (x0, y0, x1, y1) == (0, 0, w, h):
        return art, box
    return art.crop(bbox), (x1 - x0, y1 - y0, ax - x0, ay - y0)


def image_codes(image):
    """The pixels of a sprite as codes: 0 transparent, 1 ink, 2 paper."""
    width, height = image.size
    data = image.convert("RGBA").tobytes()
    rows = []
    for y in range(height):
        base = y * width * 4
        row = bytearray(width)
        for x in range(width):
            at = base + x * 4
            if data[at + 3] < 128:
                continue
            row[x] = 1 if data[at] + data[at + 1] + data[at + 2] < 3 * 128 else 2
        rows.append(row)
    return rows


def rle2_row(row, previous):
    """One RLE2 row: a mode byte and the tokens of the row (0 transparent, 1 same as the row before, 2 runs).

    A token is (code << 6) | run with a run of one to sixty-three; a trailing transparent run is left out
    because the row ends at its width.
    """
    if not any(row):
        return b"\x00"
    if previous is not None and len(row) == len(previous) and row == previous:
        return b"\x01"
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
    if runs and runs[-1][0] == 0:
        runs.pop()
    out = bytearray(b"\x02")
    for code, length in runs:
        while length > 0:
            take = 63 if length > 63 else length
            out.append((code << 6) | take)
            length -= take
    out.append(0)
    return bytes(out)


def rle2_codes(rows):
    """Codes rows as an RLE2 picture: eight-byte header, then 2-bit RLE rows."""
    height = len(rows)
    width = max((len(row) for row in rows), default=0)
    out = bytearray(b"RLE2") + struct.pack("<HH", width, height)
    previous = None
    for row in rows:
        out += rle2_row(row, previous)
        previous = row
    return bytes(out)


def rle2_image(image):
    """A sprite as RLE2: eight-byte header, then 2-bit RLE rows."""
    return rle2_codes(image_codes(image))


def rle2_decode(payload):
    """One RLE2 frame back to a two-colour RGBA image."""
    if payload[:4] != b"RLE2":
        raise SystemExit("a frame of the pack is not RLE2")
    width, height = struct.unpack_from("<HH", payload, 4)
    out = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    pixels = out.load()
    at = 8
    ink = []
    for y in range(height):
        mode = payload[at]
        at += 1
        if mode == 0:
            ink = []
            continue
        if mode == 2:
            ink = []
            x = 0
            while True:
                token = payload[at]
                at += 1
                if token == 0:
                    break
                code = token >> 6
                run = token & 63
                if code:
                    ink.extend((x + i, code) for i in range(min(run, width - x)))
                x += run
        elif mode != 1:
            raise SystemExit("unknown RLE2 row mode %d" % mode)
        for x, code in ink:
            pixels[x, y] = (0, 0, 0, 255) if code == 1 else (255, 255, 255, 255)
    return out


def read_pack(path):
    """The raw bytes of a TPK2 pack, its directory and the box of every sprite.

    Version 1 has 56-byte entries (name, offset, size) and no box; version 2 has 64 (name, offset, size, w, h,
    anchor x, anchor y), so the anchor of a sprite travels in the pack with its picture (docs/30, docs/75).
    """
    with open(path, "rb") as handle:
        data = handle.read()
    magic, version, count, _buckets, _reserved, directory_offset = struct.unpack_from("<4sHHHHI", data, 0)
    if magic != b"TPK2" or version not in (1, 2):
        raise SystemExit("%s is not a TPK2 pack" % path)
    entry = 64 if version == 2 else 56
    entries, boxes = {}, {}
    for index in range(count):
        at = directory_offset + index * entry
        name = data[at:at + 48].split(b"\0", 1)[0].decode("ascii")
        offset, size = struct.unpack_from("<II", data, at + 48)
        entries[name] = (offset, size, data[offset:offset + size])
        if version == 2:
            boxes[name] = struct.unpack_from("<HHhh", data, at + 56)
    return data, entries, boxes


def unpack_atlas(payload):
    """The RLE2 bytes of an atlas, decompressed when the pack holds the LZ4A container."""
    if payload[:4] != b"LZ4A":
        return payload
    plain, width, height = struct.unpack_from("<IHH", payload, 4)
    out = lz4_block.decompress(payload[LZ4A_HEADER:], plain)
    got_w, got_h = struct.unpack_from("<HH", out, 4)
    if (got_w, got_h) != (width, height):
        raise SystemExit("the atlas header and its RLE2 disagree: %dx%d against %dx%d" %
                         (width, height, got_w, got_h))
    return out


def sprite_image(data, entries, name):
    """One sprite of a pack as an RGBA image: a whole RLE2 frame or the crop of an RLE2 atlas."""
    payload = entries[name][2]
    if payload[:4] == b"RLE2":
        return rle2_decode(payload)
    if payload[:4] != b"CRP2":
        raise SystemExit("the sprite %s is neither RLE2 nor CRP2" % name)
    atlas_at, atlas_size, x, y, w, h, count, _reserved = struct.unpack_from("<IIHHHHHH", payload, 4)
    art = rle2_decode(unpack_atlas(data[atlas_at:atlas_at + atlas_size])).crop((x, y, x + w, y + h))
    if count:
        pixels = art.load()
        for index in range(count):
            ex, ey, ew, eh = struct.unpack_from("<HHHH", payload, CRP2_HEADER + index * 8)
            for yy in range(max(ey, y), min(ey + eh, y + h)):
                for xx in range(max(ex, x), min(ex + ew, x + w)):
                    pixels[xx - x, yy - y] = (0, 0, 0, 0)
    return art


def pack_sprites(path):
    """Every sprite of a pack as an RGBA image, keyed by name."""
    data, entries, _boxes = read_pack(path)
    return {name: sprite_image(data, entries, name) for name in entries}


def atlas_images(data, entries):
    """The RLE2 atlases the CRP2 descriptors of a pack cut from, keyed by their offset in the pack."""
    atlases = {}
    for _offset, _size, payload in entries.values():
        if payload[:4] != b"CRP2":
            continue
        atlas_at, atlas_size = struct.unpack_from("<II", payload, 4)
        if atlas_at not in atlases:
            atlases[atlas_at] = rle2_decode(unpack_atlas(data[atlas_at:atlas_at + atlas_size]))
    return atlases


ATLAS_GAP = 6
ATLAS_EMPTY = (205, 205, 205)
ATLAS_LINE = (235, 120, 120)


def write_atlas_png(path, sheet_path):
    """The RLE2 atlases of a pack as one PNG: ink black, paper white and what is empty in grey.

    The atlases are stacked top to bottom in the order they sit in the pack, with a red separator, so how the
    trimmed sprites fit together can be looked at when a crop of a sprite comes out wrong.
    """
    data, entries, _boxes = read_pack(path)
    atlases = atlas_images(data, entries)
    if not atlases:
        raise SystemExit("the pack has no atlas: %s" % path)
    width = max(art.width for art in atlases.values()) + 2 * ATLAS_GAP
    height = ATLAS_GAP + sum(art.height + ATLAS_GAP for art in atlases.values())
    sheet = Image.new("RGB", (width, height), ATLAS_LINE)
    y = ATLAS_GAP
    for atlas_at in sorted(atlases):
        art = atlases[atlas_at]
        inset = Image.new("RGB", art.size, ATLAS_EMPTY)
        inset.paste(art, (0, 0), art)
        sheet.paste(inset, (ATLAS_GAP, y))
        y += art.height + ATLAS_GAP
    sheet.save(sheet_path)
    return width, height, len(atlases)


SHEET_WIDTH = 1800
SHEET_PAD = 6


def write_sheet(made, path, zone=None):
    """A contact sheet of every sprite a pack carries: trimmed, named, ink on paper."""
    font = ImageFont.load_default(size=13)
    measure = ImageDraw.Draw(Image.new("RGB", (1, 1)))
    cells = []
    for name in sorted(made):
        art = made[name]
        bbox = art.getchannel("A").getbbox()
        if bbox is not None:
            art = art.crop(bbox)
        box = measure.textbbox((0, 0), name, font=font)
        tw, th = box[2] - box[0], box[3] - box[1]
        cells.append((name, art, max(art.width, tw), art.height + 4 + th, box))
    rows = []
    row, row_w, row_h = [], 0, 0
    for cell in cells:
        if row and row_w + cell[2] + SHEET_PAD > SHEET_WIDTH:
            rows.append((row, row_w, row_h))
            row, row_w, row_h = [], 0, 0
        row.append(cell)
        row_w += cell[2] + SHEET_PAD
        row_h = max(row_h, cell[3] + SHEET_PAD)
    if row:
        rows.append((row, row_w, row_h))
    header = 24 if zone else 0
    width = max(rw for _, rw, _ in rows) + SHEET_PAD
    height = header + sum(rh for _, _, rh in rows) + SHEET_PAD
    sheet = Image.new("RGB", (width, height), (255, 255, 255))
    draw = ImageDraw.Draw(sheet)
    if zone:
        draw.text((SHEET_PAD, SHEET_PAD), "%s: %d sprites" % (zone, len(made)), fill=(0, 0, 0), font=font)
    y = SHEET_PAD + header
    for row, row_w, row_h in rows:
        x = SHEET_PAD
        for name, art, cw, ch, box in row:
            draw.rectangle([x, y, x + cw - 1, y + ch - 1], outline=(225, 225, 225))
            sheet.paste(art, (x + (cw - art.width) // 2, y + 2), art)
            tw = box[2] - box[0]
            draw.text((x + (cw - tw) // 2 - box[0], y + art.height + 4 - box[1]),
                      name, fill=(0, 0, 0), font=font)
            x += cw + SHEET_PAD
        y += row_h
    sheet.save(path)
    return width, height


def fnv1a(name):
    value = 2166136261
    for byte in name.encode("ascii"):
        value = ((value ^ byte) * 16777619) & 0xFFFFFFFF
    return value


def build_atlases(sprites, width=ATLAS_WIDTH, cap=ATLAS_CAP):
    """Pack the trimmed sprites of one pack into RLE2 atlases the size of their shapes.

    Every sprite is cut to its ink and two names of the same drawing share one rectangle. The drawings
    are laid side by side in shelves `width` wide and the atlas is closed before its RLE2 payload passes
    `cap` bytes, so the kernel walks a short atlas when it cuts a sprite out. Returns a list of
    `{"payload": bytes, "rects": {name: (x, y, w, h)}}`.
    """
    shapes = {}
    for name in sorted(sprites):
        art = sprites[name]
        key = (art.size, art.tobytes())
        entry = shapes.get(key)
        if entry is None:
            entry = (image_codes(art), [])
            shapes[key] = entry
        entry[1].append(name)
    ordered = sorted(shapes.items(),
                     key=lambda item: (-len(item[1][0]), -(len(item[1][0][0]) if item[1][0] else 0)))
    shelves = []
    shelf, x, height, right = [], 0, 0, 0
    for key, (codes, _names) in ordered:
        h = len(codes)
        w = len(codes[0]) if h else 0
        if shelf and x + w > width:
            shelves.append((shelf, height, right))
            shelf, x, height, right = [], 0, 0, 0
        shelf.append((key, x, codes))
        x += w
        height = max(height, h)
        right = max(right, x)
    if shelf:
        shelves.append((shelf, height, right))

    def shelf_rows(items, height, right):
        rows = []
        for j in range(height):
            row = bytearray(right)
            for _key, x0, codes in items:
                if j < len(codes):
                    row[x0:x0 + len(codes[j])] = codes[j]
            rows.append(row)
        return rows

    def rows_cost(rows, previous):
        cost = 0
        for row in rows:
            cost += len(rle2_row(row, previous))
            previous = row
        return cost

    def shelf_of(items):
        height = max((len(codes) for _key, _x0, codes in items), default=0)
        right = max((x0 + (len(codes[0]) if codes else 0) for _key, x0, codes in items), default=0)
        return items, height, right

    def split_shelf(items, height, right):
        # A shelf that alone passes the cap is cut in two: every atlas has to stay under it.
        rows = shelf_rows(items, height, right)
        if len(items) <= 1 or rows_cost(rows, None) <= cap:
            return [(items, height, right)]
        half = len(items) // 2
        out = []
        for part in (items[:half], items[half:]):
            x = 0
            moved = []
            for key, _x0, codes in part:
                moved.append((key, x, codes))
                x += len(codes[0]) if codes else 0
            out.extend(split_shelf(*shelf_of(moved)))
        return out

    split = []
    for items, height, right in shelves:
        split.extend(split_shelf(items, height, right))
    shelves = split

    atlases = []
    current = None
    for items, height, right in shelves:
        rows = shelf_rows(items, height, right)
        if current is not None and current["bytes"] + rows_cost(rows, current["rows"][-1]) > cap:
            atlases.append(current)
            current = None
        if current is None:
            current = {"rows": [], "rects": {}, "bytes": 8}
        current["bytes"] += rows_cost(rows, current["rows"][-1] if current["rows"] else None)
        y = len(current["rows"])
        for key, x0, codes in items:
            current["rects"][key] = (x0, y, len(codes[0]) if codes else 0, len(codes))
        current["rows"].extend(rows)
    if current is not None:
        atlases.append(current)

    made = []
    for atlas in atlases:
        rows = atlas["rows"]
        if not rows:
            continue
        atlas_w = max(len(row) for row in rows)
        if atlas_w > ATLAS_SIDE or len(rows) > ATLAS_SIDE:
            raise SystemExit("an atlas does not fit a 4096 square: %dx%d" % (atlas_w, len(rows)))
        padded = [row if len(row) == atlas_w else row + bytearray(atlas_w - len(row)) for row in rows]
        rects = {}
        for key, rect in atlas["rects"].items():
            for name in shapes[key][1]:
                rects[name] = rect
        made.append({"payload": pack_atlas(padded), "rects": rects})
    return made


def pack_atlas(rows):
    """An atlas as the pack stores it: RLE2, or the LZ4A container when LZ4 makes it smaller."""
    plain = rle2_codes(rows)
    packed = lz4_block.compress(plain)
    if len(packed) + LZ4A_HEADER >= len(plain):
        return plain
    width = max((len(row) for row in rows), default=0)
    return b"LZ4A" + struct.pack("<IHH", len(plain), width, len(rows)) + packed


def crp2_descriptor(atlas_offset, atlas_size, rect, erase=()):
    """A sprite cut out of an atlas: the atlas, its rectangle and the rectangles of sprites to erase."""
    if len(erase) > CRP2_ERASE_MAX:
        raise SystemExit("a sprite of the pack erases more than %d rectangles" % CRP2_ERASE_MAX)
    x, y, w, h = rect
    out = bytearray(b"CRP2")
    out += struct.pack("<IIHHHHHH", atlas_offset, atlas_size, x, y, w, h, len(erase), 0)
    for ex, ey, ew, eh in erase:
        out += struct.pack("<HHHH", ex, ey, ew, eh)
    return bytes(out)


def pack_atlases(atlases, path, boxes):
    """Write a TPK2 pack whose sprites are cut out of the shared RLE2 atlases.

    TPK2 version 2: magic, version u16, count u16, buckets u16, reserved u16, directory offset u32; a u16
    hash table (entry index + 1); 64-byte directory entries (48-byte name, payload offset u32, payload size
    u32 and the box of the sprite: w u16, h u16, anchor x i16, anchor y i16); then the atlas payloads and
    the CRP2 descriptors. A descriptor names the atlas, the rectangle of the sprite and any rectangle to
    erase; identical descriptors share their bytes, so two names of the same drawing still share their
    payload offset. **The anchor lives in the entry** (docs/30, docs/75): the app asks the kernel for the
    box of a sprite and there is no table of boxes beside the pack. The kernel finds a sprite by FNV-1a
    name hash and cuts it out of the atlas.
    """
    names = sorted(name for atlas in atlases for name in atlas["rects"])
    rects = {}
    for index, atlas in enumerate(atlases):
        for name, rect in atlas["rects"].items():
            rects[name] = (index, rect)
    if not names or len(names) > 0xFFFF:
        raise SystemExit("the pack needs one to 65535 sprites")
    buckets = 1
    while buckets < len(names) * 2:
        buckets *= 2
    for name in names:
        if len(name) >= 48 or not name.isascii():
            raise SystemExit("sprite name does not fit the pack directory: %s" % name)
        box = boxes.get(name)
        if box is None:
            raise SystemExit("the sprite %s has no box for its pack" % name)
        w, h, ax, ay = box
        if not (0 <= w <= 0xFFFF and 0 <= h <= 0xFFFF and -0x8000 <= ax <= 0x7FFF and -0x8000 <= ay <= 0x7FFF):
            raise SystemExit("the box of %s does not fit the pack entry: %s" % (name, box))
    directory_offset = 16 + buckets * 2
    at = directory_offset + len(names) * 64
    atlas_at = []
    for atlas in atlases:
        atlas_at.append(at)
        at += len(atlas["payload"])
    descriptors = {}
    entries = []
    for name in names:
        index, rect = rects[name]
        payload = crp2_descriptor(atlas_at[index], len(atlases[index]["payload"]), rect)
        offset = descriptors.get(payload)
        if offset is None:
            offset = at
            descriptors[payload] = offset
            at += len(payload)
        entries.append((name, offset, len(payload)))
    table = [0] * buckets
    for index, name in enumerate(names):
        bucket = fnv1a(name) % buckets
        while table[bucket] != 0:
            bucket = (bucket + 1) % buckets
        table[bucket] = index + 1
    out = bytearray(b"TPK2")
    out += struct.pack("<HHHHI", 2, len(names), buckets, 0, directory_offset)
    for value in table:
        out += struct.pack("<H", value)
    for name, offset, size in entries:
        out += name.encode("ascii").ljust(48, b"\0")
        out += struct.pack("<II", offset, size)
        out += struct.pack("<HHhh", *boxes[name])
    for atlas in atlases:
        out += atlas["payload"]
    for payload in descriptors:
        out += payload
    if len(out) != at:
        raise SystemExit("pack size mismatch: %d against %d" % (len(out), at))
    with open(path, "wb") as handle:
        handle.write(out)
    return len(out)


def main():
    parser = argparse.ArgumentParser(description="Build the generated 2x packs of Dungeon o'Clock")
    parser.add_argument("--out", default=OUT, help="folder for the fifteen packs")
    parser.add_argument("--sheets-only", action="store_true",
                        help="write the PNG contact sheets of the packs already on the card, without repacking")
    parser.add_argument("--atlas-png", action="store_true",
                        help="write the RLE2 atlases of the packs already on the card as <pack>-atlas.png")
    parser.add_argument("--zone", default="",
                        help="only these zone packs, comma separated (the rest are left as they are on the card)")
    args = parser.parse_args()
    import dungeon_new_tiles
    if args.sheets_only:
        os.makedirs(SHEETS, exist_ok=True)
        for pack in PARKED + (CREATURES_PACK, ITEMS_PACK, TREES_PACK, dungeon_new_tiles.SEASON_PACK, BUSH_PACK, dungeon_new_tiles.ARCH_PACK, dungeon_new_tiles.BENCH_PACK) + dungeon_new_tiles.ZONE_ORDER:
            pack_path = os.path.join(args.out, pack + ".tpk")
            if not os.path.exists(pack_path):
                raise SystemExit("no pack to draw: %s" % pack_path)
            sheet_path = os.path.join(SHEETS, pack + ".png")
            size = write_sheet(pack_sprites(pack_path), sheet_path, pack)
            print("%s: %dx%d, %d bytes" % (os.path.relpath(sheet_path, ROOT), size[0], size[1],
                                           os.path.getsize(sheet_path)))
        return
    if args.atlas_png:
        os.makedirs(SHEETS, exist_ok=True)
        for pack in PARKED + (CREATURES_PACK, ITEMS_PACK, TREES_PACK, dungeon_new_tiles.SEASON_PACK, BUSH_PACK, dungeon_new_tiles.ARCH_PACK, dungeon_new_tiles.BENCH_PACK) + dungeon_new_tiles.ZONE_ORDER:
            pack_path = os.path.join(args.out, pack + ".tpk")
            if not os.path.exists(pack_path):
                raise SystemExit("no pack to draw: %s" % pack_path)
            sheet_path = os.path.join(SHEETS, pack + "-atlas.png")
            width, height, count = write_atlas_png(pack_path, sheet_path)
            print("%s: %d atlases, %dx%d, %d bytes" % (os.path.relpath(sheet_path, ROOT), count, width, height,
                                                       os.path.getsize(sheet_path)))
        return
    only = [z for z in args.zone.split(",") if z] or None
    dungeon_new_tiles.build(sys.modules[__name__], args.out, only)


if __name__ == "__main__":
    main()
