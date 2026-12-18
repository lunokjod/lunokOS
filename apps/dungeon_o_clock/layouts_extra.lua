local M = {}

local function variant(list, r, c)
  return list[((r * 3 + c * 5) % #list) + 1]
end

local function paint(E, r, c, name)
  local idx = E.index_of(r, c)
  if E.floor_at[idx] ~= nil and not E.protected_cells[idx] then E.floor_at[idx] = name end
end

local function border_trees(E, trees, chance)
  local sides = { 'top', 'bottom', 'left', 'right' }
  for s = 1, #sides do
    local cells = E.side_cells(sides[s])
    for i = 1, #cells do
      if E.rnd(100) < chance then
        E.place(cells[i].r, cells[i].c, E.pick(trees))
      end
    end
  end
end

local function layout_village(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local cobbles = { 'ground_cobblestone_01', 'ground_cobblestone_02',
                    'ground_cobblestone_03', 'ground_cobblestone_04' }
  for r = y0, y1 do
    for c = x0, x1 do
      if math.abs(r - E.cy) + math.abs(c - E.cx) <= 2 then
        paint(E, r, c, variant(cobbles, r, c))
      end
    end
  end
  local buildings = { 'building_cottage_timber_facing_se', 'building_farmhouse_facing_sw',
                      'building_tavern_facing_se', 'building_smithy_facing_sw',
                      'building_barn_facing_se', 'building_chapel_facing_sw' }
  local spots = { { y0 + 1, x0 + 1 }, { y0 + 1, x1 - 1 },
                  { y1 - 1, x0 + 1 }, { y1 - 1, x1 - 1 } }
  for i = 1, 3 do
    local b = buildings[E.rnd(#buildings) + 1]
    E.place_any(E.near(spots[i][1], spots[i][2]), b)
  end
  local props = { 'village_market_stall_nw_se', 'village_market_stall_ne_sw',
                  'village_cart_nw_se', 'village_cart_ne_sw',
                  'village_trough_nw_se', 'village_trough_ne_sw',
                  'village_hay_bale_nw_se', 'village_hay_bale_ne_sw',
                  'village_woodpile_nw_se', 'village_woodpile_ne_sw',
                  'village_signpost_nw_se', 'village_signpost_ne_sw',
                  'village_lantern_post_01', 'village_lantern_post_02', 'village_lantern_post_03' }
  local placed = 0
  for _, cell in ipairs(E.near(E.cy, E.cx)) do
    if placed >= 4 then break end
    if E.place(cell.r, cell.c, E.pick(props)) then placed = placed + 1 end
  end
  border_trees(E, { 'tree_oak_01', 'tree_oak_02', 'tree_birch_01', 'bush_01', 'bush_02' }, 40)
end

local function layout_farm(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local crops = { 'ground_farmland_crops_ne_sw_01', 'ground_farmland_crops_ne_sw_02',
                  'ground_farmland_crops_nw_se_01', 'ground_farmland_crops_nw_se_02' }
  local plowed = { 'ground_farmland_plowed_ne_sw_01', 'ground_farmland_plowed_ne_sw_02',
                   'ground_farmland_plowed_nw_se_01', 'ground_farmland_plowed_nw_se_02' }
  local dirt = { 'ground_dirt_01', 'ground_dirt_02', 'ground_dirt_03', 'ground_dirt_04' }
  for r = y0, y1 do
    for c = x0, x1 do
      local name
      if r == E.cy or c == E.cx then
        name = variant(dirt, r, c)
      elseif ((c - x0) % 4) < 2 then
        name = variant(crops, r, c)
      else
        name = variant(plowed, r, c)
      end
      paint(E, r, c, name)
    end
  end
  E.place_any(E.near(y0 + 1, x0 + 1), 'building_barn_facing_se')
  E.place_any(E.near(y0 + 1, x1 - 1), 'building_farmhouse_facing_sw')
  local props = { 'village_hay_bale_nw_se', 'village_hay_bale_ne_sw',
                  'village_trough_nw_se', 'village_trough_ne_sw',
                  'village_cart_nw_se', 'village_cart_ne_sw',
                  'well_stone_roof_ne_sw', 'village_woodpile_nw_se' }
  local placed = 0
  for _, cell in ipairs(E.near(E.cy, E.cx)) do
    if placed >= 3 then break end
    if E.place(cell.r, cell.c, E.pick(props)) then placed = placed + 1 end
  end
  border_trees(E, { 'tree_oak_01', 'tree_oak_03', 'tree_birch_02', 'bush_01', 'bush_03' }, 30)
end

local function layout_river(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local water = {}
  local bank = {}
  for r = y0, y1 do
    local t = (r - y0) / math.max(1, y1 - y0)
    local wc = math.floor(E.cx + math.sin(t * math.pi * 2) * 1.6)
    for c = x0, x1 do
      local idx = E.index_of(r, c)
      if E.floor_at[idx] ~= nil then
        local d = c - wc
        if (d == 0 or d == 1) and not E.protected_cells[idx] then
          water[idx] = true
        elseif d == -1 or d == 2 then
          bank[idx] = true
        end
      end
    end
  end
  for idx in pairs(water) do
    local r, c = (idx - 1) // E.cols + 1, (idx - 1) % E.cols + 1
    local parts = {}
    if r > 1 and water[E.index_of(r - 1, c)] then parts[#parts + 1] = 'ne' end
    if c < E.x1 and water[E.index_of(r, c + 1)] then parts[#parts + 1] = 'se' end
    if r < E.y1 and water[E.index_of(r + 1, c)] then parts[#parts + 1] = 'sw' end
    if c > 1 and water[E.index_of(r, c - 1)] then parts[#parts + 1] = 'nw' end
    E.floor_at[idx] = (#parts == 0) and 'river_edges_isolated' or
      ('river_edges_' .. table.concat(parts, '_'))
  end
  local sand = { 'ground_sand_01', 'ground_sand_02', 'ground_sand_03', 'ground_sand_04' }
  for idx in pairs(bank) do
    if not water[idx] and not E.protected_cells[idx] then
      local r, c = (idx - 1) // E.cols + 1, (idx - 1) % E.cols + 1
      E.floor_at[idx] = variant(sand, r, c)
    end
  end
  local rocks = { 'rock_boulder_01', 'rock_boulder_02', 'rock_boulder_05',
                  'rock_rubble_01', 'bush_01', 'bush_03' }
  border_trees(E, rocks, 35)
  border_trees(E, { 'tree_oak_01', 'tree_birch_01', 'bush_02' }, 30)
end

local function layout_mountain(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local peaks = { 'mountain_peak_01', 'mountain_peak_02', 'mountain_peak_03',
                  'mountain_peak_04', 'mountain_peak_05', 'mountain_peak_06' }
  local sides = { 'top', 'bottom', 'left', 'right' }
  for s = 1, #sides do
    local cells = E.side_cells(sides[s])
    for i = 1, #cells do
      if E.rnd(100) < 45 then E.place(cells[i].r, cells[i].c, E.pick(peaks)) end
    end
  end
  local rocks = { 'rock_boulder_02', 'rock_boulder_04', 'rock_boulder_07',
                  'rock_rubble_02', 'rock_rubble_04', 'bush_03' }
  local placed = 0
  for _, cell in ipairs(E.near(E.cy, E.cx)) do
    if placed >= 4 then break end
    if E.place(cell.r, cell.c, E.pick(rocks)) then placed = placed + 1 end
  end
  E.place_any(E.near(y0 + 1, E.cx), 'cliff_plateau_height_32')
  E.place_any(E.near(y1 - 1, E.cx), 'cliff_plateau_height_16')
  for r = y0, y1 do
    for c = x0, x1 do
      if E.rnd(100) < 18 then paint(E, r, c, 'ground_gravel_0' .. tostring(E.rnd(4) + 1)) end
    end
  end
end

local function layout_shrine(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local cobbles = { 'ground_cobblestone_01', 'ground_cobblestone_02',
                    'ground_cobblestone_03', 'ground_cobblestone_04' }
  for r = y0, y1 do
    for c = x0, x1 do
      if math.abs(c - E.cx) <= 1 then paint(E, r, c, variant(cobbles, r, c)) end
    end
  end
  E.place_any(E.near(y0 + 1, E.cx), 'building_chapel_facing_sw')
  local fences = { 'fence_stone_straight_edge_ne', 'fence_stone_straight_edge_nw',
                   'fence_stone_straight_edge_se', 'fence_stone_straight_edge_sw' }
  for i = 1, 3 do
    E.place_any(E.near(y1 - 1, x0 + 1 + i * 2), fences[i])
  end
  E.place_any(E.near(E.cy, x0 + 1), 'coffin_closed_ne_sw')
  E.place_any(E.near(E.cy, x1 - 1), 'sarcophagus_effigy_ne_sw')
  border_trees(E, { 'tree_dead_01', 'tree_dead_02', 'tree_dead_03', 'bush_01' }, 35)
end

local function layout_ruins(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local columns = { 'column_square', 'column_round', 'column_fluted' }
  local n = 0
  for r = y0 + 1, y1 - 1, 2 do
    n = n + 1
    E.place(r, x0 + 1, columns[(n % #columns) + 1])
    E.place(r, x1 - 1, columns[((n + 1) % #columns) + 1])
  end
  E.place_any(E.near(y0 + 1, E.cx), 'sarcophagus_effigy_ne_sw')
  E.place_any(E.near(y1 - 1, E.cx), 'coffin_closed_ne_sw')
  E.fill_side('left', { 'rubble_pile', 'rock_rubble_02', 'column_round' }, 4, 2, 2)
  E.fill_side('right', { 'rubble_pile', 'column_square' }, 4, 2, 2)
  E.fill_side('bottom', { 'rubble_pile', 'chest_closed_ne_sw' }, 5, 2, 2)
  local hang = E.wall_list('ne', { 'skull_trophy', 'chain_hanging', 'banner_torn' })
  local light = E.wall_list('ne', { 'torch', 'sconce_iron', 'lantern' })
  local hang_nw = E.wall_list('nw', { 'skull_trophy', 'chain_hanging', 'banner_torn' })
  local light_nw = E.wall_list('nw', { 'torch', 'sconce_iron', 'lantern' })
  E.dress_wall('ne', nil, hang, light, 5, 2)
  E.dress_wall('nw', nil, hang_nw, light_nw, 5, 1)
end

local function layout_traps(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local traps = { { E.cy, E.cx - 2 }, { E.cy, E.cx + 2 },
                  { E.cy - 2, E.cx }, { E.cy + 2, E.cx } }
  for i = 1, #traps do
    E.place(traps[i][1], traps[i][2], 'trap_spikes_raised')
  end
  E.place_any(E.near(y0 + 1, E.cx - 2), 'lever_floor_nw_se')
  E.place_any(E.near(y0 + 1, E.cx + 2), 'lever_floor_ne_sw')
  E.place_any(E.near(y1 - 1, E.cx), 'chest_open_ne_sw')
  for r = E.cy - 1, E.cy + 1 do
    for c = E.cx - 1, E.cx + 1 do
      if math.abs(r - E.cy) + math.abs(c - E.cx) <= 1 then
        paint(E, r, c, 'floor_grate')
      end
    end
  end
  E.fill_side('left', { 'crate_stack', 'barrel_stack', 'shield_rack_nw_se' }, 3, 1, 2)
  E.fill_side('right', { 'crate_stack', 'shield_rack_ne_sw', 'barrel_single' }, 3, 2, 2)
  E.fill_side('bottom', { 'rubble_pile', 'boxes_stack' }, 4, 1, 2)
  local hang = E.wall_list('ne', { 'chain_hanging', 'skull_trophy', 'banner_torn' })
  local light = E.wall_list('ne', { 'torch_iron', 'sconce_iron', 'lantern' })
  local hang_nw = E.wall_list('nw', { 'chain_hanging', 'skull_trophy', 'banner_torn' })
  local light_nw = E.wall_list('nw', { 'torch_iron', 'sconce_iron', 'lantern' })
  E.dress_wall('ne', nil, hang, light, 5, 2)
  E.dress_wall('nw', nil, hang_nw, light_nw, 5, 1)
end

local function layout_alchemist(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local bench_surface = { 'potion_round', 'potion_flat', 'bottle_rack_nw_se',
                          'mortar_pestle_ne_sw', 'balance_scale_ne_sw', 'book_open_ne_sw' }
  local bench = E.place_any(E.row_order(y0, E.cx), 'workbench_nw_se', bench_surface, E.surface_lift)
  if bench == nil then
    bench = E.place_any(E.near(E.cy, E.cx), 'workbench_nw_se', bench_surface, E.surface_lift)
  end
  E.fill_side('top', { 'shelf_stocked_nw_se', 'bookcase_filled_nw_se', 'cabinet_nw_se' }, 2, 2, 3)
  E.fill_side('left', { 'shelf_stocked_nw_se', 'bookcase_filled_nw_se', 'cabinet_nw_se' }, 2, 1, 3)
  E.fill_side('bottom', { 'crate_stack', 'barrel_single', 'boxes_stack' }, 3, 1, 2)
  E.fill_side('right', { 'cabinet_nw_se', 'barrel_stack', 'crate_single' }, 3, 2, 2)
  E.place_any(E.near(E.cy, E.cx), 'table_wood_large_nw_se',
    { 'potion_round', 'potion_flat', 'mortar_pestle_nw_se', 'balance_scale_nw_se',
      'scroll_rolled', 'books_stack' }, E.surface_lift)
  E.place_any(E.near(y1 - 1, x1 - 1), 'chest_closed_ne_sw')
  E.place_any(E.near(y0 + 1, x0 + 1), 'brazier_round')
  E.rug(E.cy, E.cx, 'rug_checker_ne_sw_10')
  local hang = E.wall_list('ne', { 'banner', 'chain_hanging', 'skull_trophy' })
  local light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local hang_nw = E.wall_list('nw', { 'banner', 'chain_hanging', 'skull_trophy' })
  local light_nw = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', nil, hang, light, 5, 2)
  E.dress_wall('nw', nil, hang_nw, light_nw, 5, 1)
end

local function layout_workshop(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  E.place_any(E.row_order(y0, E.cx - 2), 'loom_wood_nw_se')
  E.place_any(E.row_order(y0, E.cx + 2), 'spinning_wheel_ne_sw')
  E.place_any(E.near(E.cy, E.cx), 'workbench_nw_se',
    { 'sack_small', 'basket_fruit', 'scroll_rolled', 'mortar_pestle_ne_sw' }, E.surface_lift)
  E.fill_side('left', { 'shelf_stocked_nw_se', 'cabinet_nw_se', 'basket_fruit' }, 2, 1, 3)
  E.fill_side('top', { 'shelf_stocked_nw_se', 'shelf_empty_nw_se' }, 2, 2, 2)
  E.fill_side('bottom', { 'barrel_stack', 'crate_stack', 'boxes_stack' }, 3, 1, 2)
  E.fill_side('right', { 'barrel_single', 'crate_single', 'sack_small' }, 3, 2, 2)
  E.rug(E.cy, E.cx, 'rug_straw_nw_se')
  local hang = E.wall_list('ne', { 'banner', 'banner_torn', 'chain_hanging' })
  local light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local hang_nw = E.wall_list('nw', { 'banner', 'banner_torn', 'chain_hanging' })
  local light_nw = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', nil, hang, light, 5, 2)
  E.dress_wall('nw', nil, hang_nw, light_nw, 5, 1)
end

local function layout_tavern(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local surfaces = { 'tankard_wood', 'castle_table_goblet', 'plate_bread_nw_se',
                     'castle_table_cheese_nw_se', 'castle_table_roast_nw_se', 'dice_pair', 'chessboard' }
  for r = y0 + 2, y1 - 1, 3 do
    local run = math.min(3, math.max(1, E.w - 4))
    for k = 0, run - 1 do
      local c = x0 + 2 + k
      if E.place(r, c, 'table_wood_long_nw_se',
        { surfaces[(k % #surfaces) + 1], surfaces[((k + 1) % #surfaces) + 1] }, E.surface_lift) then
        E.place(r - 1, c, 'chair_wood_se')
        E.place(r + 1, c, 'stool_wood')
      end
    end
  end
  E.fill_side('left', { 'barrel_stack', 'barrel_single', 'shelf_stocked_nw_se' }, 2, 1, 3)
  E.fill_side('bottom', { 'crate_stack', 'boxes_stack', 'barrel_single' }, 3, 1, 2)
  E.fill_side('right', { 'barrel_stack', 'crate_single' }, 3, 2, 2)
  E.wall_put('ne', y0, E.cx, 'fireplace_stone_nw_se')
  E.rug(E.cy, E.cx, 'rug_bordered_nw_se_10')
  local hang = E.wall_list('ne', { 'banner', 'banner_torn', 'tapestry', 'shield' })
  local light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local hang_nw = E.wall_list('nw', { 'banner', 'banner_torn', 'tapestry', 'shield' })
  local light_nw = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', nil, hang, light, 5, 2)
  E.dress_wall('nw', nil, hang_nw, light_nw, 5, 1)
end

local function layout_study(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local surfaces = { 'map_unrolled_nw_se', 'scroll_rolled', 'inkwell_quill', 'hourglass_wood',
                     'castle_table_chess_set_nw_se', 'castle_table_book_illuminated_nw_se',
                     'castle_table_sealed_letter_nw_se' }
  E.fill_side('top', { 'castle_bookcase_carved_facing_sw', 'bookcase_filled_nw_se' }, 1, 1, 4)
  E.fill_side('left', { 'castle_bookcase_carved_facing_se', 'bookcase_filled_ne_sw' }, 1, 1, 4)
  local table_cell = E.place_any(E.row_order(y0 + 2, E.cx), 'table_wood_large_nw_se',
    { surfaces[1], surfaces[2], surfaces[3], surfaces[5] }, E.surface_lift)
  if table_cell == nil then
    table_cell = E.place_any(E.near(E.cy, E.cx), 'table_wood_large_nw_se',
      { surfaces[1], surfaces[2], surfaces[6] }, E.surface_lift)
  end
  if table_cell ~= nil then
    local r, c = table_cell.r, table_cell.c
    E.place(r, c - 1, 'castle_chair_carved_facing_se')
    E.place(r, c + 1, 'castle_chair_carved_facing_sw')
    E.place(r + 1, c, 'castle_chair_carved_facing_ne')
  end
  E.place_any(E.near(y1 - 1, x0 + 1), 'castle_sideboard_facing_se')
  E.place_any(E.near(y1 - 1, x1 - 1), 'castle_chest_of_drawers_facing_sw')
  E.place_any(E.near(y0 + 1, x1 - 1), 'castle_statue_bust_facing_sw')
  E.wall_put('ne', y0, E.cx, 'fireplace_stone_nw_se')
  E.rug(E.cy, E.cx, 'castle_rug_medallion_hall_nw_se')
  local hang = E.wall_list('ne', { 'painting', 'tapestry', 'curtain', 'mirror', 'shield' })
  local light = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local hang_nw = E.wall_list('nw', { 'painting', 'tapestry', 'curtain', 'mirror', 'shield' })
  local light_nw = E.wall_list('nw', { 'sconce', 'lantern', 'torch' })
  E.dress_wall('ne', nil, hang, light, 5, 2)
  E.dress_wall('nw', nil, hang_nw, light_nw, 5, 1)
end

local function layout_tower(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  E.place(E.cy, E.cx, 'platform_height_32')
  for i = 0, 3 do
    local r = E.cy + (i == 0 and -2 or i == 1 and 2 or 0)
    local c = E.cx + (i == 2 and -2 or i == 3 and 2 or 0)
    E.place(r, c, (i % 2 == 0) and 'railing_stone_edge_ne' or 'railing_stone_edge_sw')
  end
  E.place_any(E.near(y0 + 1, E.cx), 'stairs_up_ne_rise_48')
  E.place_any(E.near(y1 - 1, E.cx), 'stairs_up_ne_rise_32')
  E.place_any(E.near(E.cy, x0 + 1), 'bridge_stone_nw_se')
  E.place_any(E.near(E.cy, x1 - 1), 'bridge_stone_ne_sw')
  E.fill_side('left', { 'column_round', 'brazier_tripod' }, 3, 1, 3)
  E.fill_side('right', { 'column_fluted', 'brazier_round' }, 3, 2, 3)
  local hang = E.wall_list('ne', { 'banner', 'banner_torn', 'shield', 'tapestry' })
  local light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local hang_nw = E.wall_list('nw', { 'banner', 'banner_torn', 'shield', 'tapestry' })
  local light_nw = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', nil, hang, light, 5, 2)
  E.dress_wall('nw', nil, hang_nw, light_nw, 5, 1)
end

M.village = layout_village
M.farm = layout_farm
M.river = layout_river
M.mountain = layout_mountain
M.shrine = layout_shrine
M.ruins = layout_ruins
M.traps = layout_traps
M.alchemist = layout_alchemist
M.workshop = layout_workshop
M.tavern = layout_tavern
M.study = layout_study
M.tower = layout_tower

return M
