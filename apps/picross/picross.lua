-- picross: els nonogrames, amb el dit i prou (docs/45).
--
-- **Els números són la regla i el dibuix és la resposta**: each row and each column carries the lengths of its runs of filled
-- cells, in order, and the person fills the grid until the picture appears. Un toc omple la casella, el segon la creua i el
-- tercer la deixa com era —tres estats en un sol dit, que és tot el que aquest vidre té— (docs/30, docs/45).
--
-- **Les imatges són del fitxer i no es generen**: a handful of ten by ten drawings written here as `#` and `.`, perquè un
-- nonograma generat sense mira és una pàgina que no val la pena mirar i un de dibuixat és el que una persona penja a la paret.
-- Les pistes de cada fila i de cada columna es compten de la imatge, o sigui que afegir-ne una és escriure deu línies.
--
-- **El dibuix és dada i el número de la imatge és la forma** (docs/30, docs/45): the cells and the picture live in
-- `fs.data('game.txt')` and come back where they were; the picture that was open —and the last cell a finger touched— is the
-- shape of the page and goes to `sys.session('state', 1024)`.

local board = sys.caps()
if not board.display then
  console.print('picross: this board has no glass')
  return
end

-- **Els tres tocs no tanquen una partida** (0.190.254): the page reads every tap, so the gesture is hers.
if touch ~= nil and touch.triple_tap_close ~= nil then touch.triple_tap_close(false) end

local kSide = 10
local kPaper = 15
local kInk = 0
local kThin = 8
local kMark = 12
local kSoft = 10
local kUnknown = 0
local kFilled = 1
local kCrossed = 2
local kFootH = 46
local kStateBytes = 1024
local kLayout = 'v1'
local kFileName = 'game.txt'

-- **Les imatges**, deu per deu i amb `#` per casella plena: el cor, la casa, l'arbre de Nadal i l'estrella.
local kPictures = {
  {
    name = 'Heart',
    rows = {
      '..##..##..', '##########', '##########', '##########', '.########.', '..######..', '...####...',
      '....##....', '..........', '..........',
    },
  },
  {
    name = 'House',
    rows = {
      '....##....', '...####...', '..######..', '.########.', '##########', '..######..', '..##..##..',
      '..##..##..', '..######..', '..........',
    },
  },
  {
    name = 'Tree',
    rows = {
      '....##....', '...####...', '...####...', '..######..', '..######..', '.########.', '##########',
      '....##....', '....##....', '...####...',
    },
  },
  {
    name = 'Star',
    rows = {
      '....##....', '....##....', '..######..', '.########.', '##########', '..######..', '.###..###.',
      '.##....##.', '##......##', '..........',
    },
  },
}

local picture = 1          -- which drawing is on the page
local cells = {}           -- 100 of kUnknown, kFilled or kCrossed
local sel = 0              -- the last cell a finger touched, zero for none
local said = ''            -- what the title says while the previous tap still means something

-- **El que la imatge demana, comptat i no escrit a mà**: the runs of each row and of each column, in order. Una fila buida té una
-- pista que és zero, i el zero no es pinta.
local function clues_of(lines)
  local runs = {}
  for n = 1, #lines do
    local line = lines[n]
    local row = {}
    local run = 0
    for i = 1, #line + 1 do
      if line:sub(i, i) == '#' then
        run = run + 1
      elseif run > 0 then
        row[#row + 1] = run
        run = 0
      end
    end
    runs[n] = row
  end
  return runs
end

local function columns_of(rows)
  local cols = {}
  for c = 1, kSide do
    local line = ''
    for r = 1, kSide do line = line .. rows[r]:sub(c, c) end
    cols[c] = line
  end
  return cols
end

local row_clues, col_clues = {}, {}

local function open_picture(n)
  if n < 1 then n = 1 end
  if n > #kPictures then n = #kPictures end
  picture = n
  cells = {}
  for i = 1, kSide * kSide do cells[i] = kUnknown end
  row_clues = clues_of(kPictures[n].rows)
  col_clues = clues_of(columns_of(kPictures[n].rows))
  sel = 0
end

local function solution_at(i)
  local row = (i - 1) // kSide + 1
  local col = (i - 1) % kSide + 1
  return kPictures[picture].rows[row]:sub(col, col) == '#'
end

local function solved()
  for i = 1, kSide * kSide do
    if (cells[i] == kFilled) ~= solution_at(i) then return false end
  end
  return true
end

local function how_many_filled()
  local n = 0
  for i = 1, kSide * kSide do
    if cells[i] == kFilled then n = n + 1 end
  end
  return n
end

-- ---------------------------------------------------------------- the drawing on the disk (docs/30)

local function ground()
  local folder = fs.data()
  if folder ~= nil then pcall(fs.mkdir, folder) end
  return folder
end

local function save()
  if ground() == nil then return false end
  local body = { 'v1', tostring(picture) }
  for i = 1, kSide * kSide do body[#body + 1] = tostring(cells[i]) end
  local written = fs.write(fs.data(kFileName), table.concat(body))
  return written ~= nil
end

local function load()
  if ground() == nil then return false end
  local text = fs.read(fs.data(kFileName))
  if type(text) ~= 'string' or text == '' then return false end
  local mine = {}
  for line in (text .. '\n'):gmatch('([^\n]*)\n') do mine[#mine + 1] = line end
  if mine[1] ~= 'v1' then return false end
  local n = tonumber(mine[2])
  if n == nil or n < 1 or n > #kPictures then return false end
  open_picture(n)
  for i = 1, kSide * kSide do
    local v = tonumber(mine[i + 2] or '')
    if v ~= nil and v >= 0 and v <= 2 then cells[i] = v end
  end
  return true
end

-- ---------------------------------------------------------------- the shape of the view (`state`, docs/30)

local state_block = nil

local function the_state()
  -- **Un bloc que el sistema s'ha quedat no es pot fer servir** (0.192.55): a `clear()` on a block that is gone raises and ends
  -- the app, so it is asked again and the page is built as if it were the first.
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
  block:write(0, string.format('%s\npicture=%d\nsel=%d', kLayout, picture, sel))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local layout, n, cell = body:match('^(%S+)\npicture=(%d+)\nsel=(%d+)')
  if layout ~= kLayout then return nil end
  n, cell = tonumber(n), tonumber(cell)
  if n == nil or n < 1 or n > #kPictures then return nil end
  if cell == nil or cell < 0 or cell > kSide * kSide then cell = 0 end
  return { picture = n, sel = cell }
end

-- ---------------------------------------------------------------- the page (docs/30, docs/90)

local W, H = 0, 0
local cell, bx, by, clueW, clueH, footY = 0, 0, 0, 0, 0, 0

local function say(x, y, w, text, scale, level, mode)
  ui.text(x + (w - ui.text_width(text, scale)) // 2, y, text, scale, level, mode)
end

local function measure(w, h)
  local m = math.max(6, w // 30)
  local title = ui.line_height(2) + m
  -- **L'amplada de les pistes la mana la pista més llarga** (docs/90): a picture whose rows need four numbers is a picture with
  -- four columns of digits on its left, i una de cinc no hi cap si el número no s'ha mesurat abans.
  local wide, tall, numH = 1, 1, ui.text_width('0', 2)
  for r = 1, kSide do
    if #row_clues[r] > wide then wide = #row_clues[r] end
  end
  for c = 1, kSide do
    if #col_clues[c] > tall then tall = #col_clues[c] end
  end
  -- **Dos números que es toquen són un número** (0.200.30): `2 2` i `22` són dues pistes distintes i la primera versió les dibuixava
  -- enganxades (`22`), o sigui que la pista més important de la fila no es podia llegir. L'aire d'un número sencer és el que les
  -- separa, i la columna de les pistes és el que costa aquesta separació (docs/90).
  local gap = math.max(5, numH // 2)
  clueW = wide * numH + (wide - 1) * gap + 6
  clueH = tall * (ui.line_height(2) + 2) + 6
  local room_w = w - 2 * m - clueW
  local room_h = h - title - kFootH - 2 * m - clueH
  cell = math.max(6, math.min(room_w, room_h) // kSide)
  bx = m + clueW
  by = title + m + clueH
  footY = by + kSide * cell + m
end

local function cell_at(i)
  local row = (i - 1) // kSide
  local col = (i - 1) % kSide
  return bx + col * cell, by + row * cell
end

-- **Quantes caselles té el dibuix**, que és el que el títol diu a la dreta: una imatge que no diu quantes falten és una pàgina
-- on la persona no sap si va bé o si va massa de pressa.
local function count_of_the_picture()
  local n = 0
  for i = 1, kSide * kSide do
    if solution_at(i) then n = n + 1 end
  end
  return n
end

local function paint_title(mode)
  local m = math.max(6, W // 30)
  -- **La banda es renta sencera i no amb `du`** (0.200.27): a two level pass leaves the letters of the word before under the new
  -- one, i el títol es llegeix com la barreja de les dues (docs/50, docs/92).
  ui.rect(0, 0, W, by - clueH - m, kPaper, mode)
  local word = solved() and 'Solved!' or string.format('%d of %d', how_many_filled(), count_of_the_picture())
  if said ~= '' then word = said end
  say(m, m // 2, W - 2 * m, string.format('Picross - %s - %s', kPictures[picture].name, word), 2,
      solved() and kInk or kThin, mode)
end

local function paint_cell(i, mode)
  local x, y = cell_at(i)
  local background = (sel == i) and kMark or kPaper
  ui.rect(x + 1, y + 1, cell - 2, cell - 2, background, mode)
  if cells[i] == kFilled then
    ui.rect(x + 2, y + 2, cell - 4, cell - 4, kInk, mode)
  elseif cells[i] == kCrossed then
    local scale = math.max(1, cell // 20)
    local line = ui.line_height(scale)
    say(x, y + (cell - line) // 2, cell, 'x', scale, kThin, mode)
  end
end

local function paint_board(mode)
  ui.rect(bx, by, kSide * cell, kSide * cell, kPaper, mode)
  for i = 1, kSide * kSide do paint_cell(i, mode) end
  for n = 0, kSide do
    ui.rect(bx + n * cell, by, 1, kSide * cell, kThin, mode)
    ui.rect(bx, by + n * cell, kSide * cell, 1, kThin, mode)
  end
  ui.frame(bx, by, kSide * cell, kSide * cell, kInk, mode)
end

local function paint_clues(mode)
  local m = math.max(6, W // 30)
  local num_w = ui.text_width('0', 2)
  local line = ui.line_height(2)
  local gap = math.max(5, num_w // 2)
  ui.rect(m, by - clueH, clueW + kSide * cell, clueH, kPaper, mode)
  ui.rect(bx - clueW, by, clueW, kSide * cell, kPaper, mode)
  for r = 1, kSide do
    local y = by + (r - 1) * cell + (cell - line) // 2
    local run = row_clues[r]
    local x = bx - 3
    for k = #run, 1, -1 do
      local text = tostring(run[k])
      x = x - ui.text_width(text, 2)
      ui.text(x, y, text, 2, kInk, mode)
      x = x - gap
    end
  end
  for c = 1, kSide do
    local run = col_clues[c]
    local x = bx + (c - 1) * cell + (cell - num_w) // 2
    local y = by - 3 - line
    for k = #run, 1, -1 do
      ui.text(x, y, tostring(run[k]), 2, kInk, mode)
      y = y - line - 2
    end
  end
end

local function paint_foot(mode)
  local m = math.max(6, W // 30)
  local half = (W - 2 * m) // 2
  local line = ui.line_height(2)
  local y = footY + (kFootH - line) // 2
  ui.rect(m, footY, W - 2 * m, kFootH, kPaper, mode)
  ui.frame(m, footY, half - 4, kFootH, kThin, mode)
  say(m + 2, y, half - 8, 'Next', 2, kInk, mode)
  ui.frame(m + half, footY, half, kFootH, kThin, mode)
  say(m + half + 2, y, half - 4, 'Clear', 2, kInk, mode)
end

local function paint_all(mode)
  ui.clear(kPaper, mode)
  paint_board(mode)
  paint_clues(mode)
  paint_title(mode)
  paint_foot(mode)
  ui.present(mode)
end

-- ---------------------------------------------------------------- the finger (docs/30)

local function mark_at(x, y)
  if not (x >= bx and x < bx + kSide * cell and y >= by and y < by + kSide * cell) then return end
  local col = (x - bx) // cell
  local row = (y - by) // cell
  local i = row * kSide + col + 1
  cells[i] = (cells[i] == kCrossed) and kUnknown or kCrossed
  sel = i
  said = ''
  save()
  paint_title('gc16')
  paint_board('du')
  ui.present('du')
end

local function tap_at(x, y)
  local m = math.max(6, W // 30)
  if x >= bx and x < bx + kSide * cell and y >= by and y < by + kSide * cell then
    local col = (x - bx) // cell
    local row = (y - by) // cell
    local i = row * kSide + col + 1
    -- **Un toc omple i el segon ho desfà; la creu és una pitjada llarga** (0.200.30, i això és el que fa un nonograma de debò):
    -- un sol dit que passa pels tres estats obliga a dos tocs per tornar enrere, i la creu és una anotació i no un estat de la
    -- casella. Un toc sobre una creu vol dir «aquesta sí» (docs/45).
    if cells[i] == kFilled then
      cells[i] = kUnknown
    else
      cells[i] = kFilled
    end
    sel = i
    said = ''
    save()
    save_state()
    paint_title('gc16')
    paint_board('du')
    ui.present('du')
    return
  end

  if y >= footY and y < footY + kFootH then
    local half = (W - 2 * m) // 2
    if x < m + half then
      open_picture((picture % #kPictures) + 1)
    else
      open_picture(picture)
      said = 'Cleared'
    end
    save()
    save_state()
    paint_all('gc16')
  end
end

-- ---------------------------------------------------------------- and here it is

open_picture(1)
load()
local form = load_state()
if form ~= nil then
  if form.picture ~= picture then
    -- **La imatge de la forma mana sobre la del fitxer quan és una altra** (docs/30): the page a person left behind is the one
    -- that comes back, i el dibuix que hi havia és el d'aquella pàgina.
    open_picture(form.picture)
  end
  sel = form.sel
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

  local gesture = touch.gesture()
  while gesture do
    if gesture.kind == 'tap' then
      tap_at(gesture.x or 0, gesture.y or 0)
    elseif gesture.kind == 'long' then
      mark_at(gesture.x or 0, gesture.y or 0)
    elseif gesture.kind == 'drag' then
      if (math.abs(gesture.dx or 0) < 10) and (math.abs(gesture.dy or 0) < 10) then
        tap_at(gesture.x or 0, gesture.y or 0)
      end
    end
    gesture = touch.gesture()
  end

  sys.delay(30):await()
end
