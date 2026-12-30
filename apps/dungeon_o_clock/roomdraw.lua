-- **The record of a room** (30/12/2026, the owner: *«Les sales de les visions son reals i els personatges que hi
-- surten també»*): the run keeps a record of every room it has found (`levels`, in `levels.txt`) —its theme, its
-- size, its seed, its shape, its stair and the ones alive— and a vision of a room it has found is built again from
-- that record. It lives in a module of its own because the entry file of the app is at the edge of the 96 KB a
-- source may have (kSourceCap, docs/40).

local enemy_ai = require('enemy')

local M = {}

function M.key(seed, room)
  return tostring(seed) .. ':' .. tostring(room)
end

-- **The record of a room**: the one the file of the rooms keeps while it still matches the plan of the world, or a
-- new one made from the plan.
function M.matches(rec, pr, seed, room_id)
  return rec ~= nil and rec.seed == seed and rec.room == room_id and
         rec.w == pr.w and rec.h == pr.h and rec.theme == pr.role and rec.room_seed == pr.seed
end

function M.entry(levels, seed, room_id, pr)
  local key = M.key(seed, room_id)
  local rec = levels[key]
  if not M.matches(rec, pr, seed, room_id) then rec = nil end
  if rec == nil then
    rec = { seed = seed, room = room_id, theme = pr.role, w = pr.w, h = pr.h, room_seed = pr.seed,
            enemies = nil }
    levels[key] = rec
  end
  return key, rec
end

-- **The record of the room the knight is in**: its people and what lies on its floor, written when the run is saved.
function M.level(levels, seed, room, rooms, enemies, pickups)
  local room0 = rooms ~= nil and rooms[1] or nil
  if room == nil or room0 == nil then return end
  local key = M.key(seed, room)
  local rec = levels[key]
  if rec == nil then rec = {}; levels[key] = rec end
  rec.seed, rec.room, rec.theme = seed, room, room0.role
  rec.w, rec.h, rec.room_seed = room0.w, room0.h, room0.seed
  local es, hs = {}, {}
  for i = 1, #enemies do es[#es + 1] = enemy_ai.record(enemies[i]) end
  for i = 1, #pickups do hs[#hs + 1] = { r = pickups[i].r, c = pickups[i].c } end
  rec.enemies, rec.hearts = es, hs
end

return M
