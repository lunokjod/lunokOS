local kRole = require('roles')
local extra_layouts = require('layouts_extra')
local npcs = require('npcs')

local M = {}

local function layout_castle(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local aisle = E.cx
  local throne = E.place_any(E.row_order(y0, aisle), 'throne_gothic_sw')
  if throne ~= nil then aisle = throne.c end
  local runner = 'castle_rug_heraldic_runner_ne_sw'
  if E.role.rugs ~= nil then
    for i = 1, #E.role.rugs do
      local name = E.role.rugs[i]
      if name:find('_runner_ne_sw', 1, true) then runner = name; break end
    end
  end
  for r = y0 + 1, y1 - 1 do E.rug(r, aisle, runner) end
  local off = (w >= 13) and 4 or 3
  local n = 0
  for r = y0 + 2, y1 - 2, 2 do
    n = n + 1
    local name = (n % 2 == 0) and 'column_fluted' or 'column_round'
    E.place(r, aisle - off, name)
    E.place(r, aisle + off, name)
  end
  local lamp_off = off - 1
  local m = 0
  for r = y0 + 3, y1 - 2, 2 do
    m = m + 1
    local name = (m % 2 == 0) and 'castle_floor_candelabra_three_ne_sw'
      or 'castle_floor_braziers_ornate_ne_sw'
    E.place(r, aisle - lamp_off, name)
    E.place(r, aisle + lamp_off, name)
  end
  E.place(y0, aisle - off - 2, 'castle_statue_king_facing_se')
  E.place(y0, aisle + off + 2, 'castle_statue_queen_facing_sw')
  E.place(y1, x0 + 2, 'castle_statue_knight_facing_se')
  E.place(y1, x1 - 2, 'castle_statue_knight_facing_sw')
  E.place(y0, aisle - 2, 'castle_floor_braziers_ornate_nw_se')
  E.place(y0, aisle + 2, 'castle_floor_braziers_ornate_ne_sw')
  E.wall_put('ne', y0, x0 + 2, 'fireplace_stone_nw_se')
  E.wall_put('ne', y0, x1 - 2, 'fireplace_stone_nw_se')
  E.wall_put('nw', y0 + 4, x0, 'fireplace_stone_ne_sw')
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'shield', 'crossed_halberds' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'curtain', 'mirror', 'shield' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'tapestry_lion_nw_se', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'tapestry_lion_ne_sw', nw_hang, nw_light, 5, 2)
  if w >= 12 and h >= 10 then
    E.rug(y0 + 1, aisle, runner)
  end
end

local function layout_corridor(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local horiz = w >= h
  local lane_r, lane_c = E.cy, E.cx
  for i = 1, #E.portals do
    local p = E.portals[i]
    if p.kind == 'door' then
      if horiz then lane_r = p.foot_r else lane_c = p.foot_c end
      break
    end
  end
  local n = 0
  if horiz then
    for c = x0, x1 do E.rug(lane_r, c, 'rug_striped_nw_se_10') end
    for c = x0 + 1, x1 - 1, 2 do
      n = n + 1
      local name = (n % 2 == 0) and 'column_fluted' or 'column_round'
      E.place(y0, c, name)
      E.place(y1, c, name)
    end
    local hang = E.wall_list('ne', { 'banner', 'tapestry', 'chain_hanging', 'skull_trophy' })
    local light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
    E.dress_wall('ne', nil, hang, light, 6, 2)
    local hang_nw = E.wall_list('nw', { 'banner', 'tapestry', 'chain_hanging', 'skull_trophy' })
    local light_nw = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
    E.dress_wall('nw', nil, hang_nw, light_nw, 6, 1)
    local b = 0
    for c = x0 + 2, x1 - 2, 4 do
      b = b + 1
      E.place((b % 2 == 0) and y0 or y1, c, 'brazier_tripod')
    end
    for c = x0 + 2, x1 - 2, 5 do
      local clutter = E.pick({ 'skull', 'bones_pile', 'rock_rubble_02' })
      E.place(y0, c, clutter)
      E.place(y1, c, clutter)
    end
  else
    for r = y0, y1 do E.rug(r, lane_c, 'rug_striped_ne_sw_10') end
    for r = y0 + 1, y1 - 1, 2 do
      n = n + 1
      local name = (n % 2 == 0) and 'column_fluted' or 'column_round'
      E.place(r, x0, name)
      E.place(r, x1, name)
    end
    local hang = E.wall_list('nw', { 'banner', 'tapestry', 'chain_hanging', 'skull_trophy' })
    local light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
    E.dress_wall('nw', nil, hang, light, 6, 2)
    local hang_ne = E.wall_list('ne', { 'banner', 'tapestry', 'chain_hanging', 'skull_trophy' })
    local light_ne = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
    E.dress_wall('ne', nil, hang_ne, light_ne, 6, 1)
    local b = 0
    for r = y0 + 2, y1 - 2, 4 do
      b = b + 1
      E.place(r, (b % 2 == 0) and x0 or x1, 'brazier_tripod')
    end
    for r = y0 + 2, y1 - 2, 5 do
      local clutter = E.pick({ 'skull', 'bones_pile', 'rock_rubble_02' })
      E.place(r, x0, clutter)
      E.place(r, x1, clutter)
    end
  end
end

local function layout_dining(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local len = w - 2
  if len > 4 then len = 4 end
  if len < 2 then len = 2 end
  if len > w then len = w end
  local rows
  if h >= 10 then rows = { y0 + 2, y0 + 5, y0 + 8 }
  elseif h >= 7 then rows = { y0 + 2, y0 + 5 }
  elseif h >= 5 then rows = { y0 + 2 }
  else rows = { y0 + 1 } end
  local function find_run(r)
    local best, best_dist = nil, nil
    for c = x0 + 1, x1 - len do
      local ok = true
      for k = 0, len - 1 do
        if E.free_cell(r, c + k) == nil then ok = false; break end
      end
      if ok then
        local center = c + (len - 1) / 2
        local dist = math.abs(center - E.cx)
        if best == nil or dist < best_dist then best, best_dist = c, dist end
      end
    end
    return best
  end
  local function surface_for(k, n)
    if k == 0 then return { 'castle_table_roast_nw_se', 'castle_table_goblet' } end
    if k == n - 1 then return { 'castle_table_bread_nw_se', 'castle_table_cheese_nw_se' } end
    if k == n - 2 then return { 'castle_table_fruit_basket', 'castle_table_goblet' } end
    return { 'castle_table_candelabra_nw_se', 'castle_table_goblet' }
  end
  for ri = 1, #rows do
    local r = rows[ri]
    if r >= y0 and r <= y1 then
      local start_c = find_run(r)
      if start_c ~= nil then
        for k = 0, len - 1 do
          local c = start_c + k
          if E.place(r, c, 'table_wood_long_nw_se', surface_for(k, len), E.surface_lift) then
            if r - 1 >= y0 then E.place(r - 1, c, 'castle_chair_highback_facing_sw') end
            if r + 1 <= y1 then E.place(r + 1, c, 'castle_chair_highback_facing_ne') end
          end
        end
      end
    end
  end
  E.fill_side('left', { 'castle_sideboard_facing_se', 'castle_display_cabinet_facing_se',
                        'castle_armoire_facing_se' }, 3, 1, 2)
  E.fill_side('top', { 'castle_sideboard_facing_sw', 'shelf_stocked_nw_se' }, 3, 2, 2)
  E.fill_side('bottom', { 'barrel_stack', 'crate_stack', 'barrel_single', 'crate_single' }, 4, 1, 2)
  E.fill_side('right', { 'crate_stack', 'barrel_stack' }, 4, 2, 1)
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'curtain' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'curtain' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'fireplace_stone_nw_se', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'tapestry_lion_ne_sw', nw_hang, nw_light, 5, 2)
end

local function layout_kitchen(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local work_surface = { 'mortar_pestle_ne_sw', 'sack_small', 'castle_table_spice_jar',
                         'castle_table_bread_nw_se', 'basket_fruit' }
  local bench = E.place_any(E.row_order(y0, E.cx), 'workbench_nw_se', work_surface, E.surface_lift)
  if bench == nil then
    bench = E.place_any(E.near(E.cx, E.cy), 'workbench_nw_se', work_surface, E.surface_lift)
  end
  E.fill_side('top', { 'shelf_stocked_nw_se', 'shelf_empty_nw_se',
                       'castle_linen_cupboard_facing_sw' }, 2, 1, 3)
  E.fill_side('left', { 'castle_linen_cupboard_facing_se', 'castle_sideboard_facing_se',
                        'cabinet_ne_sw' }, 2, 1, 3)
  E.fill_side('bottom', { 'barrel_stack', 'crate_stack', 'barrel_single', 'crate_single',
                          'boxes_stack' }, 2, 1, 4)
  E.fill_side('right', { 'barrel_single', 'crate_single', 'pot_stone', 'grindstone_ne_sw',
                         'trough_wood_ne_sw', 'handcart_ne_sw', 'spinning_wheel_ne_sw' }, 2, 2, 3)
  local clutter = { 'sack_small', 'basket_fruit', 'mortar_pestle_ne_sw' }
  local placed = 0
  for _, cell in ipairs(E.near(y0 + 1, E.cx)) do
    if placed >= 3 then break end
    if E.place(cell.r, cell.c, clutter[(placed % #clutter) + 1]) then placed = placed + 1 end
  end
  E.rug(E.cy, E.cx, 'rug_straw_nw_se')
  E.rug(E.cy, E.cx - 1, 'rug_straw_nw_se')
  local ne_hang = E.wall_list('ne', { 'banner_torn', 'tapestry' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'banner_torn', 'tapestry' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'fireplace_stone_nw_se', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'banner_torn_ne_sw', nw_hang, nw_light, 5, 2)
end

local function layout_bedroom(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local beds = {}
  local max_beds = math.max(1, math.min(4, math.floor(w * h / 30) + 1))
  local function beds_on(side, name)
    local cells = E.side_cells(side)
    for i = 2, #cells, 3 do
      if #beds >= max_beds then break end
      local cell = cells[i]
      if E.place(cell.r, cell.c, name) then
        beds[#beds + 1] = { r = cell.r, c = cell.c, side = side }
      end
    end
  end
  beds_on('top', 'castle_bed_four_poster_facing_sw')
  beds_on('left', 'castle_bed_four_poster_facing_se')
  E.fill_side('top', { 'castle_wardrobe_facing_sw', 'castle_armoire_facing_sw',
                       'castle_chest_of_drawers_facing_sw', 'castle_linen_cupboard_facing_sw' },
              2, 1, 2)
  E.fill_side('left', { 'castle_wardrobe_facing_se', 'castle_armoire_facing_se',
                        'castle_chest_of_drawers_facing_se', 'castle_linen_cupboard_facing_se' },
              2, 1, 2)
  for i = 1, #beds do
    local b = beds[i]
    local cells
    if b.side == 'top' then
      cells = { { r = b.r, c = b.c + 1 }, { r = b.r, c = b.c - 1 } }
    else
      cells = { { r = b.r + 1, c = b.c }, { r = b.r - 1, c = b.c } }
    end
    E.place_any(cells, 'table_wood_small_nw_se',
      { 'candlestick_hand', 'book_open_ne_sw', 'castle_table_perfume' }, E.surface_lift)
  end
  if w >= 5 and h >= 5 then
    E.rug(E.cy, E.cx, E.pick({ 'castle_rug_round_royal', 'castle_rug_round_rosette',
                               'castle_rug_round_sun' }))
  end
  for i = 1, #beds do
    local b = beds[i]
    if b.side == 'top' then
      E.wall_put('ne', b.r, b.c, 'castle_curtain_closed_facing_sw')
    else
      E.wall_put('nw', b.r, b.c, 'castle_curtain_closed_facing_se')
    end
  end
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'mirror', 'curtain' })
  local ne_light = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'mirror', 'curtain' })
  local nw_light = E.wall_list('nw', { 'sconce', 'lantern', 'torch' })
  E.dress_wall('ne', 'tapestry_lion_nw_se', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'tapestry_lion_ne_sw', nw_hang, nw_light, 5, 2)
end

local function layout_barracks(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local beds = {}
  local max_beds = math.max(2, math.min(4, math.floor(w * h / 35) + 1))
  local function beds_on(side, name)
    local cells = E.side_cells(side)
    for i = 1, #cells, 3 do
      if #beds >= max_beds then break end
      local cell = cells[i]
      if E.place(cell.r, cell.c, name) then beds[#beds + 1] = cell end
    end
  end
  beds_on('top', 'bed_wood_ne_sw')
  beds_on('left', 'bed_wood_nw_se')
  local table_cell = E.place_any(E.row_order(y0, E.cx), 'table_wood_large_nw_se',
    { 'map_unrolled_nw_se', 'dice_pair', 'coins_pile', 'tankard_wood' }, E.surface_lift)
  if table_cell ~= nil then
    local r, c = table_cell.r, table_cell.c
    local stools = { { r = r, c = c - 1 }, { r = r, c = c + 1 }, { r = r + 1, c = c } }
    local n = 0
    for i = 1, #stools do
      if n >= 2 then break end
      if E.place(stools[i].r, stools[i].c, 'stool_wood') then n = n + 1 end
    end
  end
  E.fill_side('top', { 'polearm_rack_nw_se', 'shield_rack_nw_se', 'spear_rack_nw_se',
                       'armor_stand_sw', 'training_dummy_sw', 'target_archery_sw' }, 2, 2, 4)
  E.fill_side('left', { 'armor_stand_se', 'training_dummy_se',
                        'castle_display_cabinet_facing_se' }, 2, 1, 3)
  E.fill_side('bottom', { 'crate_stack', 'barrel_stack', 'chest_closed_ne_sw', 'boxes_stack' },
              3, 1, 2)
  E.fill_side('right', { 'barrel_stack', 'crate_stack' }, 3, 2, 2)
  if w >= 5 and h >= 5 then E.rug(E.cy, E.cx, 'rug_striped_ne_sw_10') end
  local ne_hang = E.wall_list('ne', { 'banner', 'shield', 'crossed_halberds', 'skull_trophy' })
  local ne_light = E.wall_list('ne', { 'torch', 'lantern', 'sconce' })
  local nw_hang = E.wall_list('nw', { 'banner', 'shield', 'crossed_halberds', 'skull_trophy' })
  local nw_light = E.wall_list('nw', { 'torch', 'lantern', 'sconce' })
  E.dress_wall('ne', 'banner_heraldic_nw_se', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'banner_heraldic_ne_sw', nw_hang, nw_light, 5, 2)
end

local function layout_armory(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local table_cell = E.place_any(E.row_order(y0, E.cx), 'table_wood_large_nw_se',
    { 'coins_pile', 'dice_pair', 'ingots_stack', 'castle_table_jewel_box_nw_se' }, E.surface_lift)
  E.fill_side('top', { 'polearm_rack_nw_se', 'shield_rack_nw_se', 'spear_rack_nw_se',
                       'armor_stand_sw', 'target_archery_sw' }, 2, 1, 5)
  E.fill_side('left', { 'armor_stand_se', 'castle_display_cabinet_facing_se',
                        'castle_chest_of_drawers_facing_se', 'training_dummy_se' }, 2, 1, 4)
  E.fill_side('bottom', { 'chest_closed_ne_sw', 'crate_stack', 'boxes_stack', 'barrel_stack' },
              3, 1, 2)
  E.fill_side('right', { 'crate_stack', 'chest_closed_ne_sw' }, 3, 2, 2)
  local clutter = { 'ingots_stack', 'coins_pile', 'dice_pair' }
  if table_cell ~= nil then
    local n = 0
    for _, cell in ipairs(E.near(table_cell.r, table_cell.c)) do
      if n >= 2 then break end
      if E.place(cell.r, cell.c, clutter[(n % #clutter) + 1]) then n = n + 1 end
    end
  end
  if w >= 5 and h >= 5 then E.rug(E.cy, E.cx, 'rug_striped_ne_sw_10') end
  local ne_hang = E.wall_list('ne', { 'shield', 'crossed_halberds', 'swords_crossed', 'banner', 'skull_trophy' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'shield', 'crossed_halberds', 'swords_crossed', 'banner', 'skull_trophy' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'shield_heraldic_nw_se', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'shield_heraldic_ne_sw', nw_hang, nw_light, 5, 2)
end

local function layout_forge(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local forge = E.place_any(E.row_order(y0, E.cx - 2), 'forge_stone_sw')
  if forge ~= nil then
    local fr, fc = forge.r, forge.c
    E.place_any({ { r = fr, c = fc + 1 }, { r = fr, c = fc - 1 }, { r = fr + 1, c = fc } }, 'bellows_ne_sw')
    E.place_any({ { r = fr, c = fc + 2 }, { r = fr, c = fc - 2 }, { r = fr + 1, c = fc + 1 } }, 'trough_wood_ne_sw')
    E.place_any({ { r = fr + 1, c = fc - 1 }, { r = fr + 1, c = fc + 1 }, { r = fr, c = fc - 2 } }, 'anvil_ne_sw')
    E.place_any({ { r = fr + 1, c = fc }, { r = fr + 1, c = fc + 1 }, { r = fr + 1, c = fc - 1 } }, 'pot_stone')
  end
  local bench = E.place_any(E.row_order(y0, E.cx + 2), 'workbench_nw_se',
    { 'ingots_stack', 'balance_scale_nw_se', 'mortar_pestle_ne_sw',
      'castle_table_candelabra_nw_se' }, E.surface_lift)
  if bench == nil then
    bench = E.place_any(E.near(E.cx, E.cy), 'workbench_nw_se',
      { 'ingots_stack', 'balance_scale_nw_se', 'mortar_pestle_ne_sw' }, E.surface_lift)
  end
  E.fill_side('left', { 'barrel_stack', 'crate_stack', 'handcart_ne_sw', 'grindstone_ne_sw',
                        'boxes_stack', 'barrel_single' }, 2, 1, 4)
  E.fill_side('bottom', { 'barrel_stack', 'crate_stack', 'boxes_stack', 'crate_single' },
              3, 1, 2)
  E.fill_side('right', { 'barrel_single', 'crate_single', 'pot_stone' }, 3, 2, 2)
  local clutter = { 'ingots_stack', 'sack_small', 'basket_fruit', 'mortar_pestle_ne_sw' }
  local placed = 0
  for _, cell in ipairs(E.near(E.cx, E.cy)) do
    if placed >= 3 then break end
    if E.place(cell.r, cell.c, clutter[(placed % #clutter) + 1]) then placed = placed + 1 end
  end
  E.rug(E.cy, E.cx, 'rug_straw_nw_se')
  local ne_hang = E.wall_list('ne', { 'swords_crossed', 'skull_trophy', 'fireplace', 'banner_torn' })
  local ne_light = E.wall_list('ne', { 'torch_iron', 'sconce_iron', 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'swords_crossed', 'skull_trophy', 'fireplace', 'banner_torn' })
  local nw_light = E.wall_list('nw', { 'torch_iron', 'sconce_iron', 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'swords_crossed_nw_se', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'swords_crossed_ne_sw', nw_hang, nw_light, 5, 2)
end

local function layout_prison(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local want = 2 + E.rnd(2)
  local made = 0
  local cells = {}
  for r = y0 + 1, y1 - 1 do
    if made >= want then break end
    if E.jail_cell(r, x0) then cells[#cells + 1] = { r = r, c = x0 }; made = made + 1 end
  end
  if made < want then
    for c = x0 + 1, x1 - 1 do
      if made >= want then break end
      if E.jail_cell(y0, c) then cells[#cells + 1] = { r = y0, c = c }; made = made + 1 end
    end
  end
  E.place_any(E.row_order(y0, E.cx), 'table_wood_small_nw_se',
    { 'keys_ring', 'scroll_rolled', 'skull' }, E.surface_lift)
  E.place_any(E.row_order(y0, x0 + 2), 'torture_rack_nw_se')
  E.fill_side('bottom', { 'iron_maiden', 'cage_prison_round', 'pillory_nw_se',
                          'torture_rack_nw_se' }, 3, 1, 3)
  E.fill_side('right', { 'cage_prison_round', 'iron_maiden' }, 3, 2, 2)
  E.fill_side('top', { 'skull', 'bones_pile' }, 4, 2, 3)
  for i = 1, #cells do
    local cell = cells[i]
    E.place(cell.r + 1, cell.c + 1, E.pick({ 'skull', 'bones_pile' }))
  end
  E.rug(E.cy, E.cx, 'rug_straw_nw_se')
  local ne_hang = E.wall_list('ne', { 'manacle', 'shackle', 'chain_hanging', 'cage_hanging',
                                      'skull_trophy', 'banner_torn' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'manacle', 'shackle', 'chain_hanging', 'cage_hanging',
                                      'skull_trophy', 'banner_torn' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'cage_hanging', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'skull_trophy_ne_sw', nw_hang, nw_light, 5, 2)
end

local function layout_chapel(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local altar = E.place_any(E.row_order(y0, E.cx), 'altar_candles_nw_se',
    { 'book_open_ne_sw', 'goblet_ornate', 'castle_table_urn',
      'castle_table_candelabra_nw_se' }, E.altar_lift)
  local aisle = E.cx
  if altar ~= nil then aisle = altar.c end
  local runner = 'rug_checker_ne_sw_10'
  if E.role.rugs ~= nil then
    for i = 1, #E.role.rugs do
      local name = E.role.rugs[i]
      if name:find('_runner_ne_sw', 1, true) then runner = name; break end
    end
  end
  for r = y0 + 1, y1 - 1 do E.rug(r, aisle, runner) end
  if w >= 9 then
    local off = (w >= 11) and 4 or 3
    for r = y0 + 2, y1 - 1, 3 do
      E.place(r, aisle - off, 'column_fluted')
      E.place(r, aisle + off, 'column_round')
    end
  end
  local pew_step = (w >= 7) and 2 or 1
  for r = y0 + 2, y1 - 1, 2 do
    for c = x0, aisle - 1, pew_step do E.place(r, c, 'kneeler_chapel_se') end
    for c = x1, aisle + 1, -pew_step do E.place(r, c, 'kneeler_chapel_sw') end
  end
  E.place_any({ { r = y0 + 1, c = aisle + 2 }, { r = y0 + 1, c = aisle - 2 },
                { r = y0 + 1, c = aisle + 1 } }, 'lectern_open_book_sw')
  E.place_any({ { r = y0 + 1, c = aisle - 2 }, { r = y0 + 1, c = aisle + 2 } }, 'brazier_round')
  E.place_any({ { r = y0, c = aisle - 3 }, { r = y0, c = aisle + 3 },
                { r = y0 + 1, c = aisle - 3 } }, 'castle_statue_saint_facing_se')
  E.place_any({ { r = y0, c = aisle + 3 }, { r = y0, c = aisle - 3 },
                { r = y0 + 1, c = aisle + 3 } }, 'castle_statue_saint_facing_sw')
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'curtain', 'skull_trophy' })
  local ne_light = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'curtain', 'skull_trophy' })
  local nw_light = E.wall_list('nw', { 'sconce', 'lantern', 'torch' })
  E.dress_wall('ne', 'tapestry_lion_nw_se', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'tapestry_lion_ne_sw', nw_hang, nw_light, 5, 2)
end

local function layout_library(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  E.fill_side('top', { 'bookcase_filled_nw_se', 'castle_bookcase_carved_facing_sw' }, 1, 1, 6)
  E.fill_side('left', { 'bookcase_filled_ne_sw', 'castle_bookcase_carved_facing_se' }, 1, 1, 6)
  E.fill_side('bottom', { 'castle_bookcase_carved_facing_ne' }, 2, 2, 3)
  E.fill_side('right', { 'castle_bookcase_carved_facing_nw' }, 2, 2, 2)
  local surfaces = { 'inkwell_quill', 'hourglass_wood', 'castle_table_book_illuminated_nw_se',
                     'book_open_ne_sw', 'scroll_rolled' }
  local t = E.place(E.cy, E.cx, 'table_wood_long_nw_se', surfaces, E.surface_lift)
  if t then
    E.place(E.cy, E.cx - 1, 'chair_wood_se')
    E.place(E.cy, E.cx + 1, 'chair_wood_se')
    E.place(E.cy - 1, E.cx, 'chair_wood_se')
    E.place(E.cy + 1, E.cx, 'chair_wood_se')
  end
  if w >= 9 and h >= 7 then
    E.place(E.cy, E.cx + 3, 'table_wood_small_nw_se', surfaces, E.surface_lift)
    E.place(E.cy - 1, E.cx + 3, 'chair_wood_se')
    E.place(E.cy + 1, E.cx + 3, 'chair_wood_se')
  end
  local placed = 0
  for _, cell in ipairs(E.near(E.cy, E.cx)) do
    if placed >= 3 then break end
    if E.place(cell.r, cell.c, E.pick({ 'books_stack', 'scroll_rolled' })) then
      placed = placed + 1
    end
  end
  E.rug(E.cy, E.cx, 'castle_rug_medallion_hall_nw_se')
  local ne_hang = E.wall_list('ne', { 'tapestry', 'painting', 'curtain', 'mirror', 'banner' })
  local ne_light = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'painting', 'curtain', 'mirror', 'banner' })
  local nw_light = E.wall_list('nw', { 'sconce', 'lantern', 'torch' })
  E.dress_wall('ne', 'castle_painting_still_life_facing_sw', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'castle_tapestry_lion_facing_se', nw_hang, nw_light, 5, 2)
end

local function layout_catacombs(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local rows = {}
  local step = (h >= 9) and 2 or 3
  for r = y0 + 2, y1 - 2, step do rows[#rows + 1] = r end
  if #rows == 0 then rows[1] = E.cy end
  local off = (w >= 10) and 3 or 2
  for i = 1, #rows do
    local r = rows[i]
    local name = (i % 2 == 0) and 'column_round' or 'column_fluted'
    E.place(r, E.cx - off, name)
    E.place(r, E.cx + off, name)
  end
  for i = 1, #rows do
    local r = rows[i]
    local c = (i % 2 == 0) and (E.cx - 1) or (E.cx + 1)
    E.place(r, c, (i % 2 == 0) and 'brazier_tripod' or 'brazier_round')
  end
  local n = 0
  for c = x0 + 1, x1 - 1, 2 do
    n = n + 1
    local name = (n % 2 == 0) and 'sarcophagus_effigy_ne_sw'
      or E.pick({ 'coffin_closed_ne_sw', 'sarcophagus_effigy_ne_sw' })
    E.place(y0, c, name)
  end
  E.fill_side('left', { 'coffin_closed_ne_sw', 'sarcophagus_effigy_ne_sw' }, 4, 2, 2)
  local torture = { 'cage_prison_round', 'iron_maiden', 'pillory_nw_se', 'torture_rack_nw_se' }
  local corners = { { r = y0 + 1, c = x0 + 1 }, { r = y0 + 1, c = x1 - 1 },
                    { r = y1 - 1, c = x0 + 1 }, { r = y1 - 1, c = x1 - 1 } }
  for i = 1, #corners do
    if E.rnd(100) < 60 then E.place(corners[i].r, corners[i].c, E.pick(torture)) end
  end
  local clutter = { 'skull', 'bones_pile', 'rock_rubble_01', 'skull', 'bones_pile' }
  local placed = 0
  for _, cell in ipairs(E.near(E.cy, E.cx)) do
    if placed >= 5 then break end
    if E.rnd(100) < 45 and E.place(cell.r, cell.c, E.pick(clutter)) then
      placed = placed + 1
    end
  end
  E.rug(E.cy, E.cx, 'rug_straw_nw_se')
  local ne_hang = E.wall_list('ne', { 'skull_trophy', 'chain_hanging', 'cage_hanging', 'banner_torn' })
  local ne_light = E.wall_list('ne', { 'torch_iron_unlit', 'torch_wood_unlit', 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'skull_trophy', 'chain_hanging', 'cage_hanging', 'banner_torn' })
  local nw_light = E.wall_list('nw', { 'torch_iron_unlit', 'torch_wood_unlit', 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'skull_trophy_nw_se', ne_hang, ne_light, 4, 2)
  E.dress_wall('nw', 'skull_trophy_ne_sw', nw_hang, nw_light, 4, 2)
end

local function layout_open(E)
  local role = E.role
  local tree_pool, mid_pool
  if role == kRole.garden then
    tree_pool = { 'tree_oak_01', 'tree_pine_01', 'bush_01', 'bush_02', 'bush_03', 'bush_04', 'bush_05',
                  'village_hay_bale_ne_sw', 'village_hay_bale_nw_se' }
    mid_pool = { 'rock_boulder_02', 'rock_boulder_06', 'rock_rubble_02', 'bush_03', 'bush_04' }
  elseif role == kRole.forest_deep then
    tree_pool = { 'tree_oak_01', 'tree_pine_01', 'tree_dead_01', 'tree_dead_02',
                  'tree_stump_01', 'bush_01', 'bush_02' }
    mid_pool = { 'rock_boulder_02', 'bush_03', 'rock_rubble_03', 'skull', 'bones_pile', 'rubble_pile' }
  else
    tree_pool = { 'tree_oak_01', 'tree_pine_01', 'tree_dead_01', 'tree_stump_01',
                  'bush_01', 'bush_02', 'bush_04' }
    mid_pool = { 'bush_03', 'bush_05', 'rock_boulder_01', 'rock_boulder_03', 'rock_rubble_02' }
  end
  local outer, outer_seen = {}, {}
  local sides = { 'top', 'bottom', 'left', 'right' }
  for s = 1, #sides do
    local cells = E.side_cells(sides[s])
    for i = 1, #cells do
      local cell = cells[i]
      local idx = E.index_of(cell.r, cell.c)
      if not outer_seen[idx] then
        outer_seen[idx] = true
        outer[#outer + 1] = cell
      end
    end
  end
  local inner = {}
  for _, cell in ipairs(E.ring_cells(1)) do
    if E.floor_at[E.index_of(cell.r, cell.c)] ~= nil then inner[#inner + 1] = cell end
  end
  local want = math.max(4, math.floor(#outer * 0.55))
  local placed = 0
  for i = 1, #outer do
    if placed >= want then break end
    local cell = outer[i]
    if E.rnd(100) < 65 then
      if E.place(cell.r, cell.c, E.pick(tree_pool)) then placed = placed + 1 end
    end
  end
  for i = 1, #inner do
    local cell = inner[i]
    if E.rnd(100) < 25 then E.place(cell.r, cell.c, E.pick(mid_pool)) end
  end
  if role.feature ~= nil then
    local cells = { { r = E.cy, c = E.cx } }
    for _, cell in ipairs(E.near(E.cy, E.cx)) do cells[#cells + 1] = cell end
    E.place_any(cells, role.feature.prop)
  end
  E.place_any(E.near(E.cy, E.cx), E.pick({ 'skull', 'bones_pile' }))
end

local function layout_castle_feast(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local aisle = E.cx
  local runner = 'castle_rug_fleur_de_lis_runner_ne_sw'
  if E.role.rugs ~= nil then
    for i = 1, #E.role.rugs do
      local name = E.role.rugs[i]
      if name:find('_runner_ne_sw', 1, true) then runner = name; break end
    end
  end
  for r = y0 + 1, y1 - 1 do E.rug(r, aisle, runner) end
  local rows
  if h >= 10 then rows = { y0 + 2, y0 + 5, y0 + 8 }
  elseif h >= 7 then rows = { y0 + 2, y0 + 5 }
  elseif h >= 5 then rows = { y0 + 2 }
  else rows = { y0 + 1 } end
  local function surface_for(k, n)
    if k == 0 then return { 'castle_table_roast_nw_se', 'castle_table_goblet',
                            'castle_table_candelabra_nw_se' } end
    if k == n - 1 then return { 'castle_table_bread_nw_se', 'castle_table_cheese_nw_se',
                                'castle_table_goblet' } end
    if k == n - 2 then return { 'castle_table_fruit_basket', 'castle_table_silver_plate' } end
    return { 'castle_table_candelabra_nw_se', 'castle_table_goblet' }
  end
  local function run(r, c0, len)
    if len <= 0 then return end
    for k = 0, len - 1 do
      local c = c0 + k
      if E.place(r, c, 'table_wood_long_nw_se', surface_for(k, len), E.surface_lift) then
        if r - 1 >= y0 then E.place(r - 1, c, 'castle_chair_highback_facing_sw') end
        if r + 1 <= y1 then E.place(r + 1, c, 'castle_chair_highback_facing_ne') end
      end
    end
  end
  local left_avail = math.max(0, aisle - x0 - 1)
  local right_avail = math.max(0, x1 - aisle - 1)
  local left_len = math.min(3, left_avail)
  local right_len = math.min(3, right_avail)
  local left_start = x0 + 1 + math.floor((left_avail - left_len) / 2)
  local right_start = aisle + 1 + math.floor((right_avail - right_len) / 2)
  for ri = 1, #rows do
    local r = rows[ri]
    if r >= y0 and r <= y1 then
      if left_len > 0 then run(r, left_start, left_len) end
      if right_len > 0 then run(r, right_start, right_len) end
    end
  end
  E.fill_side('left', { 'castle_sideboard_facing_se', 'castle_display_cabinet_facing_se',
                        'castle_armoire_facing_se' }, 3, 1, 3)
  E.fill_side('top', { 'castle_sideboard_facing_sw', 'castle_display_cabinet_facing_sw' }, 3, 2, 2)
  E.fill_side('bottom', { 'barrel_stack', 'crate_stack', 'barrel_single' }, 4, 1, 2)
  E.fill_side('right', { 'crate_stack', 'barrel_stack' }, 4, 2, 1)
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'shield', 'crossed_halberds' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'curtain', 'shield' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'fireplace_stone_nw_se', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'tapestry_lion_ne_sw', nw_hang, nw_light, 5, 2)
end

local function layout_castle_chamber(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local surfaces = { 'candlestick_hand', 'book_open_ne_sw', 'castle_table_perfume',
                     'castle_table_flower_vase_roses', 'castle_table_sealed_letter_nw_se' }
  local beds = {}
  local function bed_at(c)
    local cell = E.place_any({ { r = y0, c = c }, { r = y0, c = c - 1 },
                               { r = y0, c = c + 1 } }, 'castle_bed_four_poster_facing_sw')
    if cell ~= nil then
      beds[#beds + 1] = cell
      E.place(cell.r, cell.c - 1, 'table_wood_small_nw_se', surfaces, E.surface_lift)
      E.place(cell.r, cell.c + 1, 'table_wood_small_nw_se', surfaces, E.surface_lift)
    end
  end
  if w >= 10 then
    bed_at(E.cx - 3)
    bed_at(E.cx + 3)
  else
    bed_at(E.cx - 2)
    bed_at(E.cx + 2)
  end
  E.fill_side('left', { 'castle_gothic_wardrobe_facing_se', 'castle_wardrobe_facing_se',
                        'castle_armoire_facing_se', 'castle_chest_of_drawers_facing_se',
                        'castle_linen_cupboard_facing_se' }, 3, 1, 4)
  E.fill_side('bottom', { 'castle_chest_of_drawers_facing_ne', 'castle_armoire_facing_ne',
                          'castle_linen_cupboard_facing_ne' }, 4, 1, 2)
  E.fill_side('right', { 'castle_wardrobe_facing_nw', 'castle_armoire_facing_nw' }, 4, 2, 2)
  if w >= 5 and h >= 5 then
    E.rug(E.cy, E.cx, 'castle_rug_round_royal')
    for r = y0 + 1, y1 - 1 do E.rug(r, E.cx, 'castle_rug_vine_runner_ne_sw') end
  end
  for i = 1, #beds do
    E.wall_put('ne', beds[i].r, beds[i].c, 'castle_curtain_closed_facing_sw')
  end
  local center_ne = 'tapestry_lion_nw_se'
  if E.wall_put('ne', y0, E.cx, 'fireplace_stone_nw_se') then center_ne = nil end
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'mirror', 'curtain' })
  local ne_light = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'mirror', 'curtain' })
  local nw_light = E.wall_list('nw', { 'sconce', 'lantern', 'torch' })
  E.dress_wall('ne', center_ne, ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'tapestry_lion_ne_sw', nw_hang, nw_light, 5, 2)
end

local function layout_castle_treasury(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local table_surface = { 'castle_table_crown', 'castle_table_jewel_box_nw_se', 'coins_pile',
                          'ingots_stack', 'castle_table_goblet', 'castle_table_silver_plate' }
  local table_cell = E.place_any(E.row_order(y0, E.cx), 'table_wood_long_nw_se',
    table_surface, E.surface_lift)
  if table_cell ~= nil then
    local r, c = table_cell.r, table_cell.c
    E.place_any({ { r = r + 1, c = c - 2 }, { r = r + 1, c = c + 2 } }, 'armor_stand_sw')
    E.place_any({ { r = r + 1, c = c + 2 }, { r = r + 1, c = c - 2 } }, 'armor_stand_se')
  end
  E.fill_side('top', { 'castle_display_cabinet_facing_sw', 'castle_chest_of_drawers_facing_sw',
                       'castle_armoire_facing_sw' }, 2, 1, 4)
  E.fill_side('left', { 'castle_display_cabinet_facing_se', 'castle_chest_of_drawers_facing_se',
                        'castle_sideboard_facing_se' }, 2, 1, 4)
  E.fill_side('bottom', { 'chest_closed_ne_sw', 'chest_open_ne_sw' }, 2, 1, 4)
  E.fill_side('right', { 'chest_closed_ne_sw', 'chest_open_ne_sw' }, 2, 2, 3)
  E.place(y0 + 1, E.cx - 2, 'castle_statue_lion_facing_se')
  E.place(y0 + 1, E.cx + 2, 'castle_statue_lion_facing_sw')
  E.place(y1 - 1, E.cx - 2, 'brazier_round')
  E.place(y1 - 1, E.cx + 2, 'brazier_round')
  local clutter = { 'coins_pile', 'ingots_stack', 'castle_table_jewel_box_nw_se' }
  local placed = 0
  for _, cell in ipairs(E.near(E.cy, E.cx)) do
    if placed >= 3 then break end
    if E.place(cell.r, cell.c, clutter[(placed % #clutter) + 1]) then
      placed = placed + 1
    end
  end
  E.rug(E.cy, E.cx, 'castle_rug_geometric_hall_nw_se')
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'shield', 'crossed_halberds' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'shield', 'crossed_halberds' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'shield_heraldic_nw_se', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'shield_heraldic_ne_sw', nw_hang, nw_light, 5, 2)
end

local function layout_garden(E, formal)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local cx, cy = E.cx, E.cy
  local lawn = E.pick({ 'ground_grass_03', 'ground_grass_04', 'ground_grass_05', 'ground_grass_06' })
  local flowers = { 'ground_wildflowers_01', 'ground_wildflowers_02', 'ground_wildflowers_03' }
  local cobbles = { 'ground_cobblestone_01', 'ground_cobblestone_02',
                    'ground_cobblestone_03', 'ground_cobblestone_04' }
  local slabs = formal and { 'floor_slabs_02', 'floor_slabs_03' }
    or { 'floor_slabs_01', 'floor_slabs_02' }
  local crops = { 'ground_farmland_crops_ne_sw_01', 'ground_farmland_crops_ne_sw_02',
                  'ground_farmland_crops_nw_se_01', 'ground_farmland_crops_nw_se_02' }
  local plowed = { 'ground_farmland_plowed_ne_sw_01', 'ground_farmland_plowed_ne_sw_02',
                   'ground_farmland_plowed_nw_se_01', 'ground_farmland_plowed_nw_se_02' }

  local function floor_ok(r, c)
    if r < y0 or r > y1 or c < x0 or c > x1 then return false end
    return E.floor_at[E.index_of(r, c)] ~= nil
  end
  local function paint(r, c, name)
    if r < y0 or r > y1 or c < x0 or c > x1 then return end
    local idx = E.index_of(r, c)
    if E.floor_at[idx] ~= nil then E.floor_at[idx] = name end
  end
  local function variant(list, r, c)
    return list[((r * 3 + c * 5) % #list) + 1]
  end
  local function edge_cell(r, c)
    return floor_ok(r, c) and (not floor_ok(r - 1, c) or not floor_ok(r + 1, c) or
                               not floor_ok(r, c - 1) or not floor_ok(r, c + 1))
  end
  local function try_cells(cells, name)
    for i = 1, #cells do
      local cell = cells[i]
      if E.place(cell[1], cell[2], name) then return true end
    end
    return false
  end

  for r = y0, y1 do
    for c = x0, x1 do
      if floor_ok(r, c) then
        local name
        local dr, dc = math.abs(r - cy), math.abs(c - cx)
        if edge_cell(r, c) then
          name = variant(slabs, r, c)
        elseif r == cy or c == cx then
          name = variant(cobbles, r, c)
        elseif dr <= 1 and dc <= 1 then
          name = variant(cobbles, r, c)
        elseif dr == 1 or dc == 1 then
          name = variant(flowers, r, c)
        elseif dr >= 2 and dc >= 2 then
          if formal then
            if ((math.floor((dr - 2) / 2) + math.floor((dc - 2) / 2)) % 2) == 0 then
              name = variant(flowers, r, c)
            else
              name = lawn
            end
          else
            local k = math.floor((dr - 2) / 2) * 3 + math.floor((dc - 2) / 2)
            name = ((k % 2) == 0) and variant(crops, r, c) or variant(plowed, r, c)
          end
        else
          name = lawn
        end
        paint(r, c, name)
      end
    end
  end

  local feature = formal and 'well_stone_open' or 'well_stone_roof_ne_sw'
  if not E.place(cy, cx, feature) then E.place(cy, cx, 'castle_floor_basin') end

  if formal then
    local columns = { { cy - 2, cx - 2 }, { cy - 2, cx + 2 },
                      { cy + 2, cx - 2 }, { cy + 2, cx + 2 } }
    for i = 1, #columns do
      E.place(columns[i][1], columns[i][2], (i % 2 == 0) and 'column_fluted' or 'column_round')
    end
    try_cells({ { y0 + 2, x0 + 2 }, { y0 + 2, x0 + 3 }, { y0 + 3, x0 + 2 } },
              'castle_statue_king_facing_se')
    try_cells({ { y0 + 2, x1 - 2 }, { y0 + 2, x1 - 3 }, { y0 + 3, x1 - 2 } },
              'castle_statue_queen_facing_sw')
    try_cells({ { y1 - 2, x0 + 2 }, { y1 - 2, x0 + 3 }, { y1 - 3, x0 + 2 } },
              'castle_statue_lion_facing_se')
    try_cells({ { y1 - 2, x1 - 2 }, { y1 - 2, x1 - 3 }, { y1 - 3, x1 - 2 } },
              'castle_statue_lion_facing_sw')
    try_cells({ { y0 + 3, x1 - 3 }, { y1 - 3, x0 + 3 }, { y0 + 3, x0 + 3 } }, 'tree_oak_01')
    try_cells({ { y1 - 3, x1 - 3 }, { y1 - 3, x0 + 3 }, { y0 + 3, x1 - 3 } }, 'tree_oak_01')
    local bushes = { { cy - 3, cx - 3 }, { cy - 3, cx + 3 }, { cy + 3, cx - 3 }, { cy + 3, cx + 3 },
                     { cy - 3, cx - 2 }, { cy - 3, cx + 2 }, { cy + 3, cx - 2 }, { cy + 3, cx + 2 } }
    for i = 1, #bushes do
      E.place(bushes[i][1], bushes[i][2], 'bush_0' .. tostring((i % 5) + 1))
    end
    local benches = { { cy - 2, cx - 1 }, { cy - 2, cx + 1 },
                      { cy + 2, cx - 1 }, { cy + 2, cx + 1 } }
    for i = 1, #benches do
      E.place(benches[i][1], benches[i][2], (i % 2 == 0) and 'bench_wood_nw_se' or 'bench_wood_ne_sw')
    end
    local urns = { { cy - 1, cx - 2 }, { cy - 1, cx + 2 },
                   { cy + 1, cx - 2 }, { cy + 1, cx + 2 } }
    for i = 1, #urns do E.place(urns[i][1], urns[i][2], 'castle_floor_urn') end
  else
    local corners = { { y0 + 1, x0 + 1 }, { y0 + 1, x1 - 1 },
                      { y1 - 1, x0 + 1 }, { y1 - 1, x1 - 1 } }
    for i = 1, #corners do
      E.place(corners[i][1], corners[i][2], (i % 2 == 0) and 'column_fluted' or 'column_round')
    end
    local saints = { 'castle_statue_saint_facing_se', 'castle_statue_saint_facing_sw',
                     'castle_statue_saint_facing_ne', 'castle_statue_saint_facing_nw' }
    local spots = { { y0 + 2, x0 + 2 }, { y0 + 2, x1 - 2 },
                    { y1 - 2, x0 + 2 }, { y1 - 2, x1 - 2 } }
    for i = 1, #spots do
      try_cells({ spots[i], { spots[i][1], spots[i][2] - 1 }, { spots[i][1] + 1, spots[i][2] } }, saints[i])
    end
    try_cells({ { y0 + 3, x0 + 3 }, { y0 + 4, x0 + 3 }, { y0 + 3, x0 + 4 } }, 'tree_oak_01')
    try_cells({ { y0 + 3, x1 - 3 }, { y0 + 4, x1 - 3 }, { y0 + 3, x1 - 4 } }, 'tree_oak_01')
    try_cells({ { y1 - 3, x0 + 3 }, { y1 - 4, x0 + 3 }, { y1 - 3, x0 + 4 } }, 'tree_oak_01')
    try_cells({ { y1 - 3, x1 - 3 }, { y1 - 4, x1 - 3 }, { y1 - 3, x1 - 4 } }, 'tree_oak_01')
    local herb_spots = { { cy - 2, cx - 2 }, { cy - 2, cx + 2 }, { cy + 2, cx - 2 }, { cy + 2, cx + 2 },
                         { cy - 4, cx - 2 }, { cy - 4, cx + 2 }, { cy + 4, cx - 2 }, { cy + 4, cx + 2 } }
    for i = 1, #herb_spots do
      E.place(herb_spots[i][1], herb_spots[i][2], (i % 2 == 0) and 'bush_04' or 'bush_02')
    end
    local benches = { { cy - 2, cx - 1 }, { cy - 2, cx + 1 },
                      { cy + 2, cx - 1 }, { cy + 2, cx + 1 } }
    for i = 1, #benches do
      E.place(benches[i][1], benches[i][2], (i % 2 == 0) and 'bench_wood_nw_se' or 'bench_wood_ne_sw')
    end
    try_cells({ { y0 + 2, x1 - 2 }, { y1 - 2, x0 + 2 }, { y0 + 2, x0 + 2 } }, 'handcart_ne_sw')
    try_cells({ { y0 + 2, x1 - 2 }, { y1 - 2, x1 - 2 }, { y1 - 2, x0 + 2 } }, 'trough_wood_ne_sw')
    try_cells({ { y1 - 2, x1 - 2 }, { y0 + 2, x0 + 2 }, { y0 + 2, x1 - 2 } }, 'pot_stone')
    try_cells({ { y0 + 2, x1 - 3 }, { y1 - 2, x0 + 3 }, { cy - 1, cx + 2 } }, 'basket_fruit')
    try_cells({ { y0 + 2, x1 - 3 }, { y1 - 2, x0 + 3 }, { cy + 1, cx - 2 } }, 'sack_small')
  end

  local hangs_ne = E.wall_list('ne', formal and { 'painting', 'tapestry', 'banner' }
    or { 'tapestry', 'painting' })
  local hangs_nw = E.wall_list('nw', formal and { 'painting', 'tapestry', 'banner' }
    or { 'tapestry', 'painting' })
  local lights_ne = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local lights_nw = E.wall_list('nw', { 'sconce', 'lantern', 'torch' })
  E.dress_wall('ne', nil, hangs_ne, lights_ne, 6, 2)
  E.dress_wall('nw', nil, hangs_nw, lights_nw, 6, 1)
end

local function layout_castle_garden(E) layout_garden(E, true) end
local function layout_abbey_garden(E) layout_garden(E, false) end

local layouts = {
  castle = layout_castle,
  corridor = layout_corridor,
  dining = layout_dining,
  kitchen = layout_kitchen,
  bedroom = layout_bedroom,
  barracks = layout_barracks,
  armory = layout_armory,
  forge = layout_forge,
  prison = layout_prison,
  chapel = layout_chapel,
  library = layout_library,
  catacombs = layout_catacombs,
  castle_feast = layout_castle_feast,
  castle_guard = layout_barracks,
  castle_chapel = layout_chapel,
  castle_chamber = layout_castle_chamber,
  castle_treasury = layout_castle_treasury,
  castle_garden = layout_castle_garden,
  abbey_garden = layout_abbey_garden,
}
for name, fn in pairs(extra_layouts) do layouts[name] = fn end

local function shape_next(value)
  return (value * 1664525 + 1013904223) % 4294967296
end

local function shape_room(E)
  local room = E.room
  local role = E.role
  if room == nil or role == nil or E.floor_at == nil then return end
  local w, h = room.w, room.h
  if w < 3 or h < 3 then return end
  local x0, y0 = room.x, room.y
  local function inside(lr, lc)
    return lr >= 1 and lr <= h and lc >= 1 and lc <= w
  end
  local function idx_at(lr, lc)
    return E.index_of(y0 + lr - 1, x0 + lc - 1)
  end
  local keep = {}
  for lr = 1, h do
    for lc = 1, w do
      local idx = idx_at(lr, lc)
      if E.floor_at[idx] == nil or E.protected_cells[idx] or E.blocked[idx] or
         E.cell_obj[idx] ~= nil then
        for dr = -1, 1 do
          for dc = -1, 1 do
            if inside(lr + dr, lc + dc) then
              keep[idx_at(lr + dr, lc + dc)] = true
            end
          end
        end
      end
    end
  end
  local state = shape_next((room.seed or 1) + w * 131 + h * 977 +
    ((room.plan_id or 0) * 40503) % 4294967296)
  local function srnd(n)
    state = shape_next(state)
    return state % math.max(1, n)
  end
  local cap = math.max(1, math.floor(w * h * (role.open and 0.34 or 0.30)))
  local carve, count = {}, 0
  local function mark(lr, lc)
    if count >= cap or not inside(lr, lc) then return false end
    local idx = idx_at(lr, lc)
    if keep[idx] or carve[idx] then return false end
    if E.floor_at[idx] == nil or E.blocked[idx] or E.cell_obj[idx] ~= nil then return false end
    carve[idx] = true
    count = count + 1
    return true
  end
  local max_cw = math.max(1, math.min(4, math.floor((w - 1) / 3)))
  local max_ch = math.max(1, math.min(3, math.floor((h - 1) / 3)))
  local corners = { { 1, 1, 1, 1 }, { 1, w, 1, -1 }, { h, 1, -1, 1 }, { h, w, -1, -1 } }
  for i = #corners, 2, -1 do
    local j = srnd(i) + 1
    corners[i], corners[j] = corners[j], corners[i]
  end
  local ncorners = 1 + srnd(3)
  if w * h < 30 and ncorners > 2 then ncorners = 2 end
  for ci = 1, ncorners do
    local c = corners[ci]
    local cw, ch
    if ci == 1 then
      cw = math.max(1, max_cw - srnd(2))
      ch = math.max(1, max_ch - srnd(2))
    else
      cw = math.min(max_cw, 1 + srnd(2))
      ch = math.min(max_ch, 1 + srnd(2))
    end
    for dr = 0, ch - 1 do
      for dc = 0, cw - 1 do
        mark(c[1] + c[3] * dr, c[2] + c[4] * dc)
      end
    end
  end
  if role.open then
    local bays = 3 + srnd(3)
    for _ = 1, bays do
      local side = srnd(4)
      local span = (side < 2) and w or h
      local depth = 2 + srnd(2)
      local width = math.min(4, math.max(2, 2 + srnd(3)))
      if width > span - 2 then width = math.max(1, span - 2) end
      local start = 2 + srnd(math.max(1, span - width - 1))
      for d = 0, depth - 1 do
        for k = 0, width - 1 do
          if side == 0 then mark(1 + d, start + k)
          elseif side == 1 then mark(h - d, start + k)
          elseif side == 2 then mark(start + k, 1 + d)
          else mark(start + k, w - d) end
        end
      end
    end
    for lc = 1, w do
      if srnd(100) < 30 then mark(1, lc) end
      if srnd(100) < 30 then mark(h, lc) end
    end
    for lr = 1, h do
      if srnd(100) < 30 then mark(lr, 1) end
      if srnd(100) < 30 then mark(lr, w) end
    end
  end
  if role == kRole.corridor then
    local horiz = w >= h
    local lane = horiz and math.floor((h + 1) / 2) or math.floor((w + 1) / 2)
    for i = 1, #E.portals do
      local p = E.portals[i]
      if p.kind == 'door' then
        lane = horiz and (p.foot_r - y0 + 1) or (p.foot_c - x0 + 1)
        break
      end
    end
    local want = 1 + srnd(2)
    local made, tries = 0, 0
    while made < want and tries < 24 do
      tries = tries + 1
      local lr, lc
      if horiz then
        lr = (srnd(2) == 0) and 1 or h
        lc = 2 + srnd(math.max(1, w - 2))
      else
        lr = 2 + srnd(math.max(1, h - 2))
        lc = (srnd(2) == 0) and 1 or w
      end
      if (horiz and lr ~= lane) or ((not horiz) and lc ~= lane) then
        local before = count
        mark(lr, lc)
        if count > before then made = made + 1 end
      end
    end
  elseif w >= 5 and h >= 5 and srnd(2) == 0 then
    if srnd(2) == 0 then
      local max_nw = math.max(2, math.min(4, w - 2))
      local nw = 2 + srnd(max_nw - 1)
      local max_nd = math.max(1, math.min(2, math.floor(h / 4)))
      local nd = 1 + srnd(max_nd)
      local span = w - nw - 2
      local lc0 = 2 + ((span > 0) and srnd(span) or 0)
      for d = 0, nd - 1 do
        local lr = h - d
        for dc = 0, nw - 1 do mark(lr, lc0 + dc) end
      end
    else
      local max_nh = math.max(2, math.min(4, h - 2))
      local nh = 2 + srnd(max_nh - 1)
      local max_nd = math.max(1, math.min(2, math.floor(w / 4)))
      local nd = 1 + srnd(max_nd)
      local span = h - nh - 2
      local lr0 = 2 + ((span > 0) and srnd(span) or 0)
      for d = 0, nd - 1 do
        local lc = w - d
        for dr = 0, nh - 1 do mark(lr0 + dr, lc) end
      end
    end
  end
  local removed, saved_floor, saved_room = {}, {}, {}
  if count > 0 then
    for idx in pairs(carve) do
      removed[#removed + 1] = idx
      saved_floor[idx] = E.floor_at[idx]
      if E.room_at ~= nil then saved_room[idx] = E.room_at[idx] end
      E.floor_at[idx] = nil
      E.blocked[idx] = true
      if E.room_at ~= nil then E.room_at[idx] = nil end
    end
    if E.path_exists ~= nil and not E.path_exists() then
      for i = 1, #removed do
        local idx = removed[i]
        E.floor_at[idx] = saved_floor[idx]
        E.blocked[idx] = false
        if E.room_at ~= nil then E.room_at[idx] = saved_room[idx] end
      end
      count = 0
    end
  end
  if count > 0 then
    for i = 1, #removed do
      local idx = removed[i]
      E.cell_wall_ne[idx], E.cell_wall_nw[idx] = nil, nil
      E.cell_wall_se[idx], E.cell_wall_sw[idx] = nil, nil
      E.cell_wallprop[idx], E.cell_obj[idx] = nil, nil
      E.cell_surf[idx], E.cell_rug[idx] = nil, nil
    end
    if E.floor_cells ~= nil then
      local write = 0
      for i = 1, #E.floor_cells do
        local idx = E.floor_cells[i]
        if E.floor_at[idx] ~= nil then
          write = write + 1
          E.floor_cells[write] = idx
        end
      end
      for i = write + 1, #E.floor_cells do E.floor_cells[i] = nil end
    end
  end
  if not role.open then
    local theme = room.role
    local map_rows = E.rows or (y0 + h - 1)
    local map_cols = E.cols or (x0 + w - 1)
    local function solid(r, c)
      if r < 1 or r > map_rows or c < 1 or c > map_cols then return false end
      return E.floor_at[E.index_of(r, c)] ~= nil
    end
    local function is_frame(name)
      return name ~= nil and (name:find('open_edge_', 1, true) ~= nil or
        name:find('barred', 1, true) ~= nil)
    end
    for lr = 1, h do
      for lc = 1, w do
        local idx = idx_at(lr, lc)
        if E.floor_at[idx] ~= nil then
          local up = lr > 1 and E.floor_at[idx_at(lr - 1, lc)] ~= nil
          local left = lc > 1 and E.floor_at[idx_at(lr, lc - 1)] ~= nil
          local r, c = y0 + lr - 1, x0 + lc - 1
          local right = solid(r, c + 1)
          local down = solid(r + 1, c)
          local old_ne, old_nw = E.cell_wall_ne[idx], E.cell_wall_nw[idx]
          local keep_ne, keep_nw = is_frame(old_ne), is_frame(old_nw)
          local new_ne, new_nw
          if not up and not left then
            if keep_ne then
              new_ne = old_ne
              new_nw = keep_nw and old_nw or kRole.wall(theme, 'nw', r, c)
            elseif keep_nw then
              new_nw = old_nw
              new_ne = kRole.wall(theme, 'ne', r, c)
            else
              new_ne = 'wall_corner_edges_ne_nw'
            end
          elseif not up then
            new_ne = keep_ne and old_ne or kRole.wall(theme, 'ne', r, c)
          elseif not left then
            new_nw = keep_nw and old_nw or kRole.wall(theme, 'nw', r, c)
          else
            new_ne = keep_ne and old_ne or nil
            new_nw = keep_nw and old_nw or nil
          end
          E.cell_wall_ne[idx], E.cell_wall_nw[idx] = new_ne, new_nw
          E.cell_wall_se[idx] = (c < map_cols and not right) and kRole.wall(theme, 'se', r, c) or nil
          E.cell_wall_sw[idx] = (r < map_rows and not down) and kRole.wall(theme, 'sw', r, c) or nil
        end
      end
    end
  end
  return count
end

local function enemy_wanted(role, id, w, h)
  if npcs.is_peaceful(role) then return 0 end
  if role == 'corridor' then return (w * h >= 30) and 2 or 1 end
  local want = 1 + math.floor((w * h) / 90)
  if role == 'castle' or role == 'catacombs' then want = want + 1 end
  if want < 2 then want = 2 end
  if want > 3 then want = 3 end
  return want
end

local role_names = kRole.names or {}

function M.counter_text(cleared, kills, world, levels, seed, room_id)
  local prefix = tostring(seed) .. ':'
  local total, seen, monsters = 0, 0, 0
  for i = 1, #world.rooms do
    local room = world.rooms[i]
    total = total + 1
    local rec = levels[prefix .. tostring(room.id)]
    if rec ~= nil then seen = seen + 1 end
    monsters = monsters + enemy_wanted(room.role, room.id, room.w, room.h)
  end
  local role = room_id ~= nil and world.rooms[room_id] and world.rooms[room_id].role
  local name = role_names[role]
  local suffix = (name ~= nil) and (' ' .. name) or ''
  return string.format('Cleared %d Kills %d/%d Rooms %d/%d%s', cleared, kills, monsters,
                       seen, total, suffix)
end

local function wall_solid(name)
  return name ~= nil and name:find('open_edge_', 1, true) == nil
end

local function encode_shape(E)
  local room = E.room
  if room == nil or E.floor_at == nil then return nil end
  local hex = '0123456789abcdef'
  local rows = {}
  for lr = 1, room.h do
    local r = room.y + lr - 1
    local chars = {}
    local lc = 1
    while lc <= room.w do
      local nibble, bit = 0, 1
      for _ = 1, 4 do
        if lc <= room.w and E.floor_at[E.index_of(r, room.x + lc - 1)] ~= nil then
          nibble = nibble + bit
        end
        bit = bit * 2
        lc = lc + 1
      end
      chars[#chars + 1] = hex:sub(nibble + 1, nibble + 1)
    end
    rows[#rows + 1] = table.concat(chars)
  end
  local walls = {}
  for lr = 1, room.h do
    local r = room.y + lr - 1
    for lc = 1, room.w do
      local c = room.x + lc - 1
      local idx = E.index_of(r, c)
      if E.floor_at[idx] ~= nil then
        local nibble = 0
        if wall_solid(E.cell_wall_ne[idx]) and lr > 1 and
           E.floor_at[E.index_of(r - 1, c)] ~= nil then nibble = nibble + 1 end
        if wall_solid(E.cell_wall_nw[idx]) and lc > 1 and
           E.floor_at[E.index_of(r, c - 1)] ~= nil then nibble = nibble + 2 end
        if wall_solid(E.cell_wall_se[idx]) and lc < room.w and
           E.floor_at[E.index_of(r, c + 1)] ~= nil then nibble = nibble + 4 end
        if wall_solid(E.cell_wall_sw[idx]) and lr < room.h and
           E.floor_at[E.index_of(r + 1, c)] ~= nil then nibble = nibble + 8 end
        if nibble ~= 0 then
          walls[#walls + 1] = lr .. ',' .. lc .. ',' .. hex:sub(nibble + 1, nibble + 1)
        end
      end
    end
  end
  local shape = table.concat(rows)
  if #walls > 0 then shape = shape .. ';' .. table.concat(walls, ';') end
  return shape
end

function M.decorate(E)
  local room = E.room
  local role = E.role
  local x0, x1 = room.x, room.x + room.w - 1
  local y0, y1 = room.y, room.y + room.h - 1
  local carved = shape_room(E)
  local w, h = room.w, room.h
  local cx, cy = room.cx, room.cy
  local rnd, pick = E.rnd, E.pick
  local surface_items = E.surface_items
  local surface_lift = E.surface_lift
  local altar_lift = E.altar_lift

  local function inside(r, c)
    return r >= y0 and r <= y1 and c >= x0 and c <= x1
  end

  local reserved = {}
  local function reserve(r, c)
    if inside(r, c) then reserved[E.index_of(r, c)] = true end
  end
  for i = 1, #E.portals do
    local p = E.portals[i]
    reserve(p.r, p.c)
    reserve(p.foot_r, p.foot_c)
    if p.side == 'top' or p.side == 'bottom' then
      local dir = (p.side == 'top') and 1 or -1
      for d = 0, 2 do
        reserve(p.foot_r + dir * d, p.foot_c)
        reserve(p.foot_r + dir * d, p.foot_c - 1)
        reserve(p.foot_r + dir * d, p.foot_c + 1)
      end
    elseif p.side == 'left' or p.side == 'right' then
      local dir = (p.side == 'left') and 1 or -1
      for d = 0, 2 do
        reserve(p.foot_r, p.foot_c + dir * d)
        reserve(p.foot_r - 1, p.foot_c + dir * d)
        reserve(p.foot_r + 1, p.foot_c + dir * d)
      end
    else
      for dr = -1, 1 do
        for dc = -1, 1 do
          reserve(p.r + dr, p.c + dc)
          reserve(p.foot_r + dr, p.foot_c + dc)
        end
      end
    end
  end

  local function free_cell(r, c)
    if not inside(r, c) then return nil end
    local idx = E.index_of(r, c)
    if E.floor_at[idx] == nil or E.blocked[idx] or E.protected_cells[idx] or
       reserved[idx] or E.cell_obj[idx] ~= nil then
      return nil
    end
    return { r = r, c = c, idx = idx }
  end

  local function place(r, c, name, surface, lift)
    if name == nil then return false end
    local cell = free_cell(r, c)
    if cell == nil then return false end
    E.cell_obj[cell.idx] = name
    if kRole.is_passable(name) then
      if surface ~= nil and #surface > 0 then
        E.cell_surf[cell.idx] = surface_items(surface, lift or surface_lift)
      end
      return true
    end
    E.blocked[cell.idx] = true
    if not E.path_exists() then
      E.cell_obj[cell.idx] = nil
      E.blocked[cell.idx] = false
      return false
    end
    if surface ~= nil and #surface > 0 then
      E.cell_surf[cell.idx] = surface_items(surface, lift or surface_lift)
    end
    return true
  end

  local function place_any(cells, name, surface, lift)
    for i = 1, #cells do
      local cell = cells[i]
      if place(cell.r, cell.c, name, surface, lift) then return cell end
    end
    return nil
  end

  local function rug(r, c, name)
    if name == nil or not inside(r, c) then return false end
    local idx = E.index_of(r, c)
    if E.floor_at[idx] == nil or E.protected_cells[idx] then return false end
    if E.cell_rug[idx] == nil then E.cell_rug[idx] = name end
    return true
  end

  local function row_order(r, mid)
    local out = {}
    for d = 0, w do
      local c1, c2 = mid - d, mid + d
      if inside(r, c1) then out[#out + 1] = { r = r, c = c1 } end
      if d > 0 and inside(r, c2) then out[#out + 1] = { r = r, c = c2 } end
    end
    return out
  end

  local function col_order(c, mid)
    local out = {}
    for d = 0, h do
      local r1, r2 = mid - d, mid + d
      if inside(r1, c) then out[#out + 1] = { r = r1, c = c } end
      if d > 0 and inside(r2, c) then out[#out + 1] = { r = r2, c = c } end
    end
    return out
  end

  local function near(r0, c0)
    local out = {}
    local maxd = math.max(w, h) + 1
    for d = 0, maxd do
      for dr = -d, d do
        local dc = d - math.abs(dr)
        local r = r0 + dr
        if dc == 0 then
          if inside(r, c0) then out[#out + 1] = { r = r, c = c0 } end
        else
          local c1, c2 = c0 - dc, c0 + dc
          if inside(r, c1) then out[#out + 1] = { r = r, c = c1 } end
          if inside(r, c2) then out[#out + 1] = { r = r, c = c2 } end
        end
      end
    end
    return out
  end

  local function ring_cells(inset)
    local out = {}
    local a, b = x0 + inset, x1 - inset
    local c0, c1 = y0 + inset, y1 - inset
    if a > b or c0 > c1 then return out end
    if a == b or c0 == c1 then
      for r = c0, c1 do
        for c = a, b do out[#out + 1] = { r = r, c = c } end
      end
      return out
    end
    for c = a, b do out[#out + 1] = { r = c0, c = c } end
    for r = c0 + 1, c1 do out[#out + 1] = { r = r, c = b } end
    for c = b - 1, a, -1 do out[#out + 1] = { r = c1, c = c } end
    for r = c1 - 1, c0 + 1, -1 do out[#out + 1] = { r = r, c = a } end
    return out
  end

  local function side_cells(side)
    local out = {}
    for r = y0, y1 do
      for c = x0, x1 do
        local idx = E.index_of(r, c)
        if E.floor_at[idx] ~= nil then
          local edge
          if side == 'top' then
            edge = (r == y0) or (E.floor_at[E.index_of(r - 1, c)] == nil)
          elseif side == 'bottom' then
            edge = (r == y1) or (E.floor_at[E.index_of(r + 1, c)] == nil)
          elseif side == 'left' then
            edge = (c == x0) or (E.floor_at[E.index_of(r, c - 1)] == nil)
          elseif side == 'right' then
            edge = (c == x1) or (E.floor_at[E.index_of(r, c + 1)] == nil)
          end
          if edge then out[#out + 1] = { r = r, c = c } end
        end
      end
    end
    return out
  end

  local function wall_ok(edge, r, c)
    local idx = E.index_of(r, c)
    if E.protected_cells[idx] or E.cell_wallprop[idx] ~= nil then return false end
    local name = ((edge == 'ne') and E.cell_wall_ne[idx] or E.cell_wall_nw[idx]) or ''
    if name:sub(-#edge - 1) ~= '_' .. edge then return false end
    return (name:find('^wall_straight_edge_') or name:find('^wall_cracked_edge_') or
            name:find('^wall_reinforced_edge_') or name:find('^wall_ruined_edge_') or
            name:find('^wall_low_edge_') or name:find('^castle_wall_')) ~= nil
  end

  local function wall_put(edge, r, c, name)
    if not wall_ok(edge, r, c) then return false end
    E.cell_wallprop[E.index_of(r, c)] = name
    return true
  end

  local function wall_slots(edge)
    local out = {}
    for r = y0, y1 do
      for c = x0, x1 do
        local idx = E.index_of(r, c)
        if E.floor_at[idx] ~= nil then
          local open
          if edge == 'ne' then
            open = (r == y0) or (E.floor_at[E.index_of(r - 1, c)] == nil)
          else
            open = (c == x0) or (E.floor_at[E.index_of(r, c - 1)] == nil)
          end
          if open then out[#out + 1] = { r = r, c = c } end
        end
      end
    end
    return out
  end

  local function wall_center(edge)
    local slots = wall_slots(edge)
    local best, bd = nil, nil
    for i = 1, #slots do
      local s = slots[i]
      if wall_ok(edge, s.r, s.c) then
        local d = (edge == 'ne') and math.abs(s.c - cx) or math.abs(s.r - cy)
        if best == nil or d < bd then best, bd = s, d end
      end
    end
    return best
  end

  local function dress_wall(edge, center, hangs, lights, spacing, offset)
    hangs, lights = hangs or {}, lights or {}
    spacing, offset = spacing or 5, offset or 2
    if center ~= nil then
      local s = wall_center(edge)
      if s ~= nil then wall_put(edge, s.r, s.c, center) end
    end
    local slots = wall_slots(edge)
    if #lights > 0 then
      local n = 0
      for i = offset, #slots, spacing do
        if wall_put(edge, slots[i].r, slots[i].c, lights[(n % #lights) + 1]) then
          n = n + 1
        end
      end
    end
    if #hangs > 0 then
      local n = 0
      local start = math.floor((spacing + offset) / 2) + 1
      for i = start, #slots, spacing do
        if wall_put(edge, slots[i].r, slots[i].c, hangs[(n % #hangs) + 1]) then
          n = n + 1
        end
      end
    end
  end

  local function wall_list(edge, keys)
    local list = role[(edge == 'ne') and 'wall_ne' or 'wall_nw'] or {}
    local out = {}
    for i = 1, #list do
      local name = list[i]
      for k = 1, #keys do
        if name:find(keys[k], 1, true) then out[#out + 1] = name; break end
      end
    end
    return out
  end

  local function fill_side(side, names, step, offset, limit)
    if names == nil or #names == 0 then return 0 end
    local cells = side_cells(side)
    local n, k = 0, 0
    step, offset = step or 1, offset or 1
    for i = offset, #cells, step do
      if n >= (limit or #cells) then break end
      if place(cells[i].r, cells[i].c, names[(k % #names) + 1]) then
        n, k = n + 1, k + 1
      end
    end
    return n
  end

  local function jail_cell(r, c)
    if not inside(r, c) then return false end
    local idx = E.index_of(r, c)
    if E.floor_at[idx] == nil or E.protected_cells[idx] or E.blocked[idx] or
       E.cell_obj[idx] ~= nil then
      return false
    end
    local old_ne, old_nw, old_floor = E.cell_wall_ne[idx], E.cell_wall_nw[idx], E.floor_at[idx]
    local new_ne, new_nw = old_ne, old_nw
    if c == x0 and old_ne == nil then
      new_ne = 'wall_door_barred_edge_ne'
    elseif r == y0 and old_nw == nil then
      new_nw = 'wall_door_barred_edge_nw'
    elseif old_ne == nil and old_nw == nil then
      new_ne, new_nw = 'wall_door_barred_edge_ne', 'wall_door_barred_edge_nw'
    else
      return false
    end
    E.blocked[idx] = true
    E.cell_obj[idx] = pick({ 'cage_prison_round', 'iron_maiden', 'pillory_nw_se' })
    E.cell_wall_ne[idx] = new_ne
    E.cell_wall_nw[idx] = new_nw
    E.floor_at[idx] = (rnd(2) == 0) and 'floor_grate' or 'floor_cracked_01'
    if E.path_exists() then return true end
    E.blocked[idx] = false
    E.cell_obj[idx] = nil
    E.cell_wall_ne[idx] = old_ne
    E.cell_wall_nw[idx] = old_nw
    E.floor_at[idx] = old_floor
    return false
  end

  E.x0, E.y0, E.x1, E.y1, E.w, E.h = x0, y0, x1, y1, w, h
  E.cx, E.cy = cx, cy
  E.inside, E.free_cell, E.place, E.place_any, E.rug = inside, free_cell, place, place_any, rug
  E.row_order, E.col_order, E.near, E.ring_cells = row_order, col_order, near, ring_cells
  E.side_cells, E.fill_side = side_cells, fill_side
  E.wall_ok, E.wall_put, E.wall_slots, E.wall_center, E.dress_wall, E.wall_list =
    wall_ok, wall_put, wall_slots, wall_center, dress_wall, wall_list
  E.jail_cell = jail_cell
  E.surface_lift, E.altar_lift = surface_lift, altar_lift

  local fn = layouts[room.role]
  if fn ~= nil then
    fn(E)
  elseif role.open then
    layout_open(E)
  end
  room.shape = encode_shape(E)
  if E.rec ~= nil then E.rec.shape = room.shape end
  return carved
end

M.enemy_wanted = enemy_wanted

function M.pool_themes()
  return table.concat(kRole.themes or {}, ',')
end

function M.plan_roles(world)
  local out = {}
  for i = 1, #world.rooms do
    local r = world.rooms[i]
    out[#out + 1] = tostring(r.id) .. ':' .. tostring(r.role)
  end
  return table.concat(out, ',')
end

return M
