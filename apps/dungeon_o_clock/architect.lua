local kRole = require('roles')

local M = {}
local COLS, ROWS = 5, 5
local PITCH_X, PITCH_Y = 24, 20
local CORRIDOR_LINKS = 6

M.zones = {
  { id = 'forest', cells = { { 2, 3 }, { 3, 3 }, { 4, 3 } } },
  { id = 'castle', cells = {
      { 1, 2 }, { 1, 3 }, { 1, 4 }, { 2, 4 }, { 3, 4 }, { 4, 4 }, { 5, 4 },
      { 1, 5 }, { 3, 5 }, { 5, 5 } } },
  { id = 'abbey', cells = { { 2, 5 }, { 4, 5 } } },
  { id = 'catacombs', cells = {
      { 1, 1 }, { 2, 1 }, { 3, 1 }, { 4, 1 }, { 5, 1 },
      { 2, 2 }, { 3, 2 }, { 4, 2 }, { 5, 2 }, { 5, 3 } } },
}

M.specific = {
  { zone = 'forest', gc = 2, gr = 3, role = 'forest', design = 'clearing', name = 'forest_clearing' },
  { zone = 'castle', gc = 1, gr = 3, role = 'castle', design = 'kings_hall', name = 'kings_hall' },
  { zone = 'castle', gc = 1, gr = 4, role = 'castle_feast', design = 'dining_hall', name = 'dining_hall' },
  { zone = 'castle', gc = 1, gr = 2, role = 'library', design = 'great_library', name = 'great_library' },
  { zone = 'castle', gc = 1, gr = 5, role = 'castle_garden', design = 'parterre', name = 'parterre_west' },
  { zone = 'castle', gc = 3, gr = 5, role = 'castle_garden', design = 'parterre', name = 'parterre_centre' },
  { zone = 'castle', gc = 5, gr = 5, role = 'castle_garden', design = 'parterre', name = 'parterre_east' },
  { zone = 'abbey', gc = 2, gr = 5, role = 'abbey_garden', design = 'cloister', name = 'cloister_west' },
  { zone = 'abbey', gc = 4, gr = 5, role = 'abbey_garden', design = 'cloister', name = 'cloister_east' },
  { zone = 'catacombs', gc = 5, gr = 1, role = 'catacombs', design = 'deep_catacomb',
    name = 'deep_catacombs' },
}

M.secondary = {
  { zone = 'forest', gc = 3, gr = 3, role = 'garden', design = 'walled_garden', name = 'walled_garden' },
  { zone = 'forest', gc = 4, gr = 3, role = 'forest_deep', design = 'deep_wood', name = 'deep_wood' },
  { zone = 'castle', gc = 2, gr = 4, role = 'castle_guard', design = 'guardroom', name = 'guardroom' },
  { zone = 'castle', gc = 3, gr = 4, role = 'castle_chapel', design = 'chapel', name = 'royal_chapel' },
  { zone = 'castle', gc = 4, gr = 4, role = 'castle_chamber', design = 'chamber', name = 'royal_chamber' },
  { zone = 'castle', gc = 5, gr = 4, role = 'castle_treasury', design = 'treasury', name = 'royal_treasury' },
  { zone = 'catacombs', gc = 4, gr = 2, role = 'armory', design = 'crypt_hall', name = 'crypt_armory' },
  { zone = 'catacombs', gc = 5, gr = 2, role = 'prison', design = 'cellblock', name = 'torture_prison' },
}

local function next_seed(value)
  return (value * 1664525 + 1013904223) % 4294967296
end

local function make_rng(seed)
  local state = next_seed(seed)
  local function rnd(n)
    state = next_seed(state)
    return state % n
  end
  return rnd
end

local function cell_id(gc, gr)
  return (gr - 1) * COLS + gc
end

local function zone_map()
  local map = {}
  for i = 1, #M.zones do
    local zone = M.zones[i]
    for j = 1, #zone.cells do
      local cell = zone.cells[j]
      map[cell_id(cell[1], cell[2])] = zone.id
    end
  end
  return map
end

local function place_table(list, tier)
  local map = {}
  for i = 1, #list do
    local entry = list[i]
    local room = {}
    for key, value in pairs(entry) do room[key] = value end
    room.tier = tier
    map[cell_id(entry.gc, entry.gr)] = room
  end
  return map
end

local function size_designed(room, design, rnd)
  if design == 'clearing' then
    room.w, room.h = 13 + rnd(3), 11 + rnd(3)
  elseif design == 'kings_hall' then
    room.w, room.h = 14 + rnd(3), 12 + rnd(3)
  elseif design == 'dining_hall' then
    room.w, room.h = 11 + rnd(3), 8 + rnd(3)
  elseif design == 'great_library' then
    rnd(5)
    room.w, room.h = 11 + rnd(3), 8 + rnd(3)
  elseif design == 'guardroom' or design == 'treasury' then
    room.w, room.h = 8 + rnd(3), 6 + rnd(3)
  elseif design == 'chapel' or design == 'chamber' then
    room.w, room.h = 9 + rnd(3), 8 + rnd(3)
  elseif design == 'parterre' then
    room.w, room.h = 11 + rnd(4), 10 + rnd(3)
  elseif design == 'cloister' then
    room.w, room.h = 10 + rnd(4), 9 + rnd(3)
  elseif design == 'deep_catacomb' then
    room.w, room.h = 10 + rnd(3), 9 + rnd(3)
  elseif design == 'walled_garden' or design == 'deep_wood' then
    room.w, room.h = 9 + rnd(3), 8 + rnd(3)
  elseif design == 'crypt_hall' then
    rnd(5)
    room.w, room.h = 8 + rnd(3), 6 + rnd(3)
  elseif design == 'cellblock' then
    rnd(5)
    room.w, room.h = 9 + rnd(3), 6 + rnd(3)
  end
end

local function size_fill(room, rnd)
  if room.role == 'corridor' then
    if rnd(2) == 0 then
      room.w, room.h = 8 + rnd(5), 3 + rnd(2)
      room.horizontal = true
    else
      room.w, room.h = 3 + rnd(2), 8 + rnd(5)
      room.horizontal = false
    end
    return
  end
  local shape = rnd(5)
  if shape == 0 then
    room.w, room.h = 4 + rnd(3), 4 + rnd(3)
  elseif shape == 1 then
    room.w, room.h = 6 + rnd(3), 5 + rnd(4)
  elseif shape == 2 then
    room.w, room.h = 8 + rnd(3), 7 + rnd(3)
  elseif shape == 3 then
    room.w, room.h = 8 + rnd(4), 4 + rnd(2)
  else
    room.w, room.h = 4 + rnd(2), 8 + rnd(4)
  end
end

local function shuffle_themes(rnd)
  local list = {}
  for i = 1, #kRole.themes do list[i] = kRole.themes[i] end
  for i = #list, 2, -1 do
    local j = rnd(i) + 1
    list[i], list[j] = list[j], list[i]
  end
  return list
end

function M.make_world(the_seed)
  local rnd = make_rng(the_seed)
  local themes = shuffle_themes(rnd)
  local zones = zone_map()
  local specific = place_table(M.specific, 'specific')
  local secondary = place_table(M.secondary, 'secondary')
  local rooms, table_grid = {}, {}
  for gr = 1, ROWS do table_grid[gr] = {} end
  for gr = 1, ROWS do
    for gc = 1, COLS do
      local id = cell_id(gc, gr)
      local room = { id = id, grid_col = gc, grid_row = gr, doors = {}, door_list = {},
                     zone = zones[id] }
      local placed = specific[id] or secondary[id]
      if placed ~= nil then
        room.role, room.tier, room.design, room.name = placed.role, placed.tier, placed.design, placed.name
      end
      rooms[id] = room
      table_grid[gr][gc] = room
    end
  end
  local reserved = {}
  for i = 1, #M.specific do reserved[M.specific[i].role] = true end
  for i = 1, #M.secondary do reserved[M.secondary[i].role] = true end
  local next_theme = 1
  for id = 1, #rooms do
    local room = rooms[id]
    if room.role == nil then
      while next_theme <= #themes and reserved[themes[next_theme]] do next_theme = next_theme + 1 end
      room.role = themes[next_theme] or 'corridor'
      next_theme = next_theme + 1
      room.tier = 'fill'
      room.design = 'fill'
    end
  end
  for gr = 1, ROWS do
    for gc = 1, COLS do
      local room = table_grid[gr][gc]
      room.seed = next_seed((the_seed + room.id * 2654435761) % 4294967296)
    end
  end
  for id = 1, #rooms do
    local room = rooms[id]
    if room.tier == 'fill' then size_fill(room, rnd)
    else size_designed(room, room.design, rnd) end
  end
  for gr = 1, ROWS do
    for gc = 1, COLS do
      local room = table_grid[gr][gc]
      local sx = (gc - 1) * PITCH_X
      local sy = (gr - 1) * PITCH_Y
      room.x = sx + (PITCH_X - room.w) // 2
      room.y = sy + (PITCH_Y - room.h) // 2
      room.cx = room.x + (room.w - 1) // 2
      room.cy = room.y + (room.h - 1) // 2
    end
  end

  local function add_hdoor(left, right)
    local m = math.min(left.h, right.h)
    local lr = (m > 2) and (2 + rnd(m - 2)) or 1
    local variant = (rnd(2) == 0) and 'arch' or 'door'
    local a = { side = 'right', r = lr, c = left.w + 1, fr = lr, fc = left.w,
                to_room = right.id, edge = 'nw', variant = variant }
    local b = { side = 'left', r = lr, c = 1, fr = lr, fc = 2,
                to_room = left.id, edge = 'nw', variant = variant }
    left.doors.right = a
    left.door_list[#left.door_list + 1] = a
    right.doors.left = b
    right.door_list[#right.door_list + 1] = b
  end
  local function add_vdoor(top, bottom)
    local m = math.min(top.w, bottom.w)
    local lc = (m > 2) and (2 + rnd(m - 2)) or 1
    local variant = (rnd(2) == 0) and 'arch' or 'door'
    local a = { side = 'bottom', r = top.h + 1, c = lc, fr = top.h, fc = lc,
                to_room = bottom.id, edge = 'ne', variant = variant }
    local b = { side = 'top', r = 1, c = lc, fr = 2, fc = lc,
                to_room = top.id, edge = 'ne', variant = variant }
    top.doors.bottom = a
    top.door_list[#top.door_list + 1] = a
    bottom.doors.top = b
    bottom.door_list[#bottom.door_list + 1] = b
  end
  local function add_corridor(a, b, horiz)
    local c = { role = 'corridor', doors = {}, door_list = {}, horizontal = horiz,
                link_a = a.id, link_b = b.id }
    if horiz then
      c.w, c.h = 6 + rnd(4), 3 + rnd(2)
      c.x = (a.x + a.w + b.x - c.w) // 2
      c.y = a.y + (a.h - c.h) // 2
    else
      c.w, c.h = 3 + rnd(2), 6 + rnd(4)
      c.x = a.x + (a.w - c.w) // 2
      c.y = (a.y + a.h + b.y - c.h) // 2
    end
    c.id = #rooms + 1
    c.seed = next_seed((the_seed + c.id * 2654435761) % 4294967296)
    c.cx = c.x + (c.w - 1) // 2
    c.cy = c.y + (c.h - 1) // 2
    rooms[c.id] = c
    if horiz then add_hdoor(a, c); add_hdoor(c, b)
    else add_vdoor(a, c); add_vdoor(c, b) end
    return c
  end

  local catacomb_links = {
    { table_grid[2][5], table_grid[3][5], false },
    { table_grid[2][4], table_grid[2][5], true }, { table_grid[2][3], table_grid[2][4], true },
    { table_grid[2][2], table_grid[2][3], true }, { table_grid[2][1], table_grid[2][2], true },
    { table_grid[1][1], table_grid[2][1], false }, { table_grid[1][1], table_grid[1][2], true },
    { table_grid[1][2], table_grid[1][3], true }, { table_grid[1][3], table_grid[1][4], true },
    { table_grid[1][4], table_grid[1][5], true },
  }
  for gc = 2, COLS do
    catacomb_links[#catacomb_links + 1] = { table_grid[1][gc], table_grid[2][gc], false }
  end
  for i = #catacomb_links, 2, -1 do
    local j = rnd(i) + 1
    catacomb_links[i], catacomb_links[j] = catacomb_links[j], catacomb_links[i]
  end
  add_hdoor(table_grid[3][1], table_grid[3][2])
  add_hdoor(table_grid[3][2], table_grid[3][3])
  add_hdoor(table_grid[3][3], table_grid[3][4])
  add_hdoor(table_grid[3][4], table_grid[3][5])
  add_vdoor(table_grid[3][1], table_grid[4][1])
  add_hdoor(table_grid[4][1], table_grid[4][2])
  add_hdoor(table_grid[4][2], table_grid[4][3])
  add_hdoor(table_grid[4][3], table_grid[4][4])
  add_hdoor(table_grid[4][4], table_grid[4][5])
  add_vdoor(table_grid[2][1], table_grid[3][1])
  add_vdoor(table_grid[3][2], table_grid[4][2])
  add_vdoor(table_grid[3][3], table_grid[4][3])
  add_vdoor(table_grid[3][5], table_grid[4][5])
  for gc = 1, COLS do
    add_vdoor(table_grid[ROWS - 1][gc], table_grid[ROWS][gc])
  end
  for gc = 1, COLS - 1 do
    add_hdoor(table_grid[ROWS][gc], table_grid[ROWS][gc + 1])
  end
  local corridors = 0
  for i = 1, #catacomb_links do
    local link = catacomb_links[i]
    if i <= CORRIDOR_LINKS then
      add_corridor(link[1], link[2], link[3])
      corridors = corridors + 1
    elseif link[3] then
      add_hdoor(link[1], link[2])
    else
      add_vdoor(link[1], link[2])
    end
  end
  local start_room, exit_room = 12, 5
  local reach = { [start_room] = true }
  local queue, head = { start_room }, 1
  while head <= #queue do
    local room = rooms[queue[head]]
    head = head + 1
    for i = 1, #room.door_list do
      local to = room.door_list[i].to_room
      if not reach[to] then reach[to] = true; queue[#queue + 1] = to end
    end
  end
  local min_x, min_y, max_x, max_y = nil, nil, nil, nil
  for i = 1, #rooms do
    local room = rooms[i]
    if min_x == nil or room.x < min_x then min_x = room.x end
    if min_y == nil or room.y < min_y then min_y = room.y end
    if max_x == nil or room.x + room.w > max_x then max_x = room.x + room.w end
    if max_y == nil or room.y + room.h > max_y then max_y = room.y + room.h end
  end
  return { seed = the_seed, rooms = rooms, start = start_room, exit = exit_room,
           corridors = corridors, plan_x = min_x or 0, plan_y = min_y or 0,
           plan_w = (max_x or 1) - (min_x or 0), plan_h = (max_y or 1) - (min_y or 0),
           exit_reachable = exit_room ~= start_room and reach[exit_room] == true }
end

function M.zone_names()
  local names = {}
  for i = 1, #M.zones do names[i] = M.zones[i].id end
  return table.concat(names, ',')
end

return M
