-- sudoku: el nou per nou, amb el dit i prou (docs/45).
--
-- **No hi ha teclat**: a cell is chosen with a tap and the digit with another one —a pad of ten keys under the board, the nine
-- and the eraser—, perquè aquesta pàgina és un joc en una placa on l'única entrada és un dit (docs/30, docs/45). El peu té les
-- tres portes de la partida: `New` (una altra graella del mateix nivell), el nom del nivell (que el canvia) i `Pencil` (les
-- marques de llapis a la casella triada).
--
-- **El puzle és una graella resolta amb forats** (0.1.0): there is no generator with a uniqueness check —that is a book's work
-- and not a game's—, o sigui que cada partida treu les caselles d'una graella resolta que és la de sempre, i **el número de la
-- partida decideix quines**. És honest i és curt: una graella amb dues solucions és una graella que aquest joc accepta, perquè el
-- que valida és la regla —cap xifra repetida a la fila, a la columna ni al quadre— i no una solució que el joc tingui a la butxaca.
--
-- **La partida és dada i la forma de la pàgina és `state`** (docs/30, docs/45): the board, the clues and the pencil marks live in
-- the app's own file (`fs.data('game.txt')`) and come back where they were —a partida is data and a restart keeps it—; the cell
-- with the ring and the pencil switch are the shape of the page and go to `sys.session('state', 1024)`.

local board = sys.caps()
if not board.display then
  console.print('sudoku: this board has no glass')
  return
end

-- **Els tres tocs no tanquen una partida** (0.190.254, l'amo: *«Desactiva els 3 tocs sobre el Tetris, l'Snake i qualsevol joc que no
-- el tingui desactivat»*): the page reads every tap, so the gesture is hers and the ways out are the middle key and the card of the
-- system (docs/30).
if touch ~= nil and touch.triple_tap_close ~= nil then touch.triple_tap_close(false) end

-- **La graella del llibre, una sola**: nine of each digit in every row, every column and every box, and the game takes cells out of
-- it. El número de la partida tria quines, o sigui que la mateixa partida torna a ser la mateixa graella.
local kSolved = '534678912672195348198342567859761423426853791713924856961537284287419635345286179'
local kLevels = { { name = 'Easy', taken = 40 }, { name = 'Medium', taken = 48 }, { name = 'Hard', taken = 54 } }

-- **The ink of a page**: level 0 is the black of the glass and 15 is its paper (16 levels, docs/50). A clue is the ink of the book
-- and a digit of the person is a softer one, so a page read quickly says which numbers were given.
local kPaper = 15
local kInk = 0
local kOurs = 4
local kThin = 8
local kMark = 12
local kNotes = 6

-- **Dues files de cinc tecles i no una de deu** (0.200.36): a button keeps sixteen pixels on each side for its word —it is the
-- system's own margin, the one that stops a tag from cutting the word— o sigui que deu tecles en una fila de 540 píxels deixen
-- **catorze** per a la xifra i el botó la talla amb `...`. Amb cinc per fila la tecla fa noranta-set i la xifra hi cap a escala tres,
-- i de pas és un dit més còmode (docs/30, docs/90).
local kPadKeyH = 64
local kPadPerRow = 5
local kPadRows = 2
local kPadGap = 4
local kFootH = 44
local kStateBytes = 1024
local kLayout = 'v1'
local kFileName = 'game.txt'

-- ---------------------------------------------------------------- the game (data, docs/30)

local game = nil          -- { level, number, given[81], value[81], notes[81] }
local sel = 0             -- the cell with the ring, zero for none
local pencil = false      -- the pad writes candidates and not digits
-- **Una pàgina que no diu res és una pàgina que no ha sentit el dit** (0.200.27, l'amo: *«no puc posar cap número al tauler»*):
-- a clue is not the person's and a digit with no cell under the ring has nowhere to go, i les dues coses passaven en silenci —el
-- pad no feia res i no hi havia manera de saber si el dit havia arribat—. El títol diu el que ha passat fins al toc següent.
local said = ''

-- **El mateix número, la mateixa graella** (docs/45): a linear congruential step per cell, and the `taken` lowest of them are the
-- holes. No `math.random`, que en una app que ha de tornar amb la partida a dins és una tirada que no es pot repetir.
local function step(seed)
  local s = (seed * 1664525 + 1013904223) % 4294967296
  return (s < 0) and (s + 4294967296) or s
end

local function make_a_game(level, number)
  if level < 1 then level = 1 end
  if level > #kLevels then level = #kLevels end
  local lv = kLevels[level]
  local keys = {}
  local seed = (number * 2654435761 + level * 40503) % 4294967296
  for i = 1, 81 do
    seed = step(seed)
    keys[i] = { i = i, k = seed }
  end
  table.sort(keys, function (a, b)
    if a.k == b.k then return a.i < b.i end
    return a.k < b.k
  end)
  local hole = {}
  for n = 1, lv.taken do hole[keys[n].i] = true end

  local g = { level = level, number = number, given = {}, value = {}, notes = {} }
  for i = 1, 81 do
    local digit = tonumber(kSolved:sub(i, i)) or 0
    g.given[i] = not hole[i]
    g.value[i] = hole[i] and 0 or digit
    g.notes[i] = 0
  end
  return g
end

-- **A digit answers to the three rules of the page**: the row, the column and the box, and nothing else. El que el joc no mira és
-- si la graella té una altra solució, que és el que deia la capçalera.
local function twice(i)
  local v = game.value[i]
  if v == 0 then return false end
  local row = (i - 1) // 9
  local col = (i - 1) % 9
  for n = 0, 8 do
    local j = row * 9 + n + 1
    if j ~= i and game.value[j] == v then return true end
    local k = n * 9 + col + 1
    if k ~= i and game.value[k] == v then return true end
  end
  local br = (row // 3) * 3
  local bc = (col // 3) * 3
  for dr = 0, 2 do
    for dc = 0, 2 do
      local j = (br + dr) * 9 + (bc + dc) + 1
      if j ~= i and game.value[j] == v then return true end
    end
  end
  return false
end

local function solved()
  for i = 1, 81 do
    if game.value[i] == 0 or twice(i) then return false end
  end
  return true
end

local function how_many_left()
  local n = 0
  for i = 1, 81 do
    if game.value[i] == 0 then n = n + 1 end
  end
  return n
end

local function bit(i, digit)
  local weight = 2 ^ (digit - 1)
  return math.floor(game.notes[i] / weight) % 2 == 1
end

local function notes_text(i)
  local s = ''
  for digit = 1, 9 do
    if bit(i, digit) then s = s .. digit end
  end
  return s
end

-- ---------------------------------------------------------------- the game on the disk (docs/30)

local function ground()
  local folder = fs.data()
  if folder ~= nil then pcall(fs.mkdir, folder) end
  return folder
end

local function save()
  if ground() == nil or game == nil then return false end
  local givens, values, marks = {}, {}, {}
  for i = 1, 81 do
    givens[i] = game.given[i] and '1' or '0'
    values[i] = tostring(game.value[i] % 10)
    marks[i] = string.format('%x', game.notes[i] % 16)
  end
  local body = table.concat({
    'v1',
    string.format('%d %d', game.level, game.number),
    table.concat(values),
    table.concat(givens),
    table.concat(marks),
  }, '\n')
  local written, why = fs.write(fs.data(kFileName), body)
  if written == nil then
    console.print(string.format('sudoku: the game stays in the memory (%s)', tostring(why and why.code or '?')))
    return false
  end
  return true
end

local function read_lines(text)
  local lines = {}
  for line in (text .. '\n'):gmatch('([^\n]*)\n') do
    lines[#lines + 1] = line
  end
  return lines
end

local function load()
  if ground() == nil then return nil end
  local text = fs.read(fs.data(kFileName))
  if type(text) ~= 'string' or text == '' then return nil end
  local lines = read_lines(text)
  if lines[1] ~= 'v1' or #lines < 5 then return nil end
  local level, number = lines[2]:match('(%d+)%s+(%d+)')
  level, number = tonumber(level), tonumber(number)
  if level == nil or number == nil then return nil end
  local values, givens, marks = lines[3], lines[4], lines[5]
  if #values ~= 81 or #givens ~= 81 or #marks ~= 81 then return nil end

  local g = { level = level, number = number, given = {}, value = {}, notes = {} }
  for i = 1, 81 do
    g.value[i] = tonumber(values:sub(i, i)) or 0
    g.given[i] = givens:sub(i, i) == '1'
    g.notes[i] = tonumber(marks:sub(i, i), 16) or 0
  end
  return g
end

-- ---------------------------------------------------------------- the shape of the view (`state`, docs/30)

local state_block = nil

local function the_state()
  -- **Un bloc que el sistema s'ha quedat no es pot fer servir** (0.192.55): `clear()`, `write()` i `read()` on a block that is gone
  -- raise `the session memory was given back` and end the app, so it is asked again and the page is built as if it were the first.
  if state_block ~= nil and not state_block:alive() then state_block = nil end
  if state_block == nil then
    local block = sys.session('state', kStateBytes)
    if block == nil then return nil end
    state_block = block
  end
  return state_block
end

local function save_state()
  local block = the_state()
  if block == nil then return false end
  block:clear()
  block:write(0, string.format('%s\nsel=%d\npencil=%d', kLayout, sel, pencil and 1 or 0))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local layout, cell, pen = body:match('^(%S+)\nsel=(%d+)\npencil=(%d+)')
  if layout ~= kLayout then return nil end
  cell, pen = tonumber(cell), tonumber(pen)
  if cell == nil then return nil end
  -- **El que es llegeix es valora** (docs/30): a cell that the board does not have is not a ring, it is a page with none.
  if cell < 0 or cell > 81 then cell = 0 end
  return { sel = cell, pencil = (pen or 0) ~= 0 }
end

-- ---------------------------------------------------------------- the page (docs/30, docs/90)

local W, H = 0, 0
local cell, side, bx, by, padY, keyW, footY = 0, 0, 0, 0, 0, 0, 0

-- **Els controls són controls i no dibuixos** (0.200.36, l'amo: *«les apps noves no usen UI, veig molts botons falsos fets manualment»*):
-- the pad, the three doors of the foot and the line of the title are `ui.button` and `ui.label`, o sigui que el sistema els pinta amb el
-- pes del marc, el relleu del premut i el doble marc del focus, els mesura amb la seva cara i els talla amb `...` —i la banda del títol
-- s'esborra sola quan la paraula canvia, perquè un label és opac i pinta el seu marc sencer—. **Es `focusable = false` com a l'Snake i al
-- Tetris**: aquesta pàgina llegeix el dit a `tap_at` i el dial no hi ha de fer res (docs/30, docs/45, docs/90).
local title_ctl = nil
local pad_ctl = {}
local new_ctl, level_ctl, pencil_ctl = nil, nil, nil
-- **Les portes es col·loquen des de `measure` i es fan aquí baix** (i per això la declaració va davant): a Lua una `local function` que ve
-- després no existeix per a qui la crida abans, i el que sortiria és `attempt to call a nil value` a la primera pàgina (docs/30).
local place_the_controls

local function measure(w, h)
  local m = math.max(6, w // 30)
  local title = ui.line_height(2) + m
  local padH = kPadRows * kPadKeyH + (kPadRows - 1) * kPadGap
  local room = h - title - padH - kFootH - 3 * m
  side = math.min(w - 2 * m, room)
  cell = math.max(8, side // 9)
  side = cell * 9
  bx = (w - side) // 2
  by = title + m
  padY = by + side + m
  keyW = math.max(16, (w - 2 * m - (kPadPerRow - 1) * kPadGap) // kPadPerRow)
  footY = padY + padH + m
  place_the_controls()
end

local function cell_at(i)
  local row = (i - 1) // 9
  local col = (i - 1) % 9
  return bx + col * cell, by + row * cell
end

local function say(x, y, w, text, scale, level, mode)
  local width = ui.text_width(text, scale)
  ui.text(x + (w - width) // 2, y, text, scale, level, mode)
end

local function paint_cell(i, mode)
  local x, y = cell_at(i)
  local background = kPaper
  if sel == i then
    background = kMark
  elseif twice(i) then
    background = kMark
  end
  ui.rect(x + 1, y + 1, cell - 2, cell - 2, background, mode)
  if game.value[i] ~= 0 then
    local level = game.given[i] and kInk or kOurs
    if twice(i) then level = kInk end
    local scale = math.max(1, cell // 22)
    local line = ui.line_height(scale)
    say(x, y + (cell - line) // 2, cell, tostring(game.value[i]), scale, level, mode)
  elseif game.notes[i] ~= 0 then
    ui.text(x + 3, y + 3, notes_text(i), 1, kNotes, mode)
  end
end

local function paint_board(mode)
  ui.rect(bx, by, side, side, kPaper, mode)
  for n = 1, 8 do
    local level = (n % 3 == 0) and kInk or kThin
    ui.rect(bx + n * cell, by, 1, side, level, mode)
    ui.rect(bx, by + n * cell, side, 1, level, mode)
  end
  ui.frame(bx, by, side, side, kInk, mode)
  for i = 1, 81 do
    paint_cell(i, mode)
  end
  if sel ~= 0 then
    local x, y = cell_at(sel)
    ui.frame(x, y, cell, cell, kInk, mode)
  end
end

-- **Les deu tecles i les tres portes, fetes i col·locades** (0.200.36): one call on the first page and another on every resize, i el
-- que el botó diu ho posa `say_the_title` i `say_the_pencil`. El sistema pinta el marc i el títol, i la premsa del dit és la seva
-- (docs/30, docs/90).
function place_the_controls()
  local m = math.max(6, W // 30)
  local band = by - m
  if band < 1 then band = 1 end
  if title_ctl == nil then
    title_ctl = ui.label(W, band)
    if title_ctl ~= nil then
      title_ctl.align = 'center'
      title_ctl.valign = 'middle'
      title_ctl.scale = 2
      title_ctl.background = kPaper
      title_ctl.color = kThin
    end
  else
    title_ctl:resize(W, band)
  end
  if title_ctl ~= nil then title_ctl:place(0, 0) end

  for n = 1, 10 do
    if pad_ctl[n] == nil then
      pad_ctl[n] = ui.button(keyW, kPadKeyH)
      if pad_ctl[n] ~= nil then
        pad_ctl[n].focusable = false
        pad_ctl[n].scale = (n <= 9) and 3 or 2
        pad_ctl[n].title = (n <= 9) and tostring(n) or 'X'
      end
    else
      pad_ctl[n]:resize(keyW, kPadKeyH)
    end
    if pad_ctl[n] ~= nil then
      local row = (n - 1) // kPadPerRow
      local col = (n - 1) % kPadPerRow
      pad_ctl[n]:place(m + col * (keyW + kPadGap), padY + row * (kPadKeyH + kPadGap))
    end
  end

  local third = (W - 2 * m) // 3
  if new_ctl == nil then
    new_ctl = ui.button(third - 4, kFootH)
    if new_ctl ~= nil then
      new_ctl.focusable = false
      new_ctl.scale = 2
      new_ctl.title = 'New'
    end
  else
    new_ctl:resize(third - 4, kFootH)
  end
  if new_ctl ~= nil then new_ctl:place(m, footY) end

  if level_ctl == nil then
    level_ctl = ui.button(third - 4, kFootH)
    if level_ctl ~= nil then
      level_ctl.focusable = false
      level_ctl.scale = 2
    end
  else
    level_ctl:resize(third - 4, kFootH)
  end
  if level_ctl ~= nil then
    level_ctl.title = kLevels[game.level].name
    level_ctl:place(m + third, footY)
  end

  if pencil_ctl == nil then
    pencil_ctl = ui.button(third, kFootH)
    if pencil_ctl ~= nil then
      pencil_ctl.focusable = false
      pencil_ctl.scale = 2
    end
  else
    pencil_ctl:resize(third, kFootH)
  end
  if pencil_ctl ~= nil then pencil_ctl:place(m + 2 * third, footY) end
end

-- **El que diu el títol, al label** (0.200.36): the words are the control's and the control paints its whole frame when they change,
-- o sigui que la paraula d'abans no queda a sota de la nova —que era el que passava dibuixant-la a mà (docs/30, docs/50).
-- **Una paraula més curta deixa la cua de l'anterior a la banda** (0.200.52): the label paints its whole frame but goes out with
-- the cheap pass, i `Sudoku - Pick a cell first` → `Sudoku - 39 to go` deixava `Pick a cell first` als costats del títol nou. La
-- funció diu si el mot ha canviat i qui la crida ho pinta amb `gl16`, que neteja la banda amb un sol parpelleig (docs/30, docs/50).
local title_said = ''
local title_changed = false

local function say_the_title()
  if title_ctl == nil then return false end
  local word = solved() and 'Solved!' or string.format('%d to go', how_many_left())
  if said ~= '' then word = said end
  title_ctl.text = 'Sudoku - ' .. word
  title_ctl.color = solved() and kInk or kThin
  title_changed = (title_ctl.text ~= title_said)
  title_said = title_ctl.text
  return title_changed
end

-- **I el commutador del llapis, dit al seu botó**: the word changes with the switch, i el to també, perquè un botó que està encès
-- s'ha de veure encès (docs/30, docs/90).
local function say_the_pencil()
  if pencil_ctl == nil then return end
  pencil_ctl.title = pencil and 'Pencil on' or 'Pencil'
  pencil_ctl.color = pencil and kInk or kThin
end

local function paint_all(mode)
  ui.clear(kPaper, mode)
  paint_board(mode)
  say_the_title()
  say_the_pencil()
  ui.present(mode)
end

-- ---------------------------------------------------------------- the finger (docs/30)

local function enter(digit)
  if game == nil then return end
  -- **El que la pàgina no pot fer, ho diu**: a clue belongs to the book and a digit without a cell has nowhere to land, and both
  -- of them used to answer nothing at all (0.200.27).
  if sel == 0 then
    said = 'Pick a cell first'
    say_the_title()
    ui.present(title_changed and 'gl16' or 'du')
    return
  end
  if game.given[sel] then
    said = 'That one is a clue'
    say_the_title()
    ui.present(title_changed and 'gl16' or 'du')
    return
  end
  said = ''
  local i = sel
  if pencil then
    if digit == 0 then
      game.notes[i] = 0
    else
      local weight = 2 ^ (digit - 1)
      if bit(i, digit) then
        game.notes[i] = game.notes[i] - weight
      else
        game.notes[i] = game.notes[i] + weight
      end
    end
  else
    -- **El mateix número dues vegades l'esborra**: un dit que torna a prémer el que ja hi és vol dir «res», i una pàgina sense
    -- desfer i sense esborrar seria una pàgina d'un sol camí (docs/45).
    if digit == 0 or game.value[i] == digit then
      game.value[i] = 0
    else
      game.value[i] = digit
    end
    game.notes[i] = 0
  end
  save()
  say_the_title()
  paint_board('du')
  ui.present(title_changed and 'gl16' or 'du')
end

local function tap_at(x, y)
  local m = math.max(6, W // 30)
  if x >= bx and x < bx + side and y >= by and y < by + side then
    local col = (x - bx) // cell
    local row = (y - by) // cell
    local i = row * 9 + col + 1
    if i ~= sel then
      sel = i
      said = ''
      save_state()
      say_the_title()
      paint_board('du')
      ui.present(title_changed and 'gl16' or 'du')
    end
    return
  end

  local padH = kPadRows * kPadKeyH + (kPadRows - 1) * kPadGap
  if y >= padY and y < padY + padH then
    local row = (y - padY) // (kPadKeyH + kPadGap)
    local col = (x - m) // (keyW + kPadGap)
    if row >= 0 and row < kPadRows and col >= 0 and col < kPadPerRow then
      local n = row * kPadPerRow + col + 1
      if n >= 1 and n <= 10 then enter(n <= 9 and n or 0) end
    end
    return
  end

  if y >= footY and y < footY + kFootH then
    local third = (W - 2 * m) // 3
    if x < m + third then
      game = make_a_game(game.level, game.number + 1)
      sel = 0
      save()
      save_state()
      paint_all('gc16')
    elseif x < m + 2 * third then
      game = make_a_game((game.level % #kLevels) + 1, game.number + 1)
      sel = 0
      save()
      save_state()
      paint_all('gc16')
    else
      pencil = not pencil
      save_state()
      say_the_pencil()
      ui.present(title_changed and 'gl16' or 'du')
    end
  end
end

-- ---------------------------------------------------------------- and here it is

game = load()
if game == nil then game = make_a_game(1, 1) end
local form = load_state()
if form ~= nil then
  sel = form.sel
  pencil = form.pencil
end

function on_pause() save(); save_state() end
function on_save() save(); save_state() end
function on_close() save(); save_state() end

function on_resize(width, height)
  W, H = width, height
  measure(W, H)
  paint_all('gc16')
end

local view = ui.caps()
W, H = view.width, view.height
measure(W, H)
paint_all('gc16')

while true do
  local now = ui.caps()
  if (now.width ~= W) or (now.height ~= H) then
    W, H = now.width, now.height
    measure(W, H)
    paint_all('gc16')
  end

  -- **Els gestos es prenen i la cua es buida**: a gesture nobody takes is a queue that grows, and the finger of this page is a
  -- tap (docs/30).
  local gesture = touch.gesture()
  while gesture do
    if gesture.kind == 'tap' then
      tap_at(gesture.x or 0, gesture.y or 0)
    elseif gesture.kind == 'drag' then
      if (math.abs(gesture.dx or 0) < 10) and (math.abs(gesture.dy or 0) < 10) then
        tap_at(gesture.x or 0, gesture.y or 0)
      end
    end
    gesture = touch.gesture()
  end

  sys.delay(30):await()
end
