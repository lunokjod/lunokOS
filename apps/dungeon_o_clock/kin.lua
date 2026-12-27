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

-- **The ways of saying a bond** (26/12/2026, the owner: *«the phrases of the NPCs of the Dungeon o'Clock are very
-- repetitive, everybody speaks the same way, everybody speaks of his dog or his family»*): each bond has its own
-- patterns and the number of the person chooses one, so «my brother Osric» is not said the same way by everybody and
-- the first pattern is the plain sentence the texts have always had.
local kSay = {
  brother = {
    '{name} is my brother.',
    'My brother {name} keeps to this house.',
    'Have you met my brother {name}?',
    '{name}, my brother, will speak for me.',
  },
  sister = {
    '{name} is my sister.',
    'My sister {name} keeps to this house.',
    'Have you met my sister {name}?',
    '{name}, my sister, will speak for me.',
  },
  friend = {
    '{name} is a friend of mine.',
    '{name} and I have known each other for years.',
    'Ask {name} — a friend, and a good one.',
    'You will find no better friend here than {name}.',
  },
  enemy = {
    '{name} is no friend of mine.',
    'Keep clear of {name}. We do not agree.',
    '{name} and I have a quarrel, and it is old.',
    'Do not trust {name} with your back, sir knight.',
  },
  acquaintance = {
    'I know {name} by sight.',
    '{name} is a face of this house, no more.',
    '{name} I have met, once or twice.',
    'You might ask {name}; I know him only a little.',
  },
  dog = {
    '{name} is my dog.',
    'My dog {name} follows me everywhere.',
    '{name} here is my dog, and a good one.',
    'Mind {name} — my dog barks at strangers.',
  },
  cat = {
    '{name} is my cat.',
    'My cat {name} keeps the mice down.',
    '{name} here is my cat, and she owns the hearth.',
    'Mind {name} — my cat suffers no stranger.',
  },
}

-- **The sentence of a bond**: «Osric is my brother.» — the words the dialogue puts in the mouth of the person, and
-- the same words a text asks for with its `{bond}` variable. `pick` is the number of the person, so the same one
-- says it the same way and two people do not.
function M.sentence(entry, pick)
  if entry == nil or entry.bond == nil then return nil end
  local who = (entry.name ~= nil and entry.name ~= '') and entry.name or nil
  if who == nil then return nil end
  local lines = kSay[tostring(entry.bond)]
  if lines == nil or #lines == 0 then
    return who .. ' is my ' .. tostring(entry.bond) .. '.'
  end
  local n = tonumber(pick) or 1
  if n < 1 then n = 1 end
  local line = lines[((n - 1) % #lines) + 1]
  return (line:gsub('{name}', function() return who end))
end

-- **The house of each person** (26/12/2026, the owner: *«Afegeix cognom als NPCs amb nom del joc Dungeon o'clock. Assegura't de
-- tenir molts cognoms medievals per no repetir cognom (a menys que siguin família)»*): every named person of the room carries a
-- surname from the pool of `names.lua`, **the two of a house share it** —the brothers and sisters that the draw of the room has
-- just paired— and two houses never repeat one while the pool holds. It is the same draw on every load and it is written on the
-- person and in the record of the room (`enemy.pack`), so a room read again has the same houses.
local function name_the_houses(people, seed, room)
  local houses = {}
  local named = {}
  for i = 1, #people do
    local e = people[i]
    if e.name ~= nil and e.name ~= '' then
      named[#named + 1] = e
      if e.surname ~= nil and e.surname ~= '' then houses[e.surname] = true end
    end
  end
  -- The surname of the brother or the sister of a house that already has one, or nothing.
  local function house_of_a_sibling(e)
    if e.kin == nil then return nil end
    for i = 1, #e.kin do
      local bond = e.kin[i]
      if bond.bond == 'brother' or bond.bond == 'sister' then
        for j = 1, #named do
          local other = named[j]
          if other ~= e and other.uid ~= nil and other.uid == bond.uid and other.surname ~= nil and
             other.surname ~= '' then
            return other.surname
          end
        end
      end
    end
    return nil
  end
  for i = 1, #named do
    local e = named[i]
    if e.surname == nil or e.surname == '' then
      local shared = house_of_a_sibling(e)
      if shared ~= nil then
        e.surname = shared
      else
        e.surname = kNames.surname(seed * 31 + room * 977 + i * 131, houses)
        houses[e.surname] = true
      end
    end
  end
end

-- **The bonds of a room**, given the people of it: the animals are taken by the named people of the room and the
-- rest are paired two by two. **The web is drawn again on every load** of the room: a record of `levels.txt` keeps
-- the names and the relations by `uid` and not the words of a bond, so the brother of the first visit would be
-- nobody after leaving the room. The draw is the same —the seed of the room, the seat of each person and the same
-- names— and it replaces the `kin` of before, so nothing is said twice and no relation is added twice.
function M.apply(E)
  local combat = (E ~= nil) and E.combat or nil
  if combat == nil or combat.enemies == nil then return 0 end
  local people, pets, paired, owned, family = {}, {}, {}, {}, {}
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
  -- **The bond is written on the two of them or on neither** (26/12/2026, the owner: *«does the other NPC know who
  -- his family is? both of the NPCs must know this»*): a bond that only one of the two carries is a room where one
  -- speaks of his brother and the brother speaks of nobody. A person may carry two bonds —the dog or the cat he keeps
  -- and the family he has—, and the pet keeps coming first so «Bran is my dog» is the sentence of his master.
  -- `kind` is the word `a` uses for `b` and `back` the one `b` uses for `a`: a brother and a sister are one word for
  -- him and the other for her, and the pet bond is the same both ways.
  local function bond(a, b, kind, back)
    if a == nil or b == nil or a == b then return false end
    a.kin = a.kin or {}
    b.kin = b.kin or {}
    -- **A room read again says the same thing and adds nothing**: a bond already written on the two of them is the
    -- bond, not a second one, and the draw of the room is the same one (`M.apply` is called on every load).
    local had = false
    for i = 1, #a.kin do
      if a.kin[i].uid ~= nil and a.kin[i].uid == b.uid then had = true end
    end
    if not had then
      a.kin[#a.kin + 1] = { uid = b.uid, bond = kind, name = b.name, kind = b.variant }
      b.kin[#b.kin + 1] = { uid = a.uid, bond = back or kind, name = a.name, kind = a.variant }
    end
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
    if not had then made = made + 1 end
    return true
  end
  -- **The pet of a named person**: «el meu gos» — a dog or a cat of the room belongs to a named person, the first
  -- that has no pet of his own. It does not take the person out of the family: the dog is a bond and the brother is
  -- another one.
  for i = 1, #pets do
    local pet = pets[i]
    local kind = kPets[tostring(pet.variant):match('^npc_(.+)$') or '']
    if kind ~= nil and not owned[pet] then
      for j = 1, #people do
        local person = people[j]
        if person.name ~= nil and not paired[person] then
          if bond(person, pet, kind) then
            owned[pet], paired[person] = true, true
            break
          end
        end
      end
    end
  end
  -- **And the rest, two by two**: the draw of the room says which two and what they are to each other, the people
  -- with a pet included —the family is of the two of them, and each one knows it—.
  local free = {}
  for i = 1, #people do
    if people[i].name ~= nil and not family[people[i]] then free[#free + 1] = people[i] end
  end
  for i = 1, #free - 1, 2 do
    local a, b = free[i], free[i + 1]
    local pick = kKinOrder[(hash(seed + room * 7919, i, 23) % #kKinOrder) + 1]
    local back = nil
    if pick == 'brother' or pick == 'sister' then
      -- **The word of a sibling follows the names**: two women of the room are sisters and two men are brothers; and a
      -- pair whose names do not tell is a brother to her and a sister to him.
      local wa, wb = kNames.is_female_name(a.name), kNames.is_female_name(b.name)
      if wa == wb then
        pick = wa and 'sister' or 'brother'
      else
        pick, back = wb and 'sister' or 'brother', wa and 'sister' or 'brother'
      end
    end
    if bond(a, b, pick, back) then
      family[a], family[b] = true, true
    end
  end
  -- **And an odd room leaves nobody out**: the third of a house is a friend, an enemy or a face known to the first of
  -- the pair, and the two know each other, so no one speaks of a family that does not know him.
  if (#free % 2) == 1 and #free >= 3 then
    local last, first = free[#free], free[1]
    local pick = kKinOrder[(hash(seed + room * 7919, #free, 31) % #kKinOrder) + 1]
    if pick == 'brother' or pick == 'sister' then pick = 'friend' end
    bond(last, first, pick)
  end
  name_the_houses(people, seed, room)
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
