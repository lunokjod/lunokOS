-- notes: **les anotacions d'un llibre** (1.1.48, docs/46 C17) —un marcador, un subratllat i la nota que hi va enganxada— i el
-- fitxer on viuen.
--
-- **Una anotació és un tros del llibre i no una caixa de la pàgina**: the position of a bookmark or a highlight is the **byte** of
-- the chapter it starts at and the byte where it ends, which is the one thing this reader already has —every word of a page
-- carries its byte (docs/46, A3)— i el que fa que una anotació sobrevisqui a un canvi de mida de la lletra, a una pàgina més
-- ampla o a un altre aparell. Una caixa de píxels no sobreviu a res d'això (docs/46, docs/70).
--
-- **Els fitxers són de l'app i no del llibre** (docs/70): un llibre pot ser a la targeta i potser de només llegir, o sigui que el
-- que s'hi escriu va a `data/` de l'app, un fitxer per llibre i amb el nom del llibre a dins del nom: el que una persona ha
-- marcat en un llibre és **seu** i sobreviu a esborrar i tornar a posar el llibre, que és el que fa una targeta quan es treu i es
-- torna a posar.
--
-- **El format és una línia per anotació i es llegeix amb els ulls**: `v1`, el capítol, els dos bytes, el tipus, el segon en què es
-- va fer, el text triat i la nota —separats per tabuladors i amb el tabulador i el salt de línia escapats, perquè una nota d'una
-- persona pot tenir els dos—. Un fitxer que no comença per `v1` es llença sencer, com el `state` d'una pàgina: una altra forma vol
-- dir una altra versió d'aquest fitxer i mig llegit és pitjor que buit (docs/30, docs/45).

local M = {}

local kLayout = 'v1'
-- **Els tipus d'anotació**: a `line` és un subratllat i un `note` és el mateix amb una nota escrita a dins; un `mark` no té tros de
-- text i és el marcador d'una pàgina (docs/46, C17).
M.kLine, M.kNote, M.kMark = 'line', 'note', 'mark'

local function escape(text)
  return (tostring(text or ''):gsub('\\', '\\\\'):gsub('\t', '\\t'):gsub('\n', '\\n'))
end

local function unescape(text)
  local out = tostring(text or ''):gsub('\\(.)', function(c)
    if c == 't' then return '\t' end
    if c == 'n' then return '\n' end
    return c
  end)
  return out
end

-- **El nom del fitxer és el camí del llibre i prou**, amb el que un sistema de fitxers no vol tornat un `_`: two books called
-- `moby.epub` on the flash and on the card are two books, i el que una persona ha subratllat a un no ha de sortir a l'altre
-- (docs/46, C17 i docs/70).
function M.key_of(path)
  local text = tostring(path or '')
  text = text:gsub('^/+', '')
  text = text:gsub('[^%w%-%.]', '_')
  if text == '' then text = 'book' end
  if #text > 180 then text = text:sub(1, 180) end
  return text
end

-- **On viu el fitxer**: la carpeta de l'app i una carpeta per a les anotacions, que es fa la primera vegada que s'hi escriu.
function M.path_of(path)
  local base = fs.data()
  if base == nil then return nil end
  return base .. '/notes/' .. M.key_of(path)
end

local function the_folder()
  local base = fs.data()
  if base == nil then return nil end
  fs.mkdir(base)
  fs.mkdir(base .. '/notes')
  return base .. '/notes'
end

-- **Les anotacions d'un llibre, en l'ordre en què es van fer**: the list is what the card of the marks walks, i el que es desa
-- és el que es torna a llegir, o sigui que no hi ha cap còpia que pugui dir una cosa i desar-ne una altra (docs/46).
function M.load(path)
  local file = M.path_of(path)
  if file == nil then return {} end
  local text = fs.read(file)
  if type(text) ~= 'string' then return {} end
  local list = {}
  for line in text:gmatch('[^\n]+') do
    local layout, chapter, at, to, kind, stamp, said, note = line:match(
      '^([^\t]+)\t([^\t]*)\t([^\t]*)\t([^\t]*)\t([^\t]*)\t([^\t]*)\t([^\t]*)\t?(.*)$')
    if layout == kLayout and chapter ~= nil and chapter ~= '' then
      local one = {
        chapter = unescape(chapter),
        at = tonumber(at) or 0,
        to = tonumber(to) or 0,
        kind = unescape(kind or M.kLine),
        stamp = tonumber(stamp) or 0,
        text = unescape(said or ''),
        note = unescape(note or ''),
      }
      if one.kind == M.kMark then one.to = one.at end
      list[#list + 1] = one
    end
  end
  return list
end

function M.save(path, list)
  if the_folder() == nil then return false end
  local file = M.path_of(path)
  if file == nil then return false end
  local lines = {}
  for i = 1, #list do
    local one = list[i]
    lines[#lines + 1] = table.concat({
      kLayout,
      escape(one.chapter),
      tostring(one.at or 0),
      tostring(one.to or one.at or 0),
      escape(one.kind or M.kLine),
      tostring(math.floor(one.stamp or 0)),
      escape(one.text),
      escape(one.note),
    }, '\t') .. '\n'
  end
  return fs.write(file, table.concat(lines)) ~= nil
end

-- **Afegir una anotació**, que és el que fa la targeta del lector: the same range twice is the same mark and not two, o sigui que
-- es mira abans d'escriure i el que ja hi és no s'hi torna a posar (docs/46).
function M.add(path, list, one)
  for i = 1, #list do
    local there = list[i]
    if there.chapter == one.chapter and there.kind == one.kind and there.at == one.at and there.to == one.to and
       there.note == one.note then
      return list, false
    end
  end
  list[#list + 1] = one
  -- **En l'ordre del llibre**: the list of the card is read top to bottom and a mark of the last chapter after one of the first
  -- is a list a person cannot follow (docs/46).
  table.sort(list, function(a, b)
    if a.chapter ~= b.chapter then return a.chapter < b.chapter end
    return a.at < b.at
  end)
  return list, M.save(path, list)
end

function M.remove(path, list, index)
  if index == nil or list[index] == nil then return list, false end
  table.remove(list, index)
  return list, M.save(path, list)
end

-- **Les que cauen dins d'una pàgina**: what the page has to paint, o sigui que el que es pregunta és per l'interval de bytes que
-- el full ocupa —del byte on comença al byte on comença el següent— i no per un número de pàgina, que canvia amb la lletra
-- (docs/46, A3 i C17).
function M.on_the_page(list, chapter, from, next_at)
  local out = {}
  for i = 1, #list do
    local one = list[i]
    if one.chapter == chapter then
      local last = (one.kind == M.kMark) and (one.at + 1) or one.to
      if one.at < next_at and last > from then out[#out + 1] = one end
    end
  end
  return out
end

return M
