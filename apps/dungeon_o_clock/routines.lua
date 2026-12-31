-- **The routines of the cast** (31/12/2026): every person of the dungeon has his own day of the eight hours of the
-- office, a task of his trade and a way to make it visible in any room. The routines are not tied to one room: an
-- area a room does not mark falls back to another place of the task or to the room's own floor, so a person who
-- crossed a door still does something when the knight finds him there.

local M = {}

local function prnd(e, n, seed)
  local state = e.rng
  if state == nil then
    state = ((seed or 1) * 2654435761 + e.r * 73856093 + e.c * 19349663) % 4294967296
    if state == 0 then state = 1 end
  end
  state = (state * 1664525 + 1013904223) % 4294967296
  e.rng = state
  return (state // 65536) % n
end

local function area_cell(ctx, e, key)
  local a = ctx.areas ~= nil and ctx.areas[key] or nil
  if a == nil then return nil end
  local wanted = nil
  if a[5] ~= nil then
    wanted = {}
    for part in a[5]:gmatch('%S+') do wanted[#wanted + 1] = part end
  end
  local best, count = nil, 0
  for r = a[1], a[3] do
    for c = a[2], a[4] do
      local idx = ctx.index_of(r, c)
      local name = ctx.floor_at[idx]
      local fits = name ~= nil
      if fits and wanted ~= nil then
        fits = false
        for i = 1, #wanted do
          if name:find(wanted[i], 1, true) then fits = true; break end
        end
      end
      if fits and not ctx.blocked[idx] and
         not ctx.protected_cells[idx] and ctx.portal_at[idx] == nil and
         (ctx.at[idx] == nil or ctx.at[idx] == e) then
        count = count + 1
        if prnd(e, count, ctx.seed) == 0 then best = { r = r, c = c } end
      end
    end
  end
  return best
end

local function seat_cell(ctx, e)
  local seats = ctx.areas ~= nil and ctx.areas.seats or nil
  if seats == nil or #seats == 0 then return nil end
  local best, count = nil, 0
  for i = 1, #seats do
    local s = seats[i]
    local idx = ctx.index_of(s.r, s.c)
    local taken = false
    if ctx.enemies ~= nil then
      for j = 1, #ctx.enemies do
        local o = ctx.enemies[j]
        if o ~= e and o.goal ~= nil and o.goal.r == s.r and o.goal.c == s.c then taken = true; break end
      end
    end
    if not taken and ctx.floor_at[idx] ~= nil and not ctx.blocked[idx] and not ctx.protected_cells[idx] and
       ctx.portal_at[idx] == nil and (ctx.at[idx] == nil or ctx.at[idx] == e) then
      count = count + 1
      if prnd(e, count, ctx.seed) == 0 then best = { r = s.r, c = s.c } end
    end
  end
  return best
end

local function wander_cell(ctx, e)
  local cells = {}
  for r = 1, ctx.rows do
    for c = 1, ctx.cols do
      if ctx.is_floor(r, c) then
        local idx = ctx.index_of(r, c)
        if not ctx.blocked[idx] and not ctx.protected_cells[idx] and
           ctx.portal_at[idx] == nil and ctx.at[idx] == nil then
          cells[#cells + 1] = { r = r, c = c }
        end
      end
    end
  end
  if #cells == 0 then return nil end
  return cells[prnd(e, #cells, ctx.seed) + 1]
end

M.area_cell = area_cell
M.seat_cell = seat_cell
M.wander_cell = wander_cell

-- **The eight hours of the office** (1 Matins .. 8 Compline): each kind has its own row. The actions with an area
-- walk there and work there; `wander` roams, `patrol` walks the route of the room, `stand` keeps the cell and
-- `sleep` is out of sight.
M.schedules = {
  farmer = { 'sleep', 'mend', 'field', 'field', 'field', 'field', 'home', 'sleep' },
  farmwoman = { 'sleep', 'feed', 'field', 'field', 'feed', 'field', 'home', 'sleep' },
  gardener = { 'sleep', 'stand', 'field', 'field', 'field', 'field', 'prune', 'sleep' },
  blacksmith = { 'sleep', 'stand', 'forge', 'stand', 'forge', 'stand', 'tidy', 'sleep' },
  merchant = { 'sleep', 'trade', 'stand', 'trade', 'stand', 'trade', 'count', 'sleep' },
  carpenter = { 'sleep', 'stand', 'craft', 'stand', 'stand', 'craft', 'craft', 'sleep' },
  tavern_keeper = { 'sleep', 'stand', 'cook', 'serve', 'stand', 'serve', 'brew', 'sleep' },
  monk = { 'pray', 'pray', 'work', 'work', 'eat', 'work', 'pray', 'rest' },
  nobleman = { 'sleep', 'stand', 'court', 'stand', 'court', 'stand', 'inspect', 'sleep' },
  town_guard = { 'stand', 'stand', 'stand', 'stand', 'stand', 'stand', 'stand', 'stand' },
  castle_knight = { 'stand', 'stand', 'stand', 'stand', 'stand', 'stand', 'stand', 'stand' },
  horse = { 'home', 'graze', 'graze', 'graze', 'graze', 'graze', 'home', 'home' },
  sheep = { 'home', 'wander', 'wander', 'wander', 'wander', 'wander', 'home', 'home' },
  dog = { 'wander', 'wander', 'wander', 'wander', 'wander', 'wander', 'wander', 'wander' },
  cat = { 'sleep', 'wander', 'wander', 'wander', 'wander', 'wander', 'wander', 'sleep' },
  prisoner = { 'stand', 'stand', 'stand', 'stand', 'stand', 'stand', 'stand', 'stand' },
}

-- **The abbey in each hour**: the church keeps the office, the scriptorium reads and copies, the refectory lays and
-- clears the tables, the kitchen cooks and washes, the dormitory makes the beds, the cloister prays and works the
-- beds, and the library reads, shelves and prays. Two or three acts per hour are shared by the monks of the room.
local church_hours = {
  { 'pray', 'sing' }, { 'pray', 'sing' }, { 'kneel', 'pray' }, { 'pray', 'walk' },
  { 'pray', 'kneel' }, { 'walk', 'pray' }, { 'pray', 'sing' }, { 'pray', 'kneel' },
}
M.monk_hours = {
  abbey_church = church_hours,
  castle_chapel = church_hours,
  chapel = church_hours,
  abbey_scriptorium = {
    { 'read', 'copy' }, { 'shelve', 'read' }, { 'copy', 'read' }, { 'read', 'shelve' },
    { 'copy', 'shelve' }, { 'read', 'copy' }, { 'shelve', 'read' }, { 'copy', 'read' },
  },
  abbey_refectory = {
    { 'clean', 'sweep' }, { 'lay_table', 'sweep' }, { 'lay_table', 'wash' }, { 'serve', 'lay_table' },
    { 'eat', 'serve' }, { 'wash', 'clean' }, { 'eat', 'serve' }, { 'clean', 'sweep' },
  },
  abbey_kitchen = {
    { 'sleep', 'sleep' }, { 'wash', 'chop' }, { 'cook', 'bake' }, { 'cook', 'chop' },
    { 'chop', 'cook' }, { 'wash', 'clean' }, { 'cook', 'bake' }, { 'clean', 'wash' },
  },
  abbey_dorm = {
    { 'sleep', 'sleep' }, { 'rest', 'make_bed' }, { 'make_bed', 'sweep' }, { 'sweep', 'rest' },
    { 'rest', 'make_bed' }, { 'sweep', 'make_bed' }, { 'rest', 'sweep' }, { 'sleep', 'sleep' },
  },
  abbey_garden = {
    { 'pray', 'work' }, { 'pray', 'work' }, { 'work', 'garden' }, { 'garden', 'work' },
    { 'work', 'pray' }, { 'garden', 'work' }, { 'pray', 'work' }, { 'pray', 'walk' },
  },
  library = {
    { 'read', 'shelve', 'pray' }, { 'copy', 'pray', 'shelve' }, { 'read', 'copy', 'shelve' },
    { 'pray', 'read', 'shelve' }, { 'shelve', 'read', 'pray' }, { 'copy', 'shelve', 'pray' },
    { 'read', 'copy', 'pray' }, { 'pray', 'shelve', 'read' },
  },
}

-- **What a task needs**: the places it tries in order, and whether the person walks a circuit of the area
-- (`work`), stays at the place with a sprite pose (`still`), or performs one of the base activities. The fallback
-- areas are what a person who crossed a door uses when the room has no forge, no field or no bed.
M.activities = {
  sleep = { mode = 'sleep' },
  stand = { mode = 'stand' },
  wander = { mode = 'wander' },
  patrol = { mode = 'patrol' },
  field = { mode = 'work', areas = { 'field', 'home' } },
  home = { mode = 'work', areas = { 'home', 'field' } },
  work = { mode = 'work', areas = { 'field', 'home', 'aisle' } },
  garden = { mode = 'work', areas = { 'field', 'home', 'aisle' } },
  mend = { mode = 'work', areas = { 'home', 'field', 'aisle' } },
  feed = { mode = 'work', areas = { 'pen', 'home', 'field' } },
  prune = { mode = 'work', areas = { 'field', 'garden', 'home' } },
  graze = { mode = 'work', areas = { 'field', 'home' } },
  forge = { mode = 'work', areas = { 'hearth', 'table', 'aisle' } },
  tidy = { mode = 'work', areas = { 'wash', 'hearth', 'table', 'home' } },
  trade = { mode = 'work', areas = { 'table', 'aisle', 'home' } },
  count = { mode = 'work', areas = { 'table', 'aisle', 'home' } },
  craft = { mode = 'work', areas = { 'table', 'hearth', 'aisle' } },
  brew = { mode = 'work', areas = { 'hearth', 'table' } },
  serve = { mode = 'work', areas = { 'table', 'aisle' } },
  court = { mode = 'work', areas = { 'aisle', 'table', 'home' } },
  inspect = { mode = 'work', areas = { 'table', 'aisle', 'home' } },
  pray = { mode = 'still', areas = { 'altar', 'aisle', 'field' }, pose = 'pray' },
  sing = { mode = 'still', areas = { 'altar', 'aisle', 'field' }, pose = 'pray' },
  kneel = { mode = 'still', areas = { 'altar', 'aisle', 'field' }, pose = 'pray' },
  read = { mode = 'still', areas = { 'table', 'aisle' }, pose = 'sit', seat = true },
  copy = { mode = 'still', areas = { 'table', 'aisle' }, pose = 'sit', seat = true },
  eat = { mode = 'still', areas = { 'table', 'home' }, pose = 'sit', seat = true },
  rest = { mode = 'still', areas = { 'bed', 'home', 'hearth' }, pose = 'sleep' },
  shelve = { mode = 'work', areas = { 'shelf', 'table' } },
  cook = { mode = 'work', areas = { 'hearth', 'wash', 'table' } },
  bake = { mode = 'work', areas = { 'hearth', 'table' } },
  chop = { mode = 'work', areas = { 'hearth', 'table' } },
  wash = { mode = 'work', areas = { 'wash', 'hearth', 'table' } },
  clean = { mode = 'work', areas = { 'wash', 'aisle', 'table' } },
  sweep = { mode = 'work', areas = { 'aisle', 'table' } },
  walk = { mode = 'work', areas = { 'aisle', 'field', 'table' } },
  lay_table = { mode = 'work', areas = { 'table', 'aisle' } },
  make_bed = { mode = 'work', areas = { 'bed', 'home' } },
}

-- The old name of the table, kept for probes and for the README of the task areas.
M.task_areas = {
  pray = 'altar', sing = 'altar', kneel = 'altar',
  read = 'table', copy = 'table', lay_table = 'table', serve = 'table', eat = 'table',
  shelve = 'shelf', cook = 'hearth', bake = 'hearth', chop = 'hearth',
  wash = 'wash', clean = 'wash', sweep = 'aisle', walk = 'aisle',
  rest = 'bed', make_bed = 'bed', work = 'field', garden = 'field',
}

-- **The act of a person in an hour**: the variant's own row, the monk's room schedule, or `stand` when the hour has
-- nothing. The `roll` is the place of the person among the people of the room (1-based): it is what shares the acts
-- among the monks of one room without two of them taking the same one.
function M.act(variant, hour, theme, e, roll, kind)
  local k = kind
  if k == nil then
    local v = tostring(variant or '')
    k = v:match('^npc_(.+)$') or v
    if k == 'monk_fat' or k == 'monk_old' then k = 'monk' end
  end
  if k == 'monk' and theme ~= nil and M.monk_hours[theme] ~= nil then
    local tasks = M.monk_hours[theme][hour] or M.monk_hours[theme][1]
    if type(tasks) == 'table' then
      local slot = 1
      if e ~= nil then
        local r = tonumber(roll) or 1
        if r < 1 then r = 1 end
        slot = ((r - 1) % #tasks) + 1
      end
      return tasks[slot]
    end
    return tasks
  end
  local hours = M.schedules[k]
  return (hours ~= nil and hours[hour]) or 'stand'
end

-- **The visible pose of a monk at the end of his task**: praying at the altar, sitting at the table or resting on
-- the bed. Only a monk has those frames, and only while he is not walking or wandering.
function M.pose(e)
  if e == nil or e.goal ~= nil or e.wander ~= nil or e.action ~= 'idle' then return nil end
  local v = tostring(e.variant or '')
  if v ~= 'npc_monk' and v ~= 'npc_monk_fat' and v ~= 'npc_monk_old' then return nil end
  local pose = e.task_pose
  if pose == nil then
    local act = e.act
    if act == 'pray' or act == 'sing' or act == 'kneel' then pose = 'pray'
    elseif act == 'eat' or act == 'read' or act == 'copy' then pose = 'sit'
    elseif act == 'rest' then pose = 'sleep' end
  end
  if pose == 'pray' or pose == 'sit' or pose == 'sleep' then return pose end
  return nil
end

-- **The task of the hour on a person**: walk to the first place the room marks, and work there in a circuit; stay
-- there for a pose; or keep the body alive with a walk of the room when the place does not exist. A person who
-- crossed a door keeps walking and doing instead of freezing in a room that is not his own.
function M.task(ctx, e, act)
  e.act, e.goal, e.wander, e.work_area, e.task_pose = act, nil, nil, nil, nil
  if e.sentry then e.act = 'stand' return e.act end
  local def = M.activities[act]
  if def == nil then
    e.wander = 'wander'
    return e.act
  end
  local mode = def.mode or 'work'
  if mode == 'sleep' or mode == 'stand' then return e.act end
  if mode == 'patrol' then
    if e.patrol ~= nil and #e.patrol > 0 then e.wander = 'patrol' else e.wander = 'wander' end
    return e.act
  end
  if mode == 'wander' then
    local v = e.variant
    if v == 'npc_dog' then e.wander = 'companion'
    elseif v == 'npc_cat' then e.wander = 'prowl'
    elseif v == 'npc_sheep' and ctx ~= nil and ctx.areas ~= nil and
           (ctx.areas.field ~= nil or ctx.areas.home ~= nil or ctx.areas.pen ~= nil) then e.wander = 'graze'
    else e.wander = 'wander' end
    return e.act
  end
  local areas = def.areas or { def.area }
  if act == 'home' and e.variant == 'npc_sheep' then areas = { 'pen', 'home', 'field' } end
  local key, cell = nil, nil
  for i = 1, #areas do
    local k = areas[i]
    if def.seat and k == 'table' then cell = seat_cell(ctx, e) end
    if cell == nil then cell = area_cell(ctx, e, k) end
    if cell ~= nil then key = k; break end
  end
  if cell == nil then
    e.wander = 'wander'
    return e.act
  end
  e.goal = cell
  if mode == 'still' then
    e.task_pose = def.pose
  else
    e.work_area = key
  end
  if e.goal ~= nil and e.goal.r == e.r and e.goal.c == e.c then e.goal = nil end
  return e.act
end

return M
