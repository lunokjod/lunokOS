-- Surface missions: a deterministic giver, a chest placed in the plan and the key handed over in dialogue.

local kItems = require('items')
local kDiary = require('diary')
local kKin = require('kin')

local M = {}

-- The first walkable kind of script.zones for each room that can hold a giver.
local kGivers = {
  forest = 'farmer', forest_deep = 'farmer', village = 'farmer', farm = 'farmer', forest_stable = 'farmer',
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

-- **The stories of the missions**: each giver kind has its own little tales, drawn from the new item sprites.
-- A story asks for one item before the key (`needs_item`, consumed when the key changes hands), names the key
-- sprite and gives the chest's reward. The text is short because it rides in the reply of the mission option.
local kStories = {
  farmer = {
    {
      id = 'field_bell', title = 'The Field Bell', needs_item = 'bell_hand',
      key_sprite = 'item_key_iron', key_label = 'Chest key',
      ask = 'Something is eating the wheat at night. A hand bell would warn the field.',
      give = 'Ring it if the rats come back.',
      open = 'The field chest yields its harvest.',
      reward = { kind = 'item', id = 'wheat_sheaf' },
    },
    {
      id = 'dry_seed', title = 'The Dry Seed', needs_item = 'seed_pouch',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The west field wants sowing before the rain. Bring a dry seed pouch.',
      give = 'Sow it by the well when the frost lifts.',
      open = 'The seed chest smells of dry earth.',
      reward = { kind = 'item', id = 'salve' },
    },
    {
      id = 'old_scarecrow', title = 'The Old Scarecrow', needs_item = 'rope_coil',
      key_sprite = 'item_key_rusty', key_label = 'Chest key',
      ask = 'The scarecrow lost its post. Bring a coil of rope to tie it again.',
      give = 'At dusk the crows go quiet and the field stirs.',
      open = 'The scarecrow\'s purse was hidden in the chest.',
      reward = { kind = 'coins', min = 14, max = 22 },
    },
  },
  gardener = {
    {
      id = 'cloister_herbs', title = 'The Cloister Herbs', needs_item = 'herb_bundle',
      key_sprite = 'item_key_room', key_label = 'Chest key',
      ask = 'The beds want mint and sage. Bring me a bundle of herbs.',
      give = 'The kitchen will thank you before Sext.',
      open = 'The herb chest holds a sealed vial.',
      reward = { kind = 'item', id = 'elixir' },
    },
    {
      id = 'cold_water', title = 'The Cold Water', needs_item = 'water_flask',
      key_sprite = 'item_key_gold', key_label = 'Chest key',
      ask = 'The beds want watering. Bring me a full water flask.',
      give = 'The well is cold enough to wake the dead.',
      open = 'A tonic was wrapped in linen at the bottom.',
      reward = { kind = 'item', id = 'tonic' },
    },
  },
  monk = {
    {
      id = 'abbey_chronicle', title = 'The Abbey Chronicle', needs_item = 'candle_blessed',
      key_sprite = 'item_skeleton_key', key_label = 'Chest key',
      ask = 'The oldest page is missing from our chronicle. Bring a blessed candle for the vault.',
      give = 'The chronicle names a well that never dried.',
      open = 'The lost chronicle lies open on the velvet.',
      reward = { kind = 'item', id = 'book_chronicle' },
    },
    {
      id = 'chapel_bell', title = 'The Chapel Bell', needs_item = 'prayer_beads',
      key_sprite = 'item_key_gold', key_label = 'Chest key',
      ask = 'The chapel bell waits for the office. Bring me the prayer beads.',
      give = 'The office is kept at the eighth hour.',
      open = 'A vial of holy water rests among the candles.',
      reward = { kind = 'item', id = 'holy_water' },
    },
    {
      id = 'last_page', title = 'The Last Page', needs_item = 'incense_bundle',
      key_sprite = 'item_key_room', key_label = 'Chest key',
      ask = 'The ink dries on the last page. Bring incense for the copy room.',
      give = 'Keep to the wall on the stairs below.',
      open = 'A scroll of light is rolled in the chest.',
      reward = { kind = 'item', id = 'spell_scroll_light' },
    },
  },
  tavern_keeper = {
    {
      id = 'hooded_guest', title = 'The Hooded Guest',
      key_sprite = 'item_key_room', key_label = 'Chest key',
      give = 'The hooded guest paid for a room and never came down. His key is yours.',
      open = 'A goblet from the stranger lies inside.',
      remind = 'The door upstairs is still locked.',
      reward = { kind = 'item', id = 'goblet' },
    },
    {
      id = 'locked_room', title = 'The Locked Room',
      key_sprite = 'item_key_rusty', key_label = 'Chest key',
      give = "The key was never on the hook. Try the old chest for the stranger's things.",
      open = 'A flask of tonic still stands upright.',
      remind = 'The key is not on the hook, but the chest keeps hope.',
      reward = { kind = 'item', id = 'tonic' },
    },
  },
  merchant = {
    {
      id = 'lost_caravan', title = 'The Lost Caravan', needs_item = 'lamp_oil',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'My caravan lost lamp oil in the river mud. Bring a flask and I will make it worth your while.',
      give = 'The cart went down beyond the bridge.',
      open = 'Silver from the caravan lies in the chest.',
      reward = { kind = 'item', id = 'silver_ingot' },
    },
    {
      id = 'market_salt', title = 'The Market Salt', needs_item = 'salt_pouch',
      key_sprite = 'item_key_gold', key_label = 'Chest key',
      ask = 'The best salt never reached my stall. Bring a salt pouch and the key is yours.',
      give = 'The merchant keeps the best salt under the counter.',
      open = 'A cut gem was sewn into the lining.',
      reward = { kind = 'item', id = 'gem' },
    },
  },
  nobleman = {
    {
      id = 'vault_lamp', title = 'The Vault Lamp', needs_item = 'lamp_oil',
      key_sprite = 'item_key_gold', key_label = 'Chest key',
      ask = 'The vault is dark and the treasurer counts every coin twice. Bring lamp oil for the lamp.',
      give = 'One day a coin will buy a lamp for the vault.',
      open = 'The crown of the absent king rests on the velvet.',
      reward = { kind = 'item', id = 'crown' },
    },
    {
      id = 'kings_signet', title = "The King's Signet", needs_item = 'signet_ring',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The king rode north and left his seal behind. Bring the signet ring to the hall.',
      give = 'The watch keeps his chair warm and his cup empty.',
      open = "The treasurer pays only those who bring the king's mark.",
      remind = 'The king has not returned; his seal still opens the hall.',
      reward = { kind = 'coins', min = 20, max = 32 },
    },
  },
}

local kStoryById = {}
for _, list in pairs(kStories) do
  for i = 1, #list do kStoryById[list[i].id] = list[i] end
end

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

-- **The key says what it opens**: a quest key is neither eaten nor dropped, so the drawer showed no menu at all
-- when it was tapped (the owner: «no té menú quan faig un toc sobre la icona de la bossa»). It carries `use` and
-- the room of its chest, and `kItems.use` answers with the one sentence that says where it goes.
local function register_key_id(id, label, sprite, where)
  kItems.register(id, {
    label = label or 'Chest key', sprite = sprite or 'item_key_chest',
    type = 'quest', quest = true, use = 'quest', where = where, buy = 0, sell = 0,
  })
end

local function register_key(mission)
  register_key_id(mission.key_id, mission.key_label, mission.key_sprite, mission.target_name)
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
  return list[(hash(seed, 11) % #list) + 1]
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

function M.giver_kind(role)
  return kGivers[role]
end

function M.choose_story(kind, seed)
  local list = kStories[kind] or kStories.farmer
  return list[(hash(seed, 17) % #list) + 1]
end

function M.choose_reward(seed, story)
  local pick = story ~= nil and story.reward or nil
  if pick == nil then
    pick = kRewards[(hash(seed, 41) % #kRewards) + 1]
  end
  if pick.kind == 'coins' then
    local min = pick.min or 12
    local max = pick.max or 24
    local span = max - min + 1
    return { kind = 'coins', amount = min + (hash(seed, 43) % span) }
  end
  return { kind = 'item', id = pick.id }
end

-- **The mission the game generator asked for**: the requirements list of the run already placed the giver and
-- the chest room while the zones made their rooms, so the mission is read back from it.
local function from_requirements(world, seed)
  local reqs = (world ~= nil) and world.requirements or nil
  if reqs == nil then return nil end
  local giver_room, giver_kind, chest_room, story = nil, nil, nil, nil
  for i = 1, #reqs do
    local req = reqs[i]
    if req.kind == 'character' and req.room ~= nil then
      giver_room, giver_kind = req.room, req.giver_kind
    elseif req.kind == 'location' and req.as == 'chest' and req.room ~= nil then
      chest_room = req.room
    elseif req.kind == 'story' then
      story = req
    end
  end
  if giver_room == nil or chest_room == nil or story == nil or giver_kind == nil then return nil end
  local target = world.rooms[chest_room]
  if target == nil or world.rooms[giver_room] == nil then return nil end
  local mission = {
    seed = seed,
    id = 'm1',
    giver_room = giver_room,
    giver_kind = giver_kind,
    story = story.id,
    title = story.title,
    target_kind = 'chest',
    target_room = chest_room,
    target_name = room_name(target),
    needs_item = story.needs_item,
    key_id = key_id(seed),
    key_label = story.key_label or 'Chest key',
    key_sprite = story.key_sprite or 'item_key_chest',
    state = 'offered',
    reward = story.reward or M.choose_reward(seed, story),
    chest = nil,
  }
  register_key(mission)
  return mission
end

function M.generate(world, seed)
  if world == nil or world.rooms == nil or #world.rooms == 0 then return nil end
  local placed = from_requirements(world, seed)
  if placed ~= nil then return placed end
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
  local story = M.choose_story(giver.kind, seed)
  local mission = {
    seed = seed,
    id = 'm1',
    giver_room = giver.id,
    giver_kind = giver.kind,
    story = story.id,
    title = story.title,
    target_kind = 'chest',
    target_room = target.id,
    target_name = room_name(target.room),
    needs_item = story.needs_item,
    key_id = key_id(seed),
    key_label = story.key_label or 'Chest key',
    key_sprite = story.key_sprite or 'item_key_chest',
    state = 'offered',
    reward = M.choose_reward(seed, story),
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
  if (E.cell_wall_se ~= nil and E.cell_wall_se[idx] ~= nil) or
     (E.cell_wall_sw ~= nil and E.cell_wall_sw[idx] ~= nil) then return nil end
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

local function kind_of(kind)
  if kind == 'monk_fat' or kind == 'monk_old' then return 'monk' end
  return kind
end

function M.talks_at(kind, ctx)
  local m = active_mission()
  if m == nil or ctx == nil or ctx.room_id == nil then return false end
  if ctx.room_id ~= m.giver_room or kind_of(kind) ~= m.giver_kind or m.state == 'done' then return false end
  return true
end

-- **Whether the person has a mission to offer right now** (26/12/2026, the owner: *«una altra bombolla de text per
-- indicar els NPC que tenen una missió que oferir al jugador»*): the offer stands until the knight takes the key, and
-- it is the sign of `?` over the giver and not the `!` of any word (`enemy.bubble_symbol`).
function M.offers_at(kind, ctx)
  local m = active_mission()
  if m == nil or ctx == nil or ctx.room_id == nil then return false end
  return m.state == 'offered' and ctx.room_id == m.giver_room and kind_of(kind) == m.giver_kind
end

-- **The words of a mission carry variables** (26/12/2026, the owner: *«els textos han de tenir variables, per poder
-- canviar aquests detalls»*): `{room}` is the name of the room of the chest, `{giver}` the trade of who hands the key
-- and `{name}` the name of the person spoken to, filled by `kin.fill` without letting a brace reach the glass.
local function key_message(m)
  return 'The key opens the chest in the {room}.'
end

local function fill(text, m, obj)
  return kKin.fill(text, obj, { room = m.target_name, giver = tostring(m.giver_kind):gsub('_', ' ') })
end

function M.option(kind, ctx, obj)
  local m = active_mission()
  if m == nil or ctx == nil or ctx.room_id == nil then return nil end
  if ctx.room_id ~= m.giver_room or kind_of(kind) ~= m.giver_kind or m.state == 'done' then return nil end
  local story = kStoryById[m.story]
  local needs = m.needs_item
  local paid = m.state == 'given'
  local has_needs = paid or needs == nil or kItems.count(needs) > 0
  local has_key = kItems.count(m.key_id) > 0
  if m.state == 'offered' or (m.state == 'given' and not has_key) then
    local can_give = has_needs and kItems.space() > 0
    local text
    if not has_needs then
      text = string.format('Bring me %s first.', kItems.label(needs))
      if story ~= nil and story.ask ~= nil and m.needs_item == story.needs_item then
        text = text .. ' ' .. story.ask
      end
    elseif can_give then
      text = string.format('Take this key. %s', key_message(m))
      if story ~= nil and story.give ~= nil then text = text .. ' ' .. story.give end
    else
      text = 'Your drawer is full. Make room and come back for the key.'
    end
    return {
      label = has_key and 'Ask for the key again' or 'Ask for the chest key',
      mission_give = can_give and m.id or nil,
      next = { text = fill(text, m, obj), options = { { label = 'Farewell' } } },
    }
  end
  local text = key_message(m)
  if story ~= nil and story.remind ~= nil then text = text .. ' ' .. story.remind end
  return {
    label = 'Ask about the task',
    next = { text = fill(text, m, obj), options = { { label = 'Farewell' } } },
  }
end

function M.give(id, obj)
  local m = active_mission()
  if m == nil or m.id ~= id then return false, 'There is nothing to give.' end
  local has_key = kItems.count(m.key_id) > 0
  if m.state ~= 'offered' and not (m.state == 'given' and not has_key) then
    return false, 'There is nothing more to give.'
  end
  local paid = m.state == 'given'
  if not paid and m.needs_item ~= nil and kItems.count(m.needs_item) == 0 then
    return false, string.format('Bring me %s first.', kItems.label(m.needs_item))
  end
  local ok, said = kItems.give(m.key_id)
  if not ok then return false, said end
  if not paid and m.needs_item ~= nil then kItems.take(m.needs_item) end
  m.state = 'given'
  -- **The diary keeps the milestone** (26/12/2026): the key of a chest changes hands once, and the page of the day
  -- says whose chest it opens.
  kDiary.note(string.format('You were given the key of the chest of the %s.', m.target_name), 'key:' .. tostring(m.key_id))
  local story = kStoryById[m.story]
  local out = string.format('Take this key. %s', key_message(m))
  if story ~= nil and story.give ~= nil then out = out .. ' ' .. story.give end
  return true, fill(out, m, obj)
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
  local story = kStoryById[m.story]
  if kItems.count(m.key_id) == 0 then
    return true, (story ~= nil and story.locked) or 'The chest is locked. You need its key.'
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
  if story ~= nil and story.open ~= nil then said = said .. ' ' .. story.open end
  said = fill(said, m, nil)
  -- **And the chest of the mission in the page of the day**: what it held and where it was found.
  kDiary.note(string.format('You opened the chest of the %s: %s.', m.target_name, said:gsub('^The chest opens%. You find ', '')), 'chest:' .. tostring(m.key_id))
  ctx.cell_obj[idx] = nil
  m.state = 'done'
  m.chest = nil
  if ctx.combat ~= nil then
    if ctx.combat.item_at ~= nil then ctx.combat.item_at[idx] = nil end
    ctx.combat.build_serial = (ctx.combat.build_serial or 0) + 1
  end
  return true, said
end

local function apply_saved(m, saved)
  if saved == nil then return m end
  if saved.state == 'offered' or saved.state == 'given' or saved.state == 'done' then
    m.state = saved.state
  end
  if saved.chest ~= nil then m.chest = saved.chest end
  return m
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
    apply_saved(m, state.saved[seed])
    state.saved[seed] = nil
    state.missions[seed] = m
  end
  register_key(m)
  state.current = m
  return m
end

-- **The key carried down to the catacombs still names its chest** (26/12/2026): the save only keeps the seed,
-- so the world of the surface is asked for the mission and the key is registered with the room again.
function M.restore_key(world, seed)
  if world == nil or seed == nil or state.missions[seed] ~= nil then return nil end
  local saved = state.saved[seed]
  if saved == nil then return nil end
  local m = M.generate(world, seed)
  if m == nil then return nil end
  apply_saved(m, saved)
  state.saved[seed] = nil
  state.missions[seed] = m
  register_key(m)
  return m
end

function M.current()
  return state.current
end

-- **The item the giver asks for waits in its own room**: the floor pickup of the giver's room is that item,
-- so the player does not have to search a whole dungeon for the one story good that cannot be bought. Once the
-- story has taken it (`given`) the room lies no more of them: the good changed hands and a second one is a gift.
function M.item_for_room(room_id)
  local m = state.current
  if m == nil or m.state ~= 'offered' or room_id == nil then return nil end
  if m.needs_item ~= nil and m.giver_room == room_id then return m.needs_item end
  return nil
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
  local seeds, seen = {}, {}
  local function add(list)
    for seed in pairs(list) do
      if not seen[seed] then seen[seed] = true; seeds[#seeds + 1] = seed end
    end
  end
  add(state.missions)
  add(state.saved)
  table.sort(seeds)
  local rows = {}
  for i = 1, #seeds do
    local seed = seeds[i]
    local r, c = 0, 0
    local m = state.missions[seed]
    local status = 'offered'
    if m ~= nil then
      status = m.state or 'offered'
      if m.chest ~= nil then r, c = m.chest.r, m.chest.c end
    else
      local s = state.saved[seed]
      status = s.state or 'offered'
      if s.chest ~= nil then r, c = s.chest.r, s.chest.c end
    end
    rows[#rows + 1] = string.format('%d:%s:%d,%d', seed, status, r, c)
  end
  return 'missions=' .. table.concat(rows, ';')
end

function M.new_run()
  state.missions, state.saved, state.current, state.on_chest = {}, {}, nil, nil
end

return M
