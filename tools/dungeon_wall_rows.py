#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/dungeon_wall_rows.py
# =============================================================================
#  The continuity sheet of the wall sprites of the Dungeon o'Clock packs: every wall family of a zone pack is
#  laid in an L — four copies of its `_ne` frame along the north-east wall and four of its `_nw` frame along the
#  north-west wall, at the engine's own offsets — with the 2:1 lattice over the floor and over the top rail of
#  the family itself, so a rail that leaves the lattice or a seam that steps is read at a glance.
#
#  Usage:
#     tools/dungeon_wall_rows.py --zone castle
#     tools/dungeon_wall_rows.py --zone abbey,courtyard,throne --out build/walls/wall_rows.png
#
#  Reads the packs of the emulator card (emulator/sd/data/dungeon_o_clock) and needs Pillow.
# =============================================================================

import argparse
import os
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_dungeon_o_clock_tiles as tiles
import dungeon_wall_check as wc

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PACKS = os.path.join(ROOT, "emulator", "sd", "data", "dungeon_o_clock")
OUT = os.path.join(ROOT, "build", "walls", "wall_rows.png")
STEP_X, STEP_Y = wc.STEP_X, wc.STEP_Y
RUN = 4
MARGIN = 14


def families(entries):
    """The wall families that have both frames of a run: `wall_alt` for `wall_alt_ne` and `wall_alt_nw`. The
    hangings and the furniture with two facings (`banner`, `torch`, ...) are not wall panels and stay out."""
    got = {}
    for name in entries:
        if not name.startswith("wall"):
            continue
        for suffix in ("_ne", "_nw"):
            if name.endswith(suffix):
                got.setdefault(name[:-len(suffix)], set()).add(suffix)
    return sorted(base for base, frames in got.items() if len(frames) == 2)


def run_foot(art, box, copies=RUN):
    """The foot line of a run of `copies` copies of a wall frame at the engine's own offsets: its slope and the
    worst distance of the foot from that line (px). This is what the joints ask for: a slope of 0.5 with no
    step is a wall that continues."""
    w, h, ax, ay = box
    cw, ch = w + (copies - 1) * STEP_X, h + (copies - 1) * STEP_Y
    alpha = art.getchannel("A").load()
    bot = [None] * cw
    for i in range(copies):
        ox, oy = i * STEP_X, i * STEP_Y
        for x in range(w):
            rows = [y for y in range(h) if alpha[x, y] >= 128]
            if rows:
                y = oy + rows[-1]
                if bot[ox + x] is None or y > bot[ox + x]:
                    bot[ox + x] = y
    pts = [(x, y) for x, y in enumerate(bot) if y is not None][6:-6]
    if len(pts) < 8:
        return None
    mx = sum(p[0] for p in pts) / len(pts)
    my = sum(p[1] for p in pts) / len(pts)
    den = sum((p[0] - mx) ** 2 for p in pts)
    if den == 0:
        return None
    m = sum((p[0] - mx) * (p[1] - my) for p in pts) / den
    c = my - m * mx
    dev = max(abs(y - (m * x + c)) for x, y in pts)
    return m, dev


def rail(art, box, top=True):
    """The slope of the top (or bottom) edge of a wall sprite, fitted on the silhouette of its middle columns,
    and the row that edge has at the anchor column."""
    w, h, ax, ay = box
    alpha = art.getchannel("A").load()
    pts = []
    for x in range(int(w * 0.2), int(w * 0.8)):
        rows = range(h) if top else range(h - 1, -1, -1)
        for y in rows:
            if alpha[x, y] >= 128:
                pts.append((x, y))
                break
    n = len(pts)
    if n < 2:
        return 0.0, 0.0
    sx = sum(p[0] for p in pts)
    sy = sum(p[1] for p in pts)
    sxx = sum(p[0] * p[0] for p in pts)
    sxy = sum(p[0] * p[1] for p in pts)
    den = n * sxx - sx * sx
    if den == 0:
        return 0.0, 0.0
    m = (n * sxy - sx * sy) / den
    c = (sy - m * sx) / n
    return m, m * ax + c


def family_panel(data, entries, boxes, family, corner, scale):
    sprites = {}

    def sprite(name):
        if name not in sprites:
            sprites[name] = tiles.sprite_image(data, entries, name).convert("RGBA")
        return sprites[name]

    cells = [(1, c) for c in range(1, RUN + 1)] + [(r, 1) for r in range(2, RUN + 1)]
    walls = []
    for r, c in cells:
        wx, wy = (c - r) * STEP_X, (c + r - 2) * STEP_Y
        name = corner if (r, c) == (1, 1) else (family + ("_ne" if r == 1 else "_nw"))
        walls.append((wx, wy, name))

    left = min(wx - 64 for wx, _ in (((c - r) * STEP_X, (c + r - 2) * STEP_Y) for r, c in cells))
    right = max(wx + 64 for wx, _ in (((c - r) * STEP_X, (c + r - 2) * STEP_Y) for r, c in cells))
    top = min(((c + r - 2) * STEP_Y - 32) for r, c in cells)
    bottom = max(((c + r - 2) * STEP_Y + 32) for r, c in cells)
    for wx, wy, name in walls:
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

    for r, c in cells:
        wx, wy = (c - r) * STEP_X, (c + r - 2) * STEP_Y
        draw.polygon([point(wx, wy - STEP_Y), point(wx + STEP_X // 2, wy),
                      point(wx, wy + STEP_Y), point(wx - STEP_X // 2, wy)],
                     fill="white", outline=(200, 200, 200))
    walls.sort(key=lambda w: (w[1] + boxes[w[2]][3] * 0, -w[0]))
    walls.sort(key=lambda w: w[1])
    for wx, wy, name in walls:
        w, h, ax, ay = boxes[name]
        img.paste(sprite(name), point(wx - ax, wy - ay), sprite(name))

    m_top, top_at_anchor = rail(sprite(family + "_ne"), boxes[family + "_ne"], True)
    shift = top_at_anchor - boxes[family + "_ne"][3] + STEP_Y
    reach = img.width + img.height
    for r, c in cells:
        wx, wy = (c - r) * STEP_X, (c + r - 2) * STEP_Y
        for cx, cy in ((wx - 32, wy - 16), (wx + 32, wy - 16), (wx - 32, wy + 16), (wx + 32, wy + 16)):
            x0, y0 = point(cx, cy)
            draw.line([(x0 - reach, y0 - reach // 2), (x0 + reach, y0 + reach // 2)], fill=(235, 200, 200), width=1)
            draw.line([(x0 - reach, y0 + reach // 2), (x0 + reach, y0 - reach // 2)], fill=(200, 205, 240), width=1)
            y1 = y0 + shift
            draw.line([(x0 - reach, y1 - reach // 2), (x0 + reach, y1 + reach // 2)], fill=(0, 170, 0), width=1)
            draw.line([(x0 - reach, y1 + reach // 2), (x0 + reach, y1 - reach // 2)], fill=(0, 170, 0), width=1)
    got = run_foot(sprite(family + "_ne"), boxes[family + "_ne"])
    m_base, dev = got if got is not None else (0.0, 0.0)
    step = (m_base - 0.5) * STEP_X
    label = "%s  run foot %+.3f  seam %+.1f px  worst %0.1f px  rail %+.3f" % (family, m_base, step, dev, m_top)
    head = Image.new("RGB", (img.width, img.height + 16), "white")
    head.paste(img, (0, 16))
    ImageDraw.Draw(head).text((3, 3), label, fill=(0, 0, 0))
    if scale != 1:
        head = head.resize((head.width * scale, head.height * scale), Image.NEAREST)
    return head, m_top, m_base


def zone_block(zone, scale, columns=2):
    data, entries, boxes = tiles.read_pack(os.path.join(PACKS, zone + ".tpk"))
    corner = "wall_corner" if "wall_corner" in entries else (
        "wall_plain_corner" if "wall_plain_corner" in entries else None)
    panels = []
    for family in families(entries):
        if family + "_ne" not in entries or (corner is None):
            continue
        panel, m_top, m_base = family_panel(data, entries, boxes, family, corner, scale)
        panels.append((family, panel, m_top, m_base))
    if not panels:
        return None, []
    width = max(p.width for _, p, _, _ in panels)
    height = max(p.height for _, p, _, _ in panels)
    rows = (len(panels) + columns - 1) // columns
    out = Image.new("RGB", (width * columns + 6 * (columns - 1), height * rows + 6 * (rows - 1) + 16), "white")
    ImageDraw.Draw(out).text((3, 2), "%s zone" % zone, fill=(0, 0, 0))
    for i, (family, panel, _, _) in enumerate(panels):
        out.paste(panel, ((i % columns) * (width + 6), 16 + (i // columns) * (height + 6)))
    picked = [(f, round(b, 3), round((b - 0.5) * STEP_X, 1), round(t, 3)) for f, _, t, b in panels]
    return out, picked


def main():
    parser = argparse.ArgumentParser(description="The continuity sheet of the wall sprites")
    parser.add_argument("--zone", default="castle", help="zone packs, comma separated")
    parser.add_argument("--out", default=OUT)
    parser.add_argument("--scale", type=int, default=2)
    parser.add_argument("--columns", type=int, default=2)
    args = parser.parse_args()
    zones = [z for z in args.zone.split(",") if z]
    blocks = []
    for zone in zones:
        block, table = zone_block(zone, args.scale, args.columns)
        if block is None:
            continue
        blocks.append(block)
        print("%s: %s" % (zone, ", ".join("%s foot %+.3f seam %+.1f px rail %+.3f" % t for t in table)))
    if not blocks:
        raise SystemExit("no wall family found")
    width = max(b.width for b in blocks)
    height = sum(b.height for b in blocks) + 8 * (len(blocks) - 1)
    out = Image.new("RGB", (width, height), "white")
    y = 0
    for b in blocks:
        out.paste(b, (0, y))
        y += b.height + 8
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    out.save(args.out)
    print("%s: %dx%d" % (args.out, out.width, out.height))


if __name__ == "__main__":
    main()
