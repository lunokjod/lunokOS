#!/usr/bin/env python3
# Builds the creatures, items and twelve zone packs and tile_anchors.lua from the generated 2x sheets.

import math
import os

from PIL import Image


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
        ("castle_statue_bust_facing_sw", 88, 96), None,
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
    ("hedge_low_nw", 72, 48), ("hedge_corner", 72, 48), ("planter_herb", 72, 48), ("tree_yew", 100, 140),
    ("floor_mosaic_abbey", 128, 64), ("floor_inlay_abbey", 128, 64), ("floor_checker_abbey", 128, 64),
    ("altar_plain_nw_se", 84, 106), ("choir_stall_ne_sw", 76, 100), ("choir_stall_nw_se", 76, 100),
    ("scriptorium_desk_nw_se", 84, 72), ("abbey_table_nw_se", 84, 84),
]
# **The missing hedge orientations**: the sheet draws only NE/NW; the south and east borders use the same
# box hedge mirrored, as the shared fence tiles do.
ABBEY_HEDGE_SLOTS = [
    ("hedge_low_se", 72, 64), ("hedge_low_sw", 72, 64),
    ("hedge_corner_e", 80, 96), ("hedge_corner_w", 80, 96), ("hedge_corner_s", 144, 64),
]
ABBEY_FURNISH_SLOTS = [
    ("bed_abbey_head_ne", 148, 112), ("bed_abbey_head_sw", 148, 112),
    ("bed_abbey_head_nw", 148, 112), ("bed_abbey_head_se", 148, 112),
    ("chair_abbey_facing_sw", 48, 70), ("chair_abbey_facing_se", 48, 70),
    ("chair_abbey_facing_ne", 48, 46), ("chair_abbey_facing_nw", 48, 46),
]
ABBEY_CHAIR_SLOTS = {slot[0] for slot in ABBEY_FURNISH_SLOTS if slot[0].startswith("chair_abbey_")}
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
# vertically into the cell footprint, the same one `floor_*` and `path_*` use.
STAIRS_DOWN_SHEET = "prompt_stairs_down.png"
STAIRS_DOWN_COLUMN = {"castle": 0, "abbey": 1, "catacombs": 2}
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
        "bed": "bench_a", "desk": "bench_b", "statue": "saint_se", "altar": "altar_plain_nw_se",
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
    'wall_reinforced_ne': (80, 136, 16, 128),
    'wall_reinforced_nw': (80, 136, 64, 128),
    'wall_reinforced_se': (80, 136, 16, 104),
    'wall_reinforced_sw': (80, 136, 64, 104),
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


def category_art(mg, zone, category, arts):
    base, side = wall_decor_side(category)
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
    if (zone, category) in CATEGORY_WARP:
        art = tile_perspective(art)
    box = CAT_BOX_BY_ZONE.get(zone, {}).get(category)
    if box is None:
        box = CAT_BOX.get(category)
    if box is None:
        return art, tile_box_for(category, art)
    w, h, ax, ay = box
    if is_grid_tile(category):
        return resize_ink(art, w, h), box
    scale = min(1.0, w / float(art.width), h / float(art.height))
    sw = max(1, int(round(art.width * scale)))
    sh = max(1, int(round(art.height * scale)))
    if category == "building":
        # The cottage is a billboard on one cell: its footprint is the 2:1 diamond of its own width, not the
        # 128 px depth the old 552-wide box carried.
        return resize_ink(art, sw, sh), furnish_box(sw, sh)
    art = resize_ink(art, sw, sh)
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


def furnish_perspective(art, name):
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
        # **The clipped hedge pieces are centred on their cell**: the anchor is the middle of the hedge run (or the
        # bend of a corner) so the block sits in the middle of its tile instead of on the cell edge.
        if name.startswith("hedge_"):
            ay = HEDGE_H - HEDGE_SKIRT
            if name == "hedge_corner":
                return (64, HEDGE_H, 32, ay - 32)
            if name == "hedge_corner_e":
                return (40, HEDGE_H + 32, 32, ay)
            if name == "hedge_corner_w":
                return (40, HEDGE_H + 32, 8, ay)
            if name == "hedge_corner_s":
                return (64, HEDGE_H, 32, ay)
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
            name, w, h = ABBEY_CLOISTER_SLOTS[ri * 8 + ci]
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
    def corner_art(parts):
        xmin = min(x for _, x, _ in parts)
        ymin = min(y for _, _, y in parts)
        xmax = max(x + art.width for art, x, _ in parts)
        ymax = max(y + art.height for art, _, y in parts)
        out = Image.new("RGBA", (xmax - xmin, ymax - ymin), (0, 0, 0, 0))
        for art, x, y in parts:
            out.alpha_composite(art, (x - xmin, y - ymin))
        return out
    nw, ne = arts.get("hedge_low_nw"), arts.get("hedge_low_ne")
    se, sw = arts.get("hedge_low_se"), arts.get("hedge_low_sw")
    if nw is not None and ne is not None and se is not None and sw is not None:
        ay = -(HEDGE_H - HEDGE_SKIRT)
        fy = -(HEDGE_H - HEDGE_SKIRT - 32)
        arts["hedge_corner"] = corner_art([(nw, -64, ay), (ne, -8, ay)])
        arts["hedge_corner_e"] = corner_art([(ne, -8, ay), (sw, 0, fy)])
        arts["hedge_corner_w"] = corner_art([(se, -72, fy), (nw, -64, ay)])
        arts["hedge_corner_s"] = corner_art([(se, -72, fy), (sw, 0, fy)])
        # **Each arm of a corner reaches only the midpoint of the shared edge**: the straight of the neighbouring
        # cell already covers from its centre to that midpoint, so a full-length arm would overlap it by half a cell.
        for name, x0, x1 in (("hedge_corner", 32, 96), ("hedge_corner_e", 40, 80),
                             ("hedge_corner_w", 0, 40), ("hedge_corner_s", 40, 104)):
            arts[name] = arts[name].crop((x0, 0, x1, arts[name].height))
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


def write_anchors(mg, geom, creature_geom, item_geom, path):
    keys = sorted({name for zone in ZONE_ORDER for name in geom[zone]})
    ckeys = sorted(creature_geom)
    ikeys = sorted(item_geom)
    # **One list of names and one list of boxes for the twelve zones**: written out as name=number pairs the same
    # anchors took 115 kB, and a module may carry 64 kB.
    boxes, index, rows = [], {}, {}
    for zone in ZONE_ORDER:
        row = []
        for name in keys:
            value = geom[zone].get(name, 0)
            i = index.get(value)
            if i is None:
                i = len(boxes) + 1
                index[value] = i
                boxes.append(value)
            row.append(str(i))
        rows[zone] = row
    lines = [
        "-- Generated by tools/make_dungeon_o_clock_tiles.py; do not edit.",
        "local M = {}",
        "M.zone = 'forest'",
        "-- **The packs of a zone and the shared packs of the characters and the items**: the app's own `res/tiles`",
        "-- first and `/sd/data/dungeon_o_clock/` when the app does not carry the pack, so a small install can",
        "-- leave them on the card and a card brings the rest, the cast and the items.",
        "local packs = {",
    ]
    for zone in ZONE_ORDER:
        lines.append("  %s = '%s.tpk'," % (zone, zone))
    lines.append("}")
    lines.append("local creatures = '%s.tpk'" % mg.CREATURES_PACK)
    lines.append("local items = '%s.tpk'" % mg.ITEMS_PACK)
    def chunk(values, width=32):
        return [",".join(values[i:i + width]) + "," for i in range(0, len(values), width)]

    lines.append("local kName = {")
    lines.extend(chunk(["'%s'" % k for k in keys]))
    lines.append("}")
    lines.append("local kBox = {")
    lines.extend(chunk([str(v) for v in boxes], 24))
    lines.append("}")
    lines.append("local geom = {")
    for zone in ZONE_ORDER:
        lines.append("  %s = {" % zone)
        lines.extend(chunk(rows[zone], 64))
        lines.append("  },")
    lines.append("}")
    lines.append("local kCreature = {")
    lines.extend(chunk(["'%s'" % k for k in ckeys], 16))
    lines.append("}")
    lines.append("local kCBox = {")
    cboxes = [creature_geom[name] for name in ckeys]
    lines.extend(chunk([str(v) for v in cboxes], 24))
    lines.append("}")
    lines.append("local kItem = {")
    lines.extend(chunk(["'%s'" % k for k in ikeys], 16))
    lines.append("}")
    lines.append("local kItemBox = {")
    iboxes = [item_geom[name] for name in ikeys]
    lines.extend(chunk([str(v) for v in iboxes], 24))
    lines.append("}")
    lines.append("""local kAt = {}
for i = 1, #kName do kAt[kName[i]] = i end
local kCat = {}
for i = 1, #kCreature do kCat[kCreature[i]] = i end
local kItemAt = {}
for i = 1, #kItem do kItemAt[kItem[i]] = i end
local zone_paths, zone_boxes, zone_name = {}, {}, nil
local cboxes = {}
local itemboxes = {}
local kApp = '/res/tiles/'
local kCard = '/sd/data/dungeon_o_clock/'
local kBase = {}
-- **Only the current zone's names are kept** (docs/75): the paths and boxes of a zone are rebuilt from
-- the tables of the module when it is entered again, so visiting all twelve zones does not grow the heap.
local function zone_cache()
  if zone_name ~= M.zone then
    zone_name = M.zone
    zone_paths, zone_boxes = {}, {}
  end
  return zone_paths, zone_boxes
end
local function pack_dir(pack)
  local dir = kBase[pack]
  if dir == nil then
    dir = kApp
    if fs == nil or fs.stat == nil or fs.stat(dir .. pack) == nil then dir = kCard end
    kBase[pack] = dir
  end
  return dir
end
local function decode(v)
  local h = v % 1024; v = (v - h) // 1024
  local w = v % 1024; v = (v - w) // 1024
  local ay = v % 1024 - 512
  local ax = (v - (ay + 512)) // 1024 - 512
  return { w, h, ax, ay }
end
-- **A pack is the app's own `res/tiles` or the card's `/sd/data/dungeon_o_clock`**: the directory is asked
-- once for each pack and kept in `kBase`.
function M.path(name)
  if kCat[name] ~= nil then return pack_dir(creatures) .. creatures .. '#' .. name end
  if kItemAt[name] ~= nil then return pack_dir(items) .. items .. '#' .. name end
  local paths = zone_cache()
  local p = paths[name]
  if p == nil then
    local pack = packs[M.zone] or (M.zone .. '.tpk')
    p = pack_dir(pack) .. pack .. '#' .. name
    paths[name] = p
  end
  return p
end
-- **Is the pack of a zone on the board**: its `res/tiles` first, the card after it; a board without a pack has
-- no tiles, and a room whose theme wants a pack it does not carry falls back to the pack of its area.
function M.has(name)
  if packs[name] == nil or fs == nil or fs.stat == nil then return false end
  return fs.stat(pack_dir(packs[name]) .. packs[name]) ~= nil
end
function M.box(name)
  local at = kCat[name]
  if at ~= nil then
    local g = cboxes[name]
    if g == nil then g = decode(kCBox[at]); cboxes[name] = g end
    return g
  end
  local i = kItemAt[name]
  if i ~= nil then
    local g = itemboxes[name]
    if g == nil then g = decode(kItemBox[i]); itemboxes[name] = g end
    return g
  end
  local _, boxes = zone_cache()
  local g = boxes[name]
  if g == nil then
    at = kAt[name]
    if at == nil then return nil end
    g = decode(kBox[geom[M.zone][at]]); boxes[name] = g
  end
  return g
end
return M
""")
    text = "\n".join(lines)
    with open(path, "w", encoding="utf-8") as handle:
        handle.write(text)
    return len(text)


# The zone sheets that call the same shared prop by another slot name.
SHARED_ALIAS = {
    "dead_tree": "tree_dead",
    "bush_a": "bush", "bush_b": "bush",
    "boulder_a": "boulder", "boulder_b": "boulder",
    "stone_fence": "fence_ne",
}


def build(mg, out_dir=None):
    out_dir = out_dir or mg.OUT
    os.makedirs(out_dir, exist_ok=True)
    zone_arts = {}
    for zone in ZONE_ORDER:
        path = os.path.join(mg.SOURCE, "prompt_zone_%s.png" % zone)
        zone_arts[zone] = extract_zone_tiles(mg, zone, path)
    # **The shared props win everywhere**: the doors, stairs, columns, trees and wells of `prompt_shared.png` replace
    # the zone's own drawing of the same slot, so every pack carries one art for the pieces all of them repeat.
    shared_path = os.path.join(mg.SOURCE, "prompt_shared.png")
    if os.path.exists(shared_path):
        shared = extract_zone_tiles(mg, "shared", shared_path)
        # The sheets that name the same prop with another slot take the shared art through the alias.
        for old_name, new_name in SHARED_ALIAS.items():
            if new_name in shared:
                shared[old_name] = shared[new_name]
        for zone in ZONE_ORDER:
            for name, art in shared.items():
                if name in zone_arts[zone]:
                    zone_arts[zone][name] = art
        print("shared: %d slots taken from prompt_shared.png" % len(shared))
    abbey_extra_arts = {}
    abbey_extra_geom = {}
    cloister_path = os.path.join(mg.SOURCE, "prompt_zone_abbey_cloister.png")
    if os.path.exists(cloister_path):
        extra = extract_abbey_cloister(mg, cloister_path)
        zone_arts["abbey"].update(extra)
        for name, w, h in ABBEY_CLOISTER_SLOTS + ABBEY_HEDGE_SLOTS:
            art, box = mg.trim_box(extra[name], abbey_slot_box(name, w, h))
            abbey_extra_arts[name] = art
            abbey_extra_geom[name] = packed_box(*box)
    arcade_path = os.path.join(mg.SOURCE, "prompt_arcade_abbey.png")
    if os.path.exists(arcade_path):
        extra = extract_abbey_arcade(mg, arcade_path)
        zone_arts["abbey"].update(extra)
        for name, w, h in ABBEY_ARCADE_SLOTS:
            art, box = mg.trim_box(extra[name], abbey_slot_box(name, w, h))
            abbey_extra_arts[name] = art
            abbey_extra_geom[name] = packed_box(*box)
    abbey_furnish_path = os.path.join(mg.SOURCE, "prompt_furnish_abbey.png")
    if os.path.exists(abbey_furnish_path):
        extra = extract_furnish(mg, abbey_furnish_path, ABBEY_FURNISH_SLOTS, 4, 2, ABBEY_CHAIR_SLOTS)
        zone_arts["abbey"].update(extra)
        for name, w, h in ABBEY_FURNISH_SLOTS:
            art = extra[name]
            if name in ABBEY_CHAIR_SLOTS:
                art = resize_ink(tile_perspective(art), w, h)
                art, box = mg.trim_box(art, furnish_box(w, h))
                zone_arts["abbey"][name] = art
            else:
                art, box = mg.trim_box(art, furnish_box(w, h))
            abbey_extra_arts[name] = art
            abbey_extra_geom[name] = packed_box(*box)
    furnish_arts = {}
    for stem, slots in FURNISH_SLOTS.items():
        furnish_arts.update(extract_furnish(mg, os.path.join(mg.SOURCE, stem + ".png"), slots))
    furnish_trim = {}
    for name in sorted(FURNISH_BOX):
        art = furnish_perspective(furnish_arts[name], name)
        w, h = FURNISH_BOX[name]
        if art.size != (w, h):
            w, h = art.size
        furnish_trim[name] = mg.trim_box(art, furnish_box(w, h))
    item_arts = {}
    for stem, slots in ITEMS_SLOTS.items():
        item_arts.update(extract_furnish(mg, os.path.join(mg.SOURCE, stem + ".png"), slots))
    item_trim = {}
    item_geom = {}
    for name in sorted(ITEM_BOX):
        art, box = mg.trim_box(item_arts[name], furnish_box(*ITEM_BOX[name]))
        item_trim[name] = art
        item_geom[name] = packed_box(*box)
    stairs_arts = extract_stairs_down(mg)
    geom = {}
    tile_arts = {}
    for zone in ZONE_ORDER:
        geom[zone] = {}
        tile_arts[zone] = {}
        for cat in sorted(CAT_BOX):
            if cat == "stairs_down" and stairs_arts is not None and zone in stairs_arts:
                art, box = stairs_arts[zone], STAIRS_DOWN_BOX
            else:
                art, box = category_art(mg, zone, cat, zone_arts[zone])
            art, box = mg.trim_box(art, box)
            tile_arts[zone][cat] = art
            geom[zone][cat] = packed_box(*box)
        for name in sorted(FURNISH_BOX):
            art, box = furnish_trim[name]
            tile_arts[zone][name] = art
            geom[zone][name] = packed_box(*box)
        if zone == "abbey" or zone == "feast":
            for name in sorted(abbey_extra_arts):
                if zone == "abbey" or name.find("chair_abbey_") != -1:
                    tile_arts[zone][name] = abbey_extra_arts[name]
                    geom[zone][name] = abbey_extra_geom[name]

    creature_arts = {}
    creature_geom = {}

    def add_creature(name, art):
        art, box = mg.trim_box(art, (mg.CHAR_W, mg.CHAR_H, mg.CHAR_X, mg.CHAR_Y))
        creature_arts[name] = art
        creature_geom[name] = packed_box(*box)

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

    def write_pack(name, sprites):
        pack_path = os.path.join(out_dir, name + ".tpk")
        atlases = mg.build_atlases(sprites)
        packed = mg.pack_atlases(atlases, pack_path)
        if packed > mg.PACK_PRELOAD_LIMIT:
            raise SystemExit("the %s pack is %d bytes, over the %d bytes the kernel preloads" %
                             (name, packed, mg.PACK_PRELOAD_LIMIT))
        print("%s: %d sprites in %d atlases, %d bytes, %d under the %d KiB preload ceiling" %
              (name, len(sprites), len(atlases), packed, mg.PACK_PRELOAD_LIMIT - packed,
               mg.PACK_PRELOAD_LIMIT >> 10))
        sheet_path = os.path.join(out_dir, name + ".png")
        mg.write_sheet(sprites, sheet_path, name)
        print("%s: contact sheet %d bytes" % (os.path.relpath(sheet_path, mg.ROOT), os.path.getsize(sheet_path)))

    write_pack(mg.CREATURES_PACK, creature_arts)
    write_pack(mg.ITEMS_PACK, item_trim)
    for zone in ZONE_ORDER:
        sprites = dict(tile_arts[zone])
        sprites.update(ui)
        write_pack(zone, sprites)
    anchors_path = os.path.join(mg.APP, "tile_anchors.lua")
    size = write_anchors(mg, geom, creature_geom, item_geom, anchors_path)
    print("%s: %d bytes" % (os.path.relpath(anchors_path, mg.ROOT), size))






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
