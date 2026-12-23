-- Surface missions: a deterministic giver, a chest placed in the plan and the key handed over in dialogue.

local kItems = require('items')

local M = {}

-- The first walkable kind of script.zones for each room that can hold a giver.
local kGivers = {
  forest = 'farmer', forest_deep = 'farmer', village = 'farmer', farm = 'farmer',
  garden = 'gardener', castle_garden = 'gardener',
  abbey_garden = 'monk', abbey_scriptorium = 'monk', abbey_refectory = 'monk',
  abbey_kitchen = 'monk', abbey_dorm = 'monk', abbey_church = 'monk',
  tavern = 'tavern_keeper', castle_chapel = 'monk',
  castle_chamber = 'nobleman', castle_treasury = 'merchant',
}

local kRewards = {
  { kind = 'coins', min = 12, max = 24 },
  { kind = 'item', id = 'potion' },
  { kind = 'item', id = 'scroll' },
  { kind = 'item', id = 'hourglass' },
  { kind = 'item', id = 'jewel' },
}

local state = {
  missions = {},
  saved = {},
  current = nil,
  on_chest = nil,
}

local function hash(seed, salt)
  local n = tonumber(seed) or 0
  local h = ((n % 2147483647) * 17 + (salt or 0) * 131) % 2147483647
  return (h * 1103515245 + 12345) % 2147483647
end

local function room_name(room)
  return tostring(room.name or room.role or 'room'):gsub('_', ' ')
end

local function key_id(seed)
  return 'missionkey' .. tostring(seed) .. '1'
end

local function register_key_id(id)
  kItems.register(id, {
    label = 'Chest key', sprite = 'keys_ring', type = 'quest', quest = true, buy = 0, sell = 0,
  })
end

local function register_key(mission)
  register_key_id(mission.key_id)
end

local function distances(world)
  local adj, dist = {}, {}
  for i = 1, #world.rooms do adj[i] = {} end
  for i = 1, #world.rooms do
    local list = world.rooms[i].door_list or {}
    for j = 1, #list do
      local to = list[j].to_room
      if to ~= nil and world.rooms[to] ~= nil then adj[i][#adj[i] + 1] = to end
    end
  end
  local queue, head = {}, 1
  if world.start ~= nil and adj[world.start] ~= nil then
    dist[world.start] = 0
    queue[1] = world.start
  end
  while head <= #queue do
    local at = queue[head]
    head = head + 1
    for i = 1, #adj[at] do
      local to = adj[at][i]
      if dist[to] == nil then
        dist[to] = dist[at] + 1
        queue[#queue + 1] = to
      end
    end
  end
  return dist
end

local function choose_giver(world, seed, dist)
  local function collect(skip_start)
    local out = {}
    for id = 1, #world.rooms do
      local room = world.rooms[id]
      local kind = kGivers[room.role]
      if kind ~= nil and dist[id] ~= nil and not (skip_start and id == world.start) then
        out[#out + 1] = { id = id, kind = kind, dist = dist[id] }
      end
    end
    return out
  end
  local list = collect(true)
  if #list == 0 then list = collect(false) end
  table.sort(list, function(a, b)
    if a.dist ~= b.dist then return a.dist < b.dist end
    return a.id < b.id
  end)
  if #list == 0 then return nil end
  local span = math.min(#list, 3)
  return list[(hash(seed, 11) % span) + 1]
end

local function choose_target(world, seed, giver_id, dist)
  local list = {}
  local function add_room(id)
    local room = world.rooms[id]
    if id ~= giver_id and dist[id] ~= nil then
      local area = (room.w or 0) * (room.h or 0)
      if room.role ~= 'corridor' and area >= 30 then
        list[#list + 1] = { id = id, room = room }
      end
    end
  end
  for id = 1, #world.rooms do add_room(id) end
  if #list == 0 then
    for id = 1, #world.rooms do
      local room = world.rooms[id]
      if id ~= giver_id and dist[id] ~= nil and room.role ~= 'corridor' then
        list[#list + 1] = { id = id, room = room }
      end
    end
  end
  if #list == 0 then
    for id = 1, #world.rooms do add_room(id) end
  end
  if #list == 0 then return nil end
  table.sort(list, function(a, b) return a.id < b.id end)
  return list[(hash(seed, 29) % #list) + 1]
end

local function choose_reward(seed)
  local pick = kRewards[(hash(seed, 41) % #kRewards) + 1]
  if pick.kind == 'coins' then
    local span = pick.max - pick.min + 1
    return { kind = 'coins', amount = pick.min + (hash(seed, 43) % span) }
  end
  return { kind = 'item', id = pick.id }
end

function M.generate(world, seed)
  if world == nil or world.rooms == nil or #world.rooms == 0 then return nil end
  local dist = distances(world)
  local giver = choose_giver(world, seed, dist)
  if giver == nil then
    local room = world.rooms[world.start or 1]
    giver = { id = room.id, kind = kGivers[room.role] or 'farmer' }
    if dist[giver.id] == nil then
      local list = {}
      for id = 1, #world.rooms do if dist[id] ~= nil then list[#list + 1] = id end end
      giver.id = list[1] or room.id
    end
  end
  local target = choose_target(world, seed, giver.id, dist)
  if target == nil then
    target = { id = giver.id, room = world.rooms[giver.id] }
  end
  local mission = {
    seed = seed,
    id = 'm1',
    giver_room = giver.id,
    giver_kind = giver.kind,
    target_kind = 'chest',
    target_room = target.id,
    target_name = room_name(target.room),
    key_id = key_id(seed),
    state = 'offered',
    reward = choose_reward(seed),
    chest = nil,
  }
  register_key(mission)
  return mission
end

local function free_cell(E, r, c)
  local oy, ox, rw, rh = E.oy or 0, E.ox or 0, E.rw or 0, E.rh or 0
  if r == nil or c == nil or r < oy + 1 or r > oy + rh or c < ox + 1 or c > ox + rw then return nil end
  local idx = E.index_of(r, c)
  if idx == nil or E.floor_at[idx] == nil then return nil end
  if E.blocked ~= nil and E.blocked[idx] then return nil end
  if E.protected_cells ~= nil and E.protected_cells[idx] then return nil end
  if E.portal_at ~= nil and E.portal_at[idx] ~= nil then return nil end
  if E.landing ~= nil and E.landing[idx] then return nil end
  if E.cell_obj ~= nil and E.cell_obj[idx] ~= nil then return nil end
  local combat = E.combat
  if combat ~= nil then
    if combat.at ~= nil and combat.at[idx] ~= nil then return nil end
    if combat.pickup_at ~= nil and combat.pickup_at[idx] ~= nil then return nil end
    if combat.item_at ~= nil and combat.item_at[idx] ~= nil then return nil end
  end
  return idx
end

function M.place_chest(E)
  if E == nil or E.rec == nil or E.cell_obj == nil then return false end
  local m = state.current
  if m == nil or m.target_kind ~= 'chest' or m.state == 'done' then return false end
  if E.rec.room ~= m.target_room then return false end
  local idx = nil
  if m.chest ~= nil then idx = free_cell(E, m.chest.r, m.chest.c) end
  if idx == nil then
    local cells = {}
    local oy, ox, rw, rh = E.oy or 0, E.ox or 0, E.rw or 0, E.rh or 0
    for r = oy + 1, oy + rh do
      for c = ox + 1, ox + rw do
        local at = free_cell(E, r, c)
        if at ~= nil then cells[#cells + 1] = { r = r, c = c, idx = at } end
      end
    end
    if #cells == 0 then return false end
    local pick = cells[(hash(m.seed, 59 + E.rec.room) % #cells) + 1]
    idx, m.chest = pick.idx, { r = pick.r, c = pick.c }
  else
    m.chest = { r = m.chest.r, c = m.chest.c }
  end
  E.cell_obj[idx] = 'chest'
  if E.combat ~= nil and E.combat.item_at ~= nil then E.combat.item_at[idx] = true end
  return true
end

local function active_mission()
  local m = state.current
  if m == nil then return nil end
  return m
end

function M.talks_at(kind, ctx)
  local m = active_mission()
  if m == nil or ctx == nil or ctx.room_id == nil then return false end
  if ctx.room_id ~= m.giver_room or kind ~= m.giver_kind or m.state == 'done' then return false end
  return true
end

local function key_message(m)
  return string.format('The key opens the chest in the %s.', m.target_name)
end

function M.option(kind, ctx)
  local m = active_mission()
  if m == nil or ctx == nil or ctx.room_id == nil then return nil end
  if ctx.room_id ~= m.giver_room or kind ~= m.giver_kind or m.state == 'done' then return nil end
  local needs = m.needs_item
  local has_needs = needs == nil or kItems.count(needs) > 0
  local has_key = kItems.count(m.key_id) > 0
  if m.state == 'offered' or (m.state == 'given' and not has_key) then
    local can_give = has_needs and kItems.space() > 0
    local text
    if not has_needs then
      text = string.format('Bring me %s first.', kItems.label(needs))
    elseif can_give then
      text = string.format('Take this key. %s', key_message(m))
    else
      text = 'Your drawer is full. Make room and come back for the key.'
    end
    return {
      label = has_key and 'Ask for the key again' or 'Ask for the chest key',
      mission_give = can_give and m.id or nil,
      next = { text = text, options = { { label = 'Farewell' } } },
    }
  end
  return {
    label = 'Ask about the task',
    next = { text = key_message(m), options = { { label = 'Farewell' } } },
  }
end

function M.give(id)
  local m = active_mission()
  if m == nil or m.id ~= id then return false, 'There is nothing to give.' end
  local has_key = kItems.count(m.key_id) > 0
  if m.state ~= 'offered' and not (m.state == 'given' and not has_key) then
    return false, 'There is nothing more to give.'
  end
  if m.needs_item ~= nil and kItems.count(m.needs_item) == 0 then
    return false, string.format('Bring me %s first.', kItems.label(m.needs_item))
  end
  local ok, said = kItems.give(m.key_id)
  if not ok then return false, said end
  m.state = 'given'
  return true, string.format('Take this key. %s', key_message(m))
end

function M.tick(ctx)
  local m = active_mission()
  if m == nil or m.target_kind ~= 'chest' or m.state == 'done' then return false end
  if ctx == nil or ctx.room_id ~= m.target_room or m.chest == nil then return false end
  if ctx.player_r ~= m.chest.r or ctx.player_c ~= m.chest.c then
    state.on_chest = nil
    return false
  end
  local idx = ctx.index_of(ctx.player_r, ctx.player_c)
  local at = tostring(ctx.room_id) .. ':' .. tostring(idx)
  if state.on_chest == at then return false end
  state.on_chest = at
  if ctx.cell_obj == nil or ctx.cell_obj[idx] == nil then return false end
  if kItems.count(m.key_id) == 0 then
    return true, 'The chest is locked. You need its key.'
  end
  local reward = m.reward or { kind = 'coins', amount = 10 }
  if reward.kind == 'item' and kItems.space() < 1 then
    return true, 'Your drawer is full. Make room and open the chest again.'
  end
  if not kItems.take(m.key_id) then return false end
  local said
  if reward.kind == 'item' then
    local ok, why = kItems.give(reward.id)
    if not ok then
      kItems.give(m.key_id)
      return true, why
    end
    said = string.format('The chest opens. You find %s.', kItems.label(reward.id))
  else
    local amount = math.max(1, math.floor(tonumber(reward.amount) or 10))
    kItems.add_coins(amount)
    said = string.format('The chest opens. You find %d coins.', amount)
  end
  ctx.cell_obj[idx] = nil
  m.state = 'done'
  m.chest = nil
  if ctx.combat ~= nil then
    if ctx.combat.item_at ~= nil then ctx.combat.item_at[idx] = nil end
    ctx.combat.build_serial = (ctx.combat.build_serial or 0) + 1
  end
  return true, said
end

function M.enter_world(world, seed, layer)
  if layer ~= 'surface' or world == nil or seed == nil then
    state.current = nil
    return nil
  end
  local m = state.missions[seed]
  if m == nil then
    m = M.generate(world, seed)
    if m == nil then return nil end
    local saved = state.saved[seed]
    if saved ~= nil then
      if saved.state == 'offered' or saved.state == 'given' or saved.state == 'done' then
        m.state = saved.state
      end
      if saved.chest ~= nil then m.chest = saved.chest end
      state.saved[seed] = nil
    end
    state.missions[seed] = m
  end
  register_key(m)
  state.current = m
  return m
end

function M.current()
  return state.current
end

function M.for_seed(seed)
  return state.missions[seed]
end

function M.counts(seed)
  local m = state.missions[seed]
  if m == nil then return 0, 0 end
  return (m.state == 'done') and 1 or 0, 1
end

function M.load_save(v)
  state.missions, state.saved, state.current, state.on_chest = {}, {}, nil, nil
  if v == nil then return end
  for seed, status, r, c in tostring(v.missions or ''):gmatch('(%d+):([a-z]+):(%d+),(%d+)') do
    local number = tonumber(seed)
    local rr, cc = tonumber(r), tonumber(c)
    if number ~= nil and rr ~= nil and cc ~= nil then
      register_key_id(key_id(number))
      state.saved[number] = {
        state = status,
        chest = (rr > 0 or cc > 0) and { r = rr, c = cc } or nil,
      }
    end
  end
end

function M.save_line()
  local seeds = {}
  for seed in pairs(state.missions) do seeds[#seeds + 1] = seed end
  table.sort(seeds)
  local rows = {}
  for i = 1, #seeds do
    local seed = seeds[i]
    local m = state.missions[seed]
    local r, c = 0, 0
    if m.chest ~= nil then r, c = m.chest.r, m.chest.c end
    rows[#rows + 1] = string.format('%d:%s:%d,%d', seed, m.state or 'offered', r, c)
  end
  return 'missions=' .. table.concat(rows, ';')
end

function M.new_run()
  state.missions, state.saved, state.current, state.on_chest = {}, {}, nil, nil
end

return M
