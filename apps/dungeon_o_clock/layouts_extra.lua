local M = {}
local script = require('script')
local anchors = require('tile_anchors')
local kTrestleLift = 49 -- top surface of the plain feast trestle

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
  border_trees(E, { 'tree_oak', 'tree_birch', 'bush' }, 40)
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
  border_trees(E, { 'tree_oak', 'tree_birch', 'bush' }, 30)
  if E.areas ~= nil then
    E.areas.field = { y0 + 1, x0 + 1, y1 - 1, x1 - 1, 'floor_crops floor_plowed' }
    E.areas.home = { y0, x0, math.min(y1, y0 + 4), math.min(x1, x0 + 4) }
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
  local rocks = { 'boulder', 'rubble', 'bush' }
  border_trees(E, rocks, 35)
  border_trees(E, { 'tree_oak', 'tree_birch', 'bush' }, 30)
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
  border_trees(E, { 'tree_dead', 'bush' }, 35)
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
  E.fill_side('top', { 'shelf_stocked_nw_se', 'bookcase_filled_nw_se', 'cabinet_nw_se' }, 2, 2, 3)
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
  local hang = E.wall_list('ne', { 'banner', 'chains' })
  local light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local hang_nw = E.wall_list('nw', { 'banner', 'chains' })
  local light_nw = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', nil, hang, light, 5, 2)
  E.dress_wall('nw', nil, hang_nw, light_nw, 5, 1)
end

local function layout_tavern(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local surfaces = { 'tankard_wood', 'castle_table_goblet', 'plate_bread_nw_se',
                     'castle_table_cheese_nw_se', 'castle_table_roast_nw_se',
                     'castle_table_bread_nw_se', 'castle_table_fruit_basket',
                     'dice_pair', 'chessboard', 'castle_table_candelabra_nw_se' }
  local bar_surface = { 'tankard_wood', 'castle_table_goblet', 'plate_bread_nw_se' }
  local bar = E.place_any(E.row_order(y0, math.min(E.cx, x0 + 2)), 'workbench_nw_se',
    bar_surface, E.surface_lift)
  if bar ~= nil then
    E.place(bar.r, bar.c - 1, 'barrel')
    E.place(bar.r, bar.c + 1, 'barrel')
    E.place(bar.r + 1, bar.c, 'stool_wood')
    E.place(bar.r + 1, bar.c - 1, 'stool_wood')
    E.place(bar.r + 1, bar.c + 1, 'stool_wood')
  end
  local run = math.min(3, math.max(1, w - 2))
  local c0 = x0 + math.max(1, (w - run) // 2)
  for r = y0 + 2, y1 - 1, 3 do
    for k = 0, run - 1 do
      local c = c0 + k
      local n = (r * 3 + k * 2) % #surfaces
      if E.place(r, c, 'table',
        { surfaces[n + 1], surfaces[(n + 1) % #surfaces + 1] }, kTrestleLift) then
        E.place(r - 1, c, 'chair')
        E.place(r + 1, c, 'stool_wood')
        E.rug(r, c, 'rug_checker')
      end
    end
  end
  E.fill_side('left', { 'barrel', 'shelf_stocked_nw_se', 'barrel', 'crate' }, 2, 1, 4)
  E.fill_side('right', { 'shelf_stocked_nw_se', 'barrel', 'crate', 'barrel' }, 2, 1, 3)
  E.fill_side('bottom', { 'barrel', 'crate', 'crate_stack', 'barrel' }, 2, 1, 4)
  E.fill_side('top', { 'shelf_stocked_nw_se', 'barrel', 'shelf_empty_nw_se' }, 3, 2, 3)
  local kegs = { { y0 + 1, x0 + 1 }, { y0 + 1, x1 - 1 }, { y1 - 1, x0 + 1 }, { y1 - 1, x1 - 1 },
                 { y0 + 1, E.cx - 2 }, { y0 + 1, E.cx + 2 } }
  for i = 1, #kegs do
    E.place(kegs[i][1], kegs[i][2], (i % 2 == 0) and 'barrel' or 'crate')
  end
  local pantry = { { y1 - 1, x0 + 2, 'sack' }, { y1 - 1, x1 - 2, 'basket' },
                   { y0 + 1, x0 + 2, 'sack' }, { y0 + 1, x1 - 2, 'basket' } }
  for i = 1, #pantry do E.place(pantry[i][1], pantry[i][2], pantry[i][3]) end
  E.rug(E.cy, E.cx, 'rug_bordered')
  local hang = E.wall_list('ne', { 'banner', 'tapestry', 'shield' })
  local light = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local hang_nw = E.wall_list('nw', { 'banner', 'tapestry', 'shield' })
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
-- with the open ground left between the groves and the signposts or the dead tree in the middle. The path cells are
-- protected and never blocked, and `E.place` refuses any tree that would close the way out of a free cell.
local function layout_forest(E, deep)
  local trees = deep and { 'tree_dead', 'tree_pine', 'tree_oak', 'tree_oak' }
                      or  { 'tree_oak', 'tree_oak', 'tree_pine', 'tree_pine' }
  local under = deep and { 'bush', 'stump', 'tree_dead' } or { 'bush', 'bush', 'stump' }
  local open_pool = deep and { 'bush', 'boulder', 'rubble', 'bones', 'tree_dead' }
                           or  { 'bush', 'boulder', 'rubble', 'bush', 'tree_oak' }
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
  if not deep then script.social.forest(E) end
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
  -- **Three bands of the wood**: the shoulder of the path (one cell off it), the band behind it and the rest of the
  -- clearing. A seed grows a grove of two or three trees one cell further out than where it stands; the seeds are
  -- few and far apart, so the wood frames the path without hiding the floor.
  for i = 1, #E.floor_cells do
    local idx = E.floor_cells[i]
    local d = dist[idx]
    if d ~= nil and not used[idx] then
      local chance = 0
      if d == 1 then chance = 22 elseif d == 3 then chance = 9 elseif d >= 4 then chance = 5 end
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
    local ruins = { 'column', 'rubble', 'rubble', 'bones' }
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
    local cells = { { r = E.cy, c = E.cx } }
    for _, cell in ipairs(E.near(E.cy, E.cx)) do cells[#cells + 1] = cell end
    E.place_any(cells, E.pick(E.role.feature))
  end
  E.place_any(E.near(E.cy, E.cx), E.pick({ 'skull', 'bones' }))
end

M.forest = function(E) layout_forest(E, false) end
M.forest_deep = function(E) layout_forest(E, true) end
M.village = layout_village
M.farm = layout_farm
M.river = layout_river
M.mountain = layout_mountain
M.shrine = layout_shrine
M.ruins = layout_ruins
-- **The library**: the walls carry spaced bookcases, stack rows in the middle face the aisle (two rows in rooms
-- nine cells high or more, one in the smallest), and the open bands hold reading tables with three clear sides,
-- candles, books, plants and urns. The reading tables keep at least four cells between them.
local function layout_library(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local cx, cy = E.cx, E.cy
  E.fill_side('top', { 'castle_bookcase_carved_facing_sw', 'bookcase_filled_nw_se',
                       'shelf_stocked_nw_se', 'castle_bookcase_carved_facing_sw' }, 2, 1, 5)
  E.fill_side('left', { 'castle_bookcase_carved_facing_se', 'bookcase_filled_ne_sw',
                        'shelf_stocked_nw_se', 'castle_bookcase_carved_facing_se' }, 2, 1, 4)
  E.fill_side('right', { 'castle_bookcase_carved_facing_nw', 'bookcase_filled_ne_sw',
                         'shelf_stocked_nw_se' }, 2, 1, 3)
  E.fill_side('bottom', { 'castle_bookcase_carved_facing_ne', 'bookcase_filled_nw_se',
                          'shelf_stocked_nw_se' }, 2, 1, 3)
  local stack_rows = (h >= 9) and { cy - 1, cy + 1 } or { cy - 1 }
  for i = 1, #stack_rows do
    local r = stack_rows[i]
    local names = (r < cy) and { 'bookcase_filled_nw_se', 'bookcase_filled_nw_se', 'shelf_stocked_nw_se' }
                                or { 'bookcase_filled_ne_sw', 'bookcase_filled_ne_sw', 'shelf_stocked_nw_se' }
    for c = x0 + 3, x1 - 3 do
      E.place(r, c, names[((c + i) % #names) + 1])
    end
  end
  local surfaces = { 'inkwell_quill', 'hourglass_wood', 'castle_table_book_illuminated_nw_se',
                     'castle_table_candelabra_nw_se', 'book_open_ne_sw', 'scroll_rolled',
                     'castle_table_flower_vase_roses' }
  local tables = {}
  local function open_neighbors(r, c)
    local n = 0
    if E.free_cell(r - 1, c) ~= nil then n = n + 1 end
    if E.free_cell(r + 1, c) ~= nil then n = n + 1 end
    if E.free_cell(r, c - 1) ~= nil then n = n + 1 end
    if E.free_cell(r, c + 1) ~= nil then n = n + 1 end
    return n
  end
  local function reading_table(r, c)
    if not E.free_cell(r, c) then return false end
    for i = 1, #tables do
      local t = tables[i]
      if math.abs(t[1] - r) + math.abs(t[2] - c) < 4 then return false end
    end
    -- Two chairs around a table need three clear sides, so no table is wedged against a shelf.
    if open_neighbors(r, c) < 3 then return false end
    local n = #tables
    if not E.place(r, c, 'table',
      { surfaces[(n * 2) % #surfaces + 1], surfaces[(n * 2 + 1) % #surfaces + 1] }, E.surface_lift) then
      return false
    end
    tables[#tables + 1] = { r, c }
    local chairs = { { r, c - 1 }, { r, c + 1 }, { r - 1, c }, { r + 1, c } }
    local made = 0
    for i = 1, #chairs do
      if made >= 2 then break end
      if E.place(chairs[i][1], chairs[i][2], (i <= 2) and 'chair' or 'stool_wood') then made = made + 1 end
    end
    E.place(r, c - 2, 'candelabra')
    E.place(r, c + 2, 'candelabra')
    return true
  end
  local skip_row = { [cy] = true }
  for i = 1, #stack_rows do skip_row[stack_rows[i]] = true end
  local row_order = {}
  local function add_row(r)
    if r <= y0 or r >= y1 or skip_row[r] then return end
    for i = 1, #row_order do if row_order[i] == r then return end end
    row_order[#row_order + 1] = r
  end
  add_row(y0 + 2); add_row(y1 - 2); add_row(y0 + 1); add_row(y1 - 1)
  for r = y0 + 1, y1 - 1 do add_row(r) end
  local want = (w >= 12 and h >= 9) and 4 or 3
  for i = 1, #row_order do
    local r = row_order[i]
    for d = 0, w do
      if #tables >= want then break end
      local c1, c2 = cx - d, cx + d
      if c1 > x0 and c1 < x1 then reading_table(r, c1) end
      if #tables >= want then break end
      if d > 0 and c2 > x0 and c2 < x1 then reading_table(r, c2) end
    end
    if #tables >= want then break end
  end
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
  local plants = { { y0 + 1, x0 + 1, 'castle_floor_urn' }, { y0 + 1, x1 - 1, 'bush' },
                   { y1 - 1, x0 + 1, 'bush' }, { y1 - 1, x1 - 1, 'castle_floor_urn' } }
  for i = 1, #plants do
    local p = plants[i]
    if not E.place(p[1], p[2], p[3]) then E.place_any(E.near(p[1], p[2]), p[3]) end
  end
  E.place_any(E.near(y0 + 1, x0 + 2), 'lectern_open_book_sw')
  E.place_any(E.near(y1 - 1, x1 - 2), 'lectern_open_book_sw')
  local carpet = E.pick({ 'rug_bordered', 'rug_checker', 'rug_carpet' })
  for c = x0 + 1, x1 - 1 do E.rug(cy, c, carpet) end
  for i = 1, #tables do E.rug(tables[i][1], tables[i][2], 'rug_checker') end
  if E.areas ~= nil then
    E.areas.table = { y0 + 1, x0 + 1, y1 - 1, x1 - 1 }
    E.areas.shelf = { y0 + 1, x0 + 1, y1 - 1, x1 - 1 }
    E.areas.aisle = { cy, x0 + 1, cy, x1 - 1 }
  end
  local ne_hang = E.wall_list('ne', { 'tapestry', 'painting', 'curtain', 'mirror', 'banner' })
  local ne_light = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'painting', 'curtain', 'mirror', 'banner' })
  local nw_light = E.wall_list('nw', { 'sconce', 'lantern', 'torch' })
  E.dress_wall('ne', 'painting_ne', ne_hang, ne_light, 4, 2)
  E.dress_wall('nw', 'tapestry_nw', nw_hang, nw_light, 4, 2)
end

-- The forge and the treasury are the two castle rooms whose layout grew out of `room_gen` to keep that
-- module under its ceiling; the rest of the castle rooms stay there.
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
  local ne_hang = E.wall_list('ne', { 'weapon_rack', 'skull', 'fireplace', 'banner' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'weapon_rack', 'skull', 'fireplace', 'banner' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'weapon_rack_ne', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'weapon_rack_nw', nw_hang, nw_light, 5, 2)
end

local function layout_castle_treasury(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local table_surface = { 'castle_table_crown', 'castle_table_jewel_box_nw_se', 'coins', 'castle_table_goblet', 'castle_table_silver_plate' }
  local table_cell = E.place_any(E.row_order(y0, E.cx), 'table',
    table_surface, E.surface_lift)
  if table_cell ~= nil then
    local r, c = table_cell.r, table_cell.c
    E.place_any({ { r = r + 1, c = c - 2 }, { r = r + 1, c = c + 2 } }, 'armor_stand')
    E.place_any({ { r = r + 1, c = c + 2 }, { r = r + 1, c = c - 2 } }, 'armor_stand')
  end
  E.fill_side('top', { 'castle_display_cabinet_facing_sw', 'castle_chest_of_drawers_facing_sw',
                       'castle_armoire_facing_sw' }, 2, 1, 4)
  E.fill_side('left', { 'castle_display_cabinet_facing_se', 'castle_chest_of_drawers_facing_se',
                        'castle_sideboard_facing_se' }, 2, 1, 4)
  E.fill_side('bottom', { 'chest' }, 2, 1, 4)
  E.fill_side('right', { 'chest' }, 2, 2, 3)
  E.place(y0 + 1, E.cx - 2, 'castle_statue_lion_facing_se')
  E.place(y0 + 1, E.cx + 2, 'castle_statue_lion_facing_sw')
  E.place(y1 - 1, E.cx - 2, 'brazier')
  E.place(y1 - 1, E.cx + 2, 'brazier')
  local clutter = { 'coins', 'castle_table_jewel_box_nw_se' }
  local placed = 0
  for _, cell in ipairs(E.near(E.cy, E.cx)) do
    if placed >= 3 then break end
    if E.place(cell.r, cell.c, clutter[(placed % #clutter) + 1]) then
      placed = placed + 1
    end
  end
  E.rug(E.cy, E.cx, 'rug_carpet')
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'shield', 'weapon_rack' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'shield', 'weapon_rack' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'shield_ne', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'shield_nw', nw_hang, nw_light, 5, 2)
end

M.traps = layout_traps
M.alchemist = layout_alchemist
M.workshop = layout_workshop
M.tavern = layout_tavern
M.study = layout_study
M.tower = layout_tower
M.library = layout_library
M.forge = layout_forge
M.castle_treasury = layout_castle_treasury

-- **The cloister**: a stone walk around a garden garth, with the arcade on the garden side; every room moves
-- its features a little (centre, side or walk, beds, hedges, benches, tree and planters) while the cross paths stay open.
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
  local slabs = { 'floor_slab_worn', 'floor_slab_c' }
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
  local plain_arcade = (rnd(2) == 0)
  if garden then
    local bay_ne = plain_arcade and 'arcade_plain_ne' or 'arcade_ne'
    local bay_nw = plain_arcade and 'arcade_plain_nw' or 'arcade_nw'
    local corner_name = plain_arcade and 'arcade_plain_corner' or 'arcade_corner'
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
    -- **The clipped hedge ring** is one cell thick round the beds: each piece is centred in its own cell, the four
    -- corners bend it at the inner corners and the cross path of every side stays open through it.
    put(iy0, ix0, 'hedge_corner', true)
    put(iy0, ix1, 'hedge_corner_e', true)
    put(iy1, ix0, 'hedge_corner_w', true)
    put(iy1, ix1, 'hedge_corner_s', true)
    for c = ix0 + 1, ix1 - 1 do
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
                          { iy1 - 1, ix0 + 1 }, { iy1 - 1, ix1 - 1 } }), 'tree_yew', true)
    else
      try_cells(shuffle({ { gy0, gx0 }, { gy0, gx1 }, { gy1, gx0 }, { gy1, gx1 } }), 'tree_yew', true)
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
end
M.cloister = layout_cloister

return M
