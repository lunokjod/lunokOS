#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/make_dungeon_o_clock_art.py
# =============================================================================
#  The icon master and the splash of Dungeon o'Clock.
#
#  The icon master is 448 x 448 and is the drawing a person made and left in
#  `res/source/icon.png` —the great helm and the mace—, only reduced to the
#  square of the master. `tools/make_icon.py` turns it into the 94 x 94
#  `res/icon.png` the manifest names.
#
#  The splash is the whole glass (540 x 960) and it is a town: the castle with its
#  curtain wall, the gate, the banners and the court with the fountain and the
#  armoury; the soldiers in formation under the walls; the square with the well and
#  the market; the tavern and the open dining hall; the meadow with the flock and
#  the horses; and the knight in the middle of it. The tiles are the zone packs of
#  the game —`castle` for the walls, `feast` for the tables, `forest` for the rest—
#  and the name is the drawing `res/source/Dungeon'o'clock title.png` over the wood.
#  The picture is painted in the sixteen greys of the panel.
#
#  Usage:
#     tools/make_dungeon_o_clock_art.py
#     python3 tools/make_icon.py --png apps/dungeon_o_clock/res/icon-source.png \
#         --out apps/dungeon_o_clock/res/icon.png
#
#  Needs Pillow.
# =============================================================================

import argparse
import os
import re
import struct

import lz4_block

try:
    from PIL import Image, ImageChops, ImageDraw, ImageFilter
except ImportError:
    raise SystemExit("Pillow is needed:  pip install Pillow")

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = os.path.join(ROOT, "apps", "dungeon_o_clock")
PACKS = os.path.join(ROOT, "emulator", "sd", "data", "dungeon_o_clock")
ANCHORS = os.path.join(APP, "tile_anchors.lua")
MASTER = os.path.join(APP, "res", "icon-source.png")
DRAWING = os.path.join(APP, "res", "source", "icon.png")
TITLE = os.path.join(APP, "res", "source", "Dungeon'o'clock title.png")
SPLASH = os.path.join(APP, "res", "splash.png")
# Below this level a pixel of the drawing is the black cloth of the back and not the tile of the frame.
FRAME_MIN = 40
MASTER_SIZE = 448
PAPER = 255

WIDTH, HEIGHT = 540, 960
SUPERSAMPLE = 3
STEP_X, STEP_Y = 64, 32
ORIGIN_X = 238
TITLE_W, TITLE_Y = 500, 26
# **The tones of the wash**: the ground is a light grey, the things on it are ink and the ink is black.
TONE = {"grass": 195, "cobble": 210, "path": 240, "crops": 195, "plowed": 210,
        "floor_wood": 210, "floor_brick": 215}
SHADOW = 0.45
# **The two blocks the town is built around**, as ranges of the grid (row, column): the walls of a block
# are the ones whose neighbour is not in it, the same rule the room generator draws rooms with.
COURT = (range(3, 6), range(4, 7))
HALL = (range(10, 12), range(12, 14))
# **The scale of a thing against a person**: a figure is 88 px, so a cottage of the pack —whose door is
# forty pixels— is 1.6 times itself to have a door of a person, and a horse, 75 px in its frame, 1.3.
HOUSE_SCALE, HORSE_SCALE = 1.6, 1.3

# **The ordered dither of the panel**: the four by four table of the decoder (`level_of`, `lib/img`), so the
# picture leaves here already in the sixteen levels the glass has and the kernel paints it as it came.
BAYER = ((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5))


def read_pack(path):
    """The raw bytes of a TPK2 pack and its directory: sprite name -> (offset, size, payload)."""
    with open(path, "rb") as handle:
        data = handle.read()
    magic, version, count, buckets, reserved, directory_offset = struct.unpack_from("<4sHHHHI", data, 0)
    if magic != b"TPK2" or version != 1:
        raise SystemExit("%s is not a TPK2 pack" % path)
    entries = {}
    for index in range(count):
        at = directory_offset + index * 56
        name = data[at:at + 48].split(b"\0", 1)[0].decode("ascii")
        offset, size = struct.unpack_from("<II", data, at + 48)
        entries[name] = (offset, size, data[offset:offset + size])
    return data, entries


def rle2_decode(payload):
    """One RLE2 frame back to a two-colour RGBA image."""
    if payload[:4] != b"RLE2":
        raise SystemExit("a frame of the pack is not RLE2")
    width, height = struct.unpack_from("<HH", payload, 4)
    out = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    pixels = out.load()
    at = 8
    previous = None
    for y in range(height):
        mode = payload[at]
        at += 1
        if mode == 0:
            row = [0] * width
        elif mode == 1:
            row = previous
        elif mode == 2:
            row = [0] * width
            x = 0
            while True:
                token = payload[at]
                at += 1
                if token == 0:
                    break
                code = token >> 6
                run = token & 63
                for _ in range(run):
                    if x < width:
                        row[x] = code
                        x += 1
        else:
            raise SystemExit("unknown RLE2 row mode %d" % mode)
        for x in range(width):
            code = row[x]
            if code == 1:
                pixels[x, y] = (0, 0, 0, 255)
            elif code == 2:
                pixels[x, y] = (255, 255, 255, 255)
        previous = row
    return out


def unpack_box(v):
    h = v % 1024
    v //= 1024
    w = v % 1024
    v //= 1024
    ay = v % 1024 - 512
    v //= 1024
    return (w, h, v - 512, ay)


def read_boxes():
    """The placement box of every zone's sprites: zone -> name -> (w, h, anchor x, anchor y)."""
    text = open(ANCHORS).read()
    names = re.findall(r"'([^']*)'", re.search(r"local kName = \{\n(.*?)\n\}", text, re.S).group(1))
    packed = [int(v) for v in re.findall(r"\d+", re.search(r"local kBox = \{\n(.*?)\n\}", text, re.S).group(1))]
    block = re.search(r"local geom = \{(.*?)\n\}", text, re.S).group(1)
    zones = {}
    for zone, body in re.findall(r"\n  (\w+) = \{\n(.*?)\n  \},", block, re.S):
        table = {}
        for at, name in enumerate(names):
            table[name] = unpack_box(packed[int(re.findall(r"\d+", body)[at]) - 1])
        zones[zone] = table
    return zones


def read_creature_boxes():
    """The placement box of every character: name -> (w, h, anchor x, anchor y)."""
    text = open(ANCHORS).read()
    names = re.findall(r"'([^']*)'", re.search(r"local kCreature = \{\n(.*?)\n\}", text, re.S).group(1))
    packed = [int(v) for v in re.findall(r"\d+", re.search(r"local kCBox = \{\n(.*?)\n\}", text, re.S).group(1))]
    return {name: unpack_box(packed[at]) for at, name in enumerate(names)}


def atlas_rle2(payload):
    """The RLE2 bytes of an atlas, decompressed when the pack holds the LZ4A container."""
    if payload[:4] != b"LZ4A":
        return payload
    plain, _width, _height = struct.unpack_from("<IHH", payload, 4)
    return lz4_block.decompress(payload[12:], plain)


def sprite_image(data, entries, name):
    """One sprite of a pack as an RGBA image: a whole RLE2 frame or the crop of an RLE2 atlas."""
    payload = entries[name][2]
    if payload[:4] == b"RLE2":
        return rle2_decode(payload)
    if payload[:4] != b"CRP2":
        raise SystemExit("the sprite %s is neither RLE2 nor CRP2" % name)
    atlas_at, atlas_size, x, y, w, h = struct.unpack_from("<IIHHHH", payload, 4)
    return rle2_decode(atlas_rle2(data[atlas_at:atlas_at + atlas_size])).crop((x, y, x + w, y + h))


class Art:
    """The sprites of the zone packs and the shared creatures pack, at the size of the drawing and with the
    tone of the wash."""

    def __init__(self):
        self.boxes = read_boxes()
        self.cboxes = read_creature_boxes()
        self.packs = {}
        self.cache = {}

    def pack(self, zone):
        if zone not in self.packs:
            self.packs[zone] = read_pack(os.path.join(PACKS, zone + ".tpk"))
        return self.packs[zone]

    def frame(self, zone, name):
        data, entries = self.pack(zone)
        if name not in entries:
            data, entries = self.pack("creatures")
        return sprite_image(data, entries, name)

    def box(self, zone, name, scale=1.0):
        self.pack(zone)
        w, h, ax, ay = self.boxes[zone][name]
        return w * scale, h * scale, ax * scale, ay * scale

    def cbox(self, name, scale=1.0):
        w, h, ax, ay = self.cboxes[name]
        return w * scale, h * scale, ax * scale, ay * scale

    def sprite(self, zone, name, tone=0, scale=1.0):
        key = (zone, name, tone, scale)
        if key in self.cache:
            return self.cache[key]
        frame = self.frame(zone, name)
        grey = frame.convert("L")
        mask = frame.getchannel("A")
        size = (round(frame.width * SUPERSAMPLE * scale), round(frame.height * SUPERSAMPLE * scale))
        if scale == 1.0:
            grey = grey.resize(size, Image.NEAREST)
            mask = mask.resize(size, Image.NEAREST)
        else:
            # **A sprite is two tones and not a photograph**: it is enlarged and its edges are kept in the
            # greys the wash has, so the outline is the same weight all the way round.
            grey = grey.resize(size, Image.LANCZOS)
            mask = mask.resize(size, Image.LANCZOS)
        if tone:
            grey = grey.point(lambda v: 255 - int((255 - v) * (255 - tone) / 255))
        self.cache[key] = (grey, mask)
        return self.cache[key]


def cell(t, d):
    """The screen point of a cell: `t` is the sum of its row and column, `d` their difference."""
    return ORIGIN_X + d * STEP_X, t * STEP_Y


def grid_of(t, d):
    return (t - d) / 2, (t + d) / 2


def path_name(t, d, cells):
    """The tile of a path cell: the directions in which the lane goes on."""
    parts = []
    if (t - 1, d + 1) in cells:
        parts.append("ne")
    if (t + 1, d + 1) in cells:
        parts.append("se")
    if (t + 1, d - 1) in cells:
        parts.append("sw")
    if (t - 1, d - 1) in cells:
        parts.append("nw")
    return "path_isolated" if not parts else "path_" + "_".join(parts)


class Splash:
    """The town: the cells of the ground and what stands on them."""

    def __init__(self, art):
        self.art = art
        self.ground = {}
        self.items = []
        self.canvas = Image.new("L", (WIDTH * SUPERSAMPLE, HEIGHT * SUPERSAMPLE), PAPER)

    def floor(self, t, d, name, tone, zone="forest"):
        self.ground[(t, d)] = (name, zone, tone)

    def prop(self, t, d, name, zone="forest", tone=0, shadow=None, dy=None, rank=40, ox=0, oy=0,
             scale=1.0):
        box = self.art.box(zone, name, scale)
        x, y = cell(t, d)
        self.items.append({"zone": zone, "name": name, "tone": tone, "scale": scale, "x": x + ox,
                           "y": y + oy, "wy": y, "wx": x, "rank": rank, "shadow": shadow,
                           "dy": (box[1] - box[3]) if dy is None else dy})

    def wall(self, t, d, name, zone="forest", tone=0, shadow=None, rank=10, ox=0, front=False):
        """A wall of the game: the back faces sort half a step behind the cell they stand on, the front
        ones half a step ahead."""
        dy = STEP_Y // 2 if front else -STEP_Y // 2
        self.prop(t, d, name, zone=zone, tone=tone, shadow=shadow, dy=dy, rank=rank, ox=ox)

    def char(self, t, d, frame, zone="forest", tone=0, shadow=9, scale=1.0):
        x, y = cell(t, d)
        self.items.append({"zone": zone, "name": frame, "tone": tone, "scale": scale, "x": x, "y": y,
                           "wy": y, "wx": x, "rank": 100, "shadow": shadow, "dy": 6 * scale, "char": True})

    def back_walls(self, block, zone="castle", gate=None, shadow=12):
        """The far walls of a block of cells —the cutaway of a building— and its gate where one is asked."""
        rows, cols = block
        cells = {(r, c) for r in rows for c in cols}
        for (r, c) in sorted(cells):
            t, d = r + c, c - r
            up, left = (r - 1, c) in cells, (r, c - 1) in cells
            if not up and not left:
                self.wall(t, d, "wall_corner", zone=zone, shadow=shadow)
            else:
                if not up and gate != (r, c):
                    self.wall(t, d, "wall_ne", zone=zone, shadow=shadow)
                if not left and gate != (r, c):
                    self.wall(t, d, "wall_nw", zone=zone, shadow=shadow)
        if gate:
            t, d = gate[0] + gate[1], gate[1] - gate[0]
            self.wall(t, d, "wood_gate_ne", zone=zone, shadow=shadow, rank=11)
            self.wall(t, d, "wood_gate_nw", zone=zone, shadow=shadow, rank=11)

    def room(self, rows, cols, zone, floor, door=None, front=False, shadow=12):
        """A block of the town built the way the generator builds a room: the floor of every cell and the
        walls of its border, the far ones open to the eye and the door where one is asked."""
        cells = {(r, c) for r in rows for c in cols}
        for (r, c) in sorted(cells):
            self.floor(r + c, c - r, floor, TONE.get(floor, TONE["cobble"]), zone=zone)
        self.walls(cells, zone=zone, door=door, front=front, shadow=shadow)

    def walls(self, cells, zone="forest", door=None, front=False, shadow=12):
        for (r, c) in sorted(cells):
            t, d = r + c, c - r
            up, left = (r - 1, c) in cells, (r, c - 1) in cells
            if not up and not left:
                self.wall(t, d, "wall_corner", zone=zone, shadow=shadow)
            else:
                if not up:
                    self.wall(t, d, "door_open_ne" if door == (r, c, "ne") else "wall_ne", zone=zone,
                              shadow=shadow)
                if not left:
                    self.wall(t, d, "door_open_nw" if door == (r, c, "nw") else "wall_nw", zone=zone,
                              shadow=shadow)
            if front:
                if (r, c + 1) not in cells:
                    self.wall(t, d, "wall_se", zone=zone, shadow=shadow, rank=110, front=True)
                if (r + 1, c) not in cells:
                    self.wall(t, d, "wall_sw", zone=zone, shadow=shadow, rank=110, front=True)

    def ground_layer(self):
        cells = [(t, d) for t in range(0, 31) for d in range(-4, 6) if (d - t) % 2 == 0]
        for (t, d) in cells:
            self.floor(t, d, "floor_grass", TONE["grass"])
        court = {(r, c) for r in range(3, 6) for c in range(4, 7)}
        self.room(range(3, 6), range(4, 7), "castle", "floor_cobble")
        # the square and the street: cobbles between the castle and the houses and down to the gardens
        for (t, d) in cells:
            where = grid_of(t, d)
            if where in court:
                continue
            if 12 <= t <= 22 and 0 <= d <= 4:
                self.floor(t, d, "floor_cobble", TONE["cobble"])
            elif 11 <= t <= 30 and -1 <= d <= 1:
                self.floor(t, d, "floor_cobble", TONE["cobble"])
        # the plots of the garden, the same the generator paints in a farm
        for (t, d) in cells:
            where = grid_of(t, d)
            r, c = where
            if 15 <= r <= 17 and 8 <= c <= 10:
                name = "floor_crops_ne_sw" if (r + c) % 2 == 0 else "floor_plowed_nw_se"
                self.floor(t, d, name, TONE["crops" if "crops" in name else "plowed"])

    def woods(self):
        for t, d, name, tone in [
            (0, -2, "tree_oak", 60), (1, -3, "tree_birch", 60), (2, -2, "tree_pine", 50), (3, -3, "tree_oak", 40),
            (4, -2, "tree_birch", 30), (5, -3, "tree_oak", 20), (6, -2, "bush", 20), (7, -3, "tree_birch", 20),
            (0, 2, "tree_oak", 60), (1, 3, "tree_birch", 60), (2, 4, "tree_pine", 50), (3, 3, "tree_oak", 40),
            (4, 4, "bush", 30), (5, 3, "tree_oak", 20), (6, 4, "tree_pine", 20), (7, 3, "bush", 20),
            (1, -1, "bush", 40), (8, -3, "bush", 30), (9, 3, "tree_birch", 30), (10, 4, "bush", 30),
            (29, 3, "tree_oak", 20), (30, -3, "bush", 20), (27, 4, "tree_pine", 20),
        ]:
            self.prop(t, d, name, tone=tone, shadow=18)

    def castle(self):
        self.walls({(r, c) for r in range(3, 6) for c in range(4, 7)}, zone="castle", door=(4, 4, "nw"))
        self.wall(4 + 4, 4 - 4, "wood_gate_ne", zone="castle", rank=11)
        self.wall(4 + 4, 4 - 4, "wood_gate_nw", zone="castle", rank=11)
        self.prop(10.2, 2.4, "weapon_rack_ne", zone="castle", shadow=8)
        self.prop(11.0, 1.4, "armor_stand", zone="castle", shadow=8)
        self.prop(9.6, 3.0, "training_dummy_se", zone="castle", shadow=8)
        self.wall(9.0, 3.0, "banner_ne", zone="castle", rank=12)
        self.wall(9.0, -1.0, "banner_nw", zone="castle", rank=12)
        self.wall(8.0, 2.0, "torch_ne", zone="castle", rank=12)
        self.wall(8.0, 0.0, "torch_ne", zone="castle", rank=12, ox=-STEP_X)
        for (r, c) in [(4, 4), (4, 5), (5, 4), (5, 5)]:
            self.char(r + c, c - r, "npc_town_guard_idle_se_0")
        self.char(10.6, 3.4, "gargoyle_idle_sw_0", zone="castle", scale=1.1)

    def houses(self):
        # the house of the village: brick of the forest pack, a door and the furniture of a house of the game
        self.room(range(8, 10), range(7, 9), "forest", "floor_wood", door=(9, 7, "nw"))
        self.prop(14.6, -1.4, "table", zone="feast", shadow=10)
        self.prop(15.6, -1.0, "stool", zone="feast", shadow=6)
        self.prop(15.2, -0.2, "chest", zone="feast", shadow=8)
        self.prop(14.2, -0.6, "barrel", zone="feast", shadow=6)
        self.char(16.0, -1.6, "npc_farmwoman_walk_nw_0")

    def tavern(self):
        self.room(range(12, 14), range(11, 13), "feast", "floor_wood", door=(13, 11, "nw"))
        self.prop(23.4, -1.0, "table", zone="feast", shadow=10)
        self.prop(24.4, -0.8, "bench", zone="feast", shadow=8)
        self.prop(25.0, -1.8, "table", zone="feast", shadow=10)
        self.prop(23.0, -2.0, "barrel", zone="feast", shadow=6)
        self.char(24.6, -2.2, "npc_tavern_keeper_idle_se_0")

    def kitchen(self):
        self.room(range(10, 12), range(12, 14), "kitchen", "floor_brick", door=(11, 12, "nw"))
        self.prop(22.6, 1.6, "table", zone="kitchen", shadow=10)
        self.prop(23.6, 1.2, "crate_stack", zone="kitchen", shadow=8)
        self.prop(24.4, 1.6, "barrel", zone="kitchen", shadow=6)
        self.prop(23.2, 2.4, "sack", zone="kitchen", shadow=4)
        self.char(23.8, 0.6, "npc_carpenter_walk_se_0")

    def square(self):
        self.char(16.4, 1.6, "knight_idle_se")
        self.prop(13.0, 1.8, "castle_floor_basin", zone="castle", shadow=12, scale=1.8)
        self.prop(15.0, 3.0, "stall", zone="feast", shadow=26)
        self.prop(16.2, 3.2, "barrel", zone="feast", shadow=7)
        self.prop(14.0, 2.8, "crate", zone="feast", shadow=7)
        for t, d, frame in [
            (16.0, 0.4, "npc_merchant_idle_sw_0"),
            (16.8, 2.6, "npc_nobleman_idle_se_0"),
            (17.6, 1.2, "npc_monk_walk_sw_0"),
            (17.2, 0.4, "npc_dog_walk_se_0"),
        ]:
            self.char(t, d, frame)
        self.prop(18.6, 2.6, "cart", shadow=14)

    def garden(self):
        for t, d, facing in [(24.6, 0.6, "se"), (25.4, 0.2, "sw"), (26.2, 0.8, "se")]:
            self.char(t, d, "npc_sheep_idle_%s_0" % facing)
        self.char(25.0, 1.8, "npc_farmer_walk_se_0")
        self.char(27.0, 1.2, "npc_gardener_idle_se_0")
        self.prop(24.0, 0.2, "hay_bale", shadow=8)
        self.char(27.6, 2.6, "npc_horse_walk_se_0", scale=HORSE_SCALE)
        self.char(28.8, 3.6, "npc_horse_idle_sw_0", scale=HORSE_SCALE)
        self.prop(28.4, 0.6, "signpost", shadow=6)

    def monsters(self):
        for t, d, frame, zone in [
            (24.6, -2.6, "wraith_idle_se_0", "abbey"),
            (26.0, -2.0, "wraith_walk_nw_0", "abbey"),
            (27.4, -2.4, "skeleton_sword_attack_se_0", "forest"),
        ]:
            self.char(t, d, frame, zone=zone)

    def shadows(self):
        mask = Image.new("L", self.canvas.size, 0)
        draw = ImageDraw.Draw(mask)
        for it in self.items:
            r = it["shadow"]
            if not r:
                continue
            cx, cy = it["wx"] * SUPERSAMPLE, (it["wy"] + 2) * SUPERSAMPLE
            rx, ry = r * SUPERSAMPLE, r * SUPERSAMPLE / 2
            draw.ellipse([cx - rx, cy - ry, cx + rx, cy + ry], fill=255)
        mask = mask.filter(ImageFilter.GaussianBlur(radius=5 * SUPERSAMPLE))
        dark = mask.point(lambda v: 255 - int(v * SHADOW))
        return ImageChops.multiply(self.canvas, dark)

    def paint(self):
        for (t, d), (name, zone, tone) in sorted(self.ground.items()):
            x, y = cell(t, d)
            box = self.art.box(zone, name)
            grey, mask = self.art.sprite(zone, name, tone)
            self.canvas.paste(grey, (int((x - box[2]) * SUPERSAMPLE), int((y - box[3]) * SUPERSAMPLE)), mask)
        self.canvas = self.shadows()
        for it in sorted(self.items, key=lambda i: (i["wy"] + i["dy"], i["wx"], i["rank"])):
            scale = it.get("scale", 1.0)
            grey, mask = self.art.sprite(it["zone"], it["name"], it["tone"], scale)
            if it.get("char"):
                # **A pixel of white silhouette**: the figure cut out of what is behind it, no more than the
                # one column the eye needs to read it over the cobbles and the grass.
                box = self.art.cbox(it["name"], scale)
                cut = Image.new("L", grey.size, 0)
                cut.paste(PAPER, (0, 0), mask)
                halo = cut.filter(ImageFilter.MaxFilter(2 * SUPERSAMPLE + 1))
                self.canvas.paste(Image.new("L", grey.size, PAPER),
                                  (int((it["x"] - box[2]) * SUPERSAMPLE),
                                   int((it["y"] - box[3]) * SUPERSAMPLE)), halo)
                self.canvas.paste(grey, (int((it["x"] - box[2]) * SUPERSAMPLE),
                                         int((it["y"] - box[3]) * SUPERSAMPLE)), mask)
            else:
                box = self.art.box(it["zone"], it["name"], scale)
                self.canvas.paste(grey, (int(it["x"] * SUPERSAMPLE - box[2] * SUPERSAMPLE),
                                         int(it["y"] * SUPERSAMPLE - box[3] * SUPERSAMPLE)), mask)
        return self.canvas.resize((WIDTH, HEIGHT), Image.LANCZOS)


def mist(image):
    """The bottom of the picture clears into the paper: the foot of the system is written there."""
    band = Image.new("L", (1, HEIGHT))
    for y in range(HEIGHT):
        t = min(1.0, max(0.0, (y - 890) / 70.0))
        band.putpixel((0, y), int(255 * t ** 1.6 * 0.96))
    mask = band.resize((WIDTH, HEIGHT))
    corner = Image.new("L", (WIDTH // 4, HEIGHT // 4))
    for y in range(HEIGHT // 4):
        for x in range(WIDTH // 4):
            d = ((x * 4 - 434) / 210.0) ** 2 + ((y * 4 - 940) / 64.0) ** 2
            corner.putpixel((x, y), int(255 * max(0.0, 1.0 - d) ** 0.8 * 0.98))
    mask = ImageChops.lighter(mask, corner.resize((WIDTH, HEIGHT), Image.BILINEAR))
    return Image.composite(Image.new("L", image.size, PAPER), image, mask)


def title(image):
    """The name of the game, drawn with its own white rim so it reads over the wood."""
    art = Image.open(TITLE).convert("RGBA")
    height = round(TITLE_W * art.height / art.width)
    art = art.resize((TITLE_W, height), Image.LANCZOS)
    paper = Image.new("RGB", art.size, (PAPER, PAPER, PAPER))
    paper.paste(art, (0, 0), art)
    image.paste(paper.convert("L"), ((WIDTH - TITLE_W) // 2, TITLE_Y), art.getchannel("A"))
    return image


def to_levels(image):
    """The sixteen greys of the panel, with the ordered dither the decoder would have laid on it."""
    out = bytearray(image.tobytes())
    row_bytes = image.width
    for y in range(image.height):
        table = BAYER[y & 3]
        at = y * row_bytes
        for x in range(row_bytes):
            level = (out[at + x] * 15 + table[x & 3] * 16) // 255
            out[at + x] = 255 if level > 15 else level * 17
    return Image.frombytes("L", image.size, bytes(out))


def splash():
    """The whole glass: the town, its castle and its meadow, and the name over the wood."""
    scene = Splash(Art())
    scene.ground_layer()
    scene.woods()
    scene.castle()
    scene.houses()
    scene.tavern()
    scene.kitchen()
    scene.square()
    scene.garden()
    scene.monsters()
    return to_levels(title(mist(scene.paint())))


def cut_surround(art):
    """The drawing is a rounded square with the black cloth of its back around it, and that cloth is not the icon.

    Per row the tile is the span from the first to the last bright pixel of the bevelled frame, so the four
    corners and the few pixels over the edge come out transparent and the paper is what is seen behind the round.
    """
    grey = art.convert("L")
    width, height = grey.size
    lit = grey.point(lambda v: 255 if v >= FRAME_MIN else 0)
    ink = grey.convert("RGBA")
    tile = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    for y in range(height):
        row = lit.crop((0, y, width, y + 1)).tobytes()
        first = row.find(b"\xff")
        if first < 0:
            continue
        last = row.rfind(b"\xff")
        tile.paste(ink.crop((first, y, last + 1, y + 1)), (first, y))
    return tile


def icon_master():
    """The drawing of `res/source/icon.png`, its black surround off, fitted to the square of the master."""
    tile = cut_surround(Image.open(DRAWING))
    paper = Image.new("RGBA", tile.size, (PAPER, PAPER, PAPER, 255))
    grey = Image.alpha_composite(paper, tile).convert("L")
    if grey.size != (MASTER_SIZE, MASTER_SIZE):
        grey = grey.resize((MASTER_SIZE, MASTER_SIZE), Image.LANCZOS)
    return grey


def save(image, path):
    image.save(path, format="PNG", optimize=True)
    print("%s  %d x %d  %d B" % (os.path.relpath(path, ROOT), image.width, image.height,
                                 os.path.getsize(path)))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--only", choices=("icon", "splash"), default=None)
    args = parser.parse_args()
    if args.only in (None, "icon"):
        save(icon_master(), MASTER)
    if args.only in (None, "splash"):
        save(splash(), SPLASH)


if __name__ == "__main__":
    main()
