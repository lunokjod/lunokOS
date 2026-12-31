local M = {}
local castle = require('layouts_castle')
local abbey = require('layouts_abbey')
local anchors = require('tile_anchors')
local kTrestleLift = 49 -- top surface of the plain feast trestle

local function variant(list, r, c)
  return list[((r * 3 + c * 5) % #list) + 1]
end

-- **Two pools of names in one** (a plant catalogue and a few names of the room): a copy, so neither list is written.
local function join_lists(a, b)
  local out = {}
  for i = 1, #a do out[#out + 1] = a[i] end
  for i = 1, #b do out[#out + 1] = b[i] end
  return out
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

-- **The shrubs of the border**: a second pass with the bushes of the catalogue fills the gaps the trees leave, so
-- the edge of an open room is a varied thicket and not a line of oaks.
local function border_shrubs(E, shrubs, chance)
  local sides = { 'top', 'bottom', 'left', 'right' }
  for s = 1, #sides do
    local cells = E.side_cells(sides[s])
    for i = 1, #cells do
      if E.rnd(100) < chance then
        E.place(cells[i].r, cells[i].c, E.pick(shrubs))
      end
    end
  end
end

-- **The pen of the sheep**: a ring of fence round a court of four cells with one cell left open for the gate, on the
-- clear four-by-four block nearest the front left of the room. The court is marked in `E.areas.pen`, so the flock
-- walks into it at Vespers and out of it at Lauds, and `room_gen` reserves it from later props. A cell the layout
-- cannot take (a path, a door, another prop) only opens the ring further. A room with no clear court has no pen.
function M.pen(E)
  if E.x1 - E.x0 < 3 or E.y1 - E.y0 < 3 then return false end
  local base_r, base_c = E.y1 - 3, math.min(E.x0 + 2, E.x1 - 3)
  local r0, c0, best_ring, best_d = nil, nil, -1, nil
  for r = E.y0, E.y1 - 3 do
    for c = E.x0, E.x1 - 3 do
      local court_ok = true
      for rr = r + 1, r + 2 do
        for cc = c + 1, c + 2 do
          if E.free_cell(rr, cc) == nil then court_ok = false; break end
        end
        if not court_ok then break end
      end
      if court_ok then
        local ring = 0
        for cc = c, c + 3 do
          if E.free_cell(r, cc) ~= nil then ring = ring + 1 end
          if E.free_cell(r + 3, cc) ~= nil then ring = ring + 1 end
        end
        for rr = r + 1, r + 2 do
          if E.free_cell(rr, c) ~= nil then ring = ring + 1 end
          if E.free_cell(rr, c + 3) ~= nil then ring = ring + 1 end
        end
        local d = math.abs(r - base_r) + math.abs(c - base_c)
        if ring > best_ring or (ring == best_ring and (best_d == nil or d < best_d)) then
          r0, c0, best_ring, best_d = r, c, ring, d
        end
      end
    end
  end
  if r0 == nil then return false end
  local gate = c0 + 1
  for c = c0, c0 + 3 do
    E.place(r0, c, 'fence_ne')
    if c ~= gate then E.place(r0 + 3, c, 'fence_se') end
  end
  for r = r0 + 1, r0 + 3 do
    E.place(r, c0, 'fence_nw')
    E.place(r, c0 + 3, 'fence_sw')
  end
  if E.areas ~= nil then E.areas.pen = { r0 + 1, c0 + 1, r0 + 2, c0 + 2 } end
  return true
end

local function layout_village(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local cobbles = { 'floor_cobble' }
  for r = y0, y1 do
    for c = x0, x1 do
      if math.abs(r - E.cy) + math.abs(c - E.cx) <= 2 then
        paint(E, r, c, variant(cobbles, r, c))
      end
    end
  end
  local buildings = { 'building' }
  local spots = { { y0 + 1, x0 + 1 }, { y0 + 1, x1 - 1 },
                  { y1 - 1, x0 + 1 }, { y1 - 1, x1 - 1 } }
  for i = 1, 3 do
    local b = buildings[E.rnd(#buildings) + 1]
    E.place_any(E.near(spots[i][1], spots[i][2]), b)
  end
  local props = { 'stall', 'cart', 'trough', 'hay_bale', 'crate_stack', 'signpost', 'lantern' }
  local placed = 0
  for _, cell in ipairs(E.near(E.cy, E.cx)) do
    if placed >= 4 then break end
    if E.place(cell.r, cell.c, E.pick(props)) then placed = placed + 1 end
  end
  border_trees(E, E.plants.any, 40)
  border_shrubs(E, E.plants.bushes, 30)
end

local function layout_farm(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local crops = { 'floor_crops_ne_sw', 'floor_crops_nw_se' }
  local plowed = { 'floor_plowed_ne_sw', 'floor_plowed_nw_se' }
  local dirt = { 'floor_dirt' }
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
  M.pen(E)
  E.place_any(E.near(y0 + 1, x0 + 1), 'building')
  E.place_any(E.near(y0 + 1, x1 - 1), 'building')
  local props = { 'hay_bale', 'trough', 'cart', 'well_roofed', 'crate_stack' }
  local placed = 0
  for _, cell in ipairs(E.near(E.cy, E.cx)) do
    if placed >= 3 then break end
    if E.place(cell.r, cell.c, E.pick(props)) then placed = placed + 1 end
  end
  border_trees(E, E.plants.any, 30)
  border_shrubs(E, E.plants.bushes, 30)
  if E.areas ~= nil then
    E.areas.field = { y0 + 1, x0 + 1, y1 - 1, x1 - 1, 'floor_crops floor_plowed' }
    E.areas.home = { y0, x0, math.min(y1, y0 + 4), math.min(x1, x0 + 4) }
  end
end

-- **The stable**: the cobbled aisle down the middle and the straw beds of the stalls on both sides, the stall
-- boxes of the back wall with their troughs, the hay at hand, the cart and the pump on the far side and the
-- bridles and the forks on the timber wall. The cattle sleep on the straw (`areas.home`).
local function layout_stable(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local aisle = E.cx
  for r = y0, y1 do
    for c = x0, x1 do
      paint(E, r, c, (c == aisle) and 'floor_cobble' or 'floor_grate')
    end
  end
  for r = y0 + 1, y1 - 1 do E.rug(r, aisle, 'rug_straw') end
  local boxes = 0
  for c = x0 + 2, x1 - 1, 3 do
    if boxes >= 3 then break end
    if E.place(y0, c, 'stall') then
      boxes = boxes + 1
      E.place(y0, c + 1, 'trough')
      E.place(y0 + 1, c, 'hay_bale')
    end
  end
  E.place_any(E.near(y1 - 1, x0 + 1), 'cart')
  E.place_any(E.near(y1 - 1, x1 - 1), 'well_open')
  E.fill_side('left', { 'barrel', 'crate', 'sack' }, 2, 1, 3)
  E.fill_side('top', { 'crate', 'basket' }, 4, 3, 2)
  local ne_hang = E.wall_list('ne', { 'chains', 'weapon_rack', 'banner', 'shield' })
  local ne_light = E.wall_list('ne', { 'torch', 'lantern', 'sconce' })
  local nw_hang = E.wall_list('nw', { 'chains', 'weapon_rack', 'banner', 'shield' })
  local nw_light = E.wall_list('nw', { 'torch', 'lantern', 'sconce' })
  E.dress_wall('ne', nil, ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', nil, nw_hang, nw_light, 5, 1)
  if E.areas ~= nil then
    E.areas.home = { y0 + 1, x0 + 1, y0 + 2, x1 - 1 }
  end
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
    E.floor_at[idx] = 'floor_water'
  end
  local sand = { 'floor_sand' }
  for idx in pairs(bank) do
    if not water[idx] and not E.protected_cells[idx] then
      local r, c = (idx - 1) // E.cols + 1, (idx - 1) % E.cols + 1
      E.floor_at[idx] = variant(sand, r, c)
    end
  end
  local rocks = join_lists({ 'boulder', 'rubble' }, E.plants.bushes)
  border_trees(E, rocks, 35)
  border_trees(E, E.plants.any, 30)
end

local function layout_mountain(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local peaks = { 'boulder' }
  local sides = { 'top', 'bottom', 'left', 'right' }
  for s = 1, #sides do
    local cells = E.side_cells(sides[s])
    for i = 1, #cells do
      if E.rnd(100) < 45 then E.place(cells[i].r, cells[i].c, E.pick(peaks)) end
    end
  end
  local rocks = { 'boulder', 'rubble', 'bush' }
  local placed = 0
  for _, cell in ipairs(E.near(E.cy, E.cx)) do
    if placed >= 4 then break end
    if E.place(cell.r, cell.c, E.pick(rocks)) then placed = placed + 1 end
  end
  E.place_any(E.near(y0 + 1, E.cx), 'cliff')
  E.place_any(E.near(y1 - 1, E.cx), 'cliff')
  for r = y0, y1 do
    for c = x0, x1 do
      if E.rnd(100) < 18 then paint(E, r, c, 'floor_gravel') end
    end
  end
end

local function layout_shrine(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local cobbles = { 'floor_cobble' }
  for r = y0, y1 do
    for c = x0, x1 do
      if math.abs(c - E.cx) <= 1 then paint(E, r, c, variant(cobbles, r, c)) end
    end
  end
  E.place_any(E.near(y0 + 1, E.cx), 'building')
  local fences = { 'fence_ne', 'fence_nw',
                   'fence_se', 'fence_sw' }
  for i = 1, 3 do
    E.place_any(E.near(y1 - 1, x0 + 1 + i * 2), fences[i])
  end
  E.place_any(E.near(E.cy, x0 + 1), 'coffin_closed_ne_sw')
  E.place_any(E.near(E.cy, x1 - 1), 'sarcophagus_effigy_ne_sw')
  border_trees(E, { 'tree_dead', 'tree_dead', 'tree_oak' }, 35)
end

local function layout_ruins(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local columns = { 'column' }
  local n = 0
  for r = y0 + 1, y1 - 1, 2 do
    n = n + 1
    E.place(r, x0 + 1, columns[(n % #columns) + 1])
    E.place(r, x1 - 1, columns[((n + 1) % #columns) + 1])
  end
  E.place_any(E.near(y0 + 1, E.cx), 'sarcophagus_effigy_ne_sw')
  E.place_any(E.near(y1 - 1, E.cx), 'coffin_closed_ne_sw')
  E.fill_side('left', { 'rubble', 'column' }, 4, 2, 2)
  E.fill_side('right', { 'rubble', 'column' }, 4, 2, 2)
  E.fill_side('bottom', { 'rubble', 'chest' }, 5, 2, 2)
  local hang = E.wall_list('ne', { 'skull', 'chains', 'banner' })
  local light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local hang_nw = E.wall_list('nw', { 'skull', 'chains', 'banner' })
  local light_nw = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', nil, hang, light, 5, 2)
  E.dress_wall('nw', nil, hang_nw, light_nw, 5, 1)
end

local function layout_traps(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local traps = { { E.cy, E.cx - 2 }, { E.cy, E.cx + 2 },
                  { E.cy - 2, E.cx }, { E.cy + 2, E.cx } }
  for i = 1, #traps do
    E.place(traps[i][1], traps[i][2], 'crate')
  end
  E.place_any(E.near(y0 + 1, E.cx - 2), 'floor_slab_a')
  E.place_any(E.near(y0 + 1, E.cx + 2), 'floor_slab_a')
  E.place_any(E.near(y1 - 1, E.cx), 'chest')
  for r = E.cy - 1, E.cy + 1 do
    for c = E.cx - 1, E.cx + 1 do
      if math.abs(r - E.cy) + math.abs(c - E.cx) <= 1 then
        paint(E, r, c, 'floor_grate')
      end
    end
  end
  E.fill_side('left', { 'crate', 'barrel', 'weapon_rack_ne' }, 3, 1, 2)
  E.fill_side('right', { 'crate', 'weapon_rack_nw', 'barrel' }, 3, 2, 2)
  E.fill_side('bottom', { 'rubble', 'crate' }, 4, 1, 2)
  local hang = E.wall_list('ne', { 'chains', 'skull', 'banner' })
  local light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local hang_nw = E.wall_list('nw', { 'chains', 'skull', 'banner' })
  local light_nw = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', nil, hang, light, 5, 2)
  E.dress_wall('nw', nil, hang_nw, light_nw, 5, 1)
end

local function layout_alchemist(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local bench_surface = { 'potion_round', 'potion_flat', 'bottle_rack_nw_se',
                          'mortar_pestle_ne_sw', 'alchemy', 'book_open_ne_sw' }
  local bench = E.place_any(E.row_order(y0, E.cx), 'workbench_nw_se', bench_surface, E.surface_lift)
  if bench == nil then
    bench = E.place_any(E.near(E.cy, E.cx), 'workbench_nw_se', bench_surface, E.surface_lift)
  end
  E.fill_side('top', { 'shelf_stocked_nw_se', 'bookcase_filled_nw_se', 'cabinet_ne_sw' }, 2, 2, 3)
  E.fill_side('left', { 'shelf_stocked_nw_se', 'bookcase_filled_nw_se', 'cabinet_nw_se' }, 2, 1, 3)
  E.fill_side('bottom', { 'crate', 'barrel' }, 3, 1, 2)
  E.fill_side('right', { 'cabinet_nw_se', 'barrel', 'crate' }, 3, 2, 2)
  E.place_any(E.near(E.cy, E.cx), 'table',
    { 'potion_round', 'potion_flat', 'alchemy', 'balance_scale_nw_se',
      'scroll_rolled', 'books_stack' }, E.surface_lift)
  E.place_any(E.near(y1 - 1, x1 - 1), 'chest')
  E.place_any(E.near(y0 + 1, x0 + 1), 'brazier')
  E.rug(E.cy, E.cx, 'rug_checker')
  local hang = E.wall_list('ne', { 'banner', 'chains', 'skull' })
  local light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local hang_nw = E.wall_list('nw', { 'banner', 'chains', 'skull' })
  local light_nw = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', nil, hang, light, 5, 2)
  E.dress_wall('nw', nil, hang_nw, light_nw, 5, 1)
end

local function layout_workshop(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  E.place_any(E.row_order(y0, E.cx - 2), 'crate')
  E.place_any(E.row_order(y0, E.cx + 2), 'crate')
  E.place_any(E.near(E.cy, E.cx), 'workbench_nw_se',
    { 'sack', 'basket', 'scroll_rolled', 'mortar_pestle_ne_sw' }, E.surface_lift)
  E.fill_side('left', { 'shelf_stocked_nw_se', 'cabinet_nw_se', 'basket' }, 2, 1, 3)
  E.fill_side('top', { 'shelf_stocked_nw_se', 'shelf_empty_nw_se' }, 2, 2, 2)
  E.fill_side('bottom', { 'barrel', 'crate' }, 3, 1, 2)
  E.fill_side('right', { 'barrel', 'crate', 'sack' }, 3, 2, 2)
  E.rug(E.cy, E.cx, 'rug_straw')
  if E.areas ~= nil then
    E.areas.table = { y0 + 1, x0 + 1, y1 - 1, x1 - 1 }
  end
  local hang = E.wall_list('ne', { 'banner', 'chains' })
  local light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local hang_nw = E.wall_list('nw', { 'banner', 'chains' })
  local light_nw = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', nil, hang, light, 5, 2)
  E.dress_wall('nw', nil, hang_nw, light_nw, 5, 1)
end

local function layout_tavern(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local plates = { 'castle_table_roast_nw_se', 'castle_table_cheese_nw_se', 'plate_bread_nw_se',
                   'castle_table_bread_nw_se', 'castle_table_fruit_basket' }
  local cups = { 'tankard_wood', 'castle_table_goblet', 'goblet_ornate', 'castle_table_silver_plate' }
  local extras = { 'dice_pair', 'chessboard', 'castle_table_candelabra_nw_se',
                   'castle_table_flower_vase_roses', 'castle_table_spice_jar', 'castle_table_urn' }
  local rugs = { 'rug_bordered', 'rug_carpet', 'rug_striped', 'rug_checker' }
  -- **The counter**: workbenches with the shelves and the bottle rack behind and stools on a straw rug in front.
  local bar_r = y0 + 1
  local bar = {}
  for k = 0, math.min(1, w - 4) do
    local c = x0 + 1 + k
    if E.place(bar_r, c, 'workbench_nw_se',
        { cups[(k % #cups) + 1], plates[(k % #plates) + 1] }, kTrestleLift) then
      bar[#bar + 1] = c
      E.place(bar_r + 1, c, 'stool_wood')
      E.rug(bar_r + 1, c, 'rug_straw')
    end
  end
  if #bar > 0 then
    local lc, rc = bar[1], bar[#bar]
    E.place(bar_r, lc - 1, 'barrel')
    E.place(bar_r, rc + 1, 'barrel')
    E.place(y0, lc, 'shelf_stocked_nw_se')
    E.place(y0, rc, 'bottle_rack_nw_se')
  end
  -- **The hearth**: the fire in the NE wall with the cook pot and the candelabra beside it, a bench in front.
  E.place(y0, E.cx - 1, 'pot_stone')
  E.place(y0, E.cx + 1, 'candelabra')
  E.place_any(E.near(y0, E.cx + 1), 'firewood')
  E.place(y0 + 2, E.cx, 'bench')
  E.rug(y0 + 2, E.cx, 'rug_round')
  -- **Two trestle tables** of two cells on opposite halves, each with chairs and benches, a stool at its end and
  -- a rug of its own.
  local bands = {}
  for r = y0 + 3, y1 - 2, 3 do bands[#bands + 1] = r end
  if #bands == 0 then bands[1] = E.cy end
  for i = 1, #bands do
    local r = bands[i]
    local mid = (E.rnd(2) == 0) and (x0 + 2) or (x1 - 2)
    local cell = E.place_any(E.row_order(r, mid), 'table',
      { plates[(i % #plates) + 1], cups[(i % #cups) + 1] }, kTrestleLift)
    if cell ~= nil then
      local c = cell.c
      local rugName = rugs[(i % #rugs) + 1]
      E.rug(r, c, rugName)
      E.place(r, c + 1, 'table', { extras[(i % #extras) + 1], cups[(i % #cups) + 1] }, kTrestleLift)
      E.rug(r, c + 1, rugName)
      E.place(r - 1, c, 'chair')
      E.place(r - 1, c + 1, 'chair')
      E.place(r + 1, c, 'bench')
      E.place(r + 1, c + 1, 'bench')
      E.place(r, c - 1, 'stool_wood')
      E.place(r, c + 2, 'stool_wood')
    end
  end
  -- **The stores**: the barrels, the crates, the sacks, the baskets and the chest kept round the walls the counter
  -- and the tables leave free.
  E.fill_side('left', { 'barrel', 'shelf_stocked_nw_se', 'sack', 'crate' }, 3, 2, 3)
  E.fill_side('right', { 'shelf_stocked_nw_se', 'crate_stack', 'barrel', 'basket' }, 3, 2, 3)
  E.fill_side('bottom', { 'crate_stack', 'barrel', 'sack', 'basket' }, 3, 1, 3)
  E.fill_side('top', { 'shelf_empty_nw_se', 'barrel', 'chest' }, 4, 3, 2)
  local corners = { { y0 + 1, x0 + 1, 'barrel' }, { y0 + 1, x1 - 1, 'crate_stack' },
                    { y1 - 1, x0 + 1, 'sack' }, { y1 - 1, x1 - 1, 'chest' } }
  for i = 1, #corners do E.place(corners[i][1], corners[i][2], corners[i][3]) end
  -- **The wine tuns**: the big casks on their stands, kept in the corner the rest of the room leaves free.
  for _ = 1, 3 do E.place_any(E.near(y1 - 1, x1 - 1), 'tun') end
  local hang = E.wall_list('ne', { 'banner', 'tapestry', 'painting', 'shield', 'mirror', 'curtain' })
  local light = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local hang_nw = E.wall_list('nw', { 'banner', 'tapestry', 'painting', 'shield', 'mirror', 'curtain' })
  local light_nw = E.wall_list('nw', { 'sconce', 'lantern', 'torch' })
  E.dress_wall('ne', 'fireplace_ne', hang, light, 5, 2)
  E.dress_wall('nw', nil, hang_nw, light_nw, 5, 1)
  if E.areas ~= nil then
    E.areas.table = { y0 + 1, x0 + 1, y1 - 1, x1 - 1 }
    E.areas.hearth = { y0, x0, y0 + 2, x1 }
  end
end

local function layout_study(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local surfaces = { 'map_unrolled_nw_se', 'scroll_rolled', 'inkwell_quill', 'hourglass_wood',
                     'castle_table_chess_set_nw_se', 'castle_table_book_illuminated_nw_se',
                     'castle_table_sealed_letter_nw_se' }
  E.fill_side('top', { 'castle_bookcase_carved_facing_sw', 'bookcase_filled_nw_se' }, 1, 1, 4)
  E.fill_side('left', { 'castle_bookcase_carved_facing_se', 'bookcase_filled_ne_sw' }, 1, 1, 4)
  local table_cell = E.place_any(E.row_order(y0 + 2, E.cx), 'table',
    { surfaces[1], surfaces[2], surfaces[3], surfaces[5] }, E.surface_lift)
  if table_cell == nil then
    table_cell = E.place_any(E.near(E.cy, E.cx), 'table',
      { surfaces[1], surfaces[2], surfaces[6] }, E.surface_lift)
  end
  if table_cell ~= nil then
    local r, c = table_cell.r, table_cell.c
    E.place(r, c - 1, 'chair')
    E.place(r, c + 1, 'chair')
    E.place(r + 1, c, 'chair')
  end
  E.fill_side('left', { 'castle_sideboard_facing_se' }, 1, 1, 1)
  E.fill_side('top', { 'castle_chest_of_drawers_facing_sw' }, 1, 1, 1)
  E.place_any(E.near(y0 + 1, x1 - 1), 'castle_statue_bust_facing_sw')
  E.wall_put('ne', y0, E.cx, 'fireplace_ne')
  E.rug(E.cy, E.cx, 'rug_carpet')
  local hang = E.wall_list('ne', { 'painting', 'tapestry', 'curtain', 'mirror', 'shield' })
  local light = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local hang_nw = E.wall_list('nw', { 'painting', 'tapestry', 'curtain', 'mirror', 'shield' })
  local light_nw = E.wall_list('nw', { 'sconce', 'lantern', 'torch' })
  E.dress_wall('ne', nil, hang, light, 5, 2)
  E.dress_wall('nw', nil, hang_nw, light_nw, 5, 1)
end

local function layout_tower(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  E.place(E.cy, E.cx, 'platform')
  for i = 0, 3 do
    local r = E.cy + (i == 0 and -2 or i == 1 and 2 or 0)
    local c = E.cx + (i == 2 and -2 or i == 3 and 2 or 0)
    E.place(r, c, (i % 2 == 0) and 'railing_ne' or 'railing_sw')
  end
  E.place_any(E.near(y0 + 1, E.cx), 'stairs_up')
  E.place_any(E.near(y1 - 1, E.cx), 'stairs_up')
  E.place_any(E.near(E.cy, x0 + 1), 'bridge')
  E.place_any(E.near(E.cy, x1 - 1), 'bridge')
  E.fill_side('left', { 'column', 'brazier' }, 3, 1, 3)
  E.fill_side('right', { 'column', 'brazier' }, 3, 2, 3)
  local hang = E.wall_list('ne', { 'banner', 'shield', 'tapestry' })
  local light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local hang_nw = E.wall_list('nw', { 'banner', 'shield', 'tapestry' })
  local light_nw = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', nil, hang, light, 5, 2)
  E.dress_wall('nw', nil, hang_nw, light_nw, 5, 1)
end

-- **The wood grows in groves beside the path**: the forest room carries a path from the entrance to the crossroads
-- and from there to every door, so the trees stand in clusters along its shoulders and in the bands behind them,
-- with the open ground left between the groves and the piece of the plaza or the dead tree in the middle. The path cells are
-- protected and never blocked, and `E.place` refuses any tree that would close the way out of a free cell.
local function layout_forest(E, deep)
  local plants = E.plants
  -- **The deep wood draws every tree of the pack**: the wood, the garden ones and the dead tree, so no kind is
  -- repeated over the others.
  local trees = deep and join_lists(plants.any, plants.dead)
                      or  join_lists(plants.wood, plants.garden)
  -- **Only what the wood draws**: the trees, the shrubs and the ground of `kRole.plants` (the shared packs), a
  -- boulder, rubble and a young oak. No bone, no firewood and no ruin: the forest sheet draws none of them and the
  -- forest pack carries no name it cannot draw.
  local under = deep and join_lists(plants.bushes, join_lists(plants.ground, { 'tree_birch' }))
                       or  join_lists(plants.bushes, plants.ground)
  local open_pool = deep and join_lists(plants.bushes, { 'boulder', 'rubble', 'stump', 'log' })
                           or  join_lists(plants.bushes, { 'boulder', 'rubble', 'tree_oak' })
  local fa, ix, cols = E.floor_at, E.index_of, E.cols
  local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
  -- How far every floor cell is from the path.
  local dist, queue, head = {}, {}, 1
  local paths = {}
  for i = 1, #E.floor_cells do
    local idx = E.floor_cells[i]
    local name = fa[idx]
    if name ~= nil and name:find('^path_') ~= nil then
      dist[idx] = 0
      queue[#queue + 1] = idx
      local r, c = (idx - 1) // cols + 1, (idx - 1) % cols + 1
      paths[#paths + 1] = { (c - r) * 64, (c + r - 2) * 32 }
    end
  end
  if #queue == 0 then
    -- A wood with no path painted (a room whose doors were not linked) still grows around its centre.
    for i = 1, #E.floor_cells do
      local idx = E.floor_cells[i]
      if fa[idx] ~= nil and not E.blocked[idx] and not E.protected_cells[idx] then
        dist[idx] = 0
        queue[1] = idx
        break
      end
    end
  end
  while head <= #queue do
    local at = queue[head]
    head = head + 1
    local d = dist[at]
    local r, c = (at - 1) // cols + 1, (at - 1) % cols + 1
    for i = 1, 4 do
      local nr, nc = r + dirs[i][1], c + dirs[i][2]
      if E.inside(nr, nc) then
        local n = ix(nr, nc)
        if fa[n] ~= nil and not E.blocked[n] and dist[n] == nil then
          dist[n] = d + 1
          queue[#queue + 1] = n
        end
      end
    end
  end
  -- **The plaza of the crossroads**: the clearing —the room the dungeon starts in— paves a cobbled square round the
  -- crossroads with a piece of its own in the middle —a basin, a well, a statue, a column or a brazier— and the wood
  -- keeps off the paving.
  local plaza = {}
  if not deep then
    for r = math.max(E.y0, E.cy - 2), math.min(E.y1, E.cy + 2) do
      for c = math.max(E.x0, E.cx - 2), math.min(E.x1, E.cx + 2) do
        local idx = ix(r, c)
        if fa[idx] ~= nil and not E.blocked[idx] and E.portal_at[idx] == nil and E.cell_obj[idx] == nil then
          fa[idx] = 'floor_cobble'
          plaza[idx] = true
        end
      end
    end
    local mid = ix(E.cy, E.cx)
    if plaza[mid] then
      -- **The piece of the plaza is a thing of the wood**: a well, roofed or open, or the great stone of the
      -- clearing. The statues, the basin and the column are furniture of the castle and of the monastery, and the
      -- forest pack carries no tile of another room's pack.
      local centre = E.pick({ 'well_open', 'well_open', 'well_roofed', 'well_roofed', 'boulder', 'boulder' })
      E.cell_obj[mid], E.blocked[mid] = centre, true
    end
  end
  -- **The vegetable garden of one quadrant**: one of the four corners the ways leave grows crops and ploughed beds,
  -- with a trough and a hay bale at hand, and the wood keeps off it; the farmer works it by day (`areas.field`).
  local garden = {}
  if not deep then
    local quads = {
      { E.y0, E.x0, E.cy - 3, E.cx - 3 }, { E.y0, E.cx + 3, E.cy - 3, E.x1 },
      { E.cy + 3, E.x0, E.y1, E.cx - 3 }, { E.cy + 3, E.cx + 3, E.y1, E.x1 },
    }
    local q = quads[E.rnd(4) + 1]
    local crops = { 'floor_crops_ne_sw', 'floor_crops_nw_se' }
    local plowed = { 'floor_plowed_ne_sw', 'floor_plowed_nw_se' }
    local spots = {}
    for r = q[1], q[3] do
      for c = q[2], q[4] do
        local idx = ix(r, c)
        if fa[idx] ~= nil and not E.blocked[idx] and E.portal_at[idx] == nil and E.cell_obj[idx] == nil and
           not E.protected_cells[idx] then
          fa[idx] = (((c - q[2]) % 4) < 2) and variant(crops, r, c) or variant(plowed, r, c)
          garden[idx] = true
          spots[#spots + 1] = { r = r, c = c }
        end
      end
    end
    E.place_any(spots, 'trough')
    E.place_any(spots, 'hay_bale')
    if E.areas ~= nil then E.areas.field = { q[1], q[2], q[3], q[4], 'floor_crops floor_plowed' } end
  end
  -- A tree on the down-screen side of a path tile hides it; keep the wood on the far side and off the path.
  local function hides_path(r, c, name)
    if name == nil or name:find('^tree_') == nil then return false end
    local g = anchors.box(name)
    if g == nil then return false end
    local x = (c - r) * 64 - g[3]
    local y = (c + r - 2) * 32 - g[4]
    for i = 1, #paths do
      local p = paths[i]
      if p[1] > x and p[1] < x + g[1] and p[2] > y and p[2] < y + g[2] then return true end
    end
    return false
  end
  local used = {}
  for idx in pairs(plaza) do used[idx] = true end
  for idx in pairs(garden) do used[idx] = true end
  local function grove(r0, c0, size, limit)
    local made, q, h = 0, { { r = r0, c = c0 } }, 1
    while h <= #q and made < size do
      local at = q[h]
      h = h + 1
      local name = E.pick(trees)
      used[ix(at.r, at.c)] = true
      if not hides_path(at.r, at.c, name) and E.place(at.r, at.c, name) then made = made + 1 end
      for i = 1, 4 do
        local nr, nc = at.r + dirs[i][1], at.c + dirs[i][2]
        if E.inside(nr, nc) then
          local n = ix(nr, nc)
          local d = dist[n]
          if d ~= nil and d <= limit and not used[n] and E.free_cell(nr, nc) ~= nil then
            q[#q + 1] = { r = nr, c = nc }
          end
        end
      end
    end
  end
  -- **One tree of every kind the wood carries**: the deep wood shows all of them, so each kind is planted once, on a
  -- cell of its own away from the ways, and the bands around it grow groves of mixed trees — a clump of one kind
  -- read as the same tree over and over, the same neighbour four times.
  if deep then
    for i = 1, #trees do
      local kind = trees[i]
      for _ = 1, 60 do
        local idx = E.floor_cells[E.rnd(#E.floor_cells) + 1]
        local r, c = (idx - 1) // cols + 1, (idx - 1) % cols + 1
        local d = dist[idx]
        if d ~= nil and d >= 2 and not used[idx] and E.free_cell(r, c) ~= nil and
           not hides_path(r, c, kind) and E.place(r, c, kind) then
          used[idx] = true
          break
        end
      end
    end
  end
  -- **Three bands of the wood**: the shoulder of the path (one cell off it), the band behind it and the rest of the
  -- clearing. A seed grows a grove of two or three trees one cell further out than where it stands; the seeds are
  -- few and far apart, so the wood frames the path without hiding the floor. The deep wood is a wood all the way
  -- out, so its bands keep trees in every ring of the way instead of thinning to a bare ground.
  for i = 1, #E.floor_cells do
    local idx = E.floor_cells[i]
    local d = dist[idx]
    if d ~= nil and not used[idx] then
      local chance = 0
      if deep then
        if d == 1 then chance = 22 elseif d == 2 then chance = 10 elseif d == 3 then chance = 12 else chance = 12 end
      elseif d == 1 then chance = 22 elseif d == 3 then chance = 9 elseif d >= 4 then chance = 5 end
      local r, c = (idx - 1) // cols + 1, (idx - 1) % cols + 1
      if chance > 0 and E.free_cell(r, c) ~= nil and E.rnd(100) < chance then
        grove(r, c, 2 + E.rnd(2), d + 1)
      end
    end
  end
  for i = 1, #E.floor_cells do
    local idx = E.floor_cells[i]
    local d = dist[idx]
    if d ~= nil and not used[idx] then
      local r, c = (idx - 1) // cols + 1, (idx - 1) % cols + 1
      if E.free_cell(r, c) ~= nil and E.rnd(100) < ((d <= 2) and 30 or 18) then
        local name = E.pick((d <= 2) and under or open_pool)
        if not hides_path(r, c, name) then E.place(r, c, name) end
      end
    end
  end
  if deep and E.portals ~= nil then
    local ruins = { 'boulder', 'rubble', 'rubble', 'stump' }
    for i = 1, #E.portals do
      local p = E.portals[i]
      if p.kind == 'door' and p.foot_r ~= nil then
        local n = 0
        for _, cell in ipairs(E.near(p.foot_r, p.foot_c)) do
          if n >= 4 then break end
          if E.place(cell.r, cell.c, ruins[(n % #ruins) + 1]) then n = n + 1 end
        end
      end
    end
  end
  if E.role.feature ~= nil then
    local cells = {}
    if deep then
      -- The fallen tree of the deep wood stands in the wood, not at the crossing of its ways.
      for _ = 1, 24 do
        local idx = E.floor_cells[E.rnd(#E.floor_cells) + 1]
        if (dist[idx] or 0) >= 3 then
          cells[#cells + 1] = { r = (idx - 1) // cols + 1, c = (idx - 1) % cols + 1 }
        end
      end
    else
      cells[1] = { r = E.cy, c = E.cx }
      for _, cell in ipairs(E.near(E.cy, E.cx)) do cells[#cells + 1] = cell end
    end
    E.place_any(cells, E.pick(E.role.feature))
  end
  local bones = {}
  for _, cell in ipairs(E.near(E.cy, E.cx)) do
    if plaza[ix(cell.r, cell.c)] == nil then bones[#bones + 1] = cell end
  end
  E.place_any(bones, 'rubble')
  if deep then
    -- **The wood closes on itself**: floor the trees have shut in — no clearing two cells wide to walk in from the
    -- ways — is filled with trees, so the ground the deep wood shows is the clearing of its ways and the people and
    -- the monsters the room spawns never stand behind the wood.
      local open_cell = {}
    for i = 1, #E.floor_cells do
      local idx = E.floor_cells[i]
      if fa[idx] ~= nil and not E.blocked[idx] and E.portal_at[idx] == nil then open_cell[idx] = true end
    end
    local wide = {}
    for idx in pairs(open_cell) do
      local r, c = (idx - 1) // cols + 1, (idx - 1) % cols + 1
      for _, off in ipairs({ { 0, 0 }, { -1, 0 }, { 0, -1 }, { -1, -1 } }) do
        local r0, c0 = r + off[1], c + off[2]
        local a, b, d, e = ix(r0, c0), ix(r0 + 1, c0), ix(r0, c0 + 1), ix(r0 + 1, c0 + 1)
        if open_cell[a] and open_cell[b] and open_cell[d] and open_cell[e] then
          wide[a], wide[b], wide[d], wide[e] = true, true, true, true
        end
      end
    end
    local keep, reach, queue, head = {}, {}, {}, 1
    for idx in pairs(open_cell) do
      if E.protected_cells[idx] or wide[idx] then keep[idx] = true end
    end
    for idx in pairs(keep) do
      if E.protected_cells[idx] then reach[idx] = true; queue[#queue + 1] = idx end
    end
    while head <= #queue do
      local at = queue[head]
      head = head + 1
      local r, c = (at - 1) // cols + 1, (at - 1) % cols + 1
      for i = 1, 4 do
        local nr, nc = r + dirs[i][1], c + dirs[i][2]
        if E.inside(nr, nc) then
          local n = ix(nr, nc)
          if keep[n] and not reach[n] then reach[n] = true; queue[#queue + 1] = n end
        end
      end
    end
    for idx in pairs(open_cell) do
      if not reach[idx] then
        local r, c = (idx - 1) // cols + 1, (idx - 1) % cols + 1
        -- **The wood closes on itself and never on a landing**: the tree asks the room, and where the room says no
        -- — the approach of a door, the bay of a window — the cell stays floor.
        E.place(r, c, E.pick(trees))
        used[idx] = true
      end
    end
  end
end

M.forest = function(E) layout_forest(E, false) end
M.forest_deep = function(E) layout_forest(E, true) end
M.village = layout_village
M.farm = layout_farm
M.castle_stable = layout_stable
M.forest_stable = layout_stable
M.river = layout_river
M.mountain = layout_mountain
M.shrine = layout_shrine
M.ruins = layout_ruins
-- **The small library** (the scriptorium): rows of bookcases line the walls and the stack rows in the middle face
-- the aisle (two rows in rooms nine cells high or more, one in the smallest), and the open bands hold reading
-- tables with three clear sides, candles, books, plants and urns. The reading tables keep at least four cells
-- between them.
local function layout_library_small(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local cx, cy = E.cx, E.cy
  local function wall_cases(edge, names, along_cols)
    local cells = E.wall_slots(edge)
    table.sort(cells, function(a, b)
      if along_cols then
        if a.c ~= b.c then return a.c < b.c end
        return a.r < b.r
      end
      if a.r ~= b.r then return a.r < b.r end
      return a.c < b.c
    end)
    local k = E.rnd(#names)
    for i = 1, #cells do
      local cell = cells[i]
      local wall = ((edge == 'ne') and E.cell_wall_ne or E.cell_wall_nw)[E.index_of(cell.r, cell.c)] or ''
      if wall:find('^wall_') ~= nil and E.place(cell.r, cell.c, names[(k % #names) + 1]) then
        k = k + 1
      end
    end
  end
  wall_cases('ne', { 'bookcase_filled_nw_se', 'bookcase_filled_nw_se', 'shelf_stocked_nw_se',
                     'castle_bookcase_carved_facing_sw' }, true)
  wall_cases('nw', { 'bookcase_filled_ne_sw', 'bookcase_filled_ne_sw',
                     'castle_bookcase_carved_facing_se' }, false)
  E.fill_side('right', { 'castle_bookcase_carved_facing_nw' }, 2, 1, 3)
  E.fill_side('bottom', { 'castle_bookcase_carved_facing_ne' }, 2, 1, 3)
  local stack_rows = (h >= 9) and { cy - 1, cy + 1 } or { cy - 1 }
  for i = 1, #stack_rows do
    local r = stack_rows[i]
    local names = (r < cy) and { 'bookcase_filled_nw_se', 'bookcase_filled_nw_se', 'shelf_stocked_nw_se' }
                                or { 'bookcase_filled_ne_sw', 'bookcase_filled_ne_sw', 'shelf_stocked_nw_se' }
    local rot = E.rnd(#names)
    for c = x0 + 3, x1 - 3 do
      E.place(r, c, names[((c + i + rot) % #names) + 1])
    end
  end
  -- Reading tables are joined end to end; every table top carries a candelabra and every chair looks at the
  -- table it stands beside.
  local reading_surfaces = { 'inkwell_quill', 'hourglass_wood', 'castle_table_book_illuminated_nw_se',
                            'book_open_ne_sw', 'scroll_rolled', 'castle_table_flower_vase_roses' }
  local candle = 'castle_table_candelabra_nw_se'
  local plain_table = 'abbey_table_nw_se'
  local chair_faces = {
    { -1, 0, 'chair_abbey_facing_sw' },   -- a chair on the NE side looks SW at the table
    { 1, 0, 'chair_abbey_facing_ne' },    -- on the SW side it looks NE
    { 0, -1, 'chair_abbey_facing_se' },   -- on the NW side it looks SE
    { 0, 1, 'chair_abbey_facing_nw' },    -- on the SE side it looks NW
  }
  local tables = {}
  local function table_surface()
    local other = E.pick(reading_surfaces)
    if E.rnd(2) == 0 then return { candle, other } end
    return { other, candle }
  end
  -- A stool has no back to turn to the table: one seat in three around the reading tables is a stool, and the
  -- stools are the seats the monks take to sit and read.
  local seats = {}
  local function seat_name(facing)
    local roll = E.rnd(12)
    if roll < 3 then return E.pick({ 'stool_wood', 'stool', 'stool_wood' }) end
    if facing == 'chair_abbey_facing_sw' and roll >= 10 then return E.pick({ 'chair', 'throne' }) end
    return facing
  end
  local function seat_at(r, c, facing)
    local name = seat_name(facing)
    if not E.place(r, c, name) then return end
    if name == 'stool_wood' or name == 'stool' then seats[#seats + 1] = { r = r, c = c } end
  end
  local function seat_around(r, c, lo_r, hi_r, lo_c, hi_c)
    for i = 1, #chair_faces do
      local f = chair_faces[i]
      local nr, nc = r + f[1], c + f[2]
      if nr >= lo_r and nr <= hi_r and nc >= lo_c and nc <= hi_c then
        seat_at(nr, nc, f[3])
      end
    end
  end
  local function reading_run(r, c0, n)
    local made = {}
    for k = 0, n - 1 do
      if E.place(r, c0 + k, plain_table, table_surface(), E.surface_lift) then made[#made + 1] = c0 + k end
    end
    if #made == 0 then return false end
    for i = 1, #made do
      tables[#tables + 1] = { r, made[i] }
      seat_around(r, made[i], y0 + 1, y1 - 1, x0 + 1, x1 - 1)
    end
    return true
  end
  -- Joined tables down each clear band of floor, between the wall shelves and the stack rows.
  local bands = { { y0 + 1, cy - 2 }, { cy + 2, y1 - 1 } }
  for i = 1, #bands do
    local lo, hi = bands[i][1], bands[i][2]
    if lo <= hi then
      local r = lo
      if hi - lo >= 2 then r = lo + 1
      elseif hi > lo and E.rnd(2) == 0 then r = hi end
      local c = x0 + 1
      while c <= x1 - 2 do
        local n = 2 + E.rnd(2)
        local room = x1 - 1 - c
        if n > room then n = room end
        if n < 1 then break end
        if reading_run(r, c, n) then
          c = c + n + 3
        else
          c = c + 1
        end
      end
    end
  end
  -- Tables that take no chair stand against a wall.
  local function wall_table()
    local spots = {}
    for c = x0 + 1, x1 - 1 do
      if E.free_cell(y1, c) ~= nil then spots[#spots + 1] = { y1, c } end
      if E.free_cell(y0, c) ~= nil then spots[#spots + 1] = { y0, c } end
    end
    for r = y0 + 1, y1 - 1 do
      if E.free_cell(r, x1) ~= nil then spots[#spots + 1] = { r, x1 } end
      if E.free_cell(r, x0) ~= nil then spots[#spots + 1] = { r, x0 } end
    end
    if #spots == 0 then return end
    local s = spots[E.rnd(#spots) + 1]
    if E.place(s[1], s[2], plain_table, table_surface(), E.surface_lift) then
      tables[#tables + 1] = { s[1], s[2] }
    end
  end
  for i = 1, 2 do wall_table() end
  local clutter = { 'books_stack', 'scroll_rolled', 'book_open_ne_sw' }
  local laid = 0
  for i = 1, #tables do
    local t = tables[i]
    for _, cell in ipairs(E.near(t[1], t[2])) do
      if laid >= 6 then break end
      if math.abs(cell.r - t[1]) + math.abs(cell.c - t[2]) <= 2 and
         E.rnd(100) < 50 and E.place(cell.r, cell.c, E.pick(clutter)) then
        laid = laid + 1
      end
    end
  end
  local ends = { { cy, x0 + 1 }, { cy, x1 - 1 }, { y0 + 1, cx }, { y1 - 1, cx } }
  for i = 1, #ends do E.place_any(E.near(ends[i][1], ends[i][2]), 'candelabra') end
  -- No tree grows indoors: jars, pots and a bust in the corners of the hall.
  local plants = { { y0 + 1, x0 + 1, 'castle_floor_urn' }, { y0 + 1, x1 - 1, 'castle_statue_bust_facing_sw' },
                   { y1 - 1, x0 + 1, 'pot_stone' }, { y1 - 1, x1 - 1, 'castle_floor_urn' },
                   { y1 - 1, x1 - 2, 'pot' }, { y0 + 1, x0 + 2, 'pot' } }
  for i = 1, #plants do
    local p = plants[i]
    if not E.place(p[1], p[2], p[3]) then E.place_any(E.near(p[1], p[2]), p[3]) end
  end
  local pulpit = E.place_any(E.near(y0 + 1, x0 + 2), 'lectern_open_book_sw')
  E.place_any(E.near(y1 - 1, x1 - 2), 'lectern_open_book_sw')
  -- **The floor of the small library**: flagstones under the stack rows, the stone pavers of the reading bands,
  -- the star medallion at the crossing and a runner carpet over the aisle.
  for r = y0 + 1, y1 - 1 do
    for c = x0 + 1, x1 - 1 do
      if E.inside(r, c) then
        if r == cy - 1 or r == cy + 1 then paint(E, r, c, 'floor_slab_c') else paint(E, r, c, 'floor_wood') end
      end
    end
  end
  paint(E, cy, cx, 'floor_mosaic')
  for c = x0 + 1, x1 - 1 do
    if c ~= cx then E.rug(cy, c, 'rug_runner') end
  end
  for i = 1, #tables do E.rug(tables[i][1], tables[i][2], 'rug_checker') end
  if E.areas ~= nil then
    E.areas.table = { y0 + 1, x0 + 1, y1 - 1, x1 - 1 }
    E.areas.shelf = { y0 + 1, x0 + 1, y1 - 1, x1 - 1 }
    E.areas.aisle = { cy, x0 + 1, cy, x1 - 1 }
    if #seats > 0 then E.areas.seats = seats end
    -- The monk prays at the lectern: the altar area is the ring of floor around it.
    if pulpit ~= nil then
      E.areas.altar = { math.max(y0 + 1, pulpit.r - 1), math.max(x0 + 1, pulpit.c - 1),
                        math.min(y1 - 1, pulpit.r + 1), math.min(x1 - 1, pulpit.c + 1) }
    end
  end
  local ne_light = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local nw_light = E.wall_list('nw', { 'sconce', 'lantern', 'torch' })
  E.dress_wall('ne', nil, nil, ne_light, 4, 2)
  E.dress_wall('nw', nil, nil, nw_light, 4, 2)
end

-- **The great library** is cut into three sections that share one open floor: the book store on the left, the
-- reading hall in the middle and the alchemy room on the right. The store is a stack hall, a bookcase wall on
-- the west side and a stack column every two columns with a clear aisle between them and crossings that join
-- the aisles. The shelf wall between the store and the hall opens on the main aisle row and the wall column of
-- the alchemy room opens on that row. The reading hall keeps no shelf in the middle: two rows
-- of joined oak tables with their chairs and clear crossing gaps, desks along the top and bottom walls,
-- lecterns at the corners and the runner down the aisle. The alchemy room keeps the still room on top, potion
-- tables down the middle and the brazier at the foot. The hidden stairway down to the old library is the first
-- cell of the store's first aisle: it is protected, so no prop lands on it or beside it, and a wall bay closes
-- the niche when the carved corner of the room cuts the north row away.
local function layout_library_big(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local cx, cy = E.cx, E.cy
  local function shuffled(list)
    local out = {}
    for i = 1, #list do out[i] = list[i] end
    for i = #out, 2, -1 do
      local j = E.rnd(i) + 1
      out[i], out[j] = out[j], out[i]
    end
    return out
  end
  local ux0, uy0, ux1, uy1 = x0, y0, x1 - 1, y1 - 1
  local sep_l = ux0 + 4
  local walc = ux1 - 3
  local hall_l, hall_r = sep_l + 1, walc - 2
  local ac = walc + 2
  local function inside(r, c)
    return r >= uy0 and r <= uy1 and c >= ux0 and c <= ux1
  end
  -- **The main aisle is one clear row across the room**: it wanders a row off the centre and never sits within
  -- two rows of a wall, so the three sections open on it.
  local ay = cy + E.pick({ -1, 0, 0, 1 })
  if ay < uy0 + 3 then ay = uy0 + 3 end
  if ay > uy1 - 3 then ay = uy1 - 3 end
  local function its_path() return E.path_exists == nil or E.path_exists() end
  -- **The wall column of the alchemy room goes up first**, with its body (the cell behind it takes no step):
  -- the gap on the main aisle is the way through and the column carries the bookcases and cabinets. **An opening
  -- is a gap and nothing more**: a stone arch (`arch_nw`) there read as a way out that a wall closed (the owner:
  -- «si hi ha sortida, ha de tenir sortida»), so the packs hang no arch anywhere but on a door the plan opens.
  local changes = {}
  local function undo(mark)
    while #changes > mark do
      local c = changes[#changes]
      changes[#changes] = nil
      if c.block ~= nil then E.blocked[c.block] = false else c.arr[c.idx] = c.old end
    end
  end
  local function set_block(idx)
    if E.floor_at[idx] == nil or E.blocked[idx] or E.protected_cells[idx] or E.portal_at[idx] ~= nil then return end
    changes[#changes + 1] = { block = idx }
    E.blocked[idx] = true
  end
  local wall_nw_names = { 'wall_nw', 'wall_nw', 'wall_alt_nw', 'wall_alt_nw', 'wall_reinforced_nw',
                          'wall_cracked_nw' }
  local function wall_col(col, gap)
    local mark = #changes
    for r = uy0, uy1 do
      if r ~= gap then
        local fi, bi = E.index_of(r, col), E.index_of(r, col - 1)
        if E.floor_at[fi] ~= nil and E.floor_at[bi] ~= nil and E.cell_wall_nw[fi] == nil and
           not E.protected_cells[fi] and not E.protected_cells[bi] and
           E.portal_at[fi] == nil and E.portal_at[bi] == nil then
          changes[#changes + 1] = { arr = E.cell_wall_nw, idx = fi, old = E.cell_wall_nw[fi] }
          E.cell_wall_nw[fi] = wall_nw_names[E.rnd(#wall_nw_names) + 1]
          set_block(bi)
        end
      end
    end
    if its_path() then return true end
    undo(mark)
    return false
  end
  local gA = nil
  for _, g in ipairs({ ay, ay - 1, ay + 1 }) do
    if g >= uy0 and g <= uy1 and wall_col(walc, g) then gA = g; break end
  end
  -- **The book store**: the stacks stand in columns with a clear aisle between them; the crossings join the two
  -- aisles and the shelf wall to the hall opens on the main aisle.
  local shelf_names = shuffled({ 'bookcase_filled_ne_sw', 'bookcase_filled_ne_sw',
                                 'castle_bookcase_carved_facing_se', 'bookcase_filled_ne_sw', 'cabinet_nw_se' })
  local crossing_rows = { ay }
  if ay - 3 >= uy0 + 1 then crossing_rows[#crossing_rows + 1] = ay - 3 end
  if ay + 3 <= uy1 then crossing_rows[#crossing_rows + 1] = ay + 3 end
  local function is_crossing(r)
    for i = 1, #crossing_rows do
      if crossing_rows[i] == r then return true end
    end
    return false
  end
  local function shelf_at(r, c, names)
    local n = E.rnd(#names)
    for i = 0, #names - 1 do
      if E.place(r, c, names[(n + i) % #names + 1]) then return true end
    end
    return false
  end
  -- **The two rows in front of the stair well stay clear of the stack** (the stair cell, its foot and the row
  -- below), so the well is seen from the aisle and not hidden behind a bookcase; the row is read from the floor
  -- first because the carved corner of the room can cut the top rows of the walkway away.
  local stair_row = nil
  for r = uy0, math.min(uy0 + 4, uy1 - 2) do
    if E.floor_at[E.index_of(r, ux0 + 1)] ~= nil and E.floor_at[E.index_of(r + 1, ux0 + 1)] ~= nil then
      stair_row = r
      break
    end
  end
  local function well_row(r)
    return stair_row ~= nil and r >= stair_row and r <= stair_row + 2
  end
  for r = uy0, uy1 do
    if r ~= ay then shelf_at(r, ux0, shelf_names) end
    if not is_crossing(r) and not well_row(r) then
      shelf_at(r, ux0 + 2, { 'bookcase_filled_ne_sw' })
    end
  end
  for r = uy0, uy1 do
    if r ~= ay then E.place(r, sep_l, 'bookcase_filled_ne_sw') end
  end
  -- **The hidden passage of the great library**: the first cell of the store's first aisle, against the north
  -- wall; the stack on its left and the stack on its right close the niche and its foot is the aisle itself.
  local stair_cell = nil
  local function hidden_stairs()
    local c = ux0 + 1
    local last = math.min(uy0 + 4, uy1 - 2)
    for r = uy0, last do
      local idx, fidx = E.index_of(r, c), E.index_of(r + 1, c)
      if E.floor_at[idx] ~= nil and E.floor_at[fidx] ~= nil and
         not E.blocked[idx] and not E.blocked[fidx] and
         E.portal_at[idx] == nil and E.portal_at[fidx] == nil then
        local wall = E.cell_wall_ne[idx]
        if wall == nil then
          E.cell_wall_ne[idx] = (E.rnd(2) == 0) and 'wall_ne' or 'wall_alt_ne'
        end
        E.protected_cells[idx] = true
        E.cell_obj[idx] = 'stairs_down'
        local p = { kind = 'down', idx = idx, r = r, c = c, foot_idx = fidx, foot_r = r + 1, foot_c = c }
        E.portals[#E.portals + 1] = p
        E.portal_at[idx] = p
        if its_path() then
          stair_cell = { r = r, c = c }
          return true
        end
        E.portals[#E.portals] = nil
        E.portal_at[idx], E.cell_obj[idx], E.protected_cells[idx] = nil, nil, nil
        E.cell_wall_ne[idx] = wall
      end
    end
    return false
  end
  if E.room ~= nil and E.room.role == 'library' then hidden_stairs() end
  -- **The reading hall**: plain oak tables joined end to end in two rows off the main aisle, a candelabra and
  -- books on top, a chair or a stool on every clear side looking at its table and a checker rug underneath.
  local reading_surfaces = { 'book_open_ne_sw', 'inkwell_quill', 'castle_table_book_illuminated_nw_se',
                            'scroll_rolled', 'hourglass_wood', 'castle_table_flower_vase_roses' }
  local candle = 'castle_table_candelabra_nw_se'
  local plain_table = 'abbey_table_nw_se'
  local chair_faces = {
    { -1, 0, 'chair_abbey_facing_sw' },   -- a chair on the NE side looks SW at the table
    { 1, 0, 'chair_abbey_facing_ne' },    -- on the SW side it looks NE
    { 0, -1, 'chair_abbey_facing_se' },   -- on the NW side it looks SE
    { 0, 1, 'chair_abbey_facing_nw' },    -- on the SE side it looks NW
  }
  local tables = {}
  local function table_surface()
    local other = E.pick(reading_surfaces)
    if E.rnd(2) == 0 then return { candle, other } end
    return { other, candle }
  end
  -- A stool has no back to turn to the table: one seat in three is a stool, and the stools are the seats the
  -- monks take to sit and read.
  local seats = {}
  local function seat_name(facing)
    local roll = E.rnd(12)
    if roll < 3 then return E.pick({ 'stool_wood', 'stool', 'stool_wood' }) end
    if facing == 'chair_abbey_facing_sw' and roll >= 10 then return E.pick({ 'chair', 'throne' }) end
    return facing
  end
  local function seat_at(r, c, facing)
    local name = seat_name(facing)
    if not E.place(r, c, name) then return end
    if name == 'stool_wood' or name == 'stool' then seats[#seats + 1] = { r = r, c = c } end
  end
  local function seat_around(r, c)
    for i = 1, #chair_faces do
      local f = chair_faces[i]
      local nr, nc = r + f[1], c + f[2]
      if nr >= uy0 and nr <= uy1 and nc >= hall_l and nc <= hall_r then
        seat_at(nr, nc, f[3])
      end
    end
  end
  local row_list = {}
  for _, r in ipairs({ ay - 2, ay + 2 }) do
    if r >= uy0 and r <= uy1 then row_list[#row_list + 1] = r end
  end
  local function reading_row(r)
    local c = hall_l
    while c <= hall_r - 1 do
      local n = 2 + E.rnd(2)
      local room = hall_r - c
      if n > room then n = room end
      if n < 1 then break end
      local made = {}
      for k = 0, n - 1 do
        if E.place(r, c + k, plain_table, table_surface(), E.surface_lift) then made[#made + 1] = c + k end
      end
      if #made > 0 then
        for i = 1, #made do
          tables[#tables + 1] = { r, made[i] }
          seat_around(r, made[i])
        end
        c = c + n + 3
      else
        c = c + 1
      end
    end
  end
  for i = 1, #row_list do reading_row(row_list[i]) end
  -- **The scribes' desks**: a few desks with their chair in the bands above and below the reading rows, never
  -- on the aisle nor beside it, so the aisle stays clear from door to door.
  local scribes = 0
  local desks = {}
  local function writing_desk(r, c)
    if r < uy0 or r > uy1 or c < hall_l or c > hall_r then return false end
    if r >= ay - 1 and r <= ay + 1 then return false end
    if E.free_cell(r, c) == nil then return false end
    local order = E.rnd(#chair_faces) + 1
    local seat = nil
    for i = 0, #chair_faces - 1 do
      local f = chair_faces[(order + i - 1) % #chair_faces + 1]
      local cr, cc = r + f[1], c + f[2]
      if cr >= uy0 and cr <= uy1 and cc >= hall_l and cc <= hall_r and cr ~= ay and
         E.free_cell(cr, cc) ~= nil then
        seat = { cr, cc, f[3] }; break
      end
    end
    if seat == nil then return false end
    local surf = (scribes % 2 == 0) and { candle, 'book_open_ne_sw', 'inkwell_quill' }
                                    or { candle, 'castle_table_book_illuminated_nw_se', 'scroll_rolled' }
    if not E.place(r, c, plain_table, surf, E.surface_lift) then return false end
    seat_at(seat[1], seat[2], seat[3])
    desks[#desks + 1] = { r = r, c = c }
    scribes = scribes + 1
    return true
  end
  local desk_cells = {}
  for _, r in ipairs({ uy0, uy0 + 1, uy1 - 1, uy1 }) do
    if r <= ay - 4 or r >= ay + 4 then
      for c = hall_l, hall_r, 2 do desk_cells[#desk_cells + 1] = { r, c } end
    end
  end
  desk_cells = shuffled(desk_cells)
  for i = 1, #desk_cells do
    if scribes >= 4 then break end
    writing_desk(desk_cells[i][1], desk_cells[i][2])
  end
  -- Tables that take no chair stand against the top and bottom walls of the hall.
  for i = 1, 2 do
    local spots = {}
    for c = hall_l, hall_r do
      if E.free_cell(uy0, c) ~= nil then spots[#spots + 1] = { uy0, c } end
      if E.free_cell(uy1, c) ~= nil then spots[#spots + 1] = { uy1, c } end
    end
    if #spots > 0 then
      local at = spots[E.rnd(#spots) + 1]
      if E.place(at[1], at[2], plain_table, table_surface(), E.surface_lift) then
        tables[#tables + 1] = { at[1], at[2] }
      end
    end
  end
  -- Lecterns in the corners of the hall, and jars, pots, a bust and a kneeler along its walls.
  local pulpit = nil
  local placed_pulpits = 0
  local lecterns = { { uy0, hall_l }, { uy0, hall_r }, { uy1, hall_l }, { uy1, hall_r },
                     { uy0 + 1, hall_l }, { uy1 - 1, hall_r } }
  for i = 1, #lecterns do
    if placed_pulpits >= 2 then break end
    local cell = lecterns[i]
    if cell[1] >= uy0 and cell[1] <= uy1 and cell[2] >= hall_l and cell[2] <= hall_r and
       cell[1] ~= ay and E.place(cell[1], cell[2], 'lectern_open_book_sw') then
      pulpit = pulpit or { r = cell[1], c = cell[2] }
      placed_pulpits = placed_pulpits + 1
    end
  end
  local decor = { { uy0, hall_l + 1, 'castle_floor_urn' }, { uy1, hall_l + 1, 'pot_stone' },
                  { uy1, hall_r - 1, 'castle_statue_bust_facing_sw' }, { uy0, hall_r - 1, 'pot' },
                  { uy0 + 1, hall_l, 'kneeler' } }
  for i = 1, #decor do
    local d = decor[i]
    if d[1] >= uy0 and d[1] <= uy1 and d[1] ~= ay then E.place(d[1], d[2], d[3]) end
  end
  -- **The alchemy room**: the still room on top (a stocked shelf and a workbench), a potion table or workbench
  -- on each side of the aisle, a brazier at the foot and a few jars and a barrel on the floor.
  local bench_surface = { 'potion_round', 'potion_flat', 'bottle_rack_nw_se', 'mortar_pestle_ne_sw', 'alchemy' }
  local potion_table = { 'potion_round', 'potion_flat', 'alchemy', 'balance_scale_nw_se', 'scroll_rolled' }
  local function alchemy_place(cells, name, surface)
    for i = 1, #cells do
      local r, c = cells[i][1], cells[i][2]
      if r ~= ay and inside(r, c) and c > walc and c <= ux1 and E.free_cell(r, c) ~= nil and
         E.place(r, c, name, surface, E.surface_lift) then
        return { r = r, c = c }
      end
    end
    return nil
  end
  local function alchemy_row(r)
    local out = {}
    for _, dc in ipairs({ 0, -1, 1 }) do
      local c = ac + dc
      if c > walc and c <= ux1 then out[#out + 1] = { r, c } end
    end
    return out
  end
  local top_cells = {}
  for r = uy0, math.min(uy0 + 3, uy1) do
    for _, cell in ipairs(alchemy_row(r)) do top_cells[#top_cells + 1] = cell end
  end
  alchemy_place(top_cells, 'shelf_stocked_nw_se', nil)
  alchemy_place(top_cells, 'workbench_nw_se', bench_surface)
  for _, r in ipairs({ ay - 2, ay + 2 }) do
    if r >= uy0 and r <= uy1 and r ~= ay then
      local cells = alchemy_row(r)
      if E.rnd(2) == 0 then
        alchemy_place(cells, 'table', potion_table)
      else
        alchemy_place(cells, 'workbench_nw_se', bench_surface)
      end
    end
  end
  local foot_cells = {}
  for r = uy1, uy0, -1 do
    for _, cell in ipairs(alchemy_row(r)) do foot_cells[#foot_cells + 1] = cell end
  end
  alchemy_place(foot_cells, 'brazier', nil)
  local alchemy_floor = shuffled({ 'pot', 'pot_stone', 'castle_floor_basin', 'barrel', 'crate' })
  local loose_cells = {}
  for r = uy0, uy1 do
    if r ~= ay then
      for _, cell in ipairs(alchemy_row(r)) do loose_cells[#loose_cells + 1] = cell end
    end
  end
  local laid_a = 0
  for i = 1, #alchemy_floor do
    if laid_a >= 3 then break end
    if alchemy_place(loose_cells, alchemy_floor[i], nil) then laid_a = laid_a + 1 end
  end
  -- The wall column wears its bookcases and cabinets on the visible face except at the arch.
  if gA ~= nil then
    local vnames = shuffled({ 'bookcase_filled_ne_sw', 'bookcase_filled_ne_sw',
                              'castle_bookcase_carved_facing_se', 'cabinet_nw_se' })
    for r = uy0, uy1 do
      if r ~= gA then shelf_at(r, walc, vnames) end
    end
  end
  -- Loose books and scrolls (flat, walkable) down the store aisles and beside the reading tables.
  local store_cells = {}
  for r = uy0, uy1 do
    if r ~= ay then
      for _, c in ipairs({ ux0 + 1, ux0 + 3 }) do
        if inside(r, c) and E.free_cell(r, c) ~= nil then
          local far = true
          if stair_cell ~= nil and math.abs(r - stair_cell.r) + math.abs(c - stair_cell.c) <= 2 then far = false end
          if far then store_cells[#store_cells + 1] = { r, c } end
        end
      end
    end
  end
  local store_clutter = shuffled({ 'books_stack', 'books_stack', 'scroll_rolled', 'book_open_ne_sw' })
  local laid = 0
  for i = 1, #store_clutter do
    if laid >= 4 or #store_cells == 0 then break end
    local at = store_cells[E.rnd(#store_cells) + 1]
    if E.place(at[1], at[2], store_clutter[i]) then
      laid = laid + 1
      for j = #store_cells, 1, -1 do
        if store_cells[j][1] == at[1] and store_cells[j][2] == at[2] then table.remove(store_cells, j) end
      end
    end
  end
  local clutter = { 'books_stack', 'scroll_rolled', 'book_open_ne_sw' }
  local laid_c = 0
  for i = 1, #tables do
    if laid_c >= 6 then break end
    local t = tables[i]
    for _, cell in ipairs(E.near(t[1], t[2])) do
      if laid_c >= 6 then break end
      if cell.r ~= ay and cell.r >= uy0 and cell.r <= uy1 and cell.c >= hall_l and cell.c <= hall_r and
         math.abs(cell.r - t[1]) + math.abs(cell.c - t[2]) <= 2 and E.rnd(100) < 45 and
         E.place(cell.r, cell.c, E.pick(clutter)) then
        laid_c = laid_c + 1
      end
    end
  end
  -- **The floor of each section is its own**: flagstones in the store and the alchemy room, the stone pavers of
  -- the reading hall, a paver path down the aisle, the star medallion where the aisle crosses the hall and the
  -- runner over the aisle of the hall.
  local function pave(r0, c0, r1, c1, name)
    for r = math.max(r0, uy0), math.min(r1, uy1) do
      for c = math.max(c0, ux0), math.min(c1, ux1) do
        if inside(r, c) then paint(E, r, c, name) end
      end
    end
  end
  pave(uy0, ux0, uy1, sep_l - 1, 'floor_slab_c')
  pave(uy0, hall_l, uy1, hall_r, 'floor_wood')
  pave(uy0, walc + 1, uy1, ux1, 'floor_slab_c')
  pave(ay, ux0, ay, ux1, 'floor_wood')
  paint(E, ay, cx, 'floor_mosaic')
  for c = hall_l, hall_r do
    if c ~= cx then E.rug(ay, c, 'rug_runner') end
  end
  for i = 1, #tables do E.rug(tables[i][1], tables[i][2], 'rug_checker') end
  for i = 1, #desks do E.rug(desks[i].r, desks[i].c, 'rug_round') end
  if E.areas ~= nil then
    local line = (row_list[1] ~= nil) and row_list[1] or ay
    E.areas.table = { line - 1, hall_l, line + 1, hall_r }
    E.areas.shelf = { uy0, ux0, uy1, sep_l - 1 }
    E.areas.aisle = { ay, ux0 + 1, ay, ux1 }
    if #seats > 0 then E.areas.seats = seats end
    if pulpit ~= nil then
      E.areas.altar = { math.max(uy0, pulpit.r - 1), math.max(hall_l, pulpit.c - 1),
                        math.min(uy1, pulpit.r + 1), math.min(hall_r, pulpit.c + 1) }
    end
  end
  local ne_light = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local nw_light = E.wall_list('nw', { 'sconce', 'lantern', 'torch' })
  E.dress_wall('ne', nil, nil, ne_light, 6, 2)
  E.dress_wall('nw', nil, nil, nw_light, 6, 2)
end

local function layout_library(E)
  if E.w >= 16 and E.h >= 10 then return layout_library_big(E) end
  return layout_library_small(E)
end

-- **The old library**: the hall under the great library, abandoned and now haunted. The stacks stand in rows with
-- a walkway between them and the middle column is a cross aisle between the two stairways, so every cell of the
-- hall is reached; the ruin keeps its stalls, a reading desk, a tomb, a lectern, rubble and bones, and only the
-- walls carry a light.
local function layout_old_library(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local cx, cy = E.cx, E.cy
  local ux0, uy0, ux1, uy1 = x0, y0, x1 - 1, y1 - 1
  local stacks = { 'bookcase_filled_ne_sw', 'bookcase_filled_ne_sw', 'castle_bookcase_carved_facing_se',
                   'castle_bookcase_carved_facing_sw', 'shelf_empty_nw_se', 'bookcase_filled_nw_se' }
  for r = uy0 + 1, uy1 - 1, 3 do
    for c = ux0, ux1 do
      if c ~= cx and (c - ux0) % 4 ~= 3 then
        E.place(r, c, stacks[((r * 7 + c * 3) % #stacks) + 1])
      end
    end
  end
  E.place_any(E.near(cy, cx), 'lectern')
  E.place_any(E.near(uy0, ux0), 'sarcophagus')
  E.place_any(E.near(uy1, ux1), 'coffin')
  E.place_any(E.near(uy1, ux0), 'brazier')
  E.place_any(E.near(uy0, ux1), 'brazier')
  for i = 1, 3 do
    local at = { { cy - 1, cx - 2 }, { cy + 1, cx + 2 }, { uy0 + 2, ux0 + 1 } }
    local cell = E.place_any(E.near(at[i][1], at[i][2]), 'choir_stall_ne_sw')
    if cell ~= nil then E.place_any(E.near(cell.r, cell.c + 1), 'scriptorium_desk_nw_se') end
  end
  local litter = { 'rubble', 'bones', 'skull', 'books_stack', 'scroll_rolled', 'book_open_ne_sw' }
  for r = uy0, uy1 do
    for c = ux0, ux1 do
      if E.rnd(100) < 10 then E.place(r, c, E.pick(litter)) end
    end
  end
  local ne_hang = E.wall_list('ne', { 'chains', 'skull', 'tapestry' })
  local nw_hang = E.wall_list('nw', { 'chains', 'skull', 'tapestry' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce' })
  E.dress_wall('ne', nil, ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', nil, nw_hang, nw_light, 5, 1)
end

-- The forge, the treasury and the king's hall are the castle rooms whose layout lives here and not in
-- `room_gen`, to keep that module under its ceiling; the rest of the castle rooms stay there.
local function layout_forge(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local forge = E.place_any(E.row_order(y0, E.cx - 2), 'forge_stone_sw')
  if forge ~= nil then
    local fr, fc = forge.r, forge.c
    E.place_any({ { r = fr, c = fc + 1 }, { r = fr, c = fc - 1 }, { r = fr + 1, c = fc } }, 'bellows_ne_sw')
    E.place_any({ { r = fr, c = fc + 2 }, { r = fr, c = fc - 2 }, { r = fr + 1, c = fc + 1 } }, 'trough')
    E.place_any({ { r = fr + 1, c = fc - 1 }, { r = fr + 1, c = fc + 1 }, { r = fr, c = fc - 2 } }, 'anvil_ne_sw')
    E.place_any({ { r = fr + 1, c = fc }, { r = fr + 1, c = fc + 1 }, { r = fr + 1, c = fc - 1 } }, 'pot_stone')
  end
  local bench = E.place_any(E.row_order(y0, E.cx + 2), 'workbench_nw_se',
    { 'coins', 'balance_scale_nw_se', 'mortar_pestle_ne_sw',
      'castle_table_candelabra_nw_se' }, E.surface_lift)
  if bench == nil then
    bench = E.place_any(E.near(E.cx, E.cy), 'workbench_nw_se',
      { 'coins', 'balance_scale_nw_se', 'mortar_pestle_ne_sw' }, E.surface_lift)
  end
  E.fill_side('left', { 'barrel', 'crate', 'cart', 'grindstone_ne_sw' }, 2, 1, 4)
  E.fill_side('bottom', { 'barrel', 'crate' },
              3, 1, 2)
  E.fill_side('right', { 'barrel', 'crate', 'pot_stone' }, 3, 2, 2)
  local clutter = { 'coins', 'sack', 'basket', 'mortar_pestle_ne_sw' }
  local placed = 0
  for _, cell in ipairs(E.near(E.cx, E.cy)) do
    if placed >= 3 then break end
    if E.place(cell.r, cell.c, clutter[(placed % #clutter) + 1]) then placed = placed + 1 end
  end
  E.rug(E.cy, E.cx, 'rug_straw')
  if E.areas ~= nil then
    if forge ~= nil then
      E.areas.hearth = { math.max(y0, forge.r - 1), math.max(x0, forge.c - 1),
                         math.min(y1, forge.r + 1), math.min(x1, forge.c + 1) }
    end
    E.areas.table = { y0 + 1, x0 + 1, y1 - 1, x1 - 1 }
  end
  local ne_hang = E.wall_list('ne', { 'weapon_rack', 'skull', 'fireplace', 'banner' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'weapon_rack', 'skull', 'fireplace', 'banner' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'weapon_rack_ne', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'weapon_rack_nw', nw_hang, nw_light, 5, 2)
end

M.castle_treasury = castle.castle_treasury
M.castle = castle.castle
M.abbey_scriptorium = abbey.abbey_scriptorium
M.abbey_refectory = abbey.abbey_refectory
M.abbey_dorm = abbey.abbey_dorm
M.abbey_kitchen = abbey.abbey_kitchen
M.abbey_church = abbey.abbey_church
M.castle_feast = castle.castle_feast
M.castle_chapel = castle.castle_chapel
M.castle_chamber = castle.castle_chamber
M.traps = layout_traps
M.alchemist = layout_alchemist
M.workshop = layout_workshop
M.tavern = layout_tavern
M.study = layout_study
M.tower = layout_tower
M.library = layout_library
M.old_library = layout_old_library
M.forge = layout_forge

-- **The cloister**: a stone walk around a garden garth, with the arcade on the garden side; every room moves
-- its features a little (centre, side or walk, beds, hedges, benches, tree and planters) while the cross paths stay open.
-- The bays of the arcade are arches of the shared `arches` pack, open in the middle of every side where the cross
-- path enters: the garth is a courtyard the walk looks into, not a wall.
local function layout_cloister(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local cx, cy = E.cx, E.cy
  local rnd = E.rnd
  local function ordered(list)
    local out, start = {}, rnd(#list) + 1
    for i = 1, #list do out[#out + 1] = list[((start + i - 2) % #list) + 1] end
    return out
  end
  local function paint(r, c, name)
    if r < y0 or r > y1 or c < x0 or c > x1 then return end
    local idx = E.index_of(r, c)
    if E.floor_at[idx] ~= nil and not E.protected_cells[idx] then E.floor_at[idx] = name end
  end
  local function put(r, c, name, reserved_ok)
    if r < y0 or r > y1 or c < x0 or c > x1 then return false end
    if E.place(r, c, name) then return true end
    if not reserved_ok then return false end
    local pen = E.areas and E.areas.pen
    if pen ~= nil and r >= pen[1] and r <= pen[3] and c >= pen[2] and c <= pen[4] then return false end
    local idx = E.index_of(r, c)
    -- **A door keeps its landing clear**: the hedge ring, the planters and the tree go past the rule of `place`
    -- (a solid prop beside a door is refused there) but never on a cell of the landing of a portal: with the
    -- hedges on them the three doors of the cloister could not be crossed at all (`landing blocked=7`).
    if E.reserved ~= nil and E.reserved[idx] then return false end
    if E.floor_at[idx] == nil or E.blocked[idx] or E.protected_cells[idx] or
       E.portal_at[idx] ~= nil or E.cell_obj[idx] ~= nil or
       (E.cell_wall_se ~= nil and E.cell_wall_se[idx] ~= nil) or
       (E.cell_wall_sw ~= nil and E.cell_wall_sw[idx] ~= nil) then return false end
    E.cell_obj[idx], E.blocked[idx] = name, true
    if E.path_exists == nil or E.path_exists() then return true end
    E.cell_obj[idx], E.blocked[idx] = nil, false
    return false
  end
  local function try_cells(cells, name, reserved_ok)
    for i = 1, #cells do
      if put(cells[i][1], cells[i][2], name, reserved_ok) then return cells[i] end
    end
    return nil
  end
  local garden = (w >= 5 and h >= 5)
  local pad = 1
  local gx0, gy0, gx1, gy1 = x0 + pad, y0 + pad, x1 - pad, y1 - pad
  if not garden then gx0, gy0, gx1, gy1 = x0, y0, x1, y1 end
  local slabs = ({ { 'floor_slab_worn', 'floor_slab_c' }, { 'floor_slab_tomb_a', 'floor_slab_tomb_b' } })[rnd(2) + 1]
  local crops = { 'floor_crops_ne_sw', 'floor_crops_nw_se' }
  local beds = rnd(4)
  local diag_beds = (rnd(2) == 0)
  for r = y0, y1 do
    for c = x0, x1 do
      local inner = r >= gy0 and r <= gy1 and c >= gx0 and c <= gx1
      if not inner then
        local corner = (r == y0 or r == y1) and (c == x0 or c == x1)
        paint(r, c, corner and 'floor_cloister_tile' or slabs[((r + c) % 2) + 1])
      elseif r == cy or c == cx then
        paint(r, c, 'floor_cobble_b')
      elseif r == gy0 or r == gy1 or c == gx0 or c == gx1 then
        paint(r, c, (beds == 2 and ((r + c) % 2 == 0)) and 'floor_flower_b' or 'floor_grass_b')
      elseif math.abs(r - cy) == 1 and math.abs(c - cx) == 1 and
             (beds == 0 or beds == 3 or (beds == 1 and (((r < cy) == (c < cx)) == diag_beds))) then
        paint(r, c, ((r < cy) == (c < cx)) and crops[1] or crops[2])
      elseif beds == 3 and ((r - gy0) % 2) == 0 and ((c - gx0) % 2) == 0 then
        paint(r, c, 'floor_flower_b')
      else
        paint(r, c, 'floor_grass_b')
      end
    end
  end
  for _, name in ipairs({ 'cell_wall_ne', 'cell_wall_nw', 'cell_wall_se', 'cell_wall_sw' }) do
    local edge = name:sub(-2)
    local plain = 'wall_' .. edge
    local walls = E[name]
    for idx, wall in pairs(walls) do
      if wall == 'wall_alt_' .. edge then walls[idx] = plain end
    end
  end
  -- **The bays of the arcade** are the arches of the shared pack: the open arcade, the plain one, the parapet and the
  -- three carved arches, one style per cloister.
  local bays = {
    { 'arcade_ne', 'arcade_nw', 'arcade_corner' },
    { 'arcade_plain_ne', 'arcade_plain_nw', 'arcade_plain_corner' },
    { 'arcade_parapet_ne', 'arcade_parapet_nw', 'arcade_corner' },
    { 'arch_round_ne', 'arch_round_nw', 'arcade_corner' },
    { 'arch_double_ne', 'arch_double_nw', 'arcade_corner' },
    { 'arch_flowered', 'arch_flowered', 'arcade_corner' },
  }
  local bay = bays[rnd(#bays) + 1]
  if garden then
    local bay_ne, bay_nw, corner_name = bay[1], bay[2], bay[3]
    for c = gx0, gx1 do
      local name = (c ~= cx) and bay_ne or nil
      E.cell_wall_ne[E.index_of(gy0, c)] = name
      local front = E.index_of(gy1 + 1, c)
      if E.floor_at[front] ~= nil then E.cell_wall_ne[front] = name end
    end
    for r = gy0, gy1 do
      local name = (r ~= cy) and bay_nw or nil
      E.cell_wall_nw[E.index_of(r, gx0)] = name
      local side = E.index_of(r, gx1 + 1)
      if E.floor_at[side] ~= nil then E.cell_wall_nw[side] = name end
    end
    local corner = E.index_of(gy0, gx0)
    if E.cell_wall_ne[corner] ~= nil and E.cell_wall_nw[corner] ~= nil then
      E.cell_wall_ne[corner], E.cell_wall_nw[corner] = corner_name, nil
    end
  end
  -- **No sheep pen in the garth**: the garden is the cobble cross and its beds, and a ring of fence across it would
  -- cut the cross and the hedge; the flock grazes the beds (`field`) like the gardener.
  local sides = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
  local function shuffle(list)
    local out = {}
    for i = 1, #list do out[i] = list[i] end
    for i = #out, 2, -1 do
      local j = rnd(i) + 1
      out[i], out[j] = out[j], out[i]
    end
    return out
  end
  local function clear(r, c)
    if r < y0 or r > y1 or c < x0 or c > x1 then return false end
    local idx = E.index_of(r, c)
    return E.floor_at[idx] ~= nil and not E.blocked[idx] and not E.protected_cells[idx] and
      E.portal_at[idx] == nil and E.cell_obj[idx] == nil and
      (E.cell_wall_se == nil or E.cell_wall_se[idx] == nil) and
      (E.cell_wall_sw == nil or E.cell_wall_sw[idx] == nil)
  end
  local function quad_centre(r0, c0, r1, c1)
    local best, best_d
    local sr, sc = r0 + r1, c0 + c1
    for r = r0, r1 do
      for c = c0, c1 do
        if clear(r, c) then
          local d = (2 * r - sr) * (2 * r - sr) + (2 * c - sc) * (2 * c - sc)
          if best == nil or d < best_d then best, best_d = { r, c }, d end
        end
      end
    end
    return best
  end
  local ix0, iy0, ix1, iy1 = gx0 + 1, gy0 + 1, gx1 - 1, gy1 - 1
  local ring = garden and iy1 - iy0 >= 4 and ix1 - ix0 >= 4 and
    cy >= iy0 + 2 and cy <= iy1 - 2 and cx >= ix0 + 2 and cx <= ix1 - 2
  if ring then
    -- **The clipped hedge ring** is one cell thick round the beds: the straight runs settle the four sides and the
    -- cross path of every side stays open through it. There is no corner piece, so the run of the row side owns the
    -- corner cell and the two runs meet there at a right angle.
    for c = ix0, ix1 do
      if c ~= cx then
        put(iy0, c, 'hedge_low_ne', true)
        put(iy1, c, 'hedge_low_ne', true)
      end
    end
    for r = iy0 + 1, iy1 - 1 do
      if r ~= cy then
        put(r, ix0, 'hedge_low_nw', true)
        put(r, ix1, 'hedge_low_nw', true)
      end
    end
  end
  local lav_at, cross_at
  local spots = { { cy, cx } }
  if ring then
    local quads = { { iy0 + 1, ix0 + 1, cy - 1, cx - 1 }, { iy0 + 1, cx + 1, cy - 1, ix1 - 1 },
                    { cy + 1, ix0 + 1, iy1 - 1, cx - 1 }, { cy + 1, cx + 1, iy1 - 1, ix1 - 1 } }
    for _, q in ipairs(shuffle(quads)) do
      local spot = quad_centre(q[1], q[2], q[3], q[4])
      if spot ~= nil then spots[#spots + 1] = spot end
    end
  elseif garden then
    for _, side in ipairs(sides) do
      spots[#spots + 1] = { cy + side[1], cx + side[2] }
      spots[#spots + 1] = { cy - side[1], cx - side[2] }
    end
  end
  -- **The cross and the roofed lavatorium are interchangeable**: each takes the centre of the garden or the centre of
  -- one of its four inner quadrants, and the other goes to another of those places.
  local order = shuffle(spots)
  local first = (rnd(2) == 0) and 'lavatorium' or 'garth_cross'
  for _, name in ipairs({ first, (first == 'lavatorium') and 'garth_cross' or 'lavatorium' }) do
    local at = try_cells(order, name, true)
    if name == 'lavatorium' then lav_at = at else cross_at = at end
  end
  if lav_at == nil and cross_at == nil then
    try_cells({ { cy, cx }, { cy - 1, cx }, { cy + 1, cx }, { cy, cx - 1 }, { cy, cx + 1 } },
              'castle_floor_basin', true)
  end
  if garden then
    if ring then
      try_cells(shuffle({ { iy0 + 1, ix0 + 1 }, { iy0 + 1, ix1 - 1 },
                          { iy1 - 1, ix0 + 1 }, { iy1 - 1, ix1 - 1 } }), E.pick(E.plants.garden), true)
    else
      try_cells(shuffle({ { gy0, gx0 }, { gy0, gx1 }, { gy1, gx0 }, { gy1, gx1 } }), E.pick(E.plants.garden), true)
    end
    local strip = {}
    for r = gy0, gy1 do
      for c = gx0, gx1 do
        if (r == gy0 or r == gy1 or c == gx0 or c == gx1) and r ~= cy and c ~= cx and
           clear(r, c) then
          strip[#strip + 1] = { r, c }
        end
      end
    end
    strip = shuffle(strip)
    local want_planters = rnd(4) + 1
    for i = 1, math.min(want_planters, #strip) do
      put(strip[i][1], strip[i][2], 'planter_herb', true)
    end
  end
  local bench_sides = ordered(sides)
  local want_benches = rnd(2) + 1
  local placed = 0
  for _, s in ipairs(bench_sides) do
    if placed >= want_benches then break end
    local cells = {}
    if s[1] == -1 or s[1] == 1 then
      local r = (s[1] == -1) and y0 or y1
      for c = x0 + 1, x1 - 1 do cells[#cells + 1] = { r, c } end
    else
      local c = (s[2] == -1) and x0 or x1
      for r = y0 + 1, y1 - 1 do cells[#cells + 1] = { r, c } end
    end
    local start = (#cells > 0) and (rnd(#cells) + 1) or 1
    for i = 1, #cells do
      local cell = cells[((start + i - 2) % #cells) + 1]
      if put(cell[1], cell[2], 'bench_stone', false) then
        placed = placed + 1
        break
      end
    end
  end
  if E.areas ~= nil then
    local ar, ac = cy, cx
    if cross_at then ar, ac = cross_at[1], cross_at[2]
    elseif lav_at then ar, ac = lav_at[1], lav_at[2] end
    if ring then
      E.areas.field = { iy0 + 1, ix0 + 1, iy1 - 1, ix1 - 1, 'floor_crops floor_plowed floor_grass floor_flower' }
    else
      E.areas.field = { gy0, gx0, gy1, gx1, 'floor_crops floor_plowed floor_grass floor_flower' }
    end
    E.areas.altar = { math.max(gy0, ar - 1), math.max(gx0, ac - 1),
                      math.min(gy1, ar + 1), math.min(gx1, ac + 1) }
    E.areas.aisle = { y0, x0, y1, x1, 'floor_slab floor_cloister' }
  end
  -- **The bench of the corner**: where the engine closes the corner of the walk with the plain corner of the wall, the
  -- cloister sets the corner bench of the sheet instead, one cloister in two.
  if rnd(2) == 0 then
    for r = y0, y1 do
      for c = x0, x1 do
        local idx = E.index_of(r, c)
        if E.cell_wall_ne[idx] == 'wall_corner' then E.cell_wall_ne[idx] = 'wall_bench_corner' end
      end
    end
  end
end
M.cloister = layout_cloister

-- **The walled garden**, the royal garden before the castle: a long formal garden laid in rows. A way runs from
-- every door to the middle; the crossing is a court of pale marble with the great fountain and the two wall
-- fountains on its corners, and from there outwards the ground is composed in rows that follow the ways: a border
-- of wild flowers beside every way with a stone column every bay, parterre beds framed in kerb, a pool in the
-- first bay of each quarter, a cypress at each alley, with a stone balustrade, low walls and clipped hedges along
-- the edges. The rows are counted along the way that runs the longer, so the garden reads the same with the ways
-- either way round. **The ground and the rim of the sheet are chosen per garden**: the marble court or the four old
-- masks of the path set, the ring of raked gravel or the ringed gravel, the flowers of the beds or the herb bed, the
-- pool of lilies or the rill of stone with its pool steps, the alleys of lawn or of the flagstone and the round
-- cobble, and the rim of balustrade, of clipped hedge or of stone wall with its gateposts, with the twelve pieces of
-- the quarters (basin, birdbath, sundial, obelisk, the two topiaries, trellis, wheelbarrow, wooden bench, planter,
-- pot of flowers and urn) in the bays beside the court. **No arch of decorat stands in the garden**, and no iron
-- gate either: they read as ways out and the rose arch stood over a way blocking it (the owner: «si hi ha sortida,
-- ha de tenir sortida»), so the only arches of a room are the doors the plan opens and `gate_iron_ne` left the game.
local function layout_walled_garden(E)
  local x0, y0, x1, y1 = E.x0, E.y0, E.x1, E.y1
  local cx, cy = E.cx, E.cy
  local function inside(r, c)
    return r >= y0 and r <= y1 and c >= x0 and c <= x1 and E.floor_at[E.index_of(r, c)] ~= nil
  end
  local ways = {}
  for r = y0, y1 do
    for c = x0, x1 do
      local i = E.index_of(r, c)
      local name = E.floor_at[i]
      if name ~= nil and name:find('path_', 1, true) ~= nil then ways[i] = true end
    end
  end
  local function free_floor(r, c)
    if not inside(r, c) then return false end
    local i = E.index_of(r, c)
    return E.floor_at[i] ~= nil and not E.protected_cells[i] and not ways[i]
  end
  -- **The crossing**: the cell of the way that has a way on all four sides. The axis of the garden is the way
  -- that runs the longer of the two, and every row is counted from it: `along` the axis and `across` it.
  local cr, cc = cy, cx
  for r = y0, y1 do
    for c = x0, x1 do
      local i = E.index_of(r, c)
      if ways[i] and inside(r - 1, c) and inside(r + 1, c) and inside(r, c - 1) and inside(r, c + 1) and
         ways[E.index_of(r - 1, c)] and ways[E.index_of(r + 1, c)] and ways[E.index_of(r, c - 1)] then
        cr, cc = r, c
      end
    end
  end
  local row_ways, col_ways = 0, 0
  for c = x0, x1 do if ways[E.index_of(cr, c)] then row_ways = row_ways + 1 end end
  for r = y0, y1 do if ways[E.index_of(r, cc)] then col_ways = col_ways + 1 end end
  local longs = row_ways >= col_ways
  local function axis(r, c)
    if longs then return c - cc, r - cr end
    return r - cr, c - cc
  end
  local function at(along, across)
    if longs then return cr + across, cc + along end
    return cr + along, cc + across
  end
  local function edge(r, c)
    return r == y0 or r == y1 or c == x0 or c == x1
  end
  -- **The ground**: the marble court, its mosaics and the ring of raked gravel; beyond them the bays, `BAY` cells
  -- of bed and one alley of lawn, the pool in the first bay of each quarter. The frame of a bay is counted in its
  -- own rows (`step`) and columns (`da`), so a bay the edge of the room cuts short keeps its planting inside.
  local up = (longs and (cr - y0) or (cc - x0)) - 1
  local down = (longs and (y1 - cr) or (x1 - cc)) - 1
  local FIRST, BAY, PACE = 3, 3, 4
  -- **The ground of the sheet, one choice per garden**: the alleys between the bays of lawn or of the flagstone and
  -- the round cobble, the ring of raked gravel or the ringed gravel, the flowers of the beds or the herb bed, the pool
  -- of water lilies or the rill of stone, and the court of marble or of the four old masks of the path set, which
  -- only pave a court whose way runs the diagonal their art is drawn for.
  local rnd = E.rnd
  local pave = ({ 'lawn', 'flagstone', 'cobble_round' })[rnd(3) + 1]
  local ringed = (rnd(2) == 0)
  local flowering = (rnd(2) == 0) and 'herb_bed' or 'parterre_flower'
  local rill = (rnd(2) == 0)
  local old_court = (rnd(2) == 0) and not longs
  local bed = {}
  for r = y0, y1 do
    for c = x0, x1 do
      local i = E.index_of(r, c)
      local along, across = axis(r, c)
      local dl, da = math.abs(along), math.abs(across)
      local step = (dl - FIRST) % PACE
      local far = (across < 0) and down or up
      if free_floor(r, c) then
        if dl <= 1 and da <= 1 then
          if not old_court then
            E.floor_at[i] = 'marble_checker'
          elseif dl == 0 and da == 0 then
            E.floor_at[i] = 'path_cross'
          elseif dl + da == 1 then
            E.floor_at[i] = 'path_straight'
          else
            E.floor_at[i] = 'path_corner'
          end
        elseif dl == 2 and da == 2 then
          E.floor_at[i] = old_court and 'path_corner' or 'mosaic_floor'
        elseif dl <= 2 and da <= 2 then
          if old_court then
            E.floor_at[i] = 'path_t'
          elseif ringed then
            E.floor_at[i] = 'gravel_ring'
          else
            E.floor_at[i] = ((r + c) % 2 == 0) and 'gravel_fine' or 'gravel_coarse'
          end
        elseif da == 1 or dl == 1 then
          E.floor_at[i] = 'flower_border'
        elseif da >= 2 and not edge(r, c) and dl >= FIRST and step ~= BAY then
          local frame = step == 0 or step == BAY - 1 or da == 2 or da == far
          if dl < FIRST + PACE then
            if frame then
              E.floor_at[i] = rill and 'pool_steps' or 'basin_rim'
            elseif rill then
              E.floor_at[i] = (da <= 1) and 'rill_straight' or 'rill_corner'
            else
              E.floor_at[i] = ((r + c) % 3 == 0) and 'water_ripple' or
                (((r + c) % 2 == 0) and 'water_lily' or 'water_still')
            end
          else
            E.floor_at[i] = frame and 'kerb' or
              (((dl + da) % 2 == 0) and 'parterre_box' or flowering)
            bed[i] = true
          end
        elseif pave ~= 'lawn' and step == BAY then
          E.floor_at[i] = pave
        else
          E.floor_at[i] = ((r + c) % 2 == 0) and 'lawn' or 'lawn_daisy'
        end
      end
    end
  end
  if E.areas ~= nil then
    local r0, c0, r1, c1 = math.huge, math.huge, -math.huge, -math.huge
    for r = y0, y1 do
      for c = x0, x1 do
        if bed[E.index_of(r, c)] then
          local along, across = axis(r, c)
          if across > 0 and along >= FIRST + PACE and along < FIRST + 2 * PACE then
            r0, c0 = math.min(r0, r), math.min(c0, c)
            r1, c1 = math.max(r1, r), math.max(c1, c)
          end
        end
      end
    end
    if r0 <= r1 then E.areas.field = { r0, c0, r1, c1, 'parterre_box parterre_flower kerb' } end
  end
  local function put(r, c, name)
    if not inside(r, c) then return false end
    return E.place(r, c, name)
  end
  -- **The court**: the great fountain and the two wall fountains on three of its corners, each wall fountain
  -- looking at the way it stands beside, and the statue of the garden on the fourth.
  put(cr - 1, cc - 1, 'fountain')
  put(cr + 1, cc - 1, 'fountain_small')
  put(cr - 1, cc + 1, 'fountain_small_nw')
  put(cr + 1, cc + 1, 'garden_statue')
  -- **The row of columns**: one on the flower border of each side of the way, at the middle of every bay.
  local function bay_along(step, fn)
    for b = 0, 3 do
      for _, sign in ipairs({ -1, 1 }) do
        fn(sign * (FIRST + step + PACE * b), b)
      end
    end
  end
  bay_along(1, function(along)
    for _, sign in ipairs({ -1, 1 }) do
      local r, c = at(along, sign)
      put(r, c, 'column_round')
    end
  end)
  -- **The alleys**: a cypress at the middle of the bay row.
  bay_along(BAY, function(along)
    for _, sign in ipairs({ -1, 1 }) do
      local across = (sign < 0) and -down or up
      if across >= 2 then
        local rr, c2 = at(along, across)
        put(rr, c2, E.pick(E.plants.garden))
      end
    end
  end)
  -- **A soldier on each side of every door**: the two cells of the rim beside its foot, looking at the way, so the
  -- player walks into the garden between them and no piece of the rim takes their post.
  local guard_at, guards = {}, {}
  for _, p in pairs(E.portal_at or {}) do
    local fr, fc = p.foot_r, p.foot_c
    if p.kind == 'door' and fr ~= nil and fc ~= nil then
      local dr, dc = 1, 0
      if p.side == 'top' or p.side == 'bottom' then dr, dc = 0, 1 end
      for _, sign in ipairs({ -1, 1 }) do
        local r, c = fr + dr * sign, fc + dc * sign
        if inside(r, c) and not ways[E.index_of(r, c)] then
          guard_at[E.index_of(r, c)] = true
          guards[#guards + 1] = { r = r, c = c, dr = fr - r, dc = fc - c }
        end
      end
    end
  end
  if E.areas ~= nil then E.areas.guards = guards end
  -- **The pieces of the quarters**: the stone basin, the birdbath, the sundial, the obelisk, the two topiaries, the
  -- trellis, the wheelbarrow, the wooden bench, the stone planter, the pot of flowers and the urn stand in the bays
  -- beside the court, on the cells the columns and the alleys leave.
  local pieces = { 'basin_low', 'birdbath', 'sundial', 'obelisk', 'topiary_ball', 'topiary_cone', 'trellis',
                   'wheelbarrow', 'bench_wood', 'planter_stone', 'pot_flowers', 'urn' }
  for i = #pieces, 2, -1 do
    local j = rnd(i) + 1
    pieces[i], pieces[j] = pieces[j], pieces[i]
  end
  local standing = 0
  for b = 0, 3 do
    for _, sign in ipairs({ -1, 1 }) do
      if standing < #pieces then
        local r, c = at(sign * (FIRST + 1 + PACE * b), (b % 2 == 0) and 2 or -2)
        if E.place_any(E.near(r, c), pieces[standing + 1]) then standing = standing + 1 end
      end
    end
  end
  -- **The rim**: a stone balustrade with a low wall at the two ends, a clipped hedge of the sheet, or the stone wall
  -- with its gateposts and iron gate. The corners go first: a rim piece blocks its cell, and with the corner still
  -- open the test of connectivity refuses the first low wall of the column, the corner left as a pocket that only
  -- opens through it.
  local rim = ({ 'balustrade', 'hedge', 'stone' })[rnd(3) + 1]
  local long_side = ({ balustrade = { 'balustrade_ne', 'balustrade_sw' },
                       hedge = { 'hedge_low', 'hedge_low' },
                       stone = { 'wall_stone_ne', 'low_wall_ne' } })[rim]
  local end_side = ({ balustrade = { 'low_wall_nw', 'low_wall_se' },
                      hedge = { 'hedge_nw', 'hedge_nw' },
                      stone = { 'wall_stone_nw', 'low_wall_se' } })[rim]
  local corner_top = (rim == 'stone') and 'garden_wall_corner' or 'hedge_ne'
  local corner_foot = (rim == 'stone') and 'gate_pillar' or 'hedge_sw'
  E.place(y0, x0, corner_top)
  E.place(y0, x1, corner_top)
  E.place(y1, x0, corner_foot)
  E.place(y1, x1, corner_foot)
  for c = x0 + 1, x1 - 1 do
    if not guard_at[E.index_of(y0, c)] then E.place(y0, c, long_side[1]) end
    if not guard_at[E.index_of(y1, c)] then E.place(y1, c, long_side[2]) end
  end
  for r = y0 + 1, y1 - 1 do
    if not guard_at[E.index_of(r, x0)] then E.place(r, x0, end_side[1]) end
    if not guard_at[E.index_of(r, x1)] then E.place(r, x1, end_side[2]) end
  end
end
M.garden = layout_walled_garden

-- **The crypt hall**: the vault of the dead of the house, kept as its armoury. The closed tombs of the brothers run
-- down the north-west wall one cell in two with a heap of bones beside each, the founder's effigy lies on the wall
-- row at the head of the room, the suits of armour of the house and the dummy of practice stand in the right
-- quadrant, the bench of the armourer with his anvil and the millstone in the left one, the chests and the barrels
-- of gear along the north-east wall, and the racks of weapons, the shields, the banners, the skulls and the torches
-- on the walls. The floor is the plain slab of the pack: the rough planks of the role read as a barn and not as a
-- vault.
local function layout_crypt_hall(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local cx, cy = E.cx, E.cy
  -- **The tombs go down first**: the corner cell of a carved room opens through the two cells a tomb and the effigy
  -- would take, and `place` refuses a solid prop that shuts a cell in, so the tombs take the wall cells before the
  -- effigy of the founder asks for the same row.
  local wall_cells = {}
  for _, cell in ipairs(E.col_order(x0, cy)) do wall_cells[#wall_cells + 1] = cell end
  for _, cell in ipairs(E.row_order(y0, cx)) do wall_cells[#wall_cells + 1] = cell end
  for i = 1, #wall_cells, 2 do
    local cell = wall_cells[i]
    if E.place(cell.r, cell.c, 'coffin_closed_ne_sw') then
      E.place_any(E.near(cell.r, cell.c), 'bones')
    end
  end
  E.place_any(E.row_order(y0, cx), 'sarcophagus_effigy_ne_sw')
  -- **The armoury**: the suits of armour and the dummy of practice in the right quadrant, the bench of the
  -- armourer with his anvil and the millstone in the left one, the chests and the barrels of gear along the
  -- north-east wall from its far end. The four door landings of the crypt eat the middle of every side, so the
  -- pieces stand in the four corners the crossing leaves.
  for _, name in ipairs({ 'armor_stand', 'armor_stand', 'armor_stand', 'training_dummy_sw' }) do
    E.place_any(E.near(y1 - 1, x1 - 1), name)
  end
  local bench = E.place_any(E.near(y1 - 1, x0 + 1), 'workbench_nw_se')
  if bench ~= nil then E.place_any(E.near(bench.r, bench.c), 'anvil_ne_sw') end
  E.place_any(E.near(y1 - 1, x0 + 1), 'grindstone_ne_sw')
  for _, name in ipairs({ 'chest', 'crate', 'barrel', 'tun', 'crate_stack', 'sack' }) do
    E.place_any(E.row_order(y0, x1), name)
  end
  -- **The floor**: the plain slabs of the vault and the runner of the aisle between the two doors of the crossing.
  for r = y0, y1 do
    for c = x0, x1 do
      local idx = E.index_of(r, c)
      if E.inside(r, c) and E.floor_at[idx] ~= nil then
        E.floor_at[idx] = 'floor_slab_a'
      end
    end
  end
  for r = y0 + 1, y1 - 1 do E.rug(r, cx, 'rug_runner') end
  -- **The walls**: a rack of weapons, a shield, a banner or a skull of the house, with a torch, a sconce or a
  -- lantern between them.
  local ne_hang = E.wall_list('ne', { 'weapon_rack', 'shield', 'banner', 'skull' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'weapon_rack', 'shield', 'banner', 'skull' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'shield_ne', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'shield_nw', nw_hang, nw_light, 5, 2)
end
M.armory = layout_crypt_hall

-- **The cellblock of the catacombs**: the cells of the prison cut into the left wall and then the top wall, each with
-- its own barred door and the straw of the corridor before it, the post of the jailer — his table with the keys of
-- the block, the roll and a skull, the stool before it and the chest of his gear —, the chamber of the question in
-- the far part of the room (the rack, the iron maiden, the pillory, the brazier of the irons and the trough of
-- water), the bones of what the cells keep and the cages, the chains, the manacles, the skulls and the torches of
-- the walls. The floor is the cracked stone of the pack and the grate inside the cells; `areas.prison_cells` is the
-- list of the barred cells the script fills with the prisoners of the room.
local function layout_cellblock(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local cx, cy = E.cx, E.cy
  -- **The floor of the block** first, so the cells keep the grate and the crack that `jail_cell` paints over it.
  for r = y0, y1 do
    for c = x0, x1 do
      local idx = E.index_of(r, c)
      if E.inside(r, c) and E.floor_at[idx] ~= nil then E.floor_at[idx] = 'floor_cracked' end
    end
  end
  -- **The cells**: three or four barred cells cut into the left wall and then the top wall; the list is the one the
  -- script fills with the prisoners.
  local want = 3 + E.rnd(2)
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
  -- **The corridor of the cells**: the straw in front of every barred door and the bones of what the cells keep.
  for i = 1, #cells do
    local cell = cells[i]
    if cell.c == x0 then E.rug(cell.r, x0 + 1, 'rug_straw') else E.rug(y0 + 1, cell.c, 'rug_straw') end
    E.place_any(E.near(cell.r, cell.c), E.pick({ 'skull', 'bones' }))
  end
  -- **The post of the jailer**: the table of the block with the keys, the roll and a skull, the stool before it and
  -- the chest of the gear of the guard, under the cells he watches.
  local desk = E.place_any(E.near(y0 + 2, x0 + 2), 'table',
    { 'keys_ring', 'scroll_rolled', 'skull' }, E.surface_lift)
  if desk ~= nil then
    E.place_any(E.near(desk.r, desk.c), 'stool_wood')
    E.place_any(E.near(desk.r, desk.c), 'chest')
  end
  -- **The chamber of the question**, at the far end of the room from the cells: the rack, the iron maiden, the
  -- pillory, the cage of the block, the brazier of the irons and the trough of water.
  for _, name in ipairs({ 'torture_rack', 'iron_maiden', 'pillory', 'cage', 'brazier', 'trough', 'bones' }) do
    E.place_any(E.near(y1 - 1, x1 - 2), name)
  end
  -- **The walls**: the cage of the block hanging over the corridor, the chains, the manacles, the skulls and the
  -- torches of the house.
  local ne_hang = E.wall_list('ne', { 'manacle', 'chains', 'skull', 'banner' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'manacle', 'chains', 'skull', 'banner' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'cage', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'chains_nw', nw_hang, nw_light, 5, 2)
end
M.prison = layout_cellblock

return M
