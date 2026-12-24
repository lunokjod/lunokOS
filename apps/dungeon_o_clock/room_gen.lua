-- The room generator: the layouts of the rooms and their decoration (the palettes are roles.lua, the extra layouts
-- layouts_extra.lua and the outdoor path grid.lua). Who stands in the room and what it does is the script (script.lua).
local kRole = require('roles')
local extra_layouts = require('layouts_extra')
local script = require('script')
local kDifficulty = require('difficulty')
local kItems = require('items')
local kDialogue = require('dialogue')
local kMissions = require('missions')

local M = {}
local kStepX, kStepY = 64, 32
local kSmallTableLift = 30 -- top surface of the 56 px dorm bedside table
local kBanquetTableLift = 49 -- top surface of the plain feast trestle

-- **The props laid on a surface** (a table, a shelf) spread along the two pixels of its isometric step, so a
-- row of coins or bottles reads as sitting on the top of the prop and not at its foot.
local function surface_items(surface_list, lift)
  local out = {}
  local n = #surface_list
  for i = 1, n do
    local t = 0
    if n > 1 then t = (i - 1) / (n - 1) - 0.5 end
    local du = t * 0.55
    out[i] = { name = surface_list[i], ox = math.floor(du * kStepX + 0.5),
               oy = math.floor(du * kStepY + 0.5), lift = lift }
  end
  return out
end

-- The cells of every portal landing: the portal, its foot and the three cells of approach with one to each side.
-- Layouts and stair placement keep them free so no prop stands in front of a door or a staircase.
function M.portal_landing(portals, index_of, cols, rows)
  local out = {}
  local function mark(r, c)
    if r >= 1 and r <= rows and c >= 1 and c <= cols then out[index_of(r, c)] = true end
  end
  for i = 1, #portals do
    local p = portals[i]
    mark(p.r, p.c)
    mark(p.foot_r, p.foot_c)
    if p.side == 'top' or p.side == 'bottom' then
      local dir = (p.side == 'top') and 1 or -1
      for d = 0, 2 do
        mark(p.foot_r + dir * d, p.foot_c)
        mark(p.foot_r + dir * d, p.foot_c - 1)
        mark(p.foot_r + dir * d, p.foot_c + 1)
      end
    elseif p.side == 'left' or p.side == 'right' then
      local dir = (p.side == 'left') and 1 or -1
      for d = 0, 2 do
        mark(p.foot_r, p.foot_c + dir * d)
        mark(p.foot_r - 1, p.foot_c + dir * d)
        mark(p.foot_r + 1, p.foot_c + dir * d)
      end
    else
      for dr = -1, 1 do
        for dc = -1, 1 do
          mark(p.r + dr, p.c + dc)
          mark(p.foot_r + dr, p.foot_c + dc)
        end
      end
    end
  end
  return out
end

local function layout_castle(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local aisle = E.cx
  local throne = E.place_any(E.row_order(y0, aisle), 'throne')
  if throne ~= nil then aisle = throne.c end
  local runner, dais = 'rug_runner', 'rug_carpet'
  if E.role.rugs ~= nil then
    for i = 1, #E.role.rugs do
      local name = E.role.rugs[i]
      if name == 'rug_runner' then runner = name end
      if name == 'rug_carpet' or name == 'rug_checker' then dais = name end
    end
  end
  -- **The colonnade runs from the entrance to three cells before the throne**, which keeps its own dais: the whole
  -- aisle is carpeted, the columns stand on both sides every two cells with a candelabra between them, and the
  -- dais the columns leave free is carpeted under the throne.
  local first_row = y0 + 3
  for r = first_row, y1 - 1 do E.rug(r, aisle, runner) end
  for r = y0, y0 + 2 do
    for c = aisle - 1, aisle + 1 do E.rug(r, c, dais) end
  end
  local off = (w >= 13) and 4 or 3
  local n = 0
  for r = first_row, y1 - 1, 2 do
    n = n + 1
    E.place(r, aisle - off, 'column')
    E.place(r, aisle + off, 'column')
  end
  local lamp_off = off - 1
  local m = 0
  for r = first_row + 1, y1 - 2, 2 do
    m = m + 1
    local name = (m % 2 == 0) and 'candelabra' or 'brazier'
    E.place(r, aisle - lamp_off, name)
    E.place(r, aisle + lamp_off, name)
  end
  E.place(y0, aisle - off - 2, 'castle_statue_king_facing_se')
  E.place(y0, aisle + off + 2, 'castle_statue_queen_facing_sw')
  E.place(y1, x0 + 2, 'castle_statue_knight_facing_se')
  E.place(y1, x1 - 2, 'castle_statue_knight_facing_sw')
  E.place(y0, aisle - 2, 'brazier')
  E.place(y0, aisle + 2, 'brazier')
  E.place(y0 + 2, aisle - 2, 'candelabra')
  E.place(y0 + 2, aisle + 2, 'candelabra')
  E.wall_put('ne', y0, x0 + 2, 'fireplace_ne')
  E.wall_put('ne', y0, x1 - 2, 'fireplace_ne')
  E.wall_put('nw', y0 + 4, x0, 'fireplace_nw')
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'shield', 'weapon_rack' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'curtain', 'mirror', 'shield' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'tapestry_ne', ne_hang, ne_light, 4, 2)
  E.dress_wall('nw', 'tapestry_nw', nw_hang, nw_light, 4, 2)
end

local function layout_corridor(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local horiz = w >= h
  local lane_r, lane_c = E.cy, E.cx
  for i = 1, #E.portals do
    local p = E.portals[i]
    if p.kind == 'door' then
      if horiz and (p.side == 'left' or p.side == 'right') then
        lane_r = p.foot_r
        break
      elseif not horiz and (p.side == 'top' or p.side == 'bottom') then
        lane_c = p.foot_c
        break
      end
    end
  end
  -- **A carpet down the lane and a colonnade down both sides**: the columns stand one cell in from the walls, so
  -- the lane runs between them and the row in front of it stays clear.
  local carpet = 'rug_striped'
  if E.role.rugs ~= nil then
    for i = 1, #E.role.rugs do
      if E.role.rugs[i] == 'rug_runner' or E.role.rugs[i] == 'rug_carpet' then carpet = E.role.rugs[i]; break end
    end
  end
  local off = ((horiz and h or w) >= 5) and 1 or 0
  local hang_keys, light_keys = { 'banner', 'tapestry', 'chains', 'skull' }, { 'torch', 'sconce', 'lantern' }
  if horiz then
    for c = x0, x1 do E.rug(lane_r, c, carpet) end
    local n = 0
    for c = x0 + 1, x1 - 1, 2 do
      n = n + 1
      E.place(y0 + off, c, 'column')
      E.place(y1 - off, c, 'column')
    end
    E.dress_wall('ne', nil, E.wall_list('ne', hang_keys), E.wall_list('ne', light_keys), 6, 2)
    E.dress_wall('nw', nil, E.wall_list('nw', hang_keys), E.wall_list('nw', light_keys), 6, 1)
    local b = 0
    for c = x0 + 2, x1 - 2, 4 do
      b = b + 1
      E.place((b % 2 == 0) and y0 or y1, c, 'brazier')
    end
    for c = x0 + 3, x1 - 3, 5 do
      local clutter = E.pick({ 'skull', 'bones', 'rubble' })
      E.place(y0 + off, c, clutter)
      E.place(y1 - off, c, clutter)
    end
  else
    for r = y0, y1 do E.rug(r, lane_c, carpet) end
    for r = y0 + 1, y1 - 1, 2 do
      E.place(r, x0 + off, 'column')
      E.place(r, x1 - off, 'column')
    end
    E.dress_wall('nw', nil, E.wall_list('nw', hang_keys), E.wall_list('nw', light_keys), 6, 2)
    E.dress_wall('ne', nil, E.wall_list('ne', hang_keys), E.wall_list('ne', light_keys), 6, 1)
    local b = 0
    for r = y0 + 2, y1 - 2, 4 do
      b = b + 1
      E.place(r, (b % 2 == 0) and x0 or x1, 'brazier')
    end
    for r = y0 + 3, y1 - 3, 5 do
      local clutter = E.pick({ 'skull', 'bones', 'rubble' })
      E.place(r, x0 + off, clutter)
      E.place(r, x1 - off, clutter)
    end
  end
end

local function layout_dining(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local abbey = E.role == kRole.abbey_refectory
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
          if E.place(r, c, 'table', surface_for(k, len), abbey and E.surface_lift or kBanquetTableLift) then
            if r - 1 >= y0 then E.place(r - 1, c, 'chair_abbey_facing_sw') end
            if r + 1 <= y1 then E.place(r + 1, c, 'chair_abbey_facing_ne') end
          end
        end
      end
    end
  end
  if E.areas ~= nil then
    E.areas.table = { y0 + 1, x0 + 1, y1 - 1, x1 - 1 }
    E.areas.wash = { math.max(y0, y1 - 2), x0 + 1, y1 - 1, x1 - 1 }
    E.areas.aisle = { y0 + 1, math.max(x0, E.cx - 1), y1 - 1, math.min(x1, E.cx + 1) }
  end
  E.fill_side('left', { 'castle_sideboard_facing_se', 'castle_display_cabinet_facing_se',
                        'castle_armoire_facing_se' }, 3, 1, 2)
  E.fill_side('top', { 'castle_sideboard_facing_sw', 'shelf_stocked_nw_se' }, 3, 2, 2)
  E.fill_side('bottom', { 'barrel', 'crate' }, 4, 1, 2)
  E.fill_side('right', { 'crate', 'barrel' }, 4, 2, 1)
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'curtain' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'curtain' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'fireplace_ne', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'tapestry_nw', nw_hang, nw_light, 5, 2)
end

local function layout_kitchen(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local work_surface = { 'mortar_pestle_ne_sw', 'sack', 'castle_table_spice_jar',
                         'castle_table_bread_nw_se', 'basket' }
  local bench = E.place_any(E.row_order(y0, E.cx), 'workbench_nw_se', work_surface, E.surface_lift)
  if bench == nil then
    bench = E.place_any(E.near(E.cx, E.cy), 'workbench_nw_se', work_surface, E.surface_lift)
  end
  E.fill_side('top', { 'shelf_stocked_nw_se', 'shelf_empty_nw_se',
                       'castle_linen_cupboard_facing_sw' }, 2, 1, 3)
  E.fill_side('left', { 'castle_linen_cupboard_facing_se', 'castle_sideboard_facing_se',
                        'cabinet_ne_sw' }, 2, 1, 3)
  E.fill_side('bottom', { 'barrel', 'crate' }, 2, 1, 4)
  E.fill_side('right', { 'barrel', 'crate', 'pot_stone', 'grindstone_ne_sw', 'trough', 'cart' }, 2, 2, 3)
  local clutter = { 'sack', 'basket', 'mortar_pestle_ne_sw' }
  local placed = 0
  for _, cell in ipairs(E.near(y0 + 1, E.cx)) do
    if placed >= 3 then break end
    if E.place(cell.r, cell.c, clutter[(placed % #clutter) + 1]) then placed = placed + 1 end
  end
  if E.areas ~= nil then
    E.areas.hearth = { y0, x0, math.min(y1, y0 + 2), x1 }
    E.areas.wash = { math.max(y0, y1 - 2), x0, y1, x1 }
    E.areas.aisle = { y0 + 1, math.max(x0, E.cx - 1), y1 - 1, math.min(x1, E.cx + 1) }
  end
  E.rug(E.cy, E.cx, 'rug_straw')
  E.rug(E.cy, E.cx - 1, 'rug_straw')
  local ne_hang = E.wall_list('ne', { 'banner', 'tapestry' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'banner', 'tapestry' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'fireplace_ne', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'banner_nw', nw_hang, nw_light, 5, 2)
end

local function layout_bedroom(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local abbey = E.role == kRole.abbey_dorm
  local beds = {}
  local max_beds = math.max(1, math.min(4, math.floor(w * h / 30) + 1))
  local function beds_on(side, name)
    local cells = E.side_cells(side)
    for i = 2, #cells, 3 do
      if #beds >= max_beds then break end
      local cell = cells[i]
      -- **A bed is wider than a cell** (132 px against the 128 px of the floor), so on the row of the wall its head
      -- goes into the panels: it stands one cell in and the wall cell behind it is the one that takes the curtain.
      local r, c = cell.r, cell.c
      if side == 'top' then r = r + 1 else c = c + 1 end
      if E.place(r, c, name) then
        beds[#beds + 1] = { r = r, c = c, side = side, wall_r = cell.r, wall_c = cell.c }
      end
    end
  end
  beds_on('top', abbey and 'bed_abbey_head_ne' or 'castle_bed_four_poster_facing_sw')
  beds_on('left', abbey and 'bed_abbey_head_nw' or 'castle_bed_four_poster_facing_se')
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
    E.place_any(cells, 'table',
      { E.pick({ 'castle_table_candelabra_nw_se', 'book_open_ne_sw', 'castle_table_perfume' }) },
      abbey and E.surface_lift or kSmallTableLift)
  end
  if w >= 5 and h >= 5 then
    E.rug(E.cy, E.cx, E.pick({ 'rug_round' }))
  end
  if E.areas ~= nil then
    E.areas.bed = { y0, x0, y1, x1 }
    E.areas.aisle = { y0 + 1, x0 + 1, y1 - 1, x1 - 1 }
  end
  for i = 1, #beds do
    local b = beds[i]
    if b.side == 'top' then
      if not abbey then E.wall_put('ne', b.wall_r, b.wall_c, 'curtain_ne') end
    else
      if not abbey then E.wall_put('nw', b.wall_r, b.wall_c, 'curtain_nw') end
    end
  end
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'mirror', 'curtain' })
  local ne_light = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'mirror', 'curtain' })
  local nw_light = E.wall_list('nw', { 'sconce', 'lantern', 'torch' })
  E.dress_wall('ne', 'tapestry_ne', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'tapestry_nw', nw_hang, nw_light, 5, 2)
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
      local r, c = cell.r, cell.c
      if side == 'top' then r = r + 1 else c = c + 1 end
      if E.place(r, c, name) then beds[#beds + 1] = { r = r, c = c } end
    end
  end
  beds_on('top', 'bed_wood_ne_sw')
  beds_on('left', 'bed_wood_nw_se')
  local table_cell = E.place_any(E.row_order(y0, E.cx), 'table',
    { 'map_unrolled_nw_se', 'dice_pair', 'coins', 'tankard_wood' }, E.surface_lift)
  if table_cell ~= nil then
    local r, c = table_cell.r, table_cell.c
    local stools = { { r = r, c = c - 1 }, { r = r, c = c + 1 }, { r = r + 1, c = c } }
    local n = 0
    for i = 1, #stools do
      if n >= 2 then break end
      if E.place(stools[i].r, stools[i].c, 'stool_wood') then n = n + 1 end
    end
  end
  E.fill_side('top', { 'weapon_rack_ne', 'armor_stand', 'training_dummy_sw', 'target_archery_sw' }, 2, 2, 4)
  E.fill_side('left', { 'armor_stand', 'training_dummy_se',
                        'castle_display_cabinet_facing_se' }, 2, 1, 3)
  E.fill_side('bottom', { 'crate', 'barrel', 'chest' },
              3, 1, 2)
  E.fill_side('right', { 'barrel', 'crate' }, 3, 2, 2)
  if w >= 5 and h >= 5 then E.rug(E.cy, E.cx, 'rug_striped') end
  local ne_hang = E.wall_list('ne', { 'banner', 'shield', 'weapon_rack', 'skull' })
  local ne_light = E.wall_list('ne', { 'torch', 'lantern', 'sconce' })
  local nw_hang = E.wall_list('nw', { 'banner', 'shield', 'weapon_rack', 'skull' })
  local nw_light = E.wall_list('nw', { 'torch', 'lantern', 'sconce' })
  E.dress_wall('ne', 'banner_ne', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'banner_nw', nw_hang, nw_light, 5, 2)
end

local function layout_armory(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local table_cell = E.place_any(E.row_order(y0, E.cx), 'table',
    { 'coins', 'dice_pair', 'castle_table_jewel_box_nw_se' }, E.surface_lift)
  E.fill_side('top', { 'weapon_rack_ne', 'armor_stand', 'target_archery_sw' }, 2, 1, 5)
  E.fill_side('left', { 'armor_stand', 'castle_display_cabinet_facing_se',
                        'castle_chest_of_drawers_facing_se', 'training_dummy_se' }, 2, 1, 4)
  E.fill_side('bottom', { 'chest', 'crate', 'barrel' },
              3, 1, 2)
  E.fill_side('right', { 'crate', 'chest' }, 3, 2, 2)
  local clutter = { 'coins', 'dice_pair' }
  if table_cell ~= nil then
    local n = 0
    for _, cell in ipairs(E.near(table_cell.r, table_cell.c)) do
      if n >= 2 then break end
      if E.place(cell.r, cell.c, clutter[(n % #clutter) + 1]) then n = n + 1 end
    end
  end
  if w >= 5 and h >= 5 then E.rug(E.cy, E.cx, 'rug_striped') end
  local ne_hang = E.wall_list('ne', { 'shield', 'weapon_rack', 'banner', 'skull' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'shield', 'weapon_rack', 'banner', 'skull' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'shield_ne', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'shield_nw', nw_hang, nw_light, 5, 2)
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
  if E.areas ~= nil then E.areas.prison_cells = cells end
  E.place_any(E.row_order(y0, E.cx), 'table',
    { 'keys_ring', 'scroll_rolled', 'skull' }, E.surface_lift)
  E.place_any(E.row_order(y0, x0 + 2), 'torture_rack')
  E.fill_side('bottom', { 'iron_maiden', 'cage', 'pillory',
                          'torture_rack' }, 3, 1, 3)
  E.fill_side('right', { 'cage', 'iron_maiden' }, 3, 2, 2)
  E.fill_side('top', { 'skull', 'bones' }, 4, 2, 3)
  for i = 1, #cells do
    local cell = cells[i]
    E.place(cell.r + 1, cell.c + 1, E.pick({ 'skull', 'bones' }))
  end
  E.rug(E.cy, E.cx, 'rug_straw')
  local ne_hang = E.wall_list('ne', { 'manacle', 'chains', 'cage',
                                      'skull', 'banner' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'manacle', 'chains', 'cage',
                                      'skull', 'banner' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'cage', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'skull_nw', nw_hang, nw_light, 5, 2)
end

local function layout_chapel(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local altar = E.place_any(E.row_order(y0, E.cx), 'altar_candles_nw_se',
    { 'book_open_ne_sw', 'goblet_ornate', 'castle_table_urn',
      'castle_table_candelabra_nw_se' }, E.altar_lift)
  local aisle = E.cx
  if altar ~= nil then aisle = altar.c end
  local runner = 'rug_checker'
  if E.role.rugs ~= nil then
    for i = 1, #E.role.rugs do
      local name = E.role.rugs[i]
      if name == 'rug_runner' then runner = name; break end
    end
  end
  for r = y0 + 1, y1 - 1 do E.rug(r, aisle, runner) end
  if w >= 9 then
    local off = (w >= 11) and 4 or 3
    for r = y0 + 2, y1 - 1, 3 do
      E.place(r, aisle - off, 'column')
      E.place(r, aisle + off, 'column')
    end
  end
  local pew_step = (w >= 7) and 2 or 1
  for r = y0 + 2, y1 - 1, 2 do
    for c = x0, aisle - 1, pew_step do E.place(r, c, 'kneeler_chapel_se') end
    for c = x1, aisle + 1, -pew_step do E.place(r, c, 'kneeler_chapel_sw') end
  end
  if E.areas ~= nil then
    E.areas.altar = { y0, x0, math.min(y1, y0 + 2), x1 }
    E.areas.aisle = { y0 + 1, math.max(x0, aisle - 1), y1 - 1, math.min(x1, aisle + 1) }
  end
  E.place_any({ { r = y0 + 1, c = aisle + 2 }, { r = y0 + 1, c = aisle - 2 },
                { r = y0 + 1, c = aisle + 1 } }, 'lectern_open_book_sw')
  E.place_any({ { r = y0 + 1, c = aisle - 2 }, { r = y0 + 1, c = aisle + 2 } }, 'brazier')
  E.place_any({ { r = y0, c = aisle - 3 }, { r = y0, c = aisle + 3 },
                { r = y0 + 1, c = aisle - 3 } }, 'castle_statue_saint_facing_se')
  E.place_any({ { r = y0, c = aisle + 3 }, { r = y0, c = aisle - 3 },
                { r = y0 + 1, c = aisle + 3 } }, 'castle_statue_saint_facing_sw')
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'curtain', 'skull' })
  local ne_light = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'curtain', 'skull' })
  local nw_light = E.wall_list('nw', { 'sconce', 'lantern', 'torch' })
  E.dress_wall('ne', 'tapestry_ne', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'tapestry_nw', nw_hang, nw_light, 5, 2)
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
    local name = (i % 2 == 0) and 'column' or 'column'
    E.place(r, E.cx - off, name)
    E.place(r, E.cx + off, name)
  end
  for i = 1, #rows do
    local r = rows[i]
    local c = (i % 2 == 0) and (E.cx - 1) or (E.cx + 1)
    E.place(r, c, (i % 2 == 0) and 'brazier' or 'brazier')
  end
  -- **The tombs are 130 to 160 px wide** (`sarcophagus_effigy_ne_sw` is 160): a row on the wall row itself pokes its
  -- lid into the panels, so the row stands one cell in from the NE wall and the left ones one in from the NW wall.
  local n = 0
  for c = x0 + 1, x1 - 1, 2 do
    n = n + 1
    local name = (n % 2 == 0) and 'sarcophagus_effigy_ne_sw'
      or E.pick({ 'coffin_closed_ne_sw', 'sarcophagus_effigy_ne_sw' })
    E.place(y0 + 1, c, name)
  end
  local left_cells = E.side_cells('left')
  local tombs = { 'coffin_closed_ne_sw', 'sarcophagus_effigy_ne_sw' }
  local made = 0
  for i = 2, #left_cells, 4 do
    if made >= 2 then break end
    if E.place(left_cells[i].r, left_cells[i].c + 1, tombs[(made % #tombs) + 1]) then made = made + 1 end
  end
  local torture = { 'cage', 'iron_maiden', 'pillory', 'torture_rack' }
  local corners = { { r = y0 + 1, c = x0 + 1 }, { r = y0 + 1, c = x1 - 1 },
                    { r = y1 - 1, c = x0 + 1 }, { r = y1 - 1, c = x1 - 1 } }
  for i = 1, #corners do
    if E.rnd(100) < 60 then E.place(corners[i].r, corners[i].c, E.pick(torture)) end
  end
  local clutter = { 'skull', 'bones', 'rubble' }
  local placed = 0
  for _, cell in ipairs(E.near(E.cy, E.cx)) do
    if placed >= 5 then break end
    if E.rnd(100) < 45 and E.place(cell.r, cell.c, E.pick(clutter)) then
      placed = placed + 1
    end
  end
  local ruins = { 'column', 'rubble', 'rubble', 'bones' }
  for i = 1, #E.portals do
    local p = E.portals[i]
    if p.kind == 'down' and p.foot_r ~= nil then
      local n = 0
      for _, cell in ipairs(E.near(p.foot_r, p.foot_c)) do
        if n >= 4 then break end
        if E.place(cell.r, cell.c, ruins[(n % #ruins) + 1]) then n = n + 1 end
      end
    end
  end
  E.rug(E.cy, E.cx, 'rug_straw')
  local ne_hang = E.wall_list('ne', { 'skull', 'chains', 'cage', 'banner' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'skull', 'chains', 'cage', 'banner' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'skull_ne', ne_hang, ne_light, 4, 2)
  E.dress_wall('nw', 'skull_nw', nw_hang, nw_light, 4, 2)
end

-- **The walled garden** is the one open theme with no layout of its own: the forest and the deep wood grow their
-- groves in `layouts_extra` (`layout_forest`).
local function layout_open(E)
  local role = E.role
  local tree_pool = { 'tree_oak', 'tree_pine', 'bush', 'hay_bale' }
  local mid_pool = { 'boulder', 'rubble', 'bush' }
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
    E.place_any(cells, E.pick(role.feature))
  end
  E.place_any(E.near(E.cy, E.cx), E.pick({ 'skull', 'bones' }))
end

local function layout_castle_feast(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local aisle = E.cx
  local runner = 'rug_runner'
  if E.role.rugs ~= nil then
    for i = 1, #E.role.rugs do
      local name = E.role.rugs[i]
      if name == 'rug_runner' then runner = name; break end
    end
  end
  for r = y0 + 1, y1 - 1 do E.rug(r, aisle, runner) end
  local rows
  if h >= 11 then rows = { y0 + 2, y0 + 5, y0 + 8 }
  elseif h >= 7 then rows = { y0 + 2, y0 + 5 }
  elseif h >= 5 then rows = { y0 + 2 }
  else rows = { y0 + 1 } end
  local function surface_for(k, n)
    if k == 0 then return { 'castle_table_roast_nw_se', 'castle_table_goblet' } end
    if k == n - 1 then return { 'castle_table_bread_nw_se', 'castle_table_cheese_nw_se' } end
    if k == n - 2 then return { 'castle_table_fruit_basket', 'castle_table_silver_plate' } end
    return { 'castle_table_candelabra_nw_se', 'castle_table_goblet' }
  end
  local function run(r, c0, len)
    if len <= 0 then return end
    local function usable(c)
      return E.free_cell(r, c) and E.free_cell(r - 1, c) and E.free_cell(r + 1, c)
    end
    local c = c0
    while c < c0 + len do
      if not usable(c) then
        c = c + 1
      else
        local a = c
        while c + 1 < c0 + len and usable(c + 1) do c = c + 1 end
        local n = c - a + 1
        if n >= 2 then
          for k = 0, n - 1 do
            local col = a + k
            if E.place(r, col, 'table', surface_for(k, n), kBanquetTableLift) then
              E.place(r - 1, col, 'chair_abbey_facing_sw')
              E.place(r + 1, col, 'chair_abbey_facing_ne')
            end
          end
        end
        c = c + 1
      end
    end
  end
  local left_avail = math.max(0, aisle - x0 - 1)
  local right_avail = math.max(0, x1 - aisle - 1)
  local left_len = math.min(4, left_avail)
  local right_len = math.min(4, right_avail)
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
  E.fill_side('bottom', { 'barrel', 'crate' }, 4, 1, 2)
  E.fill_side('right', { 'crate', 'barrel' }, 4, 2, 1)
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'shield', 'weapon_rack' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'curtain', 'shield' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'fireplace_ne', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'tapestry_nw', nw_hang, nw_light, 5, 2)
end

local function layout_castle_chamber(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local surfaces = { 'castle_table_candelabra_nw_se', 'book_open_ne_sw', 'castle_table_perfume',
                     'castle_table_flower_vase_roses', 'castle_table_sealed_letter_nw_se' }
  local beds = {}
  local function bed_at(c)
    -- One cell in from the NE wall: the four-poster is 132 px wide and on the wall row its headboard went into the
    -- panels.
    local cell = E.place_any({ { r = y0 + 1, c = c }, { r = y0 + 1, c = c - 1 },
                               { r = y0 + 1, c = c + 1 } }, 'castle_bed_four_poster_facing_sw')
    if cell ~= nil then
      beds[#beds + 1] = cell
      E.place(cell.r, cell.c - 1, 'table', { E.pick(surfaces) }, kSmallTableLift)
      E.place(cell.r, cell.c + 1, 'table', { E.pick(surfaces) }, kSmallTableLift)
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
                        'castle_linen_cupboard_facing_se' }, 1, 1, 5)
  if w >= 5 and h >= 5 then
    E.rug(E.cy, E.cx, 'rug_round')
    for r = y0 + 1, y1 - 1 do E.rug(r, E.cx, 'rug_runner') end
  end
  if E.areas ~= nil then
    E.areas.bed = { y0, x0, y1, x1 }
    E.areas.aisle = { y0 + 1, x0 + 1, y1 - 1, x1 - 1 }
  end
  for i = 1, #beds do
    E.wall_put('ne', beds[i].r - 1, beds[i].c, 'curtain_ne')
  end
  local center_ne = 'tapestry_ne'
  if E.wall_put('ne', y0, E.cx, 'fireplace_ne') then center_ne = nil end
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'mirror', 'curtain' })
  local ne_light = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'mirror', 'curtain' })
  local nw_light = E.wall_list('nw', { 'sconce', 'lantern', 'torch' })
  E.dress_wall('ne', center_ne, ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'tapestry_nw', nw_hang, nw_light, 5, 2)
end

local function layout_garden(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local cx, cy = E.cx, E.cy
  local lawn = E.pick({ 'floor_grass' })
  local flowers = { 'floor_flower' }
  local cobbles = { 'floor_cobble' }
  local slabs = { 'floor_slab_b', 'floor_slab_c' }

  local function floor_ok(r, c)
    if r < y0 or r > y1 or c < x0 or c > x1 then return false end
    return E.floor_at[E.index_of(r, c)] ~= nil
  end
  local function paint(r, c, name)
    if r < y0 or r > y1 or c < x0 or c > x1 then return end
    local idx = E.index_of(r, c)
    if E.floor_at[idx] ~= nil and not E.protected_cells[idx] then E.floor_at[idx] = name end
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
          if ((math.floor((dr - 2) / 2) + math.floor((dc - 2) / 2)) % 2) == 0 then
            name = variant(flowers, r, c)
          else
            name = lawn
          end
        else
          name = lawn
        end
        paint(r, c, name)
      end
    end
  end

  if not E.place(cy, cx, 'well_open') then E.place(cy, cx, 'castle_floor_basin') end

  local columns = { { cy - 2, cx - 2 }, { cy - 2, cx + 2 },
                    { cy + 2, cx - 2 }, { cy + 2, cx + 2 } }
  for i = 1, #columns do
    E.place(columns[i][1], columns[i][2], (i % 2 == 0) and 'column' or 'column')
  end
  try_cells({ { y0 + 2, x0 + 2 }, { y0 + 2, x0 + 3 }, { y0 + 3, x0 + 2 } },
            'castle_statue_king_facing_se')
  try_cells({ { y0 + 2, x1 - 2 }, { y0 + 2, x1 - 3 }, { y0 + 3, x1 - 2 } },
            'castle_statue_queen_facing_sw')
  try_cells({ { y1 - 2, x0 + 2 }, { y1 - 2, x0 + 3 }, { y1 - 3, x0 + 2 } },
            'castle_statue_lion_facing_se')
  try_cells({ { y1 - 2, x1 - 2 }, { y1 - 2, x1 - 3 }, { y1 - 3, x1 - 2 } },
            'castle_statue_lion_facing_sw')
  try_cells({ { y0 + 3, x1 - 3 }, { y1 - 3, x0 + 3 }, { y0 + 3, x0 + 3 } }, 'tree_oak')
  try_cells({ { y1 - 3, x1 - 3 }, { y1 - 3, x0 + 3 }, { y0 + 3, x1 - 3 } }, 'tree_oak')
  local bushes = { { cy - 3, cx - 3 }, { cy - 3, cx + 3 }, { cy + 3, cx - 3 }, { cy + 3, cx + 3 },
                   { cy - 3, cx - 2 }, { cy - 3, cx + 2 }, { cy + 3, cx - 2 }, { cy + 3, cx + 2 } }
  for i = 1, #bushes do
    E.place(bushes[i][1], bushes[i][2], 'bush')
  end
  local benches = { { cy - 2, cx - 1 }, { cy - 2, cx + 1 },
                    { cy + 2, cx - 1 }, { cy + 2, cx + 1 } }
  for i = 1, #benches do
    E.place(benches[i][1], benches[i][2], (i % 2 == 0) and 'bench' or 'bench')
  end
  local urns = { { cy - 1, cx - 2 }, { cy - 1, cx + 2 },
                 { cy + 1, cx - 2 }, { cy + 1, cx + 2 } }
  for i = 1, #urns do E.place(urns[i][1], urns[i][2], 'castle_floor_urn') end

  local hangs_ne = E.wall_list('ne', { 'painting', 'tapestry', 'banner' })
  local hangs_nw = E.wall_list('nw', { 'painting', 'tapestry', 'banner' })
  local lights_ne = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local lights_nw = E.wall_list('nw', { 'sconce', 'lantern', 'torch' })
  E.dress_wall('ne', nil, hangs_ne, lights_ne, 6, 2)
  E.dress_wall('nw', nil, hangs_nw, lights_nw, 6, 1)
end

local function layout_abbey_garden(E) extra_layouts.cloister(E) end

local layouts = {
  castle = layout_castle,
  corridor = layout_corridor,
  dining = layout_dining,
  kitchen = layout_kitchen,
  bedroom = layout_bedroom,
  barracks = layout_barracks,
  armory = layout_armory,
  prison = layout_prison,
  chapel = layout_chapel,
  catacombs = layout_catacombs,
  castle_feast = layout_castle_feast,
  castle_guard = layout_barracks,
  castle_chapel = layout_chapel,
  castle_chamber = layout_castle_chamber,
  castle_garden = layout_garden,
  abbey_garden = layout_abbey_garden,
}
for name, fn in pairs(extra_layouts) do layouts[name] = fn end
layouts.abbey_scriptorium = layouts.library
layouts.abbey_refectory = layout_dining
layouts.abbey_kitchen = layout_kitchen
layouts.abbey_dorm = layout_bedroom
layouts.abbey_church = layout_chapel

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
  -- Closed rooms keep non-protected floor apart from door and stair cells: free pockets that only open through
  -- protected cells cannot be reached by the monsters, so they are cut out of the footprint.
  local pruned = {}
  if not role.open then
    local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
    local seen, comps = {}, {}
    local function free(idx)
      return E.floor_at[idx] ~= nil and not E.protected_cells[idx] and
        not E.blocked[idx] and E.cell_obj[idx] == nil
    end
    for lr = 1, h do
      for lc = 1, w do
        local idx = idx_at(lr, lc)
        if free(idx) and not seen[idx] then
          seen[idx] = true
          local comp, q, head = { idx }, { { lr, lc } }, 1
          while head <= #q do
            local at = q[head]
            head = head + 1
            for i = 1, 4 do
              local nr, nc = at[1] + dirs[i][1], at[2] + dirs[i][2]
              if inside(nr, nc) then
                local n = idx_at(nr, nc)
                if not seen[n] and free(n) then
                  seen[n] = true
                  comp[#comp + 1] = n
                  q[#q + 1] = { nr, nc }
                end
              end
            end
          end
          comps[#comps + 1] = comp
        end
      end
    end
    if #comps > 1 then
      local best = 1
      for i = 2, #comps do
        if #comps[i] > #comps[best] then best = i end
      end
      for i = 1, #comps do
        if i ~= best then
          for j = 1, #comps[i] do
            local idx = comps[i][j]
            pruned[#pruned + 1] = idx
            E.floor_at[idx] = nil
            E.blocked[idx] = true
            if E.room_at ~= nil then E.room_at[idx] = nil end
          end
        end
      end
    end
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
    return (state // 65536) % math.max(1, n)
  end
  local profile = kDifficulty.profile(E.difficulty)
  local fraction = (role.open and 0.34 or 0.30) * profile.shape
  if fraction > 0.55 then fraction = 0.55 end
  if fraction < 0.10 then fraction = 0.10 end
  local cap = math.max(1, math.floor(w * h * fraction))
  local carve, count = {}, 0
  local fixed = room.role == 'abbey_garden'
  local function mark(lr, lc)
    if fixed or count >= cap or not inside(lr, lc) then return false end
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
  local wild = room.role == 'forest' or room.role == 'forest_deep'
  if role.open and not wild then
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
        if horiz and (p.side == 'left' or p.side == 'right') then
          lane = p.foot_r - y0 + 1
          break
        elseif not horiz and (p.side == 'top' or p.side == 'bottom') then
          lane = p.foot_c - x0 + 1
          break
        end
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
  elseif not wild and w >= 5 and h >= 5 and srnd(2) == 0 then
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
  if count > 0 or #pruned > 0 then
    for i = 1, #pruned do
      local idx = pruned[i]
      E.cell_wall_ne[idx], E.cell_wall_nw[idx] = nil, nil
      E.cell_wall_se[idx], E.cell_wall_sw[idx] = nil, nil
      E.cell_wallprop[idx], E.cell_obj[idx] = nil, nil
      E.cell_surf[idx], E.cell_rug[idx] = nil, nil
    end
    if count > 0 then
      for i = 1, #removed do
        local idx = removed[i]
        E.cell_wall_ne[idx], E.cell_wall_nw[idx] = nil, nil
        E.cell_wall_se[idx], E.cell_wall_sw[idx] = nil, nil
        E.cell_wallprop[idx], E.cell_obj[idx] = nil, nil
        E.cell_surf[idx], E.cell_rug[idx] = nil, nil
      end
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
  count = count + #pruned
  if not role.open then
    local theme = room.role
    local map_rows = E.rows or (y0 + h - 1)
    local map_cols = E.cols or (x0 + w - 1)
    local function solid(r, c)
      if r < 1 or r > map_rows or c < 1 or c > map_cols then return false end
      return E.floor_at[E.index_of(r, c)] ~= nil
    end
    local function is_frame(name)
      return name ~= nil and (name:find('^door_') ~= nil or name:find('^arch_') ~= nil or
        name:find('^wood_gate') ~= nil)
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
              new_ne = 'wall_corner'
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
          E.cell_wall_se[idx] = (not right) and kRole.wall(theme, 'se', r, c) or nil
          E.cell_wall_sw[idx] = (not down) and kRole.wall(theme, 'sw', r, c) or nil
        end
      end
    end
  end
  return count
end

local role_names = kRole.names or {}

function M.counter_text(cleared, kills, world, levels, seed, room_id, days, level)
  local prefix = tostring(seed) .. ':'
  local total, seen, monsters = 0, 0, 0
  for i = 1, #world.rooms do
    local room = world.rooms[i]
    total = total + 1
    local rec = levels[prefix .. tostring(room.id)]
    if rec ~= nil then seen = seen + 1 end
    monsters = monsters + script.enemy_wanted(room.role, room.id, room.w, room.h, level)
  end
  local role = room_id ~= nil and world.rooms[room_id] and world.rooms[room_id].role
  local name = role_names[role]
  local suffix = (name ~= nil) and (' ' .. name) or ''
  local missions_done, missions_total = kMissions.counts(seed)
  return string.format('Day %d Cleared %d\nKills %d/%d\nRooms %d/%d%s\nMissions %d/%d\nCoins %d', days or 1,
                       cleared, kills, monsters, seen, total, suffix, missions_done, missions_total, kItems.coins())
end

local function wall_solid(name)
  return name ~= nil and name:find('^door_open') == nil and name:find('^arch_') == nil and
    name:find('^wood_gate') == nil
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
  local surface_lift = E.surface_lift
  local altar_lift = E.altar_lift
  local fa, bl, ix = E.floor_at, E.blocked, E.index_of

  local function inside(r, c)
    return r >= y0 and r <= y1 and c >= x0 and c <= x1
  end

  local reserved = M.portal_landing(E.portals, ix, E.cols, E.rows)

  local function free_cell(r, c)
    if not inside(r, c) then return nil end
    local pen = E.areas and E.areas.pen
    if pen ~= nil and r >= pen[1] and r <= pen[3] and c >= pen[2] and c <= pen[4] then return nil end
    local idx = ix(r, c)
    if fa[idx] == nil or bl[idx] or E.protected_cells[idx] or
       reserved[idx] or E.cell_obj[idx] ~= nil or
       (E.cell_wall_se and E.cell_wall_se[idx] ~= nil) or
       (E.cell_wall_sw and E.cell_wall_sw[idx] ~= nil) then
      return nil
    end
    return { r = r, c = c, idx = idx }
  end

  local function cabinet_name(name)
    if type(name) ~= 'string' then return false end
    return name:find('wardrobe', 1, true) ~= nil or name:find('armoire', 1, true) ~= nil or
      name:find('cupboard', 1, true) ~= nil or name:find('cabinet_', 1, true) ~= nil or
      name == 'cabinet' or name:find('sideboard', 1, true) ~= nil or
      name:find('chest_of_drawers', 1, true) ~= nil or name:find('bookcase_carved', 1, true) ~= nil
  end

  local function cabinet_back(name)
    if name:find('_facing_se', 1, true) or name:find('_ne_sw', 1, true) then return 'nw' end
    if name:find('_facing_sw', 1, true) or name:find('_nw_se', 1, true) then return 'ne' end
    if name:find('_facing_nw', 1, true) then return 'se' end
    if name:find('_facing_ne', 1, true) then return 'sw' end
    return nil
  end

  local function plain_wall_name(name)
    return type(name) == 'string' and
      (name == 'wall_ne' or name == 'wall_nw' or name:find('^wall_plain_') ~= nil or
       name:find('^wall_cracked_') ~= nil or name:find('^wall_reinforced_') ~= nil)
  end

  local function cell_has_wall(r, c)
    local idx = ix(r, c)
    return (E.cell_wall_ne and E.cell_wall_ne[idx]) or (E.cell_wall_nw and E.cell_wall_nw[idx]) or
      (E.cell_wall_se and E.cell_wall_se[idx]) or (E.cell_wall_sw and E.cell_wall_sw[idx])
  end

  local function cabinet_backed(r, c, name)
    local idx = ix(r, c)
    local walls = {
      ne = E.cell_wall_ne and E.cell_wall_ne[idx] or nil,
      nw = E.cell_wall_nw and E.cell_wall_nw[idx] or nil,
      se = E.cell_wall_se and E.cell_wall_se[idx] or nil,
      sw = E.cell_wall_sw and E.cell_wall_sw[idx] or nil,
    }
    local back = cabinet_back(name)
    if back ~= nil then
      if not plain_wall_name(walls[back]) then return false end
      for edge, wall in pairs(walls) do
        if edge ~= back and wall ~= nil then return false end
      end
      return true
    end
    if plain_wall_name(walls.ne) and walls.nw == nil and walls.se == nil and walls.sw == nil then return true end
    if plain_wall_name(walls.nw) and walls.ne == nil and walls.se == nil and walls.sw == nil then return true end
    return false
  end

  local function adjacent_cabinet(r, c)
    local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
    for i = 1, 4 do
      local nr, nc = r + dirs[i][1], c + dirs[i][2]
      if nr >= 1 and nr <= E.rows and nc >= 1 and nc <= E.cols then
        local other = E.cell_obj[ix(nr, nc)]
        if cabinet_name(other) then return true end
      end
    end
    return false
  end

  local function place(r, c, name, surface, lift)
    if name == nil then return false end
    local cell = free_cell(r, c)
    if cell == nil then return false end
    if cabinet_name(name) and not cabinet_backed(cell.r, cell.c, name) and
       (cell_has_wall(cell.r, cell.c) or not adjacent_cabinet(cell.r, cell.c)) then
      return false
    end
    local i = cell.idx
    E.cell_obj[i] = name
    if kRole.is_passable(name) then
      if surface ~= nil and #surface > 0 then
        E.cell_surf[i] = surface_items(surface, lift or surface_lift)
      end
      return true
    end
    bl[i] = true
    local r0, c0 = (i - 1) // E.cols + 1, (i - 1) % E.cols + 1
    local p = false
    local function e(n) if fa[n] and not bl[n] and not E.portal_at[n] then p = p or E.protected_cells[n] end end
    if c0 > 1 then e(i - 1) end
    if c0 < E.cols then e(i + 1) end
    if r0 > 1 then e(i - E.cols) end
    if r0 < E.rows then e(i + E.cols) end
    if (p and not (E.role and E.role.open)) or not E.path_exists() then
      E.cell_obj[i] = nil
      bl[i] = false
      return false
    end
    if surface ~= nil and #surface > 0 then
      E.cell_surf[i] = surface_items(surface, lift or surface_lift)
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
    local idx = ix(r, c)
    if fa[idx] == nil or E.protected_cells[idx] then return false end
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
        local idx = ix(r, c)
        if fa[idx] ~= nil then
          local edge
          if side == 'top' then
            edge = (r == y0) or (fa[ix(r - 1, c)] == nil)
          elseif side == 'bottom' then
            edge = (r == y1) or (fa[ix(r + 1, c)] == nil)
          elseif side == 'left' then
            edge = (c == x0) or (fa[ix(r, c - 1)] == nil)
          elseif side == 'right' then
            edge = (c == x1) or (fa[ix(r, c + 1)] == nil)
          end
          if edge then out[#out + 1] = { r = r, c = c } end
        end
      end
    end
    return out
  end

  local function wall_ok(edge, r, c)
    local idx = ix(r, c)
    -- **A door is never covered**: no prop hangs on the wall beside a portal landing, either side.
    if E.protected_cells[idx] or reserved[idx] or E.cell_wallprop[idx] ~= nil then return false end
    local name = ((edge == 'ne') and E.cell_wall_ne[idx] or E.cell_wall_nw[idx]) or ''
    if name:sub(-#edge - 1) ~= '_' .. edge then return false end
    return name:find('^wall_') ~= nil
  end

  local function plain_wall_at(idx, edge)
    local name = ((edge == 'ne') and E.cell_wall_ne[idx] or E.cell_wall_nw[idx]) or ''
    return name == 'wall_' .. edge or name:find('^wall_plain_') ~= nil or
           name:find('^wall_cracked_') ~= nil or name:find('^wall_reinforced_') ~= nil
  end

  local function wall_put(edge, r, c, name)
    local fire = name:find('fireplace', 1, true) ~= nil
    local idx = ix(r, c)
    if wall_ok(edge, r, c) and (not fire or plain_wall_at(idx, edge)) then
      E.cell_wallprop[idx] = name
      return true
    end
    if not fire then return false end
    local best, bd = nil, nil
    local slots = E.wall_slots(edge)
    for i = 1, #slots do
      local s = slots[i]
      local si = ix(s.r, s.c)
      if wall_ok(edge, s.r, s.c) and plain_wall_at(si, edge) then
        local d = math.abs(s.r - r) + math.abs(s.c - c)
        if best == nil or d < bd then best, bd = s, d end
      end
    end
    if best == nil then return false end
    E.cell_wallprop[ix(best.r, best.c)] = name
    return true
  end

  local function wall_slots(edge)
    local out = {}
    for r = y0, y1 do
      for c = x0, x1 do
        local idx = ix(r, c)
        if fa[idx] ~= nil then
          local open
          if edge == 'ne' then
            open = (r == y0) or (fa[ix(r - 1, c)] == nil)
          else
            open = (c == x0) or (fa[ix(r, c - 1)] == nil)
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

  local function side_has_solid(r, c)
    local function solid(nr, nc)
      if not inside(nr, nc) then return false end
      local idx = ix(nr, nc)
      return fa[idx] ~= nil and bl[idx]
    end
    return solid(r - 1, c) or solid(r + 1, c) or solid(r, c - 1) or solid(r, c + 1)
  end

  local function fill_side(side, names, step, offset, limit)
    if names == nil or #names == 0 then return 0 end
    local cells = side_cells(side)
    local n, k = 0, 0
    step, offset = step or 1, offset or 1
    for i = offset, #cells, step do
      if n >= (limit or #cells) then break end
      local cell = cells[i]
      local name = names[(k % #names) + 1]
      -- A wall piece never hugs a solid prop or the piece of an adjacent wall: furniture stays spread.
      -- Cabinets are placed by their own wall or neighbour rule in place(), so a wall-backed cabinet may stand
      -- beside a bed or table.
      if (kRole.is_passable(name) or cabinet_name(name) or not side_has_solid(cell.r, cell.c)) and
         place(cell.r, cell.c, name) then
        n, k = n + 1, k + 1
      end
    end
    return n
  end

  local function jail_cell(r, c)
    if not inside(r, c) then return false end
    local idx = ix(r, c)
    if fa[idx] == nil or E.protected_cells[idx] or bl[idx] or
       E.cell_obj[idx] ~= nil or reserved[idx] then
      return false
    end
    local old_ne, old_nw, old_floor = E.cell_wall_ne[idx], E.cell_wall_nw[idx], fa[idx]
    local new_ne, new_nw = old_ne, old_nw
    if c == x0 and old_ne == nil then
      new_ne = 'door_barred_ne'
    elseif r == y0 and old_nw == nil then
      new_nw = 'door_barred_nw'
    elseif old_ne == nil and old_nw == nil then
      new_ne, new_nw = 'door_barred_ne', 'door_barred_nw'
    else
      return false
    end
    bl[idx] = true
    E.cell_wall_ne[idx] = new_ne
    E.cell_wall_nw[idx] = new_nw
    fa[idx] = (rnd(2) == 0) and 'floor_grate' or 'floor_cracked'
    if E.path_exists() then return true end
    bl[idx] = false
    E.cell_wall_ne[idx] = old_ne
    E.cell_wall_nw[idx] = old_nw
    fa[idx] = old_floor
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
  kDialogue.place_room(E)
  room.shape = encode_shape(E)
  if E.rec ~= nil then E.rec.shape = room.shape end
  return carved
end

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
