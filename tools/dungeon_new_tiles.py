#!/usr/bin/env python3
# Builds the creatures, items and twelve zone packs from the generated 2x sheets, each sprite with its box in
# the pack (TPK2 version 2).

import math
import os

from PIL import Image, ImageDraw


ZONE_ORDER = ("forest", "castle", "abbey", "catacombs",
              "throne", "feast", "kitchen", "barracks", "stable", "alchemy", "dorm", "courtyard")
ZONE_MONSTERS = {
    "forest": ("wolf", "boar", "giant_spider"),
    "castle": ("living_armor", "gargoyle", "giant_rat"),
    "abbey": ("wraith", "fallen_monk", "cultist"),
    "catacombs": ("zombie", "ghoul", "giant_bat"),
    "throne": ("living_armor", "gargoyle", "cultist"),
    "feast": ("giant_rat", "ghoul", "cultist"),
    "kitchen": ("giant_rat", "ghoul", "giant_bat"),
    "barracks": ("living_armor", "giant_rat", "cultist"),
    "stable": ("giant_rat", "giant_spider", "boar"),
    "alchemy": ("cultist", "wraith", "ghoul"),
    "dorm": ("ghoul", "zombie", "giant_bat"),
    "courtyard": ("giant_spider", "giant_rat", "boar"),
}
MONSTER_TARGET = {
    "wolf": 64, "boar": 64, "giant_spider": 70,
    "living_armor": 84, "gargoyle": 84, "giant_rat": 48,
    "wraith": 84, "fallen_monk": 84, "cultist": 84,
    "zombie": 84, "ghoul": 70, "giant_bat": 48,
    "skeleton_unarmed": 84, "skeleton_sword": 84, "skeleton_axe": 84,
}
SKELETONS = ("skeleton_unarmed", "skeleton_sword", "skeleton_axe")

SLOT_ROWS = {
    "forest": [
        ["grass_a", "grass_b", "grass_c", "grass_d", "wildflower_a", "wildflower_b", "dirt_a", "dirt_b"],
        ["leaf_litter_a", "leaf_litter_b", "roots_a", "roots_b", "cobblestone_a", "cobblestone_b", "gravel", "sand"],
        ["plowed_ne_sw", "plowed_nw_se", "crops_ne_sw", "crops_nw_se", "path_straight", "path_corner", "path_t", "path_cross"],
        ["river_straight", "river_corner", "river_t", "river_cross", "river_bank", "straw_rug", "wall_ne", "wall_nw"],
        ["wall_se", "wall_sw", "wall_corner", "arch_ne", "stone_fence", "wood_gate", "cliff_steps", "plateau_16"],
        ["plateau_32", "bridge_ne_sw", "bridge_nw_se", "railing_ne", "railing_sw", "well_open", "well_roofed", "oak_a"],
        ["oak_b", "pine", "birch", "dead_tree", "stump", "bush_a", "bush_b", "boulder_a"],
        ["boulder_b", "rubble", "fallen_log", "signpost", "hay_bale", "trough", "cart", "cottage"],
    ],
    "castle": [
        ["flagstone_a", "flagstone_b", "flagstone_c", "cobblestone_a", "cobblestone_b", "stone_slab_a", "stone_slab_b", "checker"],
        ["wood_a", "wood_b", "mosaic", "inlay", "dirt", "gravel", "grass", "straw_rug"],
        ["carpet_straight", "carpet_corner", "rug_bordered", "rug_checker", "rug_striped", "royal_runner", "path_straight", "path_corner"],
        ["castle_wall_ne", "castle_wall_nw", "brick_wall_ne", "brick_wall_nw", "wainscot_ne", "wainscot_nw", "wall_corner", "arch_ne"],
        ["door_open", "door_barred", "portcullis", "column_round", "column_fluted", "tapestry", "banner", "shield"],
        ["sconce", "lantern", "torch", "fireplace", "painting", "throne", "table", "bench"],
        ["chair", "chest", "barrel", "crate", "armor_stand", "weapon_rack", "brazier", "candelabra"],
        ["stairs_up", "stairs_down", "platform", "railing_ne", "railing_sw", "oak", "well_roofed", "garden_arch"],
    ],
    "abbey": [
        ["grass_a", "grass_b", "grass_c", "wildflower_a", "wildflower_b", "cobblestone_a", "cobblestone_b", "slab_a"],
        ["slab_b", "plowed_ne_sw", "plowed_nw_se", "crops_ne_sw", "crops_nw_se", "dirt", "gravel", "straw_rug"],
        ["fresco_ne", "fresco_nw", "gothic_ne", "gothic_nw", "royal_ne", "royal_nw", "wainscot_ne", "wainscot_nw"],
        ["carved_ne", "carved_nw", "wall_corner", "arch_ne", "door_open", "column_round", "column_fluted", "tapestry"],
        ["sconce", "lantern", "torch", "banner", "painting", "stairs_up", "stairs_down", "platform"],
        ["railing_ne", "railing_sw", "well_open", "well_roofed", "saint_se", "saint_sw", "saint_ne", "saint_nw"],
        ["oak", "fruit_tree", "herb_a", "herb_b", "bench_a", "bench_b", "handcart", "trough"],
        ["stone_pot", "fruit_basket", "sack", "barrel", "crate", "low_wall", "ruined_wall", "cracked_wall"],
    ],
    "catacombs": [
        ["cracked_floor", "rough_a", "rough_b", "slab_floor", "brick_floor", "wood_floor", "checker_floor", "grate_floor"],
        ["mosaic_floor", "inlay_floor", "grass", "dirt", "gravel", "sand", "leaf_litter", "roots"],
        ["cobblestone", "plowed_bed", "crop_bed", "path_straight", "path_corner", "river_straight", "river_corner", "striped_rug"],
        ["bordered_rug", "checker_rug", "wall_ne", "cracked_wall_nw", "reinforced_wall_se", "ruined_wall_sw", "wall_corner", "door_barred"],
        ["door_open", "arch", "stone_fence", "wood_fence", "cell_bars", "cage", "iron_maiden", "pillory"],
        ["torture_rack", "manacles", "chains", "skull", "bones", "rubble", "dead_tree", "broken_column"],
        ["stairs_down", "stairs_up", "platform", "cliff", "cliff_steps", "railing", "bridge", "coffin"],
        ["sarcophagus", "brazier", "armor_rack", "chest", "coins", "forge", "alchemy_table", "desk"],
    ],
    # **The shared props** of `res/source/prompt_shared.md`: the doors, stairs, railings, columns, lights, trees,
    # wells and odds that every zone sheet otherwise draws again. Where this sheet has a slot, its art wins in
    # every pack (see `build`).
    "shared": [
        ["arch_ne", "door_open", "door_barred", "portcullis", "door_studded", "door_curtain", "wood_gate", "garden_arch"],
        ["stairs_up", "stairs_down", "platform", "steps", "cliff_steps", "bridge", "hatch", "trapdoor"],
        ["railing_ne", "railing_sw", "balustrade_ne", "balustrade_sw", "fence_ne", "fence_nw", "fence_se", "fence_sw"],
        ["column_round", "column_fluted", "column_cracked", "column_royal", "pillar_stone", "pillar_wood", "gate_pillar", "pedestal"],
        ["sconce", "lantern", "torch", "candelabra", "brazier", "brazier_great", "chandelier", "candle_stand"],
        ["oak", "pine", "birch", "tree_dead", "tree_yew", "stump", "bush", "boulder"],
        ["well_open", "well_roofed", "fountain", "fountain_small", "trough", "statue", "sundial", "planter"],
        ["barrel", "crate", "chest", "sack", "basket", "bucket", "urn", "rubble"],
    ],
    # The eight zone sheets of `res/source/prompt_zone_<zone>.md`, waiting for their PNGs. The slot names are the
    # ones each prompt lists: 64 per sheet, the same geometry as the four zones above.
    "throne": [
        ["marble_a", "marble_b", "checker", "slate_dark", "marble_veined", "mosaic_royal", "inlay_royal", "slab_worn"],
        ["rug_runner", "rug_carpet", "rug_bordered", "rug_checker", "rug_round", "rug_striped", "carpet_straight", "carpet_corner"],
        ["wall_ne", "wall_nw", "wall_carved_ne", "wall_carved_nw", "wainscot_ne", "wainscot_nw", "wall_corner", "arch_ne"],
        ["door_open", "door_barred", "portcullis", "column_round", "column_fluted", "column_royal", "tapestry", "banner"],
        ["sconce", "lantern", "torch", "fireplace", "painting", "mirror", "curtain", "shield"],
        ["throne", "dais_step", "statue_king", "statue_queen", "statue_knight", "brazier", "candelabra", "urn"],
        ["table", "chair", "bench", "chest", "crate", "barrel", "lectern", "weapon_rack"],
        ["stairs_up", "stairs_down", "platform", "railing_ne", "railing_sw", "oak", "well_roofed", "garden_arch"],
    ],
    "feast": [
        ["plank_a", "plank_b", "checker", "flagstone", "slab", "mosaic", "inlay", "dirt"],
        ["rug_runner", "rug_carpet", "rug_bordered", "rug_checker", "rug_striped", "rug_round", "carpet_straight", "carpet_corner"],
        ["wall_ne", "wall_nw", "plaster_ne", "plaster_nw", "wainscot_ne", "wainscot_nw", "wall_corner", "arch_ne"],
        ["door_open", "door_barred", "portcullis", "column_round", "column_fluted", "tapestry", "banner", "sideboard"],
        ["sconce", "lantern", "torch", "fireplace", "painting", "curtain", "mirror", "shelves"],
        ["table", "trestle", "chair", "stool", "bench", "barrel", "tun", "cupboard"],
        ["crate", "chest", "sack", "basket", "candelabra", "firewood", "jug", "basin"],
        ["stairs_up", "stairs_down", "platform", "railing_ne", "railing_sw", "oak", "well_roofed", "garden_arch"],
    ],
    "kitchen": [
        ["brick_a", "brick_b", "flagstone", "slab", "cobble", "dirt", "checker", "grate"],
        ["straw_mat", "rug_runner", "rug_checker", "rug_striped", "rug_bordered", "carpet_straight", "carpet_corner", "rug_carpet"],
        ["wall_ne", "wall_nw", "plaster_ne", "plaster_nw", "wainscot_ne", "wainscot_nw", "wall_corner", "arch_ne"],
        ["door_open", "door_barred", "hatch", "column_round", "column_fluted", "pots_rack", "herbs", "shelf_wall"],
        ["sconce", "lantern", "torch", "hearth", "oven", "spit", "sink", "fireplace"],
        ["worktable", "table", "stool", "bench", "barrel", "crate", "sack", "basket"],
        ["tub", "churn", "mortar", "pot", "cheese_rack", "hooks", "firewood", "bucket"],
        ["stairs_up", "stairs_down", "platform", "railing_ne", "railing_sw", "well_open", "well_roofed", "garden_arch"],
    ],
    "barracks": [
        ["plank_a", "plank_b", "flagstone", "slab", "cobble", "dirt", "straw_floor", "checker"],
        ["straw_mat", "rug_runner", "rug_striped", "rug_checker", "rug_bordered", "rug_carpet", "carpet_straight", "carpet_corner"],
        ["wall_ne", "wall_nw", "timber_ne", "timber_nw", "wainscot_ne", "wainscot_nw", "wall_corner", "arch_ne"],
        ["door_open", "door_barred", "portcullis", "column_round", "weapon_rack", "shield", "banner", "armor_stand"],
        ["sconce", "lantern", "torch", "fireplace", "tapestry", "painting", "brazier", "drum"],
        ["bunk_bed", "cot", "table", "stool", "bench", "chest", "footlocker", "pike_stack"],
        ["target", "crate", "barrel", "bucket", "blanket_roll", "satchel", "supply_sacks", "boots"],
        ["stairs_up", "stairs_down", "platform", "railing_ne", "railing_sw", "oak", "well_roofed", "garden_arch"],
    ],
    "stable": [
        ["dirt_a", "dirt_b", "straw_floor", "cobble", "flagstone", "gravel", "plank_a", "mud"],
        ["hay_mat", "straw_mat", "blanket", "rug_runner", "rug_checker", "rug_bordered", "carpet_straight", "carpet_corner"],
        ["wall_ne", "wall_nw", "stone_ne", "stone_nw", "wainscot_ne", "wainscot_nw", "wall_corner", "arch_ne"],
        ["door_open", "door_barred", "stall_divider", "column_round", "hay_rack", "bridle_hook", "banner", "shield"],
        ["lantern", "sconce", "torch", "manger", "saddle_rack", "forks_rack", "water_pump", "fireplace"],
        ["stall_box", "hay_bale", "hay_stack", "cart", "trough", "saddle_post", "feed_bucket", "straw_heap"],
        ["barrel", "crate", "sack", "wagon_wheel", "water_barrel", "grain_bin", "tack_chest", "bucket"],
        ["stairs_up", "stairs_down", "platform", "railing_ne", "railing_sw", "oak", "well_roofed", "garden_arch"],
    ],
    "alchemy": [
        ["brick_a", "tile_a", "tile_b", "slab", "mosaic_circle", "inlay_circle", "wood", "dirt"],
        ["rug_checker", "rug_bordered", "rug_carpet", "rug_round", "rug_striped", "rug_runner", "carpet_straight", "carpet_corner"],
        ["wall_ne", "wall_nw", "wall_carved_ne", "wall_carved_nw", "wainscot_ne", "wainscot_nw", "wall_corner", "arch_ne"],
        ["door_open", "door_barred", "portcullis", "column_round", "shelf_jars", "skull_horned", "herbs", "star_chart"],
        ["sconce", "lantern", "torch", "fireplace", "alembic", "brazier", "retort", "candelabra"],
        ["alchemy_bench", "worktable", "still", "bottle_rack", "cupboard_jars", "stool", "chair", "urn"],
        ["cauldron", "mortar_big", "sack", "crate", "barrel", "crystal_rack", "scales", "books_stack"],
        ["stairs_up", "stairs_down", "platform", "railing_ne", "railing_sw", "oak", "well_open", "garden_arch"],
    ],
    "dorm": [
        ["plank_a", "plank_b", "weave", "flagstone", "slab", "tile_red", "carpet_floor", "checker"],
        ["rug_round", "rug_carpet", "rug_bordered", "rug_checker", "rug_striped", "rug_runner", "carpet_straight", "carpet_corner"],
        ["wall_ne", "wall_nw", "cloth_ne", "cloth_nw", "wainscot_ne", "wainscot_nw", "wall_corner", "arch_ne"],
        ["door_open", "door_barred", "curtain_door", "column_round", "curtain", "tapestry", "mirror", "screen"],
        ["sconce", "lantern", "torch", "fireplace", "painting", "shelf_wall", "chest_open", "shelf_linen"],
        ["bed_four_poster", "bed_single", "cot", "cradle", "chest", "wardrobe", "washstand", "bedside_table"],
        ["footstool", "clothes_rack", "trunk", "basket", "jug", "candle_stand", "small_table", "dresser"],
        ["stairs_up", "stairs_down", "platform", "railing_ne", "railing_sw", "oak", "well_roofed", "garden_arch"],
    ],
    "courtyard": [
        ["grass_a", "grass_b", "gravel_a", "gravel_b", "cobble", "slab", "kerb", "earth"],
        ["path_straight", "path_corner", "path_t", "path_cross", "parterre_a", "parterre_b", "flower_bed", "herb_bed"],
        ["water_a", "water_b", "water_edge", "bridge_arc", "step_stone", "moss", "paving_a", "paving_b"],
        ["hedge_ne", "hedge_nw", "wall_stone_ne", "wall_stone_nw", "low_wall_ne", "low_wall_nw", "wall_corner", "arch_ne"],
        ["door_open", "wood_gate", "railing_ne", "railing_sw", "balustrade_ne", "balustrade_sw", "column_round", "urn"],
        ["fountain", "fountain_small", "well_open", "well_roofed", "bench_stone", "statue", "sundial", "topiary"],
        ["hedge_low", "flower_pot", "planter", "trellis", "tree_oak", "tree_yew", "bush", "wheelbarrow"],
        ["stairs_up", "stairs_down", "platform", "steps", "garden_arch", "bridge", "gate_pillar", "tree_bare"],
    ],
}

SLOT_POS = {}
for _zone, _rows in SLOT_ROWS.items():
    _pos = {}
    for _r, _row in enumerate(_rows, 1):
        for _c, _name in enumerate(_row, 1):
            if _name in _pos:
                raise SystemExit("duplicate slot %s %s" % (_zone, _name))
            _pos[_name] = (_r, _c)
    if len(_pos) != 64:
        raise SystemExit("%s needs 64 tile slots, got %d" % (_zone, len(_pos)))
    SLOT_POS[_zone] = _pos

# **The two furnishing sheets** (prompt_furnish_table.md and prompt_furnish_room.md) are shared by the four
# zones: each prop is its own category with its own art, and its box is the size its prompt asked for.
# **A `None` is a slot of the sheet that no room places** (an alternate facing of a prop that is packed, or a
# table piece the layouts never ask for): the slot keeps its place in the eight by eight grid, it is not cut and
# not packed, and the name is gone from the anchors, the packs and the passable list of `roles.lua`.
FURNISH_SLOTS = {
    "prompt_furnish_table": [
        ("castle_table_roast_nw_se", 38, 22), None,
        ("castle_table_bread_nw_se", 36, 22), None,
        ("castle_table_cheese_nw_se", 36, 26), None,
        None, None,
        ("castle_table_silver_plate", 26, 14), None,
        None, None,
        None, None,
        ("castle_table_fruit_basket", 36, 32), None,
        None, ("plate_bread_nw_se", 26, 18),
        None, ("castle_table_goblet", 14, 22),
        ("goblet_ornate", 14, 20), ("tankard_wood", 24, 20),
        ("castle_table_candelabra_nw_se", 24, 46), None,
        ("castle_table_flower_vase_roses", 16, 40), None,
        None, None,
        ("castle_table_urn", 16, 24), None,
        None, None,
        None, None,
        None, None,
        None, None,
        None, None,
        None, ("castle_table_spice_jar", 12, 18),
        None, None,
        ("castle_table_perfume", 12, 18), ("castle_table_crown", 24, 22),
        ("castle_table_jewel_box_nw_se", 36, 30), None,
        ("castle_table_book_illuminated_nw_se", 44, 24),
        None,
        ("castle_table_sealed_letter_nw_se", 36, 18),
        None,
        ("book_open_ne_sw", 40, 22), ("books_stack", 36, 30),
        ("scroll_rolled", 28, 18), ("inkwell_quill", 20, 24),
        ("hourglass_wood", 24, 30), ("map_unrolled_nw_se", 40, 20),
        ("chessboard", 48, 28), ("castle_table_chess_set_nw_se", 52, 30),
        None, ("dice_pair", 12, 14),
        ("keys_ring", 26, 16), ("castle_floor_basin", 52, 34),
    ],
    "prompt_furnish_room": [
        ("bookcase_filled_nw_se", 60, 100), ("bookcase_filled_ne_sw", 60, 100),
        ("castle_bookcase_carved_facing_sw", 96, 122), ("castle_bookcase_carved_facing_se", 96, 122),
        ("castle_bookcase_carved_facing_ne", 96, 122), ("castle_bookcase_carved_facing_nw", 96, 122),
        ("shelf_stocked_nw_se", 60, 100), ("shelf_empty_nw_se", 60, 100),
        ("castle_display_cabinet_facing_sw", 96, 120), ("castle_display_cabinet_facing_se", 96, 120),
        ("cabinet_nw_se", 60, 100), ("cabinet_ne_sw", 60, 100),
        ("castle_sideboard_facing_sw", 120, 102), ("castle_sideboard_facing_se", 120, 102),
        ("castle_armoire_facing_sw", 100, 124), ("castle_armoire_facing_se", 100, 124),
        ("castle_wardrobe_facing_sw", 96, 122), ("castle_wardrobe_facing_se", 96, 122),
        None, ("castle_gothic_wardrobe_facing_se", 100, 124),
        ("castle_chest_of_drawers_facing_sw", 92, 88), ("castle_chest_of_drawers_facing_se", 92, 88),
        ("castle_linen_cupboard_facing_sw", 88, 108), ("castle_linen_cupboard_facing_se", 88, 108),
        ("castle_bed_four_poster_facing_sw", 132, 140), ("castle_bed_four_poster_facing_se", 132, 140),
        None, None,
        ("bed_wood_ne_sw", 156, 124), ("bed_wood_nw_se", 156, 138),
        ("stool_wood", 40, 42), ("coffin_closed_ne_sw", 130, 92),
        ("altar_candles_nw_se", 84, 106), ("lectern_open_book_sw", 56, 80),
        None, ("kneeler_chapel_sw", 40, 70),
        ("kneeler_chapel_se", 40, 70), ("sarcophagus_effigy_ne_sw", 160, 108),
        ("castle_statue_saint_facing_sw", 88, 126), ("castle_statue_saint_facing_se", 88, 126),
        ("castle_statue_knight_facing_sw", 88, 118), ("castle_statue_knight_facing_se", 88, 118),
        ("castle_statue_king_facing_se", 88, 132), ("castle_statue_queen_facing_sw", 88, 130),
        ("castle_statue_lion_facing_sw", 88, 92), ("castle_statue_lion_facing_se", 88, 102),
        ("castle_statue_bust_facing_sw", 48, 72), None,
        ("anvil_ne_sw", 54, 52), ("bellows_ne_sw", 52, 58),
        ("forge_stone_sw", 84, 122), ("workbench_nw_se", 92, 88),
        ("grindstone_ne_sw", 52, 74), ("training_dummy_sw", 64, 100),
        ("training_dummy_se", 64, 100), ("target_archery_sw", 44, 82),
        ("potion_flat", 28, 22), ("potion_round", 22, 24),
        ("bottle_rack_nw_se", 40, 32), ("pot_stone", 36, 42),
        None, ("castle_floor_urn", 36, 54),
        ("balance_scale_nw_se", 36, 30), ("mortar_pestle_ne_sw", 28, 28),
    ],
}
FURNISH_BOX = dict((slot[0], (slot[1], slot[2])) for slots in FURNISH_SLOTS.values()
                   for slot in slots if slot is not None)

# The dorm table slot is a small 56x56 table, while the shared table box follows the 84x84 long tables of the
# other zone sheets.
CAT_BOX_BY_ZONE = {
    "dorm": {"table": (56, 56, 28, 42)},
    "feast": {"table": (84, 91, 42, 70)},
    "abbey": {"chair": (48, 68, 24, 57)},
}

# **The two item sheets** (prompt_items_player.md and prompt_items_quest.md): the small carry items and the
# mission and story objects, one shared `items.tpk` for every zone because the drawer and the floor pickups
# are the same in all twelve.
ITEMS_SLOTS = {
    "prompt_items_player": [
        ("item_potion_round", 22, 24), ("item_potion_tall", 18, 30), ("item_potion_square", 20, 26), ("item_potion_bulb", 22, 22),
        ("item_potion_small", 14, 20), ("item_elixir", 24, 30), ("item_vial_poison", 16, 24), ("item_salve_jar", 22, 18),
        ("item_retort_small", 18, 26), ("item_flask_water", 20, 26), ("item_bottle_empty", 16, 24), ("item_powder_pouch", 20, 18),
        ("item_herb_pouch", 20, 20), ("item_incense_bundle", 20, 22), ("item_smelling_salts", 16, 18), ("item_candle_blessed", 12, 22),
        ("item_scroll_rolled", 28, 18), ("item_scroll_open", 32, 18), ("item_scroll_sealed", 26, 20), ("item_scroll_blank", 28, 16),
        ("item_parchment_folded", 24, 18), ("item_scroll_case", 26, 14), ("item_letter_sealed", 26, 18), ("item_deed", 28, 20),
        ("item_scroll_spell_fire", 28, 22), ("item_scroll_spell_light", 28, 22), ("item_scroll_spell_ward", 28, 22), ("item_scroll_spell_heal", 28, 22),
        ("item_scroll_spell_way", 28, 22), ("item_scroll_spell_time", 28, 22), ("item_scroll_spell_frost", 28, 22), ("item_scroll_spell_storm", 28, 22),
        ("item_book_closed", 20, 26), ("item_book_open", 28, 20), ("item_book_spell", 22, 28), ("item_book_grimoire", 22, 30),
        ("item_book_journal", 20, 26), ("item_book_prayer", 18, 24), ("item_book_bestiary", 20, 28), ("item_books_stack", 26, 24),
        ("item_wand", 10, 36), ("item_staff", 14, 46), ("item_orb", 20, 20), ("item_sigil_stone", 18, 18),
        ("item_talisman", 18, 24), ("item_amulet", 18, 22), ("item_crystal", 16, 24), ("item_charm_bag", 18, 20),
        ("item_compass", 20, 20), ("item_tinderbox", 20, 18), ("item_lockpick_set", 24, 14), ("item_spyglass", 28, 12),
        ("item_lantern", 18, 26), ("item_hourglass", 24, 30), ("item_inkwell_quill", 18, 24), ("item_shovel", 16, 38),
        ("item_gem", 16, 18), ("item_jewel_box", 28, 22), ("item_crown", 24, 22), ("item_goblet", 14, 22),
        ("item_gold_ring", 16, 16), ("item_silver_ingot", 26, 16), ("item_gold_ingot", 24, 16), ("item_coin_pouch", 20, 20),
    ],
    "prompt_items_quest": [
        ("item_key_iron", 26, 16), ("item_key_chest", 26, 18), ("item_key_gate", 28, 18), ("item_key_rusty", 24, 16),
        ("item_key_gold", 26, 18), ("item_skeleton_key", 28, 16), ("item_key_room", 24, 16), ("item_key_broken", 22, 16),
        ("item_seal_wax", 18, 18), ("item_wax_stick", 20, 12), ("item_signet_ring", 18, 18), ("item_seal_impression", 18, 18),
        ("item_token_guard", 18, 18), ("item_token_merchant", 18, 18), ("item_token_abbey", 18, 18), ("item_medallion", 20, 22),
        ("item_letter_open", 26, 18), ("item_letter_folded", 24, 16), ("item_writ", 26, 18), ("item_map_fragment", 28, 20),
        ("item_map_rolled", 30, 16), ("item_ledger", 22, 26), ("item_charter", 30, 20), ("item_contract", 26, 18),
        ("item_book_chronicle", 20, 28), ("item_holy_water", 16, 24), ("item_prayer_beads", 20, 22), ("item_censer", 20, 22),
        ("item_reliquary", 20, 24), ("item_relic_bone", 20, 18), ("item_saint_medal", 18, 18), ("item_chalice", 14, 24),
        ("item_lamp_oil", 20, 28), ("item_salt_pouch", 20, 18), ("item_herb_bundle", 26, 24), ("item_seed_pouch", 20, 20),
        ("item_rope_coil", 26, 18), ("item_bell_hand", 18, 22), ("item_wheat_sheaf", 24, 26), ("item_bucket", 20, 22),
        ("item_sword", 26, 28), ("item_bellows_patch", 20, 16), ("item_oak_plank", 30, 14), ("item_hammer", 22, 18),
        ("item_chisel", 10, 22), ("item_saw", 28, 14), ("item_leather_roll", 22, 18), ("item_timber_beam", 30, 16),
        ("item_scepter", 14, 40), ("item_orb_royal", 18, 20), ("item_idol", 18, 26), ("item_strongbox", 26, 22),
        ("item_coffer", 26, 22), ("item_seal_royal", 18, 18), ("item_ring_royal", 16, 16), ("item_bottle_perfume", 14, 20),
        ("item_barley_sack", 22, 20), ("item_flour_sack", 22, 20), ("item_onion_bunch", 20, 22), ("item_bone", 22, 14),
        ("item_stew_bowl", 22, 16), ("item_apple", 14, 16), ("item_candle_tallow", 12, 22), ("item_coin_stack", 22, 16),
    ],
}
ITEM_BOX = dict((slot[0], (slot[1], slot[2])) for slots in ITEMS_SLOTS.values()
                for slot in slots if slot is not None)

# **The Cistercian abbey additions**: the 64 tiles of prompt_zone_abbey_cloister and the eight empty bed
# and chair pieces of prompt_furnish_abbey. Both live in the abbey pack; the furniture sheet is a 4 x 2 grid.
ABBEY_CLOISTER_SLOTS = [
    ("arcade_ne", 72, 132), ("arcade_nw", 72, 132), ("arcade_plain_ne", 72, 132), ("arcade_plain_nw", 72, 132),
    ("arcade_corner", 128, 132), ("cloister_pier", 40, 96), ("arcade_parapet_ne", 72, 132), ("arcade_parapet_nw", 72, 132),
    ("wall_plain_a_ne", 72, 132), ("wall_plain_a_nw", 72, 132), ("wall_plain_b_ne", 72, 132), ("wall_plain_b_nw", 72, 132),
    ("wall_plain_c_ne", 72, 132), ("wall_plain_c_nw", 72, 132), ("wall_plain_corner", 128, 132), ("wall_bench_corner", 128, 132),
    ("wall_bench_ne", 72, 132), ("wall_bench_nw", 72, 132), ("wall_bench_b_ne", 72, 132), ("wall_bench_b_nw", 72, 132),
    ("wall_blind_arcade_ne", 72, 132), ("wall_blind_arcade_nw", 72, 132), ("wall_armarium_ne", 72, 132), ("wall_armarium_nw", 72, 132),
    ("wall_lancet_ne", 72, 132), ("wall_lancet_nw", 72, 132), ("wall_oculus_ne", 72, 132), ("wall_oculus_nw", 72, 132),
    ("wall_aumbry_ne", 72, 132), ("wall_aumbry_nw", 72, 132), ("door_round_ne", 72, 132), ("door_round_nw", 72, 132),
    ("lavatorium_wall_ne", 72, 84), ("lavatorium_wall_nw", 72, 84), ("wall_lavatorium_ne", 72, 132), ("wall_lavatorium_nw", 72, 132),
    ("arch_round_ne", 72, 132), ("arch_round_nw", 72, 132), ("arch_double_ne", 72, 132), ("arch_double_nw", 72, 132),
    ("floor_slab_c", 128, 64), ("floor_slab_worn", 128, 64), ("floor_slab_tomb_a", 128, 64), ("floor_slab_tomb_b", 128, 64),
    ("floor_cloister_tile", 128, 64), ("floor_cobble_b", 128, 64), ("floor_grass_b", 128, 64), ("floor_flower_b", 128, 64),
    ("lavatorium", 96, 132), ("garth_cross", 44, 96), ("bench_stone", 72, 52), ("hedge_low_ne", 72, 48),
    ("hedge_low_nw", 72, 48), None, ("planter_herb", 72, 48), ("tree_yew", 100, 140),
    ("floor_mosaic_abbey", 128, 64), ("floor_inlay_abbey", 128, 64), ("floor_checker_abbey", 128, 64),
    ("altar_cross_nw_se", 84, 106), ("choir_stall_ne_sw", 76, 100), ("choir_stall_nw_se", 76, 100),
    ("scriptorium_desk_nw_se", 84, 72), ("abbey_table_nw_se", 84, 84),
]
# **The missing hedge orientations**: the sheet draws only NE/NW; the south and east borders use the same
# box hedge mirrored, as the shared fence tiles do.
ABBEY_HEDGE_SLOTS = [
    ("hedge_low_se", 72, 64), ("hedge_low_sw", 72, 64),
    None, None, None,
]
ABBEY_FURNISH_SLOTS = [
    ("bed_abbey_head_ne", 148, 112), ("bed_abbey_head_sw", 148, 112),
    ("bed_abbey_head_nw", 148, 112), ("bed_abbey_head_se", 148, 112),
    ("chair_abbey_facing_sw", 48, 68), ("chair_abbey_facing_se", 48, 68),
    ("chair_abbey_facing_ne", 48, 59), ("chair_abbey_facing_nw", 48, 59),
]
ABBEY_CHAIR_SLOTS = {slot[0] for slot in ABBEY_FURNISH_SLOTS if slot[0].startswith("chair_abbey_")}
# Slots every zone pack carries: the four facing chairs and the plain oak table (the library lays reading tables
# and desks with it in any zone's pack, leaving the alchemy bench of the alchemy pack for the still room).
ABBEY_SHARED_SLOTS = ABBEY_CHAIR_SLOTS | {"abbey_table_nw_se"}
# **The replacement cloister arcade**: full-height seamless bays of prompt_arcade_abbey, overriding the old low
# arcade slots of the cloister sheet once the sheet is present.
ABBEY_ARCADE_SLOTS = [
    ("arcade_ne", 72, 132), ("arcade_nw", 72, 132),
    ("arcade_plain_ne", 72, 132), ("arcade_plain_nw", 72, 132),
    ("arcade_corner", 128, 132), ("arcade_plain_corner", 128, 132),
    ("arcade_parapet_ne", 72, 132), ("arcade_parapet_nw", 72, 132),
]

# **The down stairwell** the sheets draw as a block: the correction sheet has three slots in one row (castle,
# abbey, catacombs), a flat opening in the floor like the old atlas had, and its box is the diamond of one cell:
# the sheet draws that diamond 1.57:1 (640 x 407) where the floor is 2:1 (128 x 64), so the ink is squashed
# vertically into the cell footprint, the same one `floor_*` and `path_*` use. The alchemy sheet draws a flight
# rising out of the floor in that slot, so the pack of the library takes the stone stairwell of the castle slot.
STAIRS_DOWN_SHEET = "prompt_stairs_down.png"
STAIRS_DOWN_COLUMN = {"castle": 0, "abbey": 1, "catacombs": 2, "alchemy": 0}
STAIRS_DOWN_BOX = (128, 64, 64, 32)

PAL = {
    "forest": {
        "floor_slab_a": "grass_a", "floor_slab_b": "grass_b", "floor_slab_c": "grass_c",
        "floor_rough": "leaf_litter_a", "floor_cracked": "leaf_litter_b", "floor_brick": "cobblestone_a",
        "floor_wood": "path_straight", "floor_checker": "grass_d", "floor_mosaic": "wildflower_a",
        "floor_inlay": "wildflower_b", "floor_grate": "roots_b", "floor_grass": "grass_a",
        "floor_dirt": "dirt_a", "floor_cobble": "cobblestone_a", "floor_gravel": "gravel",
        "floor_sand": "sand", "floor_leaf": "leaf_litter_a", "floor_roots": "roots_a",
        "floor_flower": "wildflower_a", "floor_plowed": "plowed_ne_sw", "floor_crops": "crops_ne_sw",
        "floor_plowed_ne_sw": "plowed_ne_sw", "floor_plowed_nw_se": "plowed_nw_se",
        "floor_crops_ne_sw": "crops_ne_sw", "floor_crops_nw_se": "crops_nw_se",
        "floor_path": "path_straight", "floor_water": "river_straight",
        "rug_runner": "straw_rug", "rug_carpet": "straw_rug", "rug_bordered": "straw_rug",
        "rug_checker": "straw_rug", "rug_striped": "straw_rug", "rug_straw": "straw_rug",
        "rug_round": "straw_rug",
        "wall_ne": "wall_ne", "wall_nw": "wall_nw", "wall_se": "wall_se", "wall_sw": "wall_sw",
        "wall_corner": "wall_corner", "wall_alt_ne": "wall_ne", "wall_alt_nw": "wall_nw",
        "wall_cracked_ne": "wall_ne", "wall_cracked_nw": "wall_nw", "wall_reinforced_ne": "wall_ne",
        "wall_reinforced_nw": "wall_nw", "wall_ruined_ne": "wall_ne", "wall_ruined_nw": "wall_nw",
        "wall_low_ne": "wall_ne", "wall_low_nw": "wall_nw", "arch_ne": "arch_ne",
        "door_open_ne": "arch_ne", "door_barred_ne": "wood_gate", "door_barred_nw": "wood_gate",
        "fence": "stone_fence", "wood_gate": "wood_gate", "bridge": "bridge_ne_sw",
        "railing": "railing_ne", "cliff": "cliff_steps", "stairs_up": "cliff_steps",
        "stairs_down": "cliff_steps", "platform": "plateau_16",
        "torch": "signpost", "sconce": "stump", "lantern": "signpost",
        "fireplace": "cottage", "painting": "signpost", "tapestry": "wood_gate",
        "banner": "wood_gate", "curtain": "bush_a", "mirror": "boulder_a",
        "shield": "wall_corner", "weapon_rack": "fallen_log", "chains": "roots_a",
        "manacles": "roots_b", "skull": "stump",
        "tree_oak": "oak_a", "tree_pine": "pine", "tree_birch": "birch",
        "tree_dead": "dead_tree", "tree_fruit": "oak_b", "stump": "stump",
        "bush": "bush_a", "boulder": "boulder_a", "rubble": "rubble",
        "log": "fallen_log", "signpost": "signpost", "hay_bale": "hay_bale",
        "trough": "trough", "cart": "cart", "stall": "cart", "building": "cottage",
        "well_open": "well_open", "well_roofed": "well_roofed", "crate_stack": "fallen_log",
        "column": "oak_a", "statue": "boulder_a", "brazier": "stump", "crate": "rubble",
        "barrel": "rubble", "chest": "rubble", "bench": "fallen_log", "chair": "stump",
        "stool": "stump", "table": "fallen_log", "throne": "boulder_a",
        "armor_stand": "stump", "sarcophagus": "boulder_b", "coffin": "fallen_log",
        "bones": "rubble", "cage": "wood_gate", "potion": "bush_b", "alchemy": "stump",
        "forge": "boulder_b", "anvil": "boulder_b", "workbench": "fallen_log",
        "sack": "rubble", "basket": "bush_b", "pot": "boulder_b", "coins": "rubble",
    },
    "castle": {
        "floor_slab_a": "flagstone_a", "floor_slab_b": "flagstone_b", "floor_slab_c": "flagstone_c",
        "floor_rough": "flagstone_c", "floor_cracked": "flagstone_b", "floor_brick": "cobblestone_b",
        "floor_wood": "wood_a", "floor_checker": "checker", "floor_mosaic": "mosaic",
        "floor_inlay": "inlay", "floor_grate": "checker", "floor_grass": "grass",
        "floor_dirt": "dirt", "floor_cobble": "cobblestone_a", "floor_gravel": "gravel",
        "floor_sand": "dirt", "floor_leaf": "grass", "floor_roots": "dirt",
        "floor_flower": "grass", "floor_plowed": "straw_rug", "floor_crops": "straw_rug",
        "floor_plowed_ne_sw": "dirt", "floor_plowed_nw_se": "dirt",
        "floor_crops_ne_sw": "grass", "floor_crops_nw_se": "grass",
        "floor_path": "path_straight", "floor_water": "path_corner",
        "rug_runner": "royal_runner", "rug_carpet": "carpet_straight", "rug_bordered": "rug_bordered",
        "rug_checker": "rug_checker", "rug_striped": "rug_striped", "rug_straw": "straw_rug",
        "rug_round": "checker",
        "wall_ne": "castle_wall_ne", "wall_nw": "castle_wall_nw", "wall_se": "castle_wall_ne",
        "wall_sw": "castle_wall_nw", "wall_corner": "wall_corner", "wall_alt_ne": "brick_wall_ne",
        "wall_alt_nw": "brick_wall_nw", "wall_cracked_ne": "castle_wall_ne",
        "wall_cracked_nw": "castle_wall_nw", "wall_reinforced_ne": "castle_wall_ne",
        "wall_reinforced_nw": "castle_wall_nw", "wall_ruined_ne": "brick_wall_ne",
        "wall_ruined_nw": "brick_wall_nw", "wall_low_ne": "wainscot_ne", "wall_low_nw": "wainscot_nw",
        "arch_ne": "arch_ne", "door_open_ne": "door_open", "door_barred_ne": "door_barred",
        "door_barred_nw": "door_barred", "fence": "railing_ne", "wood_gate": "garden_arch",
        "bridge": "platform", "railing": "railing_ne", "cliff": "platform",
        "stairs_up": "stairs_up", "stairs_down": "stairs_down", "platform": "platform",
        "torch": "torch", "sconce": "sconce", "lantern": "lantern", "fireplace": "fireplace",
        "painting": "painting", "tapestry": "tapestry", "banner": "banner", "curtain": "tapestry",
        "mirror": "painting", "shield": "shield", "weapon_rack": "weapon_rack",
        "chains": "tapestry", "manacles": "shield", "skull": "shield",
        "tree_oak": "oak", "tree_pine": "oak", "tree_birch": "oak", "tree_dead": "oak",
        "tree_fruit": "oak", "stump": "crate", "bush": "oak", "boulder": "oak",
        "rubble": "crate", "log": "crate", "signpost": "garden_arch", "hay_bale": "crate",
        "trough": "crate", "cart": "crate", "stall": "table", "building": "garden_arch",
        "well_open": "well_roofed", "well_roofed": "well_roofed", "column": "column_round",
        "throne": "throne", "table": "table", "bench": "bench", "chair": "chair",
        "stool": "chair", "chest": "chest", "barrel": "barrel", "crate": "crate",
        "barrel_stack": "barrel", "crate_stack": "crate", "armor_stand": "armor_stand",
        "training_dummy": "armor_stand", "brazier": "brazier", "candelabra": "candelabra",
        "cabinet": "chest", "shelf": "chest", "bookcase": "chest", "bed": "bench",
        "desk": "table", "statue": "throne", "altar": "table", "lectern": "table",
        "kneeler": "bench", "sarcophagus": "throne", "coffin": "chest", "bones": "crate",
        "cage": "door_barred", "iron_maiden": "armor_stand", "pillory": "armor_stand",
        "torture_rack": "table", "forge": "fireplace", "anvil": "crate", "bellows": "crate",
        "workbench": "table", "grindstone": "barrel", "potion": "candelabra",
        "alchemy": "table", "pot": "barrel", "basket": "crate", "sack": "crate",
        "coins": "chest",
    },
    "abbey": {
        "floor_slab_a": "floor_slab_worn", "floor_slab_b": "floor_slab_c", "floor_slab_c": "floor_slab_c",
        "floor_rough": "floor_slab_worn", "floor_cracked": "floor_slab_worn", "floor_brick": "cobblestone_a",
        "floor_wood": "slab_a", "floor_checker": "floor_checker_abbey", "floor_mosaic": "floor_mosaic_abbey",
        "floor_inlay": "floor_inlay_abbey", "floor_grate": "gravel", "floor_grass": "floor_grass_b",
        "floor_dirt": "dirt", "floor_cobble": "floor_cobble_b", "floor_gravel": "gravel",
        "floor_sand": "dirt", "floor_leaf": "dirt", "floor_roots": "dirt",
        "floor_flower": "floor_flower_b", "floor_plowed": "plowed_ne_sw", "floor_crops": "crops_ne_sw",
        "floor_plowed_ne_sw": "plowed_ne_sw", "floor_plowed_nw_se": "plowed_nw_se",
        "floor_crops_ne_sw": "crops_ne_sw", "floor_crops_nw_se": "crops_nw_se",
        "floor_path": "floor_cobble_b", "floor_water": "floor_cobble_b",
        "rug_runner": "straw_rug", "rug_carpet": "straw_rug", "rug_bordered": "straw_rug",
        "rug_checker": "straw_rug", "rug_striped": "straw_rug", "rug_straw": "straw_rug",
        "rug_round": "straw_rug",
        "wall_ne": "wall_plain_a_ne", "wall_nw": "wall_plain_a_nw", "wall_se": "wall_plain_a_ne",
        "wall_sw": "wall_plain_a_nw", "wall_corner": "wall_plain_corner", "wall_alt_ne": "wall_plain_b_ne",
        "wall_alt_nw": "wall_plain_b_nw", "wall_alt_se": "wall_plain_b_ne", "wall_alt_sw": "wall_plain_b_nw",
        "wall_cracked_ne": "wall_plain_c_ne", "wall_cracked_nw": "wall_plain_c_nw",
        "wall_cracked_se": "wall_plain_c_ne", "wall_cracked_sw": "wall_plain_c_nw",
        "wall_reinforced_ne": "wall_bench_ne", "wall_reinforced_nw": "wall_bench_nw",
        "wall_reinforced_se": "wall_bench_ne", "wall_reinforced_sw": "wall_bench_nw",
        "wall_ruined_ne": "wall_plain_c_ne", "wall_ruined_nw": "wall_plain_c_nw",
        "wall_ruined_se": "wall_plain_c_ne", "wall_ruined_sw": "wall_plain_c_nw",
        "wall_low_ne": "arcade_ne", "wall_low_nw": "arcade_nw",
        "wall_low_se": "arcade_plain_ne", "wall_low_sw": "arcade_plain_nw",
        "arch_ne": "arch_round_ne", "arch_nw": "arch_round_nw",
        "door_open_ne": "door_round_ne", "door_open_nw": "door_round_nw",
        "door_barred_ne": "door_round_ne", "door_barred_nw": "door_round_nw",
        "fence": "hedge_low_ne", "wood_gate": "arch_double_ne",
        "wood_gate_ne": "arch_double_ne", "wood_gate_nw": "arch_double_nw",
        "bridge": "platform", "railing": "railing_ne", "cliff": "platform",
        "stairs_up": "stairs_up", "stairs_down": "stairs_down", "platform": "platform",
        "torch": "torch", "sconce": "sconce", "lantern": "lantern", "fireplace": "torch",
        "painting": "painting", "tapestry": "tapestry", "banner": "banner", "curtain": "tapestry",
        "mirror": "painting", "shield": "banner", "weapon_rack": "column_round",
        "chains": "tapestry", "manacles": "tapestry", "skull": "stone_pot",
        "tree_oak": "oak", "tree_pine": "oak", "tree_birch": "oak", "tree_dead": "oak",
        "tree_fruit": "fruit_tree", "stump": "herb_a", "bush": "herb_a",
        "boulder": "stone_pot", "rubble": "low_wall", "log": "bench_a", "signpost": "trough",
        "hay_bale": "sack", "trough": "trough", "cart": "handcart", "stall": "bench_a",
        "building": "ruined_wall", "well_open": "well_open", "well_roofed": "well_roofed",
        "column": "cloister_pier", "throne": "saint_se", "table": "abbey_table_nw_se", "bench": "bench_stone",
        "chair": "chair_abbey_facing_se", "stool": "bench_b", "chest": "crate", "barrel": "barrel",
        "crate": "crate", "barrel_stack": "barrel", "crate_stack": "crate",
        "armor_stand": "saint_se", "training_dummy": "saint_sw", "brazier": "torch",
        "candelabra": "lantern", "cabinet": "sack", "shelf": "crate", "bookcase": "tapestry",
        "bed": "bench_a", "desk": "bench_b", "statue": "saint_se", "altar": "altar_cross_nw_se",
        "lectern": "bench_a", "kneeler": "bench_a", "sarcophagus": "stone_pot",
        "coffin": "stone_pot", "bones": "stone_pot", "cage": "crate",
        "iron_maiden": "saint_sw", "pillory": "low_wall", "torture_rack": "bench_a",
        "forge": "torch", "anvil": "crate", "bellows": "crate", "workbench": "bench_b",
        "grindstone": "stone_pot", "potion": "fruit_basket", "alchemy": "bench_b",
        "pot": "stone_pot", "basket": "fruit_basket", "sack": "sack", "coins": "sack",
    },
    "catacombs": {
        "floor_slab_a": "slab_floor", "floor_slab_b": "rough_a", "floor_slab_c": "rough_b",
        "floor_rough": "rough_a", "floor_cracked": "cracked_floor", "floor_brick": "brick_floor",
        "floor_wood": "wood_floor", "floor_checker": "checker_floor", "floor_mosaic": "mosaic_floor",
        "floor_inlay": "inlay_floor", "floor_grate": "grate_floor", "floor_grass": "grass",
        "floor_dirt": "dirt", "floor_cobble": "cobblestone", "floor_gravel": "gravel",
        "floor_sand": "sand", "floor_leaf": "leaf_litter", "floor_roots": "roots",
        "floor_flower": "grass", "floor_plowed": "plowed_bed", "floor_crops": "crop_bed",
        "floor_plowed_ne_sw": "plowed_bed", "floor_plowed_nw_se": "plowed_bed",
        "floor_crops_ne_sw": "crop_bed", "floor_crops_nw_se": "crop_bed",
        "floor_path": "path_straight", "floor_water": "river_straight",
        "rug_runner": "striped_rug", "rug_carpet": "bordered_rug", "rug_bordered": "bordered_rug",
        "rug_checker": "checker_rug", "rug_striped": "striped_rug", "rug_straw": "striped_rug",
        "rug_round": "bordered_rug",
        "wall_ne": "wall_ne", "wall_nw": "cracked_wall_nw", "wall_se": "reinforced_wall_se",
        "wall_sw": "ruined_wall_sw", "wall_corner": "wall_corner", "wall_alt_ne": "reinforced_wall_se",
        "wall_alt_nw": "ruined_wall_sw", "wall_cracked_ne": "cracked_wall_nw",
        "wall_cracked_nw": "cracked_wall_nw", "wall_reinforced_ne": "reinforced_wall_se",
        "wall_reinforced_nw": "reinforced_wall_se", "wall_ruined_ne": "ruined_wall_sw",
        "wall_ruined_nw": "ruined_wall_sw", "wall_low_ne": "ruined_wall_sw",
        "wall_low_nw": "ruined_wall_sw", "arch_ne": "arch", "door_open_ne": "door_open",
        "door_barred_ne": "door_barred", "door_barred_nw": "door_barred", "fence": "stone_fence",
        "wood_gate": "wood_fence", "bridge": "bridge", "railing": "railing", "cliff": "cliff",
        "stairs_up": "stairs_up", "stairs_down": "stairs_down", "platform": "platform",
        "torch": "brazier", "sconce": "brazier", "lantern": "brazier", "fireplace": "forge",
        "painting": "skull", "tapestry": "chains", "banner": "chains", "curtain": "chains",
        "mirror": "skull", "shield": "armor_rack", "weapon_rack": "armor_rack",
        "chains": "chains", "manacles": "manacles", "skull": "skull",
        "tree_oak": "dead_tree", "tree_pine": "dead_tree", "tree_birch": "dead_tree",
        "tree_dead": "dead_tree", "tree_fruit": "dead_tree", "stump": "skull",
        "bush": "bones", "boulder": "rubble", "rubble": "rubble", "log": "coffin",
        "signpost": "broken_column", "hay_bale": "bones", "trough": "coffin",
        "cart": "coffin", "stall": "coffin", "building": "ruined_wall_sw",
        "well_open": "rubble", "well_roofed": "rubble", "column": "broken_column",
        "throne": "sarcophagus", "table": "chest", "bench": "coffin", "chair": "coffin",
        "stool": "coffin", "chest": "chest", "barrel": "chest", "crate": "chest",
        "barrel_stack": "chest", "crate_stack": "chest", "armor_stand": "armor_rack",
        "training_dummy": "armor_rack", "brazier": "brazier", "candelabra": "brazier",
        "cabinet": "chest", "shelf": "chest", "bookcase": "chest", "bed": "coffin",
        "desk": "desk", "statue": "broken_column", "altar": "alchemy_table",
        "lectern": "desk", "kneeler": "coffin", "sarcophagus": "sarcophagus",
        "coffin": "coffin", "bones": "bones", "cage": "cage",
        "iron_maiden": "iron_maiden", "pillory": "pillory", "torture_rack": "torture_rack",
        "forge": "forge", "anvil": "forge", "bellows": "forge", "workbench": "alchemy_table",
        "grindstone": "rubble", "potion": "alchemy_table", "alchemy": "alchemy_table",
        "pot": "skull", "basket": "bones", "sack": "bones", "coins": "coins",
    },
}


WALL_DECOR_OLD = {
    "painting": (52, 70, 2, 100),
    "tapestry": (44, 76, -2, 102),
    "banner": (44, 72, -2, 106),
    "curtain": (64, 108, 8, 114),
    "mirror": (44, 62, -2, 96),
    "shield": (40, 62, -4, 98),
    "sconce": (30, 46, 0, 92),
    "torch": (28, 54, -2, 92),
    "lantern": (16, 42, -16, 90),
    "fireplace": (54, 82, 4, 82),
    "weapon_rack": (48, 60, 0, 98),
    "chains": (6, 52, -20, 94),
    "manacles": (44, 48, -2, 94),
    "skull": (26, 38, -10, 90),
    "cage": (22, 54, -12, 94),
}
# **The panels hung on a wall**: the sheets draw the banner, the painting, the mirror and the tapestry as one
# frontal sign with a hanger, so they are sheared onto the face of the wall they hang on (see `category_art`).
WALL_SHEAR = set()
for _name in ("banner", "painting", "mirror", "tapestry"):
    WALL_SHEAR.add(_name + "_ne")
    WALL_SHEAR.add(_name + "_nw")
# **Only the sign sheets**: a zone without a sign of its own takes what its palette has (the forest hangs a gate or a
# boulder under those names) and a gate or a rock is not sheared onto a wall.
WALL_SHEAR_SLOTS = {"banner", "tapestry", "painting", "mirror", "star_chart"}

WALL_DECOR = set(WALL_DECOR_OLD)
GENERATED_DECOR_SLOTS = {
    "painting", "tapestry", "banner", "shield", "sconce", "lantern", "torch",
    "fireplace", "weapon_rack", "chains", "manacles", "skull", "cage", "brazier",
}

# Canonical pixel box (w, h, anchor x, anchor y) of every tile category, taken from
# the scale-checked tileset the room grid was built for: 128 x 64 floor diamonds,
# 72 x 132 wall panels, 100 x 52 rugs and the old prop sizes.
CAT_BOX = {
    'alchemy': (36, 30, 18, 24),
    'altar': (84, 106, 42, 88),
    'anvil': (54, 52, 26, 42),
    'arch_ne': (72, 132, 8, 128),
    'arch_nw': (72, 132, 64, 128),
    'armor_stand': (64, 104, 32, 88),
    'banner_ne': (44, 72, -2, 106),
    'banner_nw': (44, 72, 46, 106),
    'barrel': (40, 54, 20, 44),
    'basket': (36, 28, 18, 18),
    'bed': (148, 160, 74, 126),
    'bellows': (52, 58, 26, 46),
    'bench': (64, 54, 32, 40),
    'bones': (26, 14, 14, 8),
    'boulder': (64, 36, 32, 24),
    'brazier': (44, 62, 22, 52),
    'bridge': (128, 120, 64, 88),
    'building': (552, 406, 276, 278),
    'bush': (74, 48, 32, 42),
    'cabinet': (60, 100, 30, 86),
    'cage': (64, 120, 30, 104),
    'cage_ne': (22, 54, -12, 94),
    'cage_nw': (22, 54, 34, 94),
    'candelabra': (48, 94, 24, 86),
    'cart': (84, 54, 38, 40),
    'chains_ne': (6, 52, -20, 94),
    'chains_nw': (6, 52, 26, 94),
    'chair': (60, 84, 30, 70),
    'chest': (92, 88, 46, 70),
    'cliff': (128, 96, 64, 64),
    'coffin': (130, 92, 66, 60),
    'coins': (20, 14, 10, 8),
    'column': (56, 124, 28, 110),
    'crate': (60, 68, 30, 54),
    'crate_stack': (76, 64, 38, 46),
    'curtain_ne': (64, 108, 8, 114),
    'curtain_nw': (64, 108, 56, 114),
    'door_barred_ne': (72, 132, 8, 128),
    'door_barred_nw': (72, 132, 64, 128),
    'door_open_ne': (72, 132, 8, 128),
    'door_open_nw': (72, 132, 64, 128),
    'fence_ne': (72, 70, 8, 66),
    'fence_nw': (72, 70, 64, 66),
    'fence_se': (72, 70, 8, 38),
    'fence_sw': (72, 70, 64, 38),
    'fireplace_ne': (54, 82, 4, 82),
    'fireplace_nw': (54, 82, 50, 82),
    'firewood': (66, 44, 33, 38),
    'floor_brick': (128, 64, 64, 32),
    'floor_checker': (128, 64, 64, 32),
    'floor_cobble': (128, 64, 64, 32),
    'floor_cracked': (128, 64, 64, 32),
    'floor_crops_ne_sw': (128, 64, 64, 32),
    'floor_crops_nw_se': (128, 64, 64, 32),
    'floor_dirt': (128, 64, 64, 32),
    'floor_flower': (128, 64, 64, 32),
    'floor_grass': (128, 64, 64, 32),
    'floor_grate': (128, 64, 64, 32),
    'floor_gravel': (128, 64, 64, 32),
    'floor_inlay': (128, 64, 64, 32),
    'floor_leaf': (128, 64, 64, 32),
    'floor_mosaic': (128, 64, 64, 32),
    'floor_plowed_ne_sw': (128, 64, 64, 32),
    'floor_plowed_nw_se': (128, 64, 64, 32),
    'floor_roots': (128, 64, 64, 32),
    'floor_rough': (128, 64, 64, 32),
    'floor_sand': (128, 64, 64, 32),
    'floor_slab_a': (128, 64, 64, 32),
    'floor_slab_b': (128, 64, 64, 32),
    'floor_slab_c': (128, 64, 64, 32),
    'floor_water': (128, 64, 64, 32),
    'floor_wood': (128, 64, 64, 32),
    'forge': (84, 122, 42, 102),
    'grindstone': (52, 74, 26, 62),
    'hay_bale': (60, 54, 30, 38),
    'iron_maiden': (84, 128, 42, 108),
    'kneeler': (40, 70, 20, 62),
    'lantern': (28, 130, 14, 124),
    'lantern_ne': (16, 42, -16, 90),
    'lantern_nw': (16, 42, 32, 90),
    'lectern': (56, 80, 28, 70),
    'log': (64, 42, 32, 28),
    'manacles_ne': (44, 48, -2, 94),
    'manacles_nw': (44, 48, 46, 94),
    'mirror_ne': (44, 62, -2, 96),
    'mirror_nw': (44, 62, 46, 96),
    'painting_ne': (44, 78, -2, 104),
    'painting_nw': (44, 78, 46, 104),
    'path_isolated': (128, 64, 64, 32),
    'path_ne': (128, 64, 64, 32),
    'path_ne_nw': (128, 64, 64, 32),
    'path_ne_se': (128, 64, 64, 32),
    'path_ne_se_nw': (128, 64, 64, 32),
    'path_ne_se_sw': (128, 64, 64, 32),
    'path_ne_se_sw_nw': (128, 64, 64, 32),
    'path_ne_sw': (128, 64, 64, 32),
    'path_ne_sw_nw': (128, 64, 64, 32),
    'path_nw': (128, 64, 64, 32),
    'path_se': (128, 64, 64, 32),
    'path_se_nw': (128, 64, 64, 32),
    'path_se_sw': (128, 64, 64, 32),
    'path_se_sw_nw': (128, 64, 64, 32),
    'path_sw': (128, 64, 64, 32),
    'path_sw_nw': (128, 64, 64, 32),
    'pillory': (56, 78, 28, 66),
    'platform': (128, 128, 64, 96),
    'pot': (36, 42, 18, 36),
    'potion': (40, 32, 20, 22),
    'railing_ne': (72, 84, 8, 80),
    'railing_sw': (72, 84, 64, 52),
    'rubble': (54, 22, 26, 14),
    'rug_bordered': (100, 52, 50, 26),
    'rug_carpet': (100, 52, 50, 26),
    'rug_checker': (100, 52, 50, 26),
    'rug_round': (100, 52, 50, 26),
    'rug_runner': (100, 52, 50, 26),
    'rug_straw': (100, 52, 50, 26),
    'rug_striped': (100, 52, 50, 26),
    'sack': (32, 26, 16, 18),
    'sarcophagus': (160, 108, 80, 72),
    'sconce_ne': (30, 46, 0, 92),
    'sconce_nw': (30, 46, 30, 92),
    'shield_ne': (40, 62, -4, 98),
    'shield_nw': (40, 62, 44, 98),
    'signpost': (42, 70, 24, 68),
    'skull': (24, 20, 12, 14),
    'skull_ne': (26, 38, -10, 90),
    'skull_nw': (26, 38, 36, 90),
    'stairs_down': (128, 160, 64, 128),
    'stairs_up': (128, 160, 64, 128),
    'stall': (188, 208, 94, 164),
    'statue': (88, 118, 44, 96),
    'stool': (40, 42, 20, 34),
    'stump': (32, 34, 16, 24),
    'table': (84, 84, 42, 64),
    'tapestry_ne': (44, 78, -2, 102),
    'tapestry_nw': (44, 78, 46, 102),
    'throne': (52, 94, 26, 82),
    'torch_ne': (26, 54, -4, 92),
    'torch_nw': (26, 56, 30, 94),
    'torture_rack': (148, 114, 74, 78),
    'training_dummy': (64, 100, 32, 84),
    'tree_birch': (132, 282, 66, 268),
    'tree_dead': (148, 194, 72, 182),
    'tree_oak': (180, 224, 90, 212),
    'tree_pine': (206, 282, 110, 268),
    'trough': (84, 66, 42, 46),
    'tun': (86, 96, 43, 88),
    'wall_alt_ne': (72, 132, 8, 128),
    'wall_alt_nw': (72, 132, 64, 128),
    'wall_alt_se': (72, 132, 8, 100),
    'wall_alt_sw': (72, 132, 64, 100),
    'wall_corner': (128, 132, 64, 128),
    'wall_cracked_ne': (72, 132, 8, 128),
    'wall_cracked_nw': (72, 132, 64, 128),
    'wall_cracked_se': (72, 132, 8, 100),
    'wall_cracked_sw': (72, 132, 64, 100),
    'wall_low_ne': (72, 84, 8, 80),
    'wall_low_nw': (72, 84, 64, 80),
    'wall_low_se': (72, 84, 8, 52),
    'wall_low_sw': (72, 84, 64, 52),
    'wall_ne': (72, 132, 8, 128),
    'wall_nw': (72, 132, 64, 128),
    # **A wall variant is a wall bay of the same size**: the reinforced variant carried an 80 x 136 box (the
    # sheet it came from), so it stood taller and wider than the plain wall of its own row; it takes the plain
    # bay, and one art (the castle's own reinforced wall, the catacombs' block) is cut to the same wall.
    'wall_reinforced_ne': (72, 132, 8, 128),
    'wall_reinforced_nw': (72, 132, 64, 128),
    'wall_reinforced_se': (72, 132, 8, 100),
    'wall_reinforced_sw': (72, 132, 64, 100),
    'wall_ruined_ne': (72, 132, 8, 128),
    'wall_ruined_nw': (72, 132, 64, 128),
    'wall_ruined_se': (72, 132, 8, 100),
    'wall_ruined_sw': (72, 132, 64, 100),
    'wall_se': (72, 132, 8, 100),
    'wall_sw': (72, 132, 64, 100),
    'weapon_rack_ne': (72, 124, 36, 106),
    'weapon_rack_nw': (72, 124, 36, 106),
    'well_open': (112, 144, 56, 116),
    'well_roofed': (130, 172, 56, 144),
    'wood_gate_ne': (90, 76, 26, 72),
    'wood_gate_nw': (90, 76, 64, 72),
}


def wall_decor_side(category):
    for side in ("ne", "nw"):
        if category.endswith("_" + side) and category[:-3] in WALL_DECOR:
            return category[:-3], side
    return None, None


def category_suffix(category):
    for suffix in ("ne", "nw", "se", "sw"):
        if category.endswith("_" + suffix):
            return suffix
    return None


def category_sign(category):
    if not category.startswith(("wall_", "door_", "arch_", "fence", "railing", "wood_gate")):
        return 0
    suffix = category_suffix(category)
    if suffix in ("ne", "sw"):
        return 1
    if suffix in ("nw", "se"):
        return -1
    return 0


def slot_spec(zone, category):
    if category is None:
        return None, False
    palette = PAL[zone]
    slot = palette.get(category)
    if slot is None:
        slot = SHARED_EXTRA_SLOTS.get(category)
    if slot is None:
        suffix = category_suffix(category)
        base = category[:-3] if suffix else category
        candidates = []
        if suffix:
            if suffix in ("nw", "se"):
                candidates += [base + "_nw", base + "_se"]
            else:
                candidates += [base + "_ne", base + "_sw"]
            candidates += [base + "_ne", base + "_nw", base + "_se", base + "_sw", base]
        else:
            candidates += [base + "_ne", base + "_nw"]
        for key in candidates:
            if key in palette:
                slot = palette[key]
                break
    if slot is None:
        if category.startswith("floor_"):
            slot = SLOT_ROWS[zone][0][0]
        elif category.startswith("rug_"):
            slot = SLOT_ROWS[zone][0][0]
            for row in SLOT_ROWS[zone]:
                for name in row:
                    if "rug" in name or "carpet" in name or "runner" in name:
                        slot = name
                        break
                if "rug" in slot or "carpet" in slot or "runner" in slot:
                    break
        elif category.startswith(("wall_", "door_", "arch_", "fence", "railing", "wood_gate")):
            slot = SLOT_ROWS[zone][0][0]
            for row in SLOT_ROWS[zone]:
                for name in row:
                    if name.startswith(("wall", "arch", "door", "low_wall", "ruined", "cracked")):
                        slot = name
                        break
                if slot != SLOT_ROWS[zone][0][0]:
                    break
        else:
            slot = SLOT_ROWS[zone][0][0]
    target = category_sign(category)
    source = slot_sign(slot)
    return slot, bool(target and source and target != source)


def path_art(zone, mask, arts):
    if zone == "abbey":
        return arts.get("cobblestone_b") or arts.get("slab_a")
    if zone in ("castle", "catacombs"):
        return arts["path_straight"]
    straight = arts.get("path_straight")
    if straight is None:
        return arts[SLOT_ROWS[zone][0][0]]
    if mask in ("", "isolated"):
        return straight
    edges = set(mask.split("_"))
    if len(edges) <= 1:
        if edges & {"nw", "se"}:
            return straight.transpose(Image.FLIP_LEFT_RIGHT)
        return straight
    if len(edges) == 2:
        if edges == {"ne", "sw"}:
            return straight
        if edges == {"nw", "se"}:
            return straight.transpose(Image.FLIP_LEFT_RIGHT)
        if edges == {"ne", "nw"} and "path_t" in arts:
            return arts["path_t"]
        if edges == {"se", "sw"} and "path_t" in arts:
            return arts["path_t"].transpose(Image.FLIP_TOP_BOTTOM)
        return arts.get("path_cross", straight)
    if len(edges) == 3 and "path_corner" in arts:
        base = arts["path_corner"]
        missing = ({"ne", "nw", "se", "sw"} - edges).pop()
        if missing == "nw":
            return base.transpose(Image.FLIP_LEFT_RIGHT)
        if missing == "se":
            return base.transpose(Image.FLIP_TOP_BOTTOM)
        if missing == "sw":
            return base.transpose(Image.ROTATE_180)
        return base
    return arts.get("path_cross", straight)


def key_white_background(sheet):
    """Cut the white paper connected to the border out of an opaque sheet, keeping paper inside closed outlines."""
    w, h = sheet.size
    px = sheet.load()
    seen = bytearray(w * h)
    stack = []
    def light(x, y):
        red, green, blue, alpha = px[x, y]
        return alpha >= 128 and (red * 299 + green * 587 + blue * 114) // 1000 >= 128
    for x in range(w):
        for y in (0, h - 1):
            if not seen[y * w + x] and light(x, y):
                seen[y * w + x] = 1
                stack.append((x, y))
    for y in range(h):
        for x in (0, w - 1):
            if not seen[y * w + x] and light(x, y):
                seen[y * w + x] = 1
                stack.append((x, y))
    while stack:
        x, y = stack.pop()
        red, green, blue, _ = px[x, y]
        px[x, y] = (red, green, blue, 0)
        for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            if 0 <= nx < w and 0 <= ny < h:
                i = ny * w + nx
                if not seen[i] and light(nx, ny):
                    seen[i] = 1
                    stack.append((nx, ny))
    return sheet


def load_sheet(path):
    sheet = Image.open(path).convert("RGBA")
    if sheet.getchannel("A").getextrema()[0] == 255:
        sheet = key_white_background(sheet)
    return sheet


def resize_ink(art, w, h):
    if art.size == (w, h):
        return art
    small = art.resize((w, h), Image.LANCZOS)
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    sp, op = small.load(), out.load()
    for y in range(h):
        for x in range(w):
            red, green, blue, alpha = sp[x, y]
            if alpha >= 128:
                op[x, y] = (0, 0, 0, 255) if red < 140 else (255, 255, 255, 255)
    return out


def is_grid_tile(category):
    if category.startswith(("floor_", "rug_", "path_")):
        return True
    if category in ("wall_corner", "bridge", "platform", "cliff", "stairs_up", "stairs_down"):
        return True
    if category.startswith(("wall_", "arch_", "door_", "fence", "wood_gate", "railing")):
        return True
    return wall_decor_side(category)[0] is not None


def decor_sign(art, slot):
    if slot in GENERATED_DECOR_SLOTS:
        return -1
    slope = edge_slope(art)
    return -1 if slope < -2 else (1 if slope > 2 else 0)


# **The walls of the packs on the 2:1 lattice**: most zone sheets draw their wall block at a slope of 0.6 to
# 0.7 (the base falls close to 40 px over the 64 px of a cell) while the floor and the abbey walls follow
# the lattice (32 px over 64 px), so a row of those walls steps up at every tile. The affine matrix
#     x' = x,   y' = b*x + d*y + t   with   d = 1 / (|m| + 0.5),   b = 0.5 * sign(m) - d*m
# sends the wall direction (1, m) to (1, 0.5 * sign(m)) and keeps the thickness direction (1,
# -0.5 * sign(m)) of the top cap and the end face at -0.5 * sign(m): the volume of the wall stays a box on
# the lattice. The anchor is recomputed from the ink box, so the wall stays on the edge of its cell. Walls
# already on the lattice (abbey, feast, dorm) are left alone, and so are the irregular ones whose base line
# is not a straight wall edge (the abbey benches). A variant already on the lattice whose base sits off the
# line of its plain wall (the low wall, taken from another box) is only moved down or up onto that line.
WALL_ISO_TOL = 0.025
WALL_ISO_TOP_TOL = 0.03


def wall_iso_kind(category):
    """`wall`, `opening`, `corner` or None: the categories that stand in the wall line of a room."""
    if category not in CAT_BOX:
        return None
    if category == "wall_corner":
        return "corner"
    if category.endswith(("_ne", "_nw", "_se", "_sw")):
        if category.startswith("wall_"):
            return "wall"
        if category.startswith(("arch_", "door_open_", "door_barred_")):
            return "opening"
    return None


def _wall_edge_points(art, which, x0, x1):
    w, h = art.size
    alpha = art.getchannel("A").tobytes()
    pts = []
    for x in range(x0, x1):
        ys = range(h - 1, -1, -1) if which == "bottom" else range(h)
        for y in ys:
            if alpha[y * w + x] >= 128:
                pts.append((x, y))
                break
    return pts


def _line_fit(pts):
    n = len(pts)
    if n < 2:
        return None
    sx = sum(p[0] for p in pts)
    sy = sum(p[1] for p in pts)
    sxx = sum(p[0] * p[0] for p in pts)
    sxy = sum(p[0] * p[1] for p in pts)
    den = n * sxx - sx * sx
    if den == 0:
        return None
    m = (n * sxy - sx * sy) / den
    c = (sy - m * sx) / n
    res = sum(abs(y - (m * x + c)) for x, y in pts) / n
    return m, c, res


def _wall_base_line(art, sign):
    """The straight base line of a wall block through the bottom of its ink, with a RANSAC that ignores the
    opening of a door, the leaf of an open door and the curved end of the tile."""
    w, _h = art.size
    pts = _wall_edge_points(art, "bottom", 2, w - 2)
    best = None
    n = len(pts)
    for i in range(0, n, 2):
        x1, y1 = pts[i]
        for j in range(i + 12, n, 2):
            x2, y2 = pts[j]
            if x2 == x1:
                continue
            m = (y2 - y1) / (x2 - x1)
            if m * sign < 0 or not (0.25 <= abs(m) <= 0.95):
                continue
            c = y1 - m * x1
            inliers = [p for p in pts if abs(p[1] - (m * p[0] + c)) <= 1.3]
            if best is None or len(inliers) > best[0]:
                best = (len(inliers), inliers)
    if best is None or best[0] < 12:
        return None
    fit = _line_fit(best[1])
    if fit is None or fit[2] > 1.0:
        return None
    return fit[0], fit[1]


def _wall_top_line(art):
    w, _h = art.size
    pts = _wall_edge_points(art, "top", int(w * 0.2), int(w * 0.8))
    return _line_fit(pts) if len(pts) >= 8 else None


def _iso_warp(art, box, b, d, t):
    """Apply `x' = x, y' = b*x + d*y + t` in cell-relative coordinates and return the cropped art with its
    anchor moved by the same amount, so the wall keeps its place on the cell edge."""
    _w, _h, ax, ay = box
    alpha = art.getchannel("A").tobytes()
    w, h = art.size
    x0, x1 = w, 0
    y0, y1 = h, 0
    for y in range(h):
        row = y * w
        for x in range(w):
            if alpha[row + x] >= 128:
                if x < x0:
                    x0 = x
                if x > x1:
                    x1 = x
                if y < y0:
                    y0 = y
                if y > y1:
                    y1 = y
    x1 += 1
    y1 += 1
    ux = [x0 - ax, x1 - ax]
    uy = [y0 - ay, y1 - ay]
    ys = [b * x + d * y + t for x in ux for y in uy]
    uy0 = math.floor(min(ys))
    uy1 = math.ceil(max(ys))
    ux0 = ux[0]
    w2 = ux[1] - ux[0]
    h2 = uy1 - uy0
    # output (xo, yo) -> input ((xo + ux0) + ax, ((yo + uy0) - b*(xo + ux0) - t)/d + ay)
    data = (1.0, 0.0, float(ux0 + ax), -b / d, 1.0 / d, (uy0 - b * ux0 - t) / d + ay)
    warped = art.transform((w2, h2), Image.AFFINE, data, resample=Image.BILINEAR)
    px = warped.load()
    for y in range(h2):
        for x in range(w2):
            r, g, bl, al = px[x, y]
            if al >= 128:
                px[x, y] = (0, 0, 0, 255) if r + g + bl < 384 else (255, 255, 255, 255)
            else:
                px[x, y] = (0, 0, 0, 0)
    return warped, (w2, h2, -ux0, -uy0)


def iso_walls(mg, tile_arts, geom):
    """Put every wall of the built packs in the 2:1 lattice of the floor (see `wall_iso_kind`)."""
    for zone in sorted(tile_arts):
        tiles = tile_arts[zone]
        boxes = geom[zone]
        ref = {}
        for suffix in ("ne", "nw", "se", "sw"):
            cat = "wall_" + suffix
            if cat not in tiles:
                continue
            box = unpack_box(boxes[cat])
            sign = 1 if suffix in ("ne", "sw") else -1
            line = _wall_base_line(tiles[cat], sign)
            if line is not None:
                ref[suffix] = (line[0], line[0] * box[2] + line[1] - box[3])
        for cat in sorted(tiles):
            kind = wall_iso_kind(cat)
            if kind is None or kind == "corner":
                continue
            art = tiles[cat]
            box = unpack_box(boxes[cat])
            w, h, ax, ay = box
            suffix = cat[-2:]
            top = _wall_top_line(art)
            sign = 1 if suffix in ("ne", "sw") else -1
            line = _wall_base_line(art, sign)
            if line is None:
                continue
            m, c = line
            k = m * ax + c - ay
            target = ref.get(suffix, (m, k))[1]
            if kind == "wall" and zone in WALL_RECTIFY_ZONES:
                # **A wall whose foot and rail the sheet drew apart**: `wall_rectify` puts both on the lattice
                # and levels the height of the face column by column — an affine cannot, it takes the rail as
                # far off as it brings the foot home. The panel is then moved onto the base line of the plain
                # wall of the zone, as every other wall variant is.
                art2, box2 = wall_rectify(art, cat, box)
                if art2 is not art:
                    lines = _wall_face_lines(art2)
                    k2 = lines[0][0] * ax + lines[0][1] - box2[3] if lines is not None else k
                    if abs(k2 - target) > 2.0:
                        art2, box2 = _iso_warp(art2, box2, 0.0, 1.0, target - k2)
                    art2, box2 = mg.trim_box(art2, box2)
                    tiles[cat] = art2
                    boxes[cat] = packed_box(*box2)
                    print("%s %s: wall on the 2:1 lattice %dx%d anchor (%d,%d)" % (
                        zone, cat, box2[0], box2[1], box2[2], box2[3]))
                    continue
            if top is not None and abs(abs(top[0]) - 0.5) <= WALL_ISO_TOP_TOL:
                # The face is on the lattice already: a wall variant that only sits beside its base line
                # (the low wall of another box) is moved onto it, nothing else.
                if kind == "wall" and abs(abs(m) - 0.5) <= 0.035 and abs(k - target) > 2.0:
                    art2, box2 = _iso_warp(art, box, 0.0, 1.0, target - k)
                else:
                    continue
            else:
                if abs(abs(m) - 0.5) <= WALL_ISO_TOL:
                    continue
                d = 1.0 / (abs(m) + 0.5)
                b = 0.5 * sign - d * m
                art2, box2 = _iso_warp(art, box, b, d, target - d * k)
            art2, box2 = mg.trim_box(art2, box2)
            tiles[cat] = art2
            boxes[cat] = packed_box(*box2)
            print("%s %s: wall on the 2:1 lattice %dx%d anchor (%d,%d)" % (zone, cat, box2[0], box2[1],
                                                                          box2[2], box2[3]))
        # The corner is the two plain walls of the zone meeting in the corner cell: `wall_nw` and `wall_ne`
        # are drawn one over the other in cell-relative coordinates, so the corner has the height, the slope,
        # the top cap and the base of the walls it joins. The corner piece of the sheets is drawn at its own
        # scale (it stands over the walls) and in catacombs and courtyard it is an inside corner, so the
        # sheet tile is not used.
        if "wall_corner" not in tiles or "wall_ne" not in tiles or "wall_nw" not in tiles:
            continue
        sheet_corner = tiles["wall_corner"]
        sb = unpack_box(boxes["wall_corner"])
        left = _line_fit(_wall_edge_points(sheet_corner, "bottom", int(sb[0] * 0.16), int(sb[0] * 0.44)))
        right = _line_fit(_wall_edge_points(sheet_corner, "bottom", int(sb[0] * 0.56), int(sb[0] * 0.84)))
        if left is None or right is None or not (left[0] < -0.15 and right[0] > 0.15):
            print("%s wall_corner: the sheet has no outer corner (inside corner); the corner is wall_nw + wall_ne"
                  % zone)
        art_ne, box_ne = tiles["wall_ne"], unpack_box(boxes["wall_ne"])
        art_nw, box_nw = tiles["wall_nw"], unpack_box(boxes["wall_nw"])
        ux0 = min(-box_nw[2], -box_ne[2])
        ux1 = max(box_nw[0] - box_nw[2], box_ne[0] - box_ne[2])
        uy0 = min(-box_nw[3], -box_ne[3])
        uy1 = max(box_nw[1] - box_nw[3], box_ne[1] - box_ne[3])
        corner = Image.new("RGBA", (ux1 - ux0, uy1 - uy0), (0, 0, 0, 0))
        corner.alpha_composite(art_nw, (-box_nw[2] - ux0, -box_nw[3] - uy0))
        corner.alpha_composite(art_ne, (-box_ne[2] - ux0, -box_ne[3] - uy0))
        corner, corner_box = mg.trim_box(corner, (ux1 - ux0, uy1 - uy0, -ux0, -uy0))
        tiles["wall_corner"] = corner
        boxes["wall_corner"] = packed_box(*corner_box)
        print("%s wall_corner: corner built from wall_nw + wall_ne %dx%d anchor (%d,%d)" % (
            zone, corner_box[0], corner_box[1], corner_box[2], corner_box[3]))


def category_art(mg, zone, category, arts):
    base, side = wall_decor_side(category)
    slot = None
    if base is not None:
        slot, _ = slot_spec(zone, base)
        art = arts[slot]
        want = 1 if side == "ne" else -1
        if decor_sign(art, slot) != want:
            art = art.transpose(Image.FLIP_LEFT_RIGHT)
    elif category.startswith("path_"):
        art = path_art(zone, category[len("path_"):], arts)
    else:
        slot, flip = slot_spec(zone, category)
        art = arts[slot]
        if flip or (zone, category) in CATEGORY_FLIP:
            art = art.transpose(Image.FLIP_LEFT_RIGHT)
        if slot == "wood_gate" and category.startswith("wood_gate"):
            return iso_gate(art, 1 if category.endswith("_ne") else -1)
    if (zone, category) in CATEGORY_WARP:
        art = tile_perspective(art)
    if (zone, category) in CATEGORY_ISO:
        art = iso_alchemy_table(art)
    box = CAT_BOX_BY_ZONE.get(zone, {}).get(category)
    if box is None:
        box = CAT_BOX.get(category)
    if box is None:
        return art, tile_box_for(category, art)
    w, h, ax, ay = box
    if is_grid_tile(category):
        art = resize_ink(art, w, h)
        if category in WALL_SHEAR and slot in WALL_SHEAR_SLOTS:
            # **A flat panel hung on a wall** leans with the wall it hangs on: the banner, the painting, the mirror
            # and the tapestry the sheets draw as a frontal sign are sheared to the face of the wall, hanging from
            # the far end (`ax`), so the sign leans down along the wall and never pokes over its cornice.
            k = 0.5 if category.endswith("_ne") else -0.5
            art, off = shear_vertical(art, k, ax)
            return art, (art.width, art.height, ax, ay + off)
        return art, box
    scale = min(1.0, w / float(art.width), h / float(art.height))
    sw = max(1, int(round(art.width * scale)))
    sh = max(1, int(round(art.height * scale)))
    if category == "building":
        # The cottage is a billboard on one cell: its footprint is the 2:1 diamond of its own width, not the
        # 128 px depth the old 552-wide box carried.
        return resize_ink(art, sw, sh), furnish_box(sw, sh)
    art = resize_ink(art, sw, sh)
    if (zone, category) in CATEGORY_ISO:
        return art, furnish_box(sw, sh)
    if (zone, category) in CATEGORY_PERSPECTIVE:
        art = tile_perspective(art)
        target = CATEGORY_PERSPECTIVE[(zone, category)]
        if target is not None and art.width != target:
            h2 = max(1, int(round(art.height * target / float(art.width))))
            art = resize_ink(art, target, h2)
        sw, sh = art.size
        return art, furnish_box(sw, sh)
    return art, (sw, sh, sw // 2, max(1, ay - (h - sh)))


EDGE_NE_SLOTS = {
    "arch", "door_open", "door_barred", "portcullis", "stone_fence", "wood_fence",
    "wood_gate", "low_wall", "ruined_wall", "cracked_wall", "railing", "garden_arch",
}


def slot_suffix(name):
    for suffix in ("ne", "nw", "se", "sw"):
        if name.endswith("_" + suffix):
            return suffix
    return None


def slot_sign(name):
    if name in EDGE_NE_SLOTS:
        return 1
    # **The material of a wall says it is one**: the eight zone sheets of the new wings draw their alternate wall under
    # a name of its own (`plaster_ne`, `timber_ne`, `stone_ne`, `cloth_ne`, `hedge_ne`, `balustrade_sw`), and a name
    # the signer does not know is a pair the extraction leaves as it came, which is how five sheets ended up with the
    # second wall of a room sloping the other way.
    if not any(key in name for key in ("wall", "arch", "arcade", "door", "fence", "gate",
                                       "railing", "portcullis", "low_wall",
                                       "ruined", "cracked", "wainscot", "fresco",
                                       "gothic", "royal", "carved",
                                       "plaster", "timber", "stone", "cloth", "hedge", "balustrade")):
        return 0
    if name.startswith(("floor_", "rug_", "path_")):
        return 0
    suffix = slot_suffix(name)
    if suffix in ("ne", "sw"):
        return 1
    if suffix in ("nw", "se"):
        return -1
    return 0


def top_edge(art, x0, x1):
    w, h = art.size
    alpha = art.getchannel("A").tobytes()
    for y in range(h):
        base = y * w
        for x in range(x0, x1):
            if alpha[base + x] >= 128:
                return y
    return h


def edge_slope(art):
    w, h = art.size
    left = top_edge(art, 0, max(1, w // 4))
    right = top_edge(art, min(w - 1, 3 * w // 4), w)
    return right - left


def normalize_edge_orientation(name, art):
    sign = slot_sign(name)
    if sign == 0:
        return art
    slope = edge_slope(art)
    if (sign > 0 and slope < 0) or (sign < 0 and slope > 0):
        return art.transpose(Image.FLIP_LEFT_RIGHT)
    return art


ZONE_WALL_SLOT = {
    "forest": "wall_ne", "castle": "castle_wall_ne",
    "abbey": "fresco_ne", "catacombs": "wall_ne",
    "throne": "wall_ne", "feast": "wall_ne", "kitchen": "wall_ne", "barracks": "wall_ne",
    "stable": "wall_ne", "alchemy": "wall_ne", "dorm": "wall_ne", "courtyard": "wall_stone_ne",
}
OPENING_SLOTS = {"arch", "arch_ne", "door_open", "door_barred", "portcullis"}


def bottom_slope(art):
    w, h = art.size
    alpha = art.getchannel("A").tobytes()

    def bottom(x0, x1):
        for y in range(h - 1, -1, -1):
            base = y * w
            for x in range(x0, x1):
                if alpha[base + x] >= 128:
                    return y
        return -1

    return bottom(min(w - 1, 3 * w // 4), w) - bottom(0, max(1, w // 4))


def iso_align_opening(art, wall):
    ww, wh = wall.size
    slope = bottom_slope(wall) / float(ww)
    delta = int(round(slope * ww))
    body_h = max(4, wh - delta)
    small = art.resize((ww, body_h), Image.LANCZOS)
    out = Image.new("RGBA", (ww, wh), (0, 0, 0, 0))
    sp = small.load()
    op = out.load()
    for x in range(ww):
        dy = int(round(slope * x))
        for y in range(body_h):
            red, green, blue, alpha = sp[x, y]
            if alpha >= 128:
                op[x, y + dy] = (0, 0, 0, 255) if red < 140 else (255, 255, 255, 255)
    return out


def align_openings(zone, arts):
    wall = arts.get(ZONE_WALL_SLOT.get(zone))
    if wall is None:
        return
    wall_slope = bottom_slope(wall) / float(wall.width)
    if wall_slope <= 0.05:
        return
    for slot in sorted(OPENING_SLOTS & set(arts)):
        art = arts[slot]
        if bottom_slope(art) / float(art.width) < wall_slope * 0.8:
            arts[slot] = iso_align_opening(art, wall)


# **The low wooden gate** (`wood_gate_ne`, `wood_gate_nw`): it stands on the fence line of a cell edge. The generated
# sheets draw it almost from the front —a base of 0.2 where the floor is 2:1—, so it is sheared until the base and
# the top rail follow the edge, cut to the width of the fence and given the box that puts its base on the fence's.
GATE_W = 72
GATE_AX = 8
GATE_LINE = 21.5  # the base line of the fence of a pack, y = +-0.5 x - 21.5 under the centre of the cell


def gate_base(art):
    """The slope of the base of a gate and the y of that line at x = 0."""
    w, h = art.size
    alpha = art.getchannel("A").tobytes()
    xs, ys = [], []
    for x in range(int(w * 0.22), max(int(w * 0.22) + 1, int(w * 0.82))):
        for y in range(h - 1, -1, -1):
            if alpha[y * w + x] >= 128:
                xs.append(x)
                ys.append(y)
                break
    if not xs:
        return 0.0, 0.0
    mx = sum(xs) / float(len(xs))
    my = sum(ys) / float(len(ys))
    den = sum((x - mx) ** 2 for x in xs)
    slope = sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / den if den else 0.0
    return slope, my - slope * mx


def iso_gate(art, sign):
    """The gate art sheared to the 2:1 of the floor, as wide as the fence, with the box that stands it in place."""
    target = 0.5 * sign
    slope, _ = gate_base(art)
    k = target - slope
    w, h = art.size
    nh = h + int(math.ceil(abs(k) * w))
    warped = art.transform((w, nh), Image.Transform.AFFINE,
                           (1, 0, 0, -k, 1, min(0.0, k * w)), resample=Image.Resampling.BICUBIC)
    sh = max(1, int(round(nh * GATE_W / float(w))))
    out = resize_ink(warped, GATE_W, sh)
    _, c = gate_base(out)
    ax = GATE_AX if sign > 0 else GATE_W - GATE_AX
    ay = c + (0.5 if sign > 0 else -0.5) * ax + GATE_LINE
    return out, (GATE_W, sh, ax, max(1, min(sh - 1, int(round(ay)))))


def clean_cell(cell):
    w, h = cell.size
    mask = cell.getchannel("A").point(lambda v: 255 if v >= 128 else 0)
    px = mask.load()
    seen = bytearray(w * h)
    comps = []
    for y in range(h):
        for x in range(w):
            if not px[x, y] or seen[y * w + x]:
                continue
            stack = [(x, y)]
            seen[y * w + x] = 1
            cells = []
            top = y
            while stack:
                cx, cy = stack.pop()
                cells.append((cx, cy))
                if cy < top:
                    top = cy
                for nx, ny in ((cx + 1, cy), (cx - 1, cy), (cx, cy + 1), (cx, cy - 1)):
                    if 0 <= nx < w and 0 <= ny < h and px[nx, ny] and not seen[ny * w + nx]:
                        seen[ny * w + nx] = 1
                        stack.append((nx, ny))
            comps.append((len(cells), top, cells))
    if len(comps) < 2:
        return cell
    big = max(comps, key=lambda c: c[0])
    bleed = [c for c in comps if c is not big and c[1] == 0]
    if not bleed:
        return cell
    out = cell.copy()
    op = out.load()
    for _, _, cells in bleed:
        for cx, cy in cells:
            op[cx, cy] = (0, 0, 0, 0)
    return out


def sheet_cells(mg, sheet, cols_count=8, rows_count=8):
    """Return the inclusive crop boxes of a zone or furnishing sheet, row by row."""
    w, h = sheet.size
    mask = sheet.getchannel("A").point(lambda v: 255 if v >= 128 else 0)
    raw = mask.tobytes()
    cols = [0] * w
    for y in range(h):
        base = y * w
        for x in range(w):
            if raw[base + x]:
                cols[x] += 1
    col_bands = mg.knight_2x_spans(cols, 2)
    if len(col_bands) != cols_count:
        col_bands = [(round(i * w / cols_count), round((i + 1) * w / cols_count) - 1)
                     for i in range(cols_count)]
    rows_by_col = []
    for x0, x1 in col_bands:
        counts = [raw.count(255, y * w + x0, y * w + x1 + 1) for y in range(h)]
        spans = mg.knight_2x_spans(counts, 0)
        rows_by_col.append(spans if len(spans) == rows_count else None)
    if all(spans is not None for spans in rows_by_col):
        cells = [[(col_bands[ci][0], rows_by_col[ci][ri][0],
                   col_bands[ci][1], rows_by_col[ci][ri][1]) for ci in range(cols_count)]
                 for ri in range(rows_count)]
    else:
        row_bands = mg.knight_2x_spans([raw.count(255, y * w, (y + 1) * w) for y in range(h)], 2)
        if len(row_bands) != rows_count:
            row_bands = [(round(i * h / rows_count), round((i + 1) * h / rows_count) - 1)
                         for i in range(rows_count)]
        cells = [[(col_bands[ci][0], row_bands[ri][0], col_bands[ci][1], row_bands[ri][1])
                  for ci in range(cols_count)] for ri in range(rows_count)]
    return cells


def extract_zone_tiles(mg, zone, path):
    sheet = load_sheet(path)
    cells = sheet_cells(mg, sheet)
    arts = {}
    for ri in range(8):
        for ci in range(8):
            x0, y0, x1, y1 = cells[ri][ci]
            cell = clean_cell(sheet.crop((x0, y0, x1 + 1, y1 + 1)))
            bbox = cell.getchannel("A").point(lambda v: 255 if v >= 128 else 0).getbbox()
            if bbox is None:
                raise SystemExit("empty %s tile slot %d,%d" % (zone, ri + 1, ci + 1))
            art = mg.knight_2x_bitmap(cell.crop(bbox))
            name = SLOT_ROWS[zone][ri][ci]
            arts[name] = normalize_edge_orientation(name, art)
    align_openings(zone, arts)
    return arts


def furnish_box(w, h):
    """The anchor of a prop standing on the floor: the centre of a 2:1 footprint as wide as the sprite."""
    return (w, h, w // 2, max(1, h - w // 4))


# The shelves and cabinets are boxes drawn with leaning vertical edges and a base rim off the room's 2:1 axes;
# `iso_shelf` reprojects the lid and the two faces of the body onto a 2:1 box of the same size and own anchor.
FURNISH_BOX_ISO = {"shelf_stocked_nw_se", "shelf_empty_nw_se", "cabinet_nw_se", "cabinet_ne_sw"}
# **The bust on its plinth** is squashed into the box its prompt asked for (88 x 96 for 88 x 131 of ink) and its
# base is drawn with one rim at 0.39 and the other at -0.54; `iso_bust` reads its three axes and sends them to the
# room's with one linear map.
BUST = "castle_statue_bust_facing_sw"
FURNISH_WARDROBES = {
    "castle_bookcase_carved_facing_sw", "castle_bookcase_carved_facing_se",
    "castle_bookcase_carved_facing_ne", "castle_bookcase_carved_facing_nw",
    "castle_display_cabinet_facing_sw", "castle_display_cabinet_facing_se",
    "castle_armoire_facing_sw", "castle_armoire_facing_se",
    "castle_wardrobe_facing_sw", "castle_wardrobe_facing_se",
    "castle_gothic_wardrobe_facing_sw", "castle_gothic_wardrobe_facing_se",
    "castle_chest_of_drawers_facing_sw", "castle_chest_of_drawers_facing_se",
    "castle_linen_cupboard_facing_sw", "castle_linen_cupboard_facing_se",
    "castle_sideboard_facing_sw", "castle_sideboard_facing_se",
}
# The castle cabinets of the room-furniture sheet came out at about 3:1; measure their boundary lines and
# shear/scale each one to the room's 2:1 axes with vertical sides and its original height.
FURNISH_SQUEEZE = 0.72
# These pieces were drawn with their front on the wrong isometric face; mirror them to match their facing name.
FURNISH_FLIP = {
    "castle_wardrobe_facing_sw", "castle_wardrobe_facing_se",
    "castle_gothic_wardrobe_facing_sw", "castle_gothic_wardrobe_facing_se",
    "castle_chest_of_drawers_facing_sw", "castle_chest_of_drawers_facing_se",
    "castle_sideboard_facing_sw", "castle_sideboard_facing_se",
    "castle_bookcase_carved_facing_sw", "castle_bookcase_carved_facing_se",
    "castle_bookcase_carved_facing_ne", "castle_bookcase_carved_facing_nw",
}
# The feast high-back chair was drawn off the room's 2:1 axes; warp it back like the cabinets.
CATEGORY_PERSPECTIVE = {("feast", "chair"): None}
# The feast trestle was drawn along the NW-SE diagonal; mirror it to run along the NE bank rows.
CATEGORY_FLIP = {("feast", "table")}
# The feast trestle also has shallow 0.35/0.42 top edges; warp it to the room's 2:1 axes before sizing it.
CATEGORY_WARP = {("feast", "table")}
# The alchemy bench is drawn with its top face on axes of about +0.53 and -0.34; the affine matrix turns both to
# the room's +-0.50 and leaves its legs vertical.
CATEGORY_ISO = {("alchemy", "table")}


def furnish_boundary(art):
    w, h = art.size
    alpha = art.getchannel("A").load()
    pts = []
    for y in range(h):
        for x in range(w):
            if alpha[x, y] < 128:
                continue
            if (x == 0 or y == 0 or x == w - 1 or y == h - 1 or
                    alpha[x - 1, y] < 128 or alpha[x + 1, y] < 128 or
                    alpha[x, y - 1] < 128 or alpha[x, y + 1] < 128):
                pts.append((x, y))
    return pts


def furnish_slope(pts, positive):
    best_count, best_s = 0, 0.5
    for step in range(27):
        slope = 0.20 + step * 0.025
        signed = slope if positive else -slope
        hist = {}
        for x, y in pts:
            key = math.floor((y - signed * x) / 1.2)
            hist[key] = hist.get(key, 0) + 1
        count = max(hist.values()) if hist else 0
        if count > best_count:
            best_count, best_s = count, slope
    return best_s


# **The bar workbench** (`workbench_nw_se`): the furnishing sheet draws its top skewed, one edge at -0.70 and the
# other at +0.29 where a 2:1 top is +-0.50. A vertical shear and a touch of vertical scale bring both edges to the
# axes of the room and leave the width of the drawing alone, so the counter stays as wide as it was cut —
# `tile_perspective` squeezed it to 72 px.
def workbench_top(art):
    """The slopes of the two edges of the top, from the left corner up to the apex and from there to the right."""
    w, h = art.size
    alpha = art.getchannel("A").tobytes()
    top = [None] * w
    for x in range(w):
        for y in range(h):
            if alpha[y * w + x] >= 128:
                top[x] = y
                break
    xs = [x for x in range(w) if top[x] is not None]
    if len(xs) < 9:
        return -0.5, 0.5
    apex = min(xs, key=lambda x: top[x])

    def fit(x0, x1):
        pts = [(x, top[x]) for x in range(x0, x1) if top[x] is not None]
        if len(pts) < 4:
            return None
        mx = sum(p[0] for p in pts) / len(pts)
        my = sum(p[1] for p in pts) / len(pts)
        den = sum((p[0] - mx) ** 2 for p in pts)
        return sum((p[0] - mx) * (p[1] - my) for p in pts) / den if den else None

    s_l, s_r = fit(xs[0] + 2, apex), fit(apex + 2, xs[-1] - 1)
    if s_l is None or s_r is None:
        return -0.5, 0.5
    return s_l, s_r


def iso_workbench(art):
    s_l, s_r = workbench_top(art)
    span = s_r - s_l
    if span <= 0.1:
        return art
    d = 1.0 / span
    c = 0.5 - d * s_r
    w, h = art.size
    ys = [c * x + d * y for x in (0, w) for y in (0, h)]
    min_y = min(ys)
    nh = max(1, int(math.ceil(max(ys) - min_y)))
    warped = art.transform((w, nh), Image.Transform.AFFINE,
                           (1.0, 0.0, 0.0, -c, 1.0 / d, -min_y / d),
                           resample=Image.Resampling.BICUBIC)
    return resize_ink(warped, w, nh)


def table_top_slopes(art):
    """The two tabletop axes of the alchemy bench, from the straight rim at each corner before the bottles rise."""
    w, h = art.size
    alpha = art.getchannel("A").tobytes()
    top = [None] * w
    for x in range(w):
        for y in range(h):
            if alpha[y * w + x] >= 128:
                top[x] = y
                break
    xs = [x for x in range(w) if top[x] is not None]
    if len(xs) < 24:
        return 0.5, 0.5

    def fit(x0, x1):
        pts = [(x, top[x]) for x in range(x0, x1 + 1) if top[x] is not None]
        if len(pts) < 4:
            return None
        mx = sum(p[0] for p in pts) / len(pts)
        my = sum(p[1] for p in pts) / len(pts)
        den = sum((p[0] - mx) ** 2 for p in pts)
        return sum((p[0] - mx) * (p[1] - my) for p in pts) / den if den else None

    left = fit(xs[0] + 2, xs[0] + max(6, int(w * 0.13)))
    right = fit(xs[-1] - max(6, int(w * 0.14)), xs[-1] - 1)
    if left is None or right is None or left >= 0 or right <= 0:
        return 0.5, 0.5
    return right, -left


def iso_alchemy_table(art):
    """Turn the alchemy bench's tabletop axes to the room's 2:1 axes with an affine matrix (legs stay vertical),
    keeping the sprite's width and cropping the sheared slack, so its volume stays as drawn."""
    s_pos, s_neg = table_top_slopes(art)
    if abs(s_pos - 0.5) < 0.03 and abs(s_neg - 0.5) < 0.03:
        return art
    a = 1.0 / (s_pos + s_neg)
    b = (s_neg - s_pos) / (2.0 * (s_pos + s_neg))
    w, h = art.size
    ys = [a * y + b * x for x in (0, w) for y in (0, h)]
    min_y, max_y = min(ys), max(ys)
    nh = max(1, int(math.ceil(max_y - min_y)))
    warped = art.transform((w, nh), Image.Transform.AFFINE,
                           (1.0, 0.0, 0.0, -b / a, 1.0 / a, min_y / a),
                           resample=Image.Resampling.BICUBIC)
    out = Image.new("RGBA", (w, nh), (0, 0, 0, 0))
    sp, op = warped.load(), out.load()
    for y in range(nh):
        for x in range(w):
            red, green, blue, alpha = sp[x, y]
            if alpha >= 128:
                grey = (red * 299 + green * 587 + blue * 114) // 1000
                op[x, y] = (0, 0, 0, 255) if grey < 140 else (255, 255, 255, 255)
    box = out.getbbox()
    return out.crop(box) if box else out


def _solve2(px, py, ax, ay, bx, by):
    det = ax * by - ay * bx
    return (px * by - py * bx) / det, (ax * py - ay * px) / det


def abbey_table_corners(art):
    """The tabletop corners of the plain oak table (left, back, right, front) from the straight rims of its
    silhouette; the two rims are the table's horizontal axes."""
    w, h = art.size
    alpha = art.getchannel("A").tobytes()
    top = [None] * w
    for x in range(w):
        for y in range(h):
            if alpha[y * w + x] >= 128:
                top[x] = y
                break
    xs = [x for x in range(w) if top[x] is not None]
    if len(xs) < 24:
        return None
    ymin = min(top[x] for x in xs)
    apex = next(x for x in xs if top[x] == ymin)

    def fit(x0, x1):
        pts = [(x, top[x]) for x in range(x0, x1 + 1) if top[x] is not None]
        if len(pts) < 4:
            return None
        mx = sum(p[0] for p in pts) / len(pts)
        my = sum(p[1] for p in pts) / len(pts)
        den = sum((p[0] - mx) ** 2 for p in pts)
        s = sum((p[0] - mx) * (p[1] - my) for p in pts) / den if den else None
        return None if s is None else (s, my - s * mx)

    left, right = fit(xs[0], apex - 2), fit(apex + 2, xs[-1])
    if left is None or right is None:
        return None
    s_bl, b_bl = left
    s_br, b_br = right
    if not (0.15 < s_br < 1.2 and 0.15 < -s_bl < 1.2):
        return None
    lx = float(xs[0])
    rx = float(xs[-1])
    Lc = (lx, s_bl * lx + b_bl)
    Rc = (rx, s_br * rx + b_br)
    bx = (b_br - b_bl) / (s_bl - s_br)
    Bc = (bx, s_bl * bx + b_bl)
    Fc = (Lc[0] + Rc[0] - Bc[0], Lc[1] + Rc[1] - Bc[1])
    return Lc, Bc, Rc, Fc, s_bl, s_br


def iso_abbey_table(art):
    """The plain oak table is drawn from a higher camera than the room: its top edges slope +0.600 and -0.666
    where the room's are +-0.50. The source camera is recovered from those two slopes, the tabletop's real sides
    and the table's height are measured in that camera, and the sprite is reprojected into the room's 2:1 camera
    (the 3D change of projection): the top face is mapped by the camera matrix and the vertical faces (apron and
    legs) by the planes of the two front faces, so the table keeps its size, its real proportions and height."""
    corners = abbey_table_corners(art)
    w, h = art.size
    if corners is None:
        return art, furnish_box(w, h)
    L, B, R, F, s_bl, s_br = corners
    s_pos, s_neg = s_br, -s_bl
    sin_th = min(0.95, math.sqrt(s_pos * s_neg))
    cos_th = math.sqrt(1.0 - sin_th * sin_th)
    ang = math.atan(s_neg / sin_th)
    sin_a, cos_a = math.sin(ang), math.cos(ang)
    eA_s = (sin_a, cos_a * sin_th)
    eB_s = (cos_a, -sin_a * sin_th)
    zS = (0.0, cos_th)
    u = (B[0] - L[0], B[1] - L[1])
    v = (F[0] - L[0], F[1] - L[1])
    LA = math.hypot(*v) / math.hypot(*eA_s)
    LB = math.hypot(*u) / math.hypot(*eB_s)
    eA_t = (0.7071067811865476, 0.3535533905932738)
    eB_t = (0.7071067811865476, -0.3535533905932738)
    cth = 0.8660254037844386
    scale = (R[0] - L[0]) / ((LA + LB) * eA_t[0])
    aT = (eA_t[0] * scale, eA_t[1] * scale)
    bT = (eB_t[0] * scale, eB_t[1] * scale)
    zT = (0.0, cth * scale)
    Ft = (LA * aT[0], LA * aT[1])
    Bt = (LB * bT[0], LB * bT[1])
    Rt = (Ft[0] + Bt[0], Ft[1] + Bt[1])
    alpha = art.getchannel("A").tobytes()
    height = 0.0
    minx = miny = 1e9
    maxx = maxy = -1e9
    for y in range(h):
        for x in range(w):
            if alpha[y * w + x] < 128:
                continue
            al, be = _solve2(x - L[0], y - L[1], v[0], v[1], u[0], u[1])
            if -0.02 <= al <= 1.02 and -0.02 <= be <= 1.02:
                al = min(1.0, max(0.0, al))
                be = min(1.0, max(0.0, be))
                tx = al * Ft[0] + be * Bt[0]
                ty = al * Ft[1] + be * Bt[1]
            elif x <= F[0]:
                a_, h_ = _solve2(x - F[0], y - F[1], eA_s[0], eA_s[1], zS[0], zS[1])
                if h_ < -0.5:
                    continue
                tx = Ft[0] + a_ * aT[0] + h_ * zT[0]
                ty = Ft[1] + a_ * aT[1] + h_ * zT[1]
                height = max(height, h_)
            else:
                b_, h_ = _solve2(x - F[0], y - F[1], eB_s[0], eB_s[1], zS[0], zS[1])
                if h_ < -0.5:
                    continue
                tx = Ft[0] + b_ * bT[0] + h_ * zT[0]
                ty = Ft[1] + b_ * bT[1] + h_ * zT[1]
                height = max(height, h_)
            minx, maxx = min(minx, tx), max(maxx, tx)
            miny, maxy = min(miny, ty), max(maxy, ty)
    if height <= 1.0:
        return art, furnish_box(w, h)
    x0 = int(math.floor(minx)) - 1
    x1 = int(math.ceil(maxx)) + 1
    y0 = int(math.floor(miny)) - 1
    y1 = int(math.ceil(maxy)) + 1
    out_w, out_h = x1 - x0 + 1, y1 - y0 + 1
    src = art.load()

    def sample(xs, ys):
        if xs <= -1 or ys <= -1 or xs >= w or ys >= h:
            return 0.0, 0.0, 0.0, 0.0
        xi, yi = int(math.floor(xs)), int(math.floor(ys))
        fx, fy = xs - xi, ys - yi

        def px(xx, yy):
            if xx < 0 or yy < 0 or xx >= w or yy >= h:
                return (255, 255, 255, 0)
            return src[xx, yy]

        p00, p10, p01, p11 = px(xi, yi), px(xi + 1, yi), px(xi, yi + 1), px(xi + 1, yi + 1)

        def blend(k):
            return ((p00[k] * (1 - fx) + p10[k] * fx) * (1 - fy) +
                    (p01[k] * (1 - fx) + p11[k] * fx) * fy)

        return blend(0), blend(1), blend(2), blend(3)

    out = Image.new("RGBA", (out_w, out_h), (0, 0, 0, 0))
    op = out.load()
    for Y in range(out_h):
        ty = y0 + Y
        for X in range(out_w):
            tx = x0 + X
            al, be = _solve2(tx, ty, Ft[0], Ft[1], Bt[0], Bt[1])
            if -0.01 <= al <= 1.01 and -0.01 <= be <= 1.01:
                xs, ys = L[0] + al * v[0] + be * u[0], L[1] + al * v[1] + be * u[1]
            elif tx <= Ft[0]:
                a_, h_ = _solve2(tx - Ft[0], ty - Ft[1], aT[0], aT[1], zT[0], zT[1])
                if h_ < -0.01:
                    continue
                xs, ys = F[0] + a_ * eA_s[0] + h_ * zS[0], F[1] + a_ * eA_s[1] + h_ * zS[1]
            else:
                b_, h_ = _solve2(tx - Ft[0], ty - Ft[1], bT[0], bT[1], zT[0], zT[1])
                if h_ < -0.01:
                    continue
                xs, ys = F[0] + b_ * eB_s[0] + h_ * zS[0], F[1] + b_ * eB_s[1] + h_ * zS[1]
            red, green, blue, a = sample(xs, ys)
            if a >= 128:
                grey = (red * 299 + green * 587 + blue * 114) / 1000.0
                op[X, Y] = (0, 0, 0, 255) if grey < 140 else (255, 255, 255, 255)
    box = out.getbbox()
    if box is None:
        return art, furnish_box(w, h)
    art2 = out.crop(box)
    midx = Rt[0] / 2.0
    floor_y = Rt[1] / 2.0 + height * scale * cth
    ax = midx - (x0 + box[0])
    ay = floor_y - (y0 + box[1])
    return art2, (art2.width, art2.height, int(round(ax)), int(round(ay)))


def _homography(src, dst):
    """The eight coefficients of the projective map that sends four source points to four destination points."""
    rows, rhs = [], []
    for (x, y), (u, v) in zip(src, dst):
        rows.append([x, y, 1.0, 0.0, 0.0, 0.0, -u * x, -u * y])
        rhs.append(u)
        rows.append([0.0, 0.0, 0.0, x, y, 1.0, -v * x, -v * y])
        rhs.append(v)
    for i in range(8):
        pivot = max(range(i, 8), key=lambda r: abs(rows[r][i]))
        rows[i], rows[pivot] = rows[pivot], rows[i]
        rhs[i], rhs[pivot] = rhs[pivot], rhs[i]
        if abs(rows[i][i]) < 1e-12:
            return None
        for r in range(i + 1, 8):
            f = rows[r][i] / rows[i][i]
            for c in range(i, 8):
                rows[r][c] -= f * rows[i][c]
            rhs[r] -= f * rhs[i]
    sol = [0.0] * 8
    for i in range(7, -1, -1):
        sol[i] = (rhs[i] - sum(rows[i][c] * sol[c] for c in range(i + 1, 8))) / rows[i][i]
    return sol


def _in_quad(quad, x, y):
    sign = None
    for i in range(4):
        ax, ay = quad[i]
        bx, by = quad[(i + 1) % 4]
        cross = (bx - ax) * (y - ay) - (by - ay) * (x - ax)
        if abs(cross) < 1e-9:
            continue
        side = cross > 0
        if sign is None:
            sign = side
        elif side != sign:
            return False
    return True


def shelf_corners(art):
    """The corners of a shelf box: the lid's top face (left, back, right, front) from the straight rims of the
    silhouette and the top of the front vertical edge, and the body's three visible vertical edges (top and
    bottom of the left, front and right ones) from the long dark runs of the drawing."""
    w, h = art.size
    px = art.load()
    top = [None] * w
    bot = [None] * w
    for x in range(w):
        for y in range(h):
            if px[x, y][3] >= 128:
                top[x] = y
                break
        for y in range(h - 1, -1, -1):
            if px[x, y][3] >= 128:
                bot[x] = y
                break
    xs = [x for x in range(w) if top[x] is not None]
    if len(xs) < 24:
        return None
    ymin = min(top[x] for x in xs)
    apex = next(x for x in xs if top[x] == ymin)

    def fit(x0, x1):
        pts = [(x, top[x]) for x in range(x0, x1 + 1) if top[x] is not None]
        if len(pts) < 4:
            return None
        mx = sum(p[0] for p in pts) / len(pts)
        my = sum(p[1] for p in pts) / len(pts)
        den = sum((p[0] - mx) ** 2 for p in pts)
        s = sum((p[0] - mx) * (p[1] - my) for p in pts) / den if den else None
        return None if s is None else (s, my - s * mx)

    left, right = fit(xs[0] + 2, apex - 2), fit(apex + 2, xs[-1] - 2)
    if left is None or right is None:
        return None
    s_bl, b_bl = left
    s_br, b_br = right
    if not (0.15 < s_br < 1.2 and 0.15 < -s_bl < 1.2):
        return None
    lx, rx = float(xs[0]), float(xs[-1])
    L = (lx, s_bl * lx + b_bl)
    R = (rx, s_br * rx + b_br)
    bx = (b_br - b_bl) / (s_bl - s_br)
    B = (bx, s_bl * bx + b_bl)

    def dark(x, y):
        red, green, blue, alpha = px[x, y]
        return alpha >= 128 and (red * 299 + green * 587 + blue * 114) // 1000 < 140

    def runs(x):
        out, st = [], None
        for y in range(h):
            if dark(x, y):
                if st is None:
                    st = y
            elif st is not None:
                out.append((st, y - 1))
                st = None
        if st is not None:
            out.append((st, h - 1))
        return out

    def verticals(x0, x1):
        found = []
        for x in range(x0, x1 + 1):
            for st, en in runs(x):
                if en - st >= 8:
                    found.append((en - st, x, st, en))
        if not found:
            return None
        longest = max(f[0] for f in found)
        return [f for f in found if f[0] >= longest * 0.75]

    def mean(group, edge_x):
        return (sum(k[1] for k in group) / len(group), min(k[2] for k in group),
                max(k[3] for k in group))

    fb = max(xs, key=lambda x: bot[x])
    Fb = (float(fb), float(bot[fb]))
    lefts = verticals(xs[0], xs[0] + int(w * 0.15))
    rights = verticals(xs[-1] - int(w * 0.15), xs[-1])
    mids = verticals(int(xs[0] + w * 0.20), int(xs[0] + w * 0.80))
    if not lefts or not rights or not mids:
        return None
    fronts = [k for k in mids if abs(k[3] - Fb[1]) <= 4]
    if not fronts:
        return None
    left_x = min(k[1] for k in lefts)
    right_x = max(k[1] for k in rights)
    lx_b, lt_y, lb_y = mean([k for k in lefts if k[1] <= left_x + 3], left_x)
    rx_b, rt_y, rb_y = mean([k for k in rights if k[1] >= right_x - 3], right_x)
    nose = min(fronts, key=lambda k: abs(k[1] - Fb[0]))
    fx_b, ft_y, _fb_y = mean([k for k in fronts if abs(k[1] - nose[1]) <= 3], nose[1])
    return (L, B, R, (fx_b, ft_y), (lx_b, lt_y), (fx_b, ft_y), (rx_b, rt_y),
            (lx_b, lb_y), Fb, (rx_b, rb_y))


def _shelf_fit(art, box, tw, th):
    """Scale the corrected shelf to the size its prompt asked for, keeping its aspect and its anchor."""
    if not tw or not th:
        return art, box
    scale = min(tw / float(art.width), th / float(art.height))
    sw = max(1, int(round(art.width * scale)))
    sh = max(1, int(round(art.height * scale)))
    if (sw, sh) == art.size:
        return art, box
    ax = box[2] * sw / float(art.width)
    ay = box[3] * sh / float(art.height)
    return resize_ink(art, sw, sh), (sw, sh, int(round(ax)), int(round(ay)))


def iso_shelf(art, tw=None, th=None):
    """The shelves and cabinets of the room-furniture sheet are boxes drawn with their vertical edges leaning and
    their base rim on other slopes than their top, where the room's boxes have vertical edges and +-0.50 rims.
    The source camera is recovered from the lid's top rims, the lid's and the body's real widths, depth and height
    are measured in it, and the drawing is reprojected into the room's 2:1 camera: the lid's top face and the two
    vertical faces of the body are three planes, each with its own projective map (homography), so the body keeps
    its vertical edges and its size and the lid keeps the overhang it was drawn with."""
    corners = shelf_corners(art)
    w, h = art.size
    if corners is None:
        return _shelf_fit(art, furnish_box(w, h), tw, th)
    L, B, R, F, Lt, Ft, Rt, Lb, Fb, Rb = corners
    v = (F[0] - L[0], F[1] - L[1])
    u = (B[0] - L[0], B[1] - L[1])
    if v[0] < 1.0 or u[0] < 1.0 or R[0] - F[0] < 1.0:
        return _shelf_fit(art, furnish_box(w, h), tw, th)
    s_pos = (v[1] / v[0] + (R[1] - B[1]) / (R[0] - B[0])) / 2.0
    s_neg = (-u[1] / u[0] - (R[1] - F[1]) / (R[0] - F[0])) / 2.0
    if not (0.15 < s_pos < 1.3 and 0.15 < s_neg < 1.3):
        return _shelf_fit(art, furnish_box(w, h), tw, th)
    sin_th = min(0.95, math.sqrt(s_pos * s_neg))
    cos_th = math.sqrt(1.0 - sin_th * sin_th)
    ang = math.atan(s_neg / sin_th)
    eA_s = (math.sin(ang), math.cos(ang) * sin_th)
    eB_s = (math.cos(ang), -math.sin(ang) * sin_th)
    LA = math.hypot(*v) / math.hypot(*eA_s)
    LB = math.hypot(*u) / math.hypot(*eB_s)
    eA_t = (0.7071067811865476, 0.3535533905932738)
    eB_t = (0.7071067811865476, -0.3535533905932738)
    cth = 0.8660254037844386
    scale = (R[0] - L[0]) / ((LA + LB) * eA_t[0])
    aT = (eA_t[0] * scale, eA_t[1] * scale)
    bT = (eB_t[0] * scale, eB_t[1] * scale)
    Ht = (Fb[1] - Ft[1]) / cos_th * cth * scale
    if Ht <= 1.0:
        return _shelf_fit(art, furnish_box(w, h), tw, th)
    Lp = (0.0, 0.0)
    Fp = (LA * aT[0], LA * aT[1])
    Bp = (LB * bT[0], LB * bT[1])
    Rp = (Fp[0] + Bp[0], Fp[1] + Bp[1])
    top_map = _homography([L, F, R, B], [Lp, Fp, Rp, Bp])
    if top_map is None:
        return _shelf_fit(art, furnish_box(w, h), tw, th)

    def lid_x(point):
        den = top_map[6] * point[0] + top_map[7] * point[1] + 1.0
        return (top_map[0] * point[0] + top_map[1] * point[1] + top_map[2]) / den

    xl, xf, xr = lid_x(Lt), lid_x(Ft), lid_x(Rt)
    Tl = (xl, Lp[1] + 0.5 * (xl - Lp[0]))
    Tf = (xf, Tl[1] + 0.5 * (xf - xl))
    Tr = (xr, Tf[1] - 0.5 * (xr - xf))
    Bl = (Tl[0], Tl[1] + Ht)
    Bf = (Tf[0], Tf[1] + Ht)
    Br = (Tr[0], Tr[1] + Ht)
    faces = (
        ((Lp, Fp, Rp, Bp), (L, F, R, B)),
        ((Tl, Tf, Bf, Bl), (Lt, Ft, Fb, Lb)),
        ((Tf, Tr, Br, Bf), (Ft, Rt, Rb, Fb)),
    )
    maps = [_homography(list(tgt), list(src_)) for tgt, src_ in faces]
    if any(m is None for m in maps):
        return _shelf_fit(art, furnish_box(w, h), tw, th)
    quads = [list(tgt) for tgt, _ in faces]
    xs = [p[0] for q in quads for p in q]
    ys = [p[1] for q in quads for p in q]
    x0, x1 = int(math.floor(min(xs))) - 1, int(math.ceil(max(xs))) + 1
    y0, y1 = int(math.floor(min(ys))) - 1, int(math.ceil(max(ys))) + 1
    out = Image.new("RGBA", (x1 - x0 + 1, y1 - y0 + 1), (0, 0, 0, 0))
    src = art.load()
    op = out.load()

    def sample(xs_, ys_):
        if xs_ <= -1 or ys_ <= -1 or xs_ >= w or ys_ >= h:
            return 255, 255, 255, 0
        xi, yi = int(math.floor(xs_)), int(math.floor(ys_))
        fx, fy = xs_ - xi, ys_ - yi

        def px(xx, yy):
            if xx < 0 or yy < 0 or xx >= w or yy >= h:
                return 255, 255, 255, 0
            return src[xx, yy]

        p00, p10, p01, p11 = px(xi, yi), px(xi + 1, yi), px(xi, yi + 1), px(xi + 1, yi + 1)

        def blend(k):
            return ((p00[k] * (1 - fx) + p10[k] * fx) * (1 - fy) +
                    (p01[k] * (1 - fx) + p11[k] * fx) * fy)

        return blend(0), blend(1), blend(2), blend(3)

    for Y in range(out.height):
        ty = y0 + Y
        for X in range(out.width):
            tx = x0 + X
            for quad, m in zip(quads, maps):
                if not _in_quad(quad, tx, ty):
                    continue
                den = m[6] * tx + m[7] * ty + 1.0
                if abs(den) < 1e-9:
                    break
                xs_ = (m[0] * tx + m[1] * ty + m[2]) / den
                ys_ = (m[3] * tx + m[4] * ty + m[5]) / den
                red, green, blue, alpha = sample(xs_, ys_)
                if alpha >= 128:
                    grey = (red * 299 + green * 587 + blue * 114) / 1000.0
                    op[X, Y] = (0, 0, 0, 255) if grey < 140 else (255, 255, 255, 255)
                break
    ink = out.getbbox()
    if ink is None:
        return _shelf_fit(art, furnish_box(w, h), tw, th)
    art2 = out.crop(ink)
    ax = (Bl[0] + Br[0]) / 2.0 - (x0 + ink[0])
    ay = (Bl[1] + Br[1]) / 2.0 - (y0 + ink[1])
    return _shelf_fit(art2, (art2.width, art2.height, int(round(ax)), int(round(ay))), tw, th)


def bust_axes(art):
    """The three axes of a statue's plinth: the left and right rims of the base, fitted on the silhouette under its
    lowest point, and the upright edge, which the plinth draws vertical."""
    w, h = art.size
    px = art.load()
    bot = [None] * w
    for x in range(w):
        for y in range(h - 1, -1, -1):
            if px[x, y][3] >= 128:
                bot[x] = y
                break
    xs = [x for x in range(w) if bot[x] is not None]
    if len(xs) < 20:
        return None
    fb = max(xs, key=lambda x: bot[x])

    def fit(x0, x1):
        pts = [(x, bot[x]) for x in range(x0, x1 + 1) if bot[x] is not None]
        if len(pts) < 6:
            return None
        mx = sum(p[0] for p in pts) / len(pts)
        my = sum(p[1] for p in pts) / len(pts)
        den = sum((p[0] - mx) ** 2 for p in pts)
        if not den:
            return None
        return sum((p[0] - mx) * (p[1] - my) for p in pts) / den

    s_left = fit(xs[0], fb - 3)
    s_right = fit(fb + 3, xs[-1])
    if s_left is None or s_right is None:
        return None
    if not (0.2 < s_left < 1.0 and -1.0 < s_right < -0.2):
        return None
    return (s_left, s_right, 0.0), (float(fb), float(bot[fb]))


def bust_slopes(art):
    """The two rims of the base as two slopes over the panel: the left one and the right one."""
    axes = bust_axes(art)
    if axes is None:
        return 0.5, 0.5
    (s_left, s_right, _lean), _base = axes
    return s_left, -s_right


def _axis_map(src_axes, dst_axes):
    """The linear map of the object's 3D frame: the matrix that sends the two floor axes of the drawing to the two
    floor axes of the room (`x' = a x + b y`, `y' = c x + d y`). A frame that draws its upright edge upright keeps
    it upright under the map and only stretches it, which is what the squashed sheets need."""
    (ax, ay), (bx, by) = src_axes[0], src_axes[1]
    det = ax * by - ay * bx
    if abs(det) < 1e-9:
        return None
    i00, i01, i10, i11 = by / det, -bx / det, -ay / det, ax / det
    (tx1, ty1), (tx2, ty2) = dst_axes[0], dst_axes[1]
    return ((tx1 * i00 + tx2 * i10, tx1 * i01 + tx2 * i11),
            (ty1 * i00 + ty2 * i10, ty1 * i01 + ty2 * i11))


def iso_bust(art, tw=None, th=None):
    """The bust of the room-furniture sheet: its prompt box squashes the ink (88 x 96 for 88 x 131) and its base is
    drawn with one rim at 0.39 and the other at -0.54 where the room has +-0.50. The three axes of the plinth are
    read off the base and sent to the room's with `_axis_map`, the whole drawing is resampled through that map, so
    the rims land on +-0.50 and the upright edges stay upright, and the result is scaled to the size the room asks
    for with the anchor at the front corner of the base."""
    axes = bust_axes(art)
    w, h = art.size
    if axes is None:
        return _shelf_fit(art, furnish_box(w, h), tw, th)
    (s_left, s_right, _lean), _base = axes
    frame = _axis_map([(1.0, s_left), (1.0, s_right)], [(1.0, 0.5), (1.0, -0.5)])
    art2 = _frame_art(art, frame)
    if art2 is None:
        return _shelf_fit(art, furnish_box(w, h), tw, th)
    return _shelf_fit(art2, furnish_box(art2.width, art2.height), tw, th)


def _frame_art(art, frame):
    """The art resampled through the linear frame of the object, 1 bit, cut to its ink. None when the frame has no
    area."""
    if frame is None:
        return None
    (a, b), (c, d) = frame
    det = a * d - b * c
    if abs(det) < 1e-9:
        return None
    w, h = art.size
    ia, ib, ic, id_ = d / det, -b / det, -c / det, a / det
    corners = [(0, 0), (w, 0), (0, h), (w, h)]
    xs = [a * x + b * y for x, y in corners]
    ys = [c * x + d * y for x, y in corners]
    x0, x1 = int(math.floor(min(xs))) - 1, int(math.ceil(max(xs))) + 1
    y0, y1 = int(math.floor(min(ys))) - 1, int(math.ceil(max(ys))) + 1
    out = Image.new("RGBA", (x1 - x0 + 1, y1 - y0 + 1), (0, 0, 0, 0))
    src, op = art.load(), out.load()
    for Y in range(out.height):
        py = y0 + Y
        for X in range(out.width):
            px_ = x0 + X
            sx, sy = ia * px_ + ib * py, ic * px_ + id_ * py
            if sx < -1 or sy < -1 or sx >= w or sy >= h:
                continue
            xi, yi = int(math.floor(sx)), int(math.floor(sy))
            fx, fy = sx - xi, sy - yi
            acc = [0.0, 0.0, 0.0, 0.0]
            for dx, dy, wgt in ((0, 0, (1 - fx) * (1 - fy)), (1, 0, fx * (1 - fy)),
                                (0, 1, (1 - fx) * fy), (1, 1, fx * fy)):
                xx, yy = xi + dx, yi + dy
                if 0 <= xx < w and 0 <= yy < h:
                    p = src[xx, yy]
                    for k in range(4):
                        acc[k] += p[k] * wgt
            if acc[3] >= 128:
                grey = (acc[0] * 299 + acc[1] * 587 + acc[2] * 114) / 1000.0
                op[X, Y] = (0, 0, 0, 255) if grey < 140 else (255, 255, 255, 255)
    ink = out.getbbox()
    if ink is None:
        return None
    return out.crop(ink)


# **The three props drawn off the room's floor axes**. The room draws a floor cell as a 2:1 diamond, `x = X - Y` and
# `y = 0.5 (X + Y) - Z`, and the sheets drew these three with other slopes: the kneelers of the chapel (+0.67 / -0.73,
# and their top rail the same), the chest of the castle wing (its depth at -0.375) and the altar with its candles (the
# long side at +0.30 and the depth at -0.64). Each one is read as the 3D model the sheet drew — the boxes of the piece,
# the vault of the lid, the candles — and re-projected: every surface the model has is sampled from the sheet's own
# projection, so the upright edges keep their pixels and only the floor axes turn to the room's. The matrix that takes
# one projection to the other is the depth shear that keeps `x`: `y' = y + (0.5 - kx) X + (0.5 - ky) Y`, i.e.
# `Z' = Z - (0.5 - kx) X - (0.5 - ky) Y` on the 3D point.
KNEELERS = {"kneeler_chapel_se", "kneeler_chapel_sw"}
KNEELER_BOXES = ((37.35, 62.35, 23.35, 30.35, 35.5, 42.5),   # the rail
                 (41.30, 58.50, 21.50, 32.30, 12.0, 35.5),   # the upright panel
                 (40.00, 58.50, 21.50, 40.00, 0.0, 12.0))    # the base
KNEELER_AXES = (0.70, 0.70)
ALTAR_BOX = (94.5, 151.5, 68.6, 93.5, 0.0, 40.0)
ALTAR_CANDLES = ((103.0, 83.0, 5.0, 40.0, 84.0), (133.0, 71.0, 5.0, 40.0, 84.0))
ALTAR_AXES = (0.298, 0.64)
ALTAR_SIZE = (84, 106)
CHEST_BOX = (70.9, 110.5, 20.6, 70.6, 0.0, 34.0)
CHEST_VAULT = (90.7, 19.8, 26.8, 34.0, 20.6, 70.6)           # centre X, half width, height, rim, Y0, Y1
CHEST_AXES = (0.5, 0.375)
CHEST_SIZE = (92, 82)
SARCO_BOX = (120.5, 166.5, 7.5, 117.5, 0.0, 30.0)
SARCO_LID = (110.0, 166.5, 7.5, 110.0, 30.0, 37.0)
SARCO_AXES = (0.4565, 0.2636)
SARCO_SIZE = (160, 108)
# The plinth of every castle statue is measured off its own drawing (`statue_base`): these are the sprites that
# get the box-and-column walk and not the bust, which has its own `iso_bust`.
CASTLE_STATUES = {
    "castle_statue_king_facing_se", "castle_statue_queen_facing_sw",
    "castle_statue_knight_facing_se", "castle_statue_knight_facing_sw",
    "castle_statue_lion_facing_se", "castle_statue_lion_facing_sw",
    "castle_statue_saint_facing_se", "castle_statue_saint_facing_sw",
}


def _nearer(best, X, Y, Z):
    """Keep the surface point nearest to the viewer: the one with the largest `X + Y`."""
    if best is None or X + Y > best[3]:
        return (X, Y, Z, X + Y)
    return best


def _box_hit(box, x, y, kx, ky, best):
    """The three faces of a box the room sees: the top, the +y face and the +x face."""
    x0, x1, y0, y1, z0, z1 = box
    s = kx + ky
    X = (y + ky * x + z1) / s
    Y = X - x
    if x0 <= X <= x1 and y0 <= Y <= y1:
        best = _nearer(best, X, Y, z1)
    X = x + y1
    if x0 <= X <= x1:
        Z = kx * X + ky * y1 - y
        if z0 <= Z <= z1:
            best = _nearer(best, X, y1, Z)
    Y = x1 - x
    if y0 <= Y <= y1:
        Z = kx * x1 + ky * Y - y
        if z0 <= Z <= z1:
            best = _nearer(best, x1, Y, Z)
    return best


def _vault_hit(vault, x, y, kx, ky, best):
    """The half ellipse of a lid along Y."""
    xm, ra, rb, zb, y0, y1 = vault
    s = kx + ky
    k = ky * x + y + zb
    a1 = 1.0 / (ra * ra) + (s * s) / (rb * rb)
    a2 = -2.0 * xm / (ra * ra) - 2.0 * k * s / (rb * rb)
    a3 = (xm / ra) ** 2 + (k / rb) ** 2 - 1.0
    disc = a2 * a2 - 4 * a1 * a3
    if disc < 0:
        return best
    for X in ((-a2 + math.sqrt(disc)) / (2 * a1), (-a2 - math.sqrt(disc)) / (2 * a1)):
        Y = X - x
        Z = s * X - ky * x - y
        if y0 <= Y <= y1 and Z >= zb - 1e-6:
            best = _nearer(best, X, Y, Z)
    return best


def _candle_hit(candle, x, y, kx, ky, best):
    """A candle standing on the top: a vertical cylinder."""
    cx, cy, r, z0, z1 = candle
    b = -2.0 * (cx + cy + x)
    c = cx * cx + (x + cy) ** 2 - r * r
    disc = b * b - 8.0 * c
    if disc < 0:
        return best
    for X in ((-b + math.sqrt(disc)) / 4.0, (-b - math.sqrt(disc)) / 4.0):
        Z = kx * X + ky * (X - x) - y
        if z0 <= Z <= z1:
            best = _nearer(best, X, X - x, Z)
    return best


def _reproject(art, hit, kx, ky, pad=40):
    """The art through the 3D model: `hit` answers the surface point of the piece over a pixel of the room's
    projection, and the pixel is sampled where the sheet's own projection (`kx`, `ky`) draws that point."""
    w, h = art.size
    src = art.load()
    out = Image.new("RGBA", (w, h + pad * 2), (0, 0, 0, 0))
    op = out.load()
    for Y in range(out.height):
        y = Y - pad
        for x in range(w):
            best = hit(x, y)
            if best is None:
                continue
            X, Yw, Z, _ = best
            sy = kx * X + ky * Yw - Z
            yi = int(math.floor(sy))
            fy = sy - yi
            acc = [0.0, 0.0, 0.0, 0.0]
            for dy, wgt in ((0, 1.0 - fy), (1, fy)):
                yy = yi + dy
                if 0 <= yy < h:
                    p = src[x, yy]
                    for k in range(4):
                        acc[k] += p[k] * wgt
            if acc[3] >= 128:
                grey = (acc[0] * 299 + acc[1] * 587 + acc[2] * 114) / 1000.0
                op[x, Y] = (0, 0, 0, 255) if grey < 140 else (255, 255, 255, 255)
    ink = out.getbbox()
    return out.crop(ink) if ink else art


def _column_reproject(art, hit, kx, ky, stamp=()):
    """The same model walked the other way round: `x` is the same in both projections, so the boxes tell where
    every row of a column lands, and the drawing above or below them travels with the box it touches instead of
    being cut off (`_reproject` can only see what the boxes cover). `stamp` are pieces put back after the walk in
    the room's own coordinates: a piece standing over the model cannot follow it."""
    w, h = art.size
    src = art.load()
    maps = []
    for x in range(w):
        rows = {}
        for y in range(h):
            best = hit(x, y)
            if best is not None:
                rows[y] = 0.5 * (best[0] + best[1]) - best[2]
        if not rows:
            maps.append(None)
            continue
        top, bottom = min(rows), max(rows)
        col = []
        for y in range(h):
            if y in rows:
                col.append(rows[y])
            elif y < top:
                col.append(rows[top] + (y - top))
            else:
                col.append(rows[bottom] + (y - bottom))
        maps.append(col)
    ys = [v for col in maps if col for v in col]
    first, last = int(math.floor(min(ys))), int(math.ceil(max(ys)))
    out = Image.new("RGBA", (w, last - first + 1), (0, 0, 0, 0))
    op = out.load()
    for x, col in enumerate(maps):
        if col is None:
            continue
        lo, hi = int(math.floor(col[0])), int(math.ceil(col[h - 1]))
        j = 0
        for dest in range(lo, hi + 1):
            while j + 1 < h and abs(col[j + 1] - dest) <= abs(col[j] - dest):
                j += 1
            red, green, blue, alpha = src[x, j]
            if alpha >= 128:
                grey = (red * 299 + green * 587 + blue * 114) // 1000
                op[x, dest - first] = (0, 0, 0, 255) if grey < 140 else (255, 255, 255, 255)
    for sx, sy, tile in stamp:
        out.paste(tile, (int(round(sx)), int(round(sy - first))), tile)
    ink = out.getbbox()
    return out.crop(ink) if ink else art


def iso_kneeler(art, mirror=False):
    """The kneeler of the chapel re-projected from +-0.70 to the room's +-0.50; the `_sw` drawing is the same piece
    the other way round, so it goes through the model mirrored and comes back."""
    src = art.transpose(Image.FLIP_LEFT_RIGHT) if mirror else art

    def hit(x, y):
        best = None
        for box in KNEELER_BOXES:
            best = _box_hit(box, x, y, 0.5, 0.5, best)
        return best

    out = _reproject(src, hit, *KNEELER_AXES)
    return out.transpose(Image.FLIP_LEFT_RIGHT) if mirror else out


def iso_altar(art):
    """The altar with its candles re-projected: the long side from +0.30 and the depth from -0.64 to +-0.50."""
    if art.size != ALTAR_SIZE:
        return art

    def hit(x, y):
        best = _box_hit(ALTAR_BOX, x, y, 0.5, 0.5, None)
        for candle in ALTAR_CANDLES:
            best = _candle_hit(candle, x, y, 0.5, 0.5, best)
        return best

    return _reproject(art, hit, *ALTAR_AXES)


def iso_chest(art):
    """The chest of the castle wing re-projected: the depth from -0.375 to -0.50. The other sheets draw their own
    chest (other sizes), and they are left as they are."""
    if art.size != CHEST_SIZE:
        return None

    def hit(x, y):
        best = _box_hit(CHEST_BOX, x, y, 0.5, 0.5, None)
        return _vault_hit(CHEST_VAULT, x, y, 0.5, 0.5, best)

    return _reproject(art, hit, *CHEST_AXES)


def iso_sarcophagus(art):
    """The sarcophagus with its effigy: the floor axes of the sheet are +0.457 and -0.264, and the room draws
    +-0.50. The cornice of the lid and the effigy rise over the boxes, so the walk is the column one."""
    if art.size != SARCO_SIZE:
        return art

    def hit(x, y):
        best = _box_hit(SARCO_LID, x, y, SARCO_AXES[0], SARCO_AXES[1], None)
        return _box_hit(SARCO_BOX, x, y, SARCO_AXES[0], SARCO_AXES[1], best)

    return _column_reproject(art, hit, *SARCO_AXES)


def statue_base(art):
    """The plinth of a castle statue, read off its own drawing: the two floor axes on the bottom rim of the
    silhouette, the three corners of that rim and the height of the plinth up to the widest band of the outline.
    None when the rim does not hold enough columns to be measured."""
    w, h = art.size
    alpha = art.getchannel("A").load()
    bottom = [None] * w
    for x in range(w):
        for y in range(h - 1, -1, -1):
            if alpha[x, y] >= 128:
                bottom[x] = y
                break
    xs = [x for x in range(w) if bottom[x] is not None]
    if len(xs) < 24:
        return None
    front = max(xs, key=lambda x: bottom[x])
    left, right = xs[0], xs[-1]

    def slope(x0, x1):
        pts = [(x, bottom[x]) for x in range(x0, x1 + 1) if bottom[x] is not None]
        if len(pts) < 8:
            return None
        mx = sum(p[0] for p in pts) / len(pts)
        my = sum(p[1] for p in pts) / len(pts)
        den = sum((p[0] - mx) ** 2 for p in pts)
        if den == 0.0:
            return None
        return sum((p[0] - mx) * (p[1] - my) for p in pts) / den

    kx, kr = slope(left, front - 2), slope(front + 2, right)
    if kx is None or kr is None or kx < 0.15 or kr > -0.15:
        return None
    ky = -kr
    # The left corner of the rim sits at X0 = Y1, the front corner at X1 - Y1 = front, the right one at X1 - Y0.
    y1 = (bottom[left] - kx * left) / (kx + ky)
    x0 = y1 + left
    x1 = y1 + front
    y0 = x1 - right
    widths = [sum(1 for x in range(w) if alpha[x, y] >= 128) for y in range(h)]
    widest = max(widths)
    top = min(y for y in range(h) if widths[y] >= widest - 1)
    return kx, ky, (x0, x1, y0, y1), bottom[front] - top


def iso_statue(art):
    """The castle statues: their plinths were drawn on floor axes of +0.30..+0.37 and -0.35..-0.42 where the room
    draws +-0.50. The plinth goes through its box up to its top and the figure over it is carried by the column
    walk, so the base lands on the room's axes and the figure keeps the height it was drawn with — an affine
    change of the axes would have made the statue half as tall again."""
    got = statue_base(art)
    if got is None:
        return art
    kx, ky, (x0, x1, y0, y1), plinth = got
    box = (x0, x1, y0, y1, 0.0, float(plinth))

    def hit(x, y):
        return _box_hit(box, x, y, kx, ky, None)

    return _column_reproject(art, hit, kx, ky)


# **The four-poster bed** of the castle wing is drawn in perspective: the sheet lays its base on +0.332/+0.462 but
# its canopy on +0.332/+0.315, where the room draws +-0.50 both ways. The canopy is a plane of its own, so its four
# corners go through the homography of that plane before the walk and the two boxes then send the base and the
# canopy to the room's axes while the posts keep the height they were drawn with.
BED_BODY = (155.8, 211.8, 80.8, 155.8, 0.0, 88.5)
BED_CANOPY = (158.0, 209.6, 81.35, 155.25, 88.5, 93.5)
BED_CANOPY_QUAD = ((0.0, 29.8), (73.9, 6.8), (126.7, 23.7), (51.6, 47.8))
BED_AXES = (0.332, 0.462)
BED_CORNER_DROP = (0.0, 0.0, 0.0, 0.0)  # rows each canopy corner (left, back, right, front) goes down
# The finials, as the drawing has them: the centre and the radius of the ball of each corner (left, back, right,
# front). They are copied, not redrawn: the sheet draws them smaller the further back the corner is.
BED_BALLS = ((9.0, 23.5, 7.5), (78.5, 3.5, 7.5), (126.0, 16.5, 7.5), (55.0, 39.0, 7.5))
BED_SIZE = (132, 140)
BEDS = {"castle_bed_four_poster_facing_se", "castle_bed_four_poster_facing_sw"}


def _in_poly(poly, px, py):
    """Even-odd crossing test, for the polygon of more than four corners the band of a piece needs."""
    inside = False
    n = len(poly)
    for i in range(n):
        x1, y1 = poly[i]
        x2, y2 = poly[(i + 1) % n]
        if (y1 > py) != (y2 > py) and px < x1 + (py - y1) * (x2 - x1) / (y2 - y1):
            inside = not inside
    return inside


def _quad_rectify(art, src, dst, pad, drop=0.0):
    """The drawing inside the `src` quadrilateral resampled into the `dst` one — the canopy sent to the shape the
    floor's axes give it — on a canvas `pad` rows taller, the rest of the drawing left where it is. `drop` also
    takes the band that hangs `drop` rows under the two near edges of the quad, which is the valance of the
    canopy: it was drawn with the same flat axes and would keep the ceiling looking flat."""
    w, h = art.size
    px = art.load()
    out = Image.new("RGBA", (w, h + pad), (0, 0, 0, 0))
    out.paste(art, (0, pad))
    op = out.load()
    m = _homography(dst, src)
    if m is None:
        return out
    poly = list(dst)
    if drop:
        fwd = _homography(src, dst)
        low = {}
        for i in (0, 2, 3):
            sx, sy = src[i][0], src[i][1] + drop
            den = fwd[6] * sx + fwd[7] * sy + 1.0
            low[i] = ((fwd[0] * sx + fwd[1] * sy + fwd[2]) / den,
                      (fwd[3] * sx + fwd[4] * sy + fwd[5]) / den)
        poly = [dst[0], dst[1], dst[2], low[2], low[3], low[0]]
    xs = [p[0] for p in poly]
    ys = [p[1] for p in poly]
    for y in range(int(math.floor(min(ys))), int(math.ceil(max(ys))) + 1):
        for x in range(int(math.floor(min(xs))), int(math.ceil(max(xs))) + 1):
            if not (0 <= x < w and 0 <= y + pad < h + pad) or not _in_poly(poly, x, y):
                continue
            den = m[6] * x + m[7] * y + 1.0
            xi = int(round((m[0] * x + m[1] * y + m[2]) / den))
            yi = int(round((m[3] * x + m[4] * y + m[5]) / den))
            red = green = blue = alpha = 0
            if 0 <= xi < w and 0 <= yi < h:
                red, green, blue, alpha = px[xi, yi]
            if alpha >= 128:
                op[x, y + pad] = (0, 0, 0, 255) if (red * 299 + green * 587 + blue * 114) // 1000 < 140 \
                    else (255, 255, 255, 255)
            else:
                op[x, y + pad] = (0, 0, 0, 0)
    return out


def _ball(art, cx, cy, radius):
    """The ball of a corner of the drawing, cut round: the piece itself, at its own size, on a transparent tile."""
    n = int(math.ceil(radius)) * 2 + 1
    tile = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    tp = tile.load()
    px = art.load()
    w, h = art.size
    for y in range(n):
        for x in range(n):
            dx, dy = x - radius, y - radius
            if dx * dx + dy * dy > radius * radius:
                continue
            qx, qy = int(round(cx + dx)), int(round(cy + dy))
            if 0 <= qx < w and 0 <= qy < h:
                red, green, blue, alpha = px[qx, qy]
                if alpha >= 128:
                    tp[x, y] = (0, 0, 0, 255) if (red * 299 + green * 587 + blue * 114) // 1000 < 140 \
                        else (255, 255, 255, 255)
    return tile


def iso_bed(art, mirror=False):
    """The four-poster bed: the canopy is drawn flat, so its quad is rectified to the floor's axes and the piece
    walks its two boxes. The `_se` drawing is the same piece the other way round, so it goes through the model
    mirrored and comes back."""
    if art.size != BED_SIZE:
        return art
    src = art.transpose(Image.FLIP_LEFT_RIGHT) if mirror else art
    kx, ky = BED_AXES
    x0, x1, y0, y1, _, z = BED_CANOPY
    dst = [(X - Y, kx * X + ky * Y - z + d)
           for (X, Y), d in zip(((x0, y1), (x0, y0), (x1, y0), (x1, y1)), BED_CORNER_DROP)]
    pad = 16
    flat = _quad_rectify(src, BED_CANOPY_QUAD, dst, pad, drop=12)

    def hit(x, y):
        best = _box_hit(BED_CANOPY, x, y - pad, kx, ky, None)
        return _box_hit(BED_BODY, x, y - pad, kx, ky, best)

    stamps = []
    for i, ((bcx, bcy, br), (X, Y)) in enumerate(zip(BED_BALLS, ((x0, y1), (x0, y0), (x1, y0), (x1, y1)))):
        tile = _ball(src, bcx, bcy, br)
        ox = bcx - BED_CANOPY_QUAD[i][0]     # where the ball sits over its corner in the drawing
        oy = bcy - BED_CANOPY_QUAD[i][1]
        stamps.append((X - Y + ox - br, 0.5 * (X + Y) - z + oy - br, tile))
    out = _column_reproject(flat, hit, kx, ky, stamp=stamps)
    return out.transpose(Image.FLIP_LEFT_RIGHT) if mirror else out


def furnish_perspective(art, name):
    if name == "workbench_nw_se":
        return iso_workbench(art)
    if name in KNEELERS:
        return iso_kneeler(art, name.endswith("_sw"))
    if name == "altar_candles_nw_se":
        return iso_altar(art)
    if name == "sarcophagus_effigy_ne_sw":
        return iso_sarcophagus(art)
    if name in CASTLE_STATUES:
        return iso_statue(art)
    if name in BEDS:
        return iso_bed(art, name.endswith("_se"))
    if name not in FURNISH_WARDROBES:
        return art
    pts = furnish_boundary(art)
    s_pos, s_neg = furnish_slope(pts, True), furnish_slope(pts, False)
    w, h = art.size
    d = (s_neg - s_pos) / 2.0
    a = h / (h + abs(d) * w)
    k = a * (s_pos + s_neg)
    b = a * d
    if not (0.5 < k < 1.1 and 0.5 < a < 1.05):
        a, k, b = 1.0, FURNISH_SQUEEZE, 0.0
    nw = max(1, int(round(w * k)))
    ys = [a * y + b * (x - w / 2) for x in (0, w) for y in (0, h)]
    min_y, max_y = min(ys), max(ys)
    nh = max(1, int(math.ceil(max_y - min_y)))
    cy = -min_y
    warped = art.transform((nw, nh), Image.Transform.AFFINE,
                           (1.0 / k, 0, w / 2 - (nw / 2) / k,
                            -b / (a * k), 1.0 / a, b * (nw / 2) / (a * k) - cy / a),
                           resample=Image.Resampling.BICUBIC)
    out = Image.new("RGBA", (nw, nh), (0, 0, 0, 0))
    sp, op = warped.load(), out.load()
    for y in range(nh):
        for x in range(nw):
            red, green, blue, alpha = sp[x, y]
            if alpha >= 128:
                grey = (red * 299 + green * 587 + blue * 114) // 1000
                op[x, y] = (0, 0, 0, 255) if grey < 140 else (255, 255, 255, 255)
    if name in FURNISH_FLIP:
        out = out.transpose(Image.FLIP_LEFT_RIGHT)
    return out


def tile_perspective(art):
    pts = furnish_boundary(art)
    s_pos, s_neg = furnish_slope(pts, True), furnish_slope(pts, False)
    w, h = art.size
    d = (s_neg - s_pos) / 2.0
    a = h / (h + abs(d) * w)
    k = a * (s_pos + s_neg)
    b = a * d
    if not (0.5 < k < 1.3 and 0.5 < a < 1.05):
        return art
    nw = max(1, int(round(w * k)))
    ys = [a * y + b * (x - w / 2) for x in (0, w) for y in (0, h)]
    min_y, max_y = min(ys), max(ys)
    nh = max(1, int(math.ceil(max_y - min_y)))
    cy = -min_y
    warped = art.transform((nw, nh), Image.Transform.AFFINE,
                           (1.0 / k, 0, w / 2 - (nw / 2) / k,
                            -b / (a * k), 1.0 / a, b * (nw / 2) / (a * k) - cy / a),
                           resample=Image.Resampling.BICUBIC)
    out = Image.new("RGBA", (nw, nh), (0, 0, 0, 0))
    sp, op = warped.load(), out.load()
    for y in range(nh):
        for x in range(nw):
            red, green, blue, alpha = sp[x, y]
            if alpha >= 128:
                grey = (red * 299 + green * 587 + blue * 114) // 1000
                op[x, y] = (0, 0, 0, 255) if grey < 140 else (255, 255, 255, 255)
    return out


# **The abbey chairs** of the furnishing sheet are drawn four times at four different sizes, and the back-facing
# pair is a third shorter than the front-facing one, so the old 2:1 warp and 48 x 46 box turned the chair seen
# from behind into a child's chair. The front tile is the one chair of the room: `abbey_chairs` keeps it as it
# is and renders the back view from a small 3D model of its parts (the seat slab, the four posts, the backrest
# board and the four stretchers) in the room's 2:1 camera, textured with the wood of the front tile. The seat is
# the same 48 x 24 diamond 23 px over the anchor in all four sprites, the chair has one volume, and the pairs are
# exact mirrors; the back sprites are 8 px shorter only because the backrest is at the near side of the footprint.
CHAIR_SIDE = 48.0 / math.sqrt(2.0)
CHAIR_HALF = CHAIR_SIDE / 2.0
CHAIR_SEAT_Z = 23.0
CHAIR_SLAB_T = 5.0
CHAIR_LEG = 6.4
CHAIR_POST_Z = 45.0
CHAIR_BOARD_Z = (24.6, 42.6)
CHAIR_RAIL_Z = (10.5, 15.5)
CHAIR_LINE = 1.3


def _chair_proj(view, x, y, z):
    """A point of the chair in the room's 2:1 camera, measured from the centre of its footprint."""
    if view == "sw":
        return (0.70710678 * (x - y), 0.35355339 * (x + y) - z)
    return (0.70710678 * (y - x), -0.35355339 * (x + y) - z)


def _chair_unproj(view, sx, sy, const, plane):
    """The point of the chair drawn at screen (sx, sy) on the plane `const` of its own axis `plane`."""
    if plane == "z":
        a = sx / 0.70710678
        b = (sy + const) / 0.35355339
        return ((a + b) / 2.0, (b - a) / 2.0, const)
    if view == "sw":
        if plane == "y":
            x = sx / 0.70710678 + const
            return (x, const, 0.35355339 * (x + const) - sy)
        y = const - sx / 0.70710678
        return (const, y, 0.35355339 * (const + y) - sy)
    if plane == "y":
        x = const - sx / 0.70710678
        return (x, const, -0.35355339 * (x + const) - sy)
    y = sx / 0.70710678 + const
    return (const, y, -0.35355339 * (const + y) - sy)


def abbey_chair_front(mg, art):
    """The chair of the front tile on the 2:1 camera: the sheet's SW drawing at 48 x 68 (box 24, 57)."""
    return mg.trim_box(resize_ink(tile_perspective(art), 48, 70), furnish_box(48, 70))


def abbey_chair_back(base, box, ss=8):
    """The same chair half a turn round: the 3D model in the room's 2:1 camera on the front tile's wood."""
    ax, ay = box[2], box[3]
    h, leg = CHAIR_HALF, CHAIR_LEG
    z_seat, z_slab, z_post = CHAIR_SEAT_Z, CHAIR_SEAT_Z - CHAIR_SLAB_T, CHAIR_POST_Z
    z_b0, z_b1 = CHAIR_BOARD_Z
    z_r0, z_r1 = CHAIR_RAIL_Z
    bx0, bx1 = -h + leg, h - leg
    lw = max(1, int(round(CHAIR_LINE * ss)))
    xmin, xmax, ymin, ymax = -26.0, 26.0, -52.0, 14.0
    tw, th = int(xmax - xmin), int(ymax - ymin)
    canvas = Image.new("RGBA", (tw * ss, th * ss), (0, 0, 0, 0))
    draw = ImageDraw.Draw(canvas)
    bp = base.load()
    bw, bh = base.size

    def at(x, y, z):
        sx, sy = _chair_proj("ne", x, y, z)
        return ((sx - xmin) * ss, (sy - ymin) * ss)

    def face(pts, fill=(255, 255, 255, 255)):
        draw.polygon(pts, fill=fill, outline=(0, 0, 0, 255), width=lw)

    def wood(pts, plane, const):
        px_pts = [at(*p) for p in pts]
        layer = Image.new("RGBA", (tw, th), (255, 255, 255, 255))
        lp = layer.load()
        for py in range(th):
            sy = ymin + py + 0.5
            for px in range(tw):
                loc = _chair_unproj("ne", xmin + px + 0.5, sy, const, plane)
                bsx, bsy = _chair_proj("sw", *loc)
                x, y = int(math.floor(bsx + ax)), int(math.floor(bsy + ay))
                if 0 <= x < bw and 0 <= y < bh:
                    lp[px, py] = bp[x, y]
        mask = Image.new("L", (tw * ss, th * ss), 0)
        ImageDraw.Draw(mask).polygon(px_pts, fill=255)
        canvas.paste(layer.resize((tw * ss, th * ss), Image.Resampling.NEAREST), (0, 0), mask)
        draw.polygon(px_pts, outline=(0, 0, 0, 255), width=lw)

    def box3(x0, x1, y0, y1, z0, z1, cap=False):
        # the faces the room sees in this view: the chair's left (-x) and its back (-y)
        face([at(x0, y0, z0), at(x0, y1, z0), at(x0, y1, z1), at(x0, y0, z1)])
        face([at(x0, y0, z0), at(x1, y0, z0), at(x1, y0, z1), at(x0, y0, z1)])
        if cap:
            face([at(x0, y0, z1), at(x1, y0, z1), at(x1, y1, z1), at(x0, y1, z1)])

    # the front legs, the slab's two visible sides, the seat, the stretchers, the board and the back posts
    box3(h - leg, h, h - leg, h, 0, z_slab)
    box3(-h, -h + leg, h - leg, h, 0, z_slab)
    face([at(-h, -h, z_slab), at(h, -h, z_slab), at(h, -h, z_seat), at(-h, -h, z_seat)])
    face([at(-h, -h, z_slab), at(-h, h, z_slab), at(-h, h, z_seat), at(-h, -h, z_seat)])
    wood([(-h, h, z_seat), (-h, -h, z_seat), (h, -h, z_seat), (h, h, z_seat)], "z", z_seat)
    face([at(bx0, -h, z_r0), at(bx1, -h, z_r0), at(bx1, -h, z_r1), at(bx0, -h, z_r1)])
    face([at(-h, -h + leg, z_r0), at(-h, h - leg, z_r0), at(-h, h - leg, z_r1), at(-h, -h + leg, z_r1)])
    wood([(bx0, -h, z_b1), (bx1, -h, z_b1), (bx1, -h, z_b0), (bx0, -h, z_b0)], "y", -h)
    box3(h - leg, h, -h, -h + leg, 0, z_post, cap=True)
    box3(-h, -h + leg, -h, -h + leg, 0, z_post, cap=True)

    small = canvas.resize((tw, th), Image.Resampling.BOX)
    out = Image.new("RGBA", (tw, th), (0, 0, 0, 0))
    sp, op = small.load(), out.load()
    for y in range(th):
        for x in range(tw):
            red, green, blue, alpha = sp[x, y]
            if alpha >= 128:
                grey = (red * 299 + green * 587 + blue * 114) // 1000
                op[x, y] = (0, 0, 0, 255) if grey < 140 else (255, 255, 255, 255)
    ink = out.getchannel("A").point(lambda v: 255 if v >= 128 else 0).getbbox()
    if ink is None:
        return base, box
    x0, y0, x1, y1 = ink
    art = out.crop(ink)
    return art, (art.width, art.height, int(round(-xmin - x0)), int(round(-ymin - y0)))


def abbey_chairs(mg, arts):
    """The four faces of the abbey chair: the sheet's front tile and its 3D back view, in exact mirrors."""
    front = abbey_chair_front(mg, arts["chair_abbey_facing_sw"])
    back = abbey_chair_back(*front)
    out = {
        "chair_abbey_facing_sw": front,
        "chair_abbey_facing_ne": back,
    }
    for src, dst in (("chair_abbey_facing_sw", "chair_abbey_facing_se"),
                     ("chair_abbey_facing_ne", "chair_abbey_facing_nw")):
        art, box = out[src]
        out[dst] = (art.transpose(Image.FLIP_LEFT_RIGHT), (box[0], box[1], box[0] - box[2], box[3]))
    return out


def extract_furnish(mg, path, slots, cols_count=8, rows_count=8, raw=()):
    """The props of one furnishing sheet, each cut out of its slot and scaled to the size its prompt asked."""
    sheet = load_sheet(path)
    cells = sheet_cells(mg, sheet, cols_count, rows_count)
    arts = {}
    for ri in range(rows_count):
        for ci in range(cols_count):
            slot = slots[ri * cols_count + ci]
            if slot is None:
                continue
            name, w, h = slot
            x0, y0, x1, y1 = cells[ri][ci]
            cell = clean_cell(sheet.crop((x0, y0, x1 + 1, y1 + 1)))
            bbox = cell.getchannel("A").point(lambda v: 255 if v >= 128 else 0).getbbox()
            if bbox is None:
                raise SystemExit("empty %s slot %d,%d" % (name, ri + 1, ci + 1))
            art = mg.knight_2x_bitmap(cell.crop(bbox))
            if name not in raw:
                art = resize_ink(art, w, h)
            # The sheet draws the sarcophagus along NW-SE; its name and layout expect NE-SW.
            if name == "sarcophagus_effigy_ne_sw":
                art = art.transpose(Image.FLIP_LEFT_RIGHT)
            arts[name] = art
    return arts


# **The clipped hedge is a box, not a wall bay**: its 2:1 re-projection scales the height of the sheet's block, so its
# canvas is taller than the 64 px of the other panels, with 12 px under the cell centre line for the front skirt.
HEDGE_H = 88
HEDGE_SKIRT = 12


def abbey_slot_box(name, w, h):
    if name.startswith("floor_"):
        return (w, h, w // 2, h // 2)
    panel = name.startswith(("wall_", "arcade_", "door_", "arch_", "lavatorium_wall_", "hedge_"))
    if panel:
        # **The clipped hedge pieces are centred on their cell**: the anchor is the middle of the hedge run so the
        # block sits in the middle of its tile instead of on the cell edge.
        if name.startswith("hedge_"):
            ay = HEDGE_H - HEDGE_SKIRT
            if name.endswith("_ne") or name.endswith("_se"):
                return (w, HEDGE_H, 40, ay - 16)
            if name.endswith("_nw") or name.endswith("_sw"):
                return (w, HEDGE_H, 32, ay - 16)
        if name.endswith("_ne"):
            return (w, h, 8, h - 4)
        if name.endswith("_nw"):
            return (w, h, 64, h - 4)
        if name.endswith("_corner"):
            return (w, h, w // 2, h - 4)
    return furnish_box(w, h)


def hedge_short_slope(art):
    """The slope of the thickness axis: the short top edge from the top corner to the top of the near end face."""
    w, h = art.size
    alpha = art.getchannel("A")
    top_y, top_l, top_r = None, 0, 0
    for y in range(h):
        xs = [x for x in range(w) if alpha.getpixel((x, y)) >= 128]
        if xs:
            top_y, top_l, top_r = y, xs[0], xs[-1]
            break
    if top_y is None:
        return 0.0
    left = right = None
    for x in range(w):
        ys = [y for y in range(h) if alpha.getpixel((x, y)) >= 128]
        if len(ys) >= 8:
            if left is None:
                left = (x, ys[0])
            right = (x, ys[0])
    if left is None:
        return 0.0
    if top_l - left[0] <= right[0] - top_r:
        side_x, side_y, corner_x = left[0], left[1], top_l
    else:
        side_x, side_y, corner_x = right[0], right[1], top_r
    if abs(side_x - corner_x) < 1:
        return 0.0
    return (side_y - top_y) / (side_x - corner_x)


def hedge_perspective(art, name):
    """Warp a straight clipped hedge to the 2:1 grid: the sheet draws the block with its long edges near 0.36 slope and
    its thickness axis at about the same angle the other way, so a vertical scale and shear put both axes on the 0.5
    grid, where a plain shear leaves the thickness skewed. The base rests 4 px under the edge line, as the wall bays and
    the fences do."""
    top, bottom = arcade_env_line(art, True), arcade_env_line(art, False)
    if top is None or bottom is None:
        out = Image.new("RGBA", (art.width, HEDGE_H), (0, 0, 0, 0))
        out.alpha_composite(art, (0, HEDGE_H - art.height - HEDGE_SKIRT))
        return out
    st, tt = top
    sb, tb = bottom
    target = 0.5 if name.endswith("_ne") else -0.5
    long_slope = (st + sb) / 2
    short_slope = hedge_short_slope(art)
    den = long_slope - short_slope
    a = (2 * target) / den if abs(den) > 1e-3 else 1.0
    if not (0.4 < a < 2.5):
        a = 1.0
    b = target - a * long_slope
    ax = 8 if name.endswith("_ne") else 64
    ay = HEDGE_H - HEDGE_SKIRT
    c = ay - 28 - (a * sb + b) * ax - a * tb
    warped = art.transform((art.width, HEDGE_H), Image.Transform.AFFINE,
                           (1, 0, 0, -b / a, 1.0 / a, -c / a), resample=Image.Resampling.BICUBIC)
    out = Image.new("RGBA", (art.width, HEDGE_H), (0, 0, 0, 0))
    sp, op = warped.load(), out.load()
    for y in range(HEDGE_H):
        for x in range(art.width):
            red, green, blue, alpha = sp[x, y]
            if alpha >= 128:
                grey = (red * 299 + green * 587 + blue * 114) // 1000
                op[x, y] = (0, 0, 0, 255) if grey < 140 else (255, 255, 255, 255)
    return out


def extract_abbey_cloister(mg, path):
    sheet = load_sheet(path)
    cells = sheet_cells(mg, sheet, 8, 8)
    arts = {}
    for ri in range(8):
        for ci in range(8):
            slot = ABBEY_CLOISTER_SLOTS[ri * 8 + ci]
            if slot is None:
                continue
            name, w, h = slot
            x0, y0, x1, y1 = cells[ri][ci]
            cell = clean_cell(sheet.crop((x0, y0, x1 + 1, y1 + 1)))
            bbox = cell.getchannel("A").point(lambda v: 255 if v >= 128 else 0).getbbox()
            if bbox is None:
                raise SystemExit("empty abbey_cloister slot %s %d,%d" % (name, ri + 1, ci + 1))
            art = mg.knight_2x_bitmap(cell.crop(bbox))
            art = normalize_edge_orientation(name, art)
            art = resize_ink(art, w, h)
            if name.startswith(("wall_", "door_", "arch_")):
                art = wall_perspective(art, name)
            if name.startswith("hedge_low_"):
                art = hedge_perspective(art, name)
            arts[name] = art
    def corner(nw, ne):
        out = Image.new("RGBA", (128, 132), (0, 0, 0, 0))
        out.alpha_composite(arts[nw], (0, 0))
        out.alpha_composite(arts[ne], (56, 0))
        return out
    for corner_name, nw, ne in (
        ("wall_plain_corner", "wall_plain_a_nw", "wall_plain_a_ne"),
        ("wall_bench_corner", "wall_bench_nw", "wall_bench_ne"),
    ):
        if nw in arts and ne in arts:
            arts[corner_name] = corner(nw, ne)
    for name, src in (("hedge_low_se", "hedge_low_ne"), ("hedge_low_sw", "hedge_low_nw")):
        if src in arts:
            arts[name] = arts[src].copy()
    return arts


def arcade_env_line(im, top):
    alpha = im.getchannel("A")
    w, h = im.size
    pts = []
    for x in range(10, w - 10):
        ys = [y for y in range(h) if alpha.getpixel((x, y)) >= 128]
        if ys:
            pts.append((x, min(ys) if top else max(ys)))
    if len(pts) < 4:
        return None
    xs = [p[0] for p in pts]
    ys = [p[1] for p in pts]
    mx, my = sum(xs) / len(xs), sum(ys) / len(ys)
    den = sum((x - mx) ** 2 for x in xs)
    if den == 0:
        return None
    slope = sum((x - mx) * (y - my) for x, y in pts) / den
    return slope, my - slope * mx


def warp_vertical(art, a, b, c):
    """Vertical scale and shear: output (x, y) reads input at x, (y - b*x - c)/a, keeping columns vertical."""
    w, h = art.size
    warped = art.transform((w, h), Image.Transform.AFFINE, (1, 0, 0, -b / a, 1 / a, -c / a),
                           resample=Image.Resampling.BICUBIC)
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    sp, op = warped.load(), out.load()
    for y in range(h):
        for x in range(w):
            red, green, blue, alpha = sp[x, y]
            if alpha >= 128:
                grey = (red * 299 + green * 587 + blue * 114) // 1000
                op[x, y] = (0, 0, 0, 255) if grey < 140 else (255, 255, 255, 255)
    return out


def arcade_perspective(art, name):
    """Warp a straight arcade bay to the 2:1 grid: the generated art is ~0.37 slope where the wall grid is 0.5."""
    if name.endswith("_corner"):
        return art
    top, bottom = arcade_env_line(art, True), arcade_env_line(art, False)
    if top is None or bottom is None:
        return art
    st, tt = top
    sb, tb = bottom
    if abs(st - sb) > 0.08 or abs(tb - tt) < 20:
        return art
    ne = name.endswith("_ne")
    target_slope, top_int, bot_int = (0.5, -4.0, 96.0) if ne else (-0.5, 32.0, 132.0)
    a = (bot_int - top_int) / (tb - tt)
    if not (0.5 < a < 1.5):
        return art
    b = target_slope - a * (st + sb) / 2
    c = top_int - a * tt
    return warp_vertical(art, a, b, c)


def wall_perspective(art, name):
    """Warp a straight wall or opening panel to the 2:1 grid, using its cornice line (the base may carry benches)."""
    if name.endswith("_corner") or art.height != 132:
        return art
    top = arcade_env_line(art, True)
    if top is None:
        return art
    st, tt = top
    ne = name.endswith("_ne")
    target_slope, top_int, a = (0.5, -4.0, 0.960) if ne else (-0.5, 32.0, 0.943)
    b = target_slope - a * st
    c = top_int - a * tt
    return warp_vertical(art, a, b, c)


def extract_abbey_arcade(mg, path):
    sheet = load_sheet(path)
    cells = sheet_cells(mg, sheet, 4, 2)
    arts = {}
    for ri in range(2):
        for ci in range(4):
            name, w, h = ABBEY_ARCADE_SLOTS[ri * 4 + ci]
            x0, y0, x1, y1 = cells[ri][ci]
            cell = clean_cell(sheet.crop((x0, y0, x1 + 1, y1 + 1)))
            bbox = cell.getchannel("A").point(lambda v: 255 if v >= 128 else 0).getbbox()
            if bbox is None:
                raise SystemExit("empty abbey_arcade slot %s %d,%d" % (name, ri + 1, ci + 1))
            art = mg.knight_2x_bitmap(cell.crop(bbox))
            art = normalize_edge_orientation(name, art)
            art = resize_ink(art, w, h)
            arts[name] = arcade_perspective(art, name)
    for corner_name, nw, ne in (
        ("arcade_corner", "arcade_nw", "arcade_ne"),
        ("arcade_plain_corner", "arcade_plain_nw", "arcade_plain_ne"),
    ):
        out = Image.new("RGBA", (128, 132), (0, 0, 0, 0))
        out.alpha_composite(arts[nw], (0, 0))
        out.alpha_composite(arts[ne], (56, 0))
        arts[corner_name] = out
    return arts


def extract_stairs_down(mg):
    """The three flat stairwells of the correction sheet, one column each, scaled to the cell diamond."""
    path = os.path.join(mg.SOURCE, STAIRS_DOWN_SHEET)
    if not os.path.exists(path):
        return None
    sheet = load_sheet(path)
    w, h = sheet.size
    out = {}
    for zone, column in STAIRS_DOWN_COLUMN.items():
        cell = clean_cell(sheet.crop((w * column // 3, 0, w * (column + 1) // 3, h)))
        bbox = cell.getchannel("A").point(lambda v: 255 if v >= 128 else 0).getbbox()
        if bbox is None:
            raise SystemExit("empty stairwell slot %d of %s" % (column + 1, STAIRS_DOWN_SHEET))
        out[zone] = resize_ink(mg.knight_2x_bitmap(cell.crop(bbox)),
                               STAIRS_DOWN_BOX[0], STAIRS_DOWN_BOX[1])
    return out


def packed_box(w, h, ax, ay):
    return (((ax + 512) * 1024 + (ay + 512)) * 1024 + w) * 1024 + h


def unpack_box(v):
    """The box a `packed_box` wrote: w, h, anchor x, anchor y."""
    h = v % 1024
    v //= 1024
    w = v % 1024
    v //= 1024
    ay = v % 1024 - 512
    v //= 1024
    return w, h, v - 512, ay


def tile_box_for(category, art):
    w, h = art.size
    if category.startswith(("floor_", "rug_", "path_")):
        return w, h, w // 2, h // 2
    if category.startswith(("wall_", "door_", "arch_", "fence", "railing", "wood_gate")):
        if category.endswith(("_nw", "_sw")):
            ax = max(1, int(round(w * 64.0 / 72.0)))
        elif category.endswith(("_ne", "_se")):
            ax = max(1, int(round(w * 8.0 / 72.0)))
        else:
            ax = w // 2
        if category.endswith(("_se", "_sw")):
            ay = max(1, int(round(h * 100.0 / 132.0)))
        else:
            ay = max(1, h - 4)
        return w, h, ax, ay
    if category in ("bridge", "platform", "cliff", "stairs_up", "stairs_down"):
        return w, h, w // 2, max(1, h - 32)
    return w, h, w // 2, max(1, h - 4)


def build_monster_frames(mg, name, target):
    path = os.path.join(mg.SOURCE, "prompt_enemy_%s.png" % name)
    sheet = Image.open(path).convert("RGBA")
    w, h = sheet.size
    cells = []
    for ri, (action, index) in enumerate(mg.SKELETON_2X_ROWS):
        for ci, direction in enumerate(mg.KNIGHT_DIRECTIONS):
            x0, x1 = round(ci * w / 4), round((ci + 1) * w / 4)
            y0, y1 = round(ri * h / 8), round((ri + 1) * h / 8)
            cells.append((action, index, direction, sheet.crop((x0, y0, x1, y1))))
    idle = cells[0][3]
    bbox = idle.getchannel("A").point(lambda v: 255 if v >= 128 else 0).getbbox()
    scale = float(target) / max(1, bbox[3] - bbox[1])
    made = {}
    for action, index, direction, cell in cells:
        frame = mg.character_2x_frame(cell, target, "%s %s %s" % (name, action, direction), scale)
        made["%s_%s_%s_%d" % (name, action, direction, index)] = frame
    return made


# The zone sheets that call the same shared prop by another slot name.
SHARED_ALIAS = {
    "dead_tree": "tree_dead",
    "bush_a": "bush", "bush_b": "bush",
    "boulder_a": "boulder", "boulder_b": "boulder",
    "stone_fence": "fence_ne",
}

# **The props the feast sheet alone draws but every pack carries**: the wine tun on its stand and the firewood,
# whose slots of `prompt_zone_feast.png` no other sheet has.
SHARED_EXTRA_SLOTS = {"firewood": "firewood", "tun": "tun"}

# **The royal garden** (`prompt_garden.md`/`.png`): 64 tiles for the walled garden east of the clearing — lawns,
# parterres and marble paving, a lily pond and a stone rill, hedges and balustrades, arches and gates, the great
# fountain and the stone ornaments, topiaries, trees and the gardener's wheelbarrow. They are packed into the
# `courtyard` pack, which is the one the garden draws with.
GARDEN_SLOTS = [
    ("lawn", 128, 64), ("lawn_daisy", 128, 64), ("gravel_fine", 128, 64), ("gravel_coarse", 128, 64),
    ("cobble_round", 128, 64), ("flagstone", 128, 64), ("marble_checker", 128, 64), ("kerb", 128, 64),
    ("path_straight", 128, 64), ("path_corner", 128, 64), ("path_t", 128, 64), ("path_cross", 128, 64),
    ("parterre_box", 128, 64), ("parterre_flower", 128, 64), ("flower_border", 128, 64), ("herb_bed", 128, 64),
    ("water_still", 128, 64), ("water_ripple", 128, 64), ("water_lily", 128, 64), ("basin_rim", 128, 64),
    ("rill_straight", 128, 64), ("rill_corner", 128, 64), ("mosaic_floor", 128, 64), ("gravel_ring", 128, 64),
    ("hedge_ne", 72, 132), ("hedge_nw", 72, 132), ("wall_stone_ne", 72, 132), ("wall_stone_nw", 72, 132),
    ("garden_wall_corner", 128, 132), ("low_wall_ne", 72, 84), ("balustrade_ne", 72, 84), ("balustrade_sw", 72, 84),
    ("arch_round_ne", 72, 132), ("arch_round_nw", 72, 132), ("arch_double_ne", 72, 132), ("arch_double_nw", 72, 132),
    ("arch_flowered", 128, 130), ("trellis", 72, 120), ("gate_iron_ne", 72, 132), ("gate_pillar", 72, 132),
    ("fountain", 128, 128), ("fountain_small", 84, 96), ("basin_low", 76, 44), ("sundial", 48, 64),
    ("garden_statue", 56, 128), ("obelisk", 56, 132), ("urn", 40, 66), ("column_round", 56, 124),
    ("bench_stone", 64, 54), ("bench_wood", 64, 54), ("topiary_ball", 60, 96), ("topiary_cone", 60, 112),
    ("pot_flowers", 36, 44), ("planter_stone", 72, 48), ("birdbath", 44, 84), ("hedge_low", 64, 44),
    ("tree_cypress", 88, 180), ("tree_lime", 130, 160), ("tree_yew", 100, 140), ("tree_blossom", 120, 150),
    ("bush_rose", 74, 48), ("bush_lilac", 74, 48), ("pool_steps", 128, 130), ("wheelbarrow", 64, 46),
]


def garden_slot_box(name, w, h):
    if name.startswith(("path_", "water_", "rill_", "mosaic_", "gravel_", "marble_", "parterre_", "flower_",
                        "herb_", "lawn", "cobble_", "flagstone", "kerb")):
        return (w, h, w // 2, h // 2)
    if name in ("hedge_ne", "hedge_nw"):
        # `hedge_perspective` stands the block on its own face of the cell: the anchors of the panels, not those
        # of the abbey's free hedge, which leave it in the middle of the lawn.
        return (w, HEDGE_H, 8 if name.endswith("_ne") else 64, HEDGE_H - HEDGE_SKIRT)
    if name == "pool_steps":
        return (w, h, w // 2, max(1, h - 32))
    if name.startswith(("hedge_ne", "hedge_nw", "wall_stone_", "garden_wall_", "arch_round_", "arch_double_",
                        "gate_iron_", "gate_pillar", "low_wall_", "balustrade_", "trellis")):
        if name.endswith(("_ne", "_nw")):
            return (w, h, 8 if name.endswith("_ne") else 64, h - 4)
        if name.endswith(("_se", "_sw")):
            return (w, h, 8 if name.endswith("_se") else 64, max(1, h - 32))
        if name.endswith("_corner"):
            return (w, h, w // 2, h - 4)
    return furnish_box(w, h)


def garden_orient(name, art):
    """A `_ne` panel descends to the right and a `_nw` one to the left; mirror the art when the sheet drew the other."""
    sign = 0
    if name.endswith(("_ne", "_sw")):
        sign = 1
    elif name.endswith(("_nw", "_se")):
        sign = -1
    if sign == 0:
        return art
    slope = edge_slope(art)
    if (sign > 0 and slope < 0) or (sign < 0 and slope > 0):
        return art.transpose(Image.FLIP_LEFT_RIGHT)
    return art


def garden_edges(art):
    """The two slopes of a drawn block: the strongest slope going up to the right and the strongest going down."""
    w, h = art.size
    light, alpha = art.convert("L").load(), art.getchannel("A").load()

    def ink(x, y):
        return 0 <= x < w and 0 <= y < h and alpha[x, y] >= 128 and light[x, y] < 128

    runs = {}
    for y in range(h):
        for x in range(w - 6):
            if not ink(x, y):
                continue
            for dy in range(-6, 7):
                if ink(x + 6, y + dy):
                    key = round(dy / 6.0, 2)
                    runs[key] = runs.get(key, 0) + 1
                    break
    up = [(c, s) for s, c in runs.items() if s < -0.15]
    down = [(c, s) for s, c in runs.items() if s > 0.15]
    if not up or not down:
        return -0.5, 0.5
    return max(up)[1], max(down)[1]


def iso_edges(art, box):
    """A block whose two axes came off the 2:1 grid: an affine puts them back on +0.5 and -0.5, width kept."""
    w, h, ax, ay = box
    found = []
    for top in (True, False):
        for positive in (True, False):
            slope, count = panel_slope(art, top, positive)
            if slope is not None:
                found.append((count, slope))
    if not found or max(c for c, _ in found) < 25:
        return art, box
    s_pos = max((c, s) for c, s in found if s > 0)[1]
    s_neg = max((c, s) for c, s in found if s < 0)[1]
    if s_pos - s_neg < 0.8:
        return art, box
    d = 1.0 / (s_pos - s_neg)
    c = 0.5 - d * s_pos
    if abs(d - 1.0) < 0.04 and abs(c) < 0.04:
        return art, box
    vals = [c * (x - ax) + d * (y - ay) for x in (0, w) for y in (0, h)]
    off = int(math.ceil(-min(vals)))
    nh = max(1, int(math.ceil(max(vals) + off)))
    warped = art.transform((w, nh), Image.Transform.AFFINE,
                           (1.0, 0.0, 0.0, c / d, 1.0 / d, ay - (c * ax) / d - off / d),
                           resample=Image.Resampling.BICUBIC)
    return ink_of(warped), (w, nh, ax, off)


def panel_slope(art, top, positive=True):
    """The slope of a panel: the line that holds most of the top (the rail) or of the bottom (the base) of it."""
    w, h = art.size
    light, alpha = art.convert("L").load(), art.getchannel("A").load()
    points = []
    for x in range(w):
        for y in (range(h) if top else range(h - 1, -1, -1)):
            if alpha[x, y] >= 128 and light[x, y] < 130:
                points.append((x, y))
                break
    if len(points) < 8:
        return None, 0
    signs = (1,) if positive else (-1,)
    best, best_count = None, 0
    for step in range(20, 121):
        for sign in signs:
            slope = sign * step / 100.0
            hist = {}
            for x, y in points:
                key = int((y - slope * x) // 1.5)
                hist[key] = hist.get(key, 0) + 1
            count = max(hist.values())
            if count > best_count:
                best, best_count = slope, count
    return best, best_count


def shear_vertical(art, k, x0):
    """Vertical shear that keeps the column `x0`: the canvas grows where the drawing leaves the box."""
    w, h = art.size
    shifts = [k * (x - x0) for x in (0, w - 1)]
    off = int(math.ceil(-min(shifts)))
    nh = max(1, int(math.ceil(h + max(shifts) + off)))
    warped = art.transform((w, nh), Image.Transform.AFFINE,
                           (1.0, 0.0, 0.0, -k, 1.0, k * x0 - off),
                           resample=Image.Resampling.BICUBIC)
    return ink_of(warped), off


def ink_of(warped):
    """A warped drawing back to one bit of ink and paper, its grey edges cut in two."""
    out = Image.new("RGBA", warped.size, (0, 0, 0, 0))
    sp, op = warped.load(), out.load()
    for y in range(warped.height):
        for x in range(warped.width):
            red, green, blue, alpha = sp[x, y]
            if alpha >= 128:
                grey = (red * 299 + green * 587 + blue * 114) // 1000
                op[x, y] = (0, 0, 0, 255) if grey < 140 else (255, 255, 255, 255)
    return out


# **A wall panel drawn with its face off the 2:1 axes**: the throne sheet's plain walls come with their foot at
# +0.43 and their rail at +0.51 — the face is then not a plane of the room's camera at all, its height shrinks
# along the panel, and every joint of a run steps. No affine can mend it: a vertical shear would take the rail to
# +0.58 and a scale moves the foot only as far as it moves the rail. `wall_rectify` puts the foot back on the
# lattice, brings the rail with it and gives the face one height, column by column, the anchor column keeping its
# foot where it was. The pieces with a bench or a trough in front stay out: their lowest line is the bench and not
# the foot of the wall.
WALL_RECTIFY_SKIP = ("wall_bench", "wall_lavatorium")
# The sheets that go through it: the throne walls are the ones the owner asked for. The courtyard's
# `wall_stone` (foot 0.44) and the abbey's `wall_reinforced` (0.29) measure the same and wait for his word.
WALL_RECTIFY_ZONES = {"throne"}


def _theil(pts):
    """The slope of a cloud of points by the median of its pairwise slopes: a curled end or a merlon does not
    move it."""
    slopes = []
    for i in range(len(pts)):
        x1, y1 = pts[i]
        for j in range(i + 1, len(pts)):
            x2, y2 = pts[j]
            if x2 != x1:
                slopes.append((y2 - y1) / float(x2 - x1))
    if not slopes:
        return None
    slopes.sort()
    return slopes[len(slopes) // 2]


def _wall_face_lines(art):
    """The foot and the rail of a wall panel: the lowest and the highest ink of every column that holds a full
    face (the curled ends of the tile are out), each a line `(slope, offset)` by the median of the pairwise
    slopes. `None` when the drawing has no face to measure."""
    w, h = art.size
    alpha = art.getchannel("A").load()
    columns = []
    for x in range(1, w - 1):
        ys = [y for y in range(h) if alpha[x, y] >= 128]
        if ys:
            columns.append((x, ys[0], ys[-1]))
    if len(columns) < 8:
        return None
    tall = sorted(b - t for _, t, b in columns)
    limit = tall[len(tall) // 2] * 0.5
    body = [(x, t, b) for x, t, b in columns if b - t >= limit]
    if len(body) < 8:
        return None
    foot = [(x, b) for x, t, b in body]
    rail = [(x, t) for x, t, b in body if w // 4 <= x <= 3 * w // 4] or [(x, t) for x, t, b in body]
    m_foot, m_rail = _theil(foot), _theil(rail)
    if m_foot is None or m_rail is None:
        return None
    return ((m_foot, sum(y - m_foot * x for x, y in foot) / float(len(foot))),
            (m_rail, sum(y - m_rail * x for x, y in rail) / float(len(rail))))


def wall_rectify(art, name, box):
    """The foot and the rail of a wall panel over the 2:1 axes of the room, the height of its face made
    constant; the anchor column keeps its foot where it was. The art comes back unchanged when it is already
    there or when the face cannot be measured."""
    w, h, ax, ay = box
    if name.endswith("_corner") or name.startswith(WALL_RECTIFY_SKIP) or art.size != (w, h):
        return art, box
    want = 0.5 if name.endswith(("_ne", "_sw")) else -0.5
    lines = _wall_face_lines(art)
    if lines is None:
        return art, box
    (m_foot, c_foot), (m_rail, c_rail) = lines
    if abs(m_foot - want) <= 0.03 and abs(m_rail - want) <= 0.03:
        return art, box
    foot = m_foot * ax + c_foot
    height = foot - (m_rail * ax + c_rail)
    heights = [m_foot * x + c_foot - (m_rail * x + c_rail) for x in (0, ax, w - 1)]
    if height < 8 or max(heights) > min(heights) * 1.35:
        return art, box
    src = art.load()
    rows = []
    for x in range(w):
        y_foot, y_rail = m_foot * x + c_foot, m_rail * x + c_rail
        high = y_foot - y_rail
        if high < 8:
            continue
        foot2 = foot + want * (x - ax)
        for y in range(h):
            if src[x, y][3] >= 128:
                rows.append(int(round(foot2 - (y_foot - y) * height / high)))
    if not rows:
        return art, box
    first = min(rows)
    out = Image.new("RGBA", (w, max(rows) - first + 1), (0, 0, 0, 0))
    op = out.load()
    for x in range(w):
        y_foot, y_rail = m_foot * x + c_foot, m_rail * x + c_rail
        high = y_foot - y_rail
        if high < 8:
            continue
        foot2 = foot + want * (x - ax)
        for y in range(h):
            red, green, blue, alpha_v = src[x, y]
            if alpha_v < 128:
                continue
            new_y = int(round(foot2 - (y_foot - y) * height / high))
            grey = (red * 299 + green * 587 + blue * 114) // 1000
            op[x, new_y - first] = (0, 0, 0, 255) if grey < 140 else (255, 255, 255, 255)
    ink = out.getbbox()
    if ink is None:
        return art, box
    out = out.crop(ink)
    return out, (out.width, out.height, ax - ink[0], ay - first - ink[1])


# **The curtain is the one hanging the sheets draw square to the page**: throne and feast give it a level rod and
# the dorm sheet draws its own on the wall already (rod on the slope of the 2:1 lattice, folds upright, hem on the
# base). Hung as it came, a frontal curtain reads as a cloth floating in front of the stone, and shearing it onto
# the wall squeezed the swag into a dark rag (the owner: «es horrible»): the packs take the dorm drawing instead
# (see `build`), and `curtain_panel` is the reading that says which sheet drew the curtain as an elevation.
def curtain_panel(art):
    """The ink of a curtain drawn square to the page, or None when the sheet drew it on a wall already: the rod
    of a frontal curtain is one long row of ink near the top, and the rod of the dorm sheet is a slope."""
    w, h = art.size
    light, alpha = art.convert("L").load(), art.getchannel("A").load()

    def ink(x, y):
        return alpha[x, y] >= 128 and light[x, y] < 130

    if not any(len([x for x in range(w) if ink(x, y)]) >= w * 3 // 5 for y in range(max(1, h // 3))):
        return None
    bbox = art.getchannel("A").point(lambda v: 255 if v >= 128 else 0).getbbox()
    if bbox is None:
        return None
    return bbox[0], bbox[1], bbox[2] - 1, bbox[3] - 1


def panel_perspective(art, name, box):
    """A wall panel drawn off the 2:1 axes: shear it until its rail and its base run at 0.5, the anchor kept."""
    w, h, ax, ay = box
    if not name.endswith(("_ne", "_nw", "_sw", "_se")):
        return art, box
    if ax not in (8, 32, 40, 64):
        return art, box
    # **A free-standing arch has no rail**: its crown is a curve and the base, which `stand_arch` shears, is the
    # only line that can be read.
    if name.startswith(("arch_round_", "arch_double_")):
        return art, box
    want = 0.5 if name.endswith(("_ne", "_sw")) else -0.5
    slope, held = 0, 0
    for top in (True, False):
        got, count = panel_slope(art, top, want > 0)
        if count > held:
            slope, held = got, count
    if slope is None or held < 25 or abs(slope - want) <= 0.06:
        return art, box
    art, off = shear_vertical(art, want - slope, ax)
    return art, (art.width, art.height, ax, ay + off)


def stand_arch(art, name, box):
    """A free-standing arch stands on the line of its two feet: that line is sheared to 0.5, the anchor column
    kept, and `anchor_panel` then sets it on the face of the cell."""
    w, h, ax, ay = box
    if ax not in (8, 64) or w != 72:
        return art, box
    want = 0.5 if name.endswith("_ne") else -0.5
    slope, held = panel_slope(art, False, want > 0)
    if slope is None or held < 12 or abs(slope - want) <= 0.06:
        return art, box
    art, off = shear_vertical(art, want - slope, ax)
    return art, (art.width, art.height, ax, ay + off)


def corner_perspective(art, name, box):
    """A wall corner has both faces: an affine puts one on +0.5 and the other on -0.5, the anchor kept."""
    w, h, ax, ay = box
    if not name.endswith("_corner") or w < 96:
        return art, box
    s_pos, pos_held = panel_slope(art, True, True)
    s_neg, neg_held = panel_slope(art, False, False)
    if None in (s_pos, s_neg) or min(pos_held, neg_held) < 25 or s_pos - s_neg < 0.8:
        return art, box
    d = 1.0 / (s_pos - s_neg)
    c = 0.5 - d * s_pos
    if abs(d - 1.0) < 0.04 and abs(c) < 0.04:
        return art, box
    ys = [c * x + d * y for x in (0, w) for y in (0, h)]
    min_y = min(ys)
    nh = max(1, int(math.ceil(max(ys) - min_y)))
    keep = ay - (c * ax + d * ay) - min_y
    warped = art.transform((w, nh), Image.Transform.AFFINE,
                           (1.0, 0.0, 0.0, -c / d, 1.0 / d, (keep - min_y) / d),
                           resample=Image.Resampling.BICUBIC)
    return ink_of(warped), (w, nh, ax, ay)


def arch_feet(art):
    """The two feet of a free-standing arch: the deepest column of each half, and how deep it is."""
    w, h = art.size
    light, alpha = art.convert("L").load(), art.getchannel("A").load()
    feet = []
    for half in (0, 1):
        bottom = {}
        for x in range(w):
            if (x < w // 2) != (half == 0):
                continue
            ys = [y for y in range(h) if alpha[x, y] >= 128 and light[x, y] < 130]
            if ys:
                bottom[x] = ys[-1]
        if not bottom:
            return None
        deep = max(bottom.values())
        cols = [x for x, y in bottom.items() if y >= deep - 4]
        feet.append((sum(cols) / float(len(cols)), deep))
    return feet[0], feet[1]


def free_arch(art, box):
    """A free-standing arch over a way: its two feet stand on the two side edges of the way cell, 64 px apart
    and 32 px one above the other, and the line that joins them crosses the anchor."""
    w, h, ax, ay = box
    feet = arch_feet(art)
    if feet is None:
        return art, box
    (lx, ly), (rx, ry) = feet
    dx, dy = rx - lx, ry - ly
    if dx < 20:
        return art, box
    s = 64.0 / dx
    k = (-32.0 - dy) / dx
    cx = (lx + rx) / 2.0
    ys = [y + k * (x - cx) for x in (0, w) for y in (0, h)]
    top = min(ys)
    nw, nh = max(1, int(round(w * s))), max(1, int(math.ceil(max(ys) - top)))
    warped = art.transform((nw, nh), Image.Transform.AFFINE,
                           (1.0 / s, 0.0, 0.0, -k / s, 1.0, -top + k * cx),
                           resample=Image.Resampling.BICUBIC)
    out = ink_of(warped)
    feet = arch_feet(out) or ((0, 0), (0, 0))
    (lx, ly), (rx, ry) = feet
    nax = min(max(1, int(round(s * ax))), out.width - 2)
    nay = int(round(ly + (ry - ly) * (nax - lx) / float(max(1, rx - lx))))
    return out, (out.width, out.height, nax, nay)


def prop_axes(art, box):
    """A box prop whose two faces came off the 2:1 grid: an affine puts one on +0.5 and the other on -0.5."""
    w, h, ax, ay = box
    s_pos, pos_held = panel_slope(art, False, True)
    s_neg, neg_held = panel_slope(art, False, False)
    if None in (s_pos, s_neg) or min(pos_held, neg_held) < 25 or s_pos - s_neg < 0.4:
        return art, box
    d = 1.0 / (s_pos - s_neg)
    c = 0.5 - d * s_pos
    if abs(d - 1.0) < 0.04 and abs(c) < 0.04:
        return art, box
    ys = [c * x + d * y for x in (0, w) for y in (0, h)]
    min_y = min(ys)
    nh = max(1, int(math.ceil(max(ys) - min_y)))
    keep = ay - (c * ax + d * ay) - min_y
    warped = art.transform((w, nh), Image.Transform.AFFINE,
                           (1.0, 0.0, 0.0, -c / d, 1.0 / d, (keep - min_y) / d),
                           resample=Image.Resampling.BICUBIC)
    return ink_of(warped), (w, nh, ax, ay)


def anchor_panel(art, name, box):
    """A panel stands on its own face of the cell: as every wall of the packs, the base passes 28 px above the
    anchor of a `_ne` panel and 30 px below the anchor of a `_sw` one."""
    w, h, ax, ay = box
    if not name.endswith(("_ne", "_nw", "_sw", "_se")) or ax not in (8, 64) or not 0 <= ax < art.width:
        return box
    light, alpha = art.convert("L").load(), art.getchannel("A").load()
    ys = [y for y in range(art.height) if alpha[ax, y] >= 128 and light[ax, y] < 130]
    if not ys:
        return box
    return (w, h, ax, ys[-1] + (28 if name.endswith(("_ne", "_nw")) else -30))


def extract_garden(mg, path):
    sheet = load_sheet(path)
    cells = sheet_cells(mg, sheet, 8, 8)
    arts, geom, boxes = {}, {}, {}
    for ri in range(8):
        for ci in range(8):
            name, w, h = GARDEN_SLOTS[ri * 8 + ci]
            x0, y0, x1, y1 = cells[ri][ci]
            cell = clean_cell(sheet.crop((x0, y0, x1 + 1, y1 + 1)))
            bbox = cell.getchannel("A").point(lambda v: 255 if v >= 128 else 0).getbbox()
            if bbox is None:
                raise SystemExit("empty garden slot %s %d,%d" % (name, ri + 1, ci + 1))
            if name == "hedge_nw":
                # **The sheet draws `hedge_nw` as a dark slab that does not read as a hedge**: the pack stands
                # the one hedge the sheet drew well, mirrored, with its face to the other side.
                ne, ne_box = arts["hedge_ne"], boxes["hedge_ne"]
                art = ne.transpose(Image.FLIP_LEFT_RIGHT)
                box = (art.width, art.height, art.width - ne_box[2], ne_box[3])
                arts[name], geom[name], boxes[name] = art, packed_box(*box), box
                continue
            art = mg.knight_2x_bitmap(cell.crop(bbox))
            art = garden_orient(name, art)
            art = resize_ink(art, w, h)
            if name.startswith(("wall_stone_", "garden_wall_", "gate_iron_")):
                art = wall_perspective(art, name)
            elif name in ("hedge_ne", "hedge_nw"):
                art = hedge_perspective(art, name)
            box = garden_slot_box(name, art.width, art.height)
            if name == "pool_steps":
                art, box = iso_edges(art, box)
            if name == "arch_flowered":
                art, box = free_arch(art, box)
            if name == "planter_stone":
                art, box = prop_axes(art, box)
            if name.startswith(("arch_round_", "arch_double_")):
                art, box = stand_arch(art, name, box)
            art, box = panel_perspective(art, name, box)
            art, box = corner_perspective(art, name, box)
            box = anchor_panel(art, name, box)
            art, box = mg.trim_box(art, box)
            arts[name] = art
            geom[name] = packed_box(*box)
            boxes[name] = box
    # **The wall fountain of the sheet looks east**: its mirror, which looks south, lets the garden set a pair of
    # them on the two sides of the crossing, each facing the way it stands beside.
    fountain, fbox = arts["fountain_small"], boxes["fountain_small"]
    mirror = fountain.transpose(Image.FLIP_LEFT_RIGHT)
    mbox = (mirror.width, mirror.height, mirror.width - fbox[2], fbox[3])
    arts["fountain_small_nw"], geom["fountain_small_nw"] = mirror, packed_box(*mbox)
    # **The low wall of the sheet is drawn for the north-east face**: its mirror stands on the west wall and on the
    # east wall, so a low wall always runs parallel to the wall it lies on.
    wall, lbox = arts["low_wall_ne"], boxes["low_wall_ne"]
    mir = wall.transpose(Image.FLIP_LEFT_RIGHT)
    arts["low_wall_nw"] = mir
    geom["low_wall_nw"] = packed_box(mir.width, mir.height, mir.width - lbox[2], lbox[3])
    light, alpha = mir.convert("L").load(), mir.getchannel("A").load()
    edge = [y for y in range(mir.height) if alpha[8, y] >= 128 and light[8, y] < 130]
    arts["low_wall_se"] = mir
    geom["low_wall_se"] = packed_box(mir.width, mir.height, 8, (edge[-1] - 30) if edge else lbox[3])
    # **The clipped hedge is drawn on a north-east face**: its south-west anchor closes the two front corners of
    # the rim on the line the balustrades stand on, the same block read from the other side.
    hedge, hbox = arts["hedge_ne"], boxes["hedge_ne"]
    light, alpha = hedge.convert("L").load(), hedge.getchannel("A").load()
    foot = [y for y in range(hedge.height) if alpha[64, y] >= 128 and light[64, y] < 130]
    sbox = (hedge.width, hedge.height, 64, (foot[-1] - 30) if foot else hbox[3])
    arts["hedge_sw"], boxes["hedge_sw"] = hedge, sbox
    geom["hedge_sw"] = packed_box(*sbox)
    return arts, geom

# **The trees sheet** (`prompt_trees.md`/`.png`): sixteen mature trees in a 4 x 4 grid of 512 px slots, packed
# once into the shared `trees.tpk` so every zone draws the same wood. The slot pivot is (256, 384) and the ink's
# lowest row is at 396, so the anchor stands 12 px over the foot of the tree.
TREE_SLOTS = [
    ("tree_oak", 340, 330), ("tree_oak_old", 380, 340), ("tree_beech", 320, 340), ("tree_chestnut", 340, 330),
    ("tree_pine", 230, 370), ("tree_fir", 250, 360), ("tree_cypress", 130, 380), ("tree_poplar", 160, 370),
    ("tree_birch", 190, 320), ("tree_lime", 300, 330), ("tree_willow", 340, 300), ("tree_elm", 280, 350),
    ("tree_fruit", 230, 230), ("tree_blossom", 240, 240), ("tree_yew", 240, 260), ("tree_dead", 320, 330),
]
TREE_FOOT = 12
# **The seasons sheet** (`prompt_trees_seasons.md`/`.png`): four oaks of the deep wood, one per column, each one
# drawn in the four seasons of the year, one per row — spring, summer, autumn and winter —, in the same 4 x 4 grid
# of 512 px slots as the trees sheet. The sixteen go to a pack of their own with the season on the name
# (`seasons.tpk`): the app asks it for the oak of the season in force through `tile_anchors.locate`, and a board
# that does not carry the pack draws the plain oak of the trees pack.
SEASON_PACK = "seasons"
SEASON_OAKS = [("tree_oak_young", 230, 250), ("tree_oak_mature", 300, 320),
               ("tree_oak_great", 350, 340), ("tree_oak_ancient", 380, 350)]
SEASON_ROWS = ("ver", "aestas", "autumnus", "hiems")
# **The ground of the wood lives in the trees pack**: the fallen log and the stump are what the wood leaves under its
# trees, and the pack gives them to a room of any zone. Each zone sheet draws its own slot with something else (the
# catacombs sheet puts a coffin and a skull in the two), so the pack keeps the forest's and the zone packs carry
# neither log nor stump at all.
TREE_EXTRA_SLOTS = ("log", "stump")
TREE_EXTRA_FROM = ("forest",)
# **The bushes live in a pack of their own** (`bushes.tpk`): the bush of the forest sheet and the lilac and the rose
# of the garden sheet, so a room of any zone — the cloister, the orchard, the forest — draws the same shrubs. The
# zone sheets drew other things in the slot of the bush (the catacombs its bones, the throne and the feast a whole
# tree), so the pack takes the forest's bush and the two flowering ones of the courtyard and no zone pack carries a
# bush any more.
BUSH_PACK = "bushes"
BUSH_SLOTS = ("bush", "bush_lilac", "bush_rose")
BUSH_FROM = ("forest", "courtyard")

# **The arches of the rooms live in a pack of their own** (`arches.tpk`): the bays of the cloister arcade and the
# stone and rose arches of the garden are the same pieces in any room that wants them — the abbey and the feast
# packs carry the first twice today and the courtyard the others —, so they are taken out of the packs of the
# zones and packed once. `tile_anchors.locate` asks the arches pack for a name the zone of the room has not.
ARCH_PACK = "arches"
ARCH_SLOTS = ("arcade_ne", "arcade_nw", "arcade_corner", "arcade_plain_ne", "arcade_plain_nw",
              "arcade_plain_corner", "arcade_parapet_ne", "arcade_parapet_nw",
              "arch_round_ne", "arch_round_nw", "arch_double_ne", "arch_double_nw", "arch_flowered")
# **The benches live in a pack of their own** (`benches.tpk`): the sheets draw the plain bench along NE-SW and the
# trestle table of the Cistercian sheet runs NW-SE, so the refectory needs the same bench turned the other way.
# The bench is symmetric and the mirror is the whole drawing of the other way (the hedges and the path tiles are
# mirrored the same way, for the orientation the sheet does not draw), so the pack carries both and every zone
# takes them from there — `tile_anchors.locate` asks the bench pack for a bench the zone has not.
BENCH_PACK = "benches"
BENCH_SLOTS = ("bench", "bench_nw_se")
# **The order the zones are asked for the bench**: the abbey sheet draws the plain Cistercian bench of oak planks,
# and the pack keeps it for every room.
BENCH_FROM = ("abbey",)
# **The garden sheet draws the stone arches thinner than the cloister sheet**: the pack keeps the abbey's, and the
# order of this list is the order the zones are asked for a name.
ARCH_FROM = ("abbey", "courtyard")

# **What no room draws leaves the packs for good**, so a zone pack carries only the tiles its rooms use: the names
# of `DROPPED_SLOTS` go out of every zone pack and of the shared one it was in, and no pack keeps them. They are the
# ten names of the palette that draw another object in every sheet — `altar` is a table in the castle, the altar of
# the abbey, an alchemist's table in the catacombs and a fountain in the garden; `cabinet` is a chest, a sack, a
# chest and a planter; `statue` and `training_dummy` are the saint of the abbey sheet at two sizes, which the pack
# already has as `armor_stand`, `throne` and `iron_maiden` — the name says nothing and the drawing is the same one
# scaled to `CAT_BOX[nombre]`; and the names whose drawing is, pixel for pixel, the one of another name of the same
# pack (the abbey's `floor_checker_abbey` and `floor_checker`, `cloister_pier` and `column`, `wall_plain_c_ne` and
# `wall_cracked_ne`, the four `hedge_low_se/sw` of the two sheets), and the iron gate of the garden, which on the rim
# of the walled garden read as a way out that is not one.
# **Every other tile of the sheets stays in its pack** (`unused.tpk` is gone): the garden's sundial, obelisk,
# topiaries, trellis, wheelbarrow, rill, basin and rims, the old `path_straight`/`_corner`/`_t`/`_cross` of the mask
# set, the tomb slabs, the lavatorium walls and the arcade bays are drawn by the layouts of the abbey and the garden.
DROPPED_SLOTS = (
    "altar", "anvil", "bed", "bellows", "cabinet", "forge", "grindstone", "potion", "statue",
    "training_dummy",
    "cloister_pier", "door_round_ne", "door_round_nw",
    "floor_checker_abbey", "floor_mosaic_abbey", "hedge_low_se", "hedge_low_sw",
    "wall_plain_c_ne", "wall_plain_c_nw", "wall_plain_corner",
    # The iron gate of the garden sheet: in the rim of the walled garden it read as a door that is not one.
    "gate_iron_ne",
)
PARKED_PACKS = ()
ARCH_KEPT = ARCH_SLOTS


def park(tile_arts, geom, names, shared):
    """Take `names` out of every zone pack and of the shared packs, and keep, for each, the drawing of the first
    pack that has it (`shared` is a list of `(sprites, boxes)` of the packs off the zones: the trees, the bushes,
    the arches and the benches)."""
    sprites, boxes = {}, {}
    for name in names:
        for zone in sorted(tile_arts):
            if name in tile_arts[zone] and name not in sprites:
                sprites[name], boxes[name] = tile_arts[zone][name], geom[zone][name]
        for zone in sorted(tile_arts):
            tile_arts[zone].pop(name, None)
            geom[zone].pop(name, None)
        for arts, bxs in shared:
            if name in arts and name not in sprites:
                sprites[name], boxes[name] = arts[name], bxs[name]
            arts.pop(name, None)
            bxs.pop(name, None)
    return sprites, boxes


# **The forest pack is only the forest**: the clearing and the deep wood draw grass, leaf litter, roots, dirt and the
# wildflower, the cobbled plaza round the crossroads, the crops and the ploughed beds of the garden quadrant, the
# path tiles of the via crucis and of the fork, the gate and the arch of a door, and what the wood puts down — a
# boulder, rubble, the signpost, the trough and the hay bale, the open and the roofed well. The furniture of the
# castle and of the monastery, the statues, the thrones, the altars, the racks, the torches and the bones are not of
# a forest: the sheet draws them in the slot of a tree or of a clump of grass, and every other zone pack carries the
# real ones. A forest room that asks for a name out of this list is a room of another pack
# (`dungeon_room_tiles_check.py` says so).
FOREST_SLOTS = (
    "floor_grass", "floor_leaf", "floor_roots", "floor_dirt", "floor_flower", "floor_cobble",
    "floor_crops_ne_sw", "floor_crops_nw_se", "floor_plowed_ne_sw", "floor_plowed_nw_se",
    "path_isolated", "path_ne", "path_nw", "path_se", "path_sw",
    "path_ne_nw", "path_ne_se", "path_ne_sw", "path_nw_se", "path_se_nw", "path_se_sw", "path_sw_nw",
    "path_ne_se_nw", "path_ne_se_sw", "path_ne_se_sw_nw", "path_ne_sw_nw", "path_se_sw_nw",
    "arch_ne", "arch_nw", "wood_gate_ne", "wood_gate_nw",
    "boulder", "hay_bale", "rubble", "signpost", "trough", "well_open", "well_roofed",
    # **The ground of the wood goes to `trees.tpk`**: the stump and the fallen log leave the forest sheet for the
    # shared pack (`TREE_EXTRA_SLOTS`) and the forest pack keeps neither, but the build takes them from here.
    "log", "stump",
    # **The two the whole game draws in any room**: the chest of a mission (`missions.lua` writes it into the cell
    # of the room) and the coins of a floor pickup and of the purse icon of the settings. The forest sheet draws a
    # pile of rubble in the slot of both, so the pack takes the real chest and the real coins of the furnish sheet.
    "chest", "coins",
)
# **The zones whose pack carries only what their rooms draw**: any other zone keeps the whole sheet.
ZONE_SLOTS = {"forest": FOREST_SLOTS}

# **Repeated tree tiles dropped from the zone packs**: these names share `tree_oak`'s old drawing in these zones;
# the shared `trees.tpk` carries their own trees, so the alias is not packed twice.
DUPLICATE_DROPS = {
    "castle": ("tree_pine",), "abbey": ("tree_pine",), "catacombs": ("tree_pine", "tree_dead"),
    "throne": ("tree_pine",), "feast": ("tree_pine",), "barracks": ("tree_pine",),
    "stable": ("tree_pine",), "alchemy": ("tree_pine",), "dorm": ("tree_pine",),
}


def tree_slot_box(w, h):
    return (w, h, w // 2, h - TREE_FOOT)


def extract_trees(mg, path):
    sheet = load_sheet(path)
    cells = sheet_cells(mg, sheet, 4, 4)
    arts, geom = {}, {}
    for ri in range(4):
        for ci in range(4):
            name, w, h = TREE_SLOTS[ri * 4 + ci]
            x0, y0, x1, y1 = cells[ri][ci]
            cell = clean_cell(sheet.crop((x0, y0, x1 + 1, y1 + 1)))
            bbox = cell.getchannel("A").point(lambda v: 255 if v >= 128 else 0).getbbox()
            if bbox is None:
                raise SystemExit("empty trees slot %s %d,%d" % (name, ri + 1, ci + 1))
            art = resize_ink(mg.knight_2x_bitmap(cell.crop(bbox)), w, h)
            art, box = mg.trim_box(art, tree_slot_box(w, h))
            arts[name] = art
            geom[name] = packed_box(*box)
    return arts, geom


def extract_seasons(mg, path):
    """The four oaks of the seasons sheet, one per column, in the four rows of the year."""
    sheet = load_sheet(path)
    cells = sheet_cells(mg, sheet, 4, 4)
    arts, geom = {}, {}
    for ci, (oak, w, h) in enumerate(SEASON_OAKS):
        ink = {}
        for ri in range(4):
            x0, y0, x1, y1 = cells[ri][ci]
            cell = clean_cell(sheet.crop((x0, y0, x1 + 1, y1 + 1)))
            bbox = cell.getchannel("A").point(lambda v: 255 if v >= 128 else 0).getbbox()
            if bbox is None:
                raise SystemExit("empty seasons slot %s %s" % (oak, SEASON_ROWS[ri]))
            ink[ri] = mg.knight_2x_bitmap(cell.crop(bbox))
        # **One scale for the four seasons of a column**, the smallest of the two axes of the summer box, so the
        # same trunk and the same foot come out in every row and no season passes the box of the sheet.
        sw, sh = ink[SEASON_ROWS.index("aestas")].size
        scale = min(w / sw, h / sh)
        for ri, season in enumerate(SEASON_ROWS):
            one = ink[ri]
            aw, ah = round(one.size[0] * scale), round(one.size[1] * scale)
            art = resize_ink(one, aw, ah)
            name = "%s_%s" % (oak, season)
            arts[name] = art
            geom[name] = packed_box(aw, ah, aw // 2, ah - TREE_FOOT)
    return arts, geom


def build(mg, out_dir=None, only=None):
    """The packs of every zone, or only those of `only` (the others are left as they are on the card)."""
    out_dir = out_dir or mg.OUT
    os.makedirs(out_dir, exist_ok=True)
    zones = [z for z in ZONE_ORDER if only is None or z in only]
    zone_arts = {}
    for zone in zones:
        path = os.path.join(mg.SOURCE, "prompt_zone_%s.png" % zone)
        zone_arts[zone] = extract_zone_tiles(mg, zone, path)
    # **The shared props win everywhere**: the doors, stairs, columns, trees and wells of `prompt_shared.png` replace
    # the zone's own drawing of the same slot, so every pack carries one art for the pieces all of them repeat.
    if "feast" not in zone_arts and only is not None:
        # **The firewood and the tun come from the feast sheet** whatever pack is being rebuilt.
        zone_arts["feast"] = extract_zone_tiles(mg, "feast", os.path.join(mg.SOURCE, "prompt_zone_feast.png"))
    for slot in SHARED_EXTRA_SLOTS.values():
        art = zone_arts["feast"].get(slot)
        if art is not None:
            for zone in zones:
                zone_arts[zone][slot] = art
    # **The curtain of the room is the dorm sheet's**: it is the one sheet that draws the curtain on the wall (see
    # `curtain_panel`), and the frontal ones of the throne and feast sheets hang as a cloth in front of the stone.
    if "dorm" not in zone_arts:
        zone_arts["dorm"] = extract_zone_tiles(mg, "dorm", os.path.join(mg.SOURCE, "prompt_zone_dorm.png"))
    hanging = zone_arts["dorm"].get("curtain")
    if hanging is not None:
        for zone in zones:
            art = zone_arts[zone].get("curtain")
            if art is not None and curtain_panel(art) is not None:
                zone_arts[zone]["curtain"] = hanging
    shared_path = os.path.join(mg.SOURCE, "prompt_shared.png")
    if os.path.exists(shared_path):
        shared = extract_zone_tiles(mg, "shared", shared_path)
        # The sheets that name the same prop with another slot take the shared art through the alias.
        for old_name, new_name in SHARED_ALIAS.items():
            if new_name in shared:
                shared[old_name] = shared[new_name]
        for zone in zones:
            for name, art in shared.items():
                if name in zone_arts[zone]:
                    zone_arts[zone][name] = art
        print("shared: %d slots taken from prompt_shared.png" % len(shared))
    abbey_extra_arts = {}
    abbey_extra_geom = {}
    cloister_path = os.path.join(mg.SOURCE, "prompt_zone_abbey_cloister.png")
    if os.path.exists(cloister_path):
        extra = extract_abbey_cloister(mg, cloister_path)
        zone_arts.setdefault("abbey", {}).update(extra)
        for slot in ABBEY_CLOISTER_SLOTS + ABBEY_HEDGE_SLOTS:
            if slot is None:
                continue
            name, w, h = slot
            if name == "abbey_table_nw_se":
                art, box = iso_abbey_table(extra[name])
            else:
                art, box = mg.trim_box(extra[name], abbey_slot_box(name, w, h))
            abbey_extra_arts[name] = art
            abbey_extra_geom[name] = packed_box(*box)
    arcade_path = os.path.join(mg.SOURCE, "prompt_arcade_abbey.png")
    if os.path.exists(arcade_path):
        extra = extract_abbey_arcade(mg, arcade_path)
        zone_arts.setdefault("abbey", {}).update(extra)
        for name, w, h in ABBEY_ARCADE_SLOTS:
            art, box = mg.trim_box(extra[name], abbey_slot_box(name, w, h))
            abbey_extra_arts[name] = art
            abbey_extra_geom[name] = packed_box(*box)
    abbey_furnish_path = os.path.join(mg.SOURCE, "prompt_furnish_abbey.png")
    if os.path.exists(abbey_furnish_path):
        extra = extract_furnish(mg, abbey_furnish_path, ABBEY_FURNISH_SLOTS, 4, 2, ABBEY_CHAIR_SLOTS)
        zone_arts.setdefault("abbey", {}).update(extra)
        chairs = abbey_chairs(mg, extra)
        for name, w, h in ABBEY_FURNISH_SLOTS:
            art = extra[name]
            if name in ABBEY_CHAIR_SLOTS:
                art, box = chairs[name]
                zone_arts.setdefault("abbey", {})[name] = art
            else:
                art, box = mg.trim_box(art, furnish_box(w, h))
            abbey_extra_arts[name] = art
            abbey_extra_geom[name] = packed_box(*box)
    garden_path = os.path.join(mg.SOURCE, "prompt_garden.png")
    garden_arts, garden_geom = {}, {}
    if os.path.exists(garden_path):
        garden_arts, garden_geom = extract_garden(mg, garden_path)
        print("garden: %d tiles taken from prompt_garden.png" % len(garden_arts))
    trees_path = os.path.join(mg.SOURCE, "prompt_trees.png")
    tree_arts, tree_geom = {}, {}
    if os.path.exists(trees_path):
        tree_arts, tree_geom = extract_trees(mg, trees_path)
        print("trees: %d trees taken from prompt_trees.png" % len(tree_arts))
    seasons_path = os.path.join(mg.SOURCE, "prompt_trees_seasons.png")
    season_arts, season_geom = {}, {}
    if os.path.exists(seasons_path):
        season_arts, season_geom = extract_seasons(mg, seasons_path)
        print("seasons: %d oaks taken from prompt_trees_seasons.png" % len(season_arts))
    furnish_arts = {}
    for stem, slots in FURNISH_SLOTS.items():
        furnish_arts.update(extract_furnish(mg, os.path.join(mg.SOURCE, stem + ".png"), slots,
                                            raw=FURNISH_BOX_ISO))
    furnish_trim = {}
    for name in sorted(FURNISH_BOX):
        if name in FURNISH_BOX_ISO:
            art, box = iso_shelf(furnish_arts[name], *FURNISH_BOX[name])
            furnish_trim[name] = mg.trim_box(art, box)
            continue
        if name == BUST:
            art, box = iso_bust(furnish_arts[name], *FURNISH_BOX[name])
            furnish_trim[name] = mg.trim_box(art, box)
            continue
        art = furnish_perspective(furnish_arts[name], name)
        w, h = FURNISH_BOX[name]
        if art.size != (w, h):
            w, h = art.size
        furnish_trim[name] = mg.trim_box(art, furnish_box(w, h))
    item_arts, item_trim, item_geom = {}, {}, {}
    if only is None:
        for stem, slots in ITEMS_SLOTS.items():
            item_arts.update(extract_furnish(mg, os.path.join(mg.SOURCE, stem + ".png"), slots))
        for name in sorted(ITEM_BOX):
            art, box = mg.trim_box(item_arts[name], furnish_box(*ITEM_BOX[name]))
            item_trim[name] = art
            item_geom[name] = packed_box(*box)
    stairs_arts = extract_stairs_down(mg)
    geom = {}
    tile_arts = {}
    for zone in zones:
        geom[zone] = {}
        tile_arts[zone] = {}
        for cat in sorted(CAT_BOX):
            if zone in ZONE_SLOTS and cat not in ZONE_SLOTS[zone]:
                continue
            if cat == "stairs_down" and stairs_arts is not None and zone in stairs_arts:
                art, box = stairs_arts[zone], STAIRS_DOWN_BOX
            else:
                art, box = category_art(mg, zone, cat, zone_arts[zone])
            art, box = mg.trim_box(art, box)
            # **The chest of the castle wing** is re-projected here, on the cut sprite: the model of `iso_chest` is in
            # the pixels the room draws, and the sheets hand their chest 3 px taller before the trim.
            if cat == "chest":
                fixed = iso_chest(art)
                if fixed is not None:
                    art, box = fixed, furnish_box(*fixed.size)
            tile_arts[zone][cat] = art
            geom[zone][cat] = packed_box(*box)
        for name in sorted(FURNISH_BOX):
            if zone in ZONE_SLOTS and name not in ZONE_SLOTS[zone]:
                continue
            art, box = furnish_trim[name]
            tile_arts[zone][name] = art
            geom[zone][name] = packed_box(*box)
        # Every zone carries the facing chairs and the plain oak table: layouts place them in any zone's rooms.
        for name in sorted(abbey_extra_arts):
            if zone in ZONE_SLOTS:
                continue
            if zone == "abbey" or zone == "feast" or name in ABBEY_SHARED_SLOTS:
                tile_arts[zone][name] = abbey_extra_arts[name]
                geom[zone][name] = abbey_extra_geom[name]
        if zone == "courtyard":
            for name in sorted(garden_arts):
                tile_arts[zone][name] = garden_arts[name]
                geom[zone][name] = garden_geom[name]
    for zone, names in DUPLICATE_DROPS.items():
        if zone not in tile_arts:
            continue
        for name in names:
            tile_arts[zone].pop(name, None)
            geom[zone].pop(name, None)
    # **Every tree of the wood lives in the shared `trees.tpk`**: a zone sheet draws its own oak, birch and dead tree
    # and they are the same three names in every pack, so the packs of the zones carry no `tree_` at all and
    # `tile_anchors.locate` hands any room the tree of the shared pack.
    for zone in sorted(tile_arts):
        for name in sorted(tile_arts[zone]):
            if name.startswith("tree_") and name in tree_arts:
                tile_arts[zone].pop(name)
                geom[zone].pop(name)
    # **The ground of the wood goes with the trees** (see `TREE_EXTRA_SLOTS`): the bush, the fallen log and the stump
    # of the forest sheet, out of every zone pack so that a room of any zone — the cloister, the orchard, the forest —
    # draws the same three. A build of another zone alone leaves them where they are: the trees pack is written only
    # with its whole set.
    for zone in TREE_EXTRA_FROM:
        for name in TREE_EXTRA_SLOTS:
            if name in tile_arts.get(zone, {}):
                tree_arts[name] = tile_arts[zone].pop(name)
                tree_geom[name] = geom[zone].pop(name)
    for zone in sorted(tile_arts):
        for name in TREE_EXTRA_SLOTS:
            tile_arts[zone].pop(name, None)
            geom[zone].pop(name, None)
    # **The bushes go to their own pack** (see `BUSH_SLOTS`): the forest's bush and the two flowering bushes of the
    # garden, out of every zone pack; a build that does not carry the two sheets leaves the pack on the card as it is.
    bush_sprites, bush_boxes = {}, {}
    for name in BUSH_SLOTS:
        for zone in BUSH_FROM:
            if name in tile_arts.get(zone, {}):
                bush_sprites[name] = tile_arts[zone].pop(name)
                bush_boxes[name] = geom[zone].pop(name)
                break
    for zone in sorted(tile_arts):
        for name in BUSH_SLOTS:
            tile_arts[zone].pop(name, None)
            geom[zone].pop(name, None)
    # **The benches go to their own pack**: the plain bench of the first zone of `BENCH_FROM` that has it and its
    # mirror, out of every zone pack so that a room of any zone draws the bench along either diagonal (see
    # `BENCH_SLOTS`).
    bench_sprites, bench_boxes = {}, {}
    for zone in BENCH_FROM + tuple(sorted(tile_arts)):
        if "bench" in tile_arts.get(zone, {}):
            art, box = tile_arts[zone].pop("bench"), geom[zone].pop("bench")
            bench_sprites = {"bench": art, "bench_nw_se": art.transpose(Image.FLIP_LEFT_RIGHT)}
            bench_boxes = {name: box for name in bench_sprites}
            break
    for zone in sorted(tile_arts):
        tile_arts[zone].pop("bench", None)
        geom[zone].pop("bench", None)
    # **The arches go to their own pack**: taken from the first zone of `ARCH_FROM` that has them, and out of every
    # zone pack so that a room of any zone draws the same ones (see `ARCH_SLOTS`).
    arch_sprites, arch_boxes = {}, {}
    for name in ARCH_SLOTS:
        for zone in ARCH_FROM + tuple(sorted(tile_arts)):
            if name in tile_arts.get(zone, {}):
                art, box = tile_arts[zone].pop(name), geom[zone].pop(name)
                if name not in arch_sprites:
                    arch_sprites[name], arch_boxes[name] = art, box
    iso_walls(mg, tile_arts, geom)
    # **What no room draws leaves the zone packs**: the three parked packs are written whole or not at all, out of
    # the same `only is None` gate as the rest, so a build of one zone does not thin the packs of the card.
    parked = []
    if only is None:
        off_zones = [(tree_arts, tree_geom), (bush_sprites, bush_boxes), (arch_sprites, arch_boxes),
                     (bench_sprites, bench_boxes)]
        # **The names that go for good**: taken out of every pack and thrown away, no pack keeps them.
        park(tile_arts, geom, DROPPED_SLOTS, off_zones)
        for pack_name, names in PARKED_PACKS:
            parked_sprites, parked_boxes = park(tile_arts, geom, names, off_zones)
            parked.append((pack_name, parked_sprites, parked_boxes, len(names)))

    creature_arts = {}
    creature_geom = {}

    def add_creature(name, art):
        art, box = mg.trim_box(art, (mg.CHAR_W, mg.CHAR_H, mg.CHAR_X, mg.CHAR_Y))
        creature_arts[name] = art
        creature_geom[name] = packed_box(*box)

    if only is None:
        for name, art in mg.build_knight_2x_frames(mg.KNIGHT_2X_SHEET).items():
            add_creature(name.replace("knight_2x_", "knight_", 1), art)
        for name, art in mg.cast_npc_frames(mg.build_npc_2x_sheets()).items():
            add_creature(name, art)
        for mon, target in MONSTER_TARGET.items():
            for name, art in build_monster_frames(mg, mon, target).items():
                add_creature(name, art)
    ui = {
        "heart_full": mg.make_heart(36, False), "heart_empty": mg.make_heart(36, True),
        "npc_talk": mg.make_talk_bubble(mg.TALK_SIZE),
        "minimap_frame": mg.make_minimap_frame(mg.MINIMAP_FRAME_SHEET, mg.MINIMAP_FRAME_SIZE),
    }

    def write_pack(name, sprites, boxes):
        pack_path = os.path.join(out_dir, name + ".tpk")
        atlases = mg.build_atlases(sprites)
        packed = mg.pack_atlases(atlases, pack_path, boxes)
        if packed > mg.PACK_PRELOAD_LIMIT:
            raise SystemExit("the %s pack is %d bytes, over the %d bytes the kernel preloads" %
                             (name, packed, mg.PACK_PRELOAD_LIMIT))
        print("%s: %d sprites in %d atlases, %d bytes, %d under the %d KiB preload ceiling" %
              (name, len(sprites), len(atlases), packed, mg.PACK_PRELOAD_LIMIT - packed,
               mg.PACK_PRELOAD_LIMIT >> 10))
        os.makedirs(mg.SHEETS, exist_ok=True)
        sheet_path = os.path.join(mg.SHEETS, name + ".png")
        mg.write_sheet(sprites, sheet_path, name)
        print("%s: contact sheet %d bytes" % (os.path.relpath(sheet_path, mg.ROOT), os.path.getsize(sheet_path)))

    # **The four sprites of the interface have no placement of their own** (the page draws them with a size it
    # gives): their anchor is the middle of the picture (docs/75).
    ui_boxes = {name: (art.size[0], art.size[1], art.size[0] // 2, art.size[1] // 2) for name, art in ui.items()}
    if only is None:
        write_pack(mg.CREATURES_PACK, creature_arts, {n: unpack_box(v) for n, v in creature_geom.items()})
        write_pack(mg.ITEMS_PACK, item_trim, {n: unpack_box(v) for n, v in item_geom.items()})
    for zone in zones:
        sprites = dict(tile_arts[zone])
        sprites.update(ui)
        boxes = {name: unpack_box(geom[zone][name]) for name in tile_arts[zone]}
        boxes.update(ui_boxes)
        write_pack(zone, sprites, boxes)
    # **The trees pack is written whole or not at all**: the sixteen trees of the sheet and the bush, the log and the
    # stump of the forest, so a build of one zone that does not carry the forest leaves the pack on the card as it is.
    if tree_arts:
        if len(tree_arts) == len(TREE_SLOTS) + len(TREE_EXTRA_SLOTS):
            write_pack(mg.TREES_PACK, tree_arts, {n: unpack_box(v) for n, v in tree_geom.items()})
        else:
            print("%s: %d of %d sprites in this build, the pack on the card is left as it is" %
                  (mg.TREES_PACK, len(tree_arts), len(TREE_SLOTS) + len(TREE_EXTRA_SLOTS)))
    # **The seasons pack is written whole or not at all**: the sixteen oaks of the sheet — four trees, four seasons
    # each —, so a build that does not carry the sheet leaves the pack on the card as it is.
    if season_arts:
        want = len(SEASON_OAKS) * len(SEASON_ROWS)
        if len(season_arts) == want:
            write_pack(SEASON_PACK, season_arts, {n: unpack_box(v) for n, v in season_geom.items()})
        else:
            print("%s: %d of %d oaks in this build, the pack on the card is left as it is" %
                  (SEASON_PACK, len(season_arts), want))
    # **The bushes pack is written whole or not at all**: the three shrubs, so a build that does not carry the forest
    # and the courtyard leaves the pack on the card as it is.
    if bush_sprites:
        if len(bush_sprites) == len(BUSH_SLOTS):
            write_pack(mg.BUSH_PACK, bush_sprites, {n: unpack_box(b) for n, b in bush_boxes.items()})
        else:
            print("%s: %d of %d bushes in this build, the pack on the card is left as it is" %
                  (mg.BUSH_PACK, len(bush_sprites), len(BUSH_SLOTS)))
    # **The bench pack is written whenever its bench is in the build**: a build of one zone takes the bench from that
    # zone when it is the one of `BENCH_FROM`, and the pack on the card is left as it is otherwise.
    if bench_sprites:
        write_pack(BENCH_PACK, bench_sprites, {n: unpack_box(b) for n, b in bench_boxes.items()})
    # **A pack of arches is written whole or not at all**: a build of one zone would leave the arches it does not
    # carry out of `arches.tpk`, so a partial set leaves the pack on the card as it is.
    if arch_sprites:
        if len(arch_sprites) == len(ARCH_KEPT):
            write_pack(ARCH_PACK, arch_sprites, {n: unpack_box(b) for n, b in arch_boxes.items()})
        else:
            print("%s: %d of %d arches in this build, the pack on the card is left as it is" %
                  (ARCH_PACK, len(arch_sprites), len(ARCH_KEPT)))
    for pack_name, parked_sprites, parked_boxes, want in parked:
        if len(parked_sprites) == want:
            write_pack(pack_name, parked_sprites, {n: unpack_box(b) for n, b in parked_boxes.items()})
        else:
            print("%s: %d of %d parked tiles in this build, the pack on the card is left as it is" %
                  (pack_name, len(parked_sprites), want))






# The eight zone sheets (`res/source/prompt_zone_<zone>.md`). A category the zone has no slot of its own
# for takes the nearest thing its sheet does carry.
PAL.update({
    "throne": {
        "alchemy": "crate", "altar": "throne", "anvil": "crate", "arch": "arch_ne",
        "arch_ne": "arch_ne", "armor_stand": "statue_knight", "banner": "banner", "barrel": "barrel",
        "basket": "crate", "bed": "crate", "bellows": "crate", "bench": "bench",
        "bones": "crate", "bookcase": "chest", "boulder": "crate", "brazier": "brazier",
        "bridge": "crate", "building": "throne", "bush": "oak", "cabinet": "chest",
        "cage": "portcullis", "candelabra": "candelabra", "cart": "crate", "chains": "banner",
        "chair": "chair", "chest": "chest", "cliff": "crate", "coffin": "chest",
        "coins": "crate", "column": "column_royal", "crate": "crate", "crate_stack": "crate",
        "curtain": "curtain", "desk": "table", "door_barred": "door_barred", "door_open": "door_open",
        "fence": "railing_ne", "fence_ne": "railing_ne", "fence_nw": "railing_ne", "fence_se": "railing_sw",
        "fence_sw": "railing_sw", "fireplace": "fireplace", "floor_brick": "marble_a", "floor_checker": "checker",
        "floor_cobble": "marble_a", "floor_cracked": "slab_worn", "floor_crops": "mosaic_royal", "floor_crops_ne_sw": "mosaic_royal",
        "floor_crops_nw_se": "mosaic_royal", "floor_dirt": "slate_dark", "floor_flower": "mosaic_royal", "floor_grass": "marble_a",
        "floor_grate": "inlay_royal", "floor_gravel": "slate_dark", "floor_inlay": "inlay_royal", "floor_leaf": "slate_dark",
        "floor_mosaic": "mosaic_royal", "floor_path": "marble_b", "floor_plowed": "slate_dark", "floor_plowed_ne_sw": "slate_dark",
        "floor_plowed_nw_se": "slate_dark", "floor_roots": "slate_dark", "floor_rough": "slate_dark", "floor_sand": "slate_dark",
        "floor_slab_a": "marble_a", "floor_slab_b": "marble_b", "floor_slab_c": "marble_veined", "floor_water": "inlay_royal",
        "floor_wood": "marble_b", "forge": "fireplace", "grindstone": "crate", "hay_bale": "crate",
        "iron_maiden": "statue_king", "kneeler": "chair", "lantern": "lantern", "lectern": "lectern",
        "log": "crate", "manacles": "banner", "mirror": "mirror", "painting": "painting",
        "path_isolated": "marble_a", "pillory": "statue_king", "platform": "platform", "pot": "crate",
        "potion": "crate", "railing": "railing_ne", "railing_ne": "railing_ne", "railing_sw": "railing_sw",
        "rubble": "crate", "rug_bordered": "rug_bordered", "rug_carpet": "rug_carpet", "rug_checker": "rug_checker",
        "rug_round": "rug_round", "rug_runner": "rug_runner", "rug_straw": "carpet_straight", "rug_striped": "rug_striped",
        "sack": "crate", "sarcophagus": "throne", "sconce": "sconce", "shelf": "chest",
        "shield": "shield", "signpost": "banner", "skull": "banner", "stairs_down": "stairs_down",
        "stairs_up": "stairs_up", "stall": "table", "statue": "statue_knight", "stool": "chair",
        "stump": "crate", "table": "table", "tapestry": "tapestry", "throne": "throne",
        "torch": "torch", "torture_rack": "table", "training_dummy": "statue_king", "tree_birch": "oak",
        "tree_dead": "oak", "tree_fruit": "oak", "tree_oak": "oak", "tree_pine": "oak",
        "trough": "crate", "wall_alt_ne": "wall_carved_ne", "wall_alt_nw": "wall_carved_nw", "wall_corner": "wall_corner",
        "wall_low_ne": "wainscot_ne", "wall_low_nw": "wainscot_nw", "wall_ne": "wall_ne", "wall_nw": "wall_nw",
        "weapon_rack": "weapon_rack", "well_open": "well_roofed", "well_roofed": "well_roofed", "wood_gate": "portcullis",
        "wood_gate_ne": "portcullis", "wood_gate_nw": "portcullis", "workbench": "table",
    },
    "feast": {
        "alchemy": "crate", "altar": "table", "anvil": "crate", "arch": "arch_ne",
        "arch_ne": "arch_ne", "armor_stand": "sideboard", "banner": "banner", "barrel": "barrel",
        "basket": "basket", "bed": "crate", "bellows": "crate", "bench": "bench",
        "bones": "crate", "bookcase": "cupboard", "boulder": "crate", "brazier": "candelabra",
        "bridge": "crate", "building": "sideboard", "bush": "oak", "cabinet": "cupboard",
        "cage": "portcullis", "candelabra": "candelabra", "cart": "crate", "chains": "banner",
        "chair": "chair", "chest": "chest", "cliff": "crate", "coffin": "crate",
        "coins": "crate", "column": "column_round", "crate": "crate", "crate_stack": "crate",
        "cupboard": "cupboard", "curtain": "curtain", "desk": "table", "door_barred": "door_barred",
        "door_open": "door_open", "fence": "railing_ne", "fence_ne": "railing_ne", "fence_nw": "railing_ne",
        "fence_se": "railing_sw", "fence_sw": "railing_sw", "fireplace": "fireplace", "floor_brick": "flagstone",
        "floor_checker": "checker", "floor_cobble": "flagstone", "floor_cracked": "slab", "floor_crops": "mosaic",
        "floor_crops_ne_sw": "mosaic", "floor_crops_nw_se": "mosaic", "floor_dirt": "plank_b", "floor_flower": "mosaic",
        "floor_grass": "flagstone", "floor_grate": "inlay", "floor_gravel": "plank_b", "floor_inlay": "inlay",
        "floor_leaf": "plank_b", "floor_mosaic": "mosaic", "floor_path": "plank_a", "floor_plowed": "plank_b",
        "floor_plowed_ne_sw": "plank_b", "floor_plowed_nw_se": "plank_b", "floor_roots": "plank_b", "floor_rough": "plank_b",
        "floor_sand": "plank_b", "floor_slab_a": "flagstone", "floor_slab_b": "slab", "floor_slab_c": "plank_a",
        "floor_water": "inlay", "floor_wood": "slab", "forge": "crate", "grindstone": "crate",
        "hay_bale": "crate", "iron_maiden": "crate", "kneeler": "stool", "lantern": "lantern",
        "lectern": "trestle", "log": "crate", "manacles": "banner", "mirror": "mirror",
        "painting": "painting", "path_isolated": "flagstone", "pillory": "crate", "platform": "platform",
        "pot": "crate", "potion": "crate", "railing": "railing_ne", "railing_ne": "railing_ne",
        "railing_sw": "railing_sw", "rubble": "crate", "rug_bordered": "rug_bordered", "rug_carpet": "rug_carpet",
        "rug_checker": "rug_checker", "rug_round": "rug_round", "rug_runner": "rug_runner", "rug_straw": "carpet_straight",
        "rug_striped": "rug_striped", "sack": "sack", "sarcophagus": "crate", "sconce": "sconce",
        "shelf": "shelves", "shield": "tapestry", "signpost": "banner", "skull": "banner",
        "stairs_down": "stairs_down", "stairs_up": "stairs_up", "stall": "trestle", "statue": "sideboard",
        "stool": "stool", "stump": "crate", "table": "trestle", "tapestry": "tapestry",
        "throne": "chair", "torch": "torch", "torture_rack": "crate", "training_dummy": "crate",
        "tree_birch": "oak", "tree_dead": "oak", "tree_fruit": "oak", "tree_oak": "oak",
        "tree_pine": "oak", "trough": "crate", "wall_alt_ne": "plaster_ne", "wall_alt_nw": "plaster_nw",
        "wall_corner": "wall_corner", "wall_low_ne": "wainscot_ne", "wall_low_nw": "wainscot_nw", "wall_ne": "wall_ne",
        "wall_nw": "wall_nw", "weapon_rack": "sideboard", "well_open": "well_roofed", "well_roofed": "well_roofed",
        "wood_gate": "portcullis", "wood_gate_ne": "portcullis", "wood_gate_nw": "portcullis", "workbench": "trestle",
    },
    "kitchen": {
        "alchemy": "worktable", "altar": "worktable", "anvil": "crate", "arch": "arch_ne",
        "arch_ne": "arch_ne", "armor_stand": "cheese_rack", "banner": "pots_rack", "barrel": "barrel",
        "basket": "basket", "bed": "crate", "bellows": "crate", "bench": "bench",
        "bones": "crate", "bookcase": "shelf_wall", "boulder": "crate", "brazier": "hearth",
        "bridge": "crate", "building": "oven", "bush": "crate", "cabinet": "crate",
        "cage": "cheese_rack", "candelabra": "lantern", "cart": "crate", "chains": "hooks",
        "chair": "stool", "chest": "crate", "cliff": "crate", "coffin": "crate",
        "coins": "crate", "column": "column_round", "crate": "crate", "crate_stack": "crate",
        "curtain": "herbs", "desk": "worktable", "door_barred": "door_barred", "door_open": "door_open",
        "fence": "railing_ne", "fence_ne": "railing_ne", "fence_nw": "railing_ne", "fence_se": "railing_sw",
        "fence_sw": "railing_sw", "fireplace": "hearth", "floor_brick": "flagstone", "floor_checker": "checker",
        "floor_cobble": "flagstone", "floor_cracked": "slab", "floor_crops": "checker", "floor_crops_ne_sw": "checker",
        "floor_crops_nw_se": "checker", "floor_dirt": "brick_b", "floor_flower": "checker", "floor_grass": "flagstone",
        "floor_grate": "brick_b", "floor_gravel": "brick_b", "floor_inlay": "brick_b", "floor_leaf": "brick_b",
        "floor_mosaic": "checker", "floor_path": "flagstone", "floor_plowed": "brick_b", "floor_plowed_ne_sw": "brick_b",
        "floor_plowed_nw_se": "brick_b", "floor_roots": "brick_b", "floor_rough": "brick_b", "floor_sand": "brick_b",
        "floor_slab_a": "flagstone", "floor_slab_b": "slab", "floor_slab_c": "brick_a", "floor_water": "brick_b",
        "floor_wood": "slab", "forge": "crate", "grindstone": "crate", "hay_bale": "crate",
        "iron_maiden": "crate", "kneeler": "stool", "lantern": "lantern", "lectern": "shelf_wall",
        "log": "crate", "manacles": "hooks", "mirror": "shelf_wall", "painting": "pots_rack",
        "path_isolated": "flagstone", "pillory": "crate", "platform": "platform", "pot": "pot",
        "potion": "mortar", "railing": "railing_ne", "railing_ne": "railing_ne", "railing_sw": "railing_sw",
        "rubble": "crate", "rug_bordered": "rug_bordered", "rug_carpet": "rug_carpet", "rug_checker": "rug_checker",
        "rug_round": "rug_runner", "rug_runner": "rug_runner", "rug_straw": "straw_mat", "rug_striped": "rug_striped",
        "sack": "sack", "sarcophagus": "crate", "sconce": "sconce", "shelf": "shelf_wall",
        "shield": "pots_rack", "signpost": "shelf_wall", "skull": "hooks", "stairs_down": "stairs_down",
        "stairs_up": "stairs_up", "stall": "worktable", "statue": "churn", "stool": "stool",
        "stump": "crate", "table": "worktable", "tapestry": "herbs", "throne": "bench",
        "torch": "torch", "torture_rack": "crate", "training_dummy": "crate", "tree_birch": "crate",
        "tree_dead": "crate", "tree_fruit": "well_open", "tree_oak": "well_open", "tree_pine": "crate",
        "trough": "tub", "wall_alt_ne": "plaster_ne", "wall_alt_nw": "plaster_nw", "wall_corner": "wall_corner",
        "wall_low_ne": "wainscot_ne", "wall_low_nw": "wainscot_nw", "wall_ne": "wall_ne", "wall_nw": "wall_nw",
        "weapon_rack": "hooks", "well_open": "well_open", "well_roofed": "well_roofed", "wood_gate": "hatch",
        "wood_gate_ne": "hatch", "wood_gate_nw": "hatch", "workbench": "worktable",
    },
    "barracks": {
        "alchemy": "crate", "altar": "table", "anvil": "crate", "arch": "arch_ne",
        "arch_ne": "arch_ne", "armor_stand": "armor_stand", "banner": "banner", "barrel": "barrel",
        "basket": "bucket", "bed": "bunk_bed", "bellows": "crate", "bench": "bench",
        "bones": "crate", "bookcase": "footlocker", "boulder": "crate", "brazier": "brazier",
        "bridge": "crate", "building": "chest", "bush": "oak", "cabinet": "footlocker",
        "cage": "pike_stack", "candelabra": "brazier", "cart": "crate", "chains": "weapon_rack",
        "chair": "stool", "chest": "chest", "cliff": "crate", "coffin": "chest",
        "coins": "crate", "column": "column_round", "crate": "crate", "crate_stack": "crate",
        "curtain": "banner", "desk": "table", "door_barred": "door_barred", "door_open": "door_open",
        "fence": "railing_ne", "fence_ne": "railing_ne", "fence_nw": "railing_ne", "fence_se": "railing_sw",
        "fence_sw": "railing_sw", "fireplace": "fireplace", "floor_brick": "flagstone", "floor_checker": "checker",
        "floor_cobble": "flagstone", "floor_cracked": "slab", "floor_crops": "plank_a", "floor_crops_ne_sw": "plank_a",
        "floor_crops_nw_se": "plank_a", "floor_dirt": "plank_b", "floor_flower": "plank_a", "floor_grass": "flagstone",
        "floor_grate": "straw_floor", "floor_gravel": "plank_b", "floor_inlay": "straw_floor", "floor_leaf": "plank_b",
        "floor_mosaic": "plank_a", "floor_path": "cobble", "floor_plowed": "plank_b", "floor_plowed_ne_sw": "plank_b",
        "floor_plowed_nw_se": "plank_b", "floor_roots": "plank_b", "floor_rough": "plank_b", "floor_sand": "plank_b",
        "floor_slab_a": "flagstone", "floor_slab_b": "slab", "floor_slab_c": "plank_a", "floor_water": "straw_floor",
        "floor_wood": "slab", "forge": "crate", "grindstone": "crate", "hay_bale": "crate",
        "iron_maiden": "armor_stand", "kneeler": "bench", "lantern": "lantern", "lectern": "table",
        "log": "crate", "manacles": "weapon_rack", "mirror": "shield", "painting": "painting",
        "path_isolated": "flagstone", "pillory": "pike_stack", "platform": "platform", "pot": "crate",
        "potion": "crate", "railing": "railing_ne", "railing_ne": "railing_ne", "railing_sw": "railing_sw",
        "rubble": "crate", "rug_bordered": "rug_bordered", "rug_carpet": "rug_carpet", "rug_checker": "rug_checker",
        "rug_round": "rug_striped", "rug_runner": "rug_runner", "rug_straw": "straw_mat", "rug_striped": "rug_striped",
        "sack": "supply_sacks", "sarcophagus": "footlocker", "sconce": "sconce", "shelf": "weapon_rack",
        "shield": "shield", "signpost": "banner", "skull": "shield", "stairs_down": "stairs_down",
        "stairs_up": "stairs_up", "stall": "table", "statue": "armor_stand", "stool": "stool",
        "stump": "crate", "table": "table", "tapestry": "tapestry", "throne": "bench",
        "torch": "torch", "torture_rack": "table", "training_dummy": "target", "tree_birch": "oak",
        "tree_dead": "oak", "tree_fruit": "oak", "tree_oak": "oak", "tree_pine": "oak",
        "trough": "crate", "wall_alt_ne": "timber_ne", "wall_alt_nw": "timber_nw", "wall_corner": "wall_corner",
        "wall_low_ne": "wainscot_ne", "wall_low_nw": "wainscot_nw", "wall_ne": "wall_ne", "wall_nw": "wall_nw",
        "weapon_rack": "weapon_rack", "well_open": "well_roofed", "well_roofed": "well_roofed", "wood_gate": "portcullis",
        "wood_gate_ne": "portcullis", "wood_gate_nw": "portcullis", "workbench": "table",
    },
    "stable": {
        "alchemy": "crate", "altar": "grain_bin", "anvil": "crate", "arch": "arch_ne",
        "arch_ne": "arch_ne", "armor_stand": "saddle_post", "banner": "banner", "barrel": "barrel",
        "basket": "feed_bucket", "bed": "straw_heap", "bellows": "crate", "bench": "hay_bale",
        "bones": "crate", "bookcase": "grain_bin", "boulder": "crate", "brazier": "lantern",
        "bridge": "crate", "building": "stall_box", "bush": "oak", "cabinet": "grain_bin",
        "cage": "stall_box", "candelabra": "lantern", "cart": "cart", "chains": "bridle_hook",
        "chair": "bucket", "chest": "tack_chest", "cliff": "crate", "coffin": "grain_bin",
        "coins": "crate", "column": "column_round", "crate": "crate", "crate_stack": "crate",
        "curtain": "bridle_hook", "desk": "grain_bin", "door_barred": "door_barred", "door_open": "door_open",
        "fence": "stall_divider", "fence_ne": "stall_divider", "fence_nw": "stall_divider", "fence_se": "stall_divider",
        "fence_sw": "stall_divider", "fireplace": "fireplace", "floor_brick": "flagstone", "floor_checker": "cobble",
        "floor_cobble": "flagstone", "floor_cracked": "mud", "floor_crops": "gravel", "floor_crops_ne_sw": "gravel",
        "floor_crops_nw_se": "gravel", "floor_dirt": "dirt_b", "floor_flower": "gravel", "floor_grass": "flagstone",
        "floor_grate": "straw_floor", "floor_gravel": "dirt_b", "floor_inlay": "straw_floor", "floor_leaf": "dirt_b",
        "floor_mosaic": "gravel", "floor_path": "gravel", "floor_plowed": "dirt_b", "floor_plowed_ne_sw": "dirt_b",
        "floor_plowed_nw_se": "dirt_b", "floor_roots": "dirt_b", "floor_rough": "dirt_b", "floor_sand": "dirt_b",
        "floor_slab_a": "flagstone", "floor_slab_b": "cobble", "floor_slab_c": "dirt_a", "floor_water": "mud",
        "floor_wood": "cobble", "forge": "crate", "grindstone": "crate", "hay_bale": "hay_bale",
        "iron_maiden": "crate", "kneeler": "hay_bale", "lantern": "lantern", "lectern": "hay_bale",
        "log": "crate", "manacles": "bridle_hook", "mirror": "shield", "painting": "banner",
        "path_isolated": "flagstone", "pillory": "crate", "platform": "platform", "pot": "crate",
        "potion": "crate", "railing": "railing_ne", "railing_ne": "railing_ne", "railing_sw": "railing_sw",
        "rubble": "crate", "rug_bordered": "blanket", "rug_carpet": "blanket", "rug_checker": "blanket",
        "rug_round": "straw_mat", "rug_runner": "blanket", "rug_straw": "hay_mat", "rug_striped": "straw_mat",
        "sack": "sack", "sarcophagus": "grain_bin", "sconce": "sconce", "shelf": "tack_chest",
        "shield": "shield", "signpost": "saddle_post", "skull": "bridle_hook", "stairs_down": "stairs_down",
        "stairs_up": "stairs_up", "stall": "stall_box", "statue": "saddle_post", "stool": "bucket",
        "stump": "crate", "table": "crate", "tapestry": "banner", "throne": "saddle_post",
        "torch": "torch", "torture_rack": "cart", "training_dummy": "saddle_post", "tree_birch": "oak",
        "tree_dead": "oak", "tree_fruit": "oak", "tree_oak": "oak", "tree_pine": "oak",
        "trough": "trough", "wall_alt_ne": "stone_ne", "wall_alt_nw": "stone_nw", "wall_corner": "wall_corner",
        "wall_low_ne": "wainscot_ne", "wall_low_nw": "wainscot_nw", "wall_ne": "wall_ne", "wall_nw": "wall_nw",
        "weapon_rack": "forks_rack", "well_open": "water_pump", "well_roofed": "well_roofed", "wood_gate": "door_barred",
        "wood_gate_ne": "door_barred", "wood_gate_nw": "door_barred", "workbench": "grain_bin",
    },
    "alchemy": {
        "alchemy": "alembic", "altar": "alchemy_bench", "anvil": "worktable", "arch": "arch_ne",
        "arch_ne": "arch_ne", "armor_stand": "cupboard_jars", "banner": "star_chart", "barrel": "barrel",
        "basket": "sack", "bed": "crate", "bellows": "cauldron", "bench": "worktable",
        "bones": "crate", "bookcase": "bottle_rack", "boulder": "crate", "brazier": "brazier",
        "bridge": "crate", "building": "cupboard_jars", "bush": "oak", "cabinet": "cupboard_jars",
        "cage": "bottle_rack", "candelabra": "candelabra", "cart": "crate", "chains": "shelf_jars",
        "chair": "chair", "chest": "cupboard_jars", "cliff": "crate", "coffin": "cupboard_jars",
        "coins": "crate", "column": "column_round", "crate": "crate", "crate_stack": "crate",
        "curtain": "herbs", "desk": "alchemy_bench", "door_barred": "door_barred", "door_open": "door_open",
        "fence": "railing_ne", "fence_ne": "railing_ne", "fence_nw": "railing_ne", "fence_se": "railing_sw",
        "fence_sw": "railing_sw", "fireplace": "fireplace", "floor_brick": "slab", "floor_checker": "slab",
        "floor_cobble": "slab", "floor_cracked": "tile_b", "floor_crops": "mosaic_circle", "floor_crops_ne_sw": "mosaic_circle",
        "floor_crops_nw_se": "mosaic_circle", "floor_dirt": "brick_a", "floor_flower": "mosaic_circle", "floor_grass": "slab",
        "floor_grate": "inlay_circle", "floor_gravel": "brick_a", "floor_inlay": "inlay_circle", "floor_leaf": "brick_a",
        "floor_mosaic": "mosaic_circle", "floor_path": "wood", "floor_plowed": "brick_a", "floor_plowed_ne_sw": "brick_a",
        "floor_plowed_nw_se": "brick_a", "floor_roots": "brick_a", "floor_rough": "brick_a", "floor_sand": "brick_a",
        "floor_slab_a": "slab", "floor_slab_b": "tile_a", "floor_slab_c": "tile_b", "floor_water": "inlay_circle",
        "floor_wood": "tile_a", "forge": "fireplace", "grindstone": "crate", "hay_bale": "crate",
        "iron_maiden": "cupboard_jars", "kneeler": "stool", "lantern": "lantern", "lectern": "alchemy_bench",
        "log": "crate", "manacles": "shelf_jars", "mirror": "star_chart", "painting": "star_chart",
        "path_isolated": "slab", "pillory": "crate", "platform": "platform", "pot": "cauldron",
        "potion": "retort", "railing": "railing_ne", "railing_ne": "railing_ne", "railing_sw": "railing_sw",
        "rubble": "crate", "rug_bordered": "rug_bordered", "rug_carpet": "rug_carpet", "rug_checker": "rug_checker",
        "rug_round": "rug_round", "rug_runner": "rug_runner", "rug_straw": "rug_checker", "rug_striped": "rug_striped",
        "sack": "sack", "sarcophagus": "cupboard_jars", "sconce": "sconce", "shelf": "shelf_jars",
        "shield": "bottle_rack", "signpost": "star_chart", "skull": "skull_horned", "stairs_down": "stairs_down",
        "stairs_up": "stairs_up", "stall": "worktable", "statue": "urn", "stool": "stool",
        "stump": "crate", "table": "alchemy_bench", "tapestry": "star_chart", "throne": "chair",
        "torch": "torch", "torture_rack": "worktable", "training_dummy": "urn", "tree_birch": "oak",
        "tree_dead": "oak", "tree_fruit": "oak", "tree_oak": "oak", "tree_pine": "oak",
        "trough": "crate", "wall_alt_ne": "wall_carved_ne", "wall_alt_nw": "wall_carved_nw", "wall_corner": "wall_corner",
        "wall_low_ne": "wainscot_ne", "wall_low_nw": "wainscot_nw", "wall_ne": "wall_ne", "wall_nw": "wall_nw",
        "weapon_rack": "bottle_rack", "well_open": "well_open", "well_roofed": "well_open", "wood_gate": "portcullis",
        "wood_gate_ne": "portcullis", "wood_gate_nw": "portcullis", "workbench": "worktable",
    },
    "dorm": {
        "alchemy": "flagstone", "altar": "dresser", "anvil": "flagstone", "arch": "arch_ne",
        "arch_ne": "arch_ne", "armor_stand": "clothes_rack", "banner": "tapestry", "barrel": "trunk",
        "basket": "basket", "bed": "bed_single", "bellows": "flagstone", "bench": "bedside_table",
        "bones": "flagstone", "bookcase": "wardrobe", "boulder": "flagstone", "brazier": "candle_stand",
        "bridge": "flagstone", "building": "wardrobe", "bush": "oak", "cabinet": "wardrobe",
        "cage": "wardrobe", "candelabra": "candle_stand", "cart": "flagstone", "chains": "clothes_rack",
        "chair": "footstool", "chest": "chest", "cliff": "flagstone", "coffin": "trunk",
        "coins": "flagstone", "column": "column_round", "crate": "trunk", "crate_stack": "flagstone",
        "curtain": "curtain", "desk": "small_table", "door_barred": "door_barred", "door_open": "door_open",
        "fence": "railing_ne", "fence_ne": "railing_ne", "fence_nw": "railing_ne", "fence_se": "railing_sw",
        "fence_sw": "railing_sw", "fireplace": "fireplace", "floor_brick": "flagstone", "floor_checker": "checker",
        "floor_cobble": "flagstone", "floor_cracked": "slab", "floor_crops": "carpet_floor", "floor_crops_ne_sw": "carpet_floor",
        "floor_crops_nw_se": "carpet_floor", "floor_dirt": "plank_b", "floor_flower": "carpet_floor", "floor_grass": "flagstone",
        "floor_grate": "weave", "floor_gravel": "plank_b", "floor_inlay": "weave", "floor_leaf": "plank_b",
        "floor_mosaic": "carpet_floor", "floor_path": "plank_a", "floor_plowed": "plank_b", "floor_plowed_ne_sw": "plank_b",
        "floor_plowed_nw_se": "plank_b", "floor_roots": "plank_b", "floor_rough": "plank_b", "floor_sand": "plank_b",
        "floor_slab_a": "flagstone", "floor_slab_b": "slab", "floor_slab_c": "plank_a", "floor_water": "weave",
        "floor_wood": "slab", "forge": "flagstone", "grindstone": "flagstone", "hay_bale": "flagstone",
        "iron_maiden": "wardrobe", "kneeler": "footstool", "lantern": "lantern", "lectern": "small_table",
        "log": "flagstone", "manacles": "clothes_rack", "mirror": "mirror", "painting": "painting",
        "path_isolated": "flagstone", "pillory": "flagstone", "platform": "platform", "pot": "flagstone",
        "potion": "flagstone", "railing": "railing_ne", "railing_ne": "railing_ne", "railing_sw": "railing_sw",
        "rubble": "flagstone", "rug_bordered": "rug_bordered", "rug_carpet": "rug_carpet", "rug_checker": "rug_checker",
        "rug_round": "rug_round", "rug_runner": "rug_runner", "rug_straw": "weave", "rug_striped": "rug_striped",
        "sack": "basket", "sarcophagus": "trunk", "sconce": "sconce", "shelf": "shelf_wall",
        "shield": "mirror", "signpost": "shelf_wall", "skull": "mirror", "stairs_down": "stairs_down",
        "stairs_up": "stairs_up", "stall": "dresser", "statue": "clothes_rack", "stool": "footstool",
        "stump": "flagstone", "table": "small_table", "tapestry": "tapestry", "throne": "trunk",
        "torch": "torch", "torture_rack": "bed_single", "training_dummy": "clothes_rack", "tree_birch": "oak",
        "tree_dead": "oak", "tree_fruit": "oak", "tree_oak": "oak", "tree_pine": "oak",
        "trough": "flagstone", "wall_alt_ne": "cloth_ne", "wall_alt_nw": "cloth_nw", "wall_corner": "wall_corner",
        "wall_low_ne": "wainscot_ne", "wall_low_nw": "wainscot_nw", "wall_ne": "wall_ne", "wall_nw": "wall_nw",
        "weapon_rack": "clothes_rack", "well_open": "well_roofed", "well_roofed": "well_roofed", "wood_gate": "curtain_door",
        "wood_gate_ne": "curtain_door", "wood_gate_nw": "curtain_door", "workbench": "dresser",
    },
    "courtyard": {
        "alchemy": "flower_pot", "altar": "fountain_small", "anvil": "flower_pot", "arch": "arch_ne",
        "arch_ne": "arch_ne", "armor_stand": "statue", "banner": "gate_pillar", "barrel": "flower_pot",
        "basket": "flower_pot", "bed": "flower_pot", "bellows": "flower_pot", "bench": "bench_stone",
        "bones": "flower_pot", "bookcase": "trellis", "boulder": "flower_pot", "brazier": "sundial",
        "bridge": "bridge", "building": "garden_arch", "bush": "bush", "cabinet": "planter",
        "cage": "trellis", "candelabra": "sundial", "cart": "wheelbarrow", "chains": "trellis",
        "chair": "bench_stone", "chest": "planter", "cliff": "flower_pot", "coffin": "planter",
        "coins": "flower_pot", "column": "column_round", "crate": "planter", "crate_stack": "flower_pot",
        "curtain": "trellis", "desk": "bench_stone", "door_barred": "door_open", "door_open": "door_open",
        "fence": "railing_ne", "fence_ne": "railing_ne", "fence_nw": "railing_ne", "fence_se": "railing_sw",
        "fence_sw": "railing_sw", "fireplace": "fountain_small", "floor_brick": "slab", "floor_checker": "paving_b",
        "floor_cobble": "slab", "floor_cracked": "step_stone", "floor_crops": "herb_bed", "floor_crops_ne_sw": "herb_bed",
        "floor_crops_nw_se": "herb_bed", "floor_dirt": "earth", "floor_flower": "parterre_a", "floor_grass": "grass_a",
        "floor_grate": "step_stone", "floor_gravel": "gravel_a", "floor_inlay": "step_stone", "floor_leaf": "moss",
        "floor_mosaic": "kerb", "floor_path": "path_straight", "floor_plowed": "moss", "floor_plowed_ne_sw": "moss",
        "floor_plowed_nw_se": "moss", "floor_roots": "moss", "floor_rough": "moss", "floor_sand": "gravel_b",
        "floor_slab_a": "slab", "floor_slab_b": "paving_a", "floor_slab_c": "paving_b", "floor_water": "water_a",
        "floor_wood": "paving_a", "forge": "flower_pot", "grindstone": "flower_pot", "hay_bale": "planter",
        "iron_maiden": "statue", "kneeler": "bench_stone", "lantern": "sundial", "lectern": "sundial",
        "log": "flower_pot", "manacles": "trellis", "mirror": "fountain_small", "painting": "trellis",
        "path_isolated": "slab", "pillory": "flower_pot", "platform": "platform", "pot": "flower_pot",
        "potion": "flower_pot", "railing": "railing_ne", "railing_ne": "railing_ne", "railing_sw": "railing_sw",
        "rubble": "flower_pot", "rug_bordered": "flower_bed", "rug_carpet": "flower_bed", "rug_checker": "flower_bed",
        "rug_round": "flower_bed", "rug_runner": "path_straight", "rug_straw": "flower_bed", "rug_striped": "flower_bed",
        "sack": "flower_pot", "sarcophagus": "planter", "sconce": "sundial", "shelf": "trellis",
        "shield": "statue", "signpost": "gate_pillar", "skull": "topiary", "stairs_down": "stairs_down",
        "stairs_up": "stairs_up", "stall": "planter", "statue": "statue", "stool": "bench_stone",
        "stump": "flower_pot", "table": "bench_stone", "tapestry": "trellis", "throne": "bench_stone",
        "torch": "sundial", "torture_rack": "bench_stone", "training_dummy": "statue", "tree_birch": "tree_yew",
        "tree_dead": "tree_bare", "tree_fruit": "tree_oak", "tree_oak": "tree_oak", "tree_pine": "tree_yew",
        "trough": "planter", "wall_alt_ne": "hedge_ne", "wall_alt_nw": "hedge_nw", "wall_corner": "wall_corner",
        "wall_low_ne": "low_wall_ne", "wall_low_nw": "low_wall_nw", "wall_ne": "wall_stone_ne", "wall_nw": "wall_stone_nw",
        "weapon_rack": "trellis", "well_open": "well_open", "well_roofed": "well_roofed", "wood_gate": "wood_gate",
        "wood_gate_ne": "wood_gate", "wood_gate_nw": "wood_gate", "workbench": "bench_stone",
    },
})
