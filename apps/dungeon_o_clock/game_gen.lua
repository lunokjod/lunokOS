-- The game generator: it builds the list of requirements of the run (stories, locations, characters and
-- objects), calls the generator of every zone with the params that concern it and joins the zones, the doors
-- between them and the corridors into the world plan.

local kRole = require('roles')
local kDifficulty = require('difficulty')
local kMissions = require('missions')
local kZoneGen = require('zone_gen')

local M = {}
local COLS, ROWS = 5, 5
local PLAN_ATTEMPTS = 32
local START_ROOM, EXIT_ROOM = 12, 5
M.catacomb_floors = 3

local next_seed = kZoneGen.next_seed
local make_rng = kZoneGen.make_rng

local function hash(seed, salt)
  local n = tonumber(seed) or 0
  local h = ((n % 2147483647) * 17 + (salt or 0) * 131) % 2147483647
  return (h * 1103515245 + 12345) % 2147483647
end

local function shuffle_pool(rnd)
  local list = {}
  for i = 1, #kRole.themes do list[i] = kRole.themes[i] end
  for i = #list, 2, -1 do
    local j = rnd(i) + 1
    list[i], list[j] = list[j], list[i]
  end
  return list
end

local function reserved_roles()
  local reserved = {}
  for _, entry in ipairs(kZoneGen.fixed_rooms()) do reserved[entry.role] = true end
  return reserved
end

-- The fill slots take the theme pool in room id order, skipping the roles a fixed room already holds.
local function assign_fill(themes, reserved)
  local out = {}
  local next_theme = 1
  for _, cell in ipairs(kZoneGen.fill_cells()) do
    while next_theme <= #themes and reserved[themes[next_theme]] do
      next_theme = next_theme + 1
    end
    local role = themes[next_theme] or 'corridor'
    next_theme = next_theme + 1
    out[cell.zone] = out[cell.zone] or {}
    out[cell.zone][cell.id] = role
  end
  return out
end

-- **The requirements of the run**: one story of a giver kind that some fixed room spawns, with the giver
-- character and its location in that zone, the chest location and the objects of the story.
function M.requirements(seed, level)
  local reqs = {}
  local candidates = {}
  for _, entry in ipairs(kZoneGen.fixed_rooms()) do
    local kind = kMissions.giver_kind(entry.role)
    if kind ~= nil then
      candidates[#candidates + 1] = { zone = entry.zone, role = entry.role, kind = kind }
    end
  end
  if #candidates == 0 then return reqs end
  local pick = candidates[(hash(seed, 11) % #candidates) + 1]
  local story = kMissions.choose_story(pick.kind, seed)
  local reward = kMissions.choose_reward(seed, story)
  reqs[#reqs + 1] = { kind = 'story', id = story.id, title = story.title, giver_kind = pick.kind,
                      needs_item = story.needs_item, key_sprite = story.key_sprite,
                      key_label = story.key_label, reward = reward, zone = pick.zone }
  reqs[#reqs + 1] = { kind = 'character', variant = 'npc_' .. pick.kind, giver_kind = pick.kind,
                      story = story.id, role = pick.role, zone = pick.zone }
  reqs[#reqs + 1] = { kind = 'location', as = 'giver', story = story.id, zone = pick.zone }
  reqs[#reqs + 1] = { kind = 'location', as = 'chest', story = story.id, zone = pick.zone }
  reqs[#reqs + 1] = { kind = 'object', as = 'needed', id = story.needs_item, story = story.id, zone = pick.zone }
  reqs[#reqs + 1] = { kind = 'object', as = 'key', sprite = story.key_sprite, label = story.key_label,
                      story = story.id, zone = pick.zone }
  reqs[#reqs + 1] = { kind = 'object', as = 'reward', reward = reward, story = story.id, zone = pick.zone }
  return reqs
end

local function requirements_for(reqs, zone_id)
  local out = {}
  for i = 1, #reqs do
    if reqs[i].zone == zone_id then out[#out + 1] = reqs[i] end
  end
  return out
end

local function zone_of_cells()
  local map = {}
  for _, zone_id in ipairs(kZoneGen.order) do
    for _, cell in ipairs(kZoneGen.cells(zone_id)) do
      map[(cell[2] - 1) * COLS + cell[1]] = zone_id
    end
  end
  return map
end

local function build_world(seed, delta, reqs)
  for i = 1, #reqs do
    reqs[i].room, reqs[i].giver_room, reqs[i].target_room = nil, nil, nil
  end
  local rnd = make_rng(seed)
  local themes = shuffle_pool(rnd)
  local fill_roles = assign_fill(themes, reserved_roles())
  local world = { seed = seed, plan_seed = seed, rooms = {}, rooms_built = 0, corridors = 0,
                  start = START_ROOM, exit = EXIT_ROOM, requirements = reqs }
  local zones = {}
  for _, zone_id in ipairs(kZoneGen.order) do
    local zone = kZoneGen.generate(zone_id, {
      seed = seed, delta = delta, fill_roles = fill_roles[zone_id] or {},
      requirements = requirements_for(reqs, zone_id), start = START_ROOM,
    })
    zones[zone_id] = zone
    for _, room in ipairs(zone.rooms) do
      world.rooms[room.id] = room
      if room.id > world.rooms_built then world.rooms_built = room.id end
    end
  end
  for i, zone_id in ipairs(kZoneGen.order) do
    kZoneGen.connect(zones[zone_id], world, make_rng(next_seed(seed + i * 7919)))
  end
  -- **The doors across the zones**: every pair of rooms the grid puts side by side is joined here, and one of
  -- them is always the door of the walled garden into the king's hall — the hall of the kings comes after the
  -- garden, and `check_plan` refuses a plan whose hall has no door to the garden.
  local link_rnd = make_rng(next_seed(seed + 4611))
  local zone_of = zone_of_cells()
  for gc = 1, COLS do
    for gr = ROWS - 1, 1, -1 do
      local a_id, b_id = (gr - 1) * COLS + gc, gr * COLS + gc
      if zone_of[a_id] ~= nil and zone_of[b_id] ~= nil and zone_of[a_id] ~= zone_of[b_id] then
        kZoneGen.door_v(world.rooms[a_id], world.rooms[b_id], link_rnd)
      end
    end
  end
  for gr = 1, ROWS do
    for gc = COLS - 1, 1, -1 do
      local a_id, b_id = (gr - 1) * COLS + gc, (gr - 1) * COLS + gc + 1
      if zone_of[a_id] ~= nil and zone_of[b_id] ~= nil and zone_of[a_id] ~= zone_of[b_id] then
        kZoneGen.door_h(world.rooms[a_id], world.rooms[b_id], link_rnd)
      end
    end
  end
  kZoneGen.middle_doors(world)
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

function M.make_world(the_seed, level)
  local value = kDifficulty.normalize(level or kDifficulty.plan())
  local delta = kDifficulty.profile(value).room_delta
  local reqs = M.requirements(the_seed)
  local seed = the_seed
  local world = nil
  for attempt = 1, PLAN_ATTEMPTS do
    world = build_world(seed, delta, reqs)
    local all, exit_reachable, two = kZoneGen.check_plan(world)
    world.seed, world.plan_seed, world.attempts = the_seed, seed, attempt
    world.difficulty = value
    world.all_reachable, world.exit_reachable, world.exit_two_ways = all, exit_reachable, two
    if all and exit_reachable and two then return world end
    seed = next_seed(seed)
  end
  return world
end

function M.make_catacombs(the_seed, level)
  local value = kDifficulty.normalize(level or kDifficulty.plan())
  local delta = kDifficulty.profile(value).room_delta
  local seed = the_seed
  local world = nil
  for attempt = 1, PLAN_ATTEMPTS do
    local w = kZoneGen.generate('catacombs_floor', { seed = seed, delta = delta })
    local all, exit_reachable, two = kZoneGen.check_plan(w)
    w.all_reachable, w.exit_reachable, w.exit_two_ways = all, exit_reachable, two
    w.seed, w.plan_seed, w.attempts = the_seed, seed, attempt
    w.difficulty = value
    if all and exit_reachable and two then return w end
    world = w
    seed = next_seed(seed)
  end
  return world
end

-- **The old library**: one hall under the great library, generated from its own seed, so its steps up and down
-- always open in the same room.
function M.make_old_library(the_seed, level)
  local value = kDifficulty.normalize(level or kDifficulty.plan())
  local delta = kDifficulty.profile(value).room_delta
  local w = kZoneGen.generate('old_library', { seed = the_seed, delta = delta })
  w.difficulty = value
  w.all_reachable, w.exit_reachable, w.exit_two_ways = true, true, true
  return w
end

function M.under_seed(seed, floor)
  local value = next_seed((seed + floor * 2654435761) % 4294967296)
  if value == 0 then value = 1 end
  return value
end

function M.zone_names()
  return table.concat(kZoneGen.order, ',')
end

return M
