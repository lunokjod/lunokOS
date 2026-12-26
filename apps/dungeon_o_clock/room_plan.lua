-- The room plan generators: one module per room type (`room_<type>.lua`), picked by the design of a specific
-- or secondary room and by the role of a fill theme or an underground floor. `plan` sizes the room and `accept`
-- answers the requirement the zone offers it.

local kMissions = require('missions')

local M = {}

local kTypes = {
  'clearing', 'kings_hall', 'dining_hall', 'great_library', 'old_library', 'guardroom', 'treasury',
  'chapel', 'royal_chapel', 'chamber', 'scriptorium', 'refectory', 'abbey_kitchen', 'abbey_church',
  'abbey_dorm', 'parterre', 'cloister', 'deep_catacomb', 'walled_garden', 'deep_wood',
  'crypt_hall', 'cellblock', 'tavern', 'prison', 'ruins', 'traps',
  'catacombs', 'corridor', 'village', 'farm', 'river', 'mountain',
  'shrine', 'alchemist', 'workshop', 'study', 'tower', 'dining',
  'kitchen', 'bedroom', 'barracks', 'forge', 'stable',
}

local kPlan = {}
for i = 1, #kTypes do
  local name = kTypes[i]
  kPlan[name] = require('room_' .. name)
end

-- The fallback for a theme without a generator of its own.
local function fill(room, E)
  local shape = E.rnd(5)
  if shape == 0 then
    room.w, room.h = 4 + E.rnd(3), 4 + E.rnd(3)
  elseif shape == 1 then
    room.w, room.h = 6 + E.rnd(3), 5 + E.rnd(4)
  elseif shape == 2 then
    room.w, room.h = 8 + E.rnd(3), 7 + E.rnd(3)
  elseif shape == 3 then
    room.w, room.h = 8 + E.rnd(4), 4 + E.rnd(2)
  else
    room.w, room.h = 4 + E.rnd(2), 8 + E.rnd(4)
  end
end

local function plan(room, E)
  local fn = (room.design ~= 'fill') and kPlan[room.design] or nil
  if fn == nil then fn = kPlan[room.role] end
  if fn == nil then fn = fill end
  fn(room, E)
  if E.delta ~= nil and E.delta ~= 0 then
    room.w = math.max(4, room.w + E.delta)
    room.h = math.max(4, room.h + E.delta)
  end
  return room
end

local function accept(room, req, E)
  if req == nil or req.room ~= nil then return false end
  E = E or {}
  if req.kind == 'character' then
    if kMissions.giver_kind(room.role) ~= req.giver_kind then return false end
    if E.start ~= nil and room.id == E.start then return false end
    room.story = { story = req.story, role = 'giver', giver_kind = req.giver_kind }
    req.room = room.id
    return true
  end
  if req.kind == 'location' and req.as == 'chest' then
    if room.role == 'corridor' then return false end
    if E.giver_room ~= nil and room.id == E.giver_room then return false end
    if (room.w or 0) * (room.h or 0) < (E.min_area or 0) then return false end
    room.story = { story = req.story, role = 'chest' }
    req.room = room.id
    return true
  end
  return false
end

M.plan = plan
M.accept = accept

return M
