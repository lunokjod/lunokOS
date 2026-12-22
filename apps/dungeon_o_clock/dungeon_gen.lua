local kRole = require('roles')
local kDifficulty = require('difficulty')

local M = {}
local COLS, ROWS = 5, 5
local PITCH_X, PITCH_Y = 24, 20
local CORRIDOR_LINKS = 6

M.zones = {
  { id = 'forest', cells = { { 2, 3 }, { 3, 3 }, { 4, 3 }, { 2, 2 } } },
  { id = 'castle', cells = {
      { 1, 2 }, { 1, 3 }, { 1, 4 }, { 2, 4 }, { 3, 4 }, { 4, 4 } } },
  -- **The abbey quarter**: the whole bottom row and the dormitory above it, six rooms instead of two courts.
  { id = 'abbey', cells = {
      { 1, 5 }, { 2, 5 }, { 3, 5 }, { 4, 5 }, { 5, 5 }, { 5, 4 } } },
  { id = 'catacombs', cells = {
      { 1, 1 }, { 2, 1 }, { 3, 1 }, { 4, 1 }, { 5, 1 },
      { 3, 2 }, { 4, 2 }, { 5, 2 }, { 5, 3 } } },
}

M.specific = {
  { zone = 'forest', gc = 2, gr = 3, role = 'forest', design = 'clearing', name = 'forest_clearing' },
  { zone = 'castle', gc = 1, gr = 3, role = 'castle', design = 'kings_hall', name = 'kings_hall' },
  { zone = 'castle', gc = 1, gr = 4, role = 'castle_feast', design = 'dining_hall', name = 'dining_hall' },
  { zone = 'castle', gc = 1, gr = 2, role = 'library', design = 'great_library', name = 'great_library' },
  { zone = 'abbey', gc = 1, gr = 5, role = 'abbey_scriptorium', design = 'scriptorium',
    name = 'abbey_scriptorium' },
  { zone = 'abbey', gc = 2, gr = 5, role = 'abbey_garden', design = 'cloister', name = 'cloister_west' },
  { zone = 'abbey', gc = 3, gr = 5, role = 'abbey_refectory', design = 'refectory',
    name = 'abbey_refectory' },
  { zone = 'abbey', gc = 4, gr = 5, role = 'abbey_kitchen', design = 'abbey_kitchen',
    name = 'abbey_kitchen' },
  { zone = 'abbey', gc = 5, gr = 5, role = 'abbey_church', design = 'abbey_church', name = 'abbey_church' },
  { zone = 'catacombs', gc = 5, gr = 1, role = 'catacombs', design = 'deep_catacomb',
    name = 'deep_catacombs' },
}

M.secondary = {
  { zone = 'forest', gc = 2, gr = 2, role = 'tavern', design = 'tavern', name = 'tavern' },
  { zone = 'forest', gc = 3, gr = 3, role = 'garden', design = 'walled_garden', name = 'walled_garden' },
  { zone = 'forest', gc = 4, gr = 3, role = 'forest_deep', design = 'deep_wood', name = 'deep_wood' },
  { zone = 'castle', gc = 2, gr = 4, role = 'castle_guard', design = 'guardroom', name = 'guardroom' },
  { zone = 'castle', gc = 3, gr = 4, role = 'castle_chapel', design = 'chapel', name = 'royal_chapel' },
  { zone = 'castle', gc = 4, gr = 4, role = 'castle_chamber', design = 'chamber', name = 'royal_chamber' },
  { zone = 'abbey', gc = 5, gr = 4, role = 'abbey_dorm', design = 'abbey_dorm', name = 'abbey_dorm' },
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
    return (state // 65536) % n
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

local function apply_room_delta(room, delta)
  if delta == 0 or room.w == nil or room.h == nil then return end
  room.w = math.max(4, room.w + delta)
  room.h = math.max(4, room.h + delta)
end

local function size_designed(room, design, rnd, delta)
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
  elseif design == 'scriptorium' then
    room.w, room.h = 11 + rnd(3), 8 + rnd(3)
  elseif design == 'refectory' then
    room.w, room.h = 11 + rnd(3), 8 + rnd(3)
  elseif design == 'abbey_kitchen' then
    room.w, room.h = 9 + rnd(3), 8 + rnd(3)
  elseif design == 'abbey_church' then
    room.w, room.h = 10 + rnd(4), 9 + rnd(3)
  elseif design == 'abbey_dorm' then
    room.w, room.h = 10 + rnd(3), 8 + rnd(3)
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
  elseif design == 'tavern' then
    room.w, room.h = 10 + rnd(3), 8 + rnd(3)
  end
  apply_room_delta(room, delta)
end

local function size_fill(room, rnd, delta)
  -- A corridor is five wide: a carpet lane down the middle and a row of columns on each side, with room to walk
  -- between them.
  if room.role == 'corridor' then
    if rnd(2) == 0 then
      room.w, room.h = 8 + rnd(5), 5 + rnd(2)
      room.horizontal = true
    else
      room.w, room.h = 5 + rnd(2), 8 + rnd(5)
      room.horizontal = false
    end
    apply_room_delta(room, delta)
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
  apply_room_delta(room, delta)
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

local function build_world(the_seed, delta)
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
    if room.tier == 'fill' then size_fill(room, rnd, delta)
    else size_designed(room, room.design, rnd, delta) end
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

  local function add_hdoor(left, right, forced)
    local m = math.min(left.h, right.h)
    local lr = forced or ((m > 2) and (2 + rnd(m - 2)) or 1)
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
  local function add_vdoor(top, bottom, forced)
    local m = math.min(top.w, bottom.w)
    local lc = forced or ((m > 2) and (2 + rnd(m - 2)) or 1)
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
                zone = (a.zone == b.zone and a.zone) or 'catacombs',
                link_a = a.id, link_b = b.id }
    if horiz then
      c.w, c.h = 6 + rnd(4), 5 + rnd(2)
      if c.w == c.h then c.w = c.w + 1 end
      c.x = (a.x + a.w + b.x - c.w) // 2
      c.y = a.y + (a.h - c.h) // 2
    else
      c.w, c.h = 5 + rnd(2), 6 + rnd(4)
      if c.w == c.h then c.h = c.h + 1 end
      c.x = a.x + (a.w - c.w) // 2
      c.y = (a.y + a.h + b.y - c.h) // 2
    end
    c.id = #rooms + 1
    c.seed = next_seed((the_seed + c.id * 2654435761) % 4294967296)
    c.cx = c.x + (c.w - 1) // 2
    c.cy = c.y + (c.h - 1) // 2
    rooms[c.id] = c
    if horiz then
      local m = math.min(a.h, c.h, b.h)
      local lane = (m > 2) and (2 + rnd(m - 2)) or 1
      add_hdoor(a, c, lane)
      add_hdoor(c, b, lane)
    else
      local m = math.min(a.w, c.w, b.w)
      local lane = (m > 2) and (2 + rnd(m - 2)) or 1
      add_vdoor(a, c, lane)
      add_vdoor(c, b, lane)
    end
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
  -- The tavern opens directly onto the forest clearing so the shopkeepers are found at the start.
  add_vdoor(table_grid[2][2], table_grid[3][2])
  local start_room, exit_room = 12, 5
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
           plan_w = (max_x or 1) - (min_x or 0), plan_h = (max_y or 1) - (min_y or 0) }
end

local function plan_adjacency(rooms)
  local adj = {}
  for i = 1, #rooms do adj[i] = {} end
  for i = 1, #rooms do
    local list = rooms[i].door_list or {}
    for j = 1, #list do
      local to = list[j].to_room
      if to ~= nil and rooms[to] ~= nil then adj[i][#adj[i] + 1] = to end
    end
  end
  return adj
end

local function reach_from(adj, start, skip_room, skip_a, skip_b)
  local seen = {}
  if start == nil or adj[start] == nil or start == skip_room then return seen end
  local queue, head = { start }, 1
  seen[start] = true
  while head <= #queue do
    local at = queue[head]
    head = head + 1
    local list = adj[at]
    for i = 1, #list do
      local to = list[i]
      if to ~= skip_room and not seen[to] and
         not ((at == skip_a and to == skip_b) or (at == skip_b and to == skip_a)) then
        seen[to] = true
        queue[#queue + 1] = to
      end
    end
  end
  return seen
end

-- A plan is valid when every level is reachable and there are at least two independent ways to the exit:
-- no single intermediate room and no single door separates the exit from the start.
local function check_plan(world)
  local rooms, start, finish = world.rooms, world.start, world.exit
  local adj = plan_adjacency(rooms)
  local reach = reach_from(adj, start)
  local all = true
  for i = 1, #rooms do
    if not reach[i] then all = false; break end
  end
  local exit_reachable = finish ~= start and reach[finish] == true
  local two = exit_reachable
  if two then
    for i = 1, #rooms do
      if i ~= start and i ~= finish and not reach_from(adj, start, i)[finish] then
        two = false; break
      end
    end
  end
  if two then
    for i = 1, #rooms do
      local list = adj[i]
      for j = 1, #list do
        local to = list[j]
        if i < to and not reach_from(adj, start, nil, i, to)[finish] then
          two = false; break
        end
      end
      if not two then break end
    end
  end
  return all, exit_reachable, two
end

local PLAN_ATTEMPTS = 32

-- **The catacombs under the deepest room**: three separate floors chained by stairs, each one its own
-- labyrinth of catacomb rooms and corridors. The floor of the first stair is 1 and the last one opens the next
-- dungeon, so entering the catacombs never ends the run.
M.catacomb_floors = 3
local CAT_COLS, CAT_ROWS = 3, 3
local CAT_START, CAT_EXIT = 1, 9

function M.under_seed(seed, floor)
  local value = next_seed((seed + floor * 2654435761) % 4294967296)
  if value == 0 then value = 1 end
  return value
end

local function cat_size(room, rnd, delta)
  if room.role == 'prison' then
    room.w, room.h = 9 + rnd(3), 6 + rnd(3)
  elseif room.role == 'ruins' then
    room.w, room.h = 8 + rnd(4), 6 + rnd(4)
  elseif room.role == 'traps' then
    room.w, room.h = 8 + rnd(3), 6 + rnd(3)
  else
    room.w, room.h = 10 + rnd(3), 9 + rnd(3)
  end
  apply_room_delta(room, delta)
end

local function cat_roles(rnd)
  local roles = { [CAT_START] = 'catacombs', [CAT_EXIT] = 'catacombs' }
  local pool = { 'prison', 'prison', 'catacombs', 'catacombs', 'catacombs', 'ruins', 'traps' }
  for i = #pool, 2, -1 do
    local j = rnd(i) + 1
    pool[i], pool[j] = pool[j], pool[i]
  end
  for id = 2, CAT_COLS * CAT_ROWS - 1 do roles[id] = pool[id - 1] end
  return roles
end

local function cat_edges()
  local list = {}
  for gr = 1, CAT_ROWS do
    for gc = 1, CAT_COLS do
      local a = (gr - 1) * CAT_COLS + gc
      if gc < CAT_COLS then
        list[#list + 1] = { a = a, b = a + 1, horiz = true, corridor = false }
      end
      if gr < CAT_ROWS then
        list[#list + 1] = { a = a, b = a + CAT_COLS, horiz = false, corridor = false }
      end
    end
  end
  return list
end

local function cat_edge_split(rnd)
  local all = cat_edges()
  for i = #all, 2, -1 do
    local j = rnd(i) + 1
    all[i], all[j] = all[j], all[i]
  end
  local parent = {}
  for i = 1, CAT_COLS * CAT_ROWS do parent[i] = i end
  local function find(x)
    while parent[x] ~= x do
      parent[x] = parent[parent[x]]
      x = parent[x]
    end
    return x
  end
  local tree, rest = {}, {}
  for i = 1, #all do
    local e = all[i]
    local ra, rb = find(e.a), find(e.b)
    if ra ~= rb then
      parent[ra] = rb
      tree[#tree + 1] = e
    else
      rest[#rest + 1] = e
    end
  end
  return tree, rest
end

local function cat_build(the_seed, edges, roles, sizes)
  local rooms, rnd = {}, make_rng(the_seed)
  for gr = 1, CAT_ROWS do
    for gc = 1, CAT_COLS do
      local id = (gr - 1) * CAT_COLS + gc
      local room = { id = id, grid_col = gc, grid_row = gr, doors = {}, door_list = {},
                     zone = 'catacombs', under = true, tier = 'fill', design = 'fill',
                     role = roles[id] }
      if id == CAT_START then room.stair_kind = 'up' elseif id == CAT_EXIT then room.stair_kind = 'down' end
      room.w, room.h = sizes[id][1], sizes[id][2]
      room.seed = next_seed((the_seed + id * 2654435761) % 4294967296)
      room.x = (gc - 1) * PITCH_X + (PITCH_X - room.w) // 2
      room.y = (gr - 1) * PITCH_Y + (PITCH_Y - room.h) // 2
      room.cx = room.x + (room.w - 1) // 2
      room.cy = room.y + (room.h - 1) // 2
      rooms[id] = room
    end
  end
  local function add_hdoor(left, right, forced)
    local m = math.min(left.h, right.h)
    local lr = forced or ((m > 2) and (2 + rnd(m - 2)) or 1)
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
  local function add_vdoor(top, bottom, forced)
    local m = math.min(top.w, bottom.w)
    local lc = forced or ((m > 2) and (2 + rnd(m - 2)) or 1)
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
                zone = 'catacombs', under = true, tier = 'fill', design = 'fill',
                link_a = a.id, link_b = b.id }
    if horiz then
      c.w, c.h = 6 + rnd(4), 5 + rnd(2)
      if c.w == c.h then c.w = c.w + 1 end
      c.x = (a.x + a.w + b.x - c.w) // 2
      c.y = a.y + (a.h - c.h) // 2
    else
      c.w, c.h = 5 + rnd(2), 6 + rnd(4)
      if c.w == c.h then c.h = c.h + 1 end
      c.x = a.x + (a.w - c.w) // 2
      c.y = (a.y + a.h + b.y - c.h) // 2
    end
    c.id = #rooms + 1
    c.seed = next_seed((the_seed + c.id * 2654435761) % 4294967296)
    c.cx = c.x + (c.w - 1) // 2
    c.cy = c.y + (c.h - 1) // 2
    rooms[c.id] = c
    if horiz then
      local m = math.min(a.h, c.h, b.h)
      local lane = (m > 2) and (2 + rnd(m - 2)) or 1
      add_hdoor(a, c, lane)
      add_hdoor(c, b, lane)
    else
      local m = math.min(a.w, c.w, b.w)
      local lane = (m > 2) and (2 + rnd(m - 2)) or 1
      add_vdoor(a, c, lane)
      add_vdoor(c, b, lane)
    end
  end
  local corridors = 0
  for i = 1, #edges do
    local e = edges[i]
    local a, b = rooms[e.a], rooms[e.b]
    if e.horiz then
      if a.grid_col > b.grid_col then a, b = b, a end
    else
      if a.grid_row > b.grid_row then a, b = b, a end
    end
    if e.corridor then
      add_corridor(a, b, e.horiz)
      corridors = corridors + 1
    elseif e.horiz then
      add_hdoor(a, b)
    else
      add_vdoor(a, b)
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
  return { seed = the_seed, rooms = rooms, start = CAT_START, exit = CAT_EXIT,
           corridors = corridors, under = true, plan_x = min_x or 0, plan_y = min_y or 0,
           plan_w = (max_x or 1) - (min_x or 0), plan_h = (max_y or 1) - (min_y or 0) }
end

function M.make_catacombs(the_seed, level)
  local value = kDifficulty.normalize(level or kDifficulty.plan())
  local delta = kDifficulty.profile(value).room_delta
  local seed = the_seed
  local world = nil
  for attempt = 1, PLAN_ATTEMPTS do
    local rnd = make_rng(seed)
    local roles = cat_roles(rnd)
    local size_rnd = make_rng(next_seed(seed + 17))
    local sizes = {}
    for id = 1, CAT_COLS * CAT_ROWS do
      local probe = { role = roles[id] }
      cat_size(probe, size_rnd, delta)
      sizes[id] = { probe.w, probe.h }
    end
    local edges, rest = cat_edge_split(rnd)
    local function evaluate()
      local w = cat_build(seed, edges, roles, sizes)
      local all, exit_reachable, two = check_plan(w)
      return w, all, exit_reachable, two
    end
    local w, all, exit_reachable, two = evaluate()
    local next_edge = 1
    while not (all and exit_reachable and two) and next_edge <= #rest do
      edges[#edges + 1] = rest[next_edge]
      next_edge = next_edge + 1
      w, all, exit_reachable, two = evaluate()
    end
    local want = 2 + rnd(3)
    local made = 0
    for i = 1, #edges do
      if made >= want then break end
      if not edges[i].corridor then
        edges[i].corridor = true
        local w2, a2, e2, t2 = evaluate()
        if a2 and e2 and t2 then
          w, all, exit_reachable, two = w2, a2, e2, t2
          made = made + 1
        else
          edges[i].corridor = false
        end
      end
    end
    w = cat_build(seed, edges, roles, sizes)
    local a3, e3, t3 = check_plan(w)
    w.all_reachable, w.exit_reachable, w.exit_two_ways = a3, e3, t3
    w.seed, w.plan_seed, w.attempts = the_seed, seed, attempt
    w.difficulty = value
    if a3 and e3 and t3 then return w end
    world = w
    seed = next_seed(seed)
  end
  return world
end

function M.make_world(the_seed, level)
  local value = kDifficulty.normalize(level or kDifficulty.plan())
  local delta = kDifficulty.profile(value).room_delta
  local seed = the_seed
  local world = nil
  for attempt = 1, PLAN_ATTEMPTS do
    world = build_world(seed, delta)
    local all, exit_reachable, two = check_plan(world)
    world.seed, world.plan_seed, world.attempts = the_seed, seed, attempt
    world.difficulty = value
    world.all_reachable, world.exit_reachable, world.exit_two_ways = all, exit_reachable, two
    if all and exit_reachable and two then return world end
    seed = next_seed(seed)
  end
  return world
end

function M.zone_names()
  local names = {}
  for i = 1, #M.zones do names[i] = M.zones[i].id end
  return table.concat(names, ',')
end

return M
