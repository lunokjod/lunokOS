#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/dungeon_unused_tiles.py
# =============================================================================
#  The tiles of the packs that no room of the game draws.
#
#  The list of what the game uses is the one `dungeon_room_tiles_check.py` already
#  reads for the fault check: the palette and the layout of every one of the 42
#  rooms, the catalogue of the plants (`kRole.plants`, which any room draws
#  through `E.plants`) and the names the engine writes itself (`ENGINE_NAMES`:
#  the path masks, the door frames, the walls of `kRole.wall`, the stairs, the
#  four sprites of the interface, the chest of a mission and the coins).
#
#  A tile is a sprite of a zone pack or of a shared tile pack (`trees`, `seasons`, `bushes`,
#  `arches`, `benches`). `creatures.tpk` and `items.tpk` are the characters and
#  the item objects, and they are counted apart: the question is what art of the
#  rooms is carried and never drawn. **No pack is parked**: every tile a sheet
#  draws lives in the pack of its zone and the layouts place all of them, so the
#  number this tool prints is zero and stays zero.
#
#  The sheet shows every tile nobody draws at 1:1 — the sprite at the size it is
#  drawn in the room — with its name and the group of packs that carry it.
#
#  Usage:
#     tools/dungeon_unused_tiles.py
#     tools/dungeon_unused_tiles.py --out build/rooms/tiles/unused.png
#
#  Needs Pillow and the packs on the emulator card (`tools/make_dungeon_o_clock_tiles.py`).
# =============================================================================

import argparse
import os
import sys

from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dungeon_room_tiles_check as check
import dungeon_new_tiles
import make_dungeon_o_clock_tiles as tiles

ROOT = check.ROOT
PACKS = check.PACKS
ZONES = check.ZONES
# The packs whose sprites are tiles of the rooms: the twelve zone packs and the five shared ones.
TILE_PACKS = ZONES + ["trees", "seasons", "bushes", "arches", "benches"]
SHARED_TILE_PACKS = ("trees", "seasons", "bushes", "arches", "benches")
# **No pack is parked** (`PARKED_PACKS` of `dungeon_new_tiles.py` is empty): every tile is in the pack of its zone.
PARKED_PACKS = ()
DEFAULT_OUT = os.path.join(ROOT, "build", "rooms", "tiles", "unused.png")

SHEET_WIDTH = 1800
SHEET_PAD = 8
GROUP_INK = (90, 90, 90)
FRAME_INK = (220, 220, 220)


def tile_packs():
    """The tiles the card carries: every name of a tile pack with the packs that hold it."""
    out = {}
    for pack in TILE_PACKS:
        path = os.path.join(PACKS, pack + ".tpk")
        if not os.path.exists(path):
            raise SystemExit("no pack on the card: %s" % path)
        _data, entries, _boxes = tiles.read_pack(path)
        for name in entries:
            out.setdefault(name, set()).add(pack)
    return out


def parked_tiles():
    """The tiles of the parked packs, which no room draws: `(pack, name)`."""
    out = []
    for pack in PARKED_PACKS:
        path = os.path.join(PACKS, pack + ".tpk")
        if not os.path.exists(path):
            continue
        _data, entries, _boxes = tiles.read_pack(path)
        for name in entries:
            out.append((pack, name))
    return out


def season_names(used):
    """The four oaks of the seasons pack: a layout asks the oak by its bare name and `tile_anchors.locate` puts the
    season of the run on it, so an oak that any room plants draws its four seasons."""
    out = set()
    for oak, _w, _h in dungeon_new_tiles.SEASON_OAKS:
        if oak in used:
            out.update("%s_%s" % (oak, season) for season in dungeon_new_tiles.SEASON_ROWS)
    return out


def group_of(packs):
    """The group a tile belongs to, as a person reads it: a shared pack, a single zone, all the zones or a list."""
    parked = sorted(p for p in packs if p in PARKED_PACKS)
    if parked:
        return ",".join(parked)
    shared = sorted(p for p in packs if p in SHARED_TILE_PACKS)
    zones = sorted(p for p in packs if p in ZONES)
    if len(zones) == len(ZONES):
        return "all zones"
    if len(zones) > 3:
        return "zones: " + ",".join(zones[:3]) + "+%d" % (len(zones) - 3)
    names = zones + shared
    return ",".join(names) if names else "?"


def sprite_of(packs, name):
    """The drawing of a tile out of the first pack that carries it, trimmed as the room draws it."""
    for pack in sorted(packs):
        path = os.path.join(PACKS, pack + ".tpk")
        data, entries, _boxes = tiles.read_pack(path)
        if name in entries:
            art = tiles.sprite_image(data, entries, name)
            bbox = art.getchannel("A").getbbox()
            return art.crop(bbox) if bbox is not None else art
    return None


def write_sheet(unused, tiles_of, path):
    """Every unused tile at 1:1 with its name and its group of packs, in shelves."""
    font = ImageFont.load_default(size=13)
    measure = ImageDraw.Draw(Image.new("RGB", (1, 1)))
    cells = []
    for name, packs in unused:
        art = sprite_of(packs, name)
        if art is None:
            continue
        group = group_of(packs)
        name_box = measure.textbbox((0, 0), name, font=font)
        group_box = measure.textbbox((0, 0), group, font=font)
        cw = max(art.width, name_box[2] - name_box[0], group_box[2] - group_box[0])
        ch = art.height + 6 + (name_box[3] - name_box[1]) + 2 + (group_box[3] - group_box[1])
        cells.append((name, group, art, cw, ch, name_box, group_box))
    rows, row, row_w, row_h = [], [], 0, 0
    for cell in cells:
        if row and row_w + cell[3] + SHEET_PAD > SHEET_WIDTH:
            rows.append((row, row_w, row_h))
            row, row_w, row_h = [], 0, 0
        row.append(cell)
        row_w += cell[3] + SHEET_PAD
        row_h = max(row_h, cell[4] + SHEET_PAD)
    if row:
        rows.append((row, row_w, row_h))
    header = 26
    width = max(rw for _, rw, _ in rows) + SHEET_PAD if rows else 200
    height = header + sum(rh for _, _, rh in rows) + SHEET_PAD
    sheet = Image.new("RGB", (width, height), (255, 255, 255))
    draw = ImageDraw.Draw(sheet)
    draw.text((SHEET_PAD, SHEET_PAD),
              "unused tiles: %d of %d, at 1:1, with name and group of packs" % (len(cells), len(tiles_of)),
              fill=(0, 0, 0), font=font)
    y = SHEET_PAD + header
    for row, _rw, rh in rows:
        x = SHEET_PAD
        for name, group, art, cw, ch, name_box, group_box in row:
            draw.rectangle([x, y, x + cw - 1, y + ch - 1], outline=FRAME_INK)
            sheet.paste(art, (x + (cw - art.width) // 2, y + 2), art)
            nx = x + (cw - (name_box[2] - name_box[0])) // 2 - name_box[0]
            ny = y + art.height + 6 - name_box[1]
            draw.text((nx, ny), name, fill=(0, 0, 0), font=font)
            gx = x + (cw - (group_box[2] - group_box[0])) // 2 - group_box[0]
            gy = y + art.height + 6 + (name_box[3] - name_box[1]) + 2 - group_box[1]
            draw.text((gx, gy), group, fill=GROUP_INK, font=font)
            x += cw + SHEET_PAD
        y += rh
    sheet.save(path)
    return width, height


def main():
    parser = argparse.ArgumentParser(description="The tiles of the packs that no room of the game draws")
    parser.add_argument("--out", default=DEFAULT_OUT, help="the PNG of the unused tiles at 1:1")
    args = parser.parse_args()

    tiles_of = tile_packs()
    drawn = check.used_names(check.gather())
    used = set(drawn) | season_names(drawn)
    unused = [(name, tiles_of[name]) for name in sorted(tiles_of) if name not in used]
    # **The sheet is of what no room draws**: with every tile in a pack the layouts place, there is nothing to draw.
    shown = unused or [(name, {pack}) for pack, name in parked_tiles()]
    width = height = 0
    if shown:
        os.makedirs(os.path.dirname(args.out), exist_ok=True)
        names = set(tiles_of) | {n for n, _ in shown}
        width, height = write_sheet(sorted(shown), names, args.out)

    parked = parked_tiles()
    print("tiles carried by the packs: %d" % len(tiles_of))
    print("tiles the game draws:       %d" % len([n for n in tiles_of if n in used]))
    print("tiles nobody draws:         %d" % len(unused))
    if parked:
        by_pack = {}
        for pack, name in parked:
            by_pack.setdefault(pack, []).append(name)
        print("parked out of the packs:    %d" % len(parked))
        for pack in PARKED_PACKS:
            if pack in by_pack:
                print("  %-10s %3d  %s" % (pack, len(by_pack[pack]), ", ".join(sorted(by_pack[pack]))))
    by_group = {}
    for name, packs in unused:
        by_group.setdefault(group_of(packs), []).append(name)
    for group in sorted(by_group, key=lambda g: (-len(by_group[g]), g)):
        print("  %-28s %3d  %s" % (group, len(by_group[group]), ", ".join(sorted(by_group[group]))))
    if height:
        print("%s: %dx%d" % (os.path.relpath(args.out, ROOT), width, height))


if __name__ == "__main__":
    main()
