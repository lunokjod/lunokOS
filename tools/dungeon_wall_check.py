#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/dungeon_wall_check.py
# =============================================================================
#  The check sheet of the wall sprites of the Dungeon o'Clock packs: a white floor with the four walls of a
#  room (back NE and NW, front SE and SW) and the 2:1 isometric guide lines over them, so it is read at a
#  glance whether a wall follows the lattice and whether two walls of a line abut without a step.
#
#  Usage:
#     tools/dungeon_wall_check.py --zone alchemy
#     tools/dungeon_wall_check.py --zone abbey,alchemy,castle --out build/walls/before.png
#
#  Reads the packs of the emulator card (emulator/sd/data/dungeon_o_clock) and needs Pillow.
# =============================================================================

import argparse
import os
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_dungeon_o_clock_tiles as tiles

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PACKS = os.path.join(ROOT, "emulator", "sd", "data", "dungeon_o_clock")
OUT = os.path.join(ROOT, "build", "walls", "wall_check.png")
STEP_X, STEP_Y = 64, 32
MARGIN = 20

#  The walls the room shape puts on its boundary: the top row is NE, the left column NW (the corner of both is
#  the corner piece), the right column SE and the bottom row SW. Rank and draw offset are the engine's.
WALLS = (
    ("ne", 10, "wall_ne", 0, -STEP_Y // 2),
    ("nw", 20, "wall_nw", 0, -STEP_Y // 2),
    ("se", 110, "wall_se", 0, STEP_Y // 2),
    ("sw", 111, "wall_sw", 0, STEP_Y // 2),
)


def room_walls(cols, rows):
    """The (r, c, rank, name, dy) list of the four boundary walls of a cols x rows room, without doors."""
    items = []
    for r in range(1, rows + 1):
        for c in range(1, cols + 1):
            if r == 1:
                name = "wall_corner" if c == 1 else "wall_ne"
                items.append((r, c, 10, name, -STEP_Y // 2))
                if c == 1:
                    continue
            if c == 1:
                items.append((r, c, 20, "wall_nw", -STEP_Y // 2))
            if c == cols:
                items.append((r, c, 110, "wall_se", STEP_Y // 2))
            if r == rows:
                items.append((r, c, 111, "wall_sw", STEP_Y // 2))
    return items


def wall_top_shift(zone):
    """How far above the floor lattice the top edge line of the plain wall of the zone lies."""
    data, entries, boxes = tiles.read_pack(os.path.join(PACKS, zone + ".tpk"))
    art = tiles.sprite_image(data, entries, "wall_ne").convert("RGBA")
    w, h, ax, ay = boxes["wall_ne"]
    alpha = art.getchannel("A").tobytes()
    pts = []
    for x in range(int(w * 0.2), int(w * 0.8)):
        for y in range(h):
            if alpha[y * w + x] >= 128:
                pts.append((x, y))
                break
    n = len(pts)
    if n < 2:
        return 0
    sx = sum(p[0] for p in pts)
    sy = sum(p[1] for p in pts)
    sxx = sum(p[0] * p[0] for p in pts)
    sxy = sum(p[0] * p[1] for p in pts)
    den = n * sxx - sx * sx
    if den == 0:
        return 0
    m = (n * sxy - sx * sy) / den
    c = (sy - m * sx) / n
    return m * ax + c - ay + STEP_Y


def panel(zone, cols, rows, scale):
    data, entries, boxes = tiles.read_pack(os.path.join(PACKS, zone + ".tpk"))
    sprites = {}

    def sprite(name):
        if name not in sprites:
            if name not in entries:
                raise SystemExit("no sprite %s in the pack %s" % (name, zone))
            sprites[name] = tiles.sprite_image(data, entries, name).convert("RGBA")
        return sprites[name]

    cells = [((c - r) * STEP_X, (c + r - 2) * STEP_Y) for r in range(1, rows + 1) for c in range(1, cols + 1)]
    walls = [(wx, wy, rank, name, dy) for r, c, rank, name, dy in room_walls(cols, rows)
             for wx, wy in [((c - r) * STEP_X, (c + r - 2) * STEP_Y)]]
    walls.sort(key=lambda w: (w[1] + w[4], -w[0], w[2]))

    left = min(wx - 64 for wx, wy in cells)
    right = max(wx + 64 for wx, wy in cells)
    top = min(wy - 32 for wx, wy in cells)
    bottom = max(wy + 32 for wx, wy in cells)
    for wx, wy, rank, name, dy in walls:
        w, h, ax, ay = boxes[name]
        left = min(left, wx - ax)
        right = max(right, wx - ax + w)
        top = min(top, wy - ay)
        bottom = max(bottom, wy - ay + h)
    left -= MARGIN
    top -= MARGIN
    right += MARGIN
    bottom += MARGIN
    img = Image.new("RGB", (right - left, bottom - top), "white")
    draw = ImageDraw.Draw(img)

    def point(wx, wy):
        return wx - left, wy - top

    for wx, wy in cells:
        diamond = [point(wx, wy - STEP_Y), point(wx + STEP_X // 2, wy),
                   point(wx, wy + STEP_Y), point(wx - STEP_X // 2, wy)]
        draw.polygon(diamond, fill="white", outline=(200, 200, 200))

    for wx, wy, rank, name, dy in walls:
        w, h, ax, ay = boxes[name]
        img.paste(sprite(name), point(wx - ax, wy - ay), sprite(name))

    #  The 2:1 lattice: every line of slope +0.5 and -0.5 through a cell corner of the floor.
    reach = img.width + img.height
    for wx, wy in cells:
        for cx, cy in ((wx - 32, wy - 16), (wx + 32, wy - 16), (wx - 32, wy + 16), (wx + 32, wy + 16)):
            x0, y0 = point(cx, cy)
            draw.line([(x0 - reach, y0 - reach // 2), (x0 + reach, y0 + reach // 2)], fill=(220, 30, 30), width=1)
            draw.line([(x0 - reach, y0 + reach // 2), (x0 + reach, y0 - reach // 2)], fill=(30, 60, 220), width=1)
    #  The same lattice raised to the top edge of the plain wall, so the wall tops and the corner are read
    #  against it: a piece that sticks over the walls breaks the green lines.
    shift = wall_top_shift(zone)
    for wx, wy in cells:
        for cx, cy in ((wx - 32, wy - 16), (wx + 32, wy - 16), (wx - 32, wy + 16), (wx + 32, wy + 16)):
            x0, y0 = point(cx, cy + shift)
            draw.line([(x0 - reach, y0 - reach // 2), (x0 + reach, y0 + reach // 2)], fill=(0, 160, 0), width=1)
            draw.line([(x0 - reach, y0 + reach // 2), (x0 + reach, y0 - reach // 2)], fill=(0, 160, 0), width=1)
    if scale != 1:
        img = img.resize((img.width * scale, img.height * scale), Image.NEAREST)
    return img


def sheet(zones, cols, rows, scale):
    panels = []
    for zone in zones:
        img = panel(zone, cols, rows, scale)
        label = Image.new("RGB", (img.width, img.height + 18), "white")
        label.paste(img, (0, 18))
        ImageDraw.Draw(label).text((4, 3), "%s  (%dx%d white floor, walls ne/nw/se/sw, lattice floor +0.5 red / -0.5 blue, wall top green)" %
                                   (zone, cols, rows), fill=(0, 0, 0))
        panels.append(label)
    width = max(p.width for p in panels)
    height = sum(p.height for p in panels) + 8 * (len(panels) - 1)
    out = Image.new("RGB", (width, height), "white")
    y = 0
    for p in panels:
        out.paste(p, (0, y))
        y += p.height + 8
    return out


def main():
    parser = argparse.ArgumentParser(description="The perspective check sheet of the wall sprites")
    parser.add_argument("--zone", default="alchemy", help="zone packs, comma separated")
    parser.add_argument("--out", default=OUT)
    parser.add_argument("--cols", type=int, default=4)
    parser.add_argument("--rows", type=int, default=3)
    parser.add_argument("--scale", type=int, default=2)
    args = parser.parse_args()
    zones = [z for z in args.zone.split(",") if z]
    img = sheet(zones, args.cols, args.rows, args.scale)
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    img.save(args.out)
    print("%s: %dx%d" % (args.out, img.width, img.height))


if __name__ == "__main__":
    main()
