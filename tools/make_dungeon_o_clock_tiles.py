#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/make_dungeon_o_clock_tiles.py
# =============================================================================
#  Cuts the scale-checked v3 atlases (dungeon_base_eink_v3, dungeon_props_eink_v3,
#  outdoor_eink_v3_detailed and castle_decor_eink_v3) into the transparent sprites
#  the app reads. Every tile is its atlas frame at the normal display scale 2
#  (1x is the consistent v3 scale standard), cropped to its own rectangle and
#  anchored at cell_pivot_px * 2: there is no 128 x 160 box because buildings,
#  mountains and rugs are multi-tile at the true scale. The frame sizes and
#  anchors go to `tile_anchors.lua`, which the app decodes to place each tile.
#  The knight poses come from knight_eink_v3_scale_checked: body plus a heater
#  shield in the left hand and a longsword in the right hand, for the four
#  walking directions the grid uses. Neutral townsfolk come from
#  peaceful_npcs_eink_v3_redrawn_scale_checked, the mobile ones with their walk
#  poses and the still ones with their idle pose. The sprites are written into
#  one 2-bit RLE pack (`res/tiles/tiles.tpk`, format TPK2 with RLE2 frames), not
#  as hundreds of PNGs: a PNG per sprite does not fit in the flash because every
#  file costs a filesystem block, and the pack must stay under the 512 KiB
#  preload ceiling of the kernel. Every source frame the app uses is extracted.
#
#  Usage:
#     tools/make_dungeon_o_clock_tiles.py
#     tools/make_icon.py --png apps/dungeon_o_clock/res/icon-source.png \
#                        --out apps/dungeon_o_clock/res/icon.png
#
#  Needs Pillow.
# =============================================================================

import argparse
import json
import os
import struct

try:
    from PIL import Image, ImageChops, ImageDraw
except ImportError:
    raise SystemExit("Pillow is needed:  pip install Pillow")

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = os.path.join(ROOT, "apps", "dungeon_o_clock")
SOURCE = os.path.join(APP, "res", "source")
OUT = os.path.join(APP, "res", "tiles")

ATLAS_SUFFIX = "_scale_checked"
SCALE = 2
TILE_W, TILE_H = 64 * SCALE, 80 * SCALE
TILE_X, TILE_Y = 32 * SCALE, 64 * SCALE
CHAR_W, CHAR_H = 120 * SCALE, 90 * SCALE
CHAR_X, CHAR_Y = 60 * SCALE, 64 * SCALE
THRESHOLD = 150
ANCHOR_BASE = 1024
ANCHOR_BIAS = 512
PACK_PRELOAD_LIMIT = 512 << 10

KNIGHT_DIRECTIONS = ("se", "sw", "ne", "nw")
KNIGHT_LOADOUT = {"left": "heater_shield", "right": "longsword"}
SKELETON_VARIANTS = ("skeleton_unarmed", "skeleton_sword", "skeleton_axe")
SKELETON_ACTIONS = ("idle", "walk", "attack", "hit", "death")
# **The neutral townsfolk of the peaceful zones** (peaceful_npcs_eink_v3_redrawn): a
# small cast instead of all 39 characters, because the pack has a 512 KB
# ceiling. The mobile ones carry the idle pose and the two walk frames of each
# grid direction (their patrol routines); the still ones only the south-east
# idle pose, the heading they keep for the whole game.
NPC_MOBILE = ("farmer", "town_guard", "gardener", "horse", "sheep", "dog")
NPC_STILL = ("farmwoman", "merchant", "blacksmith", "monk", "castle_knight", "nobleman", "cat")

V3_FRAMES = [
    # floors
    "floor_slabs_01", "floor_slabs_02", "floor_slabs_03", "floor_mosaic",
    "floor_inlay", "floor_wood", "floor_checker", "floor_rough_01", "floor_rough_02",
    "floor_brick_01", "floor_brick_02", "floor_brick_03", "floor_cracked_01", "floor_grate",
    # architecture
    "wall_straight_edge_ne", "wall_cracked_edge_ne", "wall_reinforced_edge_ne",
    "wall_straight_edge_nw", "wall_cracked_edge_nw", "wall_reinforced_edge_nw",
    "wall_straight_edge_se", "wall_cracked_edge_se", "wall_reinforced_edge_se",
    "wall_straight_edge_sw", "wall_cracked_edge_sw", "wall_reinforced_edge_sw",
    "wall_arch_open_edge_ne", "wall_arch_open_edge_nw",
    "wall_door_open_edge_ne", "wall_door_open_edge_nw",
    "wall_door_barred_edge_ne", "wall_door_barred_edge_nw",
    "wall_corner_edges_ne_nw", "stairs_up_ne_rise_48",
    # rugs
    "rug_bordered_nw_se_10", "rug_striped_nw_se_10",
    "rug_checker_ne_sw_10", "rug_striped_ne_sw_10",
    "rug_straw_nw_se", "rug_straw_ne_sw",
    # wall props for the NE wall
    "banner_heraldic_nw_se", "banner_light_nw_se", "banner_torn_nw_se", "tapestry_lion_nw_se",
    "shield_heraldic_nw_se", "swords_crossed_nw_se", "sconce_triple_candle_nw_se",
    "lantern_wall_nw_se", "torch_wall_sw", "fireplace_stone_nw_se",
    "manacle_rack_nw_se", "shackle_rack_nw_se", "cage_hanging", "chain_hanging", "skull_trophy_nw_se",
    # wall props for the NW wall
    "banner_heraldic_ne_sw", "banner_light_ne_sw", "banner_torn_ne_sw", "tapestry_lion_ne_sw",
    "shield_heraldic_ne_sw", "swords_crossed_ne_sw", "sconce_triple_candle_ne_sw",
    "lantern_wall_ne_sw", "torch_wall_se", "fireplace_stone_ne_sw",
    "manacle_rack_ne_sw", "shackle_rack_ne_sw", "cage_hanging_ne_sw", "chain_hanging_ne_sw",
    "skull_trophy_ne_sw",
    # floor props
    "column_round", "column_fluted", "brazier_round", "brazier_tripod",
    "barrel_single", "barrel_stack", "crate_single", "crate_stack",
    "boxes_stack", "pot_stone", "chest_closed_ne_sw", "chest_open_ne_sw",
    "table_wood_large_nw_se", "table_wood_long_nw_se", "table_wood_small_nw_se",
    "chair_upholstered_sw", "chair_wood_se", "bench_wood_ne_sw", "bench_wood_nw_se", "stool_wood",
    "armor_stand_se", "armor_stand_sw",
    "training_dummy_se", "training_dummy_sw", "polearm_rack_nw_se",
    "shield_rack_nw_se", "spear_rack_nw_se", "target_archery_sw",
    "urn_ornate", "throne_gothic_sw", "altar_candles_nw_se",
    "lectern_open_book_sw", "lectern_open_book_se", "kneeler_chapel_sw",
    "kneeler_chapel_se", "sarcophagus_effigy_ne_sw", "coffin_closed_ne_sw",
    "bookcase_filled_nw_se", "bookcase_filled_ne_sw", "shelf_stocked_nw_se", "shelf_empty_nw_se",
    "cabinet_ne_sw", "bed_wood_ne_sw", "bed_wood_nw_se", "forge_stone_sw", "anvil_ne_sw",
    "bellows_ne_sw", "workbench_nw_se", "grindstone_ne_sw", "handcart_ne_sw",
    "trough_wood_ne_sw", "spinning_wheel_ne_sw",
    "cage_prison_round", "iron_maiden", "pillory_nw_se", "torture_rack_nw_se", "rubble_pile",
    # surface props
    "book_open_ne_sw", "inkwell_quill", "hourglass_wood", "keys_ring",
    "plate_roast_chicken_ne_sw", "goblet_ornate", "candlestick_hand",
    "tankard_wood", "plate_bread_nw_se", "ingots_stack",
    "balance_scale_nw_se", "mortar_pestle_ne_sw", "basket_fruit",
    "books_stack", "scroll_rolled", "sack_small", "coins_pile", "map_unrolled_nw_se",
    "dice_pair", "skull", "bones_pile",
    # new room roles
    "wall_ruined_edge_ne", "wall_ruined_edge_nw", "wall_ruined_edge_se", "wall_ruined_edge_sw",
    "wall_low_edge_ne", "wall_low_edge_nw", "wall_low_edge_se", "wall_low_edge_sw",
    "column_square", "cabinet_nw_se", "shield_rack_ne_sw", "trap_spikes_raised",
    "lever_floor_nw_se", "lever_floor_ne_sw", "loom_wood_nw_se",
    "potion_round", "potion_flat", "bottle_rack_nw_se", "chessboard",
    "mortar_pestle_nw_se", "balance_scale_ne_sw",
    "platform_height_32", "railing_stone_edge_ne", "railing_stone_edge_sw",
    "stairs_up_ne_rise_32", "bridge_stone_nw_se", "bridge_stone_ne_sw",
]

OUTDOOR_FRAMES = [
    # forest ground
    "ground_grass_01", "ground_grass_02", "ground_grass_03", "ground_grass_04",
    "ground_grass_05", "ground_grass_06", "ground_grass_07", "ground_grass_08",
    "ground_dirt_01", "ground_dirt_02", "ground_dirt_03", "ground_dirt_04",
    "ground_wildflowers_01", "ground_wildflowers_02", "ground_wildflowers_03",
    "ground_cobblestone_01", "ground_cobblestone_02", "ground_cobblestone_03", "ground_cobblestone_04",
    "ground_farmland_plowed_ne_sw_01", "ground_farmland_plowed_ne_sw_02",
    "ground_farmland_plowed_nw_se_01", "ground_farmland_plowed_nw_se_02",
    "ground_farmland_crops_ne_sw_01", "ground_farmland_crops_ne_sw_02",
    "ground_farmland_crops_nw_se_01", "ground_farmland_crops_nw_se_02",
    "ground_forest_leaf_litter_01", "ground_forest_leaf_litter_02",
    "ground_forest_leaf_litter_03", "ground_forest_leaf_litter_04",
    "ground_forest_roots_01", "ground_forest_roots_02", "ground_forest_roots_03", "ground_forest_roots_04",
    # forest paths
    "path_dirt_edges_isolated",
    "path_dirt_edges_ne", "path_dirt_edges_se", "path_dirt_edges_sw", "path_dirt_edges_nw",
    "path_dirt_edges_ne_se", "path_dirt_edges_ne_sw", "path_dirt_edges_ne_nw",
    "path_dirt_edges_se_sw", "path_dirt_edges_se_nw", "path_dirt_edges_sw_nw",
    "path_dirt_edges_ne_se_sw", "path_dirt_edges_ne_se_nw", "path_dirt_edges_ne_sw_nw",
    "path_dirt_edges_se_sw_nw", "path_dirt_edges_ne_se_sw_nw",
    # forest props
    "tree_oak_01", "tree_pine_01", "tree_dead_01", "tree_dead_02", "tree_dead_03",
    "tree_stump_01", "tree_stump_02", "tree_stump_03",
    "bush_01", "bush_02", "bush_03", "bush_04", "bush_05",
    "rock_boulder_01", "rock_boulder_02", "rock_boulder_03", "rock_boulder_04",
    "rock_boulder_05", "rock_boulder_06", "rock_boulder_07", "rock_boulder_08",
    "rock_rubble_01", "rock_rubble_02", "rock_rubble_03", "rock_rubble_04",
    "fallen_log_01_nw_se", "fallen_log_02_nw_se", "fallen_log_03_nw_se",
    "fallen_log_01_ne_sw", "fallen_log_02_ne_sw", "fallen_log_03_ne_sw",
    "village_signpost_nw_se", "village_hay_bale_ne_sw", "village_hay_bale_nw_se",
    "well_stone_open", "well_stone_roof_ne_sw", "well_stone_roof_nw_se",
    # forest arches and stairs
    "fence_wood_gate_open_edge_ne", "fence_wood_gate_open_edge_nw",
    "cliff_steps_up_ne_rise_48",
    # new outdoor roles
    "ground_gravel_01", "ground_gravel_02", "ground_gravel_03", "ground_gravel_04",
    "ground_sand_01", "ground_sand_02", "ground_sand_03", "ground_sand_04",
    "tree_oak_02", "tree_oak_03", "tree_birch_01", "tree_birch_02",
    "mountain_peak_01", "mountain_peak_02", "mountain_peak_03",
    "mountain_peak_04", "mountain_peak_05", "mountain_peak_06",
    "cliff_plateau_height_16", "cliff_plateau_height_32",
    "fence_stone_straight_edge_ne", "fence_stone_straight_edge_nw",
    "fence_stone_straight_edge_se", "fence_stone_straight_edge_sw",
    "building_barn_facing_se", "building_chapel_facing_sw",
    "building_cottage_timber_facing_se", "building_farmhouse_facing_sw",
    "building_smithy_facing_sw", "building_tavern_facing_se",
    "village_cart_nw_se", "village_cart_ne_sw",
    "village_lantern_post_01", "village_lantern_post_02", "village_lantern_post_03",
    "village_market_stall_nw_se", "village_market_stall_ne_sw",
    "village_signpost_ne_sw", "village_trough_nw_se", "village_trough_ne_sw",
    "village_woodpile_nw_se", "village_woodpile_ne_sw",
    "river_edges_isolated",
    "river_edges_ne", "river_edges_se", "river_edges_sw", "river_edges_nw",
    "river_edges_ne_se", "river_edges_ne_sw", "river_edges_ne_nw",
    "river_edges_se_sw", "river_edges_se_nw", "river_edges_sw_nw",
    "river_edges_ne_se_sw", "river_edges_ne_se_nw", "river_edges_ne_sw_nw",
    "river_edges_se_sw_nw", "river_edges_ne_se_sw_nw",
]

def ink_only(image):
    """Alpha to transparent, everything opaque to pure ink or paper."""
    grey = image.convert("L")
    alpha = image.getchannel("A")
    out = Image.new("RGBA", image.size, (0, 0, 0, 0))
    gp, ap, op = grey.load(), alpha.load(), out.load()
    for y in range(image.height):
        for x in range(image.width):
            if ap[x, y] < 128:
                continue
            level = 0 if gp[x, y] < THRESHOLD else 255
            op[x, y] = (level, level, level, 255)
    return out


def tile_sprite(sheet, frame):
    """The atlas frame at the display scale, tight, with its cell anchor."""
    rect = frame["frame"]
    pivot = frame["cell_pivot_px"]
    crop = sheet.crop((rect["x"], rect["y"], rect["x"] + rect["w"], rect["y"] + rect["h"]))
    art = ink_only(crop.resize((crop.width * SCALE, crop.height * SCALE), Image.NEAREST))
    return art, pivot["x"] * SCALE, pivot["y"] * SCALE


def fit_scale(frame, sprite_w, sprite_h, anchor_x, anchor_y, limit):
    rect = frame["frame"]
    pivot = frame["cell_pivot_px"]
    scale = float(limit)
    if pivot["x"] > 0:
        scale = min(scale, anchor_x / float(pivot["x"]))
    if rect["w"] - pivot["x"] > 0:
        scale = min(scale, (sprite_w - anchor_x) / float(rect["w"] - pivot["x"]))
    if pivot["y"] > 0:
        scale = min(scale, anchor_y / float(pivot["y"]))
    if rect["h"] - pivot["y"] > 0:
        scale = min(scale, (sprite_h - anchor_y) / float(rect["h"] - pivot["y"]))
    return max(0.05, scale)


def v3_sprite(sheet, frame, name, sprite_w, sprite_h, anchor_x, anchor_y, scale=SCALE):
    rect = frame["frame"]
    pivot = frame["cell_pivot_px"]
    scale = fit_scale(frame, sprite_w, sprite_h, anchor_x, anchor_y, scale)
    crop = sheet.crop((rect["x"], rect["y"], rect["x"] + rect["w"], rect["y"] + rect["h"]))
    for _ in range(5):
        art = ink_only(crop.resize((max(1, int(crop.width * scale)),
                                    max(1, int(crop.height * scale))), Image.NEAREST))
        x = int(round(anchor_x - pivot["x"] * scale))
        y = int(round(anchor_y - pivot["y"] * scale))
        if x >= 0 and y >= 0 and x + art.width <= sprite_w and y + art.height <= sprite_h:
            break
        scale = scale * 0.99
    if x < 0 or y < 0 or x + art.width > sprite_w or y + art.height > sprite_h:
        raise SystemExit("%s does not fit the sprite box: x=%d y=%d w=%d h=%d" %
                         (name, x, y, art.width, art.height))
    out = Image.new("RGBA", (sprite_w, sprite_h), (0, 0, 0, 0))
    out.alpha_composite(art, (x, y))
    return out


def knight_layer(sheet, frame):
    rect = frame["frame"]
    pivot = frame["cell_pivot_px"]
    crop = sheet.crop((rect["x"], rect["y"], rect["x"] + rect["w"], rect["y"] + rect["h"]))
    art = ink_only(crop.resize((crop.width * SCALE, crop.height * SCALE), Image.NEAREST))
    return art, CHAR_X - pivot["x"] * SCALE, CHAR_Y - pivot["y"] * SCALE


def knight_pose(sheet, frames, pose):
    out = Image.new("RGBA", (CHAR_W, CHAR_H), (0, 0, 0, 0))
    layers = [pose["body"]]
    equipment = pose.get("equipment", {})
    for hand in pose.get("equipment_draw_order", ["left", "right"]):
        item = KNIGHT_LOADOUT.get(hand)
        layer = equipment.get(hand, {}).get(item) if item is not None else None
        if layer is not None:
            layers.append(layer)
    for layer in layers:
        art, x, y = knight_layer(sheet, frames[layer])
        if x < 0 or y < 0 or x + art.width > CHAR_W or y + art.height > CHAR_H:
            raise SystemExit("%s does not fit the sprite box: x=%d y=%d w=%d h=%d" %
                             (layer, x, y, art.width, art.height))
        out.alpha_composite(art, (x, y))
    return out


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


def make_stairs_down():
    """A recessed stairwell descending into the floor, in the same tile box as the up stairs."""
    width, height = TILE_W, TILE_H
    cx, cy = TILE_X, TILE_Y
    rx, ry = 48, 24
    opening = [(cx, cy - ry), (cx + rx, cy), (cx, cy + ry), (cx - rx, cy)]
    out = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    draw = ImageDraw.Draw(out)
    draw.polygon(opening, fill=(255, 255, 255, 255))
    draw.polygon([(cx, cy - ry), (cx + rx, cy), (cx + rx - 4, cy), (cx, cy - ry + 6)], fill=(0, 0, 0, 255))
    draw.polygon([(cx, cy - ry), (cx - rx, cy), (cx - rx + 4, cy), (cx, cy - ry + 6)], fill=(0, 0, 0, 255))
    mask = Image.new("L", (width, height), 0)
    ImageDraw.Draw(mask).polygon(opening, fill=255)
    steps = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    step_draw = ImageDraw.Draw(steps)
    for k in range(3):
        lx = cx + (k - 1) * 16
        ly = cy - (k - 1) * 8 + 2
        step_draw.line([(lx - 80, ly - 40), (lx + 80, ly + 40)], fill=(0, 0, 0, 255), width=2)
    layer = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    layer.paste(steps, (0, 0), mask)
    out.alpha_composite(layer)
    draw = ImageDraw.Draw(out)
    draw.line(opening + [opening[0]], fill=(0, 0, 0, 255), width=2)
    return out


def rle2_image(image):
    """A sprite as RLE2: eight-byte header, then 2-bit RLE rows.

    Pixel codes are 0 transparent, 1 ink and 2 paper. A row is 0 (all
    transparent), 1 (same as the previous row) or 2 followed by tokens until
    token 0: token = (code << 6) | run, run 1..63. A trailing transparent run
    is left out because the row ends at its width.
    """
    width, height = image.size
    out = bytearray(b"RLE2") + struct.pack("<HH", width, height)
    source = image.load()
    previous = None
    for y in range(height):
        row = bytearray(width)
        for x in range(width):
            r, g, b, a = source[x, y]
            if a < 128:
                row[x] = 0
            elif r + g + b < 3 * 128:
                row[x] = 1
            else:
                row[x] = 2
        if not any(row):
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
        if runs and runs[-1][0] == 0:
            runs.pop()
        for code, length in runs:
            while length > 0:
                take = 63 if length > 63 else length
                out.append((code << 6) | take)
                length -= take
        out.append(0)
        previous = row
    return bytes(out)


def fnv1a(name):
    value = 2166136261
    for byte in name.encode("ascii"):
        value = ((value ^ byte) * 16777619) & 0xFFFFFFFF
    return value


def pack_sprites(made, path):
    """Write the whole tileset as a TPK2 pack with a hash directory and RLE2 frames.

    TPK2: magic, version u16, count u16, buckets u16, reserved u16,
    directory offset u32; a u16 hash table (entry index + 1); 56-byte
    directory entries (48-byte name, payload offset u32, payload size u32);
    then the RLE2 payloads. The kernel finds a sprite by FNV-1a name hash.
    """
    names = sorted(made)
    if not names or len(names) > 0xFFFF:
        raise SystemExit("the pack needs one to 65535 sprites")
    buckets = 1
    while buckets < len(names) * 2:
        buckets *= 2
    payloads = []
    for name in names:
        if len(name) >= 48 or not name.isascii():
            raise SystemExit("sprite name does not fit the pack directory: %s" % name)
        payloads.append(rle2_image(made[name]))
    directory_offset = 16 + buckets * 2
    data_offset = directory_offset + len(names) * 56
    entries = []
    at = data_offset
    for name, payload in zip(names, payloads):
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
    for payload in payloads:
        out += payload
    if len(out) != at:
        raise SystemExit("pack size mismatch: %d against %d" % (len(out), at))
    with open(path, "wb") as handle:
        handle.write(out)
    return len(out)


def pack_anchor(width, height, ax, ay, name):
    if not (0 < width < ANCHOR_BASE and 0 < height < ANCHOR_BASE):
        raise SystemExit("%s does not fit the anchor encoding: %d x %d" % (name, width, height))
    if not (-ANCHOR_BIAS <= ax < ANCHOR_BIAS and -ANCHOR_BIAS <= ay < ANCHOR_BIAS):
        raise SystemExit("%s has an anchor outside the encoding: %d, %d" % (name, ax, ay))
    return (((ax + ANCHOR_BIAS) * ANCHOR_BASE + (ay + ANCHOR_BIAS)) * ANCHOR_BASE + width) * ANCHOR_BASE + height


def write_anchors(made, anchors, path):
    """Write the tile frame sizes and anchors the app reads, one packed number a sprite."""
    lines = [
        "-- Generated by tools/make_dungeon_o_clock_tiles.py; do not edit.",
        "-- Tile width, height and cell anchor (ax, ay) packed as",
        "-- (((ax + 512) * 1024 + (ay + 512)) * 1024 + width) * 1024 + height.",
        "return {",
    ]
    for name in sorted(anchors):
        art = made[name]
        ax, ay = anchors[name]
        lines.append('  ["%s"] = %d,' % (name, pack_anchor(art.width, art.height, ax, ay, name)))
    lines.append("}")
    with open(path, "w", encoding="ascii", newline="\n") as handle:
        handle.write("\n".join(lines) + "\n")
    return os.path.getsize(path)


def make_icon(made, anchors, path):
    size = 448
    icon = Image.new("RGBA", (size, size), (255, 255, 255, 255))
    ox, oy = size // 2 - 64, 150
    ratio = 2 // SCALE

    def place(name, row, col):
        cx = ox + 64 * (col - row)
        cy = oy + 32 * (col + row - 2)
        art = made[name]
        if name.startswith(("knight_", "skeleton_")):
            ax, ay = CHAR_X, CHAR_Y
        else:
            ax, ay = anchors[name]
        if ratio != 1:
            art = art.resize((art.width * ratio, art.height * ratio), Image.NEAREST)
        icon.alpha_composite(art, (cx - ax * ratio, cy - ay * ratio))

    for row in range(1, 4):
        for col in range(1, 4):
            place("floor_slabs_01", row, col)
    place("wall_corner_edges_ne_nw", 1, 1)
    place("wall_straight_edge_ne", 1, 2)
    place("wall_straight_edge_ne", 1, 3)
    place("wall_arch_open_edge_nw", 2, 1)
    place("wall_straight_edge_nw", 3, 1)
    place("crate_stack", 3, 2)
    place("knight_idle_se", 2, 2)
    icon.convert("RGB").save(path, "PNG", optimize=True)
    return size


def main():
    parser = argparse.ArgumentParser(description="The dungeon tiles of apps/dungeon_o_clock")
    parser.add_argument("--source", default=SOURCE,
                        help="folder with the *_scale_checked atlas .png/.json pairs")
    parser.add_argument("--out", default=OUT, help="folder for the tile pack")
    parser.add_argument("--anchors", default=os.path.join(APP, "tile_anchors.lua"),
                        help="where to write the generated tile anchors module")
    parser.add_argument("--icon", default=os.path.join(APP, "res", "icon-source.png"),
                        help="where to write the 448 x 448 icon master")
    args = parser.parse_args()

    def atlas(base):
        stem = os.path.join(args.source, base + ATLAS_SUFFIX)
        return json.load(open(stem + ".json", encoding="utf-8")), Image.open(stem + ".png").convert("RGBA")

    base_doc, base_sheet = atlas("dungeon_base_eink_v3")
    props_doc, props_sheet = atlas("dungeon_props_eink_v3")
    outdoor_doc, outdoor_sheet = atlas("outdoor_eink_v3_detailed")
    castle_doc, castle_sheet = atlas("castle_decor_eink_v3")
    base_frames, props_frames = base_doc["frames"], props_doc["frames"]
    outdoor_frames = outdoor_doc["frames"]
    castle_frames = castle_doc["frames"]

    knight_doc, knight_sheet = atlas("knight_eink_v3")
    knight_frames = knight_doc["frames"]
    animations = knight_doc["animations"]

    os.makedirs(args.out, exist_ok=True)
    for stale in os.listdir(args.out):
        if stale.endswith(".png"):
            os.remove(os.path.join(args.out, stale))
    made = {}
    anchors = {}
    for name in V3_FRAMES:
        if name in base_frames:
            sheet, frame = base_sheet, base_frames[name]
        elif name in props_frames:
            sheet, frame = props_sheet, props_frames[name]
        else:
            raise SystemExit("missing frame in the v3 atlases: %s" % name)
        made[name], ax, ay = tile_sprite(sheet, frame)
        anchors[name] = (ax, ay)
    for name in OUTDOOR_FRAMES:
        if name not in outdoor_frames:
            raise SystemExit("missing frame in the outdoor atlas: %s" % name)
        made[name], ax, ay = tile_sprite(outdoor_sheet, outdoor_frames[name])
        anchors[name] = (ax, ay)
    for name in sorted(castle_frames):
        made[name], ax, ay = tile_sprite(castle_sheet, castle_frames[name])
        anchors[name] = (ax, ay)
    for direction in KNIGHT_DIRECTIONS:
        idle = animations["idle"][direction][0]
        made["knight_idle_" + direction] = knight_pose(knight_sheet, knight_frames, idle)
        for action in ("walk", "attack", "hit", "death"):
            for index, pose in enumerate(animations[action][direction]):
                made["knight_%s_%s_%d" % (action, direction, index)] = knight_pose(knight_sheet, knight_frames, pose)

    npc_doc, npc_sheet = atlas("peaceful_npcs_eink_v3_redrawn")
    npc_frames = npc_doc["frames"]
    npc_animations = npc_doc["animations"]
    for character in NPC_MOBILE + NPC_STILL:
        animation = npc_animations[character]
        directions = KNIGHT_DIRECTIONS if character in NPC_MOBILE else ("se",)
        for direction in directions:
            idle = animation["idle"][direction][0]["body"]
            name = "npc_%s_idle_%s_0" % (character, direction)
            made[name] = v3_sprite(npc_sheet, npc_frames[idle], name, CHAR_W, CHAR_H, CHAR_X, CHAR_Y)
            if character not in NPC_MOBILE:
                continue
            for index, pose in enumerate(animation["walk"][direction][:2]):
                walk = pose["body"]
                name = "npc_%s_walk_%s_%d" % (character, direction, index)
                made[name] = v3_sprite(npc_sheet, npc_frames[walk], name, CHAR_W, CHAR_H, CHAR_X, CHAR_Y)

    skeleton_doc, skeleton_sheet = atlas("skeleton_eink_v3")
    skeleton_frames = skeleton_doc["frames"]
    skeleton_animations = skeleton_doc["animations"]
    for variant in SKELETON_VARIANTS:
        for action in SKELETON_ACTIONS:
            for direction in KNIGHT_DIRECTIONS:
                names = skeleton_animations[variant][action][direction]
                for index, frame_name in enumerate(names):
                    made["%s_%s_%s_%d" % (variant, action, direction, index)] = v3_sprite(
                        skeleton_sheet, skeleton_frames[frame_name], frame_name,
                        CHAR_W, CHAR_H, CHAR_X, CHAR_Y)

    made["heart_full"] = make_heart(36, False)
    made["heart_empty"] = make_heart(36, True)
    made["stairs_down_ne_recessed"] = make_stairs_down()
    anchors["stairs_down_ne_recessed"] = (TILE_X, TILE_Y)

    pack_path = os.path.join(args.out, "tiles.tpk")
    packed = pack_sprites(made, pack_path)
    if packed > PACK_PRELOAD_LIMIT:
        raise SystemExit("the pack is %d bytes, over the %d bytes the kernel preloads" %
                         (packed, PACK_PRELOAD_LIMIT))
    print("%d sprites in %s (%d bytes, %d under the 512 KiB preload ceiling)" %
          (len(made), os.path.relpath(pack_path, ROOT), packed, PACK_PRELOAD_LIMIT - packed))
    anchor_bytes = write_anchors(made, anchors, args.anchors)
    print("%s: %d anchors, %d bytes" % (os.path.relpath(args.anchors, ROOT), len(anchors), anchor_bytes))
    size = make_icon(made, anchors, args.icon)
    print("%s: %d x %d, %d bytes" % (os.path.relpath(args.icon, ROOT), size, size,
                                     os.path.getsize(args.icon)))


if __name__ == "__main__":
    main()
