-- **The books of the valley** (30/12/2026, the owner: *«Els llibres es poden llegir (al fer "read" es va a una
-- pantalla amb aspecte de llibre i es poden passar pàgines), contenen passatges d'históries que van passar a les
-- localitzacions del joc. Genera passatges que es puguin barrejar per poder generar més d'un llibre»*): a book is a
-- handful of sentences drawn from a pool by the id of the book and the seed of the run, so two runs do not open the
-- same book and one run opens it the same way twice. The slots of a sentence —the place, who, the thing, the hour—
-- are drawn apart, which is what lets the pool be mixed into more than one book.

local M = {}

local kTitle = {
  book_chronicle = 'The Abbey Chronicle', book_bestiary = 'The Book of Beasts', book_grimoire = 'The Grimoire',
  book_journal = 'The Journal', book_open = 'The Open Book', book_prayer = 'The Prayer Book',
  books_stack = 'The Stack of Books',
}

local kPlace = {
  'the clearing of the forest', 'the village market', 'the abbey kitchen', 'the abbey scriptorium',
  'the castle hall', 'the walled garden', 'the old library', 'the catacombs', 'the tavern', 'the forge',
  'the chapel', 'the tower', 'the cellar', 'the guardroom', 'the river bridge', 'the shrine',
}

local kWho = {
  'a monk of the abbey', 'a woman of the market', 'the smith', 'the keeper of the tavern',
  'a knight with a broken shield', 'a pilgrim from the coast', 'the gardener', 'an old soldier',
  'the cellarer', 'a boy who minded the sheep', 'the lord of the castle', 'a prisoner without a name',
}

local kThing = {
  'iron key', 'bell', 'blessed candle', 'loaf of bread', 'silver coin', 'gold ring', 'book of hours',
  'sealed letter', 'blue cloak', 'hammer', 'wooden cup', 'lamp', 'iron chain', 'seed pouch', 'compass',
}

local kHour = {
  'Matins', 'Lauds', 'Prime', 'Terce', 'Sext', 'None', 'Vespers', 'Compline',
}

local kLine = {
  'In {place} they still tell of {who} and the {thing}.',
  '{who} walked from {place} to the gate without a lamp.',
  'It was the hour of {hour} when the {thing} was found in {place}.',
  'The book says that {who} kept the {thing} for a whole winter.',
  'No one in {place} would say who had carried the {thing} away.',
  'They shut the door of {place} and gave the key to {who}.',
  'A bell was rung over {place} the night the {thing} was lost.',
  '{who} swore an oath in {place} and broke it before {hour}.',
  'The oldest people of {place} remember a knight, and no name of his.',
  '{who} sold the {thing} for a penny and was sorry after.',
  'In the year of the great rain the {thing} came to {place} by the river.',
  'They say the {thing} was never found and {who} never spoke of it again.',
  'At {hour} the people of {place} heard the {thing} ring by itself.',
  '{who} came to {place} with the {thing} and left before {hour}.',
}

local function hash(a, b)
  local h = ((tonumber(a) or 0) % 2147483647) * 17 + 7
  h = (h + (tonumber(b) or 0) * 131) % 2147483647
  return (h * 1103515245 + 12345) % 2147483647
end

local function one_of(list, n)
  return list[(math.abs(n) % #list) + 1]
end

local function slot(line, name, value)
  return (line:gsub('{' .. name .. '}', function() return value end))
end

function M.title(id)
  return kTitle[id] or 'A Book'
end

-- **The book of a manuscript**: its title and its pages, the same for the same id and the same seed of the run.
-- Every page is two sentences and no sentence is written twice in one book; the slots are drawn apart so that the
-- two books of a run do not tell the same story.
function M.pages(id, seed)
  local state = hash(seed, 0)
  for i = 1, #tostring(id) do
    state = (state * 131 + string.byte(id, i)) % 2147483647
  end
  local function next_of(n)
    state = (state * 1103515245 + 12345) % 2147483647
    return (state // 65536) % n
  end
  local pages, used, total = {}, {}, 4 + next_of(2)
  for p = 1, total do
    local lines = {}
    for k = 1, 2 do
      local index, tries = next_of(#kLine), 0
      while used[index] ~= nil and tries < #kLine do
        index = (index + 1) % #kLine
        tries = tries + 1
      end
      used[index] = true
      local line = kLine[index + 1]
      line = slot(line, 'place', one_of(kPlace, next_of(#kPlace) * 31 + p * 7 + k))
      line = slot(line, 'who', one_of(kWho, next_of(#kWho) * 17 + p * 11 + k))
      line = slot(line, 'thing', one_of(kThing, next_of(#kThing) * 23 + p * 13 + k))
      line = slot(line, 'hour', one_of(kHour, next_of(#kHour) * 29 + p * 5 + k))
      lines[#lines + 1] = line
    end
    pages[p] = table.concat(lines, ' ')
  end
  return { title = M.title(id), pages = pages }
end

return M
