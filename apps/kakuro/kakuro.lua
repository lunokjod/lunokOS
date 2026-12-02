-- kakuro: les sumes encreuades, amb el dit i prou (docs/45).
--
-- **La regla en dues línies**: cada tirada de caselles blanques —de dalt a baix o d'esquerra a dreta— suma exactament el número que
-- porta el bloc que té a sobre o a l'esquerra, **sense repetir cap xifra** dins de la tirada. Un bloc porta dos números: el de dalt
-- a la dreta és la columna que baixa, i el de baix a l'esquerra és la fila que va (docs/45).
--
-- **El taulell i les sumes no s'escriuen a mà**: the layout is a `#` and a `.` grid, the digits come from a formula that never
-- repeats inside a run —`((row + col) % 9) + 1`, o sigui que una tirada de costat o de dalt a baix camina de número en número— i
-- les sumes **es compten** d'aquella graella. És el mateix pacte que el picross: el que valida la pàgina és la regla (suma i cap
-- repetició) i no una solució que el joc tingui a la butxaca.
--
-- **La partida és dada i la casella triada és la forma** (docs/30, docs/45): the digits live in `fs.data('game.txt')` and come back
-- where they were; the cell with the ring goes to `sys.session('state', 1024)`.

local board = sys.caps()
if not board.display then
  console.print('kakuro: this board has no glass')
  return
end

-- **Els tres tocs no tanquen una partida** (0.190.254): the page reads every tap, so the gesture is hers.
if touch ~= nil and touch.triple_tap_close ~= nil then touch.triple_tap_close(false) end

local kSide = 9
local kPaper = 15
local kInk = 0
local kOurs = 4
local kThin = 8
local kMark = 12
local kSoft = 10
local kNotes = 6
local kPadKeyH = 84
local kPadGap = 4
local kFootH = 48
local kStateBytes = 1024
local kLayout = 'v2'
local kFileName = 'game.txt'

-- **El taulell**: la vora sencera és bloc —cada tirada ha de començar en un bloc que porti la seva suma— i quatre blocs més dins,
-- o sigui que les tirades són de dues caselles i la suma es pot comptar de cap (docs/45). Canviar-ne un és canviar una lletra.
local kBoards = {
  -- **Les tirades de dues caselles**: el taulell amb què es comença, que és el que s'aprèn.
  {
    '#########',
    '#..#..###',
    '#..#..###',
    '#########',
    '#..#..###',
    '#..#..###',
    '#########',
    '#########',
    '#########',
  },
  -- **Les de tres**: el mateix dibuix amb una casella més a cada banda, i la suma ja no es compta de cap.
  {
    '#########',
    '#...#...#',
    '#...#...#',
    '#...#...#',
    '#########',
    '#...#...#',
    '#...#...#',
    '#...#...#',
    '#########',
  },
  -- **I un de barrejat**: dues tirades de tres a dalt i un bloc de quatre files de set a baix, que és el que fa que el taulell
  -- s'hagi de mirar de dues maneres i no d'una (docs/45).
  {
    '#########',
    '#...#...#',
    '#...#...#',
    '#########',
    '#.......#',
    '#.......#',
    '#.......#',
    '#.......#',
    '#########',
  },
}

local board = 1           -- which layout is on the page
local grids = {}          -- the player's grid of each layout, zero for empty
local digits = grids[1]   -- the one that is on the page, which is what every function of the game reads
local sel = 0             -- the cell with the ring, zero for none
local said = ''

local function is_block(row, col)
  if row < 1 or row > kSide or col < 1 or col > kSide then return true end
  return kBoards[board][row]:sub(col, col) == '#'
end

-- **La graella que les sumes descriuen**: two cells of a run never carry the same digit, perquè el número camina amb la fila i amb
-- la columna alhora.
local function the_answer(row, col)
  return ((row + col) % 9) + 1
end

-- **Una tirada**: the cells that go from `row,col` in a direction until a block or the edge, as a list of `{row, col}`.
local function a_run(row, col, drow, dcol)
  local run = {}
  local r, c = row + drow, col + dcol
  while not is_block(r, c) do
    run[#run + 1] = { row = r, col = c }
    r, c = r + drow, c + dcol
  end
  return run
end

-- **Les dues sumes d'un bloc**: the sum of the run it opens to the right and the sum of the run it opens downwards, and the zero
-- of a run that is not there —un bloc de la vora no obre res cap a fora—.
local function sums_of(row, col)
  local across, down = 0, 0
  for _, one in ipairs(a_run(row, col, 0, 1)) do across = across + the_answer(one.row, one.col) end
  for _, one in ipairs(a_run(row, col, 1, 0)) do down = down + the_answer(one.row, one.col) end
  return across, down
end

-- **La suma d'una tirada, comptada a la graella de la persona**: what the run adds up to as it is now, and how many of its cells are
-- filled, which is what says whether it is done.
local function run_now(run)
  local total, filled, seen = 0, 0, {}
  local twice = false
  for _, one in ipairs(run) do
    local v = digits[one.row * 100 + one.col] or 0
    if v ~= 0 then
      total = total + v
      filled = filled + 1
      if seen[v] then twice = true end
      seen[v] = true
    end
  end
  return total, filled, twice
end

-- **Si la casella no pot ser el que hi ha**: a run that already adds more than its clue, or that repeats a digit, is a run the page
-- says is wrong —the grey of the cell— and not a verse that a person has to find out by counting (docs/45).
local function wrong(entry)
  if entry == nil then return false end
  local row, col = entry.row, entry.col
  local up, left = row - 1, col - 1
  while not is_block(up, col) do up = up - 1 end
  local across, _, across_twice = run_now(a_run(up, col, 0, 1))
  local across_clue = select(1, sums_of(up, col))
  local down_total, _, down_twice = run_now(a_run(row, left, 1, 0))
  local down_clue = select(2, sums_of(row, left))
  if across_twice or down_twice then return true end
  if across > across_clue or down_total > down_clue then return true end
  return false
end

local function solved()
  for row = 1, kSide do
    for col = 1, kSide do
      if not is_block(row, col) then
        if (digits[row * 100 + col] or 0) == 0 then return false end
      end
    end
  end
  for row = 1, kSide do
    for col = 1, kSide do
      if is_block(row, col) then
        local across, down = sums_of(row, col)
        if across > 0 then
          local total, _, twice = run_now(a_run(row, col, 0, 1))
          if twice or total ~= across then return false end
        end
        if down > 0 then
          local total, _, twice = run_now(a_run(row, col, 1, 0))
          if twice or total ~= down then return false end
        end
      end
    end
  end
  return true
end

-- ---------------------------------------------------------------- the grid on the disk (docs/30)

local function ground()
  local folder = fs.data()
  if folder ~= nil then pcall(fs.mkdir, folder) end
  return folder
end

local function save()
  if ground() == nil then return false end
  local body = { 'v2', tostring(board) }
  for n = 1, #kBoards do
    for row = 1, kSide do
      local one = grids[n] or {}
      local line = ''
      for col = 1, kSide do line = line .. tostring(one[row * 100 + col] or 0) end
      body[#body + 1] = line
    end
  end
  return fs.write(fs.data(kFileName), table.concat(body, '\n')) ~= nil
end

local function load()
  if ground() == nil then return false end
  local text = fs.read(fs.data(kFileName))
  if type(text) ~= 'string' or text == '' then return false end
  local lines = {}
  for line in (text .. '\n'):gmatch('([^\n]*)\n') do lines[#lines + 1] = line end
  -- **La forma vella es llença i no es migra** (docs/30): un fitxer `v1` és d'una pàgina d'un sol taulell, i el que fa aquesta
  -- versió és començar de zero amb els tres.
  if lines[1] ~= 'v2' then return false end
  local n = tonumber(lines[2])
  if n == nil or n < 1 or n > #kBoards then n = 1 end
  for which = 1, #kBoards do
    grids[which] = empty_grid()
    for row = 1, kSide do
      local line = lines[2 + (which - 1) * kSide + row] or ''
      for col = 1, kSide do
        grids[which][row * 100 + col] = tonumber(line:sub(col, col)) or 0
      end
    end
  end
  open_board(n)
  return true
end

local function empty_grid()
  local one = {}
  for row = 1, kSide do
    for col = 1, kSide do one[row * 100 + col] = 0 end
  end
  return one
end

local function clear_grid()
  grids[board] = empty_grid()
  digits = grids[board]
  sel = 0
end

local function open_board(n)
  if grids[n] == nil then grids[n] = empty_grid() end
  board = n
  digits = grids[n]
  sel = 0
end

-- ---------------------------------------------------------------- the shape of the view (`state`, docs/30)

local state_block = nil

local function the_state()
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
  block:write(0, string.format('%s\nboard=%d\nsel=%d', kLayout, board, sel))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local layout, which, cell = body:match('^(%S+)\nboard=(%d+)\nsel=(%d+)')
  if layout ~= kLayout then return nil end
  which, cell = tonumber(which) or 1, tonumber(cell) or 0
  if which < 1 or which > #kBoards then which = 1 end
  if cell < 0 or cell >= kSide * 100 then cell = 0 end
  return { board = which, sel = cell }
end

-- ---------------------------------------------------------------- the page (docs/30, docs/90)

local W, H = 0, 0
local cell, bx, by, padY, keyW, footY = 0, 0, 0, 0, 0, 0

local function say(x, y, w, text, scale, level, mode)
  ui.text(x + (w - ui.text_width(text, scale)) // 2, y, text, scale, level, mode)
end

local function measure(w, h)
  local m = math.max(6, w // 30)
  local title = ui.line_height(2) + m
  local room = h - title - kPadKeyH - kFootH - 3 * m
  cell = math.max(8, math.min(w - 2 * m, room) // kSide)
  bx = (w - cell * kSide) // 2
  by = title + m
  padY = by + cell * kSide + m
  keyW = math.max(16, (w - 2 * m - 9 * kPadGap) // 10)
  footY = padY + kPadKeyH + m
end

local function cell_at(row, col)
  return bx + (col - 1) * cell, by + (row - 1) * cell
end

local function how_many_left()
  local n = 0
  for row = 1, kSide do
    for col = 1, kSide do
      if not is_block(row, col) and (digits[row * 100 + col] or 0) == 0 then n = n + 1 end
    end
  end
  return n
end

-- **Quantes caselles no poden ser el que són** (docs/45): a run that already adds more than its clue or that repeats a digit, and
-- the count is what the `Check` of the foot says instead of a `Not yet` that says nothing.
local function how_many_wrong()
  local n = 0
  for row = 1, kSide do
    for col = 1, kSide do
      if not is_block(row, col) and wrong({ row = row, col = col }) then n = n + 1 end
    end
  end
  return n
end

local function paint_title(mode)
  local m = math.max(6, W // 30)
  -- **La banda es renta sencera i no amb `du`** (0.200.27): two words over each other is a title nobody reads (docs/50, docs/92).
  ui.rect(0, 0, W, by - m, kPaper, mode)
  local word = solved() and 'Solved!' or string.format('%d to go', how_many_left())
  if said ~= '' then word = said end
  say(m, m // 2, W - 2 * m, 'Kakuro - ' .. word, 2, solved() and kInk or kThin, mode)
end

local function paint_block(row, col, mode)
  local x, y = cell_at(row, col)
  ui.rect(x, y, cell, cell, kInk, mode)
  local across, down = sums_of(row, col)
  -- **Les pistes són el joc i es llegeixen a la primera** (0.200.33, l'amo: *«no es veuen bé els numeros»*): at escala 1 els
  -- números del bloc feien set píxels i dues sumes en una casella de cinquanta-sis no s'hi veien. La xifra del bloc va a escala 2
  -- i la línia de la diagonal s'aprima perquè les dues meitats tinguin el seu lloc (docs/45, docs/92).
  local scale = math.max(2, cell // 30)
  local line = ui.line_height(scale)
  -- **La diagonal i la meitat de cada suma** (0.200.32, i això és el que la regla diu de debò): la barra va de la cantonada de
  -- dalt a l'esquerra a la de baix a la dreta, **la suma de la fila va a la meitat de dalt a la dreta** —la que toca la casella
  -- blanca que té al costat— i **la de la columna a la de baix a l'esquerra**, la que toca la casella de sota. La primera versió
  -- les tenia canviades i la barra girada, o sigui que cada número era a la meitat de l'entrada que no era (docs/45).
  for n = 0, cell - 2 do
    ui.rect(x + n, y + n, 1, 1, kPaper, mode)
  end
  if line < 1 then line = 1 end
  if across > 0 then
    local text = tostring(across)
    ui.text(x + cell - ui.text_width(text, scale) - 2, y + 1, text, scale, kPaper, mode)
  end
  if down > 0 then
    local text = tostring(down)
    ui.text(x + 2, y + cell - line - 1, text, scale, kPaper, mode)
  end
end

local function paint_cell(row, col, mode)
  local x, y = cell_at(row, col)
  local chosen = (sel == row * 100 + col)
  -- **La casella triada s'inverteix** (0.200.33): a grey background among white cells is a cell a person has to look for; amb la
  -- tinta sencera i la xifra en paper, el cercle es veu des de lluny i el número hi és igual (docs/45, docs/92).
  ui.rect(x, y, cell, cell, chosen and kInk or kPaper, mode)
  local v = digits[row * 100 + col] or 0
  if v ~= 0 then
    local scale = math.max(2, cell // 18)
    local line = ui.line_height(scale)
    local level = chosen and kPaper or kOurs
    if not chosen and wrong({ row = row, col = col }) then level = kInk end
    say(x, y + (cell - line) // 2, cell, tostring(v), scale, level, mode)
  end
end

local function paint_board(mode)
  for row = 1, kSide do
    for col = 1, kSide do
      if is_block(row, col) then
        paint_block(row, col, mode)
      else
        paint_cell(row, col, mode)
      end
    end
  end
  for n = 0, kSide do
    ui.rect(bx + n * cell, by, 1, cell * kSide, kThin, mode)
    ui.rect(bx, by + n * cell, cell * kSide, 1, kThin, mode)
  end
  local s = sel
  if s ~= 0 then
    local x, y = cell_at(s // 100, s % 100)
    ui.frame(x + 1, y + 1, cell - 2, cell - 2, kInk, mode)
  end
end

local function paint_pad(mode)
  local m = math.max(6, W // 30)
  for n = 1, 10 do
    local x = m + (n - 1) * (keyW + kPadGap)
    ui.rect(x, padY, keyW, kPadKeyH, kSoft, mode)
    local word = (n <= 9) and tostring(n) or 'X'
    local scale = (n <= 9) and 4 or 3
    local line = ui.line_height(scale)
    say(x, padY + (kPadKeyH - line) // 2, keyW, word, scale, kInk, mode)
  end
end

local function paint_foot(mode)
  local m = math.max(6, W // 30)
  local half = (W - 2 * m) // 2
  local line = ui.line_height(2)
  local y = footY + (kFootH - line) // 2
  ui.rect(m, footY, W - 2 * m, kFootH, kPaper, mode)
  local third = (W - 2 * m) // 3
  ui.frame(m, footY, third - 4, kFootH, kThin, mode)
  say(m + 2, y, third - 8, 'Clear', 2, kInk, mode)
  ui.frame(m + third, footY, third - 4, kFootH, kThin, mode)
  say(m + third + 2, y, third - 8, 'Check', 2, kInk, mode)
  ui.frame(m + 2 * third, footY, third, kFootH, kThin, mode)
  say(m + 2 * third + 2, y, third - 4, string.format('Next %d/%d', board, #kBoards), 2, kInk, mode)
end

local function paint_all(mode)
  ui.clear(kPaper, mode)
  paint_board(mode)
  paint_title(mode)
  paint_pad(mode)
  paint_foot(mode)
  ui.present(mode)
end

-- ---------------------------------------------------------------- the finger (docs/30)

local function enter(digit)
  if sel == 0 then
    said = 'Pick a cell first'
    paint_title('gc16')
    ui.present('du')
    return
  end
  local row, col = sel // 100, sel % 100
  if is_block(row, col) then return end
  -- **El mateix número dues vegades l'esborra**: a finger that presses what is already there means «nothing».
  if digit == 0 or (digits[sel] or 0) == digit then
    digits[sel] = 0
  else
    digits[sel] = digit
  end
  said = ''
  console.print(string.format('[kakuro] put %d at %d,%d', digit, row, col))
  save()
  paint_title('gc16')
  paint_board('du')
  ui.present('du')
end

local function tap_at(x, y)
  local m = math.max(6, W // 30)
  if x >= bx and x < bx + cell * kSide and y >= by and y < by + cell * kSide then
    local col = (x - bx) // cell + 1
    local row = (y - by) // cell + 1
    if is_block(row, col) then
      said = 'A block is a clue, not a cell'
      paint_title('gc16')
      ui.present('du')
      return
    end
    sel = row * 100 + col
    said = ''
    save_state()
    paint_title('gc16')
    paint_board('du')
    ui.present('du')
    return
  end

  if y >= padY and y < padY + kPadKeyH then
    local n = (x - m) // (keyW + kPadGap) + 1
    if n >= 1 and n <= 10 then enter(n <= 9 and n or 0) end
    return
  end

  if y >= footY and y < footY + kFootH then
    local third = (W - 2 * m) // 3
    if x < m + third then
      clear_grid()
      save()
      save_state()
      paint_all('gc16')
    elseif x < m + 2 * third then
      local bad = how_many_wrong()
      said = (bad == 0) and 'All good so far' or string.format('%d cell(s) are off', bad)
      paint_title('gc16')
      ui.present('du')
    else
      open_board((board % #kBoards) + 1)
      save()
      save_state()
      paint_all('gc16')
    end
  end
end

-- ---------------------------------------------------------------- and here it is

open_board(1)
load()
local form = load_state()
if form ~= nil then
  open_board(form.board)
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

-- **L'app diu on són les seves caixes i què ha fet el dit** (docs/45, docs/85): a case of the suite reads this line instead of
-- guessing where a cell of a board it did not lay out is, i el mateix fa el snake amb el seu camp.
local function say_where()
  local m = math.max(6, W // 30)
  console.print(string.format('[kakuro] cell %d at %d,%d, pad %d key %d gap %d m %d', cell, bx, by, padY, keyW,
    kPadGap, m))
end

local view = ui.caps()
W, H = view.width, view.height
measure(W, H)
paint_all('gc16')
say_where()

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
    elseif gesture.kind == 'drag' then
      if (math.abs(gesture.dx or 0) < 10) and (math.abs(gesture.dy or 0) < 10) then
        tap_at(gesture.x or 0, gesture.y or 0)
      end
    end
    gesture = touch.gesture()
  end

  sys.delay(30):await()
end
