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

local walls_ne = split('wall_alt_ne wall_ne')
local walls_nw = split('wall_alt_nw wall_nw')
local walls_se = split('wall_alt_se wall_se')
local walls_sw = split('wall_alt_sw wall_sw')
local abbey_walls_ne = split('wall_plain_a_ne wall_plain_b_ne wall_bench_ne wall_bench_b_ne wall_blind_arcade_ne wall_armarium_ne wall_lancet_ne wall_oculus_ne wall_aumbry_ne wall_lavatorium_ne')
local abbey_walls_nw = split('wall_plain_a_nw wall_plain_b_nw wall_bench_nw wall_bench_b_nw wall_blind_arcade_nw wall_armarium_nw wall_lancet_nw wall_oculus_nw wall_aumbry_nw wall_lavatorium_nw')
local ruins_ne = split('wall_ruined_ne wall_low_ne wall_cracked_ne')
local ruins_nw = split('wall_ruined_nw wall_low_nw wall_cracked_nw')
local ruins_se = split('wall_ruined_se wall_low_se wall_cracked_se')
local ruins_sw = split('wall_ruined_sw wall_low_sw wall_cracked_sw')
local wall_sw = split('curtain_ne painting_ne sconce_ne tapestry_ne torch_ne weapon_rack_ne mirror_ne shield_ne')
local wall_se = split('curtain_nw painting_nw sconce_nw tapestry_nw torch_nw weapon_rack_nw mirror_nw shield_nw')
local rugs = split('rug_checker rug_runner rug_carpet rug_round')

local castle_wall_ne_all = { 'fireplace_ne', 'banner_ne', 'tapestry_ne', 'sconce_ne', 'lantern_ne', 'shield_ne', 'weapon_rack_ne', 'torch_ne', 'skull_ne', 'chains_ne', 'painting_ne', 'curtain_ne', 'mirror_ne' }
local castle_wall_nw_all = { 'fireplace_nw', 'banner_nw', 'tapestry_nw', 'sconce_nw', 'lantern_nw', 'shield_nw', 'weapon_rack_nw', 'torch_nw', 'skull_nw', 'chains_nw', 'painting_nw', 'curtain_nw', 'mirror_nw' }
-- **The forest has no walls to hang a torch on**: the clearing and the deep wood are open rooms, so the palette is
-- the ground and nothing more.
kRole.forest = {
  open = true,
  floor = 'floor_grass',
  floors = { 'floor_grass', 'floor_leaf', 'floor_roots', 'floor_dirt', 'floor_flower' },
}
kRole.forest_deep = {
  open = true,
  floor = 'floor_leaf',
  floors = { 'floor_leaf', 'floor_roots', 'floor_grass', 'floor_dirt' },
  feature = { 'tree_dead' },
}
kRole.garden = {
  open = true,
  floor = 'floor_plowed_ne_sw',
  floors = { 'floor_plowed_ne_sw', 'floor_plowed_nw_se', 'floor_crops_ne_sw', 'floor_crops_nw_se', 'floor_dirt', 'floor_grass', 'floor_flower' },
  feature = { 'well_roofed' },
}
kRole.castle = {
  floor = 'floor_slab_c',
  floors = { 'floor_slab_c', 'floor_slab_a', 'floor_slab_b' },
  rugs = { 'rug_bordered', 'rug_striped', 'rug_checker', 'rug_runner', 'rug_carpet', 'rug_round' },
  wall_ne = join({ 'fireplace_ne', 'banner_ne', 'tapestry_ne', 'sconce_ne', 'lantern_ne', 'shield_ne', 'weapon_rack_ne', 'torch_ne', 'skull_ne', 'chains_ne' }, wall_sw),
  wall_nw = join({ 'fireplace_nw', 'banner_nw', 'tapestry_nw', 'sconce_nw', 'lantern_nw', 'shield_nw', 'weapon_rack_nw', 'torch_nw', 'skull_nw', 'chains_nw' }, wall_se),
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },

}
kRole.castle_feast = {
  floor = 'floor_wood',
  floors = { 'floor_wood' },
  rugs = { 'rug_runner', 'rug_carpet', 'rug_checker' },
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },

}
kRole.castle_guard = {
  floor = 'floor_slab_b',
  floors = { 'floor_slab_b', 'floor_slab_a', 'floor_rough' },
  rugs = { 'rug_runner', 'rug_striped', 'rug_carpet' },
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },

}
kRole.castle_chapel = {
  floor = 'floor_slab_c',
  floors = { 'floor_slab_c', 'floor_slab_b', 'floor_slab_a' },
  rugs = { 'rug_runner', 'rug_bordered', 'rug_carpet' },
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },

}
kRole.castle_chamber = {
  floor = 'floor_wood',
  floors = { 'floor_wood', 'floor_inlay' },
  rugs = { 'rug_round', 'rug_runner', 'rug_carpet', 'rug_checker' },
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },

}
kRole.castle_treasury = {
  floor = 'floor_inlay',
  floors = { 'floor_inlay', 'floor_mosaic', 'floor_slab_c' },
  rugs = { 'rug_carpet', 'rug_runner' },
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },

}
kRole.castle_garden = {
  floor = 'floor_grass',
  floors = { 'floor_grass', 'floor_flower', 'floor_cobble' },
  rugs = {},
  wall_ne = { 'banner_ne', 'tapestry_ne', 'sconce_ne', 'lantern_ne', 'torch_ne', 'painting_ne' },
  wall_nw = { 'banner_nw', 'tapestry_nw', 'sconce_nw', 'lantern_nw', 'torch_nw', 'painting_nw' },
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },

}
kRole.abbey_garden = {
  floor = 'floor_grass',
  floors = { 'floor_grass', 'floor_dirt', 'floor_flower', 'floor_crops_ne_sw', 'floor_crops_nw_se', 'floor_plowed_ne_sw', 'floor_plowed_nw_se' },
  rugs = {},
  wall_ne = { 'tapestry_ne', 'sconce_ne', 'lantern_ne', 'torch_ne' },
  wall_nw = { 'tapestry_nw', 'sconce_nw', 'lantern_nw', 'torch_nw' },
  walls = { ne = abbey_walls_ne, nw = abbey_walls_nw, se = walls_se, sw = walls_sw },

}
kRole.abbey_scriptorium = {
  floor = 'floor_wood',
  floors = { 'floor_wood', 'floor_inlay' },
  rugs = { 'rug_bordered', 'rug_checker', 'rug_carpet' },
  wall_ne = { 'tapestry_ne', 'sconce_ne', 'lantern_ne', 'banner_ne', 'curtain_ne' },
  wall_nw = { 'tapestry_nw', 'sconce_nw', 'lantern_nw', 'banner_nw', 'curtain_nw' },
  walls = { ne = abbey_walls_ne, nw = abbey_walls_nw, se = walls_se, sw = walls_sw },
}
kRole.abbey_refectory = {
  floor = 'floor_checker',
  floors = { 'floor_checker', 'floor_inlay' },
  rugs = { 'rug_runner', 'rug_bordered', 'rug_checker' },
  wall_ne = { 'tapestry_ne', 'sconce_ne', 'lantern_ne', 'banner_ne', 'torch_ne' },
  wall_nw = { 'tapestry_nw', 'sconce_nw', 'lantern_nw', 'banner_nw', 'torch_nw' },
  walls = { ne = abbey_walls_ne, nw = abbey_walls_nw, se = walls_se, sw = walls_sw },
}
kRole.abbey_kitchen = {
  floor = 'floor_brick',
  floors = { 'floor_brick', 'floor_rough' },
  rugs = { 'rug_straw', 'rug_checker' },
  wall_ne = { 'fireplace_ne', 'sconce_ne', 'lantern_ne', 'torch_ne', 'banner_ne' },
  wall_nw = { 'fireplace_nw', 'sconce_nw', 'lantern_nw', 'torch_nw', 'banner_nw' },
  walls = { ne = abbey_walls_ne, nw = abbey_walls_nw, se = walls_se, sw = walls_sw },
}
kRole.abbey_dorm = {
  floor = 'floor_wood',
  floors = { 'floor_wood', 'floor_inlay' },
  rugs = { 'rug_round', 'rug_runner', 'rug_bordered' },
  wall_ne = { 'lantern_ne', 'sconce_ne', 'tapestry_ne', 'curtain_ne', 'banner_ne' },
  wall_nw = { 'lantern_nw', 'sconce_nw', 'tapestry_nw', 'curtain_nw', 'banner_nw' },
  walls = { ne = abbey_walls_ne, nw = abbey_walls_nw, se = walls_se, sw = walls_sw },
}
kRole.abbey_church = {
  floor = 'floor_mosaic',
  floors = { 'floor_mosaic', 'floor_inlay', 'floor_checker' },
  rugs = { 'rug_checker', 'rug_runner', 'rug_carpet' },
  wall_ne = { 'tapestry_ne', 'banner_ne', 'sconce_ne', 'lantern_ne', 'painting_ne', 'curtain_ne' },
  wall_nw = { 'tapestry_nw', 'banner_nw', 'sconce_nw', 'lantern_nw', 'painting_nw', 'curtain_nw' },
  walls = { ne = abbey_walls_ne, nw = abbey_walls_nw, se = walls_se, sw = walls_sw },
}
kRole.corridor = {
  floor = 'floor_slab_b',
  floors = { 'floor_slab_b', 'floor_slab_a', 'floor_cracked', 'floor_rough' },
  rugs = { 'rug_striped', 'rug_straw', 'rug_runner', 'rug_round' },
  wall_ne = { 'torch_ne', 'lantern_ne', 'banner_ne', 'sconce_ne', 'chains_ne', 'skull_ne', 'cage_ne', 'tapestry_ne' },
  wall_nw = { 'torch_nw', 'lantern_nw', 'banner_nw', 'sconce_nw', 'chains_nw', 'skull_nw', 'cage_nw', 'tapestry_nw' },

}
kRole.dining = {
  floor = 'floor_checker',
  rugs = { 'rug_bordered', 'rug_checker', 'rug_carpet', 'rug_runner' },
  wall_ne = { 'fireplace_ne', 'tapestry_ne', 'banner_ne', 'sconce_ne', 'lantern_ne', 'painting_ne', 'curtain_ne', 'torch_ne' },
  wall_nw = { 'fireplace_nw', 'tapestry_nw', 'banner_nw', 'sconce_nw', 'lantern_nw', 'painting_nw', 'curtain_nw', 'torch_nw' },

}
kRole.kitchen = {
  floor = 'floor_brick',
  rugs = { 'rug_straw', 'rug_checker', 'rug_runner' },
  wall_ne = { 'fireplace_ne', 'torch_ne', 'lantern_ne', 'sconce_ne', 'banner_ne' },
  wall_nw = { 'fireplace_nw', 'torch_nw', 'lantern_nw', 'sconce_nw', 'banner_nw' },

}
kRole.bedroom = {
  floor = 'floor_wood',
  rugs = { 'rug_bordered', 'rug_checker', 'rug_round', 'rug_runner' },
  wall_ne = { 'lantern_ne', 'sconce_ne', 'tapestry_ne', 'banner_ne', 'curtain_ne', 'mirror_ne' },
  wall_nw = { 'lantern_nw', 'sconce_nw', 'tapestry_nw', 'banner_nw', 'curtain_nw', 'mirror_nw' },

}
kRole.barracks = {
  floor = 'floor_rough',
  rugs = { 'rug_straw', 'rug_striped', 'rug_carpet', 'rug_runner' },
  wall_ne = { 'banner_ne', 'shield_ne', 'weapon_rack_ne', 'torch_ne', 'lantern_ne', 'skull_ne' },
  wall_nw = { 'banner_nw', 'shield_nw', 'weapon_rack_nw', 'torch_nw', 'lantern_nw', 'skull_nw' },

}
-- **The stable**: the dirt and the straw bedding of the timber barn, the bridles on the hooks of the wall and the
-- forks on the rack. The castle stable and the farm stable are the same room; the `stable` pack paints
-- `floor_grate` as its straw floor and `chains` as its bridle hooks (`PAL` of `tools/dungeon_new_tiles.py`).
kRole.castle_stable = {
  floor = 'floor_dirt',
  floors = { 'floor_dirt', 'floor_slab_c', 'floor_grate', 'floor_cobble' },
  rugs = { 'rug_straw', 'rug_runner' },
  wall_ne = { 'chains_ne', 'weapon_rack_ne', 'banner_ne', 'torch_ne', 'lantern_ne', 'sconce_ne' },
  wall_nw = { 'chains_nw', 'weapon_rack_nw', 'banner_nw', 'torch_nw', 'lantern_nw', 'sconce_nw' },
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },

}
kRole.forest_stable = {
  floor = 'floor_dirt',
  floors = { 'floor_dirt', 'floor_slab_c', 'floor_grate', 'floor_cobble' },
  rugs = { 'rug_straw', 'rug_runner' },
  wall_ne = { 'chains_ne', 'weapon_rack_ne', 'banner_ne', 'torch_ne', 'lantern_ne', 'sconce_ne' },
  wall_nw = { 'chains_nw', 'weapon_rack_nw', 'banner_nw', 'torch_nw', 'lantern_nw', 'sconce_nw' },
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },

}
kRole.prison = {
  floor = 'floor_brick',
  rugs = { 'rug_straw' },
  wall_ne = { 'manacles_ne', 'chains_ne', 'cage_ne', 'skull_ne', 'torch_ne', 'banner_ne', 'sconce_ne' },
  wall_nw = { 'manacles_nw', 'chains_nw', 'cage_nw', 'skull_nw', 'torch_nw', 'banner_nw', 'sconce_nw' },

}
kRole.chapel = {
  floor = 'floor_mosaic',
  rugs = { 'rug_checker', 'rug_striped', 'rug_round', 'rug_carpet' },
  wall_ne = { 'tapestry_ne', 'banner_ne', 'sconce_ne', 'lantern_ne', 'skull_ne', 'painting_ne', 'curtain_ne', 'mirror_ne' },
  wall_nw = { 'tapestry_nw', 'banner_nw', 'sconce_nw', 'lantern_nw', 'skull_nw', 'painting_nw', 'curtain_nw', 'mirror_nw' },

}
kRole.library = {
  floor = 'floor_wood',
  rugs = { 'rug_runner', 'rug_checker', 'rug_round' },
  -- The outer walls alternate the plain bay and the carved one, and the packs cut both to the same wall.
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },
  wall_ne = { 'banner_ne', 'tapestry_ne', 'sconce_ne', 'lantern_ne', 'painting_ne', 'curtain_ne' },
  wall_nw = { 'banner_nw', 'tapestry_nw', 'sconce_nw', 'lantern_nw', 'painting_nw', 'curtain_nw' },

}
kRole.armory = {
  floor = 'floor_rough',
  rugs = { 'rug_striped', 'rug_carpet', 'rug_runner' },
  wall_ne = { 'shield_ne', 'weapon_rack_ne', 'banner_ne', 'torch_ne', 'sconce_ne', 'lantern_ne', 'skull_ne' },
  wall_nw = { 'shield_nw', 'weapon_rack_nw', 'banner_nw', 'torch_nw', 'sconce_nw', 'lantern_nw', 'skull_nw' },

}
kRole.forge = {
  floor = 'floor_brick',
  rugs = { 'rug_striped' },
  wall_ne = { 'weapon_rack_ne', 'sconce_ne', 'lantern_ne', 'torch_ne', 'fireplace_ne', 'skull_ne' },
  wall_nw = { 'weapon_rack_nw', 'sconce_nw', 'lantern_nw', 'torch_nw', 'fireplace_nw', 'skull_nw' },

}
kRole.catacombs = {
  floor = 'floor_cracked',
  floors = { 'floor_cracked', 'floor_rough', 'floor_slab_a' },
  rugs = { 'rug_straw' },
  wall_ne = { 'skull_ne', 'chains_ne', 'cage_ne', 'torch_ne', 'manacles_ne', 'banner_ne' },
  wall_nw = { 'skull_nw', 'chains_nw', 'cage_nw', 'torch_nw', 'manacles_nw', 'banner_nw' },

}
-- **The old library**: the hall under the great library, abandoned and now haunted. Its walls are the cracked
-- bays of the abbey pack and its floor the worn slabs, and it carries no rug (a carpet in a ruin is a lie).
kRole.old_library = {
  floor = 'floor_slab_worn',
  floors = { 'floor_slab_worn', 'floor_slab_worn', 'floor_cracked' },
  rugs = {},
  walls = { ne = { 'wall_cracked_ne' }, nw = { 'wall_cracked_nw' },
            se = { 'wall_cracked_se' }, sw = { 'wall_cracked_sw' } },
  wall_ne = { 'chains_ne', 'skull_ne', 'torch_ne', 'sconce_ne', 'tapestry_ne' },
  wall_nw = { 'chains_nw', 'skull_nw', 'torch_nw', 'sconce_nw', 'tapestry_nw' },

}
kRole.village = {
  open = true,
  floor = 'floor_cobble',
  floors = { 'floor_cobble', 'floor_gravel', 'floor_dirt', 'floor_grass' },
  rugs = {},
}
kRole.farm = {
  open = true,
  floor = 'floor_plowed_ne_sw',
  floors = { 'floor_plowed_ne_sw', 'floor_plowed_nw_se', 'floor_crops_ne_sw', 'floor_crops_nw_se', 'floor_dirt', 'floor_grass' },
  rugs = {},
}
kRole.river = {
  open = true,
  floor = 'floor_grass',
  floors = { 'floor_grass', 'floor_dirt', 'floor_sand', 'floor_gravel' },
  rugs = {},
}
kRole.mountain = {
  open = true,
  floor = 'floor_gravel',
  floors = { 'floor_gravel', 'floor_grass', 'floor_dirt', 'floor_sand' },
  rugs = {},
}
kRole.shrine = {
  open = true,
  floor = 'floor_cobble',
  floors = { 'floor_cobble', 'floor_gravel', 'floor_dirt', 'floor_grass' },
  rugs = {},
}
kRole.ruins = {
  floor = 'floor_cracked',
  floors = { 'floor_cracked', 'floor_rough', 'floor_slab_a' },
  rugs = { 'rug_straw' },
  wall_ne = { 'skull_ne', 'chains_ne', 'banner_ne', 'torch_ne' },
  wall_nw = { 'skull_nw', 'chains_nw', 'banner_nw', 'torch_nw' },
  walls = { ne = ruins_ne, nw = ruins_nw, se = ruins_se, sw = ruins_sw },
}
kRole.traps = {
  floor = 'floor_slab_b',
  floors = { 'floor_slab_b', 'floor_cracked', 'floor_grate', 'floor_brick' },
  rugs = { 'rug_straw' },
  wall_ne = { 'chains_ne', 'skull_ne', 'banner_ne', 'sconce_ne' },
  wall_nw = { 'chains_nw', 'skull_nw', 'banner_nw', 'sconce_nw' },
}
kRole.alchemist = {
  floor = 'floor_brick',
  floors = { 'floor_brick', 'floor_cracked' },
  rugs = { 'rug_checker', 'rug_bordered' },
  wall_ne = { 'banner_ne', 'chains_ne', 'skull_ne', 'sconce_ne', 'torch_ne' },
  wall_nw = { 'banner_nw', 'chains_nw', 'skull_nw', 'sconce_nw', 'torch_nw' },
}
kRole.workshop = {
  floor = 'floor_wood',
  floors = { 'floor_wood', 'floor_brick', 'floor_rough' },
  rugs = { 'rug_straw' },
  wall_ne = { 'banner_ne', 'chains_ne', 'lantern_ne', 'torch_ne' },
  wall_nw = { 'banner_nw', 'chains_nw', 'lantern_nw', 'torch_nw' },
}
kRole.tavern = {
  floor = 'floor_wood',
  floors = { 'floor_wood', 'floor_checker', 'floor_brick' },
  rugs = { 'rug_bordered', 'rug_checker', 'rug_striped', 'rug_runner', 'rug_round', 'rug_carpet', 'rug_straw' },
  wall_ne = { 'fireplace_ne', 'banner_ne', 'tapestry_ne', 'painting_ne', 'shield_ne', 'mirror_ne', 'curtain_ne',
              'sconce_ne', 'lantern_ne', 'torch_ne' },
  wall_nw = { 'fireplace_nw', 'banner_nw', 'tapestry_nw', 'painting_nw', 'shield_nw', 'mirror_nw', 'curtain_nw',
              'sconce_nw', 'lantern_nw', 'torch_nw' },
}
kRole.study = {
  floor = 'floor_wood',
  floors = { 'floor_wood', 'floor_inlay', 'floor_mosaic' },
  rugs = { 'rug_carpet', 'rug_round' },
  wall_ne = castle_wall_ne_all, wall_nw = castle_wall_nw_all,
  walls = { ne = walls_ne, nw = walls_nw, se = walls_se, sw = walls_sw },
}
kRole.tower = {
  floor = 'floor_slab_b',
  floors = { 'floor_slab_b', 'floor_slab_a', 'floor_cracked' },
  rugs = {},
  wall_ne = { 'banner_ne', 'shield_ne', 'torch_ne', 'sconce_ne' },
  wall_nw = { 'banner_nw', 'shield_nw', 'torch_nw', 'sconce_nw' },
}
-- **The zone a person reads on the counters line**: a name per role, so it is a table keyed by the role and not a
-- list in the order the roles were once written.
kRole.names = {
  forest = 'Forest', forest_deep = 'DeepWood', garden = 'Garden', castle = 'Castle',
  castle_feast = 'GreatHall', castle_guard = 'Guardroom', castle_chapel = 'RoyChapel',
  castle_chamber = 'Chamber', castle_treasury = 'Treasury', castle_garden = 'Parterre',
  abbey_garden = 'Cloister', abbey_scriptorium = 'Scriptor', abbey_refectory = 'Refector',
  abbey_kitchen = 'AbbeyKit', abbey_dorm = 'Dorm', abbey_church = 'Abbey', corridor = 'Corridor',
  dining = 'Dining', kitchen = 'Kitchen', bedroom = 'Bedroom', barracks = 'Barracks',
  prison = 'Prison', chapel = 'Chapel', library = 'Library', armory = 'Armory',
  forge = 'Forge', catacombs = 'Catacombs', old_library = 'OldLibrary',
  village = 'Village', farm = 'Farm', river = 'River', mountain = 'Mountain',
  shrine = 'Shrine', ruins = 'Ruins', traps = 'Traps', alchemist = 'Alchemist',
  workshop = 'Workshop', tavern = 'Tavern', study = 'Study', tower = 'Tower',
  castle_stable = 'Stable', forest_stable = 'Stable',
}
kRole.themes = { 'corridor', 'dining', 'kitchen', 'bedroom', 'barracks', 'prison', 'chapel', 'library', 'armory', 'forge', 'village', 'farm', 'river', 'mountain', 'shrine', 'ruins', 'traps', 'alchemist', 'workshop', 'tavern', 'study', 'tower' }
-- **The plants of the dungeon, by kind, and every one of them from the two shared packs**: `trees.tpk` carries the
-- sixteen trees of `prompt_trees.png` and the log and the stump of the forest, `bushes.tpk` the bush of the wood and
-- the two flowering shrubs of the garden, so a room of any zone draws them (`tile_anchors.locate` asks those packs
-- first). The layouts take their pools from here (`E.plants`) instead of writing a list of names of their own, and
-- every room draws a varied scene: the wood of the forest, the orchard of the courtyard, the garth of the cloister,
-- the wild border of a river, the shelter of the mountain.
kRole.plants = {
  -- **The wood**: the tall trees of the forest, the park and the road, and the four oaks of the seasons sheet, which
  -- change their crown with the season of the run (`tile_anchors.locate` puts the season on the name).
  wood = { 'tree_oak', 'tree_oak_old', 'tree_beech', 'tree_chestnut', 'tree_birch', 'tree_pine', 'tree_fir',
           'tree_lime', 'tree_elm', 'tree_oak_young', 'tree_oak_mature', 'tree_oak_great', 'tree_oak_ancient' },
  -- **The garden and the orchard**: what a gardener plants — fruit and blossom, the cypress of the alleys, the
  -- willow at the water, the poplar of the rows, the yew of a garth.
  garden = { 'tree_fruit', 'tree_blossom', 'tree_lime', 'tree_willow', 'tree_cypress', 'tree_poplar', 'tree_yew' },
  -- **The dead tree** stands alone in the wood.
  dead = { 'tree_dead' },
  -- **The shrubs**: the bush of the wood and the two flowering ones of the garden.
  bushes = { 'bush', 'bush_lilac', 'bush_rose' },
  -- **The shrubs in bloom**, for a garden or an orchard.
  flowers = { 'bush_lilac', 'bush_rose' },
  -- **The ground of the wood**: what the trees leave under them.
  ground = { 'log', 'stump' },
}
-- The wood and the garden trees together, for a room that takes any tree.
kRole.plants.any = join(kRole.plants.wood, kRole.plants.garden)
-- Floor props small and flat enough to walk over: the source atlas marks them `blocks_movement = false`
-- (surface items placed on the ground, loose rubble). Everything else blocks the way.
kRole.passable = {}
for _, name in ipairs(split('balance_scale_nw_se basket bones book_open_ne_sw books_stack candelabra castle_table_book_illuminated_nw_se castle_table_bread_nw_se castle_table_candelabra_nw_se castle_table_cheese_nw_se castle_table_chess_set_nw_se castle_table_crown castle_table_flower_vase_roses castle_table_fruit_basket castle_table_goblet castle_table_jewel_box_nw_se castle_table_perfume castle_table_roast_nw_se castle_table_sealed_letter_nw_se castle_table_silver_plate castle_table_spice_jar castle_table_urn coins dice_pair goblet_ornate hourglass_wood inkwell_quill keys_ring map_unrolled_nw_se mortar_pestle_ne_sw plate_bread_nw_se rubble sack scroll_rolled skull tankard_wood')) do
  kRole.passable[name] = true
end

function kRole.is_passable(name)
  return kRole.passable[name] == true
end

-- **A stool is a seat, not a wall**: the monks step onto the stools of the library to sit at the reading tables,
-- so the seat is drawn under the seated reader and never cuts the way.
kRole.passable['stool_wood'] = true
kRole.passable['stool'] = true

function kRole.wall(theme, edge, row, col)
  local role = kRole[theme]
  local list = role and role.walls and role.walls[edge]
  local h = row * 11 + col * 7 + ((edge == 'ne') and 0 or 3)
  if list ~= nil then return list[h % #list + 1] end
  h = h % 7
  if h == 0 or h == 2 then return 'wall_cracked_' .. edge end
  if h == 1 then return 'wall_reinforced_' .. edge end
  return 'wall_' .. edge
end
return kRole
