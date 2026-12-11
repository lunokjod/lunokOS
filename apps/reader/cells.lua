-- cells: **les cel·les del prestatge i les seves caràtules** (1.1.48, docs/46 C11 i C16) —el cau del llibre a la cel·la, la
-- lletra quan no n'hi ha, i la cua dels llibres que encara no tenen cau fet—.
--
-- **Aquest fitxer és una part de l'app i no una altra app**: the shelf of the reader is a grid of the system and each cell is a
-- picture and a name, i el que aquest fitxer demana és on és el cau, com s'obre un llibre i què ha de fer el dit que tria una
-- cel·la (docs/30, docs/46).
--
-- **Per què és un fitxer a part**: `reader.lua` va arribar al sostre de 98 304 B d'un fitxer d'app (docs/30, docs/46 D6), i el que
-- s'ha partit és el que es pot dir en una frase: una cel·la del prestatge. El lector només hi demana una cel·la, una caràtula que
-- falta i un reset (docs/46, D6).

local M = {}

local kCover = 72          -- the biggest mark a cell of a grid gets (`icon_grid_cells`, docs/90)
local kCoverMode = 'gld16' -- a cell is new ink over clean paper and does not flash (0.179.15, docs/30)
-- **Les mides del títol són les de la graella** (docs/90): el nom es demana en píxels i la cara respon amb el pas que té, i la
-- fila del títol és la d'aquest pas —la mateixa aritmètica del llançador (0.200.18)—.
local kName = 3
local kNameLine = kName * ui.line_height(1)
local kPad = 4

local ctx = nil            -- el que el lector deixa fer servir
local cover_cells = {}     -- the path of a book to the canvas of its cell, so a cover that arrives repaints that one
local cover_queue = {}     -- the books whose cache is not made yet, asked one a turn
local cover_at = 1
local cover_tried = {}     -- a book that could not give a cover is not asked again at every turn

-- **El que el lector ha de donar**: on és el cau, si un fitxer hi és, com s'obre un llibre i què fa el dit d'una cel·la. A table
-- and not a global perquè el mòdul es pot provar sol (docs/46, D6).
function M.connect(what)
  ctx = what
  return M
end

function M.the_cover_size() return kCover end

-- **Una caràtula que falta** (docs/46, C11): the queue is the books of the shelf whose cache is not on the disk, i el lector en
-- fa una per torn.
function M.queue_the_covers(books)
  cover_queue = {}
  cover_at = 1
  for _, one in ipairs(books) do
    local at = ctx.cache_of(one.path)
    if at == nil or not ctx.a_file(at) then cover_queue[#cover_queue + 1] = one end
  end
end

function M.there_are_covers() return cover_at <= #cover_queue end

function M.forget()
  cover_cells = {}
  cover_queue = {}
  cover_at = 1
end

-- **On és el cau d'un llibre**: the same name `book::thumbnail` writes —the folder of the book, a dot, its name and `.cache.ics`—
-- (0.146.0, docs/46 C11). An `ICS1` is a picture of this system, o sigui que la cel·la el pinta amb `canvas:image` i no cal cap
-- descodificador de l'app.
local function cache_of(path)
  local folder, name = path:match('^(.*/)([^/]+)$')
  if folder == nil or name == nil then return nil end
  return folder .. '.' .. name .. '.cache.ics'
end

-- **La caràtula d'una cel·la**: el cau si hi és, i si no la lletra del llibre, que és el que fa el llançador amb una app sense
-- icona. El canvas es torna a pintar quan el cau arriba (`:invalidate()`), i el dia que el cau hi és la cel·la no llegeix ni un
-- byte del llibre (docs/46, C11).
local function paint_cover(picture, one, inverted)
  picture:clear(15, kCoverMode)
  local at = cache_of(one.path)
  local drawn = false
  if at ~= nil then drawn = picture:image(0, 0, at, kCover, kCover, kCoverMode) == true end
  if not drawn then
    local letter = string.upper(string.sub(one.title or '?', 1, 1))
    if letter ~= '' then
      local wide = ui.text_width(letter, 4)
      local high = ui.line_height(4)
      picture:text((kCover - wide) // 2, (kCover - high) // 2, letter, 4, 0, kCoverMode)
    end
  end
  if inverted then picture:invert(0, 0, kCover, kCover, kCoverMode) end
end

-- **Una cel·la del prestatge**: la caràtula a dalt, el títol a sota i el clic que obre el llibre. És la mateixa forma que la
-- cel·la del llançador (docs/30, docs/90), i **la cel·la és de l'app i no del nucli** perquè una cel·la que el nucli pinta no és
-- un control i el dit que hi cau no tria res (0.200.18, docs/46 C16).
function M.cell(grid, one, cell_w, cell_h, name_w)
  local cell = ui.grid_entry(cell_w, cell_h)
  if cell == nil then return nil end
  cell.background = 15

  local picture = ui.canvas(kCover, kCover)
  if picture ~= nil then
    picture:place((cell_w - kCover) // 2, 4)
    picture.on_draw = function(self, inverted) paint_cover(self, one, inverted) end
    cell:add(picture)
    cover_cells[one.path] = picture
  end

  local name = ui.label(name_w, kNameLine)
  if name ~= nil then
    name.text = one.title
    name.scale = kName
    name.align = 'center'
    name.color = 0
    name.background = 15
    name:place(kPad, kCover + 6)
    cell:add(name)
  end

  -- **El dit i el centre del dial fan el mateix**: el clic d'una cel·la és el clic d'un control, i obrir el llibre és el que fa
  -- (docs/30, docs/46 C8). El lector diu si n'hi ha un de pendent, perquè un llibre que s'està obrint no se n'obre un altre.
  cell.on_click = function() ctx.open_the_book(one) end

  grid:add(cell)
  return cell
end

-- **Una caràtula que no hi és es fa ara** (0.200.18, docs/46 C11): the cache of a book is written when the book is opened, o sigui
-- que un prestatge de llibres que ningú no ha obert encara no en tindria cap. Un llibre per torn —el mateix ritme amb què el
-- llançador llegeix les seves icones— s'obre, es pregunta el nom de la seva portada, es desa el cau i es tanca; i si el llibre no
-- en té o no es deixa obrir, es queda la lletra i no es torna a preguntar (docs/30, docs/75).
function M.make_one()
  if not ctx.the_shelf_is_the_glass() then return false end
  if cover_at > #cover_queue then return false end

  local one = cover_queue[cover_at]
  cover_at = cover_at + 1
  if one == nil or cover_tried[one.path] then return true end
  cover_tried[one.path] = true

  local at = ctx.cache_of(one.path)
  if at == nil or ctx.a_file(at) then return true end
  if ctx.make_the_cache(one) then
    local picture = cover_cells[one.path]
    if picture ~= nil then picture:invalidate() end
  end
  return true
end

return M
