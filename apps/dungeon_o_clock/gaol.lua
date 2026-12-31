-- **The gaol of the run** (30/12/2026, the owner: *«Que els presoners es puguin alliberar i marxin corrents per
-- fugir de la sala a la porta mes propera. Cada presoner alliberat es trobarà als jardins del castell»*): the knight
-- frees a prisoner in the conversation and the man leaves the room by a door (`script.step`). His road crosses the
-- rooms to the garden of the castle in real time (31/12/2026, `room_ms`), and the day the knight walks into the
-- garden he finds him there with the name he was given the hour he was freed.

local kNames = require('names')
local kMinimap = require('minimap')

local M = {}

-- **The road to the garden**: the freed man leaves the room where he was chained and walks, room by room and in
-- real time, to the garden of the castle (`31/12/2026`). A room of the road changes every `room_ms`; the record of
-- the room he is in holds him while he crosses it, and the last room of the road is the garden.
M.room_ms = 12000

local state = { freed = {} }

local function now_ms()
  return (sys ~= nil and sys.time_ms ~= nil) and sys.time_ms() or 0
end

local function travel()
  local ok, mod = pcall(require, 'travel')
  return ok and mod or nil
end

function M.new_run()
  state.freed = {}
end

-- **The freed of the run**, in the order they were set free.
function M.freed()
  return state.freed
end

function M.count()
  return #state.freed
end

local function garden_room(world)
  local fallback = nil
  if world == nil or world.rooms == nil then return nil end
  for _, room in pairs(world.rooms) do
    if room.role == 'castle_garden' then return room end
    if room.role == 'garden' and fallback == nil then fallback = room end
  end
  return fallback
end

local function route_to(world, from, to)
  if world == nil or world.rooms == nil or from == nil or to == nil then return nil end
  if from == to then return { from } end
  local parent, seen, q = { [from] = false }, { [from] = true }, { from }
  local head = 1
  while head <= #q do
    local at = q[head]
    head = head + 1
    local room = world.rooms[at]
    if room ~= nil then
      local list = room.door_list or {}
      for i = 1, #list do
        local nxt = list[i].to_room
        if nxt ~= nil and world.rooms[nxt] ~= nil and not seen[nxt] then
          seen[nxt], parent[nxt] = true, at
          if nxt == to then
            local back, route = nxt, {}
            while back ~= nil do
              table.insert(route, 1, back)
              if back == from then break end
              back = parent[back]
            end
            return route
          end
          q[#q + 1] = nxt
        end
      end
    end
  end
  return nil
end

local function route_index(route, room)
  for i = 1, #(route or {}) do
    if route[i] == room then return i end
  end
  return nil
end

-- **The men that have reached the garden**, for the first build of the garden.
function M.at_garden()
  local out = {}
  for i = 1, #state.freed do
    local one = state.freed[i]
    if one.route == nil or one.arrived == true then out[#out + 1] = one end
  end
  return out
end

function M.arrival_pending()
  for i = #state.freed, 1, -1 do
    local one = state.freed[i]
    if one.route ~= nil and one.arrived == true and one.told ~= true then return one end
  end
  return nil
end

function M.told(one)
  if one ~= nil then one.told = true end
end

local function hash(a, b)
  local h = ((tonumber(a) or 0) % 2147483647) * 17 + 7
  h = (h + (tonumber(b) or 0) * 131) % 2147483647
  return (h * 1103515245 + 12345) % 2147483647
end

-- **The name of the place he was chained in**, in the words of the game: the theme of the room the knight freed him
-- in, so the man set free speaks of the cellar or of the deep catacombs and not of a table of themes.
local kWhere = {
  prison = 'the cells', cellblock = 'the cells', catacombs = 'the catacombs',
  deep_catacomb = 'the deep catacombs', crypt_hall = 'the crypt', torture = 'the torture room',
}

function M.where_of(ctx)
  local theme = ctx ~= nil and ctx.theme or nil
  if theme == nil then return 'the cells' end
  if kWhere[theme] ~= nil then return kWhere[theme] end
  return 'the ' .. tostring(theme):gsub('_', ' ')
end

-- **What the man set free tells of it** (30/12/2026, the owner: *«que no tingui rutines ok, però si que vull que
-- expliqui el que li ha passat»*): three lines of conversation in the garden — where the chains were, the hour the
-- knight broke them, and the run to the door — chosen by his name so two freed men do not tell it the same way.
local kFirst = {
  'They shut me in {where} and turned the key.',
  'I had the chains on, down in {where}.',
  'In {where} I counted the bread and the hours.',
  '{where} had a bench, a barred door and chains.',
}
local kSecond = {
  'At {hour} the knight came and broke the chains.',
  '{hour}: the chains fell and the knight said run.',
  'The knight broke them at {hour} and pointed out.',
}
local kSecondNoHour = {
  'The knight came down and broke the chains.',
  'The chains fell and the knight said run.',
  'The knight broke them and pointed out.',
}
local kThird = {
  'I ran for the nearest door and did not stop.',
  'I came out by the door and walked here.',
  'In the garden I pull weeds and no one bars the door.',
}

local function fill(line, where, hour)
  return (tostring(line):gsub('{where}', where):gsub('{hour}', hour or ''))
end

-- **The story of one freed man**: the first node of the three, or `nil` for a man the gaol does not know.
function M.story(obj)
  if obj == nil or obj.name == nil then return nil end
  local one = nil
  for i = 1, #state.freed do
    if state.freed[i].name == obj.name then one = state.freed[i] end
  end
  if one == nil then return nil end
  local salt = hash(#tostring(one.name), (string.byte(tostring(one.name), 1) or 0) * 7)
  local where = one.where or 'the cells'
  local hour = (one.hour ~= nil) and kMinimap.hours[one.hour] or nil
  local second = (hour ~= nil) and kSecond or kSecondNoHour
  local third = {
    text = fill(kThird[(salt % #kThird) + 1], where, hour),
    options = { { label = 'Farewell' } },
  }
  local two = {
    text = fill(second[(hash(salt, 11) % #second) + 1], where, hour),
    options = { { label = 'And now?', next = third } },
  }
  return {
    text = fill(kFirst[(hash(salt, 5) % #kFirst) + 1], where, hour),
    options = { { label = 'And then?', next = two } },
  }
end

-- **The offer of the conversation**: a prisoner of the cells that is still in his chains, and for a man already set
-- free the story of what happened to him. The reply says what the knight has just done, and `gaol_free` is the mark
-- `script.social.tick` calls `M.free` on.
function M.option(kind, ctx, obj)
  if kind ~= 'prisoner' or obj == nil then return nil end
  if obj.freed == true then
    local story = M.story(obj)
    if story == nil then return nil end
    return { label = 'What happened to you?', gaol_story = true, next = story }
  end
  return {
    label = 'Break his chains',
    gaol_free = true,
    next = {
      text = 'The chains fall. He looks at the door, and he is gone across the room.',
      options = { { label = 'Farewell' } },
    },
  }
end

-- **The freeing**: the man is given a name of his own —the prisoners of the cells carry none—, the flight of a
-- fugitive takes him to the nearest door, and the book of the run keeps who was set free.
function M.free(obj, ctx)
  if obj == nil or obj.freed == true then return false, 'He is already free.' end
  local room = obj.room_ref or 0
  local salt = hash(room, (obj.r or 0) * 31 + (obj.c or 0))
  local name = obj.name
  if name == nil or name == '' then
    -- **No other prisoner of the room nor freed man keeps the same name**: the gaol finds them by name (`mark`,
    -- `story`), so a name already taken would hide the wrong man of the cells (30/12/2026).
    local taken, surnames = {}, {}
    local enemies = (ctx ~= nil and ctx.enemies) or nil
    for i = 1, #(enemies or {}) do
      local e = enemies[i]
      if e ~= obj and e.name ~= nil and e.name ~= '' then taken[e.name] = true end
      if e ~= obj and e.surname ~= nil and e.surname ~= '' then surnames[e.surname] = true end
    end
    for i = 1, #state.freed do
      taken[state.freed[i].name] = true
      if state.freed[i].surname ~= nil then surnames[state.freed[i].surname] = true end
    end
    name = kNames.for_npc(salt, 'prisoner', taken)
    obj.name = name
    obj.surname = kNames.surname(salt, surnames)
  end
  obj.freed = true
  obj.flee_player = nil
  obj.flee_from = nil
  obj.want_talk, obj.bubble_text, obj.mission_offer = false, nil, false
  local world = ctx ~= nil and ctx.world or nil
  local seed = ctx ~= nil and ctx.game_seed or nil
  local from = (ctx ~= nil and ctx.room_id) or obj.room_ref or nil
  local dest = garden_room(world)
  local route = (world ~= nil and from ~= nil and dest ~= nil) and route_to(world, from, dest.id) or nil
  if route ~= nil and #route > 1 then
    obj.fleeing = nil
    obj.travel_room, obj.goal, obj.wander = route[2], nil, 'travel'
  else
    obj.fleeing = true
  end
  local known = false
  for i = 1, #state.freed do
    if state.freed[i].name == obj.name then known = true end
  end
  if not known then
    local one = { name = obj.name, surname = obj.surname,
      hour = ctx ~= nil and ctx.hour or nil, where = M.where_of(ctx) }
    if route ~= nil and #route > 1 then
      one.seed, one.route, one.at = seed, route, 1
      one.arrived, one.told, one.next_ms = false, false, now_ms() + M.room_ms
    else
      one.arrived = true
    end
    state.freed[#state.freed + 1] = one
  end
  return true, string.format('%s is free: he runs for the door of the room.', obj.name)
end

-- **The live man that crosses a door**: `travel.move_to_room` calls this with the room he enters, so the road of
-- his journey moves with him.
function M.entered(e, to_room)
  if e == nil or e.freed ~= true or e.name == nil or to_room == nil then return end
  for i = #state.freed, 1, -1 do
    local one = state.freed[i]
    if one.name == e.name then
      if one.route ~= nil then
        local at = route_index(one.route, to_room)
        if at ~= nil then
          one.at = at
          if at >= #one.route then
            one.arrived, one.arrived_at, one.told, one.next_ms = true, now_ms(), false, nil
          else
            one.next_ms = now_ms() + M.room_ms
          end
        end
      end
      return
    end
  end
end

local function free_cell(ctx, r0, c0)
  if ctx == nil or ctx.floor_at == nil or ctx.index_of == nil or ctx.rows == nil then return nil end
  local best, bestd = nil, nil
  for r = math.max(1, r0 - 6), math.min(ctx.rows, r0 + 6) do
    for c = math.max(1, c0 - 6), math.min(ctx.cols, c0 + 6) do
      local idx = ctx.index_of(r, c)
      if ctx.floor_at[idx] ~= nil and not ctx.blocked[idx] and
         not (ctx.protected_cells ~= nil and ctx.protected_cells[idx]) and
         (ctx.portal_at == nil or ctx.portal_at[idx] == nil) and
         (ctx.at == nil or ctx.at[idx] == nil) then
        local d = math.abs(r - r0) + math.abs(c - c0)
        if bestd == nil or d < bestd or (d == bestd and (r < best.r or (r == best.r and c < best.c))) then
          best, bestd = { r = r, c = c }, d
        end
      end
    end
  end
  return best
end

-- **A man of the road enters the room the knight is in**: he is put on the floor near a door, live and visible.
local function admit_live(ctx, one)
  if ctx == nil or ctx.enemies == nil or ctx.portal_at == nil or ctx.index_of == nil then return false end
  local r0, c0 = nil, nil
  for _, p in pairs(ctx.portal_at) do
    if p.kind == 'door' and p.foot_r ~= nil then r0, c0 = p.foot_r, p.foot_c break end
  end
  if r0 == nil then return false end
  local cell = free_cell(ctx, r0, c0)
  if cell == nil then return false end
  local idx = ctx.index_of(cell.r, cell.c)
  local e = { variant = 'npc_prisoner', r = cell.r, c = cell.c, room = 1, hp = 2, max_hp = 2, attack = 1,
              dir = 'se', action = 'idle', anim_frame = 0, draw_x = (cell.c - cell.r) * 64,
              draw_y = (cell.c + cell.r - 2) * 32, alive = true, alerted = false, neutral = true,
              visible = true, want_talk = false, mission_offer = false, freed = true,
              name = one.name, surname = one.surname,
              uid = 'r' .. tostring(ctx.room_id or 0) .. 'i' .. tostring(#ctx.enemies + 1) }
  ctx.enemies[#ctx.enemies + 1] = e
  if ctx.at ~= nil then ctx.at[idx] = e end
  return true
end

local function advance(ctx, one, from_room, to_room, now)
  local seed = one.seed or (ctx ~= nil and ctx.game_seed) or nil
  local levels = ctx ~= nil and ctx.levels or nil
  if levels ~= nil and seed ~= nil then
    local from_rec = levels[tostring(seed) .. ':' .. tostring(from_room)]
    if from_rec ~= nil and from_rec.enemies ~= nil then
      for i = #from_rec.enemies, 1, -1 do
        local e = from_rec.enemies[i]
        if e ~= nil and e.name == one.name and e.variant ~= nil and
           tostring(e.variant):find('prisoner', 1, true) ~= nil then
          table.remove(from_rec.enemies, i)
          break
        end
      end
    end
    if ctx ~= nil and ctx.room_id == to_room then
      admit_live(ctx, one)
    else
      local to_rec = levels[tostring(seed) .. ':' .. tostring(to_room)]
      local tm = travel()
      local cell = nil
      if to_rec ~= nil and tm ~= nil and ctx ~= nil and ctx.world ~= nil then
        cell = tm.landing_cell({ world = ctx.world, levels = levels, game_seed = seed, room_id = from_room },
                               to_room)
      end
      if to_rec ~= nil and cell ~= nil then
        to_rec.enemies = to_rec.enemies or {}
        to_rec.enemies[#to_rec.enemies + 1] = {
          variant = 'npc_prisoner', r = cell.r, c = cell.c, hp = 2, alive = true, visible = true,
          want_talk = false, friends = {}, enemies = {}, name = one.name, surname = one.surname }
      end
    end
  end
  one.at = one.at + 1
  if one.at >= #one.route then
    one.arrived, one.arrived_at, one.told, one.next_ms = true, now, false, nil
  else
    one.next_ms = now + M.room_ms
  end
end

-- **The road of the freed in real time**: when the turn of the game comes, the men walk from their room to the next
-- of the road. A man in the room of the knight goes out by the door (`script.step`), and one in a room he is not in
-- moves his record to the room of the other side.
function M.tick(ctx, now)
  now = now or now_ms()
  local changed = false
  for i = 1, #state.freed do
    local one = state.freed[i]
    if one.route ~= nil and not one.arrived then
      local cur = one.route[one.at]
      if cur == nil then
        one.arrived, one.arrived_at, one.told, one.next_ms = true, now, false, nil
        changed = true
      else
        if one.next_ms == nil then one.next_ms = now + M.room_ms end
        if now >= one.next_ms then
          local live = nil
          if ctx ~= nil and ctx.room_id == cur and ctx.enemies ~= nil then
            for j = 1, #ctx.enemies do
              local e = ctx.enemies[j]
              if e ~= nil and e.alive and not e.moved_to and e.freed == true and e.name == one.name then
                live = e
                break
              end
            end
          end
          local nxt = one.route[one.at + 1]
          if nxt == nil then
            one.arrived, one.arrived_at, one.told, one.next_ms = true, now, false, nil
            changed = true
          elseif live ~= nil then
            if live.travel_room == nil and not live.fleeing then
              live.travel_room, live.goal, live.wander = nxt, nil, 'travel'
            end
          else
            advance(ctx, one, cur, nxt, now)
            changed = true
          end
        end
      end
    end
  end
  return changed
end

-- **The mark of the freed in a room read again**: the room where his road is now keeps him visible; the record of a
-- room he left keeps his name and hides him, so an old cell of the gaol holds no ghost.
function M.mark(E)
  local enemies = (E ~= nil and E.combat ~= nil) and E.combat.enemies or nil
  if enemies == nil or #state.freed == 0 then return 0 end
  local by_name = {}
  for i = 1, #state.freed do by_name[state.freed[i].name] = state.freed[i] end
  local room = (E ~= nil and E.rec ~= nil) and E.rec.room or nil
  local out = 0
  for i = 1, #enemies do
    local e = enemies[i]
    if e.variant == 'npc_prisoner' and e.name ~= nil and by_name[e.name] ~= nil and e.freed ~= true then
      local one = by_name[e.name]
      local here = nil
      if one.route ~= nil then
        here = one.arrived and one.route[#one.route] or one.route[one.at or 1]
      end
      e.freed = true
      if here ~= nil and room ~= nil and here == room then
        e.gone_hour = nil
        e.visible = true
      else
        e.visible = false
        e.gone_hour = 0
        out = out + 1
      end
    end
  end
  return out
end

function M.save_line()
  local rows = {}
  for i = 1, #state.freed do
    local one = state.freed[i]
    local row = tostring(one.name or '') .. '|' .. tostring(one.surname or '') .. '|' ..
                tostring(one.hour or '') .. '|' .. tostring(one.where or '')
    if one.route ~= nil then
      row = row .. '|' .. tostring(one.seed or '') .. '|' .. tostring(one.at or 1) .. '|' ..
            table.concat(one.route, ',') .. '|' .. (one.arrived and '1' or '0') .. '|' .. (one.told and '1' or '0')
    end
    rows[i] = row
  end
  return 'freed=' .. table.concat(rows, ';')
end

function M.load_save(v)
  state.freed = {}
  if v == nil then return end
  for row in tostring(v.freed or ''):gmatch('[^;]+') do
    local f = {}
    for field in (row .. '|'):gmatch('([^|]*)|') do f[#f + 1] = field end
    local name = f[1]
    if name ~= nil and name ~= '' then
      local one = {
        name = name, surname = (f[2] ~= nil and f[2] ~= '') and f[2] or nil,
        hour = (f[3] ~= nil and f[3] ~= '') and tonumber(f[3]) or nil,
        where = (f[4] ~= nil and f[4] ~= '') and f[4] or nil,
      }
      if f[7] ~= nil and f[7] ~= '' then
        local route = {}
        for id in f[7]:gmatch('%d+') do route[#route + 1] = tonumber(id) end
        if #route > 0 then
          one.seed = (f[5] ~= nil and f[5] ~= '') and tonumber(f[5]) or nil
          one.route = route
          one.at = math.max(1, math.min(#route, tonumber(f[6]) or 1))
          one.arrived = f[8] == '1' or one.at >= #route
          if one.arrived then one.at = #route end
          one.told = f[9] == '1'
          one.next_ms = nil
        end
      else
        one.arrived = true
      end
      state.freed[#state.freed + 1] = one
    end
  end
end

return M
