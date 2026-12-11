-- lists: **les llistes del lector** (1.1.48, docs/46 C14, C15, C18 i C21) —l'índex del llibre, les pàgines del capítol, les
-- paraules del peu i els ajustos del llibre— i la funció que les pinta totes quatre, perquè són la mateixa pantalla amb files
-- diferents.
--
-- **Aquest fitxer és una part de l'app i no una altra app**: the reader gives it the rows and a door for what a row does, i el que
-- torna és una llista al vidre amb el dial i el dit a sobre (docs/30, docs/90).
--
-- **Per què és un fitxer a part**: `reader.lua` va arribar al sostre de 98 304 B d'un fitxer d'app (docs/30, docs/46 D6), i el que
-- s'ha partit és el que es pot dir en una frase: les pantalles d'una llista. El lector només hi demana quatre coses (docs/46, D6).
--
-- **Un ganxo no fa la feina** (docs/30, docs/90): the hook of a row runs with the app's coroutine parked and with the list in the
-- system's hands, o sigui que una fila només deixa dit què s'ha triat i el que s'ha de fer es fa al torn de l'app (`M.wanted`).

local M = {}

local kRow = 56
local kHead = 64

local ctx = nil        -- el que el lector deixa fer servir
local head = nil       -- el títol de la llista, quan n'hi ha
local list = nil       -- la llista que hi ha al vidre
local asked = nil      -- el que una fila ha demanat, fet al torn

-- **El que el lector ha de donar**: la vista, les seves portes i el que la llista necessita saber del llibre. A table and not a
-- global perquè el mòdul es pot provar sol (docs/46, D6).
function M.connect(what)
  ctx = what
  return M
end

-- **Si una llista és al vidre**: the keys and the gestures are the list's while it is, o sigui que el lector ho pregunta i no ho
-- endevina amb una còpia del seu estat (docs/30).
function M.up() return list ~= nil end

function M.release()
  if list ~= nil then list:release() end
  list = nil
  if head ~= nil then head:release() end
  head = nil
  asked = nil
end

-- **El que una fila ha demanat, fet al torn**: true when there was something to do, o sigui que el lector ho crida cada torn
-- (docs/30, docs/90).
function M.do_the_pick()
  local want = asked
  if want == nil then return false end
  asked = nil
  if type(want) == 'function' then
    want()
    return true
  end
  return false
end

-- **A list on the glass** (docs/46, C14 and C15): the rows in a `ui.list` that pages itself, each row a control of its own —the
-- dial walks them and the centre opens one, and a finger opens the row it presses—. The row that is marked is the one the reader
-- is on and the list opens on its page. It is one function because the index of a book, the pages of a chapter, the words of the
-- foot and the settings of the book are the same screen with different rows.
function M.open(what, rows, marked, pick)
  ctx.release_the_page()
  M.release()
  ctx.leave_the_page()

  head = ui.label(ctx.view().w - 40, 48)
  if head ~= nil then
    head.text = what
    head.scale = 3
    head.color = 0
    head.background = 15
    head:place(20, 12)
  end

  local height = ctx.view().h - kHead - 24
  list = ui.list(ctx.view().w - 40, height)
  if list == nil then
    ctx.build()
    return
  end

  list.row_height = kRow
  list.separator = true
  list.scale = 3
  list.background = 15
  list.text = 0
  list.dim = 8

  -- **The list opens on the page of the row that is marked**, which is the one a person wants to see.
  local per_page = height // kRow
  if per_page > 0 and marked > 0 then list.page = ((marked - 1) // per_page) + 1 end

  for i, one in ipairs(rows) do
    local entry = ui.list_entry(ctx.view().w - 40, kRow)
    if entry ~= nil then
      entry.background = 15
      entry.border = 0
      entry.separator = true
      entry.marked = (i == marked)

      local words = ui.label(ctx.view().w - 64, kRow - 8)
      if words ~= nil then
        words.text = one.title
        words.scale = 3
        words.align = 'left'
        words.color = 0
        words.background = 15
        words:place(12, 5)
        entry:add(words)
      end

      local at = i
      entry.on_click = function() pick(at) end
      list:add(entry)
    end
  end

  list:place(20, kHead)
  -- **El dial cau a la llista i després a les seves files** (docs/30): the ring is not put on a row here, because a swipe over the
  -- rows turns the page of the list on its own —the gesture goes to the control the finger began on— and a ring that starts on a
  -- row would move every walk of the keys one stop (found by the suite, 0.200.43).
  -- **The index is a box over the page of the book**: a pass that cleans without a flash is what putting a list of rows down on
  -- paper needs, and the system chooses it from what changed (0.179.5, docs/50).
  ui.present()
end

-- **L'índex del llibre** (docs/46, C14): the rows of the book's own index, with the chapter that is open marked, and the depth
-- of each entry as two letters of air —**el nivell és un espai i no una caixa**, perquè la llista és una fila de paraules i un
-- marge que es compta de lluny és el que llegeix una persona (docs/46).
function M.open_the_index()
  local toc = ctx.toc()
  if ctx.book() == nil then return end
  if #toc == 0 then
    -- **A book of one chapter has no index and none is invented** (docs/46, C14): the glass goes back to the book and a notice
    -- says why nothing happened.
    ctx.build()
    ctx.say('This book has no index', 'it has one chapter, so there is nothing to choose')
    return
  end

  local marked = 0
  for i = 1, #toc do
    if toc[i].chapter == ctx.chapter() then
      marked = i
      break
    end
  end

  local rows = {}
  for i = 1, #toc do
    local one = toc[i]
    local air = string.rep('  ', math.max(0, (one.depth or 1) - 1))
    rows[i] = { title = air .. one.title, chapter = one.chapter, at = i }
  end

  M.open('Contents', rows, marked, function(at) M.go_to_the_entry(at) end)
end

-- **Una fila de l'índex és un capítol, i potser un lloc dins del capítol** (1.1.48, docs/46 C14): `epub.anchor` is the byte of the
-- `id` the index names, o sigui que una secció dins d'un capítol ja no porta al començament. Un nom que el capítol no porta —o un
-- capítol que el llibre no té— deixa el salt al principi, que és el que feia fins ara (docs/46, C14 i C17).
function M.go_to_the_entry(at)
  local one = ctx.toc()[at]
  if one == nil then return end

  ctx.swallow_the_tap()
  M.release()

  local byte = 0
  if one.anchor ~= nil and one.anchor ~= '' then
    local where = ctx.anchor(one.chapter, one.anchor)
    if type(where) == 'number' and where > 0 then byte = where end
  end
  if ctx.open_chapter(one.chapter, byte) then return end

  ctx.shelf('the chapter "' .. one.title .. '" cannot be read')
end

-- **And the pages of the chapter, to go to one by number** (0.145.0, docs/46 C15): a row for each page the count of the chapter
-- knows, opened at the page on the glass. **The number is walked and not typed**: a field that takes a number brings the keyboard
-- band, which is 581 rows of this glass, and walking a list with the two keys is quicker and does not take the page away.
function M.open_the_pages()
  if ctx.book() == nil then return end
  if ctx.walked() < 2 then
    ctx.build()
    ctx.say('There is no page to choose', 'this chapter has one page, or its count has not landed')
    return
  end

  local rows = {}
  for k = 1, ctx.walked() do rows[k] = { title = 'Page ' .. k, at = k } end

  M.open('Pages', rows, ctx.here(), function(at) M.go_to_the_page(at) end)
end

-- **A row of the pages is a page** (0.145.0, docs/46 C15): the reader goes to the byte that page starts at, which is the table of
-- the count of the chapter (C5), and it takes the wash because a jump of ten pages is not a turn.
function M.go_to_the_page(at)
  local byte = ctx.pages()[at]
  if byte == nil then return end

  ctx.swallow_the_tap()
  M.release()
  ctx.go_to_the_byte(byte)
end

-- **And it goes back with a long press or a swipe**, the two fingers a menu also answers (docs/90): a tap is the list's, and
-- choosing a row is the other way out.
function M.close()
  if list == nil then return end
  M.release()
  ctx.build()
end

return M
