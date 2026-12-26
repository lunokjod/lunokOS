-- The zone generators: one for each surface zone (forest, castle, abbey and catacombs) and one for the
-- underground catacomb floor. A zone generator owns the cells of its zone, makes its rooms by calling the room
-- generator of every room with its params, places them on the grid and joins them with doors and corridors.

local kRoomGen = require('room_gen')

local M = {}
local COLS, ROWS = 6, 5
local PITCH_X, PITCH_Y = 24, 20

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

M.next_seed = next_seed
M.make_rng = make_rng

local function cell_id(gc, gr)
  return (gr - 1) * COLS + gc
end

local function room_seed(seed, id)
  return next_seed((seed + id * 2654435761) % 4294967296)
end

-- **The zones of the surface plan**: the cells each one owns and the rooms whose role and design are laid out
-- in advance. A cell with no entry here is a fill slot and takes the theme the game generator hands it, and **the
-- cells of a zone stand together** — one piece of the plan joined side to side, which `check_plan` refuses
-- otherwise: a quarter is a place, not a handful of rooms spread over the map.
local kZones = {
  -- **The garden is the way to the king's hall**: the clearing opens onto the walled garden and the hall of the
  -- kings stands on the far end of the garden's long side, so the deep wood keeps the cell the hall leaves.
  -- The second column carries the two stables — the farm one between the deep wood and the tavern, the castle one
  -- between the dining hall and the guardroom — and the castle parterre between the great library and the clearing.
  forest = {
    cells = { { 3, 3 }, { 4, 3 }, { 1, 2 }, { 2, 2 }, { 3, 2 } },
    rooms = {
      { gc = 3, gr = 3, tier = 'specific', role = 'forest', design = 'clearing', name = 'forest_clearing' },
      { gc = 3, gr = 2, tier = 'secondary', role = 'tavern', design = 'tavern', name = 'tavern' },
      { gc = 4, gr = 3, tier = 'secondary', role = 'garden', design = 'walled_garden', name = 'walled_garden' },
      { gc = 1, gr = 2, tier = 'secondary', role = 'forest_deep', design = 'deep_wood', name = 'deep_wood' },
      { gc = 2, gr = 2, tier = 'secondary', role = 'forest_stable', design = 'stable', name = 'forest_stable' },
    },
  },
  castle = {
    cells = { { 1, 3 }, { 2, 3 }, { 1, 4 }, { 2, 4 }, { 3, 4 }, { 4, 4 }, { 5, 4 }, { 5, 3 } },
    rooms = {
      { gc = 5, gr = 3, tier = 'specific', role = 'castle', design = 'kings_hall', name = 'kings_hall' },
      { gc = 1, gr = 4, tier = 'specific', role = 'castle_feast', design = 'dining_hall', name = 'dining_hall' },
      { gc = 1, gr = 3, tier = 'specific', role = 'library', design = 'great_library', name = 'great_library' },
      { gc = 2, gr = 3, tier = 'secondary', role = 'castle_garden', design = 'parterre', name = 'castle_garden' },
      { gc = 2, gr = 4, tier = 'secondary', role = 'castle_stable', design = 'stable', name = 'castle_stable' },
      { gc = 3, gr = 4, tier = 'secondary', role = 'castle_guard', design = 'guardroom', name = 'guardroom' },
      { gc = 4, gr = 4, tier = 'secondary', role = 'castle_chapel', design = 'royal_chapel', name = 'royal_chapel' },
      { gc = 5, gr = 4, tier = 'secondary', role = 'castle_chamber', design = 'chamber', name = 'royal_chamber' },
    },
  },
  -- **The abbey row keeps its inner chain** of scriptorium, cloister, refectory, kitchen and church, with the dorm
  -- above the church; the west end of the row, against the castle dining hall, is a fill slot.
  abbey = {
    cells = { { 1, 5 }, { 2, 5 }, { 3, 5 }, { 4, 5 }, { 5, 5 }, { 6, 5 }, { 6, 4 } },
    rooms = {
      { gc = 2, gr = 5, tier = 'specific', role = 'abbey_scriptorium', design = 'scriptorium',
        name = 'abbey_scriptorium' },
      { gc = 3, gr = 5, tier = 'specific', role = 'abbey_garden', design = 'cloister', name = 'cloister_west' },
      { gc = 4, gr = 5, tier = 'specific', role = 'abbey_refectory', design = 'refectory',
        name = 'abbey_refectory' },
      { gc = 5, gr = 5, tier = 'specific', role = 'abbey_kitchen', design = 'abbey_kitchen',
        name = 'abbey_kitchen' },
      { gc = 6, gr = 5, tier = 'specific', role = 'abbey_church', design = 'abbey_church', name = 'abbey_church' },
      { gc = 6, gr = 4, tier = 'secondary', role = 'abbey_dorm', design = 'abbey_dorm', name = 'abbey_dorm' },
    },
  },
  catacombs = {
    cells = { { 1, 1 }, { 2, 1 }, { 3, 1 }, { 4, 1 }, { 5, 1 }, { 6, 1 }, { 4, 2 }, { 5, 2 }, { 6, 2 }, { 6, 3 } },
    rooms = {
      { gc = 6, gr = 1, tier = 'specific', role = 'catacombs', design = 'deep_catacomb', name = 'deep_catacombs' },
      { gc = 5, gr = 2, tier = 'secondary', role = 'armory', design = 'crypt_hall', name = 'crypt_armory' },
      { gc = 6, gr = 2, tier = 'secondary', role = 'prison', design = 'cellblock', name = 'torture_prison' },
    },
    corridors = true,
  },
}

M.order = { 'forest', 'castle', 'abbey', 'catacombs' }

function M.cells(zone_id)
  local def = kZones[zone_id]
  return (def ~= nil) and def.cells or {}
end

-- Every fixed room of every zone with its cell id: the game generator reads them to know where a giver kind or
-- a reserved role lives.
function M.fixed_rooms()
  local out = {}
  for _, zone_id in ipairs(M.order) do
    local def = kZones[zone_id]
    for _, entry in ipairs(def.rooms) do
      out[#out + 1] = { zone = zone_id, id = cell_id(entry.gc, entry.gr), gc = entry.gc, gr = entry.gr,
                        tier = entry.tier, role = entry.role, design = entry.design, name = entry.name }
    end
  end
  return out
end

-- The cells of the plan that are fill slots, by room id: the game generator hands them the theme pool.
function M.fill_cells()
  local fixed = {}
  for _, entry in ipairs(M.fixed_rooms()) do fixed[entry.id] = true end
  local out = {}
  for _, zone_id in ipairs(M.order) do
    for _, cell in ipairs(kZones[zone_id].cells) do
      local id = cell_id(cell[1], cell[2])
      if not fixed[id] then
        out[#out + 1] = { zone = zone_id, id = id, gc = cell[1], gr = cell[2] }
      end
    end
  end
  table.sort(out, function(a, b) return a.id < b.id end)
  return out
end

-- **The plan check**: every room reachable from the start and two independent ways to the exit — no single
-- intermediate room and no single door separates them.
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

-- **The king's hall opens from the royal garden**: the audience hall of the castle always follows the walled
-- garden of the forest, so a plan whose hall has no door to the garden is no plan at all.
local function garden_before_hall(rooms)
  for i = 1, #rooms do
    local room = rooms[i]
    if room.design == 'kings_hall' then
      local opens = false
      local list = room.door_list or {}
      for j = 1, #list do
        local to = rooms[list[j].to_room]
        if to ~= nil and to.design == 'walled_garden' then opens = true; break end
      end
      if not opens then return false end
    end
  end
  return true
end

-- **The rooms of a zone are one piece of the plan**: the cells a zone owns join side to side, so the map reads as
-- quarters — the forest, the castle, the abbey, the catacombs — and never as a room of one zone dropped between the
-- rooms of another. A corridor level carries no cell and is not counted.
local function zones_contiguous(rooms)
  local cells, names = {}, {}
  for i = 1, #rooms do
    local room = rooms[i]
    if room.zone ~= nil and room.grid_col ~= nil and room.grid_row ~= nil then
      local set = cells[room.zone]
      if set == nil then
        set = {}
        cells[room.zone] = set
        names[#names + 1] = room.zone
      end
      set[room.grid_col * 100 + room.grid_row] = true
    end
  end
  for i = 1, #names do
    local set = cells[names[i]]
    local start, total = nil, 0
    for key in pairs(set) do
      total = total + 1
      if start == nil or key < start then start = key end
    end
    local seen, queue, head, reached = { [start] = true }, { start }, 1, 1
    while head <= #queue do
      local key = queue[head]
      head = head + 1
      local gc, gr = key // 100, key % 100
      local around = { (gc - 1) * 100 + gr, (gc + 1) * 100 + gr, gc * 100 + gr - 1, gc * 100 + gr + 1 }
      for j = 1, 4 do
        local n = around[j]
        if set[n] and not seen[n] then
          seen[n] = true
          reached = reached + 1
          queue[#queue + 1] = n
        end
      end
    end
    if reached ~= total then return false end
  end
  return true
end

function M.check_plan(world)
  local rooms, start, finish = world.rooms, world.start, world.exit
  local adj = plan_adjacency(rooms)
  local reach = reach_from(adj, start)
  local all = true
  for i = 1, #rooms do
    if not reach[i] then all = false; break end
  end
  if all then all = garden_before_hall(rooms) end
  if all then all = zones_contiguous(rooms) end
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

-- **The lane of a door**: the middle of the room, which is the axis every layout is composed round, and a lane
-- aside when the room already has a door on that side — a side may hold more than one door, and each one needs its
-- own passage in. The lane stays one cell clear of the corners.
local function side_lane(room, side, horizontal)
  local n = horizontal and room.h or room.w
  local mid = (n + 1) // 2
  local used = {}
  local list = room.door_list or {}
  for i = 1, #list do
    local d = list[i]
    if d.side == side then used[horizontal and d.r or d.c] = true end
  end
  local picks = { mid, mid - 2, mid + 2, mid - 4, mid + 4, mid - 1, mid + 1, mid - 3, mid + 3 }
  for i = 1, #picks do
    local lane = picks[i]
    if lane >= 2 and lane <= n - 1 and not used[lane] then return lane end
  end
  return mid
end

-- **The doors a zone generator puts between two rooms**: a horizontal pair (`left` opens onto `right`) or a
-- vertical one (`top` opens onto `bottom`). A door is on the axis of the room it opens from, so the way from the
-- middle of the room to the door runs straight and a layout is composed round its doors; `forced` overrides it
-- for a passage that has to line up with another.
function M.door_h(left, right, rnd, forced)
  local lr = forced or side_lane(left, 'right', true)
  local rr = forced or side_lane(right, 'left', true)
  local variant = (rnd(2) == 0) and 'arch' or 'door'
  local a = { side = 'right', r = lr, c = left.w + 1, fr = lr, fc = left.w,
              to_room = right.id, edge = 'nw', variant = variant }
  local b = { side = 'left', r = rr, c = 1, fr = rr, fc = 2,
              to_room = left.id, edge = 'nw', variant = variant }
  left.doors.right = a
  left.door_list[#left.door_list + 1] = a
  right.doors.left = b
  right.door_list[#right.door_list + 1] = b
end

function M.door_v(top, bottom, rnd, forced)
  local lc = forced or side_lane(top, 'bottom', false)
  local rc = forced or side_lane(bottom, 'top', false)
  local variant = (rnd(2) == 0) and 'arch' or 'door'
  local a = { side = 'bottom', r = top.h + 1, c = lc, fr = top.h, fc = lc,
              to_room = bottom.id, edge = 'ne', variant = variant }
  local b = { side = 'top', r = 1, c = rc, fr = 2, fc = rc,
              to_room = top.id, edge = 'ne', variant = variant }
  top.doors.bottom = a
  top.door_list[#top.door_list + 1] = a
  bottom.doors.top = b
  bottom.door_list[#bottom.door_list + 1] = b
end

local function add_corridor(world, edge, rnd)
  local a, b = edge.a, edge.b
  local c = { role = 'corridor', doors = {}, door_list = {}, horizontal = edge.horizontal,
              zone = a.zone, link_a = a.id, link_b = b.id }
  if edge.horizontal then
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
  c.id = world.rooms_built + 1
  world.rooms_built = c.id
  c.seed = room_seed(world.plan_seed, c.id)
  c.cx = c.x + (c.w - 1) // 2
  c.cy = c.y + (c.h - 1) // 2
  world.rooms[c.id] = c
  world.corridors = world.corridors + 1
  if edge.horizontal then
    M.door_h(a, c, rnd)
    M.door_h(c, b, rnd)
  else
    M.door_v(a, c, rnd)
    M.door_v(c, b, rnd)
  end
  return c
end

-- The internal links of a zone, vertical ones from the bottom row up and then horizontal ones from the right
-- column left, so a room's front door comes before its back one in its door list.
local function zone_edges(rooms)
  local by_cell, edges = {}, {}
  for _, room in ipairs(rooms) do by_cell[room.grid_col * 100 + room.grid_row] = room end
  for gc = 1, COLS do
    for gr = ROWS - 1, 1, -1 do
      local a, b = by_cell[gc * 100 + gr], by_cell[gc * 100 + gr + 1]
      if a ~= nil and b ~= nil then edges[#edges + 1] = { a = a, b = b, horizontal = false } end
    end
  end
  for gr = 1, ROWS do
    for gc = COLS - 1, 1, -1 do
      local a, b = by_cell[gc * 100 + gr], by_cell[(gc + 1) * 100 + gr]
      if a ~= nil and b ~= nil then edges[#edges + 1] = { a = a, b = b, horizontal = true } end
    end
  end
  return edges
end

-- **The requirements a zone takes**: the character picks the room whose role spawns its kind, the chest the
-- largest other room with room for it, and the objects follow the room they belong to.
local function resolve(rooms, params)
  local reqs = params.requirements
  if reqs == nil or #reqs == 0 then return end
  local function find(kind, as)
    for i = 1, #reqs do
      local req = reqs[i]
      if req.kind == kind and (as == nil or req.as == as) then return req end
    end
    return nil
  end
  local giver_room = nil
  local giver = find('character')
  if giver ~= nil then
    local preferred, rest = {}, {}
    for _, room in ipairs(rooms) do
      if room.role ~= 'corridor' and room.id ~= params.start then
        if room.role == giver.role then preferred[#preferred + 1] = room
        else rest[#rest + 1] = room end
      end
    end
    local order = {}
    for _, room in ipairs(preferred) do order[#order + 1] = room end
    for _, room in ipairs(rest) do order[#order + 1] = room end
    for _, room in ipairs(rooms) do
      if room.id == params.start and room.role ~= 'corridor' then order[#order + 1] = room end
    end
    for _, room in ipairs(order) do
      if kRoomGen.accept(room, giver, {}) then giver_room = room.id; break end
    end
  end
  local chest_room = nil
  local chest = find('location', 'chest')
  if chest ~= nil then
    local list = {}
    for _, room in ipairs(rooms) do
      if room.role ~= 'corridor' and room.id ~= giver_room then list[#list + 1] = room end
    end
    table.sort(list, function(a, b)
      local aa, bb = a.w * a.h, b.w * b.h
      if aa ~= bb then return aa > bb end
      return a.id < b.id
    end)
    for _, room in ipairs(list) do
      if kRoomGen.accept(room, chest, { giver_room = giver_room, min_area = 30 }) then
        chest_room = room.id; break
      end
    end
    if chest_room == nil then
      for _, room in ipairs(list) do
        if kRoomGen.accept(room, chest, { giver_room = giver_room, min_area = 0 }) then
          chest_room = room.id; break
        end
      end
    end
  end
  for i = 1, #reqs do
    local req = reqs[i]
    if req.kind == 'location' and req.as == 'giver' then
      req.room = giver_room
    elseif req.kind == 'object' then
      req.room = (req.as == 'reward') and chest_room or giver_room
    elseif req.kind == 'story' then
      req.giver_room, req.target_room = giver_room, chest_room
    end
  end
end

local function place_room(room)
  local sx = (room.grid_col - 1) * PITCH_X
  local sy = (room.grid_row - 1) * PITCH_Y
  room.x = sx + (PITCH_X - room.w) // 2
  room.y = sy + (PITCH_Y - room.h) // 2
  room.cx = room.x + (room.w - 1) // 2
  room.cy = room.y + (room.h - 1) // 2
end

local function build_zone(zone_id, params)
  local def = kZones[zone_id]
  local fixed = {}
  for _, entry in ipairs(def.rooms) do fixed[cell_id(entry.gc, entry.gr)] = entry end
  -- **The neighbour of every side**: a room generator may need to know which room it opens onto before it knows
  -- its own size, as the walled garden does with the clearing it is entered from.
  local fill = params.fill_roles or {}
  local sides_of = {}
  for _, cell in ipairs(def.cells) do
    local gc, gr = cell[1], cell[2]
    local id = cell_id(gc, gr)
    local entry = fixed[id]
    sides_of[gc * 100 + gr] = { role = entry ~= nil and entry.role or (fill[id] or 'corridor'),
                                design = entry ~= nil and entry.design or 'fill' }
  end
  local function sides(gc, gr)
    return { left = sides_of[(gc - 1) * 100 + gr], right = sides_of[(gc + 1) * 100 + gr],
             top = sides_of[gc * 100 + gr - 1], bottom = sides_of[gc * 100 + gr + 1] }
  end
  local rooms = {}
  for _, cell in ipairs(def.cells) do
    local gc, gr = cell[1], cell[2]
    local id = cell_id(gc, gr)
    local entry = fixed[id]
    local room
    if entry ~= nil then
      room = { id = id, grid_col = gc, grid_row = gr, zone = zone_id, tier = entry.tier,
               role = entry.role, design = entry.design, name = entry.name }
    else
      room = { id = id, grid_col = gc, grid_row = gr, zone = zone_id, tier = 'fill',
               role = fill[id] or 'corridor', design = 'fill' }
    end
    room.doors, room.door_list = {}, {}
    room.seed = room_seed(params.seed, room.id)
    kRoomGen.plan(room, { rnd = make_rng(room.seed), delta = params.delta or 0, sides = sides(gc, gr) })
    place_room(room)
    rooms[#rooms + 1] = room
  end
  table.sort(rooms, function(a, b) return a.id < b.id end)
  resolve(rooms, params)
  return { id = zone_id, rooms = rooms, edges = zone_edges(rooms) }
end

-- **The underground catacomb floor**: a 3 x 3 labyrinth of prison, catacombs, ruins and traps rooms joined by a
-- spanning tree of doors and the rest of the edges, some of them corridors.
local CAT_COLS, CAT_ROWS = 3, 3
local CAT_START, CAT_EXIT = 1, 9
local CAT_POOL = { 'prison', 'prison', 'catacombs', 'catacombs', 'catacombs', 'ruins', 'traps' }

local function cat_roles(rnd)
  local roles = { [CAT_START] = 'catacombs', [CAT_EXIT] = 'catacombs' }
  local pool = {}
  for i = 1, #CAT_POOL do pool[i] = CAT_POOL[i] end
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
        list[#list + 1] = { a = a, b = a + 1, horizontal = true, corridor = false }
      end
      if gr < CAT_ROWS then
        list[#list + 1] = { a = a, b = a + CAT_COLS, horizontal = false, corridor = false }
      end
    end
  end
  return list
end

local function cat_tree(rnd)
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

local function cat_sizes(seed, delta, roles)
  local sizes = {}
  for gr = 1, CAT_ROWS do
    for gc = 1, CAT_COLS do
      local id = (gr - 1) * CAT_COLS + gc
      local probe = { id = id, grid_col = gc, grid_row = gr, zone = 'catacombs', under = true,
                      tier = 'fill', design = 'fill', role = roles[id] }
      kRoomGen.plan(probe, { rnd = make_rng(room_seed(seed, id)), delta = delta })
      sizes[id] = { probe.w, probe.h }
    end
  end
  return sizes
end

local function cat_world(seed, roles, sizes, active)
  local rnd = make_rng(next_seed(seed + 101))
  local world = { seed = seed, plan_seed = seed, rooms = {}, rooms_built = 0, corridors = 0,
                  start = CAT_START, exit = CAT_EXIT, under = true }
  for gr = 1, CAT_ROWS do
    for gc = 1, CAT_COLS do
      local id = (gr - 1) * CAT_COLS + gc
      local room = { id = id, grid_col = gc, grid_row = gr, doors = {}, door_list = {},
                     zone = 'catacombs', under = true, tier = 'fill', design = 'fill', role = roles[id],
                     w = sizes[id][1], h = sizes[id][2] }
      if id == CAT_START then room.stair_kind = 'up' elseif id == CAT_EXIT then room.stair_kind = 'down' end
      room.seed = room_seed(seed, id)
      place_room(room)
      world.rooms[id] = room
      world.rooms_built = id
    end
  end
  for i = 1, #active do
    local e = active[i]
    local a, b = world.rooms[e.a], world.rooms[e.b]
    if e.horizontal and a.grid_col > b.grid_col then a, b = b, a end
    if not e.horizontal and a.grid_row > b.grid_row then a, b = b, a end
    if e.corridor then
      add_corridor(world, { a = a, b = b, horizontal = e.horizontal }, rnd)
    elseif e.horizontal then
      M.door_h(a, b, rnd)
    else
      M.door_v(a, b, rnd)
    end
  end
  local min_x, min_y, max_x, max_y = nil, nil, nil, nil
  for i = 1, #world.rooms do
    local room = world.rooms[i]
    if min_x == nil or room.x < min_x then min_x = room.x end
    if min_y == nil or room.y < min_y then min_y = room.y end
    if max_x == nil or room.x + room.w > max_x then max_x = room.x + room.w end
    if max_y == nil or room.y + room.h > max_y then max_y = room.y + room.h end
  end
  world.plan_x, world.plan_y = min_x or 0, min_y or 0
  world.plan_w, world.plan_h = (max_x or 1) - (min_x or 0), (max_y or 1) - (min_y or 0)
  return world
end

local function build_floor(params)
  local seed, delta = params.seed, params.delta or 0
  local rnd = make_rng(seed)
  local roles = cat_roles(rnd)
  local sizes = cat_sizes(seed, delta, roles)
  local tree, rest = cat_tree(rnd)
  local active = {}
  for i = 1, #tree do active[#active + 1] = tree[i] end
  local w = cat_world(seed, roles, sizes, active)
  local all, exit_reachable, two = M.check_plan(w)
  local next_edge = 1
  while not (all and exit_reachable and two) and next_edge <= #rest do
    active[#active + 1] = rest[next_edge]
    next_edge = next_edge + 1
    w = cat_world(seed, roles, sizes, active)
    all, exit_reachable, two = M.check_plan(w)
  end
  local want = 2 + rnd(3)
  local made = 0
  for i = next_edge, #rest do
    if made >= want then break end
    rest[i].corridor = true
    active[#active + 1] = rest[i]
    local w2 = cat_world(seed, roles, sizes, active)
    local a2, e2, t2 = M.check_plan(w2)
    if a2 and e2 and t2 then
      w, all, exit_reachable, two = w2, a2, e2, t2
      made = made + 1
    else
      rest[i].corridor = false
      active[#active] = nil
    end
  end
  return cat_world(seed, roles, sizes, active)
end

-- **The old library**: the single hall under the great library, reached by the hidden steps of the library. Its
-- two stairways are its only doors: the arrival flight back to the great library and the flight down to the
-- catacombs, and both are drawn as steps going down (`stairs_down`): the hall lies under the library, so no
-- flight climbs inside it. The world is one room with the start and the exit on the same id.
local function build_old_library(params)
  local seed, delta = params.seed, params.delta or 0
  local probe = { id = 1, grid_col = 1, grid_row = 1, zone = 'old_library', tier = 'fill',
                  design = 'old_library', role = 'old_library' }
  kRoomGen.plan(probe, { rnd = make_rng(room_seed(seed, 1)), delta = delta })
  local world = { seed = seed, plan_seed = seed, rooms = {}, rooms_built = 1, corridors = 0,
                  start = 1, exit = 1 }
  local room = { id = 1, grid_col = 1, grid_row = 1, doors = {}, door_list = {}, zone = 'old_library',
                 tier = 'fill', design = 'old_library', role = 'old_library',
                 w = probe.w, h = probe.h, stair_kinds = { 'up', 'down' }, stairs_down = true }
  room.seed = room_seed(seed, 1)
  place_room(room)
  world.rooms[1] = room
  world.plan_x, world.plan_y = room.x, room.y
  world.plan_w, world.plan_h = room.w, room.h
  return world
end

-- **One generator per zone**: the surface zones and the underground catacomb floor.
local kGenerators = {
  forest = function(params) return build_zone('forest', params) end,
  castle = function(params) return build_zone('castle', params) end,
  abbey = function(params) return build_zone('abbey', params) end,
  catacombs = function(params) return build_zone('catacombs', params) end,
  catacombs_floor = build_floor,
  old_library = build_old_library,
}

function M.generate(zone_id, params)
  local fn = kGenerators[zone_id]
  if fn == nil then error('unknown zone: ' .. tostring(zone_id)) end
  return fn(params)
end

-- Joins the rooms of a zone with its internal doors and, in the zones that carry them, its corridors. The rooms
-- are already in `world.rooms`; the corridors are appended after the base rooms of the whole plan.
function M.connect(zone, world, rnd)
  local def = kZones[zone.id]
  local edges = zone.edges
  if def ~= nil and def.corridors then
    local order = {}
    for i = 1, #edges do order[i] = edges[i] end
    for i = #order, 2, -1 do
      local j = rnd(i) + 1
      order[i], order[j] = order[j], order[i]
    end
    local want = 2 + rnd(3)
    local chosen = {}
    for i = 1, math.min(want, #order) do chosen[order[i]] = true end
    for i = 1, #edges do
      local e = edges[i]
      if chosen[e] then add_corridor(world, e, rnd)
      elseif e.horizontal then M.door_h(e.a, e.b, rnd)
      else M.door_v(e.a, e.b, rnd) end
    end
  else
    for i = 1, #edges do
      local e = edges[i]
      if e.horizontal then M.door_h(e.a, e.b, rnd)
      else M.door_v(e.a, e.b, rnd) end
    end
  end
end

-- **The clearing is a via crucis**: its four ways leave from the middle of each side, so its doors stand in the
-- middle of the side, at the end of the arm of the path and on the edge of the room. It runs once every door of the
-- plan is there: the ones of its zone and the ones that cross into the next.
function M.middle_doors(world)
  for i = 1, #world.rooms do
    local room = world.rooms[i]
    if room.design == 'clearing' then
      local c, r = (room.w + 1) // 2, (room.h + 1) // 2
      for j = 1, #room.door_list do
        local d = room.door_list[j]
        if d.side == 'top' or d.side == 'bottom' then
          d.c, d.fc = c, c
        else
          d.r, d.fr = r, r
        end
      end
    end
  end
end

return M
