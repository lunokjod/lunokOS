-- **The visions** (30/12/2026, the owner: *«Que son les visions? escens animátiques a les localizacions del joc on
-- el jugador no es present. Suceeixen dialegs, personatges movent-se entre sales. Lluites...»*): while the knight
-- stands still, or when the bell of the hour turns, the page shows **a room of the run where he is not**, and
-- something happens there. The room is a room the game has already built, drawn with the floor, the walls and the
-- props it was built with, and the figures are the people and the beasts that live in it: a talk with the bubbles
-- of their office (`dialogues.txt`), a man who crosses a door to the room of the other side, two beasts that
-- fight, or the change of a duty when the hour turns. The most of the time the scene is one of the run's own
-- stories: the freed man of the gaol arriving in the garden of the castle, or the giver of the mission in hand in
-- his room. A tap closes the scene (`mini.swallow` is false in that frame) and it also closes itself, leaving the
-- room where the knight is as it was.

local sprites = require('sprites')
local kRole = require('roles')
local kScript = require('script')
local kDialogue = require('dialogue')
local kNews = require('news')
local kGaol = require('gaol')
local kMissions = require('missions')
local kRooms = require('room_gen')
local kGrid = require('grid')
local kDifficulty = require('difficulty')

local M = {}

M.still_ms = 60 * 1000   -- the knight still for a minute before a vision may come
M.rest_ms = 40000        -- the least time between two visions
M.duration_ms = 12000    -- how long a vision stays on the glass
M.step_ms = 900          -- a cell crossing of the figures of the scene
M.frame_ms = 300         -- one paint of the scene
M.line_ms = 3600         -- how long a bubble of a talk stays

local kStepX, kStepY = 64, 32
local kBubbleScale, kBubbleLine = 4, 28
local kFeet = 6

local state = {
  control = nil, scene = nil, frame = 0, frame_at = 0, next_frame = 0, last_end = nil, last_hour = nil,
  cell = nil, still_since = nil, mini = nil, seed = 0,
}

local function now_ms()
  return (sys ~= nil and sys.time_ms ~= nil) and sys.time_ms() or 0
end

local function cx_of(r, c) return (c - r) * kStepX end
local function cy_of(r, c) return (c + r - 2) * kStepY end

local function dir_of(from_r, from_c, to_r, to_c)
  if to_c == from_c + 1 then return 'se' end
  if to_c == from_c - 1 then return 'nw' end
  if to_r == from_r + 1 then return 'sw' end
  return 'ne'
end

-- **The words that fit in a width**, broken at the spaces: the bubble of a talk is drawn by hand and `ui.text_width`
-- is what tells how much of the line fits (docs/30, docs/93).
local function wrap_lines(text, width, scale)
  local out, line = {}, ''
  for word in tostring(text):gmatch('%S+') do
    local try = (line == '') and word or (line .. ' ' .. word)
    local size = (ui ~= nil and ui.text_width ~= nil) and ui.text_width(try, scale) or (#try * 6 * scale)
    if line ~= '' and size > width then
      out[#out + 1] = line
      line = word
    else
      line = try
    end
  end
  if line ~= '' then out[#out + 1] = line end
  return out
end

local function kind_of(variant)
  return (tostring(variant or ''):gsub('^npc_', ''))
end

local function title_of(kind)
  local title = (kDialogue ~= nil and kDialogue.title ~= nil) and kDialogue.title(kind) or nil
  if title ~= nil and title ~= '' then return title end
  return (tostring(kind or 'stranger'):gsub('_', ' '))
end

-- **Who says the bubble**: the name the run gave the person, or the office it holds.
local function speaker_of(e)
  if e == nil then return nil end
  if e.name ~= nil and e.name ~= '' then return e.name end
  return title_of(kind_of(e.variant))
end

-- **A sentence of an office**, of its hour: the text of an entry of `dialogues.txt` chosen by the number of the
-- person, or the way it says who it is when the file has no line of that hour (docs/30).
local function say_of(kind, ctx, pick)
  local dctx = { hour = (ctx ~= nil and ctx.hour) or nil }
  local node = (kDialogue ~= nil and kDialogue.root ~= nil) and kDialogue.root(kind, dctx, pick) or nil
  local text = (node ~= nil) and node.text or nil
  if text == nil or text == '' then
    text = (kDialogue ~= nil and kDialogue.say ~= nil) and kDialogue.say(kind, pick) or nil
  end
  if text == nil or text == '' then
    text = (kDialogue ~= nil and kDialogue.hello ~= nil) and kDialogue.hello(pick) or nil
  end
  return text or 'Good day to you.'
end

local function news_of(kind, ctx, pick)
  if kNews == nil or kNews.node == nil then return nil end
  local node = kNews.node(kind, ctx, pick)
  if node == nil or node.text == nil or node.text == '' then return nil end
  return node.text
end

-- ---- the rooms of the run ----

-- **Only the rooms the run has found** (30/12/2026, the owner: *«si, han de ser sales que ja s'han generat amb el
-- joc»*): a place is a record of `levels` and, when it is a room of the level the knight walks, the doors the world
-- gives it. The room the knight stands in is never the place of a vision.
local function places_of(ctx)
  local out, by_key = {}, {}
  if ctx == nil or ctx.levels == nil then return out, by_key end
  local keys = {}
  for key in pairs(ctx.levels) do keys[#keys + 1] = key end
  table.sort(keys)
  for i = 1, #keys do
    local rec = ctx.levels[keys[i]]
    local here = rec ~= nil and rec.seed == ctx.game_seed and rec.room == ctx.room_id
    if rec ~= nil and not here and rec.theme ~= nil and rec.w ~= nil and rec.h ~= nil then
      local own = ctx.game_seed ~= nil and rec.seed == ctx.game_seed
      local pr = (own and ctx.world ~= nil and ctx.world.rooms ~= nil) and ctx.world.rooms[rec.room] or nil
      local place = { id = rec.room, role = rec.theme, seed = rec.room_seed, own_level = own,
                      doors = pr and pr.door_list or nil, flags = pr and pr.doors or nil,
                      world = own and ctx.world or nil }
      local one = { rec = rec, place = place, key = keys[i], own_level = own }
      out[#out + 1] = one
      by_key[keys[i]] = one
    end
  end
  return out, by_key
end

local function alive_of(rec)
  local out = {}
  local enemies = (rec ~= nil and rec.enemies) or {}
  for i = 1, #enemies do
    local e = enemies[i]
    if e ~= nil and e.alive and e.variant ~= nil then out[#out + 1] = e end
  end
  return out
end

-- **The people of a room and the beasts of a room**: the ones the record of the place holds alive, animals out.
local function people_of(rec)
  local out = {}
  local list = alive_of(rec)
  for i = 1, #list do
    local e = list[i]
    if kScript.is_npc(e.variant) and not kScript.is_monster_npc(e.variant) and
       not kScript.is_animal(e.variant) then
      out[#out + 1] = e
    end
  end
  if #out == 0 then return nil end
  return out
end

local function monsters_of(rec)
  local out = {}
  local list = alive_of(rec)
  for i = 1, #list do
    if kScript.is_monster_npc(list[i].variant) then out[#out + 1] = list[i] end
  end
  if #out == 0 then return nil end
  return out
end

-- **A room of the run, built again for the vision** (30/12/2026): the record of the room and the doors of the
-- world give the room the game has —its floor, its walls, its doors and its own decoration (`room_gen.decorate`)—
-- in tables of its own, because the room the knight stands in cannot be touched and the drawing of every room of
-- the run does not fit in the memory of the board (a copy was 7 KB a room, and the arena is of two megabytes).
local function next_seed(value)
  return (value * 1664525 + 1013904223) % 4294967296
end

local function make_room(rec, place)
  local theme = (kRole[rec.theme] ~= nil) and rec.theme or 'forest'
  local role = kRole[theme]
  local flags = place.flags or {}
  local ox, oy = flags.left and 1 or 0, flags.top and 1 or 0
  local rw, rh = rec.w, rec.h
  local cols = rw + ox + (flags.right and 1 or 0)
  local rows = rh + oy + (flags.bottom and 1 or 0)
  local count = cols * rows
  local room = { cols = cols, rows = rows, w = rw, h = rh, ox = ox, oy = oy, role = theme, floors = {},
                 rugs = {}, walls_ne = {}, walls_nw = {}, walls_se = {}, walls_sw = {}, wallprop = {},
                 objs = {}, surfs = {}, walk = {}, doors = {} }
  local floor_at, cell_open = room.floors, room.objs
  local blocked, room_at, protected_cells = {}, {}, {}
  local cell_surf, cell_rug = room.surfs, room.rugs
  local cell_wall_ne, cell_wall_nw = room.walls_ne, room.walls_nw
  local cell_wall_se, cell_wall_sw, cell_wallprop = room.walls_se, room.walls_sw, room.wallprop
  local portals, portal_at, floor_cells = {}, {}, {}
  local function index_of(r, c) return (r - 1) * cols + c end
  room.index_of = index_of
  for i = 1, count do blocked[i] = true end
  local function set_floor(r, c)
    local idx = index_of(r, c)
    if floor_at[idx] == nil then
      blocked[idx], room_at[idx] = false, 1
      local name = role.floor
      if role.floors ~= nil then name = role.floors[((idx * 2654435761) % #role.floors) + 1] end
      floor_at[idx] = name
      floor_cells[#floor_cells + 1] = idx
    end
    return idx
  end
  for r = 1, rh do
    for c = 1, rw do set_floor(oy + r, ox + c) end
  end
  if not role.open then
    for r = 1, rh do
      for c = 1, rw do
        local mr, mc = oy + r, ox + c
        local idx = index_of(mr, mc)
        local w_ne, w_nw = nil, nil
        if r == 1 then w_ne = kRole.wall(theme, 'ne', mr, mc) end
        if c == 1 then w_nw = kRole.wall(theme, 'nw', mr, mc) end
        if r == 1 and c == 1 then w_ne, w_nw = 'wall_corner', nil end
        cell_wall_ne[idx], cell_wall_nw[idx] = w_ne, w_nw
      end
    end
  end
  local door_list = place.doors or {}
  for i = 1, #door_list do
    local d = door_list[i]
    local target = place.world ~= nil and place.world.rooms[d.to_room] or nil
    local target_role = (target ~= nil) and target.role or ''
    local pr_r, pr_c, fr, fc, wr, wc
    if d.side == 'top' then
      pr_r, pr_c, fr, fc, wr, wc = oy, ox + d.c, oy + 1, ox + d.c, oy + 1, ox + d.c
    elseif d.side == 'left' then
      pr_r, pr_c, fr, fc, wr, wc = oy + d.r, ox, oy + d.r, ox + 1, oy + d.r, ox + 1
    else
      pr_r, pr_c, fr, fc, wr, wc = oy + d.r, ox + d.c, oy + d.fr, ox + d.fc, oy + d.r, ox + d.c
    end
    local idx = set_floor(pr_r, pr_c)
    local fidx, widx = index_of(fr, fc), index_of(wr, wc)
    protected_cells[idx], protected_cells[fidx], protected_cells[widx] = true, true, true
    local edge = d.edge
    local name
    if role.open then
      local open_side = (target_role == 'castle' or target_role == 'forest' or target_role == 'garden' or
                         target_role == 'forest_deep')
      name = (open_side and 'wood_gate_' or 'arch_') .. edge
    else
      name = (d.variant == 'arch') and ('arch_' .. edge) or ('door_open_' .. edge)
    end
    if edge == 'ne' then
      cell_wall_ne[widx] = name
      if d.side == 'bottom' then cell_wall_nw[widx] = nil end
    else
      cell_wall_nw[widx] = name
      if d.side == 'right' then cell_wall_ne[widx] = nil end
    end
    local p = { kind = 'door', idx = idx, r = pr_r, c = pr_c, foot_idx = fidx, foot_r = fr, foot_c = fc,
                to_room = d.to_room, side = d.side }
    portals[#portals + 1], portal_at[p.idx] = p, p
    room.doors[#room.doors + 1] = { r = fr, c = fc, to_room = d.to_room }
  end
  local rng = next_seed(rec.room_seed or 1)
  local function rnd(n)
    rng = next_seed(rng)
    return (rng // 65536) % n
  end
  local function pick(list) return list[rnd(#list) + 1] end
  local conn = {}
  local function path_exists()
    conn.floor_at, conn.blocked, conn.portal_at = floor_at, blocked, portal_at
    conn.portals, conn.floor_cells, conn.protected_cells = portals, floor_cells, protected_cells
    conn.cols, conn.rows, conn.open = cols, rows, role.open == true
    return kGrid.connected(conn)
  end
  local one = { id = 1, plan_id = rec.room, role = theme, x = ox + 1, y = oy + 1, w = rw, h = rh,
                seed = rec.room_seed }
  one.cx = one.x + (one.w - 1) // 2
  one.cy = one.y + (one.h - 1) // 2
  -- **The decoration is the one the game gives that room**: the copy of the record is what keeps `decorate` from
  -- writing the shape of the vision over the record of the run.
  local copy = { seed = rec.seed, room = rec.room, theme = rec.theme, w = rec.w, h = rec.h,
                 room_seed = rec.room_seed, shape = rec.shape }
  pcall(kRooms.decorate, { room = one, rec = copy, role = role, portals = portals, floor_at = floor_at,
    blocked = blocked, protected_cells = protected_cells, room_at = room_at, portal_at = portal_at,
    floor_cells = floor_cells, cell_obj = cell_open, cell_surf = cell_surf, cell_rug = cell_rug,
    cell_wall_ne = cell_wall_ne, cell_wall_nw = cell_wall_nw, cell_wall_se = cell_wall_se,
    cell_wall_sw = cell_wall_sw, cell_wallprop = cell_wallprop, rows = rows, cols = cols, index_of = index_of,
    path_exists = path_exists, surface_lift = 44, altar_lift = 46, rnd = rnd, pick = pick, areas = {},
    difficulty = kDifficulty.current() })
  for i = 1, count do
    if floor_at[i] ~= nil and not blocked[i] and cell_open[i] == nil then room.walk[#room.walk + 1] = i end
  end
  return room
end

local function walk_cells(room)
  local out = {}
  for i = 1, #room.walk do
    local idx = room.walk[i]
    out[#out + 1] = { r = (idx - 1) // room.cols + 1, c = (idx - 1) % room.cols + 1, idx = idx }
  end
  return out
end

local function near_middle(room, cells)
  local mr, mc = room.oy + (room.h + 1) // 2, room.ox + (room.w + 1) // 2
  local best, far = nil, nil
  for i = 1, #cells do
    local d = math.abs(cells[i].r - mr) + math.abs(cells[i].c - mc)
    if far == nil or d < far then best, far = cells[i], d end
  end
  return best
end

-- **A cell next to another one**, for a talk, a fight or a walk inside the room.
local function beside(room, cells, from)
  if from == nil then return nil end
  local best = nil
  for i = 1, #cells do
    local d = math.abs(cells[i].r - from.r) + math.abs(cells[i].c - from.c)
    if d == 1 and (best == nil or cells[i].idx < best.idx) then best = cells[i] end
  end
  return best
end

local function line_at(r, c, dir)
  return { r = r, c = c, dir = dir or 'se' }
end

-- **The walk of a figure across a room**: the cells of the drawing that are free, joined by a breadth-first walk,
-- because the room has holes and props and a straight line of cells would cross them.
local function path_between(room, from_idx, to_idx)
  if from_idx == nil or to_idx == nil then return nil end
  local cols = room.cols
  local open = {}
  for i = 1, #room.walk do open[room.walk[i]] = true end
  if not open[from_idx] or not open[to_idx] then return nil end
  local parent, seen, q = {}, { [from_idx] = true }, { from_idx }
  local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
  local head = 1
  while head <= #q do
    local at = q[head]
    head = head + 1
    if at == to_idx then break end
    local r, c = (at - 1) // cols + 1, (at - 1) % cols + 1
    for i = 1, 4 do
      local nr, nc = r + dirs[i][1], c + dirs[i][2]
      if nr >= 1 and nr <= room.rows and nc >= 1 and nc <= cols then
        local n = room.index_of(nr, nc)
        if open[n] and not seen[n] then
          seen[n] = true
          parent[n] = at
          q[#q + 1] = n
        end
      end
    end
  end
  if not seen[to_idx] then return nil end
  local back = {}
  local at = to_idx
  while at ~= nil do
    back[#back + 1] = at
    if at == from_idx then break end
    at = parent[at]
  end
  local out = {}
  for i = #back, 1, -1 do
    local idx = back[i]
    out[#out + 1] = line_at((idx - 1) // cols + 1, (idx - 1) % cols + 1)
  end
  for i = 1, #out - 1 do out[i].dir = dir_of(out[i].r, out[i].c, out[i + 1].r, out[i + 1].c) end
  if #out > 1 then out[#out].dir = out[#out - 1].dir end
  return out
end

local function actor_of(variant, r, c, dir, name)
  return { variant = variant, base = kScript.sprite_base(variant), name = name, r = r, c = c,
           dir = dir or 'se', action = 'idle', frame = 0, path = { line_at(r, c, dir) }, at = 1, t = 0,
           wx = cx_of(r, c), wy = cy_of(r, c), moving = false }
end

-- ---- the scenes ----

local function plan_talk(ev, ctx, seed, room)
  local people = people_of(ev.rec)
  if people == nil then return nil end
  local cells = walk_cells(room)
  local mid = near_middle(room, cells)
  if mid == nil then return nil end
  local other = beside(room, cells, mid) or mid
  local function pick(n)
    return people[(math.abs(n) % #people) + 1]
  end
  local e1, e2 = pick(seed), nil
  for i = 1, #people do
    local one = pick(seed + i)
    if one ~= e1 then e2 = one break end
  end
  e2 = e2 or e1
  local lines = {}
  if ev.event == 'gaol' then
    e1 = { variant = 'npc_prisoner', name = ev.who.name }
    local story = kGaol.story({ name = ev.who.name })
    if story ~= nil then
      local second = story.options ~= nil and story.options[1] ~= nil and story.options[1].next or nil
      local third = second ~= nil and second.options ~= nil and second.options[1] ~= nil and
                    second.options[1].next or nil
      if story.text ~= nil then lines[#lines + 1] = { who = 1, text = story.text } end
      if second ~= nil and second.text ~= nil then lines[#lines + 1] = { who = 1, text = second.text } end
      if third ~= nil and third.text ~= nil then lines[#lines + 1] = { who = 1, text = third.text } end
    end
  elseif ev.event == 'mission' then
    local m = ev.mission
    local giver = nil
    for i = 1, #people do
      if kind_of(people[i].variant) == (m.giver_kind or '') then giver = people[i] end
    end
    e1 = giver or e1
    lines[#lines + 1] = { who = 1, text = say_of(kind_of(e1.variant), ctx, seed) }
    lines[#lines + 1] = { who = 2, text = say_of(kind_of(e2.variant), ctx, seed + 1) }
    local steps = (kMissions ~= nil and kMissions.steps ~= nil) and kMissions.steps(m) or {}
    local now = nil
    for s = 1, #steps do
      if not steps[s].done and now == nil then now = steps[s].text end
    end
    if now ~= nil then lines[#lines + 1] = { who = 1, text = now } end
  else
    lines[#lines + 1] = { who = 1, text = say_of(kind_of(e1.variant), ctx, seed) }
    lines[#lines + 1] = { who = 2, text = say_of(kind_of(e2.variant), ctx, seed + 1) }
    local news = news_of(kind_of(e1.variant), ctx, seed + 2)
    if news ~= nil then lines[#lines + 1] = { who = 1, text = news } end
  end
  local actors = {
    actor_of(e1.variant, mid.r, mid.c, dir_of(mid.r, mid.c, other.r, other.c), speaker_of(e1)),
    actor_of(e2.variant, other.r, other.c, dir_of(other.r, other.c, mid.r, mid.c), speaker_of(e2)),
  }
  for i = 1, #lines do
    local who = (lines[i].who == 1) and actors[1] or actors[2]
    lines[i].title = who.name
    lines[i].at = (i - 1) * M.line_ms
  end
  return { kind = 'talk', actors = actors, lines = lines }
end

local function plan_fight(ev, ctx, seed, room)
  local pool = monsters_of(ev.rec)
  if pool == nil then return nil end
  local cells = walk_cells(room)
  local mid = near_middle(room, cells)
  if mid == nil then return nil end
  local other = beside(room, cells, mid) or mid
  local m1 = pool[(math.abs(seed) % #pool) + 1]
  local m2 = pool[((math.abs(seed) + 1) % #pool) + 1]
  local actors = {
    actor_of(m1.variant, mid.r, mid.c, dir_of(mid.r, mid.c, other.r, other.c), speaker_of(m1)),
    actor_of(m2.variant, other.r, other.c, dir_of(other.r, other.c, mid.r, mid.c), speaker_of(m2)),
  }
  return { kind = 'fight', actors = actors, lines = {} }
end

local function plan_cross(ev, ctx, seed, room)
  local to = ev.to
  if to == nil then return nil end
  local door, door2 = nil, nil
  for i = 1, #room.doors do
    if room.doors[i].to_room == to.rec.room then door = room.doors[i] break end
  end
  if door == nil then return nil end
  local there = make_room(to.rec, to.place)
  for i = 1, #there.doors do
    if there.doors[i].to_room == ev.rec.room then door2 = there.doors[i] break end
  end
  if door2 == nil then return nil end
  local people = people_of(ev.rec)
  if people == nil then return nil end
  local e = people[(math.abs(seed) % #people) + 1]
  local mid = near_middle(room, walk_cells(room))
  local mid2 = near_middle(there, walk_cells(there))
  if mid == nil or mid2 == nil then return nil end
  local path = path_between(room, mid.idx, room.index_of(door.r, door.c))
  local path2 = path_between(there, there.index_of(door2.r, door2.c), mid2.idx)
  if path == nil or path2 == nil then return nil end
  local actor = actor_of(e.variant, mid.r, mid.c, path[1].dir, speaker_of(e))
  actor.path, actor.at, actor.t = path, 1, 0
  return { kind = 'cross', actors = { actor }, lines = {},
           crossing = { room = there, place = to.place, path = path2 } }
end

local function plan_arrival(ev, ctx, seed, room)
  local one = ev.who
  if one == nil then return nil end
  local cells = walk_cells(room)
  local mid = near_middle(room, cells)
  if mid == nil then return nil end
  local prev = (one.route ~= nil and #one.route >= 2) and one.route[#one.route - 1] or nil
  local door = nil
  for i = 1, #room.doors do
    if prev ~= nil and room.doors[i].to_room == prev then door = room.doors[i] break end
  end
  if door == nil and #room.doors > 0 then door = room.doors[1] end
  local path = nil
  if door ~= nil then
    path = path_between(room, room.index_of(door.r, door.c), mid.idx)
  end
  if path == nil then path = { line_at(mid.r, mid.c) } end
  local name = tostring(one.name or 'A freed man')
  if one.surname ~= nil and one.surname ~= '' then name = name .. ' ' .. tostring(one.surname) end
  local actor = actor_of('npc_prisoner', path[1].r, path[1].c, path[1].dir, name)
  actor.path, actor.at, actor.t = path, 1, 0
  return { kind = 'arrival', arrival = one, event = 'gaol_arrive', room = room, actors = { actor },
           lines = { { who = 1, at = 0, title = name, text = 'I came out by the door and walked here.' } } }
end

local function build_plan(ev, ctx, seed)
  local room = make_room(ev.rec, ev.place)
  local plan = nil
  if ev.kind == 'talk' then plan = plan_talk(ev, ctx, seed, room)
  elseif ev.kind == 'fight' then plan = plan_fight(ev, ctx, seed, room)
  elseif ev.kind == 'cross' then plan = plan_cross(ev, ctx, seed, room)
  elseif ev.kind == 'arrival' then plan = plan_arrival(ev, ctx, seed, room) end
  if plan == nil then return nil end
  plan.place, plan.room = ev.place, room
  return plan
end

-- **The changing of the routine** (30/12/2026, the owner: *«Al canviar d'hora canónica, pots veure en una visió
-- algun dels canvis de rutina dels NPC»*): a vision opened by the bell is a person of a room the knight is not in
-- who takes the task of the hour and leaves the one of before —out to the fields, home, to pray, to sleep— and the
-- words of the bubble say where he goes.
local kRoutineWord = {
  sleep = 'goes to sleep', rest = 'goes to rest', field = 'goes out to the fields', home = 'goes home',
  work = 'goes to work', garden = 'goes to the garden', eat = 'goes to eat', read = 'goes to read',
  copy = 'goes to copy', shelve = 'goes to the shelves', pray = 'goes to pray', sing = 'goes to sing',
  kneel = 'kneels to pray', walk = 'walks the aisle', sweep = 'goes to sweep', clean = 'goes to clean',
  wash = 'goes to wash', lay_table = 'goes to lay the table', serve = 'goes to serve', chop = 'goes to chop',
  cook = 'goes to cook', bake = 'goes to bake', make_bed = 'goes to make the bed',
  mend = 'goes to mend the fence', feed = 'goes to feed the animals', prune = 'goes to prune the beds',
  graze = 'goes to graze', forge = 'goes to the forge', tidy = 'tidies the forge',
  trade = 'goes to trade', count = 'counts the takings', craft = 'goes to the workbench',
  brew = 'goes to brew', court = 'walks the court', inspect = 'inspects the hall',
  wander = 'walks about the room', stand = 'takes his place',
}

local function plan_routine(ctx, seed, from_hour, hour)
  local places = places_of(ctx)
  local choices = {}
  for i = 1, #places do
    local one = places[i]
    local people = people_of(one.rec)
    if people ~= nil then
      for k = 1, #people do
        local e = people[k]
        local a = kScript.act(e.variant, from_hour, one.rec.theme, nil, 0)
        local b = kScript.act(e.variant, hour, one.rec.theme, nil, 0)
        if a ~= b then choices[#choices + 1] = { one = one, e = e, from = a, to = b } end
      end
    end
  end
  if #choices == 0 then return nil end
  local pick = choices[(math.abs(seed) % #choices) + 1]
  local room = make_room(pick.one.rec, pick.one.place)
  local cells = walk_cells(room)
  local mid = near_middle(room, cells)
  if mid == nil then return nil end
  local door = nil
  if #room.doors > 0 then door = room.doors[(math.abs(seed) % #room.doors) + 1] end
  local enters = (pick.from == 'sleep' or pick.from == 'rest')
  local leaves = (pick.to == 'sleep' or pick.to == 'rest' or pick.to == 'field' or pick.to == 'home' or
                  pick.to == 'graze' or pick.to == 'feed' or pick.to == 'prune' or pick.to == 'mend')
  local path = nil
  if enters and door ~= nil then
    path = path_between(room, room.index_of(door.r, door.c), mid.idx)
  elseif leaves and door ~= nil then
    path = path_between(room, mid.idx, room.index_of(door.r, door.c))
  end
  if path == nil then
    local other = beside(room, cells, mid) or mid
    path = path_between(room, mid.idx, other.idx) or { line_at(mid.r, mid.c) }
  end
  local actor = actor_of(pick.e.variant, path[1].r, path[1].c, path[1].dir, speaker_of(pick.e))
  actor.path, actor.at, actor.t = path, 1, 0
  local word = kRoutineWord[pick.to] or 'goes about the room'
  local who = pick.e.name
  if who == nil or who == '' then who = 'The ' .. tostring(title_of(kind_of(pick.e.variant))):lower() end
  return { kind = 'routine', place = pick.one.place, room = room, actors = { actor },
           lines = { { who = 1, at = 0, text = who .. ' ' .. word .. '.' } } }
end

-- **The event of the vision**: the stories of the run first — the freed man of the gaol, the mission in hand — and
-- then what the rooms hold: a talk of its people, a fight of its beasts, a man who goes out by a door to a room of
-- the run that is on the other side.
local function garden_place(ctx)
  if ctx == nil or ctx.world == nil or ctx.world.rooms == nil then return nil, nil end
  local castle, other = nil, nil
  for _, room in pairs(ctx.world.rooms) do
    if room.role == 'castle_garden' then castle = room
    elseif room.role == 'garden' and other == nil then other = room end
  end
  local garden = castle or other
  if garden == nil or garden.id == ctx.room_id then return nil, nil end
  local rec = (ctx.levels ~= nil and ctx.levels[tostring(ctx.game_seed) .. ':' .. tostring(garden.id)]) or nil
  if rec == nil then
    rec = { seed = ctx.game_seed, room = garden.id, theme = garden.role, w = garden.w, h = garden.h,
            room_seed = garden.seed, enemies = {} }
  end
  local place = { id = garden.id, role = garden.role, seed = garden.seed, own_level = true,
                  doors = garden.door_list, flags = garden.doors, world = ctx.world }
  return place, rec
end

local function make_plan(ctx, seed, want, from_hour, to_hour)
  if ctx == nil then return nil end
  if want == 'routine' and from_hour ~= nil and to_hour ~= nil then
    local routine = plan_routine(ctx, seed, from_hour, to_hour)
    if routine ~= nil then return routine end
  end
  local arriving = (kGaol ~= nil and kGaol.arrival_pending ~= nil) and kGaol.arrival_pending() or nil
  if arriving ~= nil then
    local place, rec = garden_place(ctx)
    if place ~= nil then
      local plan = build_plan({ kind = 'arrival', event = 'gaol_arrive', place = place, rec = rec,
                                who = arriving }, ctx, seed)
      if plan ~= nil then return plan end
    end
  end
  local places, by_key = places_of(ctx)
  if #places == 0 then return nil end
  local story, generic = {}, {}
  local freed = (kGaol ~= nil and kGaol.freed ~= nil) and kGaol.freed() or nil
  if freed ~= nil and #freed > 0 then
    local who = nil
    for i = #freed, 1, -1 do
      if freed[i].route == nil or freed[i].arrived == true then who = freed[i] break end
    end
    if who ~= nil then
      for i = 1, #places do
        local role = places[i].place.role
        if role == 'castle_garden' or role == 'garden' or role == 'abbey_garden' then
          story[#story + 1] = { kind = 'talk', event = 'gaol', place = places[i].place,
                                rec = places[i].rec, who = who }
          break
        end
      end
    end
  end
  local mission = (kMissions ~= nil and kMissions.current ~= nil) and kMissions.current() or nil
  if mission ~= nil and mission.giver_room ~= nil then
    for i = 1, #places do
      if places[i].own_level and places[i].rec.room == mission.giver_room then
        story[#story + 1] = { kind = 'talk', event = 'mission', place = places[i].place,
                              rec = places[i].rec, mission = mission }
        break
      end
    end
  end
  for i = 1, #places do
    local one = places[i]
    -- **A talk and a crossing need a person of the room**: a room of beasts alone only gives a fight.
    if people_of(one.rec) ~= nil then
      generic[#generic + 1] = { kind = 'talk', event = 'talk', place = one.place, rec = one.rec }
      if one.own_level and ctx.game_seed ~= nil then
        for d = 1, #(one.place.doors or {}) do
          local to = one.place.doors[d].to_room
          local there = (to ~= nil and to ~= ctx.room_id) and
                        by_key[tostring(ctx.game_seed) .. ':' .. tostring(to)] or nil
          if there ~= nil then
            generic[#generic + 1] = { kind = 'cross', event = 'cross', place = one.place, rec = one.rec,
                                      to = there }
            break
          end
        end
      end
    end
    if monsters_of(one.rec) ~= nil then
      generic[#generic + 1] = { kind = 'fight', event = 'fight', place = one.place, rec = one.rec }
    end
  end
  if #story > 0 and (math.abs(seed) % 3) ~= 0 then
    local ev = story[(math.abs(seed) % #story) + 1]
    local plan = build_plan(ev, ctx, seed)
    if plan ~= nil then return plan end
  end
  if #generic == 0 then return nil end
  local ev = generic[(math.abs(seed) % #generic) + 1]
  return build_plan(ev, ctx, seed)
end

-- ---- the scene on the glass ----

local function place_actors(scene)
  for i = 1, #scene.actors do
    local a = scene.actors[i]
    local from = a.path[a.at]
    local to = a.path[a.at + 1] or from
    local fx, fy = cx_of(from.r, from.c), cy_of(from.r, from.c)
    local tx, ty = cx_of(to.r, to.c), cy_of(to.r, to.c)
    if a.path[a.at + 1] ~= nil then a.dir = dir_of(from.r, from.c, to.r, to.c) end
    a.wx, a.wy = fx + (tx - fx) * a.t, fy + (ty - fy) * a.t
    a.r, a.c = from.r, from.c
    a.moving = (a.path[a.at + 1] ~= nil)
  end
end

local function follow_camera(scene, w, h)
  local a = scene.actors[1]
  if a == nil then return 0, 0 end
  local room = scene.room
  local left, right = (1 - room.rows) * kStepX - 96, (room.cols - 1) * kStepX + 96
  local top, bottom = -180, (room.cols + room.rows - 2) * kStepY + 180
  local x = math.floor(a.wx - w // 2)
  local y = math.floor(a.wy - h // 2 + 90)
  if right - left <= w then x = left + ((right - left) - w) // 2
  else
    if x < left then x = left end
    if x > right - w then x = right - w end
  end
  if bottom - top <= h then y = top + ((bottom - top) - h) // 2
  else
    if y < top then y = top end
    if y > bottom - h then y = bottom - h end
  end
  scene.cam_x, scene.cam_y = x, y
  return x, y
end

local function sprite_of(a)
  local f = 0
  if a.action == 'walk' then f = state.frame % 2
  elseif a.action == 'attack' then f = 2
  end
  return a.base .. '_' .. a.action .. '_' .. a.dir .. '_' .. tostring(f)
end

local function paint_bubble(canvas, w, h, text)
  if text == nil or text == '' then return end
  local bw = w - 48
  local lines = wrap_lines(text, bw - 24, kBubbleScale)
  if #lines == 0 then return end
  local bh = #lines * kBubbleLine + 18
  local bx, by = 24, h - bh - 14
  canvas:rect(bx, by, bw, bh, 15)
  canvas:frame(bx, by, bw, bh, 0)
  for i = 1, #lines do
    canvas:text(bx + 12, by + 9 + (i - 1) * kBubbleLine, lines[i], kBubbleScale, 0)
  end
end

local function bubble_at(scene, elapsed)
  local who = nil
  for i = 1, #(scene.lines or {}) do
    local line = scene.lines[i]
    if line.at <= elapsed then who = line end
  end
  return who
end

-- **The room as the game paints it**: the floor and the rug first, and then the walls, the props and the figures
-- ordered by their depth, each one with the depth the game gives it (`static_items` and `combat.draw`).
local function paint(canvas)
  local scene = state.scene
  if scene == nil then return end
  local room = scene.room
  local w, h = scene.w, scene.h
  local cam_x, cam_y = follow_camera(scene, w, h)
  canvas:clear(15)
  local function each_cell(fn)
    for sum = 2, room.cols + room.rows do
      local cmin = math.max(1, sum - room.rows)
      local cmax = math.min(room.cols, sum - 1)
      for c = cmax, cmin, -1 do
        local r = sum - c
        local i = room.index_of(r, c)
        if room.floors[i] ~= nil then fn(i, r, c) end
      end
    end
  end
  each_cell(function(i, r, c)
    local wx, wy = cx_of(r, c) - cam_x, cy_of(r, c) - cam_y
    sprites.tile(canvas, wx, wy, room.floors[i], w, h)
    if room.rugs[i] ~= nil then sprites.tile(canvas, wx, wy, room.rugs[i], w, h) end
  end)
  local list = {}
  local half = kStepY // 2
  local function add(rank, name, r, c, dy, sx, sy)
    if name == nil then return nil end
    if dy == nil then
      local g = sprites.box(name)
      dy = (g ~= nil) and (g[2] - g[4]) or 0
    end
    list[#list + 1] = { wy = cy_of(r, c), wx = cx_of(r, c), dy = dy, rank = rank, name = name,
                        sx = sx or 0, sy = sy or 0 }
    return dy
  end
  each_cell(function(i, r, c)
    add(10, room.walls_ne[i], r, c, -half)
    add(20, room.walls_nw[i], r, c, -half)
    add(30, room.wallprop[i], r, c, -half)
    local obj_dy = add(40, room.objs[i], r, c, nil)
    local surface = room.surfs[i]
    if surface ~= nil then
      for j = 1, #surface do
        local item = surface[j]
        add(50 + j, item.name, r, c, (obj_dy or 0) + 1, item.ox, item.oy - item.lift)
      end
    end
    add(110, room.walls_se[i], r, c, half)
    add(111, room.walls_sw[i], r, c, half)
  end)
  for i = 1, #scene.actors do
    local a = scene.actors[i]
    list[#list + 1] = { wy = a.wy, wx = a.wx, dy = kFeet, rank = 100, name = sprite_of(a), sx = 0, sy = 0 }
  end
  table.sort(list, function(p, q)
    local ap, aq = p.wy + p.dy, q.wy + q.dy
    if ap ~= aq then return ap < aq end
    if p.wx ~= q.wx then return p.wx > q.wx end
    return p.rank < q.rank
  end)
  for i = 1, #list do
    local it = list[i]
    sprites.tile(canvas, it.wx - cam_x + it.sx, it.wy - cam_y + it.sy, it.name, w, h)
  end
  if scene.title ~= nil and scene.title ~= '' then
    canvas:text(16, 12, scene.title, 3, 0)
  end
  local elapsed = now_ms() - scene.starts
  local line = bubble_at(scene, elapsed)
  if line ~= nil then
    local said = tostring(line.text or '')
    if line.title ~= nil then said = tostring(line.title) .. ': ' .. said end
    paint_bubble(canvas, w, h, said)
  end
  local left = scene.ends - now_ms()
  local total = math.max(1, scene.ends - scene.starts)
  local done = math.max(0, math.min(total, total - left))
  local bar = (w - 48) * done // total
  if bar > 0 then canvas:rect(24, h - 20, bar, 5, 0) end
  canvas:rect(0, 0, w, 2, 0)
  canvas:rect(0, h - 2, w, 2, 0)
  canvas:rect(0, 0, 2, h, 0)
  canvas:rect(w - 2, 0, 2, h, 0)
end

local function close(mini)
  local ctrl = state.control
  state.control, state.scene = nil, nil
  if ctrl ~= nil then ctrl:release() end
  local m = mini or state.mini
  if m ~= nil then m.swallow = false end
  if m ~= nil and m.item_changed ~= nil then m.item_changed(nil) end
end

-- **A vision comes in**: the page of the room is covered by the scene of the place, the figures walk it and the
-- vision closes itself when its time is out, leaving the room where the knight is exactly as it was.
function M.play(mini, ctx, kind, from_hour)
  if state.control ~= nil then return false end
  local caps = ui.caps()
  local w = (caps ~= nil and caps.width) or 540
  local h = (caps ~= nil and caps.height) or 892
  -- **The scene is a panel and not the whole glass**: a `du` of seven eighths of the page goes up as a `gc16`
  -- (docs/50), and a full refresh at every frame of the vision is a blink and a ghost. The panel keeps a third of
  -- the page clear, so the frames of the scene are partial updates of the ink.
  local pw, ph = math.min(w - 32, 508), math.min(h - 180, 720)
  local px, py = (w - pw) // 2, (h - ph) // 2
  state.seed = (state.seed + 1) * 131 + (((ctx ~= nil and ctx.seed) or 0) % 997)
  local to_hour = (mini ~= nil and mini.hour) or (ctx ~= nil and ctx.hour) or nil
  local want = (kind == 'hour' and from_hour ~= nil) and 'routine' or nil
  local plan = make_plan(ctx, state.seed, want, from_hour, to_hour)
  if plan == nil then return false end
  local ctrl = ui.control(pw, ph)
  if ctrl == nil then return false end
  local now = now_ms()
  local scene = plan
  scene.w, scene.h = pw, ph
  scene.starts, scene.ends = now, now + M.duration_ms
  scene.title = tostring(scene.place.role or ''):gsub('_', ' ')
  scene.title = scene.title:sub(1, 1):upper() .. scene.title:sub(2)
  place_actors(scene)
  state.scene, state.frame = scene, 0
  state.frame_at, state.next_frame = now, now + M.frame_ms
  state.control, state.mini = ctrl, mini
  ctrl.focusable = false
  ctrl.on_draw = function(canvas) paint(canvas) end
  ctrl:place(px, py)
  ctrl:invalidate()
  if mini ~= nil then mini.swallow = true end
  if scene.arrival ~= nil and kGaol.told ~= nil then kGaol.told(scene.arrival) end
  ui.present('du')
  return true
end

function M.active()
  return state.control ~= nil
end

-- **The scene on the glass** (the tests and the probe read it): the place, its room and its figures.
function M.scene()
  return state.scene
end

local function danger_near(ctx)
  local enemies = ctx ~= nil and ctx.enemies or nil
  if enemies == nil or ctx.player_r == nil or ctx.player_c == nil then return false end
  for i = 1, #enemies do
    local e = enemies[i]
    if e.alive and e.neutral ~= true then
      local d = math.abs(e.r - ctx.player_r) + math.abs(e.c - ctx.player_c)
      if d <= 5 then return true end
    end
  end
  return false
end

local function beat_actors(scene, elapsed)
  for i = 1, #scene.actors do
    local a = scene.actors[i]
    if scene.kind == 'fight' then
      local beat = math.floor(elapsed / 1400)
      local who = (beat % 2) + 1
      local phase = elapsed - beat * 1400
      a.action, a.frame = 'idle', 0
      if phase < 500 then
        if i == who then a.action, a.frame = 'attack', 2
        elseif i == 3 - who then a.action, a.frame = 'hit', 0 end
      end
    elseif a.moving then
      a.action = 'walk'
    else
      a.action = 'idle'
    end
  end
end

-- **The life of the scene**: the figures cross their cells and the page is painted again, and at the end the room
-- comes back.
function M.tick(mini, ctx)
  local now = now_ms()
  if state.control ~= nil then
    local scene = state.scene
    if now >= scene.ends then
      close(mini)
      state.last_end = now
      return true
    end
    if mini ~= nil then
      if mini.swallow == false then
        close(mini)
        state.last_end = now
        return true
      end
      mini.swallow = true
    end
    local dt = math.max(0, now - state.frame_at)
    state.frame_at = now
    for i = 1, #scene.actors do
      local a = scene.actors[i]
      if a.path[a.at + 1] ~= nil then
        a.t = a.t + dt / M.step_ms
        while a.t >= 1 do
          if a.path[a.at + 1] == nil then a.t = 0 break end
          a.at = a.at + 1
          a.t = a.t - 1
        end
      end
    end
    local a = scene.actors[1]
    if scene.kind == 'cross' and scene.crossing ~= nil and a ~= nil and a.path[a.at + 1] == nil then
      -- **Across the door**: the room of the other side and the walk in from its door.
      a.path, a.at, a.t = scene.crossing.path, 1, 0
      scene.room, scene.place = scene.crossing.room, scene.crossing.place
      scene.crossing = nil
      scene.title = tostring(scene.place.role or ''):gsub('_', ' ')
      scene.title = scene.title:sub(1, 1):upper() .. scene.title:sub(2)
    end
    place_actors(scene)
    beat_actors(scene, now - scene.starts)
    if now >= state.next_frame then
      state.frame = state.frame + 1
      state.next_frame = now + M.frame_ms
      if state.control ~= nil then
        state.control:invalidate()
        ui.present('du')
      end
    end
    return true
  end
  if mini == nil or ctx == nil or mini.item_ctx == nil then return false end
  if mini.map_view or mini.settings_view or mini.diary_view then return false end
  if ctx.combat ~= nil and (ctx.combat.hp == nil or ctx.combat.hp <= 0) then return false end
  if ctx.combat ~= nil and ctx.combat.busy then return false end
  -- **The bell of the hour**: the routine of the house turns, and the vision is the change of a duty.
  if mini.hour ~= nil and state.last_hour ~= nil and mini.hour ~= state.last_hour then
    local before = state.last_hour
    state.last_hour = mini.hour
    if not danger_near(ctx) and (state.last_end == nil or now - state.last_end >= M.rest_ms) then
      return M.play(mini, ctx, 'hour', before)
    end
  end
  state.last_hour = mini.hour or state.last_hour
  -- **The knight still**: a minute in the same cell of the room and a vision may come.
  local cell = tostring(ctx.player_r) .. ',' .. tostring(ctx.player_c) .. ',' .. tostring(ctx.seed)
  if state.cell ~= cell then
    state.cell, state.still_since = cell, now
    return false
  end
  if state.still_since == nil then state.still_since = now end
  if now - state.still_since >= M.still_ms and not danger_near(ctx) and
     (state.last_end == nil or now - state.last_end >= M.rest_ms) then
    if M.play(mini, ctx, 'idle') then
      state.still_since = now
      return true
    end
  end
  return false
end

function M.new_run()
  state.last_end, state.last_hour, state.cell, state.still_since = nil, nil, nil, nil
  state.seed = 0
  if state.control ~= nil then close(state.mini) end
end

return M
