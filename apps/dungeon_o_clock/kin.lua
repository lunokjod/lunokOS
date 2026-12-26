-- **The bonds of the people of a room** (26/12/2026, the owner: *«Aprofita per crear relacions entre els NPC que
-- puguin resultar útils (familiars, enemics, amics, coneguts, "el meu gos" etc...) el generador ha d'usar-ho per
-- enriquir les històries i les missions»*). When a room is read for the first time, the people that are in it are
-- paired by a draw of its seed: two of the same house are brothers or sisters, a keeper and a merchant may be
-- friends or enemies, and a named person keeps his dog. **Every bond is told in three places**: as `kin` on the
-- two people (the phrase of the dialogue), as a friend or an enemy in the lists of relations the fight and the
-- mission already read, and as a variable of the texts (`{bond}`, `{kin}`) so a story can say «my brother Osric».
--
-- Nothing here throws a dice of the machine: the seed of the room and the seat of each person decide, and the
-- names come written on the people (`names.lua`, `enemy.pack`), so a room that is read again has the same web.
local M = {}

local kNames = require('names')
local kKinOrder = { 'brother', 'sister', 'friend', 'enemy', 'acquaintance' }
local kPets = { dog = 'dog', cat = 'cat' }

local function hash(a, b, c)
  local h = ((tonumber(a) or 0) % 2147483647) * 17 + 7
  h = (h + (tonumber(b) or 0) * 131) % 2147483647
  h = (h + (tonumber(c) or 0) * 8191) % 2147483647
  return (h * 1103515245 + 12345) % 2147483647
end

local function script()
  return require('script')
end

-- **The sentence of a bond**: «Osric is my brother.» — the words the dialogue puts in the mouth of the person, and
-- the same words a text asks for with its `{bond}` variable.
function M.sentence(entry)
  if entry == nil or entry.bond == nil then return nil end
  local who = (entry.name ~= nil and entry.name ~= '') and entry.name or nil
  if who == nil then return nil end
  return who .. ' is my ' .. tostring(entry.bond) .. '.'
end

-- **The bonds of a room**, given the people of it: the animals are taken by the named people of the room and the
-- rest are paired two by two. **The web is drawn again on every load** of the room: a record of `levels.txt` keeps
-- the names and the relations by `uid` and not the words of a bond, so the brother of the first visit would be
-- nobody after leaving the room. The draw is the same —the seed of the room, the seat of each person and the same
-- names— and it replaces the `kin` of before, so nothing is said twice and no relation is added twice.
function M.apply(E)
  local combat = (E ~= nil) and E.combat or nil
  if combat == nil or combat.enemies == nil then return 0 end
  local people, pets, paired = {}, {}, {}
  for i = 1, #combat.enemies do
    combat.enemies[i].kin = nil
    local e = combat.enemies[i]
    if e.alive ~= false and e.uid ~= nil then
      local info = script().npcs[script().canonical_variant(e.variant)]
      if info ~= nil and info.animal then
        pets[#pets + 1] = e
      elseif info ~= nil and not info.monster then
        people[#people + 1] = e
      end
    end
  end
  local seed = tonumber(E.seed) or 0
  local room = (E.rec ~= nil and E.rec.room) or 0
  local made = 0
  local function bond(a, b, kind)
    if a == nil or b == nil or a == b or paired[a] or paired[b] then return false end
    paired[a], paired[b] = true, true
    a.kin = a.kin or {}
    b.kin = b.kin or {}
    a.kin[#a.kin + 1] = { uid = b.uid, bond = kind, name = b.name, kind = b.variant }
    b.kin[#b.kin + 1] = { uid = a.uid, bond = kind, name = a.name, kind = a.variant }
    local sc = script()
    -- **The relation is named once**: a room read again already carries it in the record and only the words of the
    -- bond are missing (`sc.is_friend` matches the `@uid` of the lists).
    if kind == 'enemy' then
      local _, ae = sc.ensure_relations(a)
      local _, be = sc.ensure_relations(b)
      if not sc.is_enemy(a, b) then ae[#ae + 1] = '@' .. tostring(b.uid) end
      if not sc.is_enemy(b, a) then be[#be + 1] = '@' .. tostring(a.uid) end
    else
      local af = sc.ensure_relations(a)
      local bf = sc.ensure_relations(b)
      if not sc.is_friend(a, b) then af[#af + 1] = '@' .. tostring(b.uid) end
      if not sc.is_friend(b, a) then bf[#bf + 1] = '@' .. tostring(a.uid) end
    end
    made = made + 1
    return true
  end
  -- **The pet of a named person**: «el meu gos» — a dog or a cat of the room belongs to the first named person.
  for i = 1, #pets do
    local pet = pets[i]
    local kind = kPets[tostring(pet.variant):match('^npc_(.+)$') or '']
    if kind ~= nil then
      for j = 1, #people do
        local person = people[j]
        if not paired[person] and person.name ~= nil then
          if bond(person, pet, kind) then break end
        end
      end
    end
  end
  -- **And the rest, two by two**: the draw of the room says which two and what they are to each other.
  local free = {}
  for i = 1, #people do
    if not paired[people[i]] and people[i].name ~= nil then free[#free + 1] = people[i] end
  end
  for i = 1, #free - 1, 2 do
    local a, b = free[i], free[i + 1]
    local pick = kKinOrder[(hash(seed + room * 7919, i, 23) % #kKinOrder) + 1]
    if pick == 'brother' or pick == 'sister' then
      -- **The word of a sibling follows the names**: two women of the room are sisters and two men are brothers; a
      -- pair whose names do not tell (a tradesman and a farmwoman) takes the draw.
      local wa, wb = kNames.is_female_name(a.name), kNames.is_female_name(b.name)
      if wa == wb then
        pick = wa and 'sister' or 'brother'
      else
        pick = ((hash(seed, i, 29) % 2) == 0) and 'sister' or 'brother'
      end
    end
    bond(a, b, pick)
  end
  return made
end

-- **The variables of a text**: `{name}` the name of the person spoken to, `{kind}` his trade in words, `{bond}`
-- the sentence of his first bond and `{kin}` the bare word (`brother`). A text without variables is left whole and
-- a variable with nothing behind it is emptied instead of showing braces on the glass.
function M.fill(text, e, extra)
  if type(text) ~= 'string' or text == '' then return text end
  local bond = (e ~= nil and e.kin ~= nil) and e.kin[1] or nil
  local kind = (e ~= nil and e.variant ~= nil) and (tostring(e.variant):match('^npc_(.+)$') or '') or ''
  local values = {
    name = (e ~= nil and e.name ~= nil) and e.name or kind:gsub('_', ' '),
    kind = kind:gsub('_', ' '),
    bond = M.sentence(bond) or '',
    kin = (bond ~= nil and bond.bond) or '',
    kinname = (bond ~= nil and bond.name) or '',
  }
  if type(extra) == 'table' then
    for key, value in pairs(extra) do values[key] = tostring(value) end
  end
  return (text:gsub('{(%a+)}', function(key) return values[key] or '' end))
end

return M
