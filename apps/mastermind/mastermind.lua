-- mastermind: el codi de quatre xifres, amb el dit i prou (docs/45).
--
-- **El joc és de números i no de colors** (0.200.33): this glass has sixteen levels of grey and no colour at all, so the six pegs of
-- the board are the digits one to six —a page where two codes are the same ink is a page nobody can play— i el que es llegeix és la
-- xifra, que és el que un nonograma i un kakuro ja fan en aquest sistema (docs/30, docs/45).
--
-- **La resposta d'una fila són els dos números de la dreta**: les xifres que són **al lloc** i les que hi són **però fora de lloc**.
-- Deu files, i el codi és teu quan les quatre són al lloc.
--
-- **La partida és dada i la forma és `state`** (docs/30, docs/45): the secret, the rows played and the row in hand live in
-- `fs.data('game.txt')`; the slot with the ring goes to `sys.session('state', 1024)`.

local board = sys.caps()
if not board.display then
  console.print('mastermind: this board has no glass')
  return
end

if touch ~= nil and touch.triple_tap_close ~= nil then touch.triple_tap_close(false) end

local kPegs = 4
local kFaces = 6
local kRows = 10
local kPaper = 15
local kInk = 0
local kOurs = 4
local kThin = 8
local kMark = 12
local kSoft = 10
local kPadKeyH = 84
local kPadGap = 6
local kFootH = 48
local kStateBytes = 1024
local kLayout = 'v1'
local kFileName = 'game.txt'

local secret = {}         -- the code: four digits from one to six
local played = {}         -- the rows already answered, each `{ pegs = {…}, exact = n, near = n }`
local pegs = {}           -- the row in hand
local slot = 1            -- which of the four slots has the ring
local said = ''           -- what the title says while the last touch still means something

local function step(seed)
  local s = (seed * 1664525 + 1013904223) % 4294967296
  return (s < 0) and (s + 4294967296) or s
end

-- **El codi el tria el número de la partida** i no una tirada que no es pot repetir (docs/45): the same game comes back as the same
-- code, which is what a page that keeps its game needs.
local function make_a_code(number)
  local seed = (number * 2654435761 + 12345) % 4294967296
  local code = {}
  for i = 1, kPegs do
    seed = step(seed)
    code[i] = (seed % kFaces) + 1
  end
  return code
end

-- **La resposta d'una fila**: the exact ones first, and then the ones that are right but in another place, each digit counted once —
-- a four of the same digit in the guess and a two in the code cannot give more than one.
local function score(guess)
  local exact, near = 0, 0
  local left_code, left_guess = {}, {}
  for i = 1, kPegs do
    if guess[i] == secret[i] then
      exact = exact + 1
    else
      left_code[#left_code + 1] = secret[i]
      left_guess[#left_guess + 1] = guess[i]
    end
  end
  for _, want in ipairs(left_guess) do
    for k, has in ipairs(left_code) do
      if has == want then
        near = near + 1
        left_code[k] = 0
        break
      end
    end
  end
  return exact, near
end

local function solved()
  local last = played[#played]
  return last ~= nil and last.exact == kPegs
end

local function out_of_rows()
  return (#played >= kRows) and not solved()
end

-- ---------------------------------------------------------------- the game on the disk (docs/30)

local function ground()
  local folder = fs.data()
  if folder ~= nil then pcall(fs.mkdir, folder) end
  return folder
end

local function save()
  if ground() == nil then return false end
  local body = { 'v1', table.concat(secret, '') }
  for _, row in ipairs(played) do
    body[#body + 1] = string.format('%s %d %d', table.concat(row.pegs, ''), row.exact, row.near)
  end
  return fs.write(fs.data(kFileName), table.concat(body, '\n')) ~= nil
end

local function load()
  if ground() == nil then return false end
  local text = fs.read(fs.data(kFileName))
  if type(text) ~= 'string' or text == '' then return false end
  local lines = {}
  for line in (text .. '\n'):gmatch('([^\n]*)\n') do lines[#lines + 1] = line end
  if lines[1] ~= 'v1' then return false end
  local code = lines[2] or ''
  if #code ~= kPegs then return false end
  for i = 1, kPegs do secret[i] = tonumber(code:sub(i, i)) or 1 end
  played = {}
  for n = 3, #lines do
    local digits, exact, near = lines[n]:match('^(%d%d%d%d) (%d+) (%d+)$')
    if digits ~= nil then
      local row = { pegs = {}, exact = tonumber(exact), near = tonumber(near) }
      for i = 1, kPegs do row.pegs[i] = tonumber(digits:sub(i, i)) or 0 end
      played[#played + 1] = row
    end
  end
  return true
end

local function new_game()
  secret = make_a_code((sys.time_ms() or 1) % 9973)
  played = {}
  pegs = { 0, 0, 0, 0 }
  slot = 1
  said = ''
  save()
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
  block:write(0, string.format('%s\nslot=%d', kLayout, slot))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local layout, which = body:match('^(%S+)\nslot=(%d+)')
  if layout ~= kLayout then return nil end
  which = tonumber(which) or 1
  if which < 1 or which > kPegs then which = 1 end
  return { slot = which }
end

-- ---------------------------------------------------------------- the page (docs/30, docs/90)

local W, H = 0, 0
local cell, bx, by, rowH, guessY, padY, keyW, footY = 0, 0, 0, 0, 0, 0, 0, 0

local function say(x, y, w, text, scale, level, mode)
  ui.text(x + (w - ui.text_width(text, scale)) // 2, y, text, scale, level, mode)
end

local function measure(w, h)
  local m = math.max(6, w // 30)
  local title = ui.line_height(2) + m
  cell = math.max(10, math.min((w - 2 * m) // (kPegs + 3), (h - title - kPadKeyH - kFootH - 4 * m) // (kRows + 2)))
  bx = (w - (kPegs + 3) * cell) // 2
  by = title + m
  rowH = cell
  guessY = by + kRows * rowH + m
  padY = guessY + rowH + m
  keyW = math.max(16, (w - 2 * m - (kFaces - 1) * kPadGap) // kFaces)
  footY = padY + kPadKeyH + m
end

local function paint_title(mode)
  local m = math.max(6, W // 30)
  ui.rect(0, 0, W, by - m, kPaper, mode)
  local word = string.format('%d of %d rows', #played, kRows)
  if solved() then word = 'Solved!' elseif out_of_rows() then word = 'Out of rows' end
  if said ~= '' then word = said end
  say(m, m // 2, W - 2 * m, 'Mastermind - ' .. word, 2, (solved() or out_of_rows()) and kInk or kThin, mode)
end

-- **Una bala**: filled with the digit in paper, or an empty box for a slot that has no digit yet.
local function paint_peg(x, y, side, digit, mode)
  if digit == nil or digit == 0 then
    ui.frame(x, y, side, side, kThin, mode)
    return
  end
  ui.rect(x, y, side, side, kInk, mode)
  local scale = math.max(1, side // 22)
  local line = ui.line_height(scale)
  say(x, y + (side - line) // 2, side, tostring(digit), scale, kPaper, mode)
end

local function paint_row(n, row, mode)
  local y = by + (n - 1) * rowH
  for i = 1, kPegs do
    paint_peg(bx + (i - 1) * cell, y, cell, row.pegs[i], mode)
  end
  local text = string.format('%d %d', row.exact or 0, row.near or 0)
  local scale = math.max(1, cell // 26)
  local line = ui.line_height(scale)
  ui.text(bx + kPegs * cell + 4, y + (cell - line) // 2, text, scale, kInk, mode)
end

local function paint_board(mode)
  ui.rect(bx, by, (kPegs + 3) * cell, kRows * rowH, kPaper, mode)
  for n = 1, #played do paint_row(n, played[n], mode) end
  -- **I la fila que tens a la mà**, marcada amb un requadre perquè no es confongui amb les que ja estan respostes.
  local y = by + (#played) * rowH
  if not solved() and not out_of_rows() then
    for i = 1, kPegs do
      paint_peg(bx + (i - 1) * cell, y, cell, pegs[i], mode)
    end
    ui.frame(bx + (slot - 1) * cell - 1, y - 1, cell + 2, cell + 2, kInk, mode)
  end
end

local function paint_pad(mode)
  local m = math.max(6, W // 30)
  for n = 1, kFaces do
    local x = m + (n - 1) * (keyW + kPadGap)
    ui.rect(x, padY, keyW, kPadKeyH, kSoft, mode)
    local line = ui.line_height(4)
    say(x, padY + (kPadKeyH - line) // 2, keyW, tostring(n), 4, kInk, mode)
  end
end

local function paint_foot(mode)
  local m = math.max(6, W // 30)
  local half = (W - 2 * m) // 2
  local line = ui.line_height(2)
  local y = footY + (kFootH - line) // 2
  ui.rect(m, footY, W - 2 * m, kFootH, kPaper, mode)
  ui.frame(m, footY, half - 4, kFootH, kThin, mode)
  say(m + 2, y, half - 8, 'Check', 2, kInk, mode)
  ui.frame(m + half, footY, half, kFootH, kThin, mode)
  say(m + half + 2, y, half - 4, 'New code', 2, kInk, mode)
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

local function tap_at(x, y)
  local m = math.max(6, W // 30)
  -- **Els quatre forats de la fila de la mà**: a tap picks the slot and nothing else.
  local row_y = by + (#played) * rowH
  if not solved() and not out_of_rows() and y >= row_y and y < row_y + rowH and x >= bx and x < bx + kPegs * cell then
    slot = (x - bx) // cell + 1
    if slot > kPegs then slot = kPegs end
    said = ''
    save_state()
    paint_title('gc16')
    paint_board('du')
    ui.present('du')
    return
  end

  if y >= padY and y < padY + kPadKeyH then
    local n = (x - m) // (keyW + kPadGap) + 1
    if n >= 1 and n <= kFaces then
      if solved() or out_of_rows() then return end
      -- **La mateixa xifra dues vegades l'esborra**, que és el que un dit vol dir quan torna a prémer el que ja hi és.
      pegs[slot] = (pegs[slot] == n) and 0 or n
      slot = (slot % kPegs) + 1
      said = ''
      console.print(string.format('[mastermind] put %d at %d', n, slot == 1 and kPegs or (slot - 1)))
      save_state()
      paint_title('gc16')
      paint_board('du')
      ui.present('du')
    end
    return
  end

  if y >= footY and y < footY + kFootH then
    local half = (W - 2 * m) // 2
    if x < m + half then
      local full = true
      for i = 1, kPegs do
        if pegs[i] == 0 then full = false end
      end
      if not full then
        said = 'Four digits, then check'
      elseif solved() or out_of_rows() then
        said = 'This game is over'
      else
        local exact, near = score(pegs)
        played[#played + 1] = { pegs = { pegs[1], pegs[2], pegs[3], pegs[4] }, exact = exact, near = near }
        pegs = { 0, 0, 0, 0 }
        slot = 1
        said = ''
        console.print(string.format('[mastermind] row %d: %d exact, %d near', #played, exact, near))
        save()
        save_state()
        paint_all('gc16')
        return
      end
    else
      new_game()
      paint_all('gc16')
      return
    end
    paint_title('gc16')
    ui.present('du')
  end
end

-- ---------------------------------------------------------------- and here it is

pegs = { 0, 0, 0, 0 }
if not load() then
  secret = make_a_code(1)
  save()
end
local form = load_state()
if form ~= nil then slot = form.slot end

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
console.print(string.format('[mastermind] cell %d at %d,%d, pad %d key %d gap %d m %d', cell, bx, by, padY, keyW, kPadGap,
  math.max(6, W // 30)))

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
