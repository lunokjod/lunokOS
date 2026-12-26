-- **The names of the people of the run** (26/12/2026, the owner: *«Els NPC han de tenir noms propis. Quan es crea la
-- partida has de generar els noms per alguns NPC. Usa noms medievals»*). A name is drawn from a pool of the kind of
-- the person —a monk, a farmwoman, a dog— and it is **written on the entity and saved with the record of its room**
-- (`enemy.pack`), so the same person keeps the same name when the room is read again and the name is not a dice
-- thrown at every load. The rest is a hash of the room and the place the person took in it: no clock, no RNG of the
-- machine, nothing that a reload can change.
--
-- **Who has a name** is the business of the app (`script.spawn`): the giver of the mission of the room, the keepers
-- of the shops and part of the townsfolk. Animals and monsters have none, save the dog of a named person.
local M = {}

-- The pools are the names of a village of the twelfth century —the ones a charter of the time carries— and not a
-- fantasy list: `Aldric`, `Godric`, `Osric` for a man, `Hawise`, `Petronilla`, `Edith` for a woman.
local kMen = {
  'Aldric', 'Anselm', 'Baldwin', 'Benedict', 'Bertram', 'Cedric', 'Conrad', 'Drogo', 'Edmund', 'Eudes',
  'Fulk', 'Geoffrey', 'Godric', 'Gregory', 'Guy', 'Hamon', 'Hugh', 'Ivo', 'Lambert', 'Leofric', 'Martin',
  'Miles', 'Osric', 'Odo', 'Peter', 'Ralph', 'Raymond', 'Robert', 'Roger', 'Rowan', 'Simon', 'Stephen',
  'Theobald', 'Thomas', 'Ulric', 'Vincent', 'Walter', 'William', 'Wymond', 'Yves',
}
local kWomen = {
  'Agnes', 'Alice', 'Alys', 'Amice', 'Avelina', 'Avice', 'Basilia', 'Beatrix', 'Cecily', 'Constance',
  'Denise', 'Edith', 'Eleanor', 'Emma', 'Emmeline', 'Eva', 'Gunnora', 'Hawise', 'Hildegard', 'Ida',
  'Isabel', 'Joan', 'Juliana', 'Mabel', 'Margery', 'Matilda', 'Maud', 'Millicent', 'Nichola', 'Petronilla',
  'Rohese', 'Rose', 'Sibyl', 'Sybil',
}
-- **The dog and the cat answer to a word and not to a saint's name**: the names a hound of the time was called by.
local kDogs = { 'Bran', 'Fang', 'Lark', 'Rolf', 'Trot', 'Wolf' }
local kCats = { 'Grimalkin', 'Malkin', 'Puss', 'Tib' }

-- **The kinds that are a woman in the cast**: the farmwoman, and any kind the app says is one.
M.women = { farmwoman = true }
-- **The kinds that are a man**: the farmer that is not the farmwoman, the nobleman, the monks and the soldiers.
M.men = { farmer = true, nobleman = true, monk = true, monk_fat = true, monk_old = true, town_guard = true,
          castle_knight = true }

-- **The two pools are apart**, so a name says which of them a person was drawn from: it is what the bond of two
-- siblings asks for its word (`kin.lua`).
function M.is_female_name(name)
  if name == nil then return false end
  for i = 1, #kWomen do
    if kWomen[i] == name then return true end
  end
  return false
end

-- **The number of the draw**: the same seed, room and seat give always the same name, and two people of the same
-- room never share one while the pool holds.
local function hash(a, b, c)
  local h = ((tonumber(a) or 0) % 2147483647) * 17 + 7
  h = (h + (tonumber(b) or 0) * 131) % 2147483647
  h = (h + (tonumber(c) or 0) * 8191) % 2147483647
  return (h * 1103515245 + 12345) % 2147483647
end

-- **The name of a person**: `salt` is the room and the seat (`hash` of the seed, the room and the seat), and `kind`
-- the kind of the creature, which is what decides the pool and whether it is a man or a woman.
function M.for_npc(salt, kind, taken)
  local pool
  if kind == 'dog' then
    pool = kDogs
  elseif kind == 'cat' then
    pool = kCats
  elseif M.women[kind] then
    pool = kWomen
  elseif M.men[kind] then
    pool = kMen
  else
    -- The townsfolk without a sex of their own in the cast take one from the draw, and the pool follows it.
    pool = ((hash(salt, 3, 11) % 2) == 0) and kWomen or kMen
  end
  local first = hash(salt, 5, 17) % #pool + 1
  if taken ~= nil then
    for step = 0, #pool - 1 do
      local name = pool[(first - 1 + step) % #pool + 1]
      if not taken[name] then return name end
    end
  end
  return pool[first]
end

return M
