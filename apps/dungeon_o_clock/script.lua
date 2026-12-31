local M = {}
local kDifficulty = require('difficulty')
local kItems = require('items')
local kDialogue = require('dialogue')
local kMissions = require('missions')
local kDiary = require('diary')
local kNames = require('names')
local kKin = require('kin')
local kGaol = require('gaol')
local kTravel = require('travel')
M.take_crossed = kTravel.take_crossed

-- **The gaol of the run**, reachable from the entry through this module (`script.gaol`).
M.gaol = kGaol

M.peaceful = {
  forest = true, forest_deep = true, garden = true, forest_stable = true,
  castle_garden = true, castle_stable = true, abbey_garden = true,
  abbey_scriptorium = true, abbey_refectory = true, abbey_kitchen = true,
  abbey_dorm = true, abbey_church = true,
  village = true, farm = true, tavern = true, library = true,
  castle = true, castle_chapel = true, castle_chamber = true, castle_treasury = true, castle_feast = true,
}

-- **Every NPC has hearts and attack strength**, townsfolk and NPC-monster alike: one record per kind holds
-- what it is and how it walks, and every variant is `npc_<kind>`. A monster is only an NPC with `monster = true`.
M.npcs = {}
local function add_npc(kind, info)
  info.kind = kind
  info.hp = info.hp or 2
  info.attack = info.attack or 1
  info.mobile = info.mobile ~= false
  info.armed = info.armed == true
  info.monster = info.monster == true
  M.npcs['npc_' .. kind] = info
  return info
end
local cast = {
  farmer = {}, farmwoman = {}, blacksmith = {}, merchant = {}, carpenter = {},
  tavern_keeper = {}, monk = {}, monk_fat = {}, monk_old = {}, nobleman = {}, gardener = {},
  town_guard = { hp = 3, armed = true }, castle_knight = { hp = 3, armed = true },
  horse = { animal = true }, sheep = { animal = true }, dog = { animal = true },
  cat = { animal = true }, prisoner = { mobile = false },
}
for kind, info in pairs(cast) do add_npc(kind, info) end
for _, k in ipairs({ 'monk_fat', 'monk_old' }) do M.npcs['npc_' .. k].kind = 'monk' end
local monster_npcs = {
  skeleton_unarmed = { hp = 1 }, skeleton_sword = { hp = 2 }, skeleton_axe = { hp = 3 },
  wolf = { hp = 1 }, boar = { hp = 2 }, giant_spider = { hp = 2 }, living_armor = { hp = 2 },
  gargoyle = { hp = 3 }, giant_rat = { hp = 1 }, wraith = { hp = 2 }, fallen_monk = { hp = 2 },
  cultist = { hp = 2 }, zombie = { hp = 2 }, ghoul = { hp = 2 }, giant_bat = { hp = 1 },
}
for kind, info in pairs(monster_npcs) do
  info.monster = true
  add_npc(kind, info)
end
local legacy_monster = {}
for kind in pairs(monster_npcs) do legacy_monster[kind] = 'npc_' .. kind end
function M.canonical_variant(variant)
  if type(variant) ~= 'string' then return variant end
  return legacy_monster[variant] or variant
end

-- **The eight hours of the office** (1 Matins .. 8 Compline) and what each kind of person does in each one:
-- `sleep` is out of sight, `stand` keeps its cell, `field` walks to the field the room marked, `home` to the
-- yard, `patrol` walks the route of the room and `wander` goes from cell to cell all over it.
M.schedules = {
  farmer = { 'sleep', 'stand', 'field', 'field', 'field', 'field', 'home', 'sleep' },
  farmwoman = { 'sleep', 'stand', 'field', 'field', 'field', 'field', 'home', 'sleep' },
  gardener = { 'sleep', 'stand', 'field', 'field', 'field', 'field', 'stand', 'sleep' },
  blacksmith = { 'sleep', 'stand', 'wander', 'stand', 'wander', 'stand', 'stand', 'sleep' },
  merchant = { 'sleep', 'wander', 'stand', 'wander', 'stand', 'wander', 'stand', 'sleep' },
  carpenter = { 'sleep', 'stand', 'wander', 'stand', 'stand', 'wander', 'stand', 'sleep' },
  tavern_keeper = { 'sleep', 'stand', 'stand', 'wander', 'stand', 'stand', 'wander', 'sleep' },
  monk = { 'pray', 'pray', 'work', 'work', 'eat', 'work', 'pray', 'rest' },
  nobleman = { 'sleep', 'stand', 'wander', 'stand', 'wander', 'stand', 'stand', 'sleep' },
  town_guard = { 'stand', 'stand', 'stand', 'stand', 'stand', 'stand', 'stand', 'stand' },
  castle_knight = { 'stand', 'stand', 'stand', 'stand', 'stand', 'stand', 'stand', 'stand' },
  horse = { 'home', 'stand', 'wander', 'wander', 'wander', 'wander', 'wander', 'home' },
  sheep = { 'home', 'wander', 'wander', 'wander', 'wander', 'wander', 'home', 'home' },
  dog = { 'wander', 'wander', 'wander', 'wander', 'wander', 'wander', 'wander', 'wander' },
  cat = { 'wander', 'wander', 'wander', 'wander', 'wander', 'wander', 'wander', 'wander' },
  prisoner = { 'stand', 'stand', 'stand', 'stand', 'stand', 'stand', 'stand', 'stand' },
}
local monster_route = { 'patrol', 'patrol', 'patrol', 'patrol', 'patrol', 'patrol', 'patrol', 'patrol' }
for variant, info in pairs(M.npcs) do
  if info.monster then M.schedules[info.kind] = monster_route end
end

-- **The hours an NPC-monster is out**: the bat only at night (Matins) and the wolf at dusk (Vespers).
M.visible_hours = {
  npc_giant_bat = { [1] = true },
  npc_wolf = { [7] = true },
}
function M.visible_at(variant, hour)
  local hours = M.visible_hours[M.canonical_variant(variant)]
  if hours == nil then return true end
  return hours[hour] == true
end

-- **Daylight for the paths**: Matins, Vespers and Compline are the dark hours; the rest are day.
function M.is_day(hour)
  return hour ~= nil and hour >= 2 and hour <= 6
end

M.hour_ctx = nil
M.notify = nil

-- **The abbey in each hour**: the church keeps the office, the scriptorium reads and copies, the refectory
-- lays and clears the tables, the kitchen cooks and washes, the dormitory makes the beds and sweeps, and the
-- cloister prays and works the beds. Each slot holds two acts so two monks of the same room do different things.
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
  -- **The library** keeps the reading: some read and copy at the tables, some shelve in the store, some pray at
  -- the lectern and some walk the aisle.
  library = {
    { 'read', 'shelve', 'pray' }, { 'copy', 'pray', 'shelve' }, { 'read', 'copy', 'shelve' },
    { 'pray', 'read', 'shelve' }, { 'shelve', 'read', 'pray' }, { 'copy', 'shelve', 'pray' },
    { 'read', 'copy', 'pray' }, { 'pray', 'shelve', 'read' },
  },
}

M.zones = {
  forest = { 'farmer', 'dog' },
  forest_deep = { 'farmer', 'dog' },
  garden = { 'gardener', 'town_guard', 'castle_knight', 'monk', 'farmwoman', 'dog', 'cat' },
  castle_garden = { 'gardener', 'nobleman', 'cat' },
  abbey_garden = { 'monk', 'gardener', 'sheep' },
  abbey_scriptorium = { 'monk', 'monk', 'monk' },
  abbey_refectory = { 'monk', 'monk_fat', 'monk' },
  abbey_kitchen = { 'monk', 'monk_fat', 'monk' },
  abbey_dorm = { 'monk', 'monk_old', 'monk' },
  abbey_church = { 'monk', 'monk_old', 'monk' },
  village = { 'farmer', 'farmwoman', 'merchant', 'blacksmith', 'carpenter',
              'tavern_keeper', 'town_guard', 'dog', 'cat' },
  tavern = { 'tavern_keeper', 'merchant', 'blacksmith', 'merchant', 'farmer', 'farmwoman',
             'carpenter', 'town_guard', 'monk', 'nobleman', 'dog', 'cat' },
  farm = { 'farmer', 'farmwoman', 'horse', 'sheep', 'dog', 'cat' },
  forest_stable = { 'farmer', 'farmwoman', 'horse', 'sheep', 'dog', 'cat' },
  castle_stable = { 'horse', 'dog', 'cat' },
  castle_chapel = { 'monk', 'nobleman' },
  library = { 'monk', 'monk_fat', 'monk_old', 'monk' },
  castle_chamber = { 'nobleman', 'town_guard' },
  castle_treasury = { 'merchant', 'castle_knight', 'nobleman' },
  castle_feast = { 'nobleman', 'castle_knight', 'tavern_keeper' },
  -- **The throne hall is the court**: the merchant before the throne and the soldiers in formation behind him
  -- (in the posts the layout marks), over the knights of the doors.
  castle = { 'nobleman', 'castle_knight', 'nobleman', 'castle_knight' },
}

-- **The people a room always holds first** and the crowd the inn keeps, over the two to four the size gives.
M.core = { tavern = { 'tavern_keeper', 'merchant', 'blacksmith' },
  -- **The palace garden** keeps its gardener, a knight of the palace, a monk and a dog; the soldiers stand at the
  -- doors, a pair for each one, in the posts the layout marks.
  garden = { 'gardener', 'castle_knight', 'monk', 'dog' },
  castle = { 'nobleman', 'castle_knight' } }
M.crowd = { tavern = 8, garden = 5, castle = 7 }

-- **The soldier who keeps the doors of a room**: the town watch by default, the king's knights in the throne hall.
M.guard_kind = { castle = 'castle_knight' }
-- **The guardians of a room** are the soldiers of its cast (not the sentries the layout posts at a door or in the
-- court): they keep their cell and, when the hour of the office turns, make one round of the room and come back.
M.guardians = { npc_town_guard = true, npc_castle_knight = true }

function M.is_peaceful(role)
  return M.peaceful[role] == true
end

function M.is_npc(variant)
  return M.npcs[M.canonical_variant(variant)] ~= nil
end

function M.is_monster_npc(variant)
  local info = M.npcs[M.canonical_variant(variant)]
  return info ~= nil and info.monster == true
end

function M.is_animal(variant)
  local key = M.canonical_variant(variant)
  local info = key ~= nil and M.npcs[key] or nil
  return info ~= nil and info.animal == true
end

function M.is_character(variant)
  return M.npcs[M.canonical_variant(variant)] ~= nil
end

function M.stats_for(variant)
  return M.npcs[M.canonical_variant(variant)] or { hp = 1, attack = 1 }
end

function M.can_walk(variant)
  local info = M.npcs[M.canonical_variant(variant)]
  return info ~= nil and info.mobile == true
end

function M.sprite_base(variant)
  local v = M.canonical_variant(variant)
  local info = M.npcs[v]
  if info ~= nil and info.monster then return info.kind end
  return v
end

-- **The friends and enemies of a character**: each list holds an NPC type (its `variant`), the player (`'player'`),
-- a concrete character table or its `'@id'` text. Neutral and pacifist NPCs always carry two empty lists.
M.PLAYER = 'player'

function M.is_neutral(e)
  if e == nil then return false end
  if e.neutral ~= nil then return e.neutral == true end
  return M.is_npc(e.variant) and not M.is_monster_npc(e.variant)
end

function M.is_armed(e)
  local variant = (type(e) == 'table') and e.variant or e
  local info = M.npcs[M.canonical_variant(variant)]
  return info ~= nil and info.armed == true
end

-- **The knight does not swing at the people of the world**: friendly and neutral characters are not targets.
function M.is_attackable(e)
  if e == nil or not e.alive then return false end
  if M.is_neutral(e) then return false end
  return M.is_character(e.variant)
end

-- **An NPC that is hit**: an unarmed one runs from the attacker; an armed one (or a monster) answers him.
function M.attacked(e, attacker)
  if e == nil or not e.alive then return end
  local by_player = attacker == nil or attacker == true or
    (type(attacker) == 'table' and attacker.player == true)
  if M.is_monster_npc(e.variant) or M.is_armed(e.variant) then
    local _, enemies = M.ensure_relations(e)
    local item = by_player and M.PLAYER or
      ((type(attacker) == 'table' and attacker.variant ~= nil) and attacker.variant or nil)
    if item ~= nil then
      local known = false
      for i = 1, #enemies do
        if enemies[i] == item then known = true break end
      end
      if not known then enemies[#enemies + 1] = item end
    end
    if by_player then M.raise_alarm(e) end
    return
  end
  e.fleeing = true
  e.flee_player = by_player or nil
  e.flee_from = (not by_player and type(attacker) == 'table') and attacker or nil
end

function M.set_relations(e, friends, enemies)
  if e == nil then return end
  e.friends, e.enemies = {}, {}
  if type(friends) == 'table' then
    for i = 1, #friends do e.friends[i] = friends[i] end
  end
  if type(enemies) == 'table' then
    for i = 1, #enemies do e.enemies[i] = enemies[i] end
  end
end

local function list_copy(list)
  local out = {}
  for i = 1, #list do out[i] = list[i] end
  return out
end

local function is_player(e)
  return e == M.PLAYER or (type(e) == 'table' and e.player == true)
end

local monster_list_cache = nil
local function monster_list()
  if monster_list_cache == nil then
    local list = {}
    for variant, info in pairs(M.npcs) do
      if info.monster then list[#list + 1] = variant end
    end
    table.sort(list)
    monster_list_cache = list
  end
  return monster_list_cache
end

local monster_enemies_cache = nil
local function monster_enemies()
  if monster_enemies_cache == nil then
    local list = { M.PLAYER }
    local names = {}
    for variant, info in pairs(M.npcs) do
      if not info.monster then names[#names + 1] = variant end
    end
    table.sort(names)
    for i = 1, #names do list[#list + 1] = names[i] end
    monster_enemies_cache = list
  end
  return monster_enemies_cache
end

-- **The enemies of the player**: every monster NPC, and nothing else by default.
function M.player_enemies()
  return list_copy(monster_list())
end

function M.default_relations(e)
  if is_player(e) then return {}, M.player_enemies() end
  local variant = M.canonical_variant((e ~= nil) and e.variant or nil)
  if variant == 'npc_dog' then return {}, { 'npc_cat' } end
  local info = variant ~= nil and M.npcs[variant] or nil
  if info ~= nil and info.armed then return {}, list_copy(monster_list()) end
  if info ~= nil and info.monster then return {}, list_copy(monster_enemies()) end
  return {}, {}
end

function M.ensure_relations(e)
  if e == nil then return {}, {} end
  local f, h = M.default_relations(e)
  if type(e.friends) ~= 'table' then e.friends = f end
  if type(e.enemies) ~= 'table' then e.enemies = h end
  return e.friends, e.enemies
end

function M.apply_relations(e, friends, enemies)
  if e == nil then return end
  if friends ~= nil or enemies ~= nil then
    M.set_relations(e, friends or {}, enemies or {})
  else
    local f, h = M.default_relations(e)
    M.set_relations(e, f, h)
  end
end

local function relation_match(list, target)
  if type(list) ~= 'table' then return false end
  for i = 1, #list do
    local item = list[i]
    if type(item) == 'string' then
      if type(target) == 'string' then
        if item == target or item == M.canonical_variant(target) then return true end
      elseif target ~= nil then
        if item == M.PLAYER and target.player == true then return true end
        if item == target.variant or item == M.canonical_variant(target.variant) then return true end
        local id = target.uid or target.id
        if id ~= nil and (item == id or item == '@' .. tostring(id)) then return true end
      end
    elseif type(item) == 'table' and item == target then
      return true
    end
  end
  return false
end

function M.is_friend(e, target)
  if is_player(e) then return false end
  local friends = M.ensure_relations(e)
  return relation_match(friends, target)
end

function M.is_enemy(e, target)
  if is_player(e) then return relation_match(M.player_enemies(), target) end
  local _, enemies = M.ensure_relations(e)
  return relation_match(enemies, target)
end

function M.relation_text(list)
  local out = {}
  if type(list) == 'table' then
    for i = 1, #list do
      local item = list[i]
      if type(item) == 'string' then
        out[#out + 1] = item
      elseif type(item) == 'table' then
        local id = item.uid or item.id
        if id ~= nil then out[#out + 1] = '@' .. tostring(id) end
      end
    end
  end
  return table.concat(out, '&')
end

function M.relation_list(text)
  local out = {}
  if type(text) ~= 'string' or text == '' then return out end
  for item in text:gmatch('[^&]+') do out[#out + 1] = M.canonical_variant(item) end
  return out
end

-- **Who of the room carries a name** (26/12/2026, the owner: *«Els NPC han de tenir noms propis. Quan es crea la
-- partida has de generar els noms per alguns NPC»*): the giver of the mission the room holds, the keepers of the
-- shops, and half of the townsfolk by a draw of the room that does not move. A monster has no name, and of the
-- animals only the dog and the cat have one: they are the pets a named person keeps (`kin.lua`) and «my dog» is a
-- bond that has to say a name.
function M.named(E, kind, made)
  local info = M.npcs['npc_' .. kind]
  if info == nil or info.monster then return false end
  if info.animal then return kind == 'dog' or kind == 'cat' end
  local mission = kMissions.current()
  if mission ~= nil and E.rec ~= nil and E.rec.room ~= nil and mission.giver_room == E.rec.room and
     mission.giver_kind == info.kind then
    return true
  end
  if kItems.shop(info.kind) ~= nil then return true end
  return (((tonumber(E.seed) or 0) + made * 7919) % 2) == 0
end

function M.spawn(E)
  local choices = M.zones[E.theme]
  if choices == nil or #choices == 0 then return 0 end
  local area = E.rw * E.rh
  local want = 2 + ((area >= 70) and 1 or 0) + ((area >= 120) and 1 or 0)
  if M.crowd[E.theme] ~= nil then want = M.crowd[E.theme] end
  local state = (E.seed + 0x9e3779b9) % 4294967296
  if state == 0 then state = 1 end
  local function prnd(n)
    state = (state * 1664525 + 1013904223) % 4294967296
    return (state // 65536) % n
  end
  local made, used, seq, taken = 0, {}, {}, {}
  local function add(name, r, c, dir)
    local idx = E.index_of(r, c)
    local variant = 'npc_' .. name
    local info = M.stats_for(variant)
    local e = {
      variant = variant, r = r, c = c, room = 1,
      hp = info.hp, max_hp = info.hp, attack = info.attack, dir = dir, action = 'idle', anim_frame = 0,
      draw_x = (c - r) * E.stepx, draw_y = (c + r - 2) * E.stepy,
      alive = true, alerted = false, neutral = true, visible = true, want_talk = false, mission_offer = false,
      friends = {}, enemies = {},
    }
    M.apply_relations(e)
    E.combat.at[idx] = e
    E.combat.enemies[#E.combat.enemies + 1] = e
    E.blocked[idx] = true
    local ok = E.path_exists()
    E.blocked[idx] = false
    if ok then
      e.slot = seq[variant] or 0
      seq[variant] = e.slot + 1
      made = made + 1
      used[name] = true
      -- **The name and the seat of the person** come from the draw of the room: the name goes with the record of the
      -- room, and the seat (`uid`) is what the bonds of `kin.lua` name each other by.
      local room = (E.rec ~= nil and E.rec.room) or 0
      e.uid = 'r' .. tostring(room) .. 'i' .. tostring(made)
      e.known = kDiary.knows(e)
      if M.named(E, name, made) then
        e.name = kNames.for_npc((tonumber(E.seed) or 0) * 31 + room * 977 + made * 131, name, taken)
        taken[e.name] = true
        -- **The surname of his house comes with the bonds of the room** (`kin.name_the_houses`): a brother and a sister
        -- share it and two houses of a room do not, so it is drawn once the family is known.
      end
    else
      E.combat.at[idx] = nil
      E.combat.enemies[#E.combat.enemies] = nil
    end
    return ok, e
  end
  -- **The guards of the doors**: a soldier on each side of every door, so the player walks into the room between
  -- them. The layout marks their posts in `E.areas.guards`; a post that brings its own `dir` looks where the
  -- layout says (the king's knights stand with their backs to the door, facing into the hall), the rest look at
  -- the way the door opens on. A sentry holds its post at every hour: it never takes a route of the room.
  local guards = (E.areas ~= nil) and E.areas.guards or nil
  if guards ~= nil then
    local guard = M.guard_kind[E.theme] or 'town_guard'
    for i = 1, #guards do
      local g = guards[i]
      local dir = g.dir
      if dir == nil then
        dir = 'ne'
        if g.dc == 1 then dir = 'se' elseif g.dc == -1 then dir = 'nw' elseif g.dr == 1 then dir = 'sw' end
      end
      local ok, e = add(guard, g.r, g.c, dir)
      if ok then e.sentry = true end
    end
  end
  -- **The court of the room**: the people the layout posts in `E.areas.court` — the merchant before the throne
  -- and the soldiers in formation behind him — each on its cell and looking the way the post says. They count
  -- as part of the crowd of the room.
  local court = (E.areas ~= nil) and E.areas.court or nil
  if court ~= nil then
    for i = 1, #court do
      local p = court[i]
      local placed, e = add(p.kind, p.r, p.c, p.dir or 'ne')
      if placed then
        -- **The court holds its formation**: a soldier the layout posts is a sentry of its cell, as the doors are.
        if e ~= nil and M.guardians[e.variant] then e.sentry = true end
        want = want - 1
      end
    end
    if want < 0 then want = 0 end
  end
  local cells = {}
  for r = E.oy + 1, E.oy + E.rh do
    for c = E.ox + 1, E.ox + E.rw do
      local idx = E.index_of(r, c)
      if E.floor_at[idx] ~= nil and not E.protected_cells[idx] and not E.blocked[idx] and
         E.portal_at[idx] == nil and E.combat.at[idx] == nil and E.cell_obj[idx] == nil and
         E.combat.pickup_at[idx] == nil and (E.landing == nil or not E.landing[idx]) and
         (E.cell_wall_se == nil or E.cell_wall_se[idx] == nil) and
         (E.cell_wall_sw == nil or E.cell_wall_sw[idx] == nil) then
        cells[#cells + 1] = { r = r, c = c, idx = idx }
      end
    end
  end
  -- **The freed prisoners live in the castle garden** (30/12/2026, the owner: *«Cada presoner alliberat es trobarà als
  -- jardins del castell»*): each man the gaol of the run keeps walks in the garden with the name he was given the
  -- hour he was set free; only the ones whose road has reached the garden are there.
  if E.theme == 'castle_garden' then
    local list = kGaol.at_garden and kGaol.at_garden() or {}
    local have = {}
    for i = 1, #E.combat.enemies do
      local e = E.combat.enemies[i]
      if e ~= nil and e.name ~= nil then have[e.name] = true end
    end
    local present = 0
    for i = 1, #list do
      if have[list[i].name] then
        present = present + 1
      elseif #cells > 0 then
        local cell = table.remove(cells, prnd(#cells) + 1)
        local ok, e = add('prisoner', cell.r, cell.c, 'se')
        if ok and e ~= nil then
          e.name, e.surname, e.freed = list[i].name, list[i].surname, true
          present = present + 1
        end
      end
    end
    -- **The crowd of the room gives way to the freed who are really there** (30/12/2026): a garden with no free
    -- cell keeps its crowd at the `want` of the theme.
    want = want - present
    if want < 0 then want = 0 end
  end
  local before = made
  for _ = 1, want * 5 do
    if made >= want + before or #cells == 0 then break end
    local cell = table.remove(cells, prnd(#cells) + 1)
    local name = nil
    local core = M.core[E.theme]
    if core ~= nil then
      for i = made - before + 1, #core do
        if M.can_walk('npc_' .. core[i]) then name = core[i]; break end
      end
    elseif made == before then
      for i = 1, #choices do
        if M.can_walk('npc_' .. choices[i]) then name = choices[i]; break end
      end
    end
    if name == nil then
      local start = prnd(#choices)
      name = choices[start + 1]
      for step = 0, #choices - 1 do
        local candidate = choices[(start + step) % #choices + 1]
        if not used[candidate] then name = candidate; break end
      end
    end
    add(name, cell.r, cell.c, 'se')
  end
  return made
end

-- **What a kind of person does in an hour of the office**, the name of its task.
function M.act(variant, hour, theme, e, roll)
  local v = M.canonical_variant(variant)
  local info = M.npcs[v]
  local name = info ~= nil and info.kind or v
  if name == 'monk' and theme ~= nil and M.monk_hours[theme] ~= nil then
    local tasks = M.monk_hours[theme][hour] or M.monk_hours[theme][1]
    if type(tasks) == 'table' then
      local slot = 1
      if e ~= nil then
        -- **The monks of a room split the acts**: each one takes the next act of the hour in the room's roll, so
        -- a library with three monks in it has one reading, one shelving and one at the lectern.
        slot = (((roll or 0) + (e.slot or 0)) % #tasks) + 1
      end
      return tasks[slot]
    end
    return tasks
  end
  local hours = M.schedules[name]
  return (hours ~= nil and hours[hour]) or 'stand'
end

-- **The visible pose of a monk at the end of its task**: praying at the altar, sitting at the table or
-- resting at the bed; the sprite only changes its action row when the walk has ended.
function M.pose(e)
  if e == nil or e.goal ~= nil or e.action ~= 'idle' then return nil end
  local info = M.npcs[M.canonical_variant(e.variant)]
  if info == nil or info.kind ~= 'monk' then return nil end
  local act = e.act
  if act == 'pray' or act == 'sing' or act == 'kneel' then return 'pray' end
  if act == 'eat' or act == 'read' or act == 'copy' then return 'sit' end
  if act == 'rest' then return 'sleep' end
  return nil
end

local function chosen_of_kind(variant, hour, ctx, e)
  if e ~= nil and ctx ~= nil and ctx.enemies ~= nil then
    local key, same, rank = M.canonical_variant(variant), 0, 0
    for i = 1, #ctx.enemies do
      local other = ctx.enemies[i]
      if other.alive ~= false and M.canonical_variant(other.variant) == key then
        same = same + 1
        if other.r < e.r or (other.r == e.r and other.c < e.c) then rank = rank + 1 end
      end
    end
    if same > 1 and rank ~= ((hour or 0) + (ctx.seed or 0)) % same then return false end
  end
  return true
end

function M.is_shopkeeper(variant)
  local info = M.npcs[M.canonical_variant(variant)]
  return info ~= nil and info.kind ~= nil and kItems.shop(info.kind) ~= nil
end

function M.talks_at(variant, hour, ctx, e)
  local info = M.npcs[M.canonical_variant(variant)]
  if info == nil or info.animal then return false end
  if not kMissions.talks_at(info.kind, ctx, e) and not kDialogue.talks_at(info.kind, hour, ctx) then
    return false
  end
  return chosen_of_kind(variant, hour, ctx, e)
end

function M.trades_at(variant, hour, ctx, e)
  if not M.is_shopkeeper(variant) then return false end
  return chosen_of_kind(variant, hour, ctx, e)
end

-- **The mission the person of the room has to offer**, for the sign over his head (`enemy.bubble_symbol`).
local function offers_at(variant, ctx, e)
  local info = M.npcs[M.canonical_variant(variant)]
  if info == nil or info.animal then return false end
  return kMissions.offers_at(info.kind, ctx, e)
end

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

-- A cell of the area the room marked, taken by a walk over its box so the same room always picks the same one.
-- The fifth field of an area is the set of substrings the tile name must hold, e.g. 'floor_crops floor_plowed'.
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

-- **The seat of a reader**: the stools the library marks beside its tables (`areas.seats`), taken the same way
-- as an area cell so the same room always seats the monk in the same stool.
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
        if not ctx.blocked[idx] and ctx.portal_at[idx] == nil and ctx.at[idx] == nil then
          cells[#cells + 1] = { r = r, c = c }
        end
      end
    end
  end
  if #cells == 0 then return nil end
  return cells[prnd(e, #cells, ctx.seed) + 1]
end

-- **The area a task walks to**, or nil when the room has no such place.
M.task_areas = {
  pray = 'altar', sing = 'altar', kneel = 'altar',
  read = 'table', copy = 'table', lay_table = 'table', serve = 'table', eat = 'table',
  shelve = 'shelf',
  cook = 'hearth', bake = 'hearth', chop = 'hearth',
  wash = 'wash', clean = 'wash',
  sweep = 'aisle', walk = 'aisle',
  rest = 'bed', make_bed = 'bed',
  work = 'field', garden = 'field',
}

-- **The task of the hour on a person**: what it walks to, what it walks round, or nothing at all.
function M.task(ctx, e, act)
  e.act, e.goal, e.wander = act, nil, nil
  -- **The sentry of a door stands**: its schedule is the room's, but the post is not left at any hour.
  if e.sentry then e.act = 'stand' return e.act end
  if act == 'field' or act == 'home' then
    -- **The sheep sleep in the pen**: what the yard is to the farmhands, the fenced court is to the flock.
    local key = act
    if act == 'home' and e.variant == 'npc_sheep' and ctx.areas ~= nil and ctx.areas.pen ~= nil then key = 'pen' end
    e.goal = area_cell(ctx, e, key)
    if e.goal == nil and key ~= act then e.goal = area_cell(ctx, e, act) end
    if e.goal == nil then e.act = 'stand' end
  elseif act == 'patrol' then
    if e.patrol ~= nil and #e.patrol > 0 then e.wander = 'patrol' else e.act = 'stand' end
  elseif act == 'wander' then
    e.wander = 'wander'
  elseif M.task_areas[act] ~= nil then
    local key = M.task_areas[act]
    if key == 'table' then e.goal = seat_cell(ctx, e) end
    if e.goal == nil then e.goal = area_cell(ctx, e, key) end
    if e.goal == nil then e.wander = 'wander' end
  end
  -- **Already there is arrived**: a person the hour finds on the cell of his task does not walk a turn to know it,
  -- and wears the sign of his talk at once.
  if e.goal ~= nil and e.goal.r == e.r and e.goal.c == e.c then e.goal = nil end
  return e.act
end

-- **A character holds its cell in `at` and does not block it**: `blocked` is the furniture and the walls, and the
-- knight crosses the people of the room (25/12/2026); the guide of the others is `at`, which no one steps over.
local function show(ctx, e, shown)
  e.visible = shown and true or false
  local idx = ctx.index_of(e.r, e.c)
  if not e.visible then
    if ctx.at[idx] == e then ctx.at[idx] = nil end
  elseif ctx.at[idx] == nil then
    ctx.at[idx] = e
  end
end

-- **The cell a character comes back to** (defined under the hour helpers, read when the hidden hours are over).
local free_near

-- **One round of the room**: the waypoints of the room and then the cell it left, walked once.
local function start_round(e)
  if e.patrol == nil or #e.patrol == 0 then return false end
  local route = {}
  for i = 1, #e.patrol do route[#route + 1] = { r = e.patrol[i].r, c = e.patrol[i].c } end
  route[#route + 1] = { r = e.r, c = e.c }
  e.round, e.patrol_i, e.wander, e.goal = route, 1, 'round', nil
  return true
end

-- **An hour of the office turned**: every character of the room takes its schedule and is out only in its
-- visible hours (the bat at night, the wolf at dusk). `turned` says the bell of the hour has rung, which is when a
-- guardian makes its round; a page built again in the same hour is not a turn.
function M.hour(ctx, hour, turned)
  if ctx ~= nil then ctx.hour = hour end
  M.hour_ctx = ctx
  for i = 1, #ctx.enemies do
    local e = ctx.enemies[i]
    if e.alive then
      local shown = M.visible_at(e.variant, hour)
      if e.respect_until ~= nil then shown = true end
      -- **The fugitive comes back**: two canonical hours after he went out of the room he is at the door he left
      -- by, and he is not seen before that.
      if e.gone_hour ~= nil then
        if e.freed == true or ((hour - e.gone_hour) % 8) < M.flee_hours then
          -- **The freed prisoner is gone for good** (30/12/2026): he does not come back to his cell two hours later.
          shown = false
        else
          local cell = free_near(ctx, e.r, e.c)
          if cell == nil then
            shown = false
          else
            e.gone_hour = nil
            e.r, e.c = cell.r, cell.c
          end
        end
      end
      local act = M.task(ctx, e, M.act(e.variant, hour, ctx.theme, e, i))
      if turned and act ~= 'sleep' and e.sentry ~= true and M.guardians[M.canonical_variant(e.variant)] then
        start_round(e)
      end
      show(ctx, e, shown and act ~= 'sleep')
      if e.respect_until == nil then
        -- **The named ones want to talk**: he who carries a name is a person of the run and has always a word for the
        -- knight; the rest speak at the hour their dialogue asks for (their trade).
        local available = (e.name ~= nil and e.name ~= '' and not M.is_animal(e.variant)) or
          M.talks_at(e.variant, hour, ctx, e) or M.trades_at(e.variant, hour, ctx, e)
        e.want_talk = (act ~= 'sleep') and available
        -- **A mission to offer has its own sign**: the keeper of the mission of the room says with a `?` that he has
        -- something to give, and not only that he has a word like anybody else (26/12/2026).
        e.mission_offer = (act ~= 'sleep') and e.want_talk == true and offers_at(e.variant, ctx, e) or false
      end
    end
  end
  if turned then kTravel.plan(ctx, hour) end
end

local function now_ms()
  if sys ~= nil and sys.time_ms ~= nil then return sys.time_ms() end
  return 0
end
M.respect_ms = 2 * 60 * 1000
M.respect_tiles = 4
-- **The hours a fugitive stays out of the room**: two of the canonical hours of the office (the eight of the ring, so
-- two turns of the bell), counted by the hour index and not by milliseconds, so the wait is the same however long
-- the game was left.
M.flee_hours = 2

-- **The door a fugitive runs for**: the nearest foot of a portal of his own room, or nothing when the room has none
-- the eyes can read (a test grid, a room whose doors are stairs).
local function exit_cell(ctx, e)
  local room_at, index_of = ctx.room_at, ctx.index_of
  if ctx.portal_at == nil or room_at == nil or index_of == nil then return nil end
  local room = room_at[index_of(e.r, e.c)]
  local best, bestd = nil, nil
  for _, p in pairs(ctx.portal_at) do
    if p.foot_r ~= nil and p.foot_c ~= nil then
      local idx = index_of(p.foot_r, p.foot_c)
      if room_at[idx] == room then
        local d = math.abs(p.foot_r - e.r) + math.abs(p.foot_c - e.c)
        if bestd == nil or d < bestd then best, bestd = { r = p.foot_r, c = p.foot_c }, d end
      end
    end
  end
  return best
end

-- **Out of the room**: the fugitive that reaches the door is gone — hidden, holding no cell, and back when two
-- canonical hours have turned. He leaves from the nearest free cell of the door, not from the landing of the door
-- itself: a record of a room keeps the cell of a character only when it is an ordinary one.
local function leave_room(ctx, e)
  e.fleeing, e.flee_player, e.flee_from = false, nil, nil
  show(ctx, e, false)
  local cell = free_near(ctx, e.r, e.c)
  if cell ~= nil then e.r, e.c = cell.r, cell.c end
  e.gone_hour = (ctx ~= nil and ctx.hour) or 0
end

-- **The cell a character comes back to**: the nearest free, unprotected cell of his room to the door he left by.
free_near = function(ctx, r0, c0)
  local floor_at, blocked, index_of = ctx.floor_at, ctx.blocked, ctx.index_of
  if floor_at == nil or blocked == nil or index_of == nil or ctx.rows == nil then return nil end
  local room = ctx.room_at ~= nil and ctx.room_at[index_of(r0, c0)] or nil
  local best, bestd = nil, nil
  for r = math.max(1, r0 - 7), math.min(ctx.rows, r0 + 7) do
    for c = math.max(1, c0 - 7), math.min(ctx.cols, c0 + 7) do
      local idx = index_of(r, c)
      if floor_at[idx] ~= nil and not blocked[idx] and
         not (ctx.protected_cells ~= nil and ctx.protected_cells[idx]) and
         (ctx.portal_at == nil or ctx.portal_at[idx] == nil) and
         (ctx.at == nil or ctx.at[idx] == nil) and
         (room == nil or ctx.room_at[idx] == room) and
         not (ctx.player_r == r and ctx.player_c == c) then
        local d = math.abs(r - r0) + math.abs(c - c0)
        if bestd == nil or d < bestd then best, bestd = { r = r, c = c }, d end
      end
    end
  end
  return best
end

-- **A soldier struck by the knight raises the room**: the flag is gathered by the turn of the room
-- (`M.propagate_alarm`), which makes every armed one of that room take the knight for an enemy, so they all come
-- for him and not only the one that was hit.
function M.raise_alarm(e)
  if e ~= nil and M.is_armed(e.variant) and not M.is_monster_npc(e.variant) then e.alarm = true end
end

-- **The soldiers of the room take up the quarrel**: one of them struck by the knight and every armed one of the room
-- has him for an enemy.
function M.propagate_alarm(ctx)
  local room_at, index_of = ctx.room_at, ctx.index_of
  if ctx.enemies == nil or room_at == nil or index_of == nil then return end
  local proom = nil
  for i = 1, #ctx.enemies do
    local e = ctx.enemies[i]
    if e.alarm and e.r ~= nil and e.c ~= nil then
      proom = room_at[index_of(e.r, e.c)]
      break
    end
  end
  if proom == nil then return end
  for i = 1, #ctx.enemies do
    local o = ctx.enemies[i]
    if o.alive and o.r ~= nil and o.c ~= nil and not M.is_monster_npc(o.variant) and
       M.is_armed(o.variant) and room_at[index_of(o.r, o.c)] == proom then
      local _, enemies = M.ensure_relations(o)
      local known = false
      for j = 1, #enemies do
        if enemies[j] == M.PLAYER then known = true break end
      end
      if not known then enemies[#enemies + 1] = M.PLAYER end
      o.alarm, o.alerted = nil, true
    end
  end
  for i = 1, #ctx.enemies do ctx.enemies[i].alarm = nil end
end

local function sees_within(ctx, e, pr, pc, range)
  local index_of, room_at, floor_at, blocked = ctx.index_of, ctx.room_at, ctx.floor_at, ctx.blocked
  if index_of == nil or room_at == nil or floor_at == nil or blocked == nil then return false end
  local er, ec = e.r, e.c
  local proom = room_at[index_of(er, ec)]
  if proom == nil or room_at[index_of(pr, pc)] ~= proom then return false end
  local dr, dc = pr - er, pc - ec
  local adr, adc = math.abs(dr), math.abs(dc)
  if adr + adc > range then return false end
  if adr + adc <= 1 then return true end
  local steps = math.max(adr, adc)
  for i = 1, steps - 1 do
    local r = math.floor(er + dr * i / steps + 0.5)
    local c = math.floor(ec + dc * i / steps + 0.5)
    local ci = index_of(r, c)
    if floor_at[ci] == nil or blocked[ci] or room_at[ci] ~= proom then return false end
  end
  return true
end

-- **Whether a neutral NPC gives way to the knight**: within four tiles with a line of sight, unless it is fleeing or has the knight as an enemy.
function M.pauses_for_respect(ctx, e, pr, pc)
  if e == nil or M.is_monster_npc(e.variant) then return false end
  if e.fleeing or M.is_enemy(e, M.PLAYER) then return false end
  if e.respect_until ~= nil and now_ms() < e.respect_until then return true end
  if pr == nil or pc == nil then return false end
  return sees_within(ctx, e, pr, pc, M.respect_tiles)
end

-- **A person with a name always has a word** (26/12/2026, the owner: *«no he trobat a ningú que volgués parlar. Fes
-- que els NPC amb nom vulguin parlar amb el jugador»*): the hour of the office and the trade of the room decide what
-- a person says, and the name is what says that he says anything at all, so a knight who walks up to Aldric can
-- always talk to him.
local function talk_available(ctx, e)
  if ctx == nil or ctx.hour == nil then return false end
  if e ~= nil and e.name ~= nil and e.name ~= '' and not M.is_animal(e.variant) then return true end
  return M.talks_at(e.variant, ctx.hour, ctx, e) or M.trades_at(e.variant, ctx.hour, ctx, e)
end

local function sees_corpse(ctx, e, c)
  local dr, dc = c.r - e.r, c.c - e.c
  local adr, adc = math.abs(dr), math.abs(dc)
  if adr + adc <= 1 then return true end
  if (adr > 3 or adc > 3) and adr + adc > 4 then return false end
  local steps = math.max(adr, adc)
  local proom = ctx.room_at[ctx.index_of(e.r, e.c)]
  if proom == nil or ctx.room_at[ctx.index_of(c.r, c.c)] ~= proom then return false end
  for i = 1, steps - 1 do
    local r = math.floor(e.r + dr * i / steps + 0.5)
    local c2 = math.floor(e.c + dc * i / steps + 0.5)
    local idx = ctx.index_of(r, c2)
    if ctx.floor_at[idx] == nil or ctx.blocked[idx] or ctx.room_at[idx] ~= proom then return false end
  end
  return true
end

-- **The respect of a fallen friend**: a friendly NPC stops before a friendly corpse for two minutes, with `:-(`
-- above the head. The bubble and the timer are cleared when the moment ends.
-- **`changed` and `spots`**: `spots` says that something on the ground changed (a pickup taken, a chest opened) and
-- that the ground must be drawn again; a bubble or a pose of a character is not a spot of the ground.
function M.respect_tick(ctx, now)
  now = now or now_ms()
  local changed = kItems.collect(ctx)
  local spots = changed
  local mission_changed, mission_said = kMissions.tick(ctx)
  if mission_changed then changed, spots = true, true end
  if mission_said ~= nil and M.notify ~= nil then M.notify(mission_said) end
  if kGaol.tick(ctx, now) then changed, spots = true, true end
  for i = 1, #ctx.enemies do
    local e = ctx.enemies[i]
    if e.respect_dirty then e.respect_dirty, changed = nil, true end
    if e.respect_until ~= nil then
      if not e.alive or now >= e.respect_until then
        e.respect_until, e.bubble_text = nil, nil
        e.want_talk = talk_available(ctx, e)
        e.mission_offer = e.want_talk == true and offers_at(e.variant, ctx, e) or false
        changed = true
      elseif e.bubble_text == ':-(' then
        e.want_talk = true
      end
    end
  end
  return changed, spots
end

local function flee_step(ctx, e, tr, tc)
  local best, bestd = nil, nil
  local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
  local room = ctx.room_at and ctx.room_at[ctx.index_of(e.r, e.c)]
  for i = 1, 4 do
    local nr, nc = e.r + dirs[i][1], e.c + dirs[i][2]
    if ctx.is_floor(nr, nc) then
      local idx = ctx.index_of(nr, nc)
      local free = not ctx.blocked[idx] and
        (ctx.portal_at == nil or ctx.portal_at[idx] == nil) and
        not (ctx.protected_cells ~= nil and ctx.protected_cells[idx]) and
        (ctx.at == nil or ctx.at[idx] == nil) and
        (ctx.room_at == nil or ctx.room_at[idx] == room) and
        not (ctx.player_r == nr and ctx.player_c == nc)
      if free then
        local d = math.abs(nr - tr) + math.abs(nc - tc)
        if bestd == nil or d > bestd then
          best, bestd = { r = nr, c = nc }, d
        end
      end
    end
  end
  if best ~= nil then return best.r, best.c end
  return nil
end

-- **A friendly walker keeps the pace of the page**: a step and then a pause, because the ink of the walk and the
-- reading of the finger share the same SPI bus (eink + touch: either draw or read the digit, never both).
local function friendly_pace(ctx, e)
  if ctx.friendly_pause == nil or ctx.friendly_pause <= 0 then return false end
  if e.fleeing or M.is_monster_npc(e.variant) then return false end
  return not M.is_enemy(e, M.PLAYER)
end

function M.step(ctx, e, step)
  if e.visible == false then return nil end
  local now = now_ms()
  local pace = friendly_pace(ctx, e)
  if pace and e.rest_ms ~= nil and now < e.rest_ms then return nil end
  if not M.is_monster_npc(e.variant) then
    if e.fleeing then
      -- **Out of the room**: the way out is the nearest door of his room; reached it he is gone, hidden, and two
      -- canonical hours turn before he is seen again (`M.hour`). Without a door in reach he only runs from the blow.
      local door = exit_cell(ctx, e)
      if door ~= nil then
        if e.r == door.r and e.c == door.c then
          leave_room(ctx, e)
          return nil
        end
        local nr, nc = step(ctx, e, door.r, door.c)
        if nr ~= nil then
          if ctx.player_r ~= nil and nr == ctx.player_r and nc == ctx.player_c then return nil end
          return nr, nc
        end
      end
      local tr, tc = nil, nil
      if e.flee_player then
        tr, tc = ctx.player_r, ctx.player_c
      elseif e.flee_from ~= nil and e.flee_from.alive then
        tr, tc = e.flee_from.r, e.flee_from.c
      end
      if tr == nil then
        e.fleeing, e.flee_player, e.flee_from = false, nil, nil
      elseif math.abs(e.r - tr) + math.abs(e.c - tc) >= 7 then
        e.fleeing, e.flee_player, e.flee_from = false, nil, nil
      else
        local nr, nc = flee_step(ctx, e, tr, tc)
        if nr ~= nil then return nr, nc end
        return nil
      end
    end
    if e.respect_until ~= nil then
      if now < e.respect_until then
        if e.bubble_text == ':-(' then e.want_talk = true end
        return nil
      end
      e.respect_until, e.bubble_text = nil, nil
      e.want_talk = talk_available(ctx, e)
    end
    if M.pauses_for_respect(ctx, e, ctx.player_r, ctx.player_c) then return nil end
    if e.travel_room ~= nil then
      local door, bestd = nil, nil
      for _, p in pairs(ctx.portal_at or {}) do
        if p.kind == 'door' and p.to_room == e.travel_room and p.r ~= nil and p.c ~= nil then
          local d = math.abs(p.r - e.r) + math.abs(p.c - e.c)
          if bestd == nil or d < bestd then door, bestd = p, d end
        end
      end
      if door == nil then
        e.travel_room = nil
        if e.wander == 'travel' then e.wander = nil end
      elseif e.r == door.r and e.c == door.c then
        if kTravel.move_to_room(ctx, e, e.travel_room) then
          e.bubble_text, e.want_talk, e.mission_offer = nil, false, false
          show(ctx, e, false)
          return nil
        end
        e.travel_room = nil
        if e.wander == 'travel' then e.wander = nil end
      else
        local nr, nc = step(ctx, e, door.r, door.c)
        if nr ~= nil then
          if ctx.player_r ~= nil and nr == ctx.player_r and nc == ctx.player_c then return nil end
          return nr, nc
        end
        e.travel_room = nil
        if e.wander == 'travel' then e.wander = nil end
      end
    end
    -- **The hunt of the knight**: an armed one that has him for an enemy goes for him even without a line of sight —
    -- the blow and the alarm have said where he is.
    if M.is_armed(e.variant) and M.is_enemy(e, M.PLAYER) and ctx.player_r ~= nil and ctx.player_c ~= nil then
      local nr, nc = step(ctx, e, ctx.player_r, ctx.player_c)
      if nr ~= nil and not (nr == ctx.player_r and nc == ctx.player_c) then return nr, nc end
    end
    local corpse, best = nil, nil
    for i = 1, #ctx.enemies do
      local c = ctx.enemies[i]
      if c ~= e and not c.alive and not M.is_monster_npc(c.variant) and
         not M.is_enemy(e, c) and sees_corpse(ctx, e, c) then
        local d = math.abs(c.r - e.r) + math.abs(c.c - e.c)
        if best == nil or d < best then corpse, best = c, d end
      end
    end
    if corpse ~= nil then
      if best <= 1 then
        e.respect_until = now + M.respect_ms
        e.want_talk = true
        e.bubble_text = ':-('
        e.respect_dirty = true
        return nil
      end
      if not e.sentry then
        local nr, nc = step(ctx, e, corpse.r, corpse.c)
        if nr ~= nil then return nr, nc end
      end
    end
  end
  local goal = e.goal
  local nr, nc = nil, nil
  if goal ~= nil then
    if e.r == goal.r and e.c == goal.c then
      e.goal = nil
    else
      nr, nc = step(ctx, e, goal.r, goal.c)
      if nr == nil then e.goal = nil end
    end
  elseif e.wander == 'round' then
    -- **The round of a guardian**: the waypoints of the room and then its own cell, once; there it stands again.
    local list = e.round
    local at = e.patrol_i or 1
    while list ~= nil and at <= #list and e.r == list[at].r and e.c == list[at].c do at = at + 1 end
    if list == nil or at > #list then
      e.wander, e.round, e.patrol_i = nil, nil, nil
    else
      local wp = list[at]
      nr, nc = step(ctx, e, wp.r, wp.c)
      -- A waypoint it cannot reach (a body in the aisle, a shut door) is skipped: the round is never a stuck guard.
      if nr == nil then e.patrol_i = at + 1 else e.patrol_i = at end
    end
  elseif e.wander == 'patrol' then
    if e.patrol ~= nil and #e.patrol > 0 then
      local at = e.patrol_i or 1
      nr, nc = step(ctx, e, e.patrol[at].r, e.patrol[at].c)
      if nr == nil then
        at = (at % #e.patrol) + 1
        e.patrol_i = at
        nr, nc = step(ctx, e, e.patrol[at].r, e.patrol[at].c)
      end
    end
  elseif e.wander == 'wander' then
    local cell = wander_cell(ctx, e)
    if cell ~= nil then nr, nc = step(ctx, e, cell.r, cell.c) end
  end
  if nr == nil then return nil end
  if ctx.player_r ~= nil and nr == ctx.player_r and nc == ctx.player_c then return nil end
  if pace then e.rest_ms = now + ctx.friendly_pause end
  return nr, nc
end


-- **How many monsters the room wants**: the normal count is the base and the difficulty shifts it with its own floor
-- and ceiling; the peaceful zones stay empty.
function M.enemy_wanted(role, id, w, h, level)
  if M.is_peaceful(role) then return 0 end
  local profile = kDifficulty.profile(level)
  if profile.enemy_cap <= 0 then return 0 end
  local base
  if role == 'corridor' then
    base = (w * h >= 30) and 2 or 1
  else
    base = 1 + math.floor((w * h) / 90)
    if role == 'castle' or role == 'catacombs' then base = base + 1 end
    if base < 2 then base = 2 end
    if base > 3 then base = 3 end
  end
  local want = base + profile.enemy_delta
  local low = (role == 'corridor') and 1 or profile.enemy_min
  if want < low then want = low end
  if want > profile.enemy_cap then want = profile.enemy_cap end
  return want
end

-- The pool of a pack is the one `ZONE_MONSTERS` of `tools/dungeon_new_tiles.py` builds into it.
local monsters = {
  forest = { 'npc_wolf', 'npc_boar', 'npc_giant_spider' },
  castle = { 'npc_living_armor', 'npc_gargoyle', 'npc_giant_rat' },
  abbey = { 'npc_wraith', 'npc_fallen_monk', 'npc_cultist' },
  catacombs = { 'npc_skeleton_unarmed', 'npc_skeleton_sword', 'npc_skeleton_axe',
                'npc_zombie', 'npc_ghoul', 'npc_giant_bat' },
  throne = { 'npc_living_armor', 'npc_gargoyle', 'npc_cultist' },
  feast = { 'npc_giant_rat', 'npc_ghoul', 'npc_cultist' },
  kitchen = { 'npc_giant_rat', 'npc_ghoul', 'npc_giant_bat' },
  barracks = { 'npc_living_armor', 'npc_giant_rat', 'npc_cultist' },
  stable = { 'npc_giant_rat', 'npc_giant_spider', 'npc_boar' },
  alchemy = { 'npc_cultist', 'npc_wraith', 'npc_ghoul' },
  dorm = { 'npc_ghoul', 'npc_zombie', 'npc_giant_bat' },
  courtyard = { 'npc_giant_spider', 'npc_giant_rat', 'npc_boar' },
}

-- **Which pack draws a room**: twelve packs, and the theme picks the one that has the furniture of that room. The rest
-- of the rooms keep the pack of the area they are in.
local packs = {
  forest = 'forest', forest_deep = 'forest',
  garden = 'courtyard', castle_garden = 'courtyard', abbey_garden = 'abbey',
  abbey_scriptorium = 'abbey', abbey_refectory = 'abbey', abbey_kitchen = 'abbey',
  abbey_dorm = 'abbey', abbey_church = 'abbey',
  village = 'courtyard', farm = 'courtyard', river = 'courtyard', mountain = 'courtyard',
  castle = 'throne', castle_chapel = 'throne', castle_treasury = 'throne', chapel = 'throne',
  shrine = 'throne',
  castle_feast = 'feast', dining = 'feast', tavern = 'feast',
  kitchen = 'kitchen', forge = 'kitchen',
  castle_guard = 'barracks', barracks = 'barracks', armory = 'barracks', workshop = 'barracks',
  tower = 'barracks',
  castle_stable = 'stable', forest_stable = 'stable',
  castle_chamber = 'dorm', bedroom = 'dorm',
  alchemist = 'alchemy', study = 'alchemy', library = 'alchemy',
  -- The old library is the abbey's ruin of a scriptorium, and it keeps the fallen monks and wraiths of that pack.
  old_library = 'abbey',
}

-- `has` says whether the board carries that pack; a board without the card plays the four packs of the app, so a
-- room of the throne hall falls back to the pack of its area.
function M.pack(theme, area, has)
  local want = packs[theme]
  if want ~= nil and has ~= nil and not has(want) then want = nil end
  return want or area or 'catacombs'
end

function M.patrol_route(ctx, theme, seed, slot)
  local oy, ox, rw, rh = ctx.oy, ctx.ox, ctx.rw, ctx.rh
  local floor_at, room_at, blocked = ctx.floor_at, ctx.room_at, ctx.blocked
  local protected_cells, portal_at, index_of = ctx.protected_cells, ctx.portal_at, ctx.index_of
  local cells = {}
  for r = oy + 1, oy + rh do
    for c = ox + 1, ox + rw do
      local idx = index_of(r, c)
      if floor_at[idx] ~= nil and room_at[idx] == 1 and not blocked[idx] and
         not protected_cells[idx] and portal_at[idx] == nil then
        cells[#cells + 1] = { r = r, c = c, idx = idx }
      end
    end
  end
  if #cells < 2 then return nil end
  local state = (seed + slot * 2654435761) % 4294967296
  if state == 0 then state = 1 end
  local function prnd(n)
    state = (state * 1664525 + 1013904223) % 4294967296
    return (state // 65536) % n
  end
  local function dist2(a, b)
    local dr, dc = a.r - b.r, a.c - b.c
    return dr * dr + dc * dc
  end
  local route, chosen = {}, {}
  local first = cells[prnd(#cells) + 1]
  route[1], chosen[first.idx] = first, true
  local want = (theme == 'corridor') and (2 + prnd(2)) or (3 + prnd(3))
  if want > #cells then want = #cells end
  while #route < want do
    local pick, best = nil, -1
    local function consider(cell)
      if chosen[cell.idx] then return end
      local near = 1e9
      for i = 1, #route do
        local d = dist2(cell, route[i])
        if d < near then near = d end
      end
      if near > best then pick, best = cell, near end
    end
    for _ = 1, math.min(#cells, 24) do consider(cells[prnd(#cells) + 1]) end
    if pick == nil then
      for i = 1, #cells do consider(cells[i]) end
    end
    if pick == nil then break end
    chosen[pick.idx] = true
    route[#route + 1] = pick
  end
  return route
end

local function assign_patrol(E)
  local rec, combat = E.rec, E.combat
  local patrol_kind = nil
  if rec.theme == 'corridor' then
    patrol_kind = 'corridor'
  elseif rec.w * rec.h >= 56 or M.is_peaceful(rec.theme) then
    patrol_kind = 'large'
  end
  if patrol_kind == nil then return end
  local patrol_env = { oy = E.oy, ox = E.ox, rw = E.rw, rh = E.rh, floor_at = E.floor_at,
    room_at = E.room_at, blocked = E.blocked, protected_cells = E.protected_cells,
    portal_at = E.portal_at, index_of = E.index_of }
  for i = 1, #combat.enemies do
    local e = combat.enemies[i]
    if e.alive and not e.sentry and (not e.neutral or M.can_walk(e.variant)) then
      e.patrol = M.patrol_route(patrol_env, patrol_kind, rec.room_seed, i)
      e.patrol_i = 1
    end
  end
end


function M.populate(E)
  local rec, combat = E.rec, E.combat
  local oy, ox, rw, rh = E.oy, E.ox, E.rw, E.rh
  local index_of, floor_at, blocked = E.index_of, E.floor_at, E.blocked
  local protected_cells, portal_at, cell_obj = E.protected_cells, E.portal_at, E.cell_obj
  local at = combat.at
  local jail = {}
  if E.areas ~= nil and E.areas.prison_cells ~= nil then
    for i = 1, #E.areas.prison_cells do
      local jc = E.areas.prison_cells[i]
      jail[E.index_of(jc.r, jc.c)] = { r = jc.r, c = jc.c }
    end
  end
  local function admit_record(s, i)
    if s == nil then return nil end
    local r, c = tonumber(s.r), tonumber(s.c)
    if r == nil or c == nil or r < oy + 1 or r > oy + rh or c < ox + 1 or c > ox + rw then return nil end
    local idx = index_of(r, c)
    local free = floor_at[idx] ~= nil and not blocked[idx] and not protected_cells[idx]
    if not ((free or jail[idx] ~= nil) and portal_at[idx] == nil and at[idx] == nil and
            combat.pickup_at[idx] == nil) then return nil end
    local variant = M.canonical_variant(s.variant)
    local neutral = M.is_npc(variant) and not M.is_monster_npc(variant)
    if not neutral and not M.is_character(variant) then variant = 'npc_skeleton_unarmed' end
    local info = M.stats_for(variant)
    local hp = tonumber(s.hp) or info.hp
    local max_hp = info.hp
    local alive = s.alive ~= false
    local e = {
      variant = variant, r = r, c = c, room = 1,
      hp = alive and hp or 0, max_hp = max_hp, attack = info.attack, dir = 'se',
      action = alive and 'idle' or 'death', anim_frame = alive and 0 or 2,
      draw_x = (c - r) * 64, draw_y = (c + r - 2) * 32,
      alive = alive, alerted = false, neutral = neutral, visible = s.visible ~= false,
      want_talk = s.want_talk == true, slain = s.slain == true, name = s.name, surname = s.surname,
      mission_offer = false,
      uid = 'r' .. tostring((rec ~= nil and rec.room) or 0) .. 'i' .. tostring(i),
    }
    e.known = kDiary.knows(e)
    M.apply_relations(e, s.friends, s.enemies)
    combat.enemies[#combat.enemies + 1] = e
    if alive and e.visible ~= false then
      at[idx] = e
      local was_blocked = blocked[idx]
      blocked[idx] = true
      local ok = E.path_exists()
      blocked[idx] = was_blocked
      if not ok then
        at[idx] = nil
        combat.enemies[#combat.enemies] = nil
        return nil
      end
    end
    return e
  end
  if rec.enemies ~= nil then
    for i = 1, #rec.enemies do admit_record(rec.enemies[i], i) end
  elseif not M.is_peaceful(rec.theme) then
    local variants = monsters[E.zone or 'catacombs'] or monsters.catacombs
    local cells = {}
    for r = oy + 1, oy + rh do
      for c = ox + 1, ox + rw do
        local idx = index_of(r, c)
        if floor_at[idx] ~= nil and not protected_cells[idx] and not blocked[idx] and
           at[idx] == nil and cell_obj[idx] == nil and combat.pickup_at[idx] == nil and
           (E.landing == nil or not E.landing[idx]) then
          cells[#cells + 1] = { r = r, c = c, idx = idx }
        end
      end
    end
    local want = M.enemy_wanted(rec.theme, rec.room, rec.w, rec.h, E.difficulty)
    local made = 0
    for _ = 1, want * 5 do
      if made >= want or #cells == 0 then break end
      local cell = table.remove(cells, E.rnd(#cells) + 1)
      local variant = variants[E.rnd(#variants) + 1]
      local info = M.stats_for(variant)
      local e = {
        variant = variant, r = cell.r, c = cell.c, room = 1,
        hp = info.hp, max_hp = info.hp, attack = info.attack, dir = 'se', action = 'idle', anim_frame = 0,
        draw_x = (cell.c - cell.r) * 64, draw_y = (cell.c + cell.r - 2) * 32,
        alive = true, alerted = false, neutral = false, visible = true, want_talk = false, mission_offer = false,
      }
      M.apply_relations(e)
      at[cell.idx] = e
      combat.enemies[#combat.enemies + 1] = e
      blocked[cell.idx] = true
      local ok = E.path_exists()
      blocked[cell.idx] = false
      if ok then
        made = made + 1
      else
        at[cell.idx] = nil
        combat.enemies[#combat.enemies] = nil
      end
    end
    local jails = E.areas ~= nil and E.areas.prison_cells or nil
    if jails ~= nil and #jails > 0 then
      for i = 1, #jails do
        local cell = jails[i]
        local idx = index_of(cell.r, cell.c)
        if at[idx] == nil then
          local info = M.stats_for('npc_prisoner')
          local e = {
            variant = 'npc_prisoner', r = cell.r, c = cell.c, room = 1,
            hp = info.hp, max_hp = info.hp, attack = info.attack, dir = 'se', action = 'idle', anim_frame = 0,
            draw_x = (cell.c - cell.r) * 64, draw_y = (cell.c + cell.r - 2) * 32,
            alive = true, alerted = false, neutral = true, visible = true, want_talk = false, mission_offer = false,
          }
          M.apply_relations(e)
          at[idx] = e
          combat.enemies[#combat.enemies + 1] = e
          blocked[idx] = true
        end
      end
    elseif E.under or rec.theme == 'prison' then
      local want_p = (rec.theme == 'prison') and (1 + E.rnd(2)) or 1
      local made_p = 0
      for _ = 1, want_p * 5 do
        if made_p >= want_p or #cells == 0 then break end
        local cell = table.remove(cells, E.rnd(#cells) + 1)
        local info = M.stats_for('npc_prisoner')
        local e = {
          variant = 'npc_prisoner', r = cell.r, c = cell.c, room = 1,
          hp = info.hp, max_hp = info.hp, attack = info.attack, dir = 'se', action = 'idle', anim_frame = 0,
          draw_x = (cell.c - cell.r) * 64, draw_y = (cell.c + cell.r - 2) * 32,
          alive = true, alerted = false, neutral = true, visible = true, want_talk = false, mission_offer = false,
        }
        M.apply_relations(e)
        at[cell.idx] = e
        combat.enemies[#combat.enemies + 1] = e
        blocked[cell.idx] = true
        local ok = E.path_exists()
        blocked[cell.idx] = false
        if ok then
          made_p = made_p + 1
        else
          at[cell.idx] = nil
          combat.enemies[#combat.enemies] = nil
        end
      end
    end
  end
  -- **The soldiers of the neighbours come to the conflict** (31/12/2026): the armed men of the rooms behind the
  -- doors leave their records and stand in the landing of the door that opens here.
  local arrivals = kTravel.incoming(E)
  for i = 1, #arrivals do
    local a = arrivals[i]
    local e = admit_record(a.rec, 1000 + i)
    if e ~= nil then
      local from = a.from
      for j = 1, #from do
        if from[j] == a.original then table.remove(from, j); break end
      end
    end
  end
  assign_patrol(E)
end

function M.spawn_npcs(E)
  if E.rec.enemies == nil and M.spawn(E) > 0 then assign_patrol(E) end
  kGaol.mark(E)
  -- **The bonds of the room** are drawn on every load: the record keeps the names and the relations, not the words
  -- of a bond, and the draw is the same one (`kin.apply`).
  kKin.apply(E)
  kItems.populate(E, kMissions.item_for_room(E.rec ~= nil and E.rec.room or nil))
  kMissions.place_chest(E)
end

-- **The social panel**: kept here, with the rest of the cast, so the app needs no extra Lua file added after it was
-- installed. The signposts of the clearing and their information bubbles are gone (26/12/2026).
M.social = {}
do
  local social = M.social
  local kMargin, kMini, kGap = 16, 224, 8
  local kScale = 4
  local probe = (app ~= nil and app.args ~= nil) and
    tostring(app.args.path or ''):find('probe', 1, true) ~= nil
  local function note(line)
    if probe then console.print('[dungeon_o_clock] ' .. line) end
  end
  function social.look(obj)
    if obj == nil then return nil, nil end
    local name = tostring(obj.variant or ''):match('^npc_(.+)$') or tostring(obj.variant or '?')
    local title = kDialogue.title(name)
    if title ~= nil then return title, kDialogue.say(name) or '' end
    return (name:gsub('_', ' ')), kDialogue.say(name) or 'Nothing to say just now.'
  end
  local panel, panel_obj, node, pending, swallow = nil, nil, nil, nil, false
  local shop_kind = nil
  local buttons = {}
  local function text_w(s)
    local w = ui.text_width and ui.text_width(s, kScale)
    return w or (#s * 24)
  end
  local function wrap(text, maxw, maxlines)
    local out = {}
    for para in (text .. '\n'):gmatch('(.-)\n') do
      local line = ''
      for word in para:gmatch('%S+') do
        local trial = (line == '') and word or (line .. ' ' .. word)
        if text_w(trial) <= maxw then
          line = trial
        else
          if line ~= '' then out[#out + 1] = line end
          line = word
          if #out >= maxlines then return out end
        end
      end
      if line ~= '' then out[#out + 1] = line end
      if #out >= maxlines then break end
    end
    return out
  end
  local pad, gap, btn_h = 6, 8, 83 -- 83 px = 9 mm, the size a finger may touch (docs/93).
  -- **The card of the person** (26/12/2026, the owner: *«s'ha de mostrar una imatge del interlocutor... a l'esquerra a
  -- dalt, al costat el nom i a la línia seguent la professió»*): a medium close-up of the kind of person —16 greys, a
  -- picture of `/res/npc_<kind>.png` when the app carries one— at the left of the head of the panel, the name at
  -- scale 4 beside it and the trade under the name at scale 3, which is the secondary line of the interface
  -- (docs/93). The size is the one the mockup asks for: 96 x 128 px (10.4 x 13.9 mm) of a person of 88 px.
  local kPhotoW, kPhotoH = 96, 128
  function social.paint(canvas)
    local w, h = social.w, social.h
    if w == nil or h == nil then return end
    canvas:clear(15)
    canvas:rect(0, 0, w, 2, 0)
    canvas:rect(0, h - 2, w, 2, 0)
    canvas:rect(0, 0, 2, h, 0)
    canvas:rect(w - 2, 0, 2, h, 0)
    local l4 = social.l4 or 28
    if social.photo ~= nil then
      canvas:image(pad, pad, social.photo, kPhotoW, kPhotoH, nil, true)
    else
      -- **The box of a person without a picture**: an empty frame with the same measure, so the card reads the same.
      canvas:rect(pad, pad, kPhotoW, 2, 0)
      canvas:rect(pad, pad + kPhotoH - 2, kPhotoW, 2, 0)
      canvas:rect(pad, pad, 2, kPhotoH, 0)
      canvas:rect(pad + kPhotoW - 2, pad, 2, kPhotoH, 0)
    end
    local tx = pad + kPhotoW + 10
    canvas:text(tx, pad + 2, social.name or '', kScale, 0)
    canvas:text(tx, pad + l4 + 4, social.trade or '', 3, 0)
    local lines = social.lines or {}
    local top = pad + kPhotoH + gap
    for i = 1, #lines do
      canvas:text(pad, top + (i - 1) * l4, lines[i], kScale, 0)
    end
  end
  local function hide_panel()
    if panel ~= nil then panel:place(0, 4096) end
    for i = 1, #buttons do
      buttons[i].focusable = false
      buttons[i]:place(0, 4096)
    end
  end
  local function release_panel()
    for i = 1, #buttons do buttons[i]:release() end
    buttons = {}
    if panel ~= nil then
      panel:release()
      panel = nil
    end
  end
  local function place_buttons(opts)
    if #buttons == 0 then return end
    local x0, y0 = kMargin, social.y0
    local by = y0 + social.h - pad - #opts * btn_h - (#opts - 1) * gap
    for i = 1, #buttons do
      local b = buttons[i]
      if i <= #opts then
        b:resize(social.w - 2 * pad, btn_h)
        b.title = opts[i].label or ''
        b.focusable = true
        b.framed = true
        b.background = 15
        b.border = 0
        b:place(x0 + pad, by + (i - 1) * (btn_h + gap))
      else
        b.title = ''
        b.focusable = false
        b.framed = false
        b.background = 15
        b.border = 15
        b:place(0, 4096)
      end
      b:invalidate()
    end
  end
  local function show_node(title, text)
    local opts = (node ~= nil and node.options) or {}
    local l4 = social.l4 or 28
    local maxlines = social.max_lines or math.floor((social.h - 2 * pad - kPhotoH - gap) / l4)
    if maxlines < 1 then maxlines = 1 end
    if node ~= nil and social.screen_h ~= nil then
      -- **The sheet sizes to the node in front** (31/12/2026): its keys and its whole text, up to the height of the
      -- screen; a mission reply of several lines is shown whole instead of cut at the third line.
      local n = #opts
      local keys = (n > 0) and (n * btn_h + (n - 1) * gap) or 0
      local base = pad + kPhotoH + gap + gap + keys + pad
      maxlines = math.floor((social.screen_h - kMargin - base) / l4)
      if maxlines < 1 then maxlines = 1 end
      local lines = wrap(text, social.w - 2 * pad, maxlines)
      social.h = base + #lines * l4
      social.h = social.h - (social.h % 2)
      social.y0 = social.screen_h - kMargin - social.h
      if panel ~= nil then
        local caps_now = panel:caps()
        if caps_now ~= nil and (caps_now.width ~= social.w or caps_now.height ~= social.h) then
          panel:resize(social.w, social.h)
        end
        panel:place(kMargin, social.y0)
      end
      social.title, social.text, social.lines = title, text, lines
    else
      local lines = wrap(text, social.w - 2 * pad, maxlines)
      social.title, social.text, social.lines = title, text, lines
    end
    social.max_lines = maxlines
    place_buttons(opts)
    if panel ~= nil then panel:invalidate() end
  end
  local function measure(root)
    local m = { lines = 1, opts = 0 }
    local seen = {}
    local function walk(n)
      if n == nil or seen[n] then return end
      seen[n] = true
      local lines = wrap(n.text or '', social.w - 2 * pad, 3)
      if #lines > m.lines then m.lines = #lines end
      local opts = n.options or {}
      if #opts > m.opts then m.opts = #opts end
      for i = 1, #opts do
        if opts[i].next ~= nil then walk(opts[i].next) end
      end
    end
    walk(root)
    return m
  end
  function social.is_open()
    return panel_obj ~= nil
  end
  function social.take_tap(x, y)
    if swallow then
      swallow = false
      return true
    end
    if panel_obj ~= nil and social.w ~= nil and social.h ~= nil and x ~= nil and y ~= nil and
       x >= kMargin and x < kMargin + social.w and y >= social.y0 and y < social.y0 + social.h then
      return true
    end
    return false
  end
  function social.open(obj)
    if obj ~= nil and obj.variant ~= nil and M.is_animal(obj.variant) then return end
    local title, text = social.look(obj)
    if title == nil then return end
    -- **The voice of a person** (26/12/2026, the owner: *«the phrases of the NPCs of the Dungeon o'Clock are very
    -- repetitive, everybody speaks the same way»*): his name and his seat give a number of his own, and the number
    -- chooses the way he introduces himself, the words of the hour and the sentence of his bond. The same person
    -- says the same thing every time, and two people of the same trade do not.
    local voice = (obj ~= nil and obj.name ~= nil and obj.name ~= '') and kDialogue.voice(obj.name, obj.uid) or nil
    -- **The person presents himself the first time** (26/12/2026): the name is learned with the words, the diary
    -- writes who was met, and from then on the name is read over his head when the knight comes near.
    local met = kDiary.learn(obj)
    local presented = nil
    if met and obj ~= nil and obj.name ~= nil then
      local words = tostring(obj.variant or ''):match('^npc_(.+)$') or 'stranger'
      words = words:gsub('_', ' ')
      local said = kDialogue.present(obj.name, words, voice)
      -- **The presentation waits for the first line of the hour** (28/12/2026): put in `text` here, `text = node.text`
      -- below put the words of the hour on top of it and nobody ever introduced himself.
      presented = tostring(said or ('I am ' .. tostring(obj.name) .. ', the ' .. words .. '.')) .. ' '
      kDiary.note('You met ' .. tostring(obj.name) .. ' the ' .. words .. '.', 'met:' .. tostring(obj.uid))
    end
    local kind = obj.variant ~= nil and tostring(obj.variant):match('^npc_(.+)$') or nil
    local base = kind ~= nil and kDialogue.root(kind, M.hour_ctx, voice) or nil
    local mission_opt = kind ~= nil and kMissions.option(kind, M.hour_ctx, obj) or nil
    local gaol_opt = kind ~= nil and kGaol.option(kind, M.hour_ctx, obj) or nil
    local shop = kind ~= nil and kItems.shop(kind) ~= nil
    shop_kind = nil
    -- **The diary keeps who was worth talking to** (26/12/2026): the giver of the mission and the keepers of the
    -- shops, once a day and not every greeting.
    if (mission_opt ~= nil or shop) and kind ~= nil then
      local who = (obj ~= nil and obj.name ~= nil) and (obj.name .. ' the ') or 'the '
      kDiary.note('You spoke with ' .. who .. tostring(kind):gsub('_', ' ') .. '.', 'talk:' .. kind)
    end
    node = base
    if base ~= nil or mission_opt ~= nil or shop then
      local given = (base ~= nil and base.options) or {}
      local options = {}
      local last = #given
      local farewell = nil
      if last > 0 and given[last].next == nil then
        farewell, last = given[last], last - 1
      end
      for i = 1, last do options[#options + 1] = given[i] end
      if base == nil and kind ~= nil then
        local news = kDialogue.news_option(kind, M.hour_ctx, voice)
        if news ~= nil then options[#options + 1] = news end
      end
      if mission_opt ~= nil then options[#options + 1] = mission_opt end
      if gaol_opt ~= nil then options[#options + 1] = gaol_opt end
      if shop then
        options[#options + 1] = { label = 'Buy', shop = 'buy' }
        options[#options + 1] = { label = 'Sell', shop = 'sell' }
        shop_kind = kind
      end
      if farewell ~= nil then options[#options + 1] = farewell end
      node = { text = (base ~= nil and base.text) or kDialogue.say(kind, voice) or text, options = options }
    end
    -- **A named person without an entry of the hour** still opens the conversation: the greeting of his trade (or a
    -- plain good day) and the way out, so nobody stays without a word for want of a dialogue line.
    if node == nil and obj ~= nil and obj.name ~= nil then
      local options = {}
      local news = kind ~= nil and kDialogue.news_option(kind, M.hour_ctx, voice) or nil
      if news ~= nil then options[#options + 1] = news end
      options[#options + 1] = { label = 'Farewell' }
      node = { text = (kind ~= nil and kDialogue.say(kind, voice)) or kDialogue.hello(voice), options = options }
    end
    if node ~= nil then text = node.text or text end
    if presented ~= nil then
      text = presented .. tostring(text or '')
      if node ~= nil then node.text = text end
    end
    -- **The words of the person**: the variables of the text (`{name}`, `{kind}`, `{bond}`) and the sentence of his
    -- bond, which is what a knight hears of the web of the room (26/12/2026).
    text = kKin.fill(text, obj)
    -- **The bond he speaks of**: he may carry two (his dog and his family) and not every conversation is about them —
    -- the hour of the day decides, so a person is not a man who only talks of his brother.
    local kinline = nil
    if obj ~= nil and obj.kin ~= nil and #obj.kin > 0 then
      local hour = (M.hour_ctx ~= nil and M.hour_ctx.hour) or 0
      local pick = (voice or 1) + hour * 131
      if (pick % 3) ~= 0 then
        kinline = kKin.sentence(obj.kin[(pick % #obj.kin) + 1], pick)
      end
    end
    if kinline ~= nil and text ~= nil and node ~= nil then
      node.text = text .. ' ' .. kinline
      text = node.text
    end
    pending, swallow = nil, false
    panel_obj = obj
    -- **The card of the person**: his name when the knight has heard it (the trade otherwise), the trade under it and
    -- the picture of the kind of person that the app carries in `/res/npc_<kind>.png` (`monk_fat` and `monk_old` are
    -- a monk). A kind without a picture keeps the empty frame of the card.
    local words = kind ~= nil and tostring(kind):gsub('_', ' ') or nil
    local trade = title or words or ''
    local named = obj ~= nil and obj.name ~= nil and obj.name ~= ''
    -- **The card of the person says the whole name** (26/12/2026): the first name and the surname of his house.
    social.name = named and kNames.full_name(obj, trade) or trade
    social.trade = named and trade or ''
    social.photo = nil
    -- **The picture of the kind**: its own `npc_<kind>.png`, and the monk of the house while the fat and the old
    -- monk have no drawing of their own (`monk_fat` and `monk_old` are monks to the dialogue).
    local shot = kind
    if shot == 'monk_fat' or shot == 'monk_old' then shot = 'monk' end
    if kind ~= nil and fs ~= nil and fs.stat ~= nil then
      for _, name in ipairs({ tostring(kind), tostring(shot) }) do
        local path = '/res/npc_' .. name .. '.png'
        if social.photo == nil and fs.stat(path) ~= nil then social.photo = path end
      end
    end
    note('social card ' .. tostring(social.name) .. ' / ' .. tostring(social.trade) .. ' / ' ..
      tostring(social.photo or 'none'))
    local caps = ui.caps()
    local W = (caps ~= nil and caps.width) or 540
    local H = (caps ~= nil and caps.height) or 892
    social.screen_h = H
    local l4 = ui.line_height(kScale) or 28
    social.l4 = l4
    if node ~= nil then
      social.w = W - 2 * kMargin
      social.w = social.w - (social.w % 2)
      local m = measure(node)
      if shop_kind ~= nil and m.lines < 2 then m.lines = 2 end
      social.max_lines, social.max_opts = m.lines, m.opts
      -- **The card is part of the height** of the sheet: the picture and the gap that follows it before the text.
      social.h = pad + kPhotoH + gap + m.lines * l4 + gap + m.opts * btn_h + (m.opts - 1) * gap + pad
    else
      social.w = W - 2 * kMargin - kMini - kGap
      if social.w < 120 then social.w = W - 2 * kMargin end
      social.w = social.w - (social.w % 2)
      social.h = 6 * l4
      social.max_opts = 0
      social.max_lines = math.floor((social.h - 2 * pad - l4) / l4)
      if social.max_lines < 1 then social.max_lines = 1 end
    end
    social.h = social.h - (social.h % 2)
    social.y0 = H - kMargin - social.h
    if panel ~= nil then
      local caps_now = panel:caps()
      if caps_now == nil then
        panel = nil
      elseif caps_now.width ~= social.w or caps_now.height ~= social.h then
        panel:resize(social.w, social.h)
      end
    end
    if panel == nil then
      panel = ui.control(social.w, social.h)
      if panel ~= nil then
        panel.focusable = false
        panel.on_draw = function(canvas) social.paint(canvas) end
      end
    end
    if panel == nil then
      panel_obj = nil
      note('social panel missing')
      return
    end
    panel:place(kMargin, social.y0)
    if node ~= nil and social.max_opts > 0 then
      while #buttons < social.max_opts do
        local b = ui.button(social.w - 2 * pad, btn_h)
        if b == nil then break end
        local idx = #buttons + 1
        b.scale = kScale
        b.on_click = function()
          if pending == nil then pending, swallow = idx, true end
        end
        buttons[#buttons + 1] = b
      end
    end
    show_node(title, text)
    note('social open ' .. title)
    note('social say ' .. tostring(text))
    note('social options ' .. tostring(node ~= nil and #(node.options or {}) or 0))
    ui.present('du')
  end
  function social.tick()
    if pending == nil or node == nil then return end
    local pick = pending
    pending, swallow = nil, true
    local opt = node.options ~= nil and node.options[pick] or nil
    if opt == nil then return end
    note('social pick ' .. tostring(opt.label or ''))
    if opt.shop ~= nil and shop_kind ~= nil then
      local kind, title = shop_kind, social.title
      social.close(true)
      local ok, view = pcall(require, 'settings')
      if ok and view ~= nil and view.open_trade ~= nil then
        view.open_trade(kind, title, opt.shop)
      end
      return
    end
    if opt.gaol_free ~= nil then
      local ok, said = kGaol.free(panel_obj, M.hour_ctx)
      if said ~= nil then
        if M.notify ~= nil then M.notify(said) end
        if ok then kDiary.note(said, 'freed:' .. tostring(panel_obj ~= nil and panel_obj.name or '')) end
      end
    end
    if opt.mission_give ~= nil then
      local ok, said = kMissions.give(opt.mission_give, panel_obj)
      if ok and said ~= nil and M.notify ~= nil then M.notify(said) end
      if not ok and said ~= nil then
        opt.next = { text = said, options = { { label = 'Farewell' } } }
      end
    end
    if opt.next ~= nil then
      node = opt.next
      note('social say ' .. tostring(node.text or ''))
      note('social options ' .. tostring(#(node.options or {})))
      show_node(social.title, node.text or '')
      if panel ~= nil then ui.present('du') end
    else
      social.close()
      swallow = true
    end
  end
  function social.release()
    if panel ~= nil or panel_obj ~= nil then social.close(true) end
    release_panel()
  end
  function social.close(silent)
    if panel == nil and panel_obj == nil then return end
    local obj = panel_obj
    local old_box = (not silent and obj ~= nil and social.bubble_box ~= nil) and social.bubble_box(obj) or nil
    local px, py, pw, ph = kMargin, social.y0, social.w, social.h
    if panel_obj ~= nil then
      if panel_obj.respect_until ~= nil and now_ms() < panel_obj.respect_until then
        panel_obj.want_talk, panel_obj.bubble_text = true, ':-('
      else
        panel_obj.want_talk = panel_obj.variant ~= nil and M.is_shopkeeper(panel_obj.variant)
        if panel_obj.variant ~= nil then panel_obj.bubble_text = nil end
      end
      panel_obj = nil
    end
    hide_panel()
    social.title, social.text, social.lines = nil, nil, nil
    social.max_lines, social.max_opts = nil, nil
    node, pending, swallow = nil, nil, false
    shop_kind = nil
    if not silent then
      local painted = obj ~= nil and social.repaint ~= nil and social.repaint(obj, old_box)
      if not painted then
        local c = M.hour_ctx ~= nil and M.hour_ctx.map_canvas or nil
        if c ~= nil then c:invalidate() end
      end
      if social.cover ~= nil then social.cover(px, py, pw, ph) end
      note('social close')
      ui.present('du')
    end
  end
end

return M
