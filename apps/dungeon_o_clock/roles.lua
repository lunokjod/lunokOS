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
local ruins_ne = split('wall_ruined_edge_ne wall_low_edge_ne wall_cracked_edge_ne')
local ruins_nw = split('wall_ruined_edge_nw wall_low_edge_nw wall_cracked_edge_nw')
local ruins_se = split('wall_ruined_edge_se wall_low_edge_se wall_cracked_edge_se')
local ruins_sw = split('wall_ruined_edge_sw wall_low_edge_sw wall_cracked_edge_sw')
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
  feature = { prop = 'well_stone_roof_ne_sw' },
}
kRole.castle = {
  floor = 'floor_slabs_03',
  floors = { 'floor_slabs_03', 'floor_mosaic', 'floor_inlay', 'floor_checker' },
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

}
kRole.castle_feast = {
  floor = 'floor_checker',
  floors = { 'floor_checker', 'floor_inlay', 'floor_mosaic' },
  rugs = join({ 'castle_rug_fleur_de_lis_runner_ne_sw', 'castle_rug_heraldic_runner_ne_sw',
                'castle_rug_heraldic_hall_nw_se', 'castle_rug_fleur_de_lis_hall_nw_se' },
              keep(rugs, '_runner_'), keep(rugs, '_hall_')),
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },

}
kRole.castle_guard = {
  floor = 'floor_slabs_02',
  floors = { 'floor_slabs_02', 'floor_slabs_01', 'floor_rough_01', 'floor_rough_02' },
  rugs = join({ 'castle_rug_geometric_runner_nw_se', 'castle_rug_heraldic_runner_nw_se',
                'rug_striped_ne_sw_10' }, keep(rugs, 'geometric_')),
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },

}
kRole.castle_chapel = {
  floor = 'floor_mosaic',
  floors = { 'floor_mosaic', 'floor_inlay', 'floor_checker' },
  rugs = join({ 'castle_rug_fleur_de_lis_runner_ne_sw', 'castle_rug_checker_medallion_hall_nw_se',
                'castle_rug_medallion_hall_nw_se' }, keep(rugs, '_runner_'), keep(rugs, '_hall_')),
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },

}
kRole.castle_chamber = {
  floor = 'floor_wood',
  floors = { 'floor_wood', 'floor_inlay' },
  rugs = join({ 'castle_rug_round_royal', 'castle_rug_round_rosette',
                'castle_rug_vine_runner_ne_sw', 'castle_rug_medallion_hall_nw_se' },
              keep(rugs, 'round'), keep(rugs, '_runner_'), keep(rugs, '_hall_')),
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },

}
kRole.castle_treasury = {
  floor = 'floor_inlay',
  floors = { 'floor_inlay', 'floor_mosaic', 'floor_slabs_03' },
  rugs = join({ 'castle_rug_geometric_hall_nw_se', 'castle_rug_heraldic_hall_nw_se',
                'castle_rug_geometric_runner_nw_se' }, keep(rugs, 'geometric_'),
              keep(rugs, 'heraldic')),
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },

}
kRole.castle_garden = {
  floor = 'ground_grass_05',
  floors = { 'ground_grass_03', 'ground_grass_04', 'ground_grass_05', 'ground_grass_06',
             'ground_wildflowers_01', 'ground_wildflowers_02', 'ground_wildflowers_03',
             'ground_cobblestone_01', 'ground_cobblestone_02',
             'ground_cobblestone_03', 'ground_cobblestone_04' },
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

}
kRole.abbey_garden = {
  floor = 'ground_grass_04',
  floors = { 'ground_grass_03', 'ground_grass_04', 'ground_grass_05', 'ground_dirt_01', 'ground_dirt_02',
             'ground_wildflowers_01', 'ground_wildflowers_02', 'ground_wildflowers_03',
             'ground_farmland_crops_ne_sw_01', 'ground_farmland_crops_ne_sw_02',
             'ground_farmland_crops_nw_se_01', 'ground_farmland_crops_nw_se_02',
             'ground_farmland_plowed_ne_sw_01', 'ground_farmland_plowed_ne_sw_02',
             'ground_farmland_plowed_nw_se_01', 'ground_farmland_plowed_nw_se_02' },
  rugs = {},
  wall_ne = join({ 'tapestry_lion_nw_se', 'sconce_triple_candle_nw_se', 'lantern_wall_nw_se', 'torch_wall_sw' },
                 keep(wall_sw, 'tapestry_cross'), keep(wall_sw, 'sconce_'), keep(wall_sw, 'lantern_')),
  wall_nw = join({ 'tapestry_lion_ne_sw', 'sconce_triple_candle_ne_sw', 'lantern_wall_ne_sw', 'torch_wall_se' },
                 keep(wall_se, 'tapestry_cross'), keep(wall_se, 'sconce_'), keep(wall_se, 'lantern_')),
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },

}
kRole.corridor = {
  floor = 'floor_slabs_02',
  floors = { 'floor_slabs_02', 'floor_slabs_01', 'floor_cracked_01', 'floor_rough_02' },
  rugs = join({ 'rug_striped_nw_se_10', 'rug_striped_ne_sw_10', 'rug_straw_nw_se' },
              keep(rugs, '_runner_'), keep(rugs, 'round')),
  wall_ne = join({ 'torch_wall_sw', 'lantern_wall_nw_se', 'banner_torn_nw_se', 'sconce_triple_candle_nw_se',
                   'chain_hanging', 'skull_trophy_nw_se', 'cage_hanging' },
                 keep(wall_sw, 'torch_'), keep(wall_sw, 'sconce_'), keep(wall_sw, 'tapestry_')),
  wall_nw = join({ 'torch_wall_se', 'lantern_wall_ne_sw', 'banner_torn_ne_sw', 'sconce_triple_candle_ne_sw',
                   'chain_hanging_ne_sw', 'skull_trophy_ne_sw', 'cage_hanging_ne_sw' },
                 keep(wall_se, 'torch_'), keep(wall_se, 'sconce_'), keep(wall_se, 'tapestry_')),

}
kRole.dining = {
  floor = 'floor_checker',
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

}
kRole.kitchen = {
  floor = 'floor_brick_02',
  rugs = join({ 'rug_straw_nw_se', 'rug_checker_ne_sw_10' }, keep(rugs, 'checker_')),
  wall_ne = join({ 'fireplace_stone_nw_se', 'torch_wall_sw', 'lantern_wall_nw_se',
                   'sconce_triple_candle_nw_se', 'banner_torn_nw_se' },
                 keep(wall_sw, 'torch_'), keep(wall_sw, 'sconce_')),
  wall_nw = join({ 'fireplace_stone_ne_sw', 'torch_wall_se', 'lantern_wall_ne_sw',
                   'sconce_triple_candle_ne_sw', 'banner_torn_ne_sw' },
                 keep(wall_se, 'torch_'), keep(wall_se, 'sconce_')),

}
kRole.bedroom = {
  floor = 'floor_wood',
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

}
kRole.barracks = {
  floor = 'floor_rough_01',
  rugs = join({ 'rug_straw_nw_se', 'rug_striped_ne_sw_10' }, keep(rugs, 'geometric_')),
  wall_ne = join({ 'banner_heraldic_nw_se', 'shield_heraldic_nw_se', 'swords_crossed_nw_se',
                   'torch_wall_sw', 'lantern_wall_nw_se', 'banner_torn_nw_se', 'skull_trophy_nw_se' },
                 keep(wall_sw, 'shield_'), keep(wall_sw, 'crossed_halberds'), keep(wall_sw, 'torch_')),
  wall_nw = join({ 'banner_heraldic_ne_sw', 'shield_heraldic_ne_sw', 'swords_crossed_ne_sw',
                   'torch_wall_se', 'lantern_wall_ne_sw', 'banner_torn_ne_sw', 'skull_trophy_ne_sw' },
                 keep(wall_se, 'shield_'), keep(wall_se, 'crossed_halberds'), keep(wall_se, 'torch_')),

}
kRole.prison = {
  floor = 'floor_brick_03',
  rugs = { 'rug_straw_nw_se', 'rug_straw_ne_sw' },
  wall_ne = join({ 'manacle_rack_nw_se', 'shackle_rack_nw_se', 'chain_hanging', 'cage_hanging',
                   'skull_trophy_nw_se', 'torch_wall_sw', 'banner_torn_nw_se' },
                 keep(wall_sw, 'torch_iron'), keep(wall_sw, 'sconce_iron')),
  wall_nw = join({ 'manacle_rack_ne_sw', 'shackle_rack_ne_sw', 'chain_hanging_ne_sw', 'cage_hanging_ne_sw',
                   'skull_trophy_ne_sw', 'torch_wall_se', 'banner_torn_ne_sw' },
                 keep(wall_se, 'torch_iron'), keep(wall_se, 'sconce_iron')),

}
kRole.chapel = {
  floor = 'floor_mosaic',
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

}
kRole.library = {
  floor = 'floor_wood',
  rugs = join({ 'rug_bordered_nw_se_10', 'rug_checker_ne_sw_10' }, keep(rugs, '_hall_')),
  wall_ne = join({ 'banner_heraldic_nw_se', 'tapestry_lion_nw_se', 'sconce_triple_candle_nw_se',
                   'lantern_wall_nw_se', 'banner_light_nw_se' },
                 keep(wall_sw, 'painting_'), keep(wall_sw, 'tapestry_'), keep(wall_sw, 'curtain_'),
                 keep(wall_sw, 'sconce_')),
  wall_nw = join({ 'banner_heraldic_ne_sw', 'tapestry_lion_ne_sw', 'sconce_triple_candle_ne_sw',
                   'lantern_wall_ne_sw', 'banner_light_ne_sw' },
                 keep(wall_se, 'painting_'), keep(wall_se, 'tapestry_'), keep(wall_se, 'curtain_'),
                 keep(wall_se, 'sconce_')),

}
kRole.armory = {
  floor = 'floor_rough_02',
  rugs = join({ 'rug_striped_ne_sw_10' }, keep(rugs, 'geometric_')),
  wall_ne = join({ 'shield_heraldic_nw_se', 'swords_crossed_nw_se', 'banner_heraldic_nw_se',
                   'torch_wall_sw', 'sconce_triple_candle_nw_se', 'lantern_wall_nw_se', 'skull_trophy_nw_se' },
                 keep(wall_sw, 'shield_'), keep(wall_sw, 'crossed_halberds'), keep(wall_sw, 'torch_')),
  wall_nw = join({ 'shield_heraldic_ne_sw', 'swords_crossed_ne_sw', 'banner_heraldic_ne_sw',
                   'torch_wall_se', 'sconce_triple_candle_ne_sw', 'lantern_wall_ne_sw', 'skull_trophy_ne_sw' },
                 keep(wall_se, 'shield_'), keep(wall_se, 'crossed_halberds'), keep(wall_se, 'torch_')),

}
kRole.forge = {
  floor = 'floor_brick_01',
  rugs = { 'rug_striped_ne_sw_10' },
  wall_ne = join({ 'swords_crossed_nw_se', 'sconce_triple_candle_nw_se', 'lantern_wall_nw_se',
                   'torch_wall_sw', 'fireplace_stone_nw_se', 'skull_trophy_nw_se' },
                 keep(wall_sw, 'torch_iron'), keep(wall_sw, 'sconce_iron')),
  wall_nw = join({ 'swords_crossed_ne_sw', 'sconce_triple_candle_ne_sw', 'lantern_wall_ne_sw',
                   'torch_wall_se', 'fireplace_stone_ne_sw', 'skull_trophy_ne_sw' },
                 keep(wall_se, 'torch_iron'), keep(wall_se, 'sconce_iron')),

}
kRole.catacombs = {
  floor = 'floor_cracked_01',
  floors = { 'floor_cracked_01', 'floor_rough_02', 'floor_slabs_01', 'floor_rough_01' },
  rugs = { 'rug_straw_nw_se', 'rug_straw_ne_sw' },
  wall_ne = join({ 'skull_trophy_nw_se', 'chain_hanging', 'cage_hanging', 'torch_wall_sw',
                   'manacle_rack_nw_se', 'shackle_rack_nw_se', 'banner_torn_nw_se' },
                 keep(wall_sw, 'torch_wood_unlit'), keep(wall_sw, 'torch_iron_unlit')),
  wall_nw = join({ 'skull_trophy_ne_sw', 'chain_hanging_ne_sw', 'cage_hanging_ne_sw', 'torch_wall_se',
                   'manacle_rack_ne_sw', 'shackle_rack_ne_sw', 'banner_torn_ne_sw' },
                 keep(wall_se, 'torch_wood_unlit'), keep(wall_se, 'torch_iron_unlit')),

}
kRole.village = {
  open = true,
  floor = 'ground_cobblestone_01',
  floors = { 'ground_cobblestone_01', 'ground_cobblestone_02', 'ground_cobblestone_03',
             'ground_cobblestone_04', 'ground_gravel_01', 'ground_gravel_02',
             'ground_gravel_03', 'ground_gravel_04', 'ground_dirt_01', 'ground_dirt_02',
             'ground_grass_01', 'ground_grass_02' },
  rugs = {},
}
kRole.farm = {
  open = true,
  floor = 'ground_farmland_plowed_ne_sw_01',
  floors = { 'ground_farmland_plowed_ne_sw_01', 'ground_farmland_plowed_ne_sw_02',
             'ground_farmland_plowed_nw_se_01', 'ground_farmland_plowed_nw_se_02',
             'ground_farmland_crops_ne_sw_01', 'ground_farmland_crops_ne_sw_02',
             'ground_farmland_crops_nw_se_01', 'ground_farmland_crops_nw_se_02',
             'ground_dirt_01', 'ground_grass_03' },
  rugs = {},
}
kRole.river = {
  open = true,
  floor = 'ground_grass_03',
  floors = { 'ground_grass_03', 'ground_grass_04', 'ground_dirt_02', 'ground_sand_01',
             'ground_sand_02', 'ground_sand_03', 'ground_sand_04', 'ground_gravel_01' },
  rugs = {},
}
kRole.mountain = {
  open = true,
  floor = 'ground_gravel_01',
  floors = { 'ground_gravel_01', 'ground_gravel_02', 'ground_gravel_03', 'ground_gravel_04',
             'ground_grass_02', 'ground_grass_04', 'ground_dirt_01', 'ground_sand_02' },
  rugs = {},
}
kRole.shrine = {
  open = true,
  floor = 'ground_cobblestone_02',
  floors = { 'ground_cobblestone_01', 'ground_cobblestone_02', 'ground_cobblestone_03',
             'ground_cobblestone_04', 'ground_gravel_01', 'ground_dirt_02', 'ground_grass_03' },
  rugs = {},
}
kRole.ruins = {
  floor = 'floor_cracked_01',
  floors = { 'floor_cracked_01', 'floor_rough_01', 'floor_rough_02', 'floor_slabs_01' },
  rugs = { 'rug_straw_nw_se', 'rug_straw_ne_sw' },
  wall_ne = { 'skull_trophy_nw_se', 'chain_hanging', 'banner_torn_nw_se', 'torch_wall_sw' },
  wall_nw = { 'skull_trophy_ne_sw', 'chain_hanging_ne_sw', 'banner_torn_ne_sw', 'torch_wall_se' },
  walls = { ne = ruins_ne, nw = ruins_nw, se = ruins_se, sw = ruins_sw },
}
kRole.traps = {
  floor = 'floor_slabs_02',
  floors = { 'floor_slabs_02', 'floor_cracked_01', 'floor_grate', 'floor_brick_01' },
  rugs = { 'rug_straw_nw_se' },
  wall_ne = { 'chain_hanging', 'skull_trophy_nw_se', 'banner_torn_nw_se', 'castle_sconce_iron_lantern_facing_sw' },
  wall_nw = { 'chain_hanging_ne_sw', 'skull_trophy_ne_sw', 'banner_torn_ne_sw', 'castle_sconce_iron_lantern_facing_se' },
}
kRole.alchemist = {
  floor = 'floor_brick_02',
  floors = { 'floor_brick_01', 'floor_brick_02', 'floor_brick_03', 'floor_cracked_01' },
  rugs = { 'rug_checker_ne_sw_10', 'rug_bordered_nw_se_10' },
  wall_ne = { 'banner_light_nw_se', 'chain_hanging', 'skull_trophy_nw_se', 'sconce_triple_candle_nw_se', 'torch_wall_sw' },
  wall_nw = { 'banner_light_ne_sw', 'chain_hanging_ne_sw', 'skull_trophy_ne_sw', 'sconce_triple_candle_ne_sw', 'torch_wall_se' },
}
kRole.workshop = {
  floor = 'floor_wood',
  floors = { 'floor_wood', 'floor_brick_01', 'floor_rough_02' },
  rugs = { 'rug_straw_nw_se', 'rug_straw_ne_sw' },
  wall_ne = { 'banner_torn_nw_se', 'chain_hanging', 'lantern_wall_nw_se', 'torch_wall_sw' },
  wall_nw = { 'banner_torn_ne_sw', 'chain_hanging_ne_sw', 'lantern_wall_ne_sw', 'torch_wall_se' },
}
kRole.tavern = {
  floor = 'floor_wood',
  floors = { 'floor_wood', 'floor_checker', 'floor_brick_02' },
  rugs = { 'rug_bordered_nw_se_10', 'rug_checker_ne_sw_10', 'rug_striped_nw_se_10' },
  wall_ne = { 'fireplace_stone_nw_se', 'banner_light_nw_se', 'banner_torn_nw_se', 'sconce_triple_candle_nw_se', 'lantern_wall_nw_se' },
  wall_nw = { 'fireplace_stone_ne_sw', 'banner_light_ne_sw', 'banner_torn_ne_sw', 'sconce_triple_candle_ne_sw', 'lantern_wall_ne_sw' },
}
kRole.study = {
  floor = 'floor_wood',
  floors = { 'floor_wood', 'floor_inlay', 'floor_mosaic' },
  rugs = join({ 'castle_rug_medallion_hall_nw_se', 'castle_rug_heraldic_hall_nw_se' }, keep(rugs, 'round')),
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },
}
kRole.tower = {
  floor = 'floor_slabs_02',
  floors = { 'floor_slabs_02', 'floor_slabs_01', 'floor_cracked_01' },
  rugs = {},
  wall_ne = { 'banner_heraldic_nw_se', 'banner_torn_nw_se', 'shield_heraldic_nw_se', 'torch_wall_sw', 'sconce_triple_candle_nw_se' },
  wall_nw = { 'banner_heraldic_ne_sw', 'banner_torn_ne_sw', 'shield_heraldic_ne_sw', 'torch_wall_se', 'sconce_triple_candle_ne_sw' },
}
kRole.names = {
  forest = 'Forest', forest_deep = 'DeepWood', garden = 'Garden', castle = 'Castle',
  castle_feast = 'GreatHall', castle_guard = 'Guardroom', castle_chapel = 'RoyChapel',
  castle_chamber = 'Chamber', castle_treasury = 'Treasury', castle_garden = 'Parterre',
  abbey_garden = 'Cloister', corridor = 'Corridor',
  dining = 'Dining', kitchen = 'Kitchen', bedroom = 'Bedroom', barracks = 'Barracks',
  prison = 'Prison', chapel = 'Chapel', library = 'Library', armory = 'Armory',
  forge = 'Forge', catacombs = 'Catacombs',
  village = 'Village', farm = 'Farm', river = 'River', mountain = 'Mountain',
  shrine = 'Shrine', ruins = 'Ruins', traps = 'Traps', alchemist = 'Alchemist',
  workshop = 'Workshop', tavern = 'Tavern', study = 'Study', tower = 'Tower',
}
kRole.themes = {
  'corridor', 'dining', 'kitchen', 'bedroom', 'barracks', 'prison', 'chapel', 'library',
  'armory', 'forge', 'village', 'farm', 'river', 'mountain', 'shrine', 'ruins', 'traps',
  'alchemist', 'workshop', 'tavern', 'study', 'tower',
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
