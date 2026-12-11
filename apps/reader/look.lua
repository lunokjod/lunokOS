-- look: **el que el lector té a la vista** (1.1.48, docs/46 C18 i C21) —les paraules del peu i el marge i els dos passos de la
-- lletra d'un llibre— i els dos fitxers on viuen.
--
-- **Aquest fitxer és una part de l'app i no una altra app**: the reader gives it the values of the page —which page, of how many,
-- the chapter, the percentage, the title of the book, the hour— i el que torna és la frase del peu, o sigui que la vista no sap
-- res dels fitxers i aquest fitxer no sap res de la pàgina (docs/46, C18).
--
-- **Per què és un fitxer a part**: `reader.lua` va arribar al sostre de 98 304 B d'un fitxer d'app (docs/30, docs/46 D6), i el que
-- s'ha partit és el que es pot dir en una frase: el que una persona tria de la seva pàgina i on es desa. El lector només hi
-- demana tres números, una frase i els canvis (docs/46, D6).
--
-- **El peu és de l'app i el marge és del llibre** (docs/46, C18 i C21): el que es llegeix sota del full no canvia perquè es canviï
-- de llibre, i el que un llibre necessita sí. `foot.txt` és un fitxer i prou; `layout.txt` són els ajustos de tots i
-- `books/<camí>` els d'un llibre, amb la mateixa clau que les anotacions —dos llibres amb el mateix nom en dues carpetes són dos
-- ajustos— (docs/70).

local M = {}

-- **El que el peu pot dir, en l'ordre en què ho diu** (docs/46, C18): the page of the chapter, the chapter of the book, how far in,
-- the title, the hour. **L'ordre és aquest i no el que es tria**, perquè dues persones amb les mateixes paraules han de veure el
-- mateix peu (docs/46).
M.kWords = { 'page', 'chapter', 'progress', 'book', 'time' }
-- **Les tres tries dels ajustos** (docs/46, C21): three numbers and three steps, o sigui que un toc és un número i no una caixa de
-- text que porti la banda del teclat (docs/46).
M.kMargins = { 12, 24, 36 }
M.kBodies = { 4, 5, 3 }
M.kTitles = { 5, 6, 4 }

-- **El que hi ha ara**: les paraules del peu i els tres números del llibre obert. El que es llegeix al disc és el que hi ha
-- (`M.take`), i el que una persona toca s'hi escriu (`M.save`) (docs/46).
local foot_on = { chapter = true, progress = true }
local the_defaults = { margin = 24, body = 4, title = 5 }
local layout = { margin = 24, body = 4, title = 5 }

-- El nom d'un llibre és el de les anotacions, i el dona el lector: aquest fitxer no ha de saber com es neteja un camí (docs/46).
local key_of = nil

function M.connect(what)
  key_of = what.key_of
  return M
end

-- ---- els tres números del llibre (C21) ----

function M.margin() return layout.margin end
function M.body() return layout.body end
function M.title() return layout.title end

-- **El valor que es canvia, sigui quin sigui** (docs/46): the three are numbers of the page and nothing else, o sigui que qui els
-- canvia passa un nom i la seva llista de tries.
function M.the_next_of(choices, value)
  for i = 1, #choices do
    if choices[i] == value then return choices[(i % #choices) + 1] end
  end
  return choices[1]
end

function M.set(what)
  for name, value in pairs(what) do
    if layout[name] ~= nil then layout[name] = value end
  end
end

local function a_layout_file()
  local base = fs.data()
  if base == nil then return nil end
  return base .. '/layout.txt'
end

local function a_book_file(path)
  local base = fs.data()
  if base == nil or path == nil or path == '' or key_of == nil then return nil end
  return base .. '/books/' .. key_of(path)
end

local function read_a_layout(file)
  local said = {}
  if file == nil then return said end
  local text = fs.read(file)
  if type(text) ~= 'string' then return said end
  for name, value in text:gmatch('(%a+)%s*=%s*(%-?%d+)') do said[name] = tonumber(value) end
  return said
end

local function write_a_layout(file, what)
  if file == nil then return end
  local words = {}
  for name, value in pairs(what) do words[#words + 1] = name .. '=' .. tostring(value) end
  table.sort(words)
  fs.write(file, table.concat(words, '\n'))
end

-- **Els de tots, i els del llibre obert a sobre** (1.1.48, docs/46 C21): the defaults are read once and the book's file is put on
-- top of them when it opens, o sigui que un llibre sense ajustos propis es llegeix amb els de tots i el que en té un no toca els
-- altres (docs/46, C21).
function M.take(path)
  the_defaults = { margin = 24, body = 4, title = 5 }
  for name, value in pairs(read_a_layout(a_layout_file())) do the_defaults[name] = value end
  layout.margin = the_defaults.margin
  layout.body = the_defaults.body
  layout.title = the_defaults.title
  if path == nil or path == '' then return M end

  for name, value in pairs(read_a_layout(a_book_file(path))) do
    if layout[name] ~= nil then layout[name] = value end
  end
  return M
end

-- **El que un canvi deixa als fitxers** (1.1.48, docs/46 C21): the three values of the book that is open go to its own file, and
-- the same three become the defaults of every book only when the person says so —`For every book`—, perquè una pàgina que es fa
-- gran amb un llibre i gran amb tots és una decisió i no un efecte de costat (docs/46).
function M.save(path, of_every_book)
  local base = fs.data()
  if base == nil then return end
  fs.mkdir(base)
  fs.mkdir(base .. '/books')

  local mine = { margin = layout.margin, body = layout.body, title = layout.title }
  if of_every_book then
    write_a_layout(a_layout_file(), mine)
    for name, value in pairs(mine) do the_defaults[name] = value end
  else
    write_a_layout(a_book_file(path), mine)
  end
end

-- **I un llibre que torna a ser com tots** (docs/46, C21): the file of the book goes and the values are the defaults again.
function M.forget(path)
  local file = a_book_file(path)
  if file ~= nil then fs.remove(file) end
  M.take(path)
end

-- ---- el peu (C18) ----

function M.foot_on(word) return foot_on[word] == true end

local function a_foot_file()
  local base = fs.data()
  if base == nil then return nil end
  return base .. '/foot.txt'
end

local function save_the_foot()
  local file = a_foot_file()
  if file == nil then return end
  local list = {}
  for i = 1, #M.kWords do
    if foot_on[M.kWords[i]] then list[#list + 1] = M.kWords[i] end
  end
  fs.write(file, table.concat(list, ','))
end

-- **El peu és una preferència i no una forma de la vista** (1.1.48, docs/46 C18): what a person has chosen to read under the page
-- is theirs and it goes with the app —`/data/reader/foot.txt`, one line of words— i no amb el llibre ni amb la sessió: un lector
-- que canvia de llibre no ha de tornar a triar el peu, i el peu no és una cosa que es desa en sortir (docs/30, docs/46).
function M.read_the_foot()
  local file = a_foot_file()
  if file == nil then return end
  local text = fs.read(file)
  if type(text) ~= 'string' then return end

  local said = {}
  for word in text:gmatch('[%w]+') do said[word] = true end
  -- **Un fitxer buit és un peu buit**, que és una tria i no un error: el que hi ha al disc és el que diu el peu (docs/46).
  foot_on = said
end

function M.toggle_foot(word)
  if foot_on[word] then
    foot_on[word] = nil
  else
    foot_on[word] = true
  end
  save_the_foot()
end

-- **Cada paraula del peu, amb el que diu ara** (1.1.48, docs/46 C18): nil is a word of the foot that has nothing to say at this
-- moment —the page number before the count of the chapter has landed, the title while the shelf is the glass— i el peu les deixa
-- fora en lloc de dir un zero o un guió. És el que fa que una tria de paraules no acabi en un peu trencat (docs/46).
local function the_part_of_the_foot(word, values)
  if word == 'page' then
    if values.page == nil or values.pages == nil or values.pages < 2 or values.page < 1 then return nil end
    return string.format('page %d/%d', values.page, values.pages)
  end
  if word == 'chapter' then
    if values.chapter == nil or values.chapters == nil or values.chapters <= 0 then return nil end
    return string.format('Chapter %d/%d', values.chapter, values.chapters)
  end
  if word == 'progress' then
    if values.progress == nil then return nil end
    return string.format('%d%%', values.progress)
  end
  if word == 'book' then return values.book end
  if word == 'time' then
    if values.hour == nil then return nil end
    return string.format('%02d:%02d', values.hour.hour, values.hour.min)
  end
  return nil
end

-- **La frase del peu**: les paraules que hi són i tenen què dir, en l'ordre de la taula i separades per un guió. **El guió és un
-- `-` i no el punt volat del paper** (docs/46 D3): the face of this build is the ASCII plus the signs of a keypad (docs/46).
function M.foot_text(values)
  local said = {}
  for i = 1, #M.kWords do
    local word = M.kWords[i]
    if foot_on[word] then
      local part = the_part_of_the_foot(word, values or {})
      if part ~= nil and part ~= '' then said[#said + 1] = part end
    end
  end
  return table.concat(said, ' - ')
end

return M
