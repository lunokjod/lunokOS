#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/dungeon_table_check.py
# =============================================================================
#  The angle check of the props the builder corrects: the alchemy bench (`table` of the alchemy pack), the plain
#  oak table (`abbey_table_nw_se`) and the shelf and cabinet boxes of the room-furniture sheet, each with its
#  source slot and the sprite after the correction, both under the 2:1 isometric lattice. The lines show the
#  angle of the box against the room's +-0.50 axes before and after, with the measured slopes over the panel.
#
#  Usage:
#     tools/dungeon_table_check.py
#     tools/dungeon_table_check.py --table abbey --out build/tiles/abbey_table_check.png
#     tools/dungeon_table_check.py --table shelf
#     tools/dungeon_table_check.py --table cabinet
#     tools/dungeon_table_check.py --table bust
#     tools/dungeon_table_check.py --table chair
#
#  Needs Pillow and the source sheets. Writes build/tiles/table_check.png.
# =============================================================================

import argparse
import os
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dungeon_new_tiles as fresh
import make_dungeon_o_clock_tiles as tiles

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHEET = os.path.join(ROOT, "apps", "dungeon_o_clock", "res", "source", "prompt_zone_alchemy.png")
OUT = os.path.join(ROOT, "build", "tiles", "table_check.png")
ABBEY_SHEET = os.path.join(ROOT, "apps", "dungeon_o_clock", "res", "source", "prompt_zone_abbey_cloister.png")
ABBEY_FURNISH_SHEET = os.path.join(ROOT, "apps", "dungeon_o_clock", "res", "source", "prompt_furnish_abbey.png")
CHAIR_OUT = os.path.join(ROOT, "build", "tiles", "chair_check.png")
ABBEY_OUT = os.path.join(ROOT, "build", "tiles", "abbey_table_check.png")
FURNISH_SHEET = os.path.join(ROOT, "apps", "dungeon_o_clock", "res", "source", "prompt_furnish_room.png")
BOX_PROPS = {
    "shelf": ("shelf_stocked_nw_se", os.path.join(ROOT, "build", "tiles", "shelf_check.png")),
    "cabinet": ("cabinet_nw_se", os.path.join(ROOT, "build", "tiles", "cabinet_check.png")),
}
BUST = "castle_statue_bust_facing_sw"
BUST_OUT = os.path.join(ROOT, "build", "tiles", "bust_check.png")
SLOT = "alchemy_bench"
SCALE = 4
PAD = 24


def slot_art(zone="alchemy", name=SLOT):
    """The slot art of the alchemy sheet, cut, cleaned and half-sized as the tile builder takes it."""
    rows = fresh.SLOT_ROWS[zone]
    ri, ci = next((r, c) for r, row in enumerate(rows) for c, slot in enumerate(row) if slot == name)
    sheet = fresh.load_sheet(SHEET)
    cells = fresh.sheet_cells(tiles, sheet)
    x0, y0, x1, y1 = cells[ri][ci]
    cell = fresh.clean_cell(sheet.crop((x0, y0, x1 + 1, y1 + 1)))
    box = cell.getchannel("A").point(lambda v: 255 if v >= 128 else 0).getbbox()
    return tiles.knight_2x_bitmap(cell.crop(box))


def pack_art(art):
    """The corrected bench at the size and box the alchemy pack gives its `table`."""
    fixed = fresh.iso_alchemy_table(art)
    w, h = fixed.size
    scale = min(1.0, 84 / float(w), 84 / float(h))
    sw = max(1, int(round(w * scale)))
    sh = max(1, int(round(h * scale)))
    return fresh.resize_ink(fixed, sw, sh), fresh.furnish_box(sw, sh), fixed


def abbey_slot_art():
    """The plain oak table slot of the abbey cloister sheet, as the tile builder takes it."""
    return fresh.extract_abbey_cloister(tiles, ABBEY_SHEET)["abbey_table_nw_se"]


def abbey_chair_arts():
    """The four raw chair slots of the furnishing sheet, before the builder's transform."""
    return fresh.extract_furnish(tiles, ABBEY_FURNISH_SHEET, fresh.ABBEY_FURNISH_SLOTS, 4, 2,
                                 fresh.ABBEY_CHAIR_SLOTS)


def furnish_slot_art(name):
    """One prop of the room-furniture sheet, cut raw as the tile builder takes it before scaling it."""
    slots = fresh.FURNISH_SLOTS["prompt_furnish_room"]
    idx = next(i for i, slot in enumerate(slots) if slot and slot[0] == name)
    row, col = divmod(idx, 8)
    sheet = fresh.load_sheet(FURNISH_SHEET)
    cells = fresh.sheet_cells(tiles, sheet, 8, 8)
    x0, y0, x1, y1 = cells[row][col]
    cell = fresh.clean_cell(sheet.crop((x0, y0, x1 + 1, y1 + 1)))
    bbox = cell.getchannel("A").point(lambda v: 255 if v >= 128 else 0).getbbox()
    return tiles.knight_2x_bitmap(cell.crop(bbox))


def abbey_slopes(art):
    """The two tabletop slopes of the plain oak table from its silhouette corners."""
    corners = fresh.abbey_table_corners(art)
    if corners is None:
        return 0.5, 0.5
    _L, _B, _R, _F, s_bl, s_br = corners
    return s_br, -s_bl


def lattice(draw, size, ax, ay, step, to_pixel):
    w, h = size
    for k in range(-8, 9):
        for slope, colour in ((0.5, (255, 160, 160)), (-0.5, (160, 160, 255))):
            b = ay - slope * ax + k * step
            draw.line([to_pixel(-PAD, slope * -PAD + b), to_pixel(w + PAD, slope * (w + PAD) + b)],
                      fill=colour, width=1)


def panel(art, label, footprint=None):
    w, h = art.size
    img = Image.new("RGB", ((w + 2 * PAD) * SCALE, (h + 2 * PAD) * SCALE), (255, 255, 255))
    big = art.resize((w * SCALE, h * SCALE), Image.NEAREST)
    img.paste(big, (PAD * SCALE, PAD * SCALE), big)
    draw = ImageDraw.Draw(img)

    def to_pixel(x, y):
        return ((x + PAD) * SCALE, (y + PAD) * SCALE)

    ax, ay = (footprint[2], footprint[3]) if footprint else (w / 2.0, h / 2.0)
    step = footprint[0] / 2.0 if footprint else w / 2.0
    lattice(draw, (w, h), ax, ay, step, to_pixel)
    if footprint:
        fw = footprint[0]
        corners = ((ax - fw / 2.0, ay), (ax, ay - fw / 4.0), (ax + fw / 2.0, ay), (ax, ay + fw / 4.0))
        for i in range(4):
            a, b = corners[i], corners[(i + 1) % 4]
            draw.line([to_pixel(*a), to_pixel(*b)], fill=(0, 160, 0), width=2)
    draw.text((8, 8), label, fill=(0, 0, 0))
    return img


def main():
    parser = argparse.ArgumentParser(description="The 2:1 angle check of the corrected tables")
    parser.add_argument("--table", choices=("alchemy", "abbey", "shelf", "cabinet", "bust", "chair"), default="alchemy")
    parser.add_argument("--out", default=None)
    args = parser.parse_args()
    if args.table == "chair":
        args.out = args.out or CHAIR_OUT
        arts = abbey_chair_arts()
        raw = arts["chair_abbey_facing_ne"]
        chairs = fresh.abbey_chairs(tiles, arts)
        panels = [panel(raw, "BEFORE  sheet NE %dx%d  (drawn a third shorter)" % (raw.width, raw.height))]
        for facing in ("chair_abbey_facing_sw", "chair_abbey_facing_se",
                       "chair_abbey_facing_ne", "chair_abbey_facing_nw"):
            art, fbox = chairs[facing]
            panels.append(panel(art, "AFTER  %s %dx%d  box %d,%d,%d,%d" %
                                (facing[len("chair_abbey_facing_"):], art.width, art.height,
                                 fbox[0], fbox[1], fbox[2], fbox[3]), footprint=fbox))
        sheet = Image.new("RGB", (sum(p.width for p in panels) + 20 * (len(panels) - 1), max(p.height for p in panels)),
                          (255, 255, 255))
        x = 0
        for p in panels:
            sheet.paste(p, (x, 0))
            x += p.width + 20
        os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
        sheet.save(args.out)
        print("%s: %dx%d" % (args.out, sheet.width, sheet.height))
        return
    if args.table == "bust":
        args.out = args.out or BUST_OUT
        raw = furnish_slot_art(BUST)
        s_left, s_right = fresh.bust_slopes(raw)
        fixed, box = fresh.iso_bust(raw, *fresh.FURNISH_BOX[BUST])
        f_left, f_right = fresh.bust_slopes(fixed)
        left = panel(raw, "BEFORE  raw %dx%d  base rims +%.3f / -%.3f  (room is +-0.500)" %
                     (raw.width, raw.height, s_left, s_right))
        right = panel(fixed, "AFTER  pack %dx%d  box %d,%d,%d,%d  base rims +%.3f / -%.3f" %
                      (fixed.width, fixed.height, box[0], box[1], box[2], box[3], f_left, f_right),
                      footprint=box)
        sheet = Image.new("RGB", (left.width + right.width + 20, max(left.height, right.height)),
                          (255, 255, 255))
        sheet.paste(left, (0, 0))
        sheet.paste(right, (left.width + 20, 0))
        os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
        sheet.save(args.out)
        print("%s: %dx%d (before +%.3f/-%.3f, after +%.3f/-%.3f)" %
              (args.out, sheet.width, sheet.height, s_left, s_right, f_left, f_right))
        return
    if args.table in BOX_PROPS:
        name, target = BOX_PROPS[args.table]
        args.out = args.out or target
        raw = furnish_slot_art(name)
        fixed, box = fresh.iso_shelf(raw, *fresh.FURNISH_BOX[name])
        left = panel(raw, "BEFORE  raw %dx%d  %s" % (raw.width, raw.height, name))
        right = panel(fixed, "AFTER  pack %dx%d  box %d,%d,%d,%d" %
                      (fixed.width, fixed.height, box[0], box[1], box[2], box[3]), footprint=box)
        sheet = Image.new("RGB", (left.width + right.width + 20, max(left.height, right.height)),
                          (255, 255, 255))
        sheet.paste(left, (0, 0))
        sheet.paste(right, (left.width + 20, 0))
        os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
        sheet.save(args.out)
        print("%s: %dx%d  %s pack %dx%d box %d,%d,%d,%d" %
              (args.out, sheet.width, sheet.height, name, fixed.width, fixed.height, box[0], box[1], box[2], box[3]))
        return
    if args.table == "abbey":
        args.out = args.out or ABBEY_OUT
        raw = abbey_slot_art()
        s_pos, s_neg = abbey_slopes(raw)
        fixed, box = fresh.iso_abbey_table(raw)
        f_pos, f_neg = abbey_slopes(fixed)
        left = panel(raw, "BEFORE  raw %dx%d  top axes +%.3f / -%.3f  (room is +-0.500)" %
                     (raw.width, raw.height, s_pos, s_neg))
        right = panel(fixed, "AFTER  pack %dx%d  box %d,%d,%d,%d  top axes +%.3f / -%.3f" %
                      (fixed.width, fixed.height, box[0], box[1], box[2], box[3], f_pos, f_neg),
                      footprint=box)
        sheet = Image.new("RGB", (left.width + right.width + 20, max(left.height, right.height)),
                          (255, 255, 255))
        sheet.paste(left, (0, 0))
        sheet.paste(right, (left.width + 20, 0))
        os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
        sheet.save(args.out)
        print("%s: %dx%d (before +%.3f/-%.3f, after +%.3f/-%.3f)" %
              (args.out, sheet.width, sheet.height, s_pos, s_neg, f_pos, f_neg))
        return
    args.out = args.out or OUT
    raw = slot_art()
    s_pos, s_neg = fresh.table_top_slopes(raw)
    fixed, box, full = pack_art(raw)
    f_pos, f_neg = fresh.table_top_slopes(full)
    left = panel(raw, "BEFORE  raw %dx%d  top axes +%.3f / -%.3f  (room is +-0.500)" %
                 (raw.width, raw.height, s_pos, s_neg))
    right = panel(fixed, "AFTER  pack %dx%d  box %d,%d,%d,%d  top axes +%.3f / -%.3f" %
                  (fixed.width, fixed.height, box[0], box[1], box[2], box[3], f_pos, f_neg),
                  footprint=box)
    sheet = Image.new("RGB", (left.width + right.width + 20, max(left.height, right.height)),
                      (255, 255, 255))
    sheet.paste(left, (0, 0))
    sheet.paste(right, (left.width + 20, 0))
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    sheet.save(args.out)
    print("%s: %dx%d (before +%.3f/-%.3f, after +%.3f/-%.3f)" %
          (args.out, sheet.width, sheet.height, s_pos, s_neg, f_pos, f_neg))


if __name__ == "__main__":
    main()
