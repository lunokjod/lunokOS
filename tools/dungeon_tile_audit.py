#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/dungeon_tile_audit.py
# =============================================================================
#  The tiles of a pack over the 2:1 grid, in a row, so a wrong perspective shows.
#
#  Every tile is drawn at its anchor box on the grid of the rooms: the two diagonals of 64 by 32 px
#  cells, the red ones running down to the right and the blue ones down to the left. Panels (the names
#  of a wall, an arch, a hedge, a balustrade) and the path tiles are chained along their own direction,
#  so three copies show whether a row of them lines up, and the green crosses mark the cell anchor of
#  each copy.
#  The tool also measures the slope of the top and the base of every tile and says which ones are off
#  the 2:1 axes.
#
#  Usage:
#     tools/dungeon_tile_audit.py --list
#     tools/dungeon_tile_audit.py --zone courtyard
#     tools/dungeon_tile_audit.py --zone courtyard --filter balustrade,low_wall
#     tools/dungeon_tile_audit.py --zone forest --filter path
#     tools/dungeon_tile_audit.py --zone courtyard --fresh --name garden_props --scale 2
#
#  `--fresh` reads the garden tiles from their sheet, before they are packed, so a fix is seen first.
#
#  Needs Pillow and the packs on the emulator card.
# =============================================================================

import argparse
import os
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dungeon_new_tiles as fresh
import dungeon_room_shot as shot
import make_dungeon_o_clock_tiles as tiles

ROOT = shot.ROOT
OUT = os.path.join(ROOT, "build", "rooms", "tiles")
CELL = (64, 32)
ROW_PAD = 14
SHEET_HIGH = 2100


def is_panel(name):
    return name.endswith(("_ne", "_nw", "_sw", "_se", "_corner"))


def is_floor(name, box):
    return box[0] == 128 and box[1] == 64


def step(name):
    """The cell step of a panel: the `_ne` and `_sw` faces run down to the right, the others down to the left."""
    return (CELL[0], CELL[1]) if name.endswith(("_ne", "_sw")) else (-CELL[0], CELL[1])


def is_path(name):
    return name.startswith("path_")


def path_step(name):
    """A road chains along the way it carries: the ne-sw one steps down to the left, the se-nw one down to the right."""
    return (-CELL[0], CELL[1]) if (set(name.split("_")[1:]) & {"ne", "sw"}) else (CELL[0], CELL[1])


def hover(light, alpha):
    """The slope of the top and of the base of a drawing, and how much of each contour the line holds."""
    w, h = light.size
    light, alpha = light.load(), alpha.load()
    top, bottom = {}, {}
    for x in range(w):
        ys = [y for y in range(h) if alpha[x, y] >= 128 and light[x, y] < 130]
        if ys:
            top[x], bottom[x] = ys[0], ys[-1]

    def best(points):
        if len(points) < 8:
            return None, 0.0
        best_s, best_count = None, 0
        for step_i in range(20, 121):
            for sign in (1, -1):
                slope = sign * step_i / 100.0
                hist = {}
                for x, y in points:
                    key = int((y - slope * x) // 1.5)
                    hist[key] = hist.get(key, 0) + 1
                count = max(hist.values())
                if count > best_count:
                    best_s, best_count = slope, count
        return best_s, best_count / float(len(points))

    return best(list(top.items())), best(list(bottom.items()))


def grid(draw, ox, oy, hi):
    for k in range(-hi, hi + 1):
        draw.line([(ox + k * CELL[0] - 260, oy - 130), (ox + k * CELL[0] + 260, oy + 130)],
                  fill=(255, 205, 205))
        draw.line([(ox + k * CELL[0] - 260, oy + 130), (ox + k * CELL[0] + 260, oy - 130)],
                  fill=(200, 210, 255))


def row(light, alpha, name, box, scale, copies):
    w, h, ax, ay = box
    if copies > 1:
        dx, dy = path_step(name) if is_path(name) else step(name)
    else:
        dx, dy = 0, 0
    xs = [k * dx for k in range(copies)]
    ys = [k * dy for k in range(copies)]
    left, right = min(xs) - ax, max(xs) + (w - ax)
    top, bottom = min(ys) - ay, max(ys) + (h - ay)
    width, height = (right - left) * scale + 2 * ROW_PAD, (bottom - top) * scale + 2 * ROW_PAD
    row_img = Image.new("RGB", (width, height), (255, 255, 255))
    draw = ImageDraw.Draw(row_img)
    ox, oy = ROW_PAD - left * scale, ROW_PAD - top * scale
    grid(draw, ox, oy, 32)
    big = light.resize((w * scale, h * scale), Image.NEAREST)
    mask = alpha.resize((w * scale, h * scale), Image.NEAREST)
    for k in range(copies):
        px, py = ox + xs[k] * scale, oy + ys[k] * scale
        row_img.paste(big, (px - ax * scale, py - ay * scale), mask)
        draw.line([(px - 7, py), (px + 7, py)], fill=(0, 150, 0))
        draw.line([(px, py - 7), (px, py + 7)], fill=(0, 150, 0))
    draw.text((4, 3), "%s  %dx%d  ax=%d ay=%d" % (name, w, h, ax, ay), fill=(150, 0, 0))
    return row_img


def main():
    ap = argparse.ArgumentParser(description="The tiles of a pack over the 2:1 grid")
    ap.add_argument("--zone", default="courtyard", help="the zone whose pack is audited")
    ap.add_argument("--filter", default="", help="only these names or prefixes, comma separated")
    ap.add_argument("--scale", type=int, default=2, help="how many pixels for a pixel of the tile")
    ap.add_argument("--copies", type=int, default=0, help="copies per row (panels chain three by themselves)")
    ap.add_argument("--out", default=OUT, help="folder of the sheets")
    ap.add_argument("--name", default="", help="label of the sheets, the zone when it is empty")
    ap.add_argument("--fresh", action="store_true",
                    help="take the courtyard garden tiles from their sheet instead of from the pack")
    ap.add_argument("--list", action="store_true", help="say the zones and leave")
    args = ap.parse_args()

    anchors = shot.Anchors()
    if args.list:
        print("zones:", ", ".join(sorted(anchors.packs)))
        return 0
    if args.zone not in anchors.packs:
        raise SystemExit("no zone %s" % args.zone)
    pack = anchors.packs[args.zone]
    data, entries, _boxes = shot.load_pack(pack)
    wanted = [p for p in args.filter.split(",") if p]
    names = [n for n in sorted(anchors.zone_boxes[args.zone])
             if n in entries and (not wanted or n.startswith(tuple(wanted)))]
    if not names:
        raise SystemExit("no tile of %s matches %s" % (args.zone, args.filter))

    sheet_arts, sheet_boxes = {}, {}
    if args.fresh:
        if args.zone != "courtyard":
            raise SystemExit("--fresh reads the garden sheet, whose tiles are in the courtyard pack")
        arts, geom = fresh.extract_garden(tiles, os.path.join(shot.APP, "res", "source", "prompt_garden.png"))
        sheet_arts = {n: (a.convert("L"), a.getchannel("A")) for n, a in arts.items()}
        sheet_boxes = {n: shot.unpack_box(v) for n, v in geom.items()}
        names = [n for n in names if n in sheet_arts]

    rows, report = [], []
    for name in names:
        if args.fresh:
            light, alpha = sheet_arts[name]
            box = sheet_boxes[name]
        else:
            frame = tiles.sprite_image(data, entries, name)
            light, alpha = frame.convert("L"), frame.getchannel("A")
            box = anchors.zone_boxes[args.zone][name]
        (top, top_held), (base, base_held) = hover(light, alpha)
        copies = args.copies if args.copies else (3 if is_panel(name) or is_path(name) else 1)
        rows.append(row(light, alpha, name, box, args.scale, copies))
        want = None
        if is_panel(name) and box[2] in (8, 64):
            want = 0.5 if name.endswith(("_ne", "_sw")) else -0.5
        say = "%-22s %3dx%-3d ax %-3d ay %-3d" % (name, box[0], box[1], box[2], box[3])
        said = []
        for label, slope, held in (("top", top, top_held), ("base", base, base_held)):
            if slope is not None and held >= 0.35:
                off = want is not None and abs(slope - want) > 0.06
                said.append("%s %+.2f%s" % (label, slope, "!" if off else ""))
        report.append(say + "  " + "  ".join(said))

    os.makedirs(args.out, exist_ok=True)
    page, page_h, index = [], 0, 1
    for r in rows:
        if page and page_h + r.height > SHEET_HIGH:
            write_sheet(page, args.name or args.zone, index, args.out)
            page, page_h, index = [], 0, index + 1
        page.append(r)
        page_h += r.height
    if page:
        write_sheet(page, args.name or args.zone, index, args.out)
    print("\n".join(report))
    return 0


def write_sheet(page, zone, index, out):
    width = max(r.width for r in page)
    height = sum(r.height for r in page)
    sheet = Image.new("RGB", (width, height), (255, 255, 255))
    y = 0
    for r in page:
        sheet.paste(r, (0, y))
        y += r.height
    path = os.path.join(out, "audit_%s_%d.png" % (zone, index))
    sheet.save(path)
    print("wrote %s: %dx%d" % (path, sheet.width, sheet.height))


if __name__ == "__main__":
    sys.exit(main())
