-- The abbey rooms of the dungeon: the scriptorium, the refectory, the kitchen and the dormitory of the
-- Cistercian house. They live in a module of their own, as the four rooms of the castle do in `layouts_castle.lua`,
-- so neither file passes the 98 304 B of a module; `layouts_extra.lua` re-exports them under the names the roles
-- of `roles.lua` ask for.

local M = {}

local function paint(E, r, c, name)
  local idx = E.index_of(r, c)
  if E.floor_at[idx] ~= nil and not E.protected_cells[idx] then E.floor_at[idx] = name end
end

-- **The wall details of the abbey rooms** go on a plain bay only: an arcade of columns, a bench, a window or a
-- book cupboard of the wall holds neither a lantern nor a hanging, and the cupboard must stay seen.
local function dress_plain_wall(E, edge, hangs, lights)
  local slots = {}
  for _, slot in ipairs(E.wall_slots(edge)) do
    if E.wall_plain(E.index_of(slot.r, slot.c), edge) then slots[#slots + 1] = slot end
  end
  for i = 1, #slots, 2 do
    local pick = (i % 4 == 1) and lights or hangs
    if pick ~= nil and #pick > 0 then
      E.wall_put(edge, slots[i].r, slots[i].c, pick[((i - 1) // 4) % #pick + 1])
    end
  end
end

-- **A piece of furniture of the wall** (a press, a chest, the lectern of the exemplar) stands on a plain bay only:
-- an arcade of columns, a bench, a window or a book cupboard of the wall must stay seen. The nearest plain bay to
-- the place given is tried first.
local function plain_bays(E, edge, near_r, near_c)
  local out = {}
  for _, slot in ipairs(E.wall_slots(edge)) do
    if E.wall_plain(E.index_of(slot.r, slot.c), edge) then
      out[#out + 1] = { r = slot.r, c = slot.c,
                        d = math.abs(slot.r - near_r) + math.abs(slot.c - near_c) }
    end
  end
  table.sort(out, function(a, b)
    if a.d ~= b.d then return a.d < b.d end
    if a.r ~= b.r then return a.r < b.r end
    return a.c < b.c
  end)
  return out
end

local function wall_piece(E, edge, near_r, near_c, names)
  local k = E.rnd(#names)
  for _, cell in ipairs(plain_bays(E, edge, near_r, near_c)) do
    for i = 0, #names - 1 do
      if E.place(cell.r, cell.c, names[(k + i) % #names + 1]) then return cell end
    end
  end
  return nil
end

-- **The scriptorium of the abbey**: the brothers at their writing desks in two ranks facing the aisle, a run of
-- desks on each side of it with the scribe on the near side of his desk — his back to the viewer, the `sit_ne`
-- pose that faces the slope of the desk —, the presses of the house, the lectern of the exemplar at the head of
-- the aisle and the chests of the room. The desk is the sloped writing desk of the Cistercian sheet
-- (`scriptorium_desk_nw_se`), which draws its own parchment, inkwell and quill: no stack row of bookcases stands
-- in the middle of the room, as it does in the library, and the book cupboards of the wall (`wall_armarium`)
-- keep the books. The hour of the monks reads the `table`, `shelf` and `aisle` areas.
local function layout_abbey_scriptorium(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local cx, cy = E.cx, E.cy
  local scribes = { 'npc_monk_sit_ne_0', 'npc_monk_old_sit_ne_0', 'npc_monk_fat_sit_ne_0' }
  local desks, seats = {}, {}
  local function rank(r_desk, c0, c1)
    for c = c0, c1 do
      if E.place(r_desk, c, 'scriptorium_desk_nw_se') then
        desks[#desks + 1] = { r = r_desk, c = c }
        local i = #desks
        -- **The brother sits on the near side of his desk** (`sit_ne`, his back to the viewer): the owner read the
        -- far side as sitting in front of the desk. One desk in two keeps the seat for the monk of the hour
        -- (`areas.seats`), else the hour sends a brother to sit on the floor of the aisle.
        if i % 2 == 0 then
          if E.free_cell(r_desk + 1, c) ~= nil then seats[#seats + 1] = { r = r_desk + 1, c = c } end
        else
          E.place(r_desk + 1, c, scribes[(i - 1) % #scribes + 1])
        end
      end
    end
  end
  for _, r in ipairs({ cy - 2, cy + 2 }) do
    rank(r, x0 + 1, cx - 1)
    rank(r, cx + 1, x1 - 2)
  end
  -- **The aisle**: the runner from the door of the right wall to the left one and up the middle to the door of
  -- the north-east wall.
  for c = x0, x1 do E.rug(cy, c, 'rug_runner') end
  for r = y0, cy - 1 do E.rug(r, cx, 'rug_runner') end
  -- **The pieces of the wall** (the lectern of the exemplar, the presses and the chests) stand on a plain bay only.
  wall_piece(E, 'nw', cy, x0, { 'lectern_open_book_sw' })
  wall_piece(E, 'ne', cy - 3, cx - 2, { 'bookcase_filled_ne_sw' })
  wall_piece(E, 'ne', cy - 3, cx + 3, { 'shelf_stocked_nw_se' })
  wall_piece(E, 'nw', cy - 1, x0, { 'chest' })
  wall_piece(E, 'nw', cy + 1, x0, { 'chest' })
  wall_piece(E, 'ne', cy + 4, x1 - 2, { 'bookcase_filled_nw_se', 'pot_stone', 'pot', 'castle_floor_urn' })
  -- **The floor**: the boards of the room under the desks, the paving of the aisle and the medallion of the crossing.
  for r = y0, y1 do
    for c = x0, x1 do
      if E.inside(r, c) and r ~= cy then paint(E, r, c, 'floor_wood') end
    end
  end
  paint(E, cy, cx, 'floor_mosaic')
  if E.areas ~= nil then
    E.areas.table = { cy - 3, x0 + 1, cy + 3, x1 - 1 }
    E.areas.shelf = { y0, x0 + 1, y0 + 1, x1 - 1 }
    E.areas.aisle = { cy, x0 + 1, cy, x1 - 1 }
    if #seats > 0 then E.areas.seats = seats end
  end
  dress_plain_wall(E, 'ne', E.wall_list('ne', { 'tapestry', 'banner' }), E.wall_list('ne', { 'sconce', 'lantern' }))
  dress_plain_wall(E, 'nw', E.wall_list('nw', { 'tapestry', 'banner' }), E.wall_list('nw', { 'sconce', 'lantern' }))
end
M.abbey_scriptorium = layout_abbey_scriptorium

-- **The refectory of the abbey**: the trestle tables of the Cistercian sheet in two rows facing the aisle with a
-- bench on each side of every table, bread and cheese on the boards, the lectern of the reader, the stores of the
-- kitchen and the basin of the washing. The hour reads the `table`, `wash` and `aisle` areas.
local function layout_abbey_refectory(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local cx, cy = E.cx, E.cy
  local dishes = {
    { 'castle_table_bread_nw_se', 'tankard_wood' },
    { 'castle_table_cheese_nw_se', 'plate_bread_nw_se' },
    { 'castle_table_bread_nw_se', 'castle_table_goblet' },
    { 'plate_bread_nw_se', 'goblet_ornate' },
  }
  -- **The lectern goes down before the benches**: the wall of the abbey has only two plain bays, and a bench on
  -- the wall row would take the last place a piece of the wall could stand on.
  wall_piece(E, 'ne', y0, cx, { 'lectern_open_book_sw' })
  -- **The tables** run the width of the room with a bench on both sides of each; the ways in from the doors keep
  -- themselves clear, because `place` refuses the landing of a portal.
  local tables = {}
  local function table_row(r)
    for c = x0 + 1, x1 - 1 do
      local dish = dishes[(#tables + r + c) % #dishes + 1]
      if E.place(r, c, 'abbey_table_nw_se', dish, E.surface_lift) then
        tables[#tables + 1] = { r = r, c = c }
        E.place(r - 1, c, 'bench_nw_se')
        E.place(r + 1, c, 'bench_nw_se')
      end
    end
  end
  for _, r in ipairs({ cy - 2, cy + 2 }) do
    if r > y0 and r < y1 then table_row(r) end
  end
  -- **The aisle**: the runner between the doors of the two side walls and the way up to the door of the
  -- north-east wall.
  for c = x0, x1 do E.rug(cy, c, 'rug_runner') end
  for r = y0, cy - 1 do E.rug(r, cx, 'rug_runner') end
  -- **The stores of the kitchen** stand in the corner the tables leave and the basin of the washing on the second
  -- plain bay of the wall.
  local basin = wall_piece(E, 'ne', y0, x0 + 3, { 'castle_floor_basin' })
  E.place_any(E.near(y0, x0), 'tun')
  E.place_any(E.near(y0, x0), 'basket')
  -- **The floor**: plain slabs and the paved band of the aisle — the checkerboard of the role drowns the benches
  -- and the bread in ink, and the three cells of the doors keep it if `paint` refuses a protected cell.
  for r = y0, y1 do
    for c = x0, x1 do
      local idx = E.index_of(r, c)
      if E.inside(r, c) and E.floor_at[idx] ~= nil then
        E.floor_at[idx] = (r == cy) and 'floor_inlay' or
          (((r + c) % 2 == 0) and 'floor_slab_c' or 'floor_slab_worn')
      end
    end
  end
  if E.areas ~= nil then
    E.areas.table = { cy - 3, x0 + 1, cy + 3, x1 - 1 }
    E.areas.aisle = { cy, x0 + 1, cy, x1 - 1 }
    if basin ~= nil then
      E.areas.wash = { math.max(y0, basin.r - 1), math.max(x0, basin.c - 1),
                       math.min(y1, basin.r + 1), math.min(x1, basin.c + 1) }
    else
      E.areas.wash = { math.max(y0, y1 - 2), x0 + 1, y1 - 1, x1 - 1 }
    end
  end
  dress_plain_wall(E, 'ne', E.wall_list('ne', { 'tapestry', 'banner' }), E.wall_list('ne', { 'sconce', 'lantern' }))
  dress_plain_wall(E, 'nw', E.wall_list('nw', { 'tapestry', 'banner' }), E.wall_list('nw', { 'sconce', 'lantern' }))
end
M.abbey_refectory = layout_abbey_refectory

-- **The dormitory of the abbey**: the row of the brothers' plain beds along the north-east wall and the left one,
-- the screen wall of the cubicles of the right bay with a bed at each of its ends, a chest at the foot of every
-- bed and a straw mat beside it, the roofed lavatorium at the foot of the room, the basins of the wall on the
-- solid bays, the lectern of the rule at the head of the aisle and the brazier against the right wall. The bed is
-- the plain one of the abbey (`bed_abbey_head_ne`/`_nw`) and not the four-poster of the castle: the dormitory is
-- the work of a religious house. The hour of the monks reads the `bed`, `wash` and `aisle` areas.
local function layout_abbey_dorm(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local cx, cy = E.cx, E.cy
  local beds = {}
  -- **The sleepers**: the lying pose of the monk sheet is drawn over the bed of its own head — the `ne` and `nw`
  -- columns match `bed_abbey_head_ne` and `_nw` — laid on the mattress with its own lift, one bed in two.
  local sleepers = {
    ne = { 'npc_monk_sleep_ne_0', 'npc_monk_old_sleep_ne_0', 'npc_monk_fat_sleep_ne_0' },
    nw = { 'npc_monk_sleep_nw_0', 'npc_monk_old_sleep_nw_0', 'npc_monk_fat_sleep_nw_0' },
    se = { 'npc_monk_sleep_se_0', 'npc_monk_old_sleep_se_0', 'npc_monk_fat_sleep_se_0' },
    sw = { 'npc_monk_sleep_sw_0', 'npc_monk_old_sleep_sw_0', 'npc_monk_fat_sleep_sw_0' },
  }
  local kBedLift = 22
  -- **A bed is 148 px against the 128 px of the floor**: the bed goes one every three cells, and no bed hugs
  -- another one: the head of the first bed of the left wall crossed the foot of the first of the top wall.
  local used = {}
  local function occupy(r, c)
    for dr = -1, 1 do
      for dc = -1, 1 do used[(r + dr) * 128 + (c + dc)] = true end
    end
  end
  local function beds_along(cells, name, faces, foot)
    local gap = 3
    for i = 1, #cells do
      local r, c = cells[i][1], cells[i][2]
      gap = gap + 1
      -- a cell beside a door landing is refused by `place` (a solid prop never hugs a door), so the beds are
      -- spaced by this count instead of by the index of the side cell
      if gap >= 3 and #beds < 8 and used[r * 128 + c] == nil then
        local sleeper = (#beds % 2 == 0) and { E.pick(sleepers[faces]) } or nil
        if E.place(r, c, name, sleeper, kBedLift) then
          beds[#beds + 1] = { r = r, c = c, foot = foot }
          occupy(r, c)
          gap = 0
        end
      end
    end
  end
  local top, left = {}, {}
  for c = x0 + 1, x1 do top[#top + 1] = { y0 + 1, c } end
  for r = y0 + 2, y1 do left[#left + 1] = { r, x0 + 1 } end
  beds_along(top, 'bed_abbey_head_ne', 'ne', 'r')
  beds_along(left, 'bed_abbey_head_nw', 'nw', 'c')
  -- **The screen wall of the cubicles**: a low wall of the abbey across the right bay and the space behind it
  -- shut, with the bed of each end standing in front of it and its head to the wall. The wall does not hide the
  -- bed in front of it (the bed is drawn after it) and it is what makes the bay cubicles instead of a second row
  -- of beds in the open.
  local cw = math.min(x1 - 2, cx + 2)
  local cr0, cr1 = math.max(y0 + 3, cy - 1), math.min(y1 - 2, cy + 2)
  local function screen_wall()
    local put = {}
    for r = cr0, cr1 do
      local fi, bi = E.index_of(r, cw), E.index_of(r, cw - 1)
      if E.floor_at[fi] ~= nil and E.floor_at[bi] ~= nil and not E.blocked[fi] and not E.blocked[bi] and
         not E.protected_cells[fi] and not E.protected_cells[bi] and E.portal_at[fi] == nil and
         E.portal_at[bi] == nil and E.cell_obj[fi] == nil and E.cell_obj[bi] == nil and
         E.cell_wall_nw[fi] == nil then
        E.cell_wall_nw[fi], E.blocked[bi] = 'wall_low_nw', true
        put[#put + 1] = { fi = fi, bi = bi }
      end
    end
    if #put > 0 and (E.path_exists == nil or E.path_exists()) then return put end
    for i = 1, #put do E.cell_wall_nw[put[i].fi], E.blocked[put[i].bi] = nil, false end
    return nil
  end
  if screen_wall() ~= nil then
    beds_along({ { cr0, cw + 1 } }, 'bed_abbey_head_nw', 'nw', 'c')
    beds_along({ { cr1, cw + 1 } }, 'bed_abbey_head_nw', 'nw', 'c')
  end
  -- **The other two walls hold beds the other way round**: head to the right wall and head to the foot wall, the two
  -- beds of the sheet that face SE and SW, slept in by the poses of their own side.
  local right, foot_wall = {}, {}
  for r = y0 + 2, y1 do right[#right + 1] = { r, x1 - 1 } end
  for c = x0 + 1, x1 do foot_wall[#foot_wall + 1] = { y1 - 1, c } end
  beds_along(right, 'bed_abbey_head_se', 'se', 'c')
  beds_along(foot_wall, 'bed_abbey_head_sw', 'sw', 'r')
  for i = 1, #beds do
    local b = beds[i]
    local cells
    if b.foot == 'r' then
      cells = { { r = b.r + 1, c = b.c }, { r = b.r + 1, c = b.c - 1 }, { r = b.r + 1, c = b.c + 1 } }
    else
      cells = { { r = b.r, c = b.c + 1 }, { r = b.r - 1, c = b.c + 1 }, { r = b.r + 1, c = b.c + 1 } }
    end
    local at = E.place_any(cells, 'chest')
    if at ~= nil then E.rug(at.r, at.c, 'rug_straw') end
  end
  -- **The lavatorium**: the roofed wash basin of the foot of the room, with the basins of the wall over the beds.
  local wash
  for _, cell in ipairs(E.side_cells('bottom')) do
    if math.abs(cell.c - cx) <= 2 and E.place(cell.r, cell.c, 'lavatorium') then wash = cell; break end
  end
  if wash == nil then
    for _, cell in ipairs(E.near(y1, cx)) do
      if E.place(cell.r, cell.c, 'lavatorium') then wash = cell; break end
    end
  end
  -- **The basin of the wall** is fixed to a solid bay only: an arcade of columns, a bench, a window or a cupboard has
  -- nothing behind it to hold it, so the basin of a wall is hung on its solid bays and not over the beds.
  local function basins_on(edge, name)
    local n, gap = 0, 3
    for _, slot in ipairs(E.wall_slots(edge)) do
      if n >= 2 then break end
      gap = gap + 1
      if gap >= 3 and E.wall_plain(E.index_of(slot.r, slot.c), edge) and E.wall_put(edge, slot.r, slot.c, name) then
        n = n + 1
        gap = 0
      end
    end
  end
  basins_on('ne', 'lavatorium_wall_ne')
  basins_on('nw', 'lavatorium_wall_nw')
  -- **The aisle**: a runner down the middle from the beds to the lavatorium, and the lectern of the rule at its
  -- head.
  for r = y0 + 1, y1 - 1 do E.rug(r, cx, 'rug_runner') end
  for _, cell in ipairs(E.near(math.min(y1, y0 + 2), cx)) do
    if E.place(cell.r, cell.c, 'lectern_open_book_sw') then break end
  end
  -- **The brazier** stands against a wall: it is a fire, and the middle of the floor is the aisle the brothers
  -- cross. It takes the cell of the right wall nearest the middle of the room and a stool sits inside beside it.
  -- **One cell in from the wall**: the cell of the wall base takes `cell_wall_se` (the wall is drawn over it) and
  -- `place` refuses a solid prop on it, the same way a bed stands one cell into the room.
  local fire, cands = nil, {}
  for _, cell in ipairs(E.side_cells('right')) do
    cands[#cands + 1] = { r = cell.r, c = cell.c - 1, d = math.abs(cell.r - E.cy) }
  end
  table.sort(cands, function(a, b)
    if a.d ~= b.d then return a.d < b.d end
    return a.r < b.r
  end)
  for i = 1, #cands do
    -- the cell beside a door landing is refused, so the wall is walked outwards from the middle of the room
    if E.place(cands[i].r, cands[i].c, 'brazier') then fire = cands[i]; break end
  end
  if fire ~= nil then
    E.place_any({ { r = fire.r, c = fire.c - 1 }, { r = fire.r - 1, c = fire.c }, { r = fire.r + 1, c = fire.c } },
                'stool_wood')
  end
  E.fill_side('right', { 'chest', 'bench', 'stool_wood', 'pot_stone' }, 3, 2, 3)
  if E.areas ~= nil then
    E.areas.bed = { y0, x0, math.min(y1, y0 + 2), x1 }
    E.areas.aisle = { y0 + 1, math.max(x0, cx - 1), y1 - 1, math.min(x1, cx + 1) }
    if wash ~= nil then
      E.areas.wash = { math.max(y0, wash.r - 1), math.max(x0, wash.c - 1), math.min(y1, wash.r + 1),
                       math.min(x1, wash.c + 1) }
    end
  end
  -- **The wall details** go on a solid bay too: an arcade of columns, a bench, a window or a cupboard of the wall
  -- holds neither a lantern nor a hanging, so both are put on the plain bays of the wall only.
  dress_plain_wall(E, 'ne', E.wall_list('ne', { 'tapestry', 'banner' }), E.wall_list('ne', { 'lantern', 'sconce' }))
  dress_plain_wall(E, 'nw', E.wall_list('nw', { 'tapestry', 'banner' }), E.wall_list('nw', { 'lantern', 'sconce' }))
end
M.abbey_dorm = layout_abbey_dorm

-- **The kitchen of the abbey**: the fire of the hearth on a plain bay of the north-west wall (the plain bays of
-- the north-east wall are the approach of the north door), the workbench of the cooks beside it, the trough of
-- the washing and the millstone in the corners of the far wall, the two runs of the trestle table of the brothers
-- astride the aisle with their bread, cheese, salt and mortar, the stores of the house along the north-east wall
-- and the straw of the aisle. The hour of the cooks reads the `hearth`, `wash` and `aisle` areas.
local function layout_abbey_kitchen(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local cx, cy = E.cx, E.cy
  local dishes = {
    { 'castle_table_bread_nw_se', 'castle_table_spice_jar' },
    { 'plate_bread_nw_se', 'mortar_pestle_ne_sw' },
    { 'castle_table_cheese_nw_se', 'castle_table_spice_jar' },
    { 'castle_table_bread_nw_se', 'castle_table_goblet' },
  }
  -- **The fire** goes on the plain bay of the north-west wall nearest the middle of the room; a brazier carries
  -- it when the seed gives no plain bay at all.
  local fire = nil
  for _, cell in ipairs(plain_bays(E, 'nw', cy, x0)) do
    if E.wall_put('nw', cell.r, cell.c, 'fireplace_nw') then
      fire = cell
      break
    end
  end
  if fire == nil then fire = E.place_any(E.near(cy, x0 + 1), 'brazier') end
  local fr = (fire ~= nil) and fire.r or cy
  local fc = (fire ~= nil) and fire.c or (x0 + 1)
  -- **The stores of the house** stand along the north-east wall from its far end, away from the door of that wall:
  -- the tun of the brine, the crates, the barrels, the sack of the flour and the baskets.
  for _, name in ipairs({ 'tun', 'crate', 'crate_stack', 'barrel', 'sack', 'basket', 'sack', 'basket' }) do
    E.place_any(E.row_order(y0, x1), name)
  end
  -- **The workbench** of the cooks stands beside the fire, the millstone in the corner of the front wall and the
  -- trough of the washing against the far end of the right-hand wall, below the stores.
  E.place_any(E.near(fr, fc + 1), 'workbench_nw_se')
  E.place_any(E.near(fr, fc - 1), 'pot_stone')
  E.place_any(E.near(y1 - 1, x0 + 1), 'grindstone_ne_sw')
  local trough = E.place_any(E.near(y0 + 1, x1), 'trough')
  if trough ~= nil then E.place_any(E.near(trough.r, trough.c - 1), 'pot') end
  -- **The trestle table of the brothers** in two runs astride the aisle, a stool on the aisle side of each
  -- table; the aisle is the way between the two side doors and is left clear.
  local tables = 0
  local tr = cy + 2
  if tr < y1 then
    for c = x0 + 1, x1 - 1 do
      if c ~= cx then
        local dish = dishes[(tables + c) % #dishes + 1]
        if E.place(tr, c, 'abbey_table_nw_se', dish, E.surface_lift) then
          tables = tables + 1
          E.place(tr - 1, c, 'stool_wood')
        end
      end
    end
  end
  -- **The aisle**: the straw between the doors of the two side walls and the way up to the door of the
  -- north-east wall.
  for c = x0, x1 do E.rug(cy, c, 'rug_straw') end
  for r = y0, cy - 1 do E.rug(r, cx, 'rug_straw') end
  -- **The floor**: plain slabs of stone all over (the brick of the role drowns the tables in ink) and the earth
  -- worn rough in the corner of the fire.
  for r = y0, y1 do
    for c = x0, x1 do
      local idx = E.index_of(r, c)
      if E.inside(r, c) and E.floor_at[idx] ~= nil then
        E.floor_at[idx] = ((r + c) % 2 == 0) and 'floor_slab_c' or 'floor_slab_worn'
      end
    end
  end
  for r = fr, math.min(y1, fr + 1) do
    for c = fc, math.min(x1, fc + 1) do paint(E, r, c, 'floor_rough') end
  end
  if E.areas ~= nil then
    E.areas.hearth = { fr, fc, math.min(y1, fr + 2), math.min(x1, fc + 2) }
    E.areas.aisle = { cy, x0 + 1, cy, x1 - 1 }
    if trough ~= nil then
      E.areas.wash = { math.max(y0, trough.r - 1), math.max(x0, trough.c - 1),
                       math.min(y1, trough.r + 1), math.min(x1, trough.c + 1) }
    else
      E.areas.wash = { math.max(y0, y1 - 2), x0 + 1, y1 - 1, x1 - 1 }
    end
  end
  dress_plain_wall(E, 'ne', E.wall_list('ne', { 'banner' }), E.wall_list('ne', { 'sconce', 'lantern' }))
  dress_plain_wall(E, 'nw', E.wall_list('nw', { 'banner' }), E.wall_list('nw', { 'sconce', 'lantern' }))
end
M.abbey_kitchen = layout_abbey_kitchen

-- **The church of the abbey**: the altar of the house on the top wall under its candles, the choir of the office —
-- a rank of the monks' stalls on each side of the aisle facing each other, three rows deep —, the lectern of the
-- reading at the rood, the saints and the lamp of the abbey on the solid bays of the wall, the kneelers of the lay
-- brothers down the nave, the piers of the arcade and the runner of the aisle from the door to the choir. The
-- office walks the `altar` and `aisle` areas (pray, sing, kneel and walk).
local function layout_abbey_church(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local cx, cy = E.cx, E.cy
  -- **The sanctuary**: the altar takes the free bay of the top wall nearest the middle of the room — a door of the
  -- plan, a bay of columns or windows and the landing of a portal all refuse it — and the aisle follows it. The
  -- house has two: the bare stone one with its two candles and the one of the white cloth and the cross.
  local altar_name = (E.rnd(2) == 0) and 'altar_cross_nw_se' or 'altar_candles_nw_se'
  local altar = E.place_any(E.row_order(y0, E.cx), altar_name,
    { 'book_open_ne_sw', 'castle_table_goblet' }, E.altar_lift)
  local aisle = (altar ~= nil) and altar.c or E.cx
  local ar = (altar ~= nil) and altar.r or y0
  -- **The lamp of the sanctuary** is a lantern on a wall bracket: it hangs on a solid bay of a wall, never on the
  -- floor of the chancel, and the room gives none when the walls of the seed do not (the altar and the saints take
  -- the plain bays first).
  -- **The choir of the office**: the stalls in two ranks facing each other across the aisle, the `nw_se` on the
  -- left hand and the `ne_sw` on the right, three rows deep from the sanctuary.
  local choir_last = ar + 1
  for r = ar + 2, math.min(y1 - 3, ar + 4) do
    local n = 0
    for off = 1, 2 do
      if E.place(r, aisle - off, 'choir_stall_nw_se') then n = n + 1 end
      if E.place(r, aisle + off, 'choir_stall_ne_sw') then n = n + 1 end
    end
    if n > 0 then choir_last = r end
  end
  -- **The rood**: the lectern of the reading at the mouth of the choir, and the runner of the aisle from the foot of
  -- the room up to the sanctuary.
  E.place_any({ { r = choir_last + 1, c = aisle - 1 }, { r = choir_last + 1, c = aisle + 1 },
                { r = choir_last + 2, c = aisle - 1 } }, 'lectern_open_book_sw')
  -- **The two saints of the house** stand on the solid bays of the walls, never on the floor of the nave, and the
  -- lamp of the sanctuary hangs on the bay the saints leave.
  wall_piece(E, 'ne', y0, aisle - 2, { 'castle_statue_saint_facing_se' })
  wall_piece(E, 'nw', cy, x0, { 'castle_statue_saint_facing_sw' })
  wall_piece(E, 'ne', y0, aisle, { 'candelabra' })
  wall_piece(E, 'nw', cy, x0, { 'candelabra' })
  for r = y0 + 1, y1 - 1 do E.rug(r, aisle, 'rug_runner') end
  -- **The nave**: the kneelers of the lay brothers on both sides of the runner, one row in two so the nave is
  -- walked between them, and the piers of the arcade on the free row beside each rank.
  for r = choir_last + 1, y1 - 1, 2 do
    E.place(r, x0 + 1, 'column')
    E.place_any(E.near(r, x1 - 1), 'column')
  end
  for r = choir_last + 2, y1 - 1, 2 do
    for c = x0 + 1, x1 - 1 do
      if c < aisle then E.place(r, c, 'kneeler_chapel_se')
      elseif c > aisle then E.place(r, c, 'kneeler_chapel_sw') end
    end
  end
  -- **The floor**: plain slabs all over (the mosaic of the role drowns the stalls in ink), the paved inlay of the
  -- sanctuary and of the choir under the stalls.
  for r = y0, y1 do
    for c = x0, x1 do
      local idx = E.index_of(r, c)
      if E.inside(r, c) and E.floor_at[idx] ~= nil then
        E.floor_at[idx] = ((r + c) % 2 == 0) and 'floor_slab_c' or 'floor_slab_worn'
      end
    end
  end
  for r = y0, choir_last do
    for c = math.max(x0, aisle - 2), math.min(x1, aisle + 2) do paint(E, r, c, 'floor_inlay_abbey') end
  end
  if E.areas ~= nil then
    E.areas.altar = { y0, math.max(x0, aisle - 2), choir_last, math.min(x1, aisle + 2) }
    E.areas.aisle = { y0 + 1, aisle, y1 - 1, aisle }
  end
  dress_plain_wall(E, 'ne', E.wall_list('ne', { 'banner', 'tapestry' }), E.wall_list('ne', { 'sconce', 'lantern' }))
  dress_plain_wall(E, 'nw', E.wall_list('nw', { 'banner', 'tapestry' }), E.wall_list('nw', { 'sconce', 'lantern' }))
end
M.abbey_church = layout_abbey_church

return M
