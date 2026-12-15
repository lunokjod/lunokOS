#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/make_dungeon_o_clock_tiles.py
# =============================================================================
#  Cuts the v3 dungeon atlases (dungeon_base_eink_v3 and dungeon_props_eink_v3)
#  into the transparent sprites the app reads. Every sprite shares the same
#  128 x 160 box at the normal display scale, anchored at the cell center, so
#  the app draws all of them at the same place for a cell. The knight poses come from knight_eink_v3: body
#  plus a heater shield in the left hand and a longsword in the right hand,
#  for the four walking directions the grid uses.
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

try:
    from PIL import Image
except ImportError:
    raise SystemExit("Pillow is needed:  pip install Pillow")

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = os.path.join(ROOT, "apps", "dungeon_o_clock")
SOURCE = os.path.join(APP, "res", "source")
OUT = os.path.join(APP, "res", "tiles")

SCALE = 2
TILE_W, TILE_H = 64 * SCALE, 80 * SCALE
TILE_X, TILE_Y = 32 * SCALE, 64 * SCALE
CHAR_W, CHAR_H = 120 * SCALE, 90 * SCALE
CHAR_X, CHAR_Y = 60 * SCALE, 64 * SCALE
THRESHOLD = 150

KNIGHT_DIRECTIONS = ("se", "sw", "ne", "nw")
KNIGHT_LOADOUT = {"left": "heater_shield", "right": "longsword"}
SKELETON_VARIANTS = ("skeleton_unarmed", "skeleton_sword", "skeleton_axe")
SKELETON_ACTIONS = ("idle", "walk", "attack", "hit", "death")

V3_FRAMES = [
    # floors
    "floor_slabs_01", "floor_slabs_03", "floor_mosaic",
    "floor_inlay", "floor_wood", "floor_rough_02", "floor_brick_01",
    # architecture
    "wall_straight_edge_ne", "wall_cracked_edge_ne", "wall_reinforced_edge_ne",
    "wall_straight_edge_nw", "wall_cracked_edge_nw", "wall_reinforced_edge_nw",
    "wall_arch_open_edge_ne", "wall_arch_open_edge_nw",
    "wall_door_open_edge_ne", "wall_door_open_edge_nw",
    "wall_corner_edges_ne_nw", "stairs_up_ne_rise_48",
    # rugs
    "rug_bordered_nw_se_10", "rug_striped_nw_se_10",
    "rug_checker_ne_sw_10", "rug_striped_ne_sw_10",
    # wall props for the NE wall
    "banner_heraldic_nw_se", "banner_light_nw_se", "tapestry_lion_nw_se",
    "shield_heraldic_nw_se", "swords_crossed_nw_se", "sconce_triple_candle_nw_se",
    "lantern_wall_nw_se", "torch_wall_sw", "fireplace_stone_nw_se",
    # wall props for the NW wall
    "banner_heraldic_ne_sw", "banner_light_ne_sw", "tapestry_lion_ne_sw",
    "shield_heraldic_ne_sw", "swords_crossed_ne_sw", "sconce_triple_candle_ne_sw",
    "lantern_wall_ne_sw", "torch_wall_se", "fireplace_stone_ne_sw",
    # floor props
    "column_round", "column_fluted", "brazier_round", "brazier_tripod",
    "barrel_single", "barrel_stack", "crate_single", "crate_stack",
    "boxes_stack", "pot_stone", "chest_closed_ne_sw", "chest_open_ne_sw",
    "table_wood_large_nw_se", "chair_upholstered_sw", "chair_wood_se",
    "bench_wood_ne_sw", "armor_stand_se", "armor_stand_sw",
    "training_dummy_se", "training_dummy_sw", "polearm_rack_nw_se",
    "shield_rack_nw_se", "spear_rack_nw_se", "target_archery_sw",
    "urn_ornate", "throne_gothic_sw", "altar_candles_nw_se",
    "lectern_open_book_sw", "lectern_open_book_se", "kneeler_chapel_sw",
    "kneeler_chapel_se", "sarcophagus_effigy_ne_sw", "coffin_closed_ne_sw",
    "bookcase_filled_nw_se", "bookcase_filled_ne_sw", "shelf_stocked_nw_se",
    "cabinet_ne_sw", "bed_wood_ne_sw", "forge_stone_sw", "anvil_ne_sw",
    "bellows_ne_sw", "workbench_nw_se", "grindstone_ne_sw", "handcart_ne_sw",
    "trough_wood_ne_sw", "spinning_wheel_ne_sw",
    # surface props
    "book_open_ne_sw", "inkwell_quill", "hourglass_wood", "keys_ring",
    "plate_roast_chicken_ne_sw", "goblet_ornate", "candlestick_hand",
    "tankard_wood", "plate_bread_nw_se", "ingots_stack",
    "balance_scale_nw_se", "mortar_pestle_ne_sw", "basket_fruit",
    "books_stack", "scroll_rolled",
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


def v3_sprite(sheet, frame, name, sprite_w, sprite_h, anchor_x, anchor_y):
    rect = frame["frame"]
    pivot = frame["cell_pivot_px"]
    crop = sheet.crop((rect["x"], rect["y"], rect["x"] + rect["w"], rect["y"] + rect["h"]))
    art = ink_only(crop.resize((crop.width * SCALE, crop.height * SCALE), Image.NEAREST))
    x = anchor_x - pivot["x"] * SCALE
    y = anchor_y - pivot["y"] * SCALE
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


def make_icon(made, path):
    size = 448
    icon = Image.new("RGBA", (size, size), (255, 255, 255, 255))
    ox, oy = size // 2 - 64, 150
    ratio = 2 // SCALE

    def place(name, row, col):
        cx = ox + 64 * (col - row)
        cy = oy + 32 * (col + row - 2)
        art = made[name]
        if name.startswith(("knight_", "skeleton_")):
            sw, sh, ax, ay = CHAR_W, CHAR_H, CHAR_X, CHAR_Y
        else:
            sw, sh, ax, ay = TILE_W, TILE_H, TILE_X, TILE_Y
        if ratio != 1:
            art = art.resize((sw * ratio, sh * ratio), Image.NEAREST)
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
                        help="folder with dungeon_base_eink_v3.png/.json and dungeon_props_eink_v3.png/.json")
    parser.add_argument("--out", default=OUT, help="folder for the sprites")
    parser.add_argument("--icon", default=os.path.join(APP, "res", "icon-source.png"),
                        help="where to write the 448 x 448 icon master")
    args = parser.parse_args()

    base_doc = json.load(open(os.path.join(args.source, "dungeon_base_eink_v3.json"), encoding="utf-8"))
    props_doc = json.load(open(os.path.join(args.source, "dungeon_props_eink_v3.json"), encoding="utf-8"))
    base_sheet = Image.open(os.path.join(args.source, "dungeon_base_eink_v3.png")).convert("RGBA")
    props_sheet = Image.open(os.path.join(args.source, "dungeon_props_eink_v3.png")).convert("RGBA")
    base_frames, props_frames = base_doc["frames"], props_doc["frames"]

    knight_doc = json.load(open(os.path.join(args.source, "knight_eink_v3.json"), encoding="utf-8"))
    knight_sheet = Image.open(os.path.join(args.source, "knight_eink_v3.png")).convert("RGBA")
    knight_frames = knight_doc["frames"]
    animations = knight_doc["animations"]

    os.makedirs(args.out, exist_ok=True)
    for stale in os.listdir(args.out):
        if stale.endswith(".png"):
            os.remove(os.path.join(args.out, stale))
    made = {}
    for name in V3_FRAMES:
        if name in base_frames:
            made[name] = v3_sprite(base_sheet, base_frames[name], name, TILE_W, TILE_H, TILE_X, TILE_Y)
        elif name in props_frames:
            made[name] = v3_sprite(props_sheet, props_frames[name], name, TILE_W, TILE_H, TILE_X, TILE_Y)
        else:
            raise SystemExit("missing frame in the v3 atlases: %s" % name)
    for direction in KNIGHT_DIRECTIONS:
        idle = animations["idle"][direction][0]
        made["knight_idle_" + direction] = knight_pose(knight_sheet, knight_frames, idle)
        for action in ("walk", "attack", "hit", "death"):
            for index, pose in enumerate(animations[action][direction]):
                made["knight_%s_%s_%d" % (action, direction, index)] = knight_pose(knight_sheet, knight_frames, pose)

    skeleton_doc = json.load(open(os.path.join(args.source, "skeleton_eink_v3.json"), encoding="utf-8"))
    skeleton_sheet = Image.open(os.path.join(args.source, "skeleton_eink_v3.png")).convert("RGBA")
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

    for name in sorted(made):
        path = os.path.join(args.out, name + ".png")
        made[name].save(path, "PNG", optimize=True)
    print("%d sprites in %s" % (len(made), os.path.relpath(args.out, ROOT)))
    size = make_icon(made, args.icon)
    print("%s: %d x %d, %d bytes" % (os.path.relpath(args.icon, ROOT), size, size,
                                     os.path.getsize(args.icon)))


if __name__ == "__main__":
    main()
