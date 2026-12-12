-- marks: **les anotacions d'una pàgina de llibre** (1.1.48, docs/46 C17) —triar un tros amb dues pitjades llargues, subratllar-lo,
-- escriure-hi una nota, i la llista del que el llibre té marcat—.
--
-- **Aquest fitxer és una part de l'app i no una altra app**: the reader gives it the page that is up, the corner it paints in and
-- the two levels of ink, i el que torna és un tros de bytes que la pàgina sap pintar (`epub.mark`) i un fitxer per llibre
-- (`notes`). Res d'aquí toca el llibre ni la posició de lectura: un subratllat no és on ets (docs/46, C17).
--
-- **Per què és un fitxer a part**: `reader.lua` va arribar al sostre de 98 304 B d'un fitxer d'app (docs/30, docs/46 D6), i el que
-- s'ha partit és el que es pot dir en una frase: les anotacions tenen el seu estat, el seu dibuix i les seves targetes, i el
-- lector només els demana tres coses —què hi ha sota el dit, què s'ha de fer i quines ratlles s'han de pintar— (docs/46, D6).
--
-- **La tria és de dues pitjades llargues i no d'una fregada** (docs/46, C3): la fregada ja és passar pàgina i un gest no es pot
-- gastar dues vegades; la primera pitjada llarga obre el tros amb la paraula que hi ha sota el dit i la segona el tanca, i aleshores
-- surt la targeta del que se'n pot fer. **El peu diu com s'acaba** mentre es tria, perquè una pitjada que sembla no fer res és pitjor
-- que una que ho diu.

local notes = require('notes')

local M = {}

local ctx = nil        -- el que el lector deixa fer servir: la pàgina, el dibuix i les dues tintes
local marks = {}       -- les anotacions del llibre obert
local pick = nil       -- { chapter =, from =, to = } mentre es tria
local card = nil       -- la targeta de les accions, mentre és al vidre
local wanted = nil     -- el que la targeta ha demanat, fet al torn
local note_card = nil  -- la targeta que escriu una nota
local note_box = nil   -- la seva caixa

-- **El que el lector ha de donar**: six questions and one door. A table and not a global perquè el mòdul es pot provar sol i el
-- lector no ha de saber on viu res d'això (docs/46, D6).
function M.connect(what)
  ctx = what
  return M
end

function M.load(path)
  marks = notes.load(path)
  pick = nil
  return marks
end

function M.forget()
  marks, pick = {}, nil
end

-- **Si s'està triant**: el peu ho diu amb aquesta pregunta i no amb una còpia del seu estat (docs/30).
function M.picking() return pick ~= nil end

-- **Les ratlles del que està desat i del que s'està triant**, a la pàgina que hi ha composta: `epub.mark` camina els ítems de la
-- pàgina i pinta sota les paraules del tros, o sigui que aquest fitxer no ha de saber on cau res (docs/46, A3).
function M.paint()
  if ctx == nil then return end
  local page = ctx.page()
  if page == nil or page.screen == nil or page.chapter == nil or page.next == nil then return end

  local ink = ctx.ink()
  local here = notes.on_the_page(marks, page.chapter, page.from, page.next)
  for i = 1, #here do epub.mark(page.screen, here[i].at, here[i].to, ink) end
  if pick ~= nil and pick.chapter == page.chapter then
    local first, last = pick.from, pick.to
    if first > last then first, last = last, first end
    epub.mark(page.screen, first, last, ink)
  end
end

local function release_card()
  if card ~= nil then
    card:release()
    card = nil
  end
end

local function a_card(items, on_what)
  -- **La targeta és tan alta com les seues portes** (11/12, trobat al vidre): a hundred and seventy pixels were two rows, so the
  -- three doors of a selection came out in two columns with `Highl…` cut. The row is the system's own arithmetic —a line of the
  -- face plus twenty, never under fifty-two, which is what a fingertip needs— and the card keeps sixteen pixels of paper above
  -- the rows and below them (docs/90).
  local row = math.max(ui.line_height(4) + 20, 52)
  local one = ui.menu(ctx.width() - 2 * ctx.margin(), #items * row + 36)
  if one == nil then return nil end
  one.items = items
  one.index = 1
  one.color = ctx.ink()
  one.background = ctx.paper()
  one.dim = 8
  one.on_pick = function(self, which) on_what(which) end
  return one
end

-- **La targeta del que es pot fer amb el tros triat**: les tres portes del lector del paper. Un subratllat i una nota són el mateix
-- tros de bytes i el que els separa és si porta paraules escrites (docs/46, C17).
local function open_the_card()
  if card ~= nil or pick == nil then return end

  local one = a_card({ 'Highlight', 'Note', 'Cancel' }, function(which) wanted = which end)
  if one == nil then return end
  -- **I el dit de fora la tanca el sistema i aquesta pàgina ho ha de saber** (docs/30): a card the page still holds after it is
  -- gone is a card that cannot be opened again.
  one.on_cancel = function()
    card = nil
    pick = nil
    ctx.build()
  end
  card = one
  one:place(ctx.margin(), ctx.height() // 3)
  if ui.focus ~= nil then ui.focus(one) end
  ui.present()
end

-- **La porta de la nota**: una caixa sobre el paper i la banda del teclat del sistema. El text del tros ja hi és —`epub.text_of`
-- en treu les paraules del capítol— i el que s'hi afegeix és el que la persona escriu (docs/46, C17).
local function close_the_note(keep)
  local kb = (ui.keyboard ~= nil) and ui.keyboard() or nil
  if kb ~= nil then kb:hide() end
  if note_card ~= nil then note_card:release() end
  note_card, note_box = nil, nil
  if not keep then pick = nil end
  ctx.build()
end

-- **Una nota sense paraules escrites és un subratllat** (1.1.48, docs/46 C17): the person opened the note card, looked at the
-- range and left the box as it was, o sigui que el que es desa és el que hi ha —una ratlla— i no una nota buida que la llista
-- hauria d'ensenyar com un tros de text que no diu res (docs/46).
local function save_the_note()
  if pick == nil or note_box == nil then return end

  local first, last = math.min(pick.from, pick.to), math.max(pick.from, pick.to)
  local said = note_box.text or ''
  local one = {
    chapter = pick.chapter,
    at = first,
    to = last,
    kind = (said == '') and notes.kLine or notes.kNote,
    stamp = (time.now ~= nil) and time.now() or 0,
    text = epub.text_of(first, last),
    note = said,
  }
  local list, ok = notes.add(ctx.path(), marks, one)
  marks = list
  console.print(string.format('reader: note saved at bytes %d..%d, %d in the book, file %s', one.at, one.to, #marks,
                              ok and 'written' or 'NOT written'))
  if not ok then ctx.say('The note could not be written', 'the file of the marks could not be written to') end
  close_the_note(false)
end

local function open_the_note()
  if pick == nil then return end

  local width = ctx.width() - 2 * ctx.margin()
  local sheet = ui.panel(width, ctx.height() // 2, 'vertical')
  if sheet == nil then return end
  sheet.padding = 16
  sheet.gap = 10
  sheet.modal = true
  sheet.background = ctx.paper()

  local title = ui.label(width - 32, 44)
  if title ~= nil then
    title.text = 'Note'
    title.scale = 4
    title.align = 'left'
    title.color = ctx.ink()
    title.background = ctx.paper()
    sheet:add(title)
  end

  note_box = ui.textbox(width - 32, 120)
  if note_box ~= nil then
    note_box.text = ''
    sheet:add(note_box)
  end

  local row = ui.panel(width - 32, 56, 'horizontal')
  if row ~= nil then
    row.gap = 8
    sheet:add(row)
    local yes = ui.button((width - 40) // 2, 56)
    if yes ~= nil then
      yes.title = 'Save'
      yes.primary = true
      yes.scale = 3
      yes.on_click = function() wanted = 'Save' end
      row:add(yes)
    end
    local no = ui.button((width - 40) // 2, 56)
    if no ~= nil then
      no.title = 'Cancel'
      no.scale = 3
      no.on_click = function() wanted = 'Close' end
      row:add(no)
    end
  end

  sheet:place(ctx.margin(), ctx.height() // 6)
  note_card = sheet
  release_card()

  -- **La banda del teclat, que és del sistema**: the box takes keys and the band comes up, i el lector no ha de tornar a maquetar
  -- el llibre mentre la targeta és a sobre (és el que `M.painting()` diu a `on_resize`, docs/46, C17).
  if note_box ~= nil then
    local kb = (ui.keyboard ~= nil) and ui.keyboard() or nil
    if kb ~= nil then
      kb.target = note_box
      kb:show('alpha')
    end
  end
  if ui.focus ~= nil then ui.focus(note_box) end
  ui.present('gc16')
end

-- **Si una targeta d'aquest fitxer és al vidre**: `on_resize` ho pregunta per no tornar a fer el llibre sota la targeta quan el
-- que ha canviat és la banda del teclat (docs/30, docs/46).
function M.busy()
  return note_card ~= nil or card ~= nil
end

-- **El que la targeta ha demanat, fet al torn** (docs/30, docs/90): the hook of a card runs with the app's coroutine parked and
-- with the card in the system's hands, o sigui que el que es fa aquí és desar la tria i fer-la quan el dibuixador ja no hi és.
function M.do_the_pick()
  local want = wanted
  if want == nil then return false end
  wanted = nil

  -- **La targeta d'una fila de la llista**: `Go to it` is the byte the mark starts at i `Delete it` és el fitxer escrit sense
  -- ella, o sigui que el que queda al disc és el que la llista diu (docs/46, C17).
  if type(want) == 'table' then
    release_card()
    local one = marks[want.at]
    if one == nil then return true end
    if want.what == 1 then
      if ctx.go(one.chapter, one.at) then return true end
      ctx.say('The chapter of that mark cannot be read', 'the book does not carry that chapter any more')
      return true
    end
    if want.what == 2 then
      marks = notes.remove(ctx.path(), marks, want.at)
      console.print(string.format('reader: mark removed, %d in the book', #marks))
      M.open_the_list()
      return true
    end
    M.open_the_list()
    return true
  end

  if want == 'Close' then
    close_the_note(false)
    return true
  end
  if want == 'Save' then
    save_the_note()
    return true
  end
  if want == 'Cancel' then
    release_card()
    pick = nil
    ctx.build()
    return true
  end
  if pick == nil then return false end

  local first, last = math.min(pick.from, pick.to), math.max(pick.from, pick.to)
  local one = {
    chapter = pick.chapter,
    at = first,
    to = last,
    kind = notes.kLine,
    stamp = (time.now ~= nil) and time.now() or 0,
    text = epub.text_of(first, last),
    note = '',
  }
  release_card()
  pick = nil
  local list, ok = notes.add(ctx.path(), marks, one)
  marks = list
  console.print(string.format('reader: mark saved at bytes %d..%d, %d in the book, file %s', one.at, one.to, #marks,
                              ok and 'written' or 'NOT written'))
  if not ok then ctx.say('The mark could not be written', 'the file of the marks could not be written to') end
  ctx.build()
  return true
end

-- **Una pitjada llarga sobre el text tria una paraula**: the word under the finger is the one the page says is there —not a box
-- this file guessed— i la segona tanca el tros. Fora del text la pitjada és el menú del lector, que és el que era (docs/46, C3).
function M.pick_at(x, y)
  if ctx == nil or ctx.book() == nil or ctx.cover() then return false end

  local word = epub.word((x or 0) - ctx.margin(), y or 0)
  -- **Una pitjada que no cau enlloc ho diu al registre** (1.1.48): the page falls back to the menu, i un cas que ho mira des del
  -- registre necessita saber si el dit va caure al paper o entre dues paraules —no és el mateix un lector trencat que un dit que
  -- s'ha desviat deu píxels (docs/80).
  if word == nil then
    console.print(string.format('reader: no word under the finger at %d,%d', math.floor(x or 0), math.floor(y or 0)))
    return false
  end
  local page = ctx.page()
  if page == nil then return false end

  if pick == nil then
    pick = { chapter = page.chapter, from = word.at, to = word.after }
    console.print(string.format('reader: the range opens at byte %d', word.at))
    ctx.build()
    return true
  end

  if word.after <= pick.from then
    pick.to = pick.from
    pick.from = word.at
  else
    pick.to = word.after
  end
  console.print(string.format('reader: the range closes at bytes %d..%d', pick.from, pick.to))
  ctx.build()
  open_the_card()
  return true
end

-- **La llista de les anotacions del llibre**: a row for each mark, with the chapter it is in, the words it has and, if it is a
-- note, the note. Picking one asks what to do with it —una anotació que no es pot treure és una anotació que es queda per sempre—
-- i les dues portes són anar-hi i esborrar-la (docs/46, C17).
function M.open_the_list()
  if ctx == nil then return end
  if ctx.book() == nil then return end
  if #marks == 0 then
    ctx.build()
    ctx.say('This book has no marks', 'hold a word on the page to underline it or to write a note')
    return
  end

  local rows = {}
  local chapters = ctx.chapters()
  for i = 1, #marks do
    local one = marks[i]
    local which = 1
    for k = 1, #chapters do
      if chapters[k] == one.chapter then which = k end
    end
    local words = (one.note ~= '' and one.note) or one.text
    if words == '' then words = 'bookmark' end
    rows[i] = { title = string.format('%d  %s', which, words), at = i }
  end

  ctx.list('Marks', rows, 0, function(at)
    if marks[at] == nil then return end
    local one = a_card({ 'Go to it', 'Delete it', 'Cancel' }, function(which)
      wanted = { what = which, at = at }
    end)
    if one == nil then return end
    one.on_cancel = function() card = nil end
    card = one
    one:place(ctx.margin(), ctx.height() // 3)
    if ui.focus ~= nil then ui.focus(one) end
    ui.present()
  end)
end

return M
