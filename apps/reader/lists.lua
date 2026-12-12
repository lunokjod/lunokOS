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

-- **Una fila es toca i per tant fa 9 mm** (docs/93): the row of a list of this system was 56 px —six millimetres, o sigui que un dit
-- l'encertava de sort— i el text de la fila era a escala 3 (21 px, 2,3 mm), que és per sota del que aquest full de disseny deixa
-- llegir. 84 px de fila i escala 4 al text: 9 mm de dit i 3 mm de lletra (docs/93).
local kRow = 84
local kHead = 104        -- la capçalera (12 + 84 + 8): the back key of nine millimetres and the air under it
local kText = 4
local kKey = 84          -- 9 mm: the key of a page of this system (docs/93)

local ctx = nil        -- el que el lector deixa fer servir
local head = nil       -- el títol de la llista, quan n'hi ha
local list = nil       -- la llista que hi ha al vidre
local asked = nil      -- el que una fila ha demanat, fet al torn
local built_at = 0     -- quan es va fer la pàgina que hi ha al vidre, en ms
-- **El que té la pàgina dels ajustos, i aquí dalt i no a la secció de baix** (1.1.50, l'amo: *«continuen sortint els desplegables»*):
-- `M.release` is defined a few lines below and a `local` declared **after** it is a global to it —Lua's rule— o sigui que la
-- pàgina dels ajustos s'assignava a una local de la secció de baix i `release` llegia un global que sempre era `nil`: no
-- alliberava mai res i els camps i els botons tornaven a sortir a cada passada del dibuixador damunt del llibre (vist a l'emulador).
local layout_fields = nil   -- els tres camps de la pàgina dels ajustos
local layout_buttons = nil  -- i els dos botons de la mateixa pàgina

-- **El dit que ha obert la pàgina no és un dit que la toca** (1.1.50, l'amo: *«back i tocar la pàgina, continuen sortint els
-- desplegables... no hauríen d'existir»*): the page is built inside the hook of the tap that chose it —the entry of the menu— and
-- the finger is still on the glass, o sigui que el sistema entrega la seua **aixecada** al primer control de la pàgina nova, que és
-- la tecla de tornar: la pàgina es tancava sola i els camps i els botons es quedaven vius damunt del llibre. `kSettle` és el
-- mateix silenci que el lector ja fa amb els gestos (`swallow_tap`), però per als controls (docs/30, docs/90).
--
-- **I el silenci és només per a la tecla de tornar** (11/12, trobat per la suite): el mateix silenci valia per a les files i per als
-- camps, i una tecla del dial premiada just després d'obrir la pàgina —el camí de les tecles, que no té cap dit a l'aire— queia dins
-- de la finestra i no feia res: `test_the_reader_turns_its_page_with_a_finger_and_with_the_keys` obria la llista i no es movia. El
-- que ha de callar és l'aixecada d'un dit, i això es buida de la cua de gestos (`drain_the_gestures`), que no toca les tecles (el lector ja té el seu `swallow_the_tap` per als seus gestos).
local kSettle = 1200

local function fresh()
  return sys.time_ms() < built_at + kSettle
end

-- **L'aixecada del dit que ha obert la pàgina es llança** (11/12): the queue of gestures is the finger's, i el que hi ha en obrir
-- una pàgina és el toc que l'ha demanada. Es buida un cop, en construir-la, i el dial queda lliure des del primer torn (docs/30, docs/90).
local function drain_the_gestures()
  if touch == nil or touch.gesture == nil then return end
  for _ = 1, 8 do
    if touch.gesture() == nil then break end
  end
end

-- **El que el lector ha de donar**: la vista, les seves portes i el que la llista necessita saber del llibre. A table and not a
-- global perquè el mòdul es pot provar sol (docs/46, D6).
function M.connect(what)
  ctx = what
  return M
end

-- **Si una llista és al vidre**: the keys and the gestures are the list's while it is, o sigui que el lector ho pregunta i no ho
-- endevina amb una còpia del seu estat (docs/30).
-- **Una pàgina d'aquest mòdul és al vidre** (1.1.50): the four lists and the page of the layout, o sigui que el lector no gira
-- full quan la fletxa de tornar hi és. Abans només comptava la llista i el peu del llibre es pintava **a sobre** de la pàgina dels
-- ajustos (vist a l'emulador: una línia de separació i el número de pàgina a sota dels botons).
function M.up() return list ~= nil or layout_fields ~= nil end

function M.release()
  if list ~= nil then list:release() end
  list = nil
  -- **Els controls de la pàgina es deixen anar tots, i les taules són declarades a dalt** (1.1.50): the locals of this module live
  -- here, a dalt, perquè `release` les ha de veure; quan eren al final del fitxer, `release` llegia un global `nil` i no alliberava
  -- res (docs/30).
  if layout_fields ~= nil then
    for i = 1, #layout_fields do layout_fields[i]:release() end
  end
  layout_fields = nil
  if layout_buttons ~= nil then
    for i = 1, #layout_buttons do layout_buttons[i]:release() end
  end
  layout_buttons = nil
  if the_picker ~= nil then the_picker:release() end
  the_picker = nil
  chosen = nil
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

-- **La capçalera de tota pàgina d'aquest mòdul: la fletxa de tornar i el títol** (1.1.50, docs/93, l'amo: *«perqué no hi ha botó de
-- back standard?»*): the `back` mark of the system inside a key of nine millimetres at the top left —the same shape the agenda's day and
-- Handwrite have—, i el títol al costat. The screens of this module had no way back but a long press, que és una cosa que una persona
-- no endevina; ara hi és la tecla que aquest sistema fa servir per això (docs/30, docs/45).
local function open_a_head(what)
  local head = ui.panel(ctx.view().w - 32, kKey, 'horizontal')
  if head == nil then return nil end
  head.gap = 12
  -- **La tecla no toca la vorada del vidre ni la barra del sistema** (docs/93 §5): the head was at `(0, 8)` —la clau enganxada a
  -- la vora esquerra i a vuit píxels de la barra—, o sigui que un dit que apuntava a la fletxa i queia una mica alt entrava a la
  -- barra del sistema i la pàgina es refeia a sota dels controls. Setze píxels de marge i dotze de aire, com la capçalera de
  -- l'Agenda (docs/30, docs/46 C21).
  head:place(16, 12)

  local back = ui.button(kKey, kKey)
  if back ~= nil then
    back.icon = 'back'
    -- **El ganxo només deixa dit què s'ha demanat** (docs/30, docs/90): tornar és tancar la llista, i això es fa al torn. **I el
    -- dit que acabava d'obrir la pàgina no compta**: la seua aixecada arriba aquí i tancava la pàgina que s'acabava d'obrir.
    back.on_click = function()
      if fresh() then return end
      asked = M.close
    end
    head:add(back)
  end

  local words = ui.label(ctx.view().w - 32 - kKey - 12, kKey)
  if words ~= nil then
    words.text = what
    words.scale = kText
    words.align = 'left'
    words.valign = 'middle'
    words.color = 0
    words.background = 15
    head:add(words)
  end
  return head
end

-- **A list on the glass** (docs/46, C14 and C15): the rows in a `ui.list` that pages itself, each row a control of its own —the
-- dial walks them and the centre opens one, and a finger opens the row it presses—. The row that is marked is the one the reader
-- is on and the list opens on its page. It is one function because the index of a book, the pages of a chapter, the words of the
-- foot and the settings of the book are the same screen with different rows.
function M.open(what, rows, marked, pick)
  ctx.release_the_page()
  M.release()
  ctx.leave_the_page()

  head = open_a_head(what)

  local height = ctx.view().h - kHead - 24
  list = ui.list(ctx.view().w - 40, height)
  if list == nil then
    ctx.build()
    return
  end

  list.row_height = kRow
  list.separator = true
  list.scale = kText
  list.background = 15
  list.text = 0
  list.dim = 8

  -- **The list opens on the page of the row that is marked**, which is the one a person wants to see.
  local per_page = height // kRow
  if per_page > 0 and marked > 0 then list.page = ((marked - 1) // per_page) + 1 end

  local wide = ctx.view().w - 40
  -- **I el dit que obria la llista tampoc no obre una fila** (1.1.50): the same lifted finger of the menu entry arrives at the row
  -- under it, i obrir un capítol sense voler-ho és el pitjor que pot fer aquesta pàgina (docs/30, docs/46 C14).
  local function row_pick(at) pick(at) end
  for i, one in ipairs(rows) do
    local entry = ui.list_entry(wide, kRow)
    if entry ~= nil then
      entry.background = 15
      entry.border = 0
      entry.separator = true
      entry.marked = (i == marked)
      local at = i

      -- **Una fila que és un interruptor és el `ui.checkbox` del sistema** (docs/93, docs/30): the words of the foot are five switches
      -- and the page drew them as a `[x]` in front of a word, que és un commutador dibuixat a mà i no el control que aquest sistema té
      -- per a això —la banda de la imatge de clipart, que es veu d'un cop d'ull i que el dial també pot tocar— (l'amo: *«uses toggles
      -- manuals quan l'UI en te? Passa tots els controls standard a controls UI.»*).
      if one.check ~= nil then
        local switch = ui.checkbox(wide - 24, kRow - 16)
        if switch ~= nil then
          -- **La banda del commutador es dibuixa amb la tinta de la vora** (docs/30): the picture of a checkbox is painted in
          -- `border` —the on state fills the capsule with it—, o sigui que `border = 0` és el commutador negre i `background = 15`
          -- el paper de la fila. Pintar-lo amb `border = 15` és una banda blanca sobre paper blanc (vist a l'emulador).
          switch.checked = one.check
          switch.background = 15
          switch.border = 0
          local words = ui.label(wide - 100, kRow - 20)
          if words ~= nil then
            words.text = one.title
            words.scale = kText
            words.align = 'left'
            words.color = 0
            words.background = 15
            words:place(76, 2)
            switch:add(words)
          end
          switch.on_change = function(self) row_pick(at) end
          switch:place(12, 8)
          entry:add(switch)
          -- **I la fila sencera també és el commutador** (docs/93, docs/30): the row of a list is what takes the finger —it was built
          -- with its own click— so a switch that only answered its own sixty pixels was a switch that answered nothing (vist a
          -- l'emulador: la fila es marcava i el commutador no es movia). The width of a row is the target and the capsule is what
          -- says the state, que és el que fa tota fila d'ajustos d'aquest sistema.
          entry.on_click = function() row_pick(at) end
        end
      else
        local words = ui.label(wide - 24, kRow - 8)
        if words ~= nil then
          words.text = one.title
          words.scale = kText
          words.align = 'left'
          words.color = 0
          words.background = 15
          words:place(12, 5)
          entry:add(words)
        end
        entry.on_click = function() row_pick(at) end
      end

      list:add(entry)
    end
  end

  list:place(20, kHead)
  -- **El dial cau a la llista i després a les seves files** (docs/30): the ring is not put on a row here, because a swipe over the
  -- rows turns the page of the list on its own —the gesture goes to the control the finger began on— and a ring that starts on a
  -- row would move every walk of the keys one stop (found by the suite, 0.200.43).
  -- **The index is a box over the page of the book**: a pass that cleans without a flash is what putting a list of rows down on
  -- paper needs, and the system chooses it from what changed (0.179.5, docs/50).
  built_at = sys.time_ms()
  drain_the_gestures()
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
-- ---------------------------------------------------------------- els ajustos del llibre

-- **La pàgina dels ajustos és UN control** (1.1.50, l'amo: *«continuen sortint els desplegables... no hauríen d'existir»*): the paper
-- and everything over it —la capçalera, els tres camps i els dos botons— in one canvas, perquè tancar-la sigui **una sola cosa**
-- que no pot quedar-se a mitges. Amb una taula de controls solts, un tancament que arriba mentre la pàgina s'està fent deixa viu
-- tot el que encara no s'havia desat, i el dibuixador ho torna a pintar a sobre del llibre a cada passada (vist a l'emulador).
local the_picker = nil      -- la targeta d'un dels tres, quan és oberta
local chosen = nil          -- el que la targeta ha triat, fet al torn

-- **Una pàgina d'ajustos amb els controls del sistema, i no una llista de títols** (1.1.50, docs/93, l'amo: *«i la vista Layout ?
-- perqué no son controls UI ¿?»*): the layout of a book were five rows of a list —`Margin 4`, o sigui un títol amb un número i res
-- que sembli un control, i el toc obria una targeta sense dir-ho—. Ara és el que aquest sistema fa servir per a un número: tres
-- `ui.selector`, amb el nom a l'esquerra i el valor amb la fletxa a la dreta, que obren la targeta del sistema (`ui.picker`), i dos
-- `ui.button` de debò per a on es desa el que s'ha triat. Les mides són les de la norma: fila i tecla de 84 px (9 mm), lletra escala 4
-- (2,5 mm de caixa alta).
-- **Una fila del desplegable és més curta que la d'una llista de pàgina** (docs/93: 9 mm per a un dit, però ací les tries són un
-- número i la llista sencera ha de cabre sota el camp): 56 px i lletra a escala 4, que és el que fa la llista de pàgines.
local kPickRow = 56

-- **On és el camp `i`**: la llista del desplegable es posa just a sota seu.
local function field_y(i)
  return kHead + 4 + (i - 1) * (kRow + 8) + kRow
end

function M.open_the_layout()
  ctx.release_the_page()
  M.release()
  ctx.leave_the_page()

  local view = ctx.view()
  local wide = view.w - 32

  -- **La pàgina es fa com la dels ajustos del sistema i no d'una altra manera** (1.1.50, l'amo: *«perqué FAS COSES DIFERENTS AMB
  -- ELS CONTROLS UI?»*): the paper is washed whole and the controls are placed on the page —the head, the three fields, the two
  -- buttons— **a l'arrel, com fa `settings.lua`**, and the card of a field is put there too, la darrera, que és el que fa que quedi
  -- per davant de tot. Res de canvas propi: un pare que només té aquesta pàgina és una manera de fer les coses que no té cap altra
  -- app (docs/30, docs/90).
  ui.clear(15)

  head = open_a_head('Layout')
  if head ~= nil then head:place(16, 12) end

  local rows = ctx.layout_rows()
  layout_fields = {}
  local top = kHead + 4
  for i = 1, #rows do
    local one = ui.selector(2, 2)
    if one == nil then break end
    one.label = rows[i].label
    one.items = rows[i].items
    one.index = rows[i].index
    one.empty = '-'
    one:resize(wide, kRow)
    one:place(16, top + (i - 1) * (kRow + 8))
    -- **El camp només deixa dit quin s'ha obert**: obrir la targeta aquí seria obrir-la dins del toc que la demana (docs/30, docs/90).
    one.on_open = function() asked = function() M.pick_for(i) end end
    layout_fields[i] = one
  end

  local y = top + #layout_fields * (kRow + 8) + 8
  local where = { { title = 'For every book', every = true }, { title = 'This book only', every = false } }
  layout_buttons = {}
  for i = 1, #where do
    local one = ui.button(2, 2)
    if one == nil then break end
    one.title = where[i].title
    one:resize(wide, kKey)
    one:place(16, y + (i - 1) * (kKey + 8))
    local every = where[i].every
    one.on_click = function() asked = function() ctx.layout_save(every) end end
    layout_buttons[i] = one
  end

  built_at = sys.time_ms()
  drain_the_gestures()
  ui.present()
end

-- **La targeta d'un dels tres números**: the title of that number, the steps it can have and the one it has now, which is the card
-- the system already has for choosing a value (docs/30, docs/45).
function M.pick_for(i)
  local rows = ctx.layout_rows()
  if rows[i] == nil then return false end
  local field = layout_fields[i]
  if field == nil then return false end
  -- **El valor es tria amb el `ui.picker` del sistema i no amb un menú** (11/12): a menu of this system marks the row the dial
  -- is on and only while the ring is on the glass, so the card of a number did not say which number the book has and the
  -- next person read three values and chose blind. El `picker` és el control de «tria un valor d'una llista»: diu el nom del
  -- camp a dalt, marca el triat amb una banda de tinta sempre i, si no hi caben, en fa pàgines amb les seues dues tecles — i és
  -- el mateix que fan els ajustos del sistema per a la seua hora (docs/30, docs/90).
  local view = ctx.view()
  local x, y = 16, field_y(i)
  local wide = view.w - 32
  -- **La caixa ha de cabre una fila per tria i la banda del títol**: `picker_grid` reparteix en columnes **només** quan les
  -- tries no hi caben dretes, o sigui que la forma del desplegable la decideix aquesta altura (docs/30, docs/90).
  local tall = #rows[i].items * (kPickRow + 8) + 96
  if tall > view.h - y - 10 then tall = view.h - y - 10 end
  if y + tall > view.h then y = view.h - tall end
  local menu = ui.picker(wide, tall)
  if menu == nil then return false end
  menu.title = rows[i].label
  menu.items = rows[i].items
  menu.index = rows[i].index
  menu.scale = kText
  menu:place(x, y)
  menu.on_pick = function(self, which) chosen = { at = i, which = which } end
  menu.on_cancel = function() chosen = { at = i, which = nil } end
  the_picker = menu
  field.choosing = true
  if ui.focus ~= nil then ui.focus(menu) end
  ui.present('gc16')
  return true
end

-- **El que la targeta ha triat, fet al torn**: the number goes to this book's file, the card goes and the page is put up again with
-- the value it has now, que és el que fa que un toc es vegi (docs/46, C21).
function M.do_the_layout_choice()
  local what = chosen
  if what == nil then return false end
  chosen = nil
  if the_picker ~= nil then
    the_picker:release()
    the_picker = nil
  end
  if what.which ~= nil then ctx.layout_took(what.at, what.which) end
  -- **La pàgina es torna a fer sempre** (1.1.50): a card that was closed by a finger outside of it leaves the field it opened as it
  -- was, and the page that comes back is the one that says the value it has (docs/46, C21).
  M.open_the_layout()
  return true
end

function M.close()
  if list == nil and layout_fields == nil then return end
  M.release()
  ctx.build()
end

return M
