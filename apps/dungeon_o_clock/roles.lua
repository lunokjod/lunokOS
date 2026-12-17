local kSurfaceLift, kAltarLift = 44, 46
local kRole = {}

local function split(s)
  local out = {}
  for name in s:gmatch('%S+') do out[#out + 1] = name end
  return out
end

local function join(...)
  local out = {}
  for i = 1, select('#', ...) do
    local list = select(i, ...)
    for j = 1, #list do out[#out + 1] = list[j] end
  end
  return out
end

local function keep(list, part)
  local out = {}
  for i = 1, #list do
    if list[i]:find(part, 1, true) then out[#out + 1] = list[i] end
  end
  return out
end

local walls_ne = split([[
  castle_wall_carved_arches_edge_ne castle_wall_fresco_edge_ne castle_wall_gothic_tracery_edge_ne
  castle_wall_niche_edge_ne castle_wall_pilasters_edge_ne castle_wall_royal_ashlar_edge_ne
  castle_wall_royal_relief_edge_ne castle_wall_stained_glass_edge_ne castle_wall_wainscot_edge_ne
]])
local walls_nw = split([[
  castle_wall_carved_arches_edge_nw castle_wall_fresco_edge_nw castle_wall_gothic_tracery_edge_nw
  castle_wall_niche_edge_nw castle_wall_pilasters_edge_nw castle_wall_royal_ashlar_edge_nw
  castle_wall_royal_relief_edge_nw castle_wall_stained_glass_edge_nw castle_wall_wainscot_edge_nw
]])
local walls_se = split([[
  castle_wall_carved_arches_edge_se castle_wall_fresco_edge_se castle_wall_gothic_tracery_edge_se
  castle_wall_niche_edge_se castle_wall_pilasters_edge_se castle_wall_royal_ashlar_edge_se
  castle_wall_royal_relief_edge_se castle_wall_stained_glass_edge_se castle_wall_wainscot_edge_se
]])
local walls_sw = split([[
  castle_wall_carved_arches_edge_sw castle_wall_fresco_edge_sw castle_wall_gothic_tracery_edge_sw
  castle_wall_niche_edge_sw castle_wall_pilasters_edge_sw castle_wall_royal_ashlar_edge_sw
  castle_wall_royal_relief_edge_sw castle_wall_stained_glass_edge_sw castle_wall_wainscot_edge_sw
]])
local wall_sw = split([[
  castle_curtain_closed_facing_sw castle_curtain_half_open_facing_sw castle_curtain_open_facing_sw
  castle_curtain_single_left_facing_sw castle_curtain_single_right_facing_sw castle_curtain_valance_facing_sw
  castle_painting_castle_facing_sw castle_painting_hunt_facing_sw castle_painting_king_facing_sw
  castle_painting_knight_facing_sw castle_painting_landscape_facing_sw castle_painting_noble_facing_sw
  castle_painting_queen_facing_sw castle_painting_saint_facing_sw castle_painting_still_life_facing_sw
  castle_sconce_double_candle_facing_sw castle_sconce_iron_lantern_facing_sw castle_sconce_single_candle_facing_sw
  castle_sconce_triple_candle_facing_sw castle_tapestry_cross_facing_sw castle_tapestry_crown_facing_sw
  castle_tapestry_eagle_facing_sw castle_tapestry_fleur_facing_sw castle_tapestry_lion_facing_sw
  castle_tapestry_stag_facing_sw castle_tapestry_tower_facing_sw castle_torch_basket_lit_01_facing_sw
  castle_torch_basket_lit_02_facing_sw castle_torch_basket_unlit_facing_sw castle_torch_iron_lit_01_facing_sw
  castle_torch_iron_lit_02_facing_sw castle_torch_iron_unlit_facing_sw castle_torch_wood_lit_01_facing_sw
  castle_torch_wood_lit_02_facing_sw castle_torch_wood_unlit_facing_sw castle_wall_crossed_halberds_facing_sw
  castle_wall_mirror_facing_sw castle_wall_round_mirror_facing_sw castle_wall_shield_crown_facing_sw
  castle_wall_shield_fleur_facing_sw castle_wall_sun_dial_facing_sw
]])
local wall_se = split([[
  castle_curtain_closed_facing_se castle_curtain_half_open_facing_se castle_curtain_open_facing_se
  castle_curtain_single_left_facing_se castle_curtain_single_right_facing_se castle_curtain_valance_facing_se
  castle_painting_castle_facing_se castle_painting_hunt_facing_se castle_painting_king_facing_se
  castle_painting_knight_facing_se castle_painting_landscape_facing_se castle_painting_noble_facing_se
  castle_painting_queen_facing_se castle_painting_saint_facing_se castle_painting_still_life_facing_se
  castle_sconce_double_candle_facing_se castle_sconce_iron_lantern_facing_se castle_sconce_single_candle_facing_se
  castle_sconce_triple_candle_facing_se castle_tapestry_cross_facing_se castle_tapestry_crown_facing_se
  castle_tapestry_eagle_facing_se castle_tapestry_fleur_facing_se castle_tapestry_lion_facing_se
  castle_tapestry_stag_facing_se castle_tapestry_tower_facing_se castle_torch_basket_lit_01_facing_se
  castle_torch_basket_lit_02_facing_se castle_torch_basket_unlit_facing_se castle_torch_iron_lit_01_facing_se
  castle_torch_iron_lit_02_facing_se castle_torch_iron_unlit_facing_se castle_torch_wood_lit_01_facing_se
  castle_torch_wood_lit_02_facing_se castle_torch_wood_unlit_facing_se castle_wall_crossed_halberds_facing_se
  castle_wall_mirror_facing_se castle_wall_round_mirror_facing_se castle_wall_shield_crown_facing_se
  castle_wall_shield_fleur_facing_se castle_wall_sun_dial_facing_se
]])
local floor_beds = split([[
  castle_bed_four_poster_facing_ne castle_bed_four_poster_facing_nw castle_bed_four_poster_facing_se
  castle_bed_four_poster_facing_sw
]])
local floor_seating = split([[
  castle_chair_carved_facing_ne castle_chair_carved_facing_nw castle_chair_carved_facing_se
  castle_chair_carved_facing_sw castle_chair_highback_facing_ne castle_chair_highback_facing_nw
  castle_chair_highback_facing_se castle_chair_highback_facing_sw
]])
local floor_storage = split([[
  castle_armoire_facing_ne castle_armoire_facing_nw castle_armoire_facing_se
  castle_armoire_facing_sw castle_bookcase_carved_facing_ne castle_bookcase_carved_facing_nw
  castle_bookcase_carved_facing_se castle_bookcase_carved_facing_sw castle_chest_of_drawers_facing_ne
  castle_chest_of_drawers_facing_nw castle_chest_of_drawers_facing_se castle_chest_of_drawers_facing_sw
  castle_display_cabinet_facing_ne castle_display_cabinet_facing_nw castle_display_cabinet_facing_se
  castle_display_cabinet_facing_sw castle_gothic_wardrobe_facing_ne castle_gothic_wardrobe_facing_nw
  castle_gothic_wardrobe_facing_se castle_gothic_wardrobe_facing_sw castle_linen_cupboard_facing_ne
  castle_linen_cupboard_facing_nw castle_linen_cupboard_facing_se castle_linen_cupboard_facing_sw
  castle_sideboard_facing_ne castle_sideboard_facing_nw castle_sideboard_facing_se
  castle_sideboard_facing_sw castle_wardrobe_facing_ne castle_wardrobe_facing_nw
  castle_wardrobe_facing_se castle_wardrobe_facing_sw
]])
local floor_statues = split([[
  castle_statue_bust_facing_ne castle_statue_bust_facing_nw castle_statue_bust_facing_se
  castle_statue_bust_facing_sw castle_statue_king_facing_ne castle_statue_king_facing_nw
  castle_statue_king_facing_se castle_statue_king_facing_sw castle_statue_knight_facing_ne
  castle_statue_knight_facing_nw castle_statue_knight_facing_se castle_statue_knight_facing_sw
  castle_statue_lion_facing_ne castle_statue_lion_facing_nw castle_statue_lion_facing_se
  castle_statue_lion_facing_sw castle_statue_queen_facing_ne castle_statue_queen_facing_nw
  castle_statue_queen_facing_se castle_statue_queen_facing_sw castle_statue_saint_facing_ne
  castle_statue_saint_facing_nw castle_statue_saint_facing_se castle_statue_saint_facing_sw
]])
local floor_light = split([[
  castle_floor_braziers_ornate_ne_sw castle_floor_braziers_ornate_nw_se castle_floor_candelabra_five_ne_sw
  castle_floor_candelabra_five_nw_se castle_floor_candelabra_three_ne_sw castle_floor_candelabra_three_nw_se
]])
local floor_vessels = split([[
  castle_floor_amphora_ne_sw castle_floor_amphora_nw_se castle_floor_basin
  castle_floor_ewer_ne castle_floor_ewer_nw castle_floor_ewer_se
  castle_floor_ewer_sw castle_floor_jar castle_floor_urn
  castle_floor_vase
]])
local rugs = split([[
  castle_rug_checker_medallion_hall_ne_sw castle_rug_checker_medallion_hall_nw_se
  castle_rug_checker_medallion_runner_ne_sw castle_rug_checker_medallion_runner_nw_se
  castle_rug_fleur_de_lis_hall_ne_sw castle_rug_fleur_de_lis_hall_nw_se
  castle_rug_fleur_de_lis_runner_ne_sw castle_rug_fleur_de_lis_runner_nw_se
  castle_rug_geometric_hall_ne_sw castle_rug_geometric_hall_nw_se
  castle_rug_geometric_runner_ne_sw castle_rug_geometric_runner_nw_se
  castle_rug_heraldic_hall_ne_sw castle_rug_heraldic_hall_nw_se
  castle_rug_heraldic_runner_ne_sw castle_rug_heraldic_runner_nw_se
  castle_rug_medallion_hall_ne_sw castle_rug_medallion_hall_nw_se
  castle_rug_medallion_runner_ne_sw castle_rug_medallion_runner_nw_se
  castle_rug_round_rosette castle_rug_round_royal castle_rug_round_sun
  castle_rug_vine_hall_ne_sw castle_rug_vine_hall_nw_se
  castle_rug_vine_runner_ne_sw castle_rug_vine_runner_nw_se
]])
local surface_castle = split('castle_table_roast_nw_se castle_table_roast_ne_sw castle_table_silver_plate castle_table_goblet castle_table_crown')
local surface_dining = split('castle_table_bread_nw_se castle_table_bread_ne_sw castle_table_cheese_nw_se castle_table_cheese_ne_sw castle_table_fruit_basket')
local surface_kitchen = split('castle_table_fruit castle_table_pastry castle_table_spice_jar castle_table_spice_set_nw_se castle_table_spice_set_ne_sw')
local surface_bedroom = split('castle_table_perfume castle_table_flower_vase_roses castle_table_flower_vase_lilies castle_table_flower_vase_herbs castle_table_sealed_letter_nw_se')
local surface_barracks = split('castle_table_pitcher_ne castle_table_pitcher_nw castle_table_pitcher_se castle_table_pitcher_sw castle_table_chess_set_nw_se')
local surface_prison = split('castle_table_empty_plate castle_table_jar castle_table_amphora_nw_se castle_table_amphora_ne_sw castle_table_basin')
local surface_chapel = split('castle_table_urn castle_table_vase castle_table_ewer_nw castle_table_ewer_ne castle_table_ewer_se')
local surface_library = split('castle_table_book_illuminated_ne_sw castle_table_book_illuminated_nw_se castle_table_sealed_letter_ne_sw castle_table_chess_set_ne_sw castle_table_silver_cutlery_nw_se')
local surface_armory = split('castle_table_silver_cutlery_ne_sw castle_table_ornate_cutlery_nw_se castle_table_ornate_cutlery_ne_sw castle_table_jewel_box_nw_se castle_table_jewel_box_ne_sw')
local surface_forge = split('castle_table_ewer_sw castle_table_candelabra_nw_se castle_table_candelabra_ne_sw castle_table_fish_nw_se castle_table_fish_ne_sw')

local castle_wall_ne_all = join({
  'fireplace_stone_nw_se', 'banner_heraldic_nw_se', 'banner_light_nw_se', 'tapestry_lion_nw_se',
  'sconce_triple_candle_nw_se', 'lantern_wall_nw_se', 'shield_heraldic_nw_se', 'swords_crossed_nw_se',
  'torch_wall_sw', 'skull_trophy_nw_se', 'chain_hanging'
}, keep(wall_sw, 'painting_'), keep(wall_sw, 'tapestry_'), keep(wall_sw, 'curtain_'),
   keep(wall_sw, 'mirror_'), keep(wall_sw, 'sun_dial'), keep(wall_sw, 'crossed_halberds'),
   keep(wall_sw, 'sconce_'), keep(wall_sw, 'torch_'))
local castle_wall_nw_all = join({
  'fireplace_stone_ne_sw', 'banner_heraldic_ne_sw', 'banner_light_ne_sw', 'tapestry_lion_ne_sw',
  'sconce_triple_candle_ne_sw', 'lantern_wall_ne_sw', 'shield_heraldic_ne_sw', 'swords_crossed_ne_sw',
  'torch_wall_se', 'skull_trophy_ne_sw', 'chain_hanging_ne_sw'
}, keep(wall_se, 'painting_'), keep(wall_se, 'tapestry_'), keep(wall_se, 'curtain_'),
   keep(wall_se, 'mirror_'), keep(wall_se, 'sun_dial'), keep(wall_se, 'crossed_halberds'),
   keep(wall_se, 'sconce_'), keep(wall_se, 'torch_'))
kRole.forest = {
  open = true,
  floor = 'ground_grass_01',
  floors = { 'ground_grass_01', 'ground_grass_02', 'ground_grass_03', 'ground_grass_04',
             'ground_grass_05', 'ground_grass_06', 'ground_grass_07', 'ground_grass_08',
             'ground_forest_leaf_litter_01', 'ground_forest_leaf_litter_02',
             'ground_forest_leaf_litter_03', 'ground_forest_roots_01', 'ground_forest_roots_02',
             'ground_dirt_01', 'ground_dirt_02', 'ground_dirt_03', 'ground_dirt_04',
             'ground_wildflowers_01', 'ground_wildflowers_02', 'ground_wildflowers_03' },
  props = { 'tree_oak_01', 'tree_oak_01', 'tree_oak_01', 'tree_oak_01', 'tree_oak_01',
            'tree_oak_01', 'tree_oak_01', 'tree_oak_01', 'tree_oak_01', 'tree_oak_01',
            'tree_pine_01', 'tree_pine_01', 'tree_pine_01', 'tree_pine_01',
            'tree_pine_01', 'tree_pine_01', 'tree_pine_01', 'tree_pine_01',
            'tree_dead_01', 'tree_dead_01', 'tree_dead_02', 'tree_dead_02', 'tree_dead_03', 'tree_dead_03',
            'tree_stump_01', 'tree_stump_02', 'tree_stump_03',
            'bush_01', 'bush_01', 'bush_02', 'bush_02', 'bush_03', 'bush_03', 'bush_04', 'bush_04',
            'bush_05', 'bush_05',
            'rock_boulder_01', 'rock_boulder_02', 'rock_boulder_03', 'rock_boulder_04',
            'rock_rubble_01', 'rock_rubble_02', 'rock_rubble_03', 'rock_rubble_04',
            'fallen_log_01_nw_se', 'fallen_log_02_nw_se', 'fallen_log_03_nw_se',
            'fallen_log_01_ne_sw', 'fallen_log_02_ne_sw', 'fallen_log_03_ne_sw' },
  extras = 17, extra_span = 4,
  wall_ne = { 'torch_wall_sw', 'lantern_wall_nw_se', 'banner_torn_nw_se', 'banner_heraldic_nw_se' },
  wall_nw = { 'torch_wall_se', 'lantern_wall_ne_sw', 'banner_torn_ne_sw', 'banner_heraldic_ne_sw' },
  feature = { prop = 'village_signpost_nw_se' },
}
kRole.forest_deep = {
  open = true,
  floor = 'ground_forest_leaf_litter_01',
  floors = { 'ground_forest_leaf_litter_01', 'ground_forest_leaf_litter_02',
             'ground_forest_leaf_litter_03', 'ground_forest_leaf_litter_04',
             'ground_forest_roots_01', 'ground_forest_roots_02', 'ground_forest_roots_03',
             'ground_forest_roots_04', 'ground_grass_03', 'ground_grass_05', 'ground_dirt_02' },
  props = { 'tree_oak_01', 'tree_oak_01', 'tree_oak_01', 'tree_oak_01', 'tree_oak_01', 'tree_oak_01',
            'tree_pine_01', 'tree_pine_01', 'tree_pine_01', 'tree_pine_01',
            'tree_pine_01', 'tree_pine_01', 'tree_pine_01', 'tree_pine_01',
            'tree_dead_01', 'tree_dead_01', 'tree_dead_01', 'tree_dead_02', 'tree_dead_02',
            'tree_dead_02', 'tree_dead_03', 'tree_dead_03', 'tree_dead_03',
            'tree_stump_01', 'tree_stump_02',
            'bush_01', 'bush_01', 'bush_02', 'bush_02', 'bush_04', 'bush_04',
            'rock_boulder_02', 'rock_boulder_05', 'rock_boulder_07', 'rock_rubble_01', 'rock_rubble_03',
            'bush_03', 'bush_03', 'skull', 'skull', 'bones_pile', 'bones_pile',
            'coffin_closed_ne_sw', 'rubble_pile',
            'fallen_log_01_nw_se', 'fallen_log_02_nw_se', 'fallen_log_03_nw_se',
            'fallen_log_01_ne_sw', 'fallen_log_02_ne_sw', 'fallen_log_03_ne_sw' },
  extras = 10, extra_span = 3, wall_ne = {}, wall_nw = {},
  feature = { prop = 'tree_dead_02' },
}
kRole.garden = {
  open = true,
  floor = 'ground_farmland_plowed_ne_sw_01',
  floors = { 'ground_farmland_plowed_ne_sw_01', 'ground_farmland_plowed_ne_sw_02',
             'ground_farmland_plowed_nw_se_01', 'ground_farmland_plowed_nw_se_02',
             'ground_farmland_crops_ne_sw_01', 'ground_farmland_crops_ne_sw_02',
             'ground_farmland_crops_nw_se_01', 'ground_farmland_crops_nw_se_02',
             'ground_dirt_01', 'ground_grass_04', 'ground_wildflowers_01' },
  props = { 'tree_oak_01', 'tree_pine_01', 'bush_01', 'bush_02', 'bush_03', 'bush_04', 'bush_05',
            'village_hay_bale_ne_sw', 'village_hay_bale_nw_se', 'rock_boulder_02', 'rock_boulder_06',
            'rock_rubble_02' },
  extras = 6, extra_span = 3, wall_ne = {}, wall_nw = {},
  feature = { prop = 'well_stone_roof_ne_sw' },
}
kRole.castle = {
  floor = 'floor_slabs_03',
  floors = { 'floor_slabs_03', 'floor_mosaic', 'floor_inlay', 'floor_checker' },
  props = join({ 'column_fluted', 'column_round', 'column_fluted', 'brazier_round', 'brazier_tripod',
                 'throne_gothic_sw', 'chair_upholstered_sw', 'chair_wood_se', 'table_wood_long_nw_se',
                 'table_wood_large_nw_se', 'table_wood_small_nw_se', 'chest_closed_ne_sw',
                 'chest_open_ne_sw', 'armor_stand_se', 'armor_stand_sw', 'urn_ornate', 'cabinet_ne_sw',
                 'bookcase_filled_nw_se', 'shelf_stocked_nw_se', 'candlestick_hand', 'tankard_wood',
                 'goblet_ornate', 'plate_roast_chicken_ne_sw', 'crate_stack', 'barrel_single' },
               floor_beds, floor_seating, floor_storage, floor_statues, floor_light, floor_vessels),
  rugs = join({ 'rug_bordered_nw_se_10', 'rug_striped_nw_se_10', 'rug_checker_ne_sw_10' }, rugs),
  wall_ne = join({ 'fireplace_stone_nw_se', 'banner_heraldic_nw_se', 'banner_light_nw_se',
                   'tapestry_lion_nw_se', 'sconce_triple_candle_nw_se', 'lantern_wall_nw_se',
                   'shield_heraldic_nw_se', 'swords_crossed_nw_se', 'torch_wall_sw',
                   'skull_trophy_nw_se', 'chain_hanging' }, wall_sw),
  wall_nw = join({ 'fireplace_stone_ne_sw', 'banner_heraldic_ne_sw', 'banner_light_ne_sw',
                   'tapestry_lion_ne_sw', 'sconce_triple_candle_ne_sw', 'lantern_wall_ne_sw',
                   'shield_heraldic_ne_sw', 'swords_crossed_ne_sw', 'torch_wall_se',
                   'skull_trophy_ne_sw', 'chain_hanging_ne_sw' }, wall_se),
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },
  sets = { floor_seating, floor_storage, floor_statues, floor_light },
  extras = 10, extra_span = 3,
  feature = { prop = 'table_wood_long_nw_se', lift = kSurfaceLift,
              surface = join({ 'plate_roast_chicken_ne_sw', 'tankard_wood' }, surface_castle) },
}
kRole.castle_feast = {
  floor = 'floor_checker',
  floors = { 'floor_checker', 'floor_inlay', 'floor_mosaic' },
  props = join({ 'table_wood_long_nw_se', 'table_wood_large_nw_se', 'table_wood_small_nw_se',
                 'barrel_stack', 'crate_stack' }, floor_seating,
               keep(floor_storage, 'sideboard'), keep(floor_storage, 'display_cabinet'),
               floor_light, floor_vessels),
  rugs = join({ 'castle_rug_fleur_de_lis_runner_ne_sw', 'castle_rug_heraldic_runner_ne_sw',
                'castle_rug_heraldic_hall_nw_se', 'castle_rug_fleur_de_lis_hall_nw_se' },
              keep(rugs, '_runner_'), keep(rugs, '_hall_')),
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },
  extras = 6, extra_span = 2,
  feature = { prop = 'table_wood_long_nw_se', lift = kSurfaceLift,
              surface = join({ 'castle_table_roast_nw_se', 'castle_table_goblet',
                               'castle_table_bread_nw_se' }, surface_dining) },
}
kRole.castle_guard = {
  floor = 'floor_slabs_02',
  floors = { 'floor_slabs_02', 'floor_slabs_01', 'floor_rough_01', 'floor_rough_02' },
  props = join({ 'bed_wood_ne_sw', 'bed_wood_nw_se', 'bench_wood_nw_se', 'armor_stand_se',
                 'armor_stand_sw', 'training_dummy_se', 'training_dummy_sw', 'polearm_rack_nw_se',
                 'shield_rack_nw_se', 'spear_rack_nw_se', 'target_archery_sw', 'crate_stack',
                 'barrel_stack', 'chest_closed_ne_sw', 'boxes_stack' }, floor_statues, floor_light,
               keep(floor_storage, 'chest_of_drawers'), keep(floor_storage, 'display_cabinet')),
  rugs = join({ 'castle_rug_geometric_runner_nw_se', 'castle_rug_heraldic_runner_nw_se',
                'rug_striped_ne_sw_10' }, keep(rugs, 'geometric_')),
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },
  extras = 5, extra_span = 2,
  feature = { prop = 'table_wood_large_nw_se', lift = kSurfaceLift,
              surface = join({ 'map_unrolled_nw_se', 'coins_pile', 'dice_pair' }, surface_barracks) },
}
kRole.castle_chapel = {
  floor = 'floor_mosaic',
  floors = { 'floor_mosaic', 'floor_inlay', 'floor_checker' },
  props = join({ 'column_round', 'column_fluted', 'brazier_round', 'kneeler_chapel_sw',
                 'kneeler_chapel_se', 'lectern_open_book_sw', 'bookcase_filled_nw_se',
                 'urn_ornate', 'candlestick_hand', 'goblet_ornate' },
               floor_statues, floor_light, floor_vessels),
  rugs = join({ 'castle_rug_fleur_de_lis_runner_ne_sw', 'castle_rug_checker_medallion_hall_nw_se',
                'castle_rug_medallion_hall_nw_se' }, keep(rugs, '_runner_'), keep(rugs, '_hall_')),
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },
  extras = 4, extra_span = 2,
  feature = { prop = 'altar_candles_nw_se', lift = kAltarLift,
              surface = join({ 'book_open_ne_sw', 'goblet_ornate', 'castle_table_urn' }, surface_chapel) },
}
kRole.castle_chamber = {
  floor = 'floor_wood',
  floors = { 'floor_wood', 'floor_inlay' },
  props = join({ 'table_wood_small_nw_se', 'candlestick_hand', 'book_open_ne_sw' }, floor_beds,
               keep(floor_storage, 'wardrobe'), keep(floor_storage, 'gothic_wardrobe'),
               keep(floor_storage, 'armoire'), keep(floor_storage, 'chest_of_drawers'),
               keep(floor_storage, 'linen_cupboard'), floor_seating, floor_light, floor_vessels),
  rugs = join({ 'castle_rug_round_royal', 'castle_rug_round_rosette',
                'castle_rug_vine_runner_ne_sw', 'castle_rug_medallion_hall_nw_se' },
              keep(rugs, 'round'), keep(rugs, '_runner_'), keep(rugs, '_hall_')),
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },
  extras = 4, extra_span = 2,
  feature = { prop = 'castle_bed_four_poster_facing_sw', lift = kSurfaceLift,
              surface = { 'candlestick_hand', 'castle_table_perfume' } },
}
kRole.castle_treasury = {
  floor = 'floor_inlay',
  floors = { 'floor_inlay', 'floor_mosaic', 'floor_slabs_03' },
  props = join({ 'chest_closed_ne_sw', 'chest_open_ne_sw', 'armor_stand_se', 'armor_stand_sw',
                 'brazier_round', 'brazier_tripod', 'table_wood_long_nw_se',
                 'table_wood_large_nw_se' }, keep(floor_storage, 'display_cabinet'),
               keep(floor_storage, 'chest_of_drawers'), keep(floor_storage, 'sideboard'),
               floor_statues, floor_light, floor_vessels),
  rugs = join({ 'castle_rug_geometric_hall_nw_se', 'castle_rug_heraldic_hall_nw_se',
                'castle_rug_geometric_runner_nw_se' }, keep(rugs, 'geometric_'),
              keep(rugs, 'heraldic')),
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },
  extras = 5, extra_span = 2,
  feature = { prop = 'table_wood_long_nw_se', lift = kSurfaceLift,
              surface = join({ 'castle_table_crown', 'castle_table_jewel_box_nw_se',
                               'coins_pile', 'ingots_stack' }, surface_castle) },
}
kRole.castle_garden = {
  floor = 'ground_grass_05',
  floors = { 'ground_grass_03', 'ground_grass_04', 'ground_grass_05', 'ground_grass_06',
             'ground_wildflowers_01', 'ground_wildflowers_02', 'ground_wildflowers_03',
             'ground_cobblestone_01', 'ground_cobblestone_02',
             'ground_cobblestone_03', 'ground_cobblestone_04' },
  props = { 'well_stone_open', 'column_round', 'column_fluted', 'bench_wood_nw_se', 'bench_wood_ne_sw',
            'castle_statue_king_facing_se', 'castle_statue_queen_facing_sw', 'castle_statue_lion_facing_se',
            'castle_statue_lion_facing_sw', 'tree_oak_01', 'bush_01', 'bush_02', 'bush_03', 'bush_04',
            'bush_05', 'castle_floor_urn', 'castle_floor_basin' },
  rugs = {},
  wall_ne = join({ 'banner_light_nw_se', 'tapestry_lion_nw_se', 'sconce_triple_candle_nw_se',
                   'lantern_wall_nw_se', 'torch_wall_sw' },
                 keep(wall_sw, 'painting_'), keep(wall_sw, 'tapestry_'), keep(wall_sw, 'sconce_'),
                 keep(wall_sw, 'lantern_'), keep(wall_sw, 'torch_')),
  wall_nw = join({ 'banner_light_ne_sw', 'tapestry_lion_ne_sw', 'sconce_triple_candle_ne_sw',
                   'lantern_wall_ne_sw', 'torch_wall_se' },
                 keep(wall_se, 'painting_'), keep(wall_se, 'tapestry_'), keep(wall_se, 'sconce_'),
                 keep(wall_se, 'lantern_'), keep(wall_se, 'torch_')),
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },
  feature = { prop = 'well_stone_open' },
}
kRole.abbey_garden = {
  floor = 'ground_grass_04',
  floors = { 'ground_grass_03', 'ground_grass_04', 'ground_grass_05', 'ground_dirt_01', 'ground_dirt_02',
             'ground_wildflowers_01', 'ground_wildflowers_02', 'ground_wildflowers_03',
             'ground_farmland_crops_ne_sw_01', 'ground_farmland_crops_ne_sw_02',
             'ground_farmland_crops_nw_se_01', 'ground_farmland_crops_nw_se_02',
             'ground_farmland_plowed_ne_sw_01', 'ground_farmland_plowed_ne_sw_02',
             'ground_farmland_plowed_nw_se_01', 'ground_farmland_plowed_nw_se_02' },
  props = { 'well_stone_roof_ne_sw', 'tree_oak_01', 'bush_02', 'bush_04', 'bush_05',
            'bench_wood_nw_se', 'bench_wood_ne_sw', 'column_round', 'column_fluted',
            'castle_statue_saint_facing_se', 'castle_statue_saint_facing_sw',
            'castle_statue_saint_facing_ne', 'castle_statue_saint_facing_nw',
            'handcart_ne_sw', 'trough_wood_ne_sw', 'pot_stone', 'basket_fruit', 'sack_small',
            'castle_floor_amphora_ne_sw', 'castle_floor_amphora_nw_se' },
  rugs = {},
  wall_ne = join({ 'tapestry_lion_nw_se', 'sconce_triple_candle_nw_se', 'lantern_wall_nw_se', 'torch_wall_sw' },
                 keep(wall_sw, 'tapestry_cross'), keep(wall_sw, 'sconce_'), keep(wall_sw, 'lantern_')),
  wall_nw = join({ 'tapestry_lion_ne_sw', 'sconce_triple_candle_ne_sw', 'lantern_wall_ne_sw', 'torch_wall_se' },
                 keep(wall_se, 'tapestry_cross'), keep(wall_se, 'sconce_'), keep(wall_se, 'lantern_')),
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },
  feature = { prop = 'well_stone_roof_ne_sw' },
}
kRole.corridor = {
  floor = 'floor_slabs_02',
  floors = { 'floor_slabs_02', 'floor_slabs_01', 'floor_cracked_01', 'floor_rough_02' },
  props = join({ 'column_fluted', 'column_round', 'column_fluted', 'brazier_tripod', 'brazier_round',
                 'bench_wood_nw_se', 'barrel_single', 'crate_single', 'rubble_pile', 'urn_ornate',
                 'skull', 'skull', 'bones_pile', 'bones_pile', 'coffin_closed_ne_sw',
                 'chest_closed_ne_sw' },
               floor_statues, floor_light, floor_vessels),
  rugs = join({ 'rug_striped_nw_se_10', 'rug_striped_ne_sw_10', 'rug_straw_nw_se' },
              keep(rugs, '_runner_'), keep(rugs, 'round')),
  wall_ne = join({ 'torch_wall_sw', 'lantern_wall_nw_se', 'banner_torn_nw_se', 'sconce_triple_candle_nw_se',
                   'chain_hanging', 'skull_trophy_nw_se', 'cage_hanging' },
                 keep(wall_sw, 'torch_'), keep(wall_sw, 'sconce_'), keep(wall_sw, 'tapestry_')),
  wall_nw = join({ 'torch_wall_se', 'lantern_wall_ne_sw', 'banner_torn_ne_sw', 'sconce_triple_candle_ne_sw',
                   'chain_hanging_ne_sw', 'skull_trophy_ne_sw', 'cage_hanging_ne_sw' },
                 keep(wall_se, 'torch_'), keep(wall_se, 'sconce_'), keep(wall_se, 'tapestry_')),
  sets = { floor_light },
  extras = 5, extra_span = 2,
  feature = { prop = 'brazier_tripod' },
}
kRole.dining = {
  floor = 'floor_checker',
  props = join({ 'bench_wood_nw_se', 'stool_wood', 'chair_wood_se', 'chair_upholstered_sw',
                 'table_wood_small_nw_se', 'table_wood_large_nw_se', 'cabinet_ne_sw',
                 'shelf_stocked_nw_se', 'barrel_single', 'crate_single', 'column_round', 'column_fluted',
                 'brazier_round', 'candlestick_hand', 'goblet_ornate', 'plate_bread_nw_se' },
               floor_seating, keep(floor_storage, 'sideboard'), keep(floor_storage, 'display_cabinet'),
               floor_light),
  rugs = join({ 'rug_bordered_nw_se_10', 'rug_checker_ne_sw_10' },
              keep(rugs, 'medallion'), keep(rugs, 'heraldic')),
  wall_ne = join({ 'fireplace_stone_nw_se', 'tapestry_lion_nw_se', 'banner_light_nw_se',
                   'sconce_triple_candle_nw_se', 'lantern_wall_nw_se', 'banner_torn_nw_se' },
                 keep(wall_sw, 'painting_'), keep(wall_sw, 'tapestry_'), keep(wall_sw, 'curtain_'),
                 keep(wall_sw, 'torch_'), keep(wall_sw, 'sconce_')),
  wall_nw = join({ 'fireplace_stone_ne_sw', 'tapestry_lion_ne_sw', 'banner_light_ne_sw',
                   'sconce_triple_candle_ne_sw', 'lantern_wall_ne_sw', 'banner_torn_ne_sw' },
                 keep(wall_se, 'painting_'), keep(wall_se, 'tapestry_'), keep(wall_se, 'curtain_'),
                 keep(wall_se, 'torch_'), keep(wall_se, 'sconce_')),
  extras = 5, extra_span = 2,
  feature = { prop = 'table_wood_long_nw_se', lift = kSurfaceLift,
              surface = join({ 'goblet_ornate', 'tankard_wood' }, surface_dining) },
}
kRole.kitchen = {
  floor = 'floor_brick_02',
  props = join({ 'pot_stone', 'barrel_stack', 'barrel_single', 'crate_single', 'crate_stack',
                 'trough_wood_ne_sw', 'grindstone_ne_sw', 'handcart_ne_sw', 'shelf_empty_nw_se',
                 'spinning_wheel_ne_sw', 'shelf_stocked_nw_se', 'boxes_stack', 'column_round',
                 'basket_fruit', 'sack_small', 'mortar_pestle_ne_sw' },
               keep(floor_storage, 'linen_cupboard'), keep(floor_storage, 'sideboard'),
               floor_vessels, floor_light),
  rugs = join({ 'rug_straw_nw_se', 'rug_checker_ne_sw_10' }, keep(rugs, 'checker_')),
  wall_ne = join({ 'fireplace_stone_nw_se', 'torch_wall_sw', 'lantern_wall_nw_se',
                   'sconce_triple_candle_nw_se', 'banner_torn_nw_se' },
                 keep(wall_sw, 'torch_'), keep(wall_sw, 'sconce_')),
  wall_nw = join({ 'fireplace_stone_ne_sw', 'torch_wall_se', 'lantern_wall_ne_sw',
                   'sconce_triple_candle_ne_sw', 'banner_torn_ne_sw' },
                 keep(wall_se, 'torch_'), keep(wall_se, 'sconce_')),
  extras = 4, extra_span = 2,
  feature = { prop = 'workbench_nw_se', lift = kSurfaceLift,
              surface = join({ 'mortar_pestle_ne_sw', 'sack_small' }, surface_kitchen) },
}
kRole.bedroom = {
  floor = 'floor_wood',
  props = join({ 'bed_wood_ne_sw', 'bed_wood_nw_se', 'bed_wood_ne_sw', 'chest_closed_ne_sw',
                 'chest_open_ne_sw', 'cabinet_ne_sw', 'chair_wood_se', 'table_wood_small_nw_se',
                 'shelf_stocked_nw_se', 'column_round', 'basket_fruit', 'candlestick_hand' },
               floor_beds, keep(floor_storage, 'wardrobe'), keep(floor_storage, 'armoire'),
               keep(floor_storage, 'chest_of_drawers'), floor_seating, floor_light,
               keep(floor_vessels, 'vase')),
  rugs = join({ 'rug_bordered_nw_se_10', 'rug_checker_ne_sw_10' },
              keep(rugs, 'round'), keep(rugs, 'vine_runner')),
  wall_ne = join({ 'lantern_wall_nw_se', 'sconce_triple_candle_nw_se', 'tapestry_lion_nw_se',
                   'banner_light_nw_se', 'banner_torn_nw_se' },
                 keep(wall_sw, 'curtain_'), keep(wall_sw, 'mirror_'), keep(wall_sw, 'tapestry_'),
                 keep(wall_sw, 'sconce_')),
  wall_nw = join({ 'lantern_wall_ne_sw', 'sconce_triple_candle_ne_sw', 'tapestry_lion_ne_sw',
                   'banner_light_ne_sw', 'banner_torn_ne_sw' },
                 keep(wall_se, 'curtain_'), keep(wall_se, 'mirror_'), keep(wall_se, 'tapestry_'),
                 keep(wall_se, 'sconce_')),
  extras = 4, extra_span = 2,
  feature = { prop = 'table_wood_small_nw_se', lift = kSurfaceLift,
              surface = join({ 'candlestick_hand', 'book_open_ne_sw' }, surface_bedroom) },
}
kRole.barracks = {
  floor = 'floor_rough_01',
  props = join({ 'bed_wood_ne_sw', 'bed_wood_nw_se', 'bench_wood_nw_se', 'armor_stand_se', 'armor_stand_sw',
                 'training_dummy_se', 'training_dummy_sw', 'polearm_rack_nw_se', 'shield_rack_nw_se',
                 'spear_rack_nw_se', 'target_archery_sw', 'crate_stack', 'barrel_stack',
                 'chest_closed_ne_sw', 'column_fluted', 'boxes_stack' },
               floor_statues, floor_light, keep(floor_storage, 'chest_of_drawers'),
               keep(floor_storage, 'display_cabinet')),
  rugs = join({ 'rug_straw_nw_se', 'rug_striped_ne_sw_10' }, keep(rugs, 'geometric_')),
  wall_ne = join({ 'banner_heraldic_nw_se', 'shield_heraldic_nw_se', 'swords_crossed_nw_se',
                   'torch_wall_sw', 'lantern_wall_nw_se', 'banner_torn_nw_se', 'skull_trophy_nw_se' },
                 keep(wall_sw, 'shield_'), keep(wall_sw, 'crossed_halberds'), keep(wall_sw, 'torch_')),
  wall_nw = join({ 'banner_heraldic_ne_sw', 'shield_heraldic_ne_sw', 'swords_crossed_ne_sw',
                   'torch_wall_se', 'lantern_wall_ne_sw', 'banner_torn_ne_sw', 'skull_trophy_ne_sw' },
                 keep(wall_se, 'shield_'), keep(wall_se, 'crossed_halberds'), keep(wall_se, 'torch_')),
  extras = 5, extra_span = 2,
  feature = { prop = 'table_wood_large_nw_se', lift = kSurfaceLift,
              surface = join({ 'map_unrolled_nw_se', 'coins_pile' }, surface_barracks) },
}
kRole.prison = {
  floor = 'floor_brick_03',
  props = join({ 'cage_prison_round', 'iron_maiden', 'pillory_nw_se', 'torture_rack_nw_se',
                 'coffin_closed_ne_sw', 'pot_stone', 'barrel_single', 'crate_single', 'rubble_pile',
                 'chest_closed_ne_sw', 'skull', 'bones_pile', 'column_round', 'brazier_tripod' },
               floor_light, keep(floor_vessels, 'basin'), keep(floor_storage, 'chest_of_drawers')),
  rugs = { 'rug_straw_nw_se', 'rug_straw_ne_sw' },
  wall_ne = join({ 'manacle_rack_nw_se', 'shackle_rack_nw_se', 'chain_hanging', 'cage_hanging',
                   'skull_trophy_nw_se', 'torch_wall_sw', 'banner_torn_nw_se' },
                 keep(wall_sw, 'torch_iron'), keep(wall_sw, 'sconce_iron')),
  wall_nw = join({ 'manacle_rack_ne_sw', 'shackle_rack_ne_sw', 'chain_hanging_ne_sw', 'cage_hanging_ne_sw',
                   'skull_trophy_ne_sw', 'torch_wall_se', 'banner_torn_ne_sw' },
                 keep(wall_se, 'torch_iron'), keep(wall_se, 'sconce_iron')),
  extras = 4, extra_span = 2,
  feature = { prop = 'table_wood_small_nw_se', lift = kSurfaceLift,
              surface = join({ 'keys_ring', 'skull' }, surface_prison) },
}
kRole.chapel = {
  floor = 'floor_mosaic',
  props = join({ 'column_round', 'column_fluted', 'brazier_round', 'kneeler_chapel_sw', 'kneeler_chapel_se',
                 'lectern_open_book_sw', 'sarcophagus_effigy_ne_sw', 'coffin_closed_ne_sw', 'skull',
                 'bones_pile', 'urn_ornate', 'bookcase_filled_nw_se' },
               floor_statues, floor_light, keep(floor_storage, 'display_cabinet'), floor_vessels),
  rugs = join({ 'rug_checker_ne_sw_10', 'rug_striped_nw_se_10' },
              keep(rugs, 'round'), keep(rugs, 'medallion_hall')),
  wall_ne = join({ 'tapestry_lion_nw_se', 'banner_light_nw_se', 'sconce_triple_candle_nw_se',
                   'lantern_wall_nw_se', 'banner_torn_nw_se', 'skull_trophy_nw_se' },
                 keep(wall_sw, 'painting_'), keep(wall_sw, 'tapestry_'), keep(wall_sw, 'curtain_'),
                 keep(wall_sw, 'sconce_'), keep(wall_sw, 'sun_dial')),
  wall_nw = join({ 'tapestry_lion_ne_sw', 'banner_light_ne_sw', 'sconce_triple_candle_ne_sw',
                   'lantern_wall_ne_sw', 'banner_torn_ne_sw', 'skull_trophy_ne_sw' },
                 keep(wall_se, 'painting_'), keep(wall_se, 'tapestry_'), keep(wall_se, 'curtain_'),
                 keep(wall_se, 'sconce_'), keep(wall_se, 'sun_dial')),
  extras = 4, extra_span = 2,
  feature = { prop = 'altar_candles_nw_se', lift = kAltarLift,
              surface = join({ 'book_open_ne_sw', 'goblet_ornate' }, surface_chapel) },
}
kRole.library = {
  floor = 'floor_wood',
  props = join({ 'bookcase_filled_nw_se', 'bookcase_filled_ne_sw', 'shelf_stocked_nw_se', 'cabinet_ne_sw',
                 'chair_upholstered_sw', 'lectern_open_book_se', 'chest_closed_ne_sw', 'column_fluted',
                 'table_wood_large_nw_se', 'bookcase_filled_nw_se', 'scroll_rolled', 'books_stack' },
               keep(floor_storage, 'bookcase_carved'), keep(floor_storage, 'armoire'), floor_seating,
               floor_light),
  rugs = join({ 'rug_bordered_nw_se_10', 'rug_checker_ne_sw_10' }, keep(rugs, '_hall_')),
  wall_ne = join({ 'banner_heraldic_nw_se', 'tapestry_lion_nw_se', 'sconce_triple_candle_nw_se',
                   'lantern_wall_nw_se', 'banner_light_nw_se' },
                 keep(wall_sw, 'painting_'), keep(wall_sw, 'tapestry_'), keep(wall_sw, 'curtain_'),
                 keep(wall_sw, 'sconce_')),
  wall_nw = join({ 'banner_heraldic_ne_sw', 'tapestry_lion_ne_sw', 'sconce_triple_candle_ne_sw',
                   'lantern_wall_ne_sw', 'banner_light_ne_sw' },
                 keep(wall_se, 'painting_'), keep(wall_se, 'tapestry_'), keep(wall_se, 'curtain_'),
                 keep(wall_se, 'sconce_')),
  extras = 5, extra_span = 2,
  feature = { prop = 'table_wood_large_nw_se', lift = kSurfaceLift,
              surface = join({ 'inkwell_quill', 'hourglass_wood', 'books_stack' }, surface_library) },
}
kRole.armory = {
  floor = 'floor_rough_02',
  props = join({ 'armor_stand_se', 'armor_stand_sw', 'training_dummy_se', 'training_dummy_sw',
                 'polearm_rack_nw_se', 'shield_rack_nw_se', 'spear_rack_nw_se', 'target_archery_sw',
                 'bed_wood_ne_sw', 'bench_wood_ne_sw', 'crate_stack', 'barrel_stack',
                 'chest_closed_ne_sw', 'boxes_stack', 'column_round' },
               floor_statues, keep(floor_storage, 'display_cabinet'), floor_light,
               keep(floor_storage, 'chest_of_drawers')),
  rugs = join({ 'rug_striped_ne_sw_10' }, keep(rugs, 'geometric_')),
  wall_ne = join({ 'shield_heraldic_nw_se', 'swords_crossed_nw_se', 'banner_heraldic_nw_se',
                   'torch_wall_sw', 'sconce_triple_candle_nw_se', 'lantern_wall_nw_se', 'skull_trophy_nw_se' },
                 keep(wall_sw, 'shield_'), keep(wall_sw, 'crossed_halberds'), keep(wall_sw, 'torch_')),
  wall_nw = join({ 'shield_heraldic_ne_sw', 'swords_crossed_ne_sw', 'banner_heraldic_ne_sw',
                   'torch_wall_se', 'sconce_triple_candle_ne_sw', 'lantern_wall_ne_sw', 'skull_trophy_ne_sw' },
                 keep(wall_se, 'shield_'), keep(wall_se, 'crossed_halberds'), keep(wall_se, 'torch_')),
  extras = 5, extra_span = 2,
  feature = { prop = 'table_wood_large_nw_se', lift = kSurfaceLift,
              surface = join({ 'dice_pair', 'coins_pile' }, surface_armory) },
}
kRole.forge = {
  floor = 'floor_brick_01',
  props = join({ 'forge_stone_sw', 'anvil_ne_sw', 'bellows_ne_sw', 'grindstone_ne_sw', 'handcart_ne_sw',
                 'trough_wood_ne_sw', 'spinning_wheel_ne_sw', 'barrel_single', 'barrel_stack', 'crate_single',
                 'crate_stack', 'boxes_stack', 'pot_stone', 'chest_closed_ne_sw', 'column_fluted', 'ingots_stack' },
               keep(floor_vessels, 'amphora'), keep(floor_vessels, 'basin'), floor_light),
  rugs = { 'rug_striped_ne_sw_10' },
  wall_ne = join({ 'swords_crossed_nw_se', 'sconce_triple_candle_nw_se', 'lantern_wall_nw_se',
                   'torch_wall_sw', 'fireplace_stone_nw_se', 'skull_trophy_nw_se' },
                 keep(wall_sw, 'torch_iron'), keep(wall_sw, 'sconce_iron')),
  wall_nw = join({ 'swords_crossed_ne_sw', 'sconce_triple_candle_ne_sw', 'lantern_wall_ne_sw',
                   'torch_wall_se', 'fireplace_stone_ne_sw', 'skull_trophy_ne_sw' },
                 keep(wall_se, 'torch_iron'), keep(wall_se, 'sconce_iron')),
  extras = 4, extra_span = 2,
  feature = { prop = 'workbench_nw_se', lift = kSurfaceLift,
              surface = join({ 'ingots_stack', 'balance_scale_nw_se', 'mortar_pestle_ne_sw' }, surface_forge) },
}
kRole.catacombs = {
  floor = 'floor_cracked_01',
  floors = { 'floor_cracked_01', 'floor_rough_02', 'floor_slabs_01', 'floor_rough_01' },
  props = join({ 'skull', 'skull', 'bones_pile', 'bones_pile', 'coffin_closed_ne_sw',
                 'sarcophagus_effigy_ne_sw', 'urn_ornate', 'cage_prison_round', 'iron_maiden',
                 'pillory_nw_se', 'torture_rack_nw_se', 'rubble_pile', 'column_round', 'column_fluted',
                 'brazier_tripod', 'chest_open_ne_sw', 'skull' }, floor_light),
  rugs = { 'rug_straw_nw_se', 'rug_straw_ne_sw' },
  wall_ne = join({ 'skull_trophy_nw_se', 'chain_hanging', 'cage_hanging', 'torch_wall_sw',
                   'manacle_rack_nw_se', 'shackle_rack_nw_se', 'banner_torn_nw_se' },
                 keep(wall_sw, 'torch_wood_unlit'), keep(wall_sw, 'torch_iron_unlit')),
  wall_nw = join({ 'skull_trophy_ne_sw', 'chain_hanging_ne_sw', 'cage_hanging_ne_sw', 'torch_wall_se',
                   'manacle_rack_ne_sw', 'shackle_rack_ne_sw', 'banner_torn_ne_sw' },
                 keep(wall_se, 'torch_wood_unlit'), keep(wall_se, 'torch_iron_unlit')),
  extras = 5, extra_span = 2,
  feature = { prop = 'sarcophagus_effigy_ne_sw' },
}
-- Floor props small and flat enough to walk over: the source atlas marks them `blocks_movement = false`
-- (surface items placed on the ground, loose rubble). Everything else blocks the way.
kRole.passable = {}
for _, name in ipairs(split([[
  balance_scale_nw_se basket_fruit bones_pile book_open_ne_sw books_stack candlestick_hand
  castle_table_amphora_ne_sw castle_table_amphora_nw_se castle_table_basin castle_table_book_illuminated_ne_sw
  castle_table_book_illuminated_nw_se castle_table_bread_ne_sw castle_table_bread_nw_se
  castle_table_candelabra_ne_sw castle_table_candelabra_nw_se castle_table_cheese_ne_sw
  castle_table_cheese_nw_se castle_table_chess_set_ne_sw castle_table_chess_set_nw_se castle_table_crown
  castle_table_empty_plate castle_table_ewer_ne castle_table_ewer_nw castle_table_ewer_se castle_table_ewer_sw
  castle_table_fish_ne_sw castle_table_fish_nw_se castle_table_flower_vase_herbs
  castle_table_flower_vase_lilies castle_table_flower_vase_roses castle_table_fruit
  castle_table_fruit_basket castle_table_goblet castle_table_jar castle_table_jewel_box_ne_sw
  castle_table_jewel_box_nw_se castle_table_ornate_cutlery_ne_sw castle_table_ornate_cutlery_nw_se
  castle_table_pastry castle_table_perfume castle_table_pitcher_ne castle_table_pitcher_nw
  castle_table_pitcher_se castle_table_pitcher_sw castle_table_roast_ne_sw castle_table_roast_nw_se
  castle_table_sealed_letter_ne_sw castle_table_sealed_letter_nw_se castle_table_silver_cutlery_ne_sw
  castle_table_silver_cutlery_nw_se castle_table_silver_plate castle_table_spice_jar
  castle_table_spice_set_ne_sw castle_table_spice_set_nw_se castle_table_urn castle_table_vase
  coins_pile dice_pair goblet_ornate hourglass_wood ingots_stack inkwell_quill keys_ring
  map_unrolled_nw_se mortar_pestle_ne_sw plate_bread_nw_se plate_roast_chicken_ne_sw
  rock_rubble_01 rock_rubble_02 rock_rubble_03 rock_rubble_04 sack_small scroll_rolled skull tankard_wood
]])) do
  kRole.passable[name] = true
end

function kRole.is_passable(name)
  return kRole.passable[name] == true
end

function kRole.wall(theme, edge, row, col)
  local role = kRole[theme]
  local list = role and role.walls and role.walls[edge]
  local h = row * 11 + col * 7 + ((edge == 'ne') and 0 or 3)
  if list ~= nil then return list[h % #list + 1] end
  h = h % 7
  if h == 0 or h == 2 then return 'wall_cracked_edge_' .. edge end
  if h == 1 then return 'wall_reinforced_edge_' .. edge end
  return 'wall_straight_edge_' .. edge
end
return kRole
