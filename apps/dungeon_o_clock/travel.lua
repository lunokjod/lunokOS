-- **The friendly people cross the doors of the dungeon** (31/12/2026, the owner: *«Els NPC amigables poden canviar
-- d'habitació durant el joc»*): a neutral character of the current room takes a travel goal to a neighbouring room
-- the run already knows (`levels`), walks to its door and leaves the room into that room's record, where the next
-- visit finds him. Armed soldiers march to a neighbouring room in conflict, the room of a conflict calls the
-- soldiers of its neighbours, and at some turns of the hour one person goes on an errand to a neighbour.

local M = {}

local function script() return require('script') end
local function enemy_ai() return require('enemy') end

local function hash(a, b, c, d)
  local h = ((tonumber(a) or 0) % 2147483647) * 17 + 3
  h = (h + (tonumber(b) or 0) * 131) % 2147483647
  h = (h + (tonumber(c) or 0) * 8191) % 2147483647
  h = (h + (tonumber(d) or 0) * 524287) % 2147483647
  return (h * 1103515245 + 12345) % 2147483647
end

local function key(seed, room)
  return tostring(seed) .. ':' .. tostring(room)
end

local function kind_of(variant)
  local k = tostring(variant or ''):match('^npc_(.+)$') or tostring(variant or '')
  if k == 'monk_fat' or k == 'monk_old' then return 'monk' end
  return k
end

-- **Where the trade of the person takes him**: a neighbour of the theme he works in is the first errand; when
-- there is none, any safe neighbour is a visit.
local kVisit = {
  farmer = { forest = true, forest_deep = true, village = true, farm = true, forest_stable = true },
  farmwoman = { forest = true, forest_deep = true, village = true, farm = true, forest_stable = true },
  gardener = { garden = true, castle_garden = true, abbey_garden = true, village = true },
  monk = { abbey_scriptorium = true, abbey_refectory = true, abbey_kitchen = true, abbey_dorm = true,
           abbey_church = true, abbey_garden = true, castle_chapel = true },
  tavern_keeper = { tavern = true, village = true, castle_feast = true },
  merchant = { village = true, tavern = true, castle_treasury = true, castle = true },
  nobleman = { castle = true, castle_chamber = true, castle_feast = true, castle_chapel = true,
               castle_garden = true, castle_treasury = true },
  blacksmith = { village = true, forge = true, workshop = true, tavern = true },
  carpenter = { village = true, workshop = true, tavern = true },
  town_guard = { village = true, castle = true, castle_guard = true, castle_chamber = true, tavern = true },
  castle_knight = { castle = true, castle_guard = true, castle_chamber = true, castle_feast = true },
}

local function has_hostiles(rec)
  if rec == nil or rec.enemies == nil then return false end
  local s = script()
  for i = 1, #rec.enemies do
    local e = rec.enemies[i]
    if e ~= nil and e.alive ~= false and e.variant ~= nil and s.is_monster_npc(e.variant) then return true end
  end
  return false
end

local function neighbours(ctx)
  local out, seen = {}, {}
  if ctx == nil or ctx.portal_at == nil or ctx.levels == nil or ctx.world == nil then return out end
  for _, p in pairs(ctx.portal_at) do
    local to = (p.kind == 'door') and p.to_room or nil
    if to ~= nil and to ~= ctx.room_id and not seen[to] and ctx.world.rooms[to] ~= nil then
      local rec = ctx.levels[key(ctx.game_seed, to)]
      if rec ~= nil then
        seen[to] = true
        out[#out + 1] = { room = to, portal = p, rec = rec }
      end
    end
  end
  table.sort(out, function(a, b) return a.room < b.room end)
  return out
end

local function pinned(ctx, e)
  local ok, m = pcall(require, 'missions')
  if not ok or m == nil or m.current == nil or m.offers_at == nil then return false end
  local mission = m.current()
  if mission == nil or mission.state ~= 'offered' then return false end
  return m.offers_at(kind_of(e.variant), ctx, e)
end

local function can_go(ctx, e)
  if e == nil or not e.alive or e.visible == false then return false end
  local s = script()
  if e.neutral ~= true or s.is_monster_npc(e.variant) then return false end
  if not s.can_walk(e.variant) then return false end
  if s.is_enemy(e, s.PLAYER) then return false end
  if e.fleeing or e.gone_hour ~= nil or e.alarm or e.respect_until ~= nil or e.sentry == true then return false end
  if e.travel_room ~= nil then return false end
  return not pinned(ctx, e)
end

local function send(e, room)
  e.travel_room = room
  e.goal = nil
  e.wander = 'travel'
end

local function destination(ctx, e, list, hour)
  local prefer = kVisit[kind_of(e.variant)]
  local first, rest = {}, {}
  for i = 1, #list do
    local one = list[i]
    if prefer ~= nil and prefer[one.rec.theme] then first[#first + 1] = one
    else rest[#rest + 1] = one end
  end
  local pool = (#first > 0) and first or rest
  if #pool == 0 then return nil end
  return pool[(hash(ctx.game_seed, ctx.room_id, hour or 0, 7) % #pool) + 1]
end

-- **The plan of the hour**: the armed men of a peaceful room march to a neighbour in conflict, and at some turns
-- one other person of the room takes an errand to a safe neighbour. A room already in conflict keeps its people
-- where they are: the armed fight there and the others do not walk out to the fight.
function M.plan(ctx, hour)
  if ctx == nil or ctx.enemies == nil or ctx.world == nil or ctx.levels == nil then return 0 end
  local list = neighbours(ctx)
  if #list == 0 then return 0 end
  local s = script()
  local hostile_here = false
  for i = 1, #ctx.enemies do
    local e = ctx.enemies[i]
    if e.alive and e.neutral ~= true then hostile_here = true break end
  end
  local planned = 0
  if not hostile_here then
    local conflict = {}
    for i = 1, #list do
      if has_hostiles(list[i].rec) then conflict[#conflict + 1] = list[i] end
    end
    if #conflict > 0 then
      local sent = 0
      for i = 1, #ctx.enemies do
        local e = ctx.enemies[i]
        if sent < 2 and e.alive and can_go(ctx, e) and s.is_armed(e.variant) then
          local dest = conflict[(hash(ctx.game_seed, ctx.room_id, hour or 0, i) % #conflict) + 1]
          send(e, dest.room)
          sent, planned = sent + 1, planned + 1
        end
      end
      if sent > 0 then return planned end
    end
    if hash(ctx.game_seed, ctx.room_id, hour or 0, 23) % 3 ~= 0 then return planned end
    local safe = {}
    for i = 1, #list do
      if not has_hostiles(list[i].rec) then safe[#safe + 1] = list[i] end
    end
    if #safe == 0 then return planned end
    local people = {}
    for i = 1, #ctx.enemies do
      local e = ctx.enemies[i]
      if e.alive and can_go(ctx, e) and e.sentry ~= true and not s.is_shopkeeper(e.variant) then
        people[#people + 1] = e
      end
    end
    if #people == 0 then return planned end
    local e = people[(hash(ctx.game_seed, ctx.room_id, hour or 0, 41) % #people) + 1]
    local dest = destination(ctx, e, safe, hour)
    if dest ~= nil then
      send(e, dest.room)
      planned = planned + 1
    end
  end
  return planned
end

-- **The landing of a room the run knows**: the cells a door keeps clear and that are not the door or its foot,
-- the same band the room decorator reserves (`portal_landing`), in the target room's own coordinates.
local function landing_of(target, rec)
  local ox = (target.doors ~= nil and target.doors.left) and 1 or 0
  local oy = (target.doors ~= nil and target.doors.top) and 1 or 0
  local cols = rec.w + ox + ((target.doors ~= nil and target.doors.right) and 1 or 0)
  local rows = rec.h + oy + ((target.doors ~= nil and target.doors.bottom) and 1 or 0)
  local function ix(r, c) return (r - 1) * cols + c end
  local doors = target.door_list or {}
  local portals = {}
  local forbidden = {}
  for i = 1, #doors do
    local d = doors[i]
    local pr_r, pr_c, fr, fc
    if d.side == 'top' then
      pr_r, pr_c, fr, fc = oy, ox + d.c, oy + 1, ox + d.c
    elseif d.side == 'left' then
      pr_r, pr_c, fr, fc = oy + d.r, ox, oy + d.r, ox + 1
    else
      pr_r, pr_c, fr, fc = oy + d.r, ox + d.c, oy + d.fr, ox + d.fc
    end
    portals[#portals + 1] = { kind = 'door', idx = ix(pr_r, pr_c), r = pr_r, c = pr_c,
                              foot_r = fr, foot_c = fc, side = d.side, to_room = d.to_room }
    forbidden[ix(pr_r, pr_c)] = true
    forbidden[ix(fr, fc)] = true
  end
  local marks = {}
  local function mark(r, c)
    if r >= 1 and r <= rows and c >= 1 and c <= cols then marks[ix(r, c)] = true end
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
  return { ox = ox, oy = oy, cols = cols, rows = rows, marks = marks, forbidden = forbidden, portals = portals, ix = ix }
end

-- **The road of a neighbour**: the landing cell of the door of the target room that faces the room left, free of
-- the people already kept in the record.
function M.landing_cell(ctx, to_room)
  local world, levels = ctx.world, ctx.levels
  if world == nil or levels == nil then return nil end
  local target = world.rooms[to_room]
  if target == nil then return nil end
  local rec = levels[key(ctx.game_seed, to_room)]
  if rec == nil then return nil end
  local land = landing_of(target, rec)
  local used = {}
  if rec.enemies ~= nil then
    for i = 1, #rec.enemies do
      local e = rec.enemies[i]
      local r, c = tonumber(e.r), tonumber(e.c)
      if r ~= nil and c ~= nil then used[land.ix(r, c)] = true end
    end
  end
  if rec.hearts ~= nil then
    for i = 1, #rec.hearts do
      local h = rec.hearts[i]
      local r, c = tonumber(h.r), tonumber(h.c)
      if r ~= nil and c ~= nil then used[land.ix(r, c)] = true end
    end
  end
  local back = nil
  for i = 1, #land.portals do
    if land.portals[i].to_room == ctx.room_id then back = land.portals[i]; break end
  end
  if back == nil then return nil end
  local best, bestd = nil, nil
  for idx in pairs(land.marks) do
    if not land.forbidden[idx] and not used[idx] then
      local r, c = (idx - 1) // land.cols + 1, (idx - 1) % land.cols + 1
      if r >= land.oy + 1 and r <= land.oy + rec.h and c >= land.ox + 1 and c <= land.ox + rec.w then
        local d = math.abs(r - back.foot_r) + math.abs(c - back.foot_c)
        if bestd == nil or d < bestd or (d == bestd and (r < best.r or (r == best.r and c < best.c))) then
          best, bestd = { r = r, c = c }, d
        end
      end
    end
  end
  return best
end

local function clean_relations(list)
  local out = {}
  if type(list) ~= 'table' then return out end
  for i = 1, #list do
    local one = list[i]
    if type(one) ~= 'string' or one:sub(1, 1) ~= '@' then out[#out + 1] = one end
  end
  return out
end

-- **One crosses the door**: his record goes into the record of the room of the other side, at a landing cell of
-- its door, and he leaves the list of the room he was in with the mark the turn takes off.
function M.move_to_room(ctx, e, to_room)
  if e == nil or to_room == nil or ctx == nil or ctx.world == nil or ctx.levels == nil then return false end
  local rec = ctx.levels[key(ctx.game_seed, to_room)]
  local cell = (rec ~= nil and ctx.world.rooms[to_room] ~= nil) and M.landing_cell(ctx, to_room) or nil
  if e.freed ~= true and (rec == nil or cell == nil) then return false end
  if rec ~= nil and cell ~= nil then
    local copy = enemy_ai().record(e)
    copy.r, copy.c = cell.r, cell.c
    copy.visible = true
    copy.want_talk = false
    copy.friends = clean_relations(copy.friends)
    copy.enemies = clean_relations(copy.enemies)
    rec.enemies = rec.enemies or {}
    rec.enemies[#rec.enemies + 1] = copy
  end
  e.moved_to = to_room
  e.travel_room = nil
  e.wander = nil
  if e.freed == true then
    local ok, g = pcall(require, 'gaol')
    if ok and g ~= nil and g.entered ~= nil then g.entered(e, to_room) end
  end
  return true
end

-- **The soldiers of the neighbours come to the conflict**: when the room in front holds a living monster, the
-- armed neighbours of its doors leave their records and stand in the landing cell of the door that opens here.
function M.incoming(E)
  local out = {}
  if E == nil or E.combat == nil or E.world == nil or E.levels == nil or E.rec == nil then return out end
  local enemies = E.combat.enemies
  local conflict = false
  for i = 1, #enemies do
    local e = enemies[i]
    if e.alive and e.neutral ~= true then conflict = true break end
  end
  if not conflict then return out end
  local s = script()
  local list = {}
  local seen = {}
  if E.portal_at == nil then return out end
  local seed, room_id = E.rec.seed, E.rec.room
  if seed == nil or room_id == nil then return out end
  for _, p in pairs(E.portal_at) do
    local to = (p.kind == 'door') and p.to_room or nil
    if to ~= nil and to ~= room_id and not seen[to] and E.world.rooms[to] ~= nil then
      local rec = E.levels[key(seed, to)]
      if rec ~= nil then
        seen[to] = true
        list[#list + 1] = { room = to, portal = p, rec = rec }
      end
    end
  end
  table.sort(list, function(a, b) return a.room < b.room end)
  local function free_landing(fr, fc)
    local oy, ox = E.oy or 0, E.ox or 0
    local best, bestd = nil, nil
    for r = oy + 1, oy + (E.rh or 0) do
      for c = ox + 1, ox + (E.rw or 0) do
        local idx = E.index_of(r, c)
        if E.landing ~= nil and E.landing[idx] and E.floor_at[idx] ~= nil and not E.blocked[idx] and
           not E.protected_cells[idx] and (E.portal_at == nil or E.portal_at[idx] == nil) and
           (E.cell_obj == nil or E.cell_obj[idx] == nil) and
           (E.combat.at == nil or E.combat.at[idx] == nil) then
          local d = math.abs(r - fr) + math.abs(c - fc)
          if d <= 8 and (bestd == nil or d < bestd or
             (d == bestd and (r < best.r or (r == best.r and c < best.c)))) then
            best, bestd = { r = r, c = c }, d
          end
        end
      end
    end
    return best
  end
  local total = 0
  for i = 1, #list do
    local nb = list[i]
    local er = nb.rec.enemies
    if er ~= nil and total < 2 then
      for j = #er, 1, -1 do
        local s0 = er[j]
        if total < 2 and s0 ~= nil and s0.alive ~= false and s0.variant ~= nil and
           s.is_npc(s0.variant) and not s.is_monster_npc(s0.variant) and s.is_armed(s0.variant) and
           s0.sentry ~= true then
          local cell = nil
          if nb.portal ~= nil and nb.portal.foot_r ~= nil then
            cell = free_landing(nb.portal.foot_r, nb.portal.foot_c)
          end
          if cell ~= nil then
            local copy = {}
            for k, v in pairs(s0) do copy[k] = v end
            copy.r, copy.c = cell.r, cell.c
            copy.visible = true
            copy.friends = clean_relations(copy.friends)
            copy.enemies = clean_relations(copy.enemies)
            out[#out + 1] = { rec = copy, original = s0, from = er }
            total = total + 1
          end
        end
      end
    end
  end
  return out
end

function M.take_crossed(enemies)
  local took = false
  for i = #enemies, 1, -1 do
    if enemies[i].moved_to ~= nil then
      table.remove(enemies, i)
      took = true
    end
  end
  return took
end

return M
