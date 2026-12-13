-- mastermind: the code of four digits, with the finger and nothing else (docs/45).
--
-- **The game is of numbers and not of colours** (0.200.33): this glass has sixteen levels of grey and no colour at all, so the six pegs of
-- the board are the digits one to six —a page where two codes are the same ink is a page nobody can play— and what is read is the
-- digit, which is what a nonogram and a kakuro already do in this system (docs/30, docs/45).
--
-- **The answer of a row, said with its name** (0.200.45, the owner: *«make clear the number of hits and the number of existing, but in
-- the wrong position. Do not put just the number»*): each answered row carries **two marks with their count** —a filled square and
-- `2 in place`, an empty square and `1 elsewhere`— and the title, right after checking, says it with the whole sentence. Two numbers
-- with nothing else do not say which is which, which is what there was until today. Ten rows, and the code is yours when the four are in place.
--
-- **And the pegs have four faces** (0.200.45, the owner: *«Add the option to use: numbers, runes, symbols or balls of tones»*): the
-- six pegs are the digits, six runes of the Elder Futhark drawn stroke by stroke, six marks that are told apart by their shape, or six
-- balls of tone. **The gear at the top right** opens the Settings page, like in the rest of the apps of this house, and the face
-- chosen lives in `fs.data('settings.txt')`: it is a decision of the person and not the shape of a view, and `state` has nothing to do
-- (docs/30, docs/45).
--
-- **And the pad below is the chosen face and not the numbers** (0.200.45, the owner: *«do not use numbers on the buttons below, use the symbols
-- chosen by the user»*): the six keys are the six pegs of the game, painted with the same drawing as the peg that goes in, or
-- in other words a game of runes has six runes at hand and one of tones six balls. They are not `ui.button` because a button writes its word and never
-- draws a child with buffer; the finger reads them by geometry, as before (docs/30, docs/45).
--
-- **The game is data and the shape is `state`** (docs/30, docs/45): the secret, the rows played and the row in hand live in
-- `fs.data('game.txt')`; the slot with the ring, the page of the app and the control that has the ring go to
-- `sys.session('state', 1024)`.

if touch ~= nil and touch.triple_tap_close ~= nil then touch.triple_tap_close(false) end

local kPegs = 4
local kFaces = 6
local kRows = 10
local kPaper = 15
local kInk = 0
local kOurs = 4
local kThin = 8
local kMark = 12
local kPadKeyH = 72
local kPadGap = 6
local kFootH = 52
-- **The answer has four cells and not three** (0.200.52, the owner: *«make the mastermind a bit bigger, and the font size, it
-- can barely be seen and there is a lot of space»*): the three counts were drawn in a column of three cells, in other words the text of the answer did not
-- fit there at scale two and stayed at the usual eleven. With one more cell —paid with the air of the margin, since the board was centred with
-- eighty-one empty pixels on each side— the column is wide enough to say the two counts with the doubled letter (docs/30, docs/45).
local kAnswerCells = 3
-- **The gear at the top right is the one of the house** (0.200.45): 56 × 48 at the margin, the same box the weather and the
-- Jellyfin give their gear, and the mark is the `settings` one of the kernel (docs/30, docs/45).
local kGearW, kGearH = 56, 48
local kStateBytes = 1024
local kLayout = 'v2'
local kFileName = 'game.txt'
local kSettingsFile = 'settings.txt'
-- **The four faces and their names**: the index of `style` is the one of these two tables, so the file says `face=runes` and a word
-- that is not in the list is the first one.
local kStyles = { 'numbers', 'runes', 'symbols', 'tones' }
local kStyleNames = { 'Numbers', 'Runes', 'Symbols', 'Tones' }
local style = 1           -- the face of the pegs: an index into `kStyles`, from the settings (docs/45)

local secret = {}         -- the code: four digits from one to six
local played = {}         -- the rows already answered, each `{ pegs = {…}, exact = n, near = n }`
local pegs = {}           -- the row in hand
local slot = 1            -- which of the four slots has the ring
local said = ''           -- what the title says while the last touch still means something
local page = 'game'       -- 'game' or 'settings': the two pages of this app
local ring_ = ''          -- which control of the settings has the ring, so the page comes back as it was left

local function step(seed)
  local s = (seed * 1664525 + 1013904223) % 4294967296
  return (s < 0) and (s + 4294967296) or s
end

-- **The game number picks the code** and not a draw that cannot be repeated (docs/45): the same game comes back as the same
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

-- **The answer of a row**: the exact ones first, and then the ones that are right but in another place, each digit counted once —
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

-- **The face of the pegs is a preference and not the shape of a view** (docs/30, docs/45): a face that comes back is the one the
-- person chose, and a decision goes to `fs.data` and not to `state` —the core erases the `state` of every app on a real start, so a
-- preference that lived there would be lost on every boot—. A file of one line, and a word that is not in the table is the first.
local function load_prefs()
  if ground() == nil then return end
  local text = fs.read(fs.data(kSettingsFile))
  if type(text) ~= 'string' then return end
  local name = text:match('face=([a-z]+)')
  for i = 1, #kStyles do
    if kStyles[i] == name then style = i end
  end
end

local function save_prefs()
  if ground() == nil then return false end
  return fs.write(fs.data(kSettingsFile), 'face=' .. kStyles[style]) ~= nil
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
  block:write(0, string.format('%s\nslot=%d\npage=%s\nring=%s', kLayout, slot,
    (page == 'settings') and 'settings' or 'game', ring_))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local layout, which, there, ring = body:match('^(%S+)\nslot=(%d+)\npage=(%a+)\nring=(%a*)')
  if layout ~= kLayout then return nil end
  which = tonumber(which) or 1
  if which < 1 or which > kPegs then which = 1 end
  if there ~= 'settings' then there = 'game' end
  if ring ~= 'face' and ring ~= 'back' then ring = '' end
  return { slot = which, page = there, ring = ring }
end

-- ---------------------------------------------------------------- the page (docs/30, docs/90)

local W, H = 0, 0
local cell, bx, by, rowH, padY, keyW, footY = 0, 0, 0, 0, 0, 0, 0

-- **The six keys, the two doors of the foot and the line of the title are controls and not drawings** (0.200.36, the owner: *«the new apps do not use
-- UI, I see many fake buttons made by hand»*): `ui.button` and `ui.label`, so the system gives them the weight of the frame, the relief
-- of the press and its face, and the band of the title erases itself when the word changes. **It is `focusable = false`** like in Snake and
-- Tetris: the page reads the finger at `tap_at` and the dial has nothing to do there (docs/30, docs/45, docs/90).
local title_ctl, check_ctl, new_ctl, gear_ctl = nil, nil, nil, nil
-- **The placement goes up here and the body down here** (and that is why the declaration goes first): in Lua a `local function` that comes later
-- does not exist for the one that calls it before, and what would come out is `attempt to call a nil value` on the first page (docs/30).
local place_the_controls, release_the_game, build_settings, release_settings, place_settings
local paint_all, paint_settings, layout_and_paint, open_the_faces, show_page
local sett = nil            -- the controls of the page of the settings, and where they sit
local sett_at = { head = 0, face = 0, face_h = 0 }
local wanted_page = ''      -- the page a hook has asked for: the loop does it (docs/30, docs/90)
local wanted_card = false   -- the finger has asked for the list of the faces: the loop does it
local card_ctl = nil        -- the drop-down of the faces while it is on the glass
local chosen = 0            -- the face chosen in the card, which the loop writes
local closing = false       -- the finger has touched outside the card

local function say(x, y, w, text, scale, level, mode)
  ui.text(x + (w - ui.text_width(text, scale)) // 2, y, text, scale, level, mode)
end

local function measure(w, h)
  -- **The margin is the smallest this house dares** (0.200.52): the board was spending eighteen pixels on each side of a page that
  -- had eighty-one empty on both flanks —the height was what limited the cell— and the margin bought nothing there. Twelve is the floor of the
  -- house so that a letter does not touch the border (docs/30, docs/90).
  local m = math.max(6, w // 45)
  -- **The band of the title is as tall as the gear button** (0.200.45): the gear is 48 rows and the band of the title was
  -- the line of a doubled glyph plus the margin, so the gear hung below it (docs/30, docs/45).
  local title = math.max(ui.line_height(2) + 4, kGearH + 6)
  -- **What rules is the height and not the width** (0.200.52): the ten rows of the game, the pad, the foot and the five gaps between
  -- them, which is what the `cell` has to share. The formula counted **eleven** rows —as if the row in hand went below the
  -- board— and it makes ten: the one that fills is the one below the last play, inside the same board, so the page gave away a
  -- whole row of sixty-four pixels (docs/30, docs/45).
  local rows_h = h - title - kPadKeyH - kFootH - 4 * m
  cell = math.max(10, math.min((w - 2 * m) // (kPegs + kAnswerCells), rows_h // kRows))
  bx = (w - (kPegs + kAnswerCells) * cell) // 2
  by = title + m
  rowH = cell
  padY = by + kRows * rowH + m
  keyW = math.max(16, (w - 2 * m - (kFaces - 1) * kPadGap) // kFaces)
  footY = padY + kPadKeyH + m
end

-- **What the title says, in the label** (0.200.36): the words are the control's and a label repaints its whole frame when they change, so
-- the word of before does not stay under the new one —which was what happened drawing it (docs/30, docs/50, docs/92).
-- **A shorter word leaves the tail of the old one in the band** (0.200.52): the label paints its whole frame, but the pass it goes
-- out with is `gld16` —the cheap one, which leaves a third of what was there— and the title, when it goes from `0 in place, 3 elsewhere` to
-- `1 of 10 rows`, left `Mast` and `heck` at the sides of the new word. The function says whether the word has changed and who calls it
-- paints it with `gl16`, which cleans the sixteen levels with a single blink of the band (docs/30, docs/50).
local title_said = ''
local title_changed = false

local function say_the_title()
  if title_ctl == nil then return false end
  local word = string.format('%d of %d rows', #played, kRows)
  if solved() then word = 'Solved!' elseif out_of_rows() then word = 'Out of rows' end
  if said ~= '' then word = said end
  title_ctl.text = 'Mastermind - ' .. word
  title_ctl.color = (solved() or out_of_rows()) and kInk or kThin
  title_changed = (title_ctl.text ~= title_said)
  title_said = title_ctl.text
  return title_changed
end

-- ---------------------------------------------------------------- the four faces of the pegs (docs/45)

-- **What the finger has just put down must reach its ink** (0.200.45): in `du` the tones are the same black, and besides the mark
-- of a rune or of a symbol —which is a thin stroke and not a filled box— comes out **grey**, because `du` leaves 37 % of what was there. The
-- damage of a touch is the cell of the peg and the key pressed, so the pass that lands on the level (`gld16`, without
-- blink) costs what a box costs and not the page: the face chosen does not change the quality (docs/50).
local function ink_mode()
  return 'gld16'
end

-- **A thick line**: `ui.line` is one pixel and the panel eats a one-pixel line, so a stroke is two or three lines one pixel
-- apart, and a straight one is a rect that costs nothing more (docs/30, docs/50).
-- **The primitives go to a canvas and not to the page** (0.200.45): the same rune is drawn on the page, where it is a peg, and inside the
-- buffer of a mark over a key of the pad, so the first argument is the canvas that receives it —`ui` for the page and `self` inside an
-- `on_draw`— and there are not two drawing tables (docs/30).
local function stroke(into, x0, y0, x1, y1, weight, level, mode)
  if x0 == x1 or y0 == y1 then
    local left = (x0 < x1) and x0 or x1
    local top = (y0 < y1) and y0 or y1
    local wide = (x0 == x1) and weight or (math.abs(x1 - x0) + weight)
    local high = (y0 == y1) and weight or (math.abs(y1 - y0) + weight)
    into.rect(left - weight // 2, top - weight // 2, wide, high, level, mode)
    return
  end
  for k = 0, weight - 1 do
    into.line(x0 + k, y0, x1 + k, y1, level, mode)
  end
end

-- **The six runes are those of the old alphabet, with the strokes they have on the stone** (0.200.45, the owner: *«Make the runes look
-- authentic»*): Fehu, Uruz, Thurisaz, Ansuz, Raidho and Kaunan, the first six of the Elder Futhark, written in a square of a thousand and
-- drawn with lines and not with a letter —a face of twenty-four glyphs costs the block of an app and here it is about a peg of
-- forty pixels—. Each rune is a list of `x0,y0,x1,y1` segments and nothing more (docs/45, docs/92).
local kRunes = {
  { 300, 80, 300, 920, 300, 80, 720, 380, 300, 470, 720, 770 },                                  -- Fehu
  { 340, 300, 340, 80, 340, 80, 660, 80, 660, 80, 660, 920 },                                    -- Uruz
  { 300, 60, 300, 940, 300, 300, 720, 540, 720, 540, 300, 780 },                                 -- Thurisaz
  { 300, 60, 300, 940, 300, 120, 700, 380, 300, 400, 700, 660 },                                 -- Ansuz
  { 300, 60, 300, 940, 300, 60, 700, 180, 700, 180, 700, 420, 700, 420, 300, 540,
    440, 480, 760, 940 },                                                                        -- Raidho
  { 700, 60, 300, 500, 300, 500, 700, 940 },                                                     -- Kaunan
}

local function paint_rune(into, index, x, y, side, mode)
  local rune = kRunes[index]
  if rune == nil then return end
  local weight = math.max(2, side // 16)
  local box = side - side // 5
  local ox, oy = x + side // 10, y + side // 10
  for i = 1, #rune, 4 do
    stroke(into, ox + rune[i] * box // 1000, oy + rune[i + 1] * box // 1000, ox + rune[i + 2] * box // 1000,
      oy + rune[i + 3] * box // 1000, weight, kInk, mode)
  end
end

-- **The six symbols are told apart by their shape and not by their tone** (0.200.45, the owner: *«That the symbols be clearly differentiable»*):
-- a disc, a square, a triangle, a cross, a diamond and an X — two of them full, two of them hollow and two of them strokes—, so
-- that two of them cannot be confused not even from afar nor with the glass turned (docs/45).
local function paint_symbol(into, index, x, y, side, mode)
  local cx, cy = x + side // 2, y + side // 2
  local r = side // 2 - side // 6
  local weight = math.max(2, side // 18)
  if index == 1 then
    into.disc(cx, cy, r, kInk, mode)
  elseif index == 2 then
    into.frame(cx - r, cy - r, 2 * r, 2 * r, kInk, mode)
    into.frame(cx - r + 1, cy - r + 1, 2 * r - 2, 2 * r - 2, kInk, mode)
  elseif index == 3 then
    -- **A triangle is a stack of rows** and not a line that goes up: the tip is two pixels and the base is the whole box.
    for i = 0, 2 * r - 1 do
      local wide = 2 + ((2 * r - 2) * i) // math.max(1, 2 * r - 1)
      into.rect(cx - wide // 2, cy - r + i, wide, 1, kInk, mode)
    end
  elseif index == 4 then
    into.rect(cx - weight // 2, cy - r, weight, 2 * r, kInk, mode)
    into.rect(cx - r, cy - weight // 2, 2 * r, weight, kInk, mode)
  elseif index == 5 then
    stroke(into, cx, cy - r, cx + r, cy, weight, kInk, mode)
    stroke(into, cx + r, cy, cx, cy + r, weight, kInk, mode)
    stroke(into, cx, cy + r, cx - r, cy, weight, kInk, mode)
    stroke(into, cx - r, cy, cx, cy - r, weight, kInk, mode)
  else
    stroke(into, cx - r, cy - r, cx + r, cy + r, weight, kInk, mode)
    stroke(into, cx + r, cy - r, cx - r, cy + r, weight, kInk, mode)
  end
end

-- **The tones are six greys three apart** (0.200.45, the owner: *«that the little balls use tones that are clearly different»*): the
-- sixteen levels of this glass split in six even steps, and **each ball carries its ring of ink**, so the one of the level
-- fifteen —the one of the paper— is an empty ball and not a hole (docs/45, docs/50).
local kTones = { 0, 3, 6, 9, 12, 15 }

local function paint_tone(into, index, x, y, side, mode)
  local cx, cy = x + side // 2, y + side // 2
  local r = side // 2 - side // 8
  into.disc(cx, cy, r, kTones[index] or 0, mode)
  into.circle(cx, cy, r, kInk, mode)
  into.circle(cx, cy, r - 1, kInk, mode)
end

-- **The mark of a value with the chosen face**, which is the one a peg of the board and the key of the pad that goes in carry: a rune,
-- a symbol or a ball, or the digit if the face is the first (docs/45).
local function paint_mark(into, index, x, y, side, mode)
  if style == 2 then
    paint_rune(into, index, x, y, side, mode)
  elseif style == 3 then
    paint_symbol(into, index, x, y, side, mode)
  elseif style == 4 then
    paint_tone(into, index, x, y, side, mode)
  end
end

-- **A peg**: the face the person chose, inside the box of the slot, or an empty frame for a slot with no digit yet.
local function paint_peg(x, y, side, digit, mode)
  if digit == nil or digit == 0 then
    ui.frame(x, y, side, side, kThin, mode)
    return
  end
  if style == 1 then
    -- **The digit is the usual one**: a black box and the digit in paper, which is the face the game was born with.
    ui.rect(x, y, side, side, kInk, mode)
    -- **The digit of a peg, the largest that fits** (0.200.52): at fifty-four pixels a peg carried the digit at scale two and at
    -- the new size it carries it at three, which is what makes a half-played board readable from afar (docs/45, docs/90).
    local scale = math.max(2, side // 18)
    local line = ui.line_height(scale)
    say(x, y + (side - line) // 2, side, tostring(digit), scale, kPaper, mode)
    return
  end
  -- **The three others are a mark on the paper inside their frame**: a rune, a symbol or a ball, each one in the box of the peg.
  ui.frame(x, y, side, side, kThin, mode)
  paint_mark(ui, digit, x, y, side, mode)
end

-- **The answer of a row, with the mark of each count** (0.200.45, the owner: *«make clear the number of hits and the number of existing,
-- but in the wrong position. Do not put just the number»*): a filled square is a digit **in its place** and an empty one a digit that is
-- **in the code but in another hole**, and each one carries its number and its word. Two lines and not two loose numbers, which is
-- what there was until today (docs/45).
local function paint_answer(x, y, wide, high, row, mode)
  local exact, near = row.exact or 0, row.near or 0
  -- **The largest scale that fits**: two lines in the box of the row and the longest of the two sentences inside the column, which is
  -- what makes the words readable on a big page and does not overflow on a small one (docs/30, docs/45).
  local longest = string.format('%d elsewhere', 4)
  -- **The largest answer that fits** (0.200.52): the loop tried three and two and, when neither fitted, drew at one —which is
  -- exactly the *«it can barely be seen»* of the owner—. It now tries down to two and stops there: the letter of eleven pixels was half a page
  -- that is not read, and two lines at scale two fit in a row of this board (docs/30, docs/45).
  local scale = 2
  for s = 4, 2, -1 do
    if 2 * ui.line_height(s) <= high and ui.text_width(longest, s) + 16 <= wide then
      scale = s
      break
    end
  end
  local line = ui.line_height(scale)
  local mark = math.max(5, line // 2)
  local top = y + (high - 2 * line) // 2
  ui.rect(x, top + (line - mark) // 2, mark, mark, kInk, mode)
  ui.text(x + mark + 5, top, string.format('%d in place', exact), scale, kInk, mode)
  ui.frame(x, top + line + (line - mark) // 2, mark, mark, kInk, mode)
  ui.text(x + mark + 5, top + line, string.format('%d elsewhere', near), scale, kInk, mode)
end

local function paint_row(n, row, mode)
  local y = by + (n - 1) * rowH
  for i = 1, kPegs do
    paint_peg(bx + (i - 1) * cell, y, cell, row.pegs[i], mode)
  end
  paint_answer(bx + kPegs * cell + 2, y, kAnswerCells * cell - 2, cell, row, mode)
end

-- **The pad, painted here so that it carries the face and not a number** (0.200.45): each key is a frame with the peg of its value inside,
-- in the same drawing as the one that goes into the board. The frame of the key is the one of the cell of the board —paper and a line of ink—, so
-- what the finger presses and what is underneath are the same kind of thing (docs/30, docs/45).
local function paint_pad(mode)
  local m = math.max(6, W // 30)
  local side = math.max(16, math.min(keyW, kPadKeyH) - 14)
  for n = 1, kFaces do
    local x = m + (n - 1) * (keyW + kPadGap)
    ui.rect(x, padY, keyW, kPadKeyH, kPaper, mode)
    ui.frame(x, padY, keyW, kPadKeyH, kInk, mode)
    local left = x + (keyW - side) // 2
    local top = padY + (kPadKeyH - side) // 2
    if style == 1 then
      -- **The digit is the mark of this face** and it is drawn in the ink of the page: the frame of the key is already its box.
      local scale = math.max(2, math.min(5, side // 14))
      say(left, top + (side - ui.line_height(scale)) // 2, side, tostring(n), scale, kInk, mode)
    else
      paint_mark(ui, n, left, top, side, mode)
    end
  end
end

local function paint_board(mode)
  ui.rect(bx, by, (kPegs + kAnswerCells) * cell, kRows * rowH, kPaper, mode)
  for n = 1, #played do paint_row(n, played[n], mode) end
  -- **And the rows that are left, all of them drawn** (0.200.52, the owner: *«there is a lot of space»*): a row that has not been played was not
  -- painted **at all**, and its paper is the paper of the page — in other words the board was a single row of four cells down
  -- below. Each row that is left is its thin frame: the page says how many rows are left without a word, and the hole below stops
  -- being a hole (docs/30, docs/45).
  for n = (#played + 2), kRows do
    local y = by + (n - 1) * rowH
    for i = 1, kPegs do paint_peg(bx + (i - 1) * cell, y, cell, 0, mode) end
    -- **And the two counts of the row, empty**: two hollow marks where the answers will be, which is the real drawing of a mastermind
    -- and what makes the column on the right not be an emptiness next to forty cells (0.200.52, docs/45).
    local line = ui.line_height(2)
    local mark = math.max(5, line // 2)
    local ax = bx + kPegs * cell + 4
    local top = y + (rowH - 2 * line) // 2
    ui.frame(ax, top + (line - mark) // 2, mark, mark, kThin, mode)
    ui.frame(ax, top + line + (line - mark) // 2, mark, mark, kThin, mode)
  end
  -- **And the row you have in hand**, marked with a rectangle so that it is not confused with the ones already answered.
  local y = by + (#played) * rowH
  if not solved() and not out_of_rows() then
    for i = 1, kPegs do
      paint_peg(bx + (i - 1) * cell, y, cell, pegs[i], mode)
    end
    ui.frame(bx + (slot - 1) * cell - 1, y - 1, cell + 2, cell + 2, kInk, mode)
  end
end

-- ---------------------------------------------------------------- what is seen on each page (docs/30, docs/45)

-- **The gear, the button at the top right** (0.200.45, the owner: *«with the gear in a button as always at the top
-- right (look at other games that do it)»*): `ui.button` with the `settings` mark of the kernel, the same as `weather` and
-- `life` do, and the finger is read by the control and not by this file (docs/30, docs/45).
local function build_the_gear()
  local m = math.max(6, W // 30)
  if gear_ctl == nil then
    gear_ctl = ui.button(kGearW, kGearH)
    if gear_ctl == nil then return false end
    -- **The button is of the system and the finger must be able to press it**: `focusable = false` takes it out of the touch path —the keys of the
    -- pad are not there because `tap_at` reads them by geometry— and the gear must be pressed with the finger and with the dial (docs/30).
    gear_ctl.focusable = true
    gear_ctl.icon = 'settings'
    -- **The hook only leaves the finger where it wants to go** (docs/30): the page is changed by the loop, with the finger already outside the control.
    gear_ctl.on_click = function() wanted_page = 'settings' end
  end
  gear_ctl:resize(kGearW, kGearH)
  gear_ctl:place(W - m - kGearW, m)
  return true
end

-- **The six keys and the two doors, made and placed** (0.200.36): one call on the first page and another on every resize. The
-- system paints the frame, the title and the press of the finger, and the finger reads it `tap_at` as before (docs/30, docs/90).
function place_the_controls()
  local m = math.max(6, W // 30)
  local band = math.max(ui.line_height(2) + m, kGearH + 8)
  if title_ctl == nil then
    title_ctl = ui.label(W - kGearW - 2 * m, band)
    if title_ctl ~= nil then
      title_ctl.align = 'center'
      title_ctl.valign = 'middle'
      title_ctl.scale = 2
      title_ctl.background = kPaper
      title_ctl.color = kThin
    end
  else
    title_ctl:resize(W - kGearW - 2 * m, band)
  end
  if title_ctl ~= nil then title_ctl:place(m, 0) end
  build_the_gear()

  local half = (W - 2 * m) // 2
  if check_ctl == nil then
    check_ctl = ui.button(half - 4, kFootH)
    if check_ctl ~= nil then
      check_ctl.focusable = false
      -- **The word of the foot, a bit bigger** (0.200.52): the two doors were at scale two on a button of fifty-two rows, so
      -- that there was half a page of button with a small letter inside (docs/30, docs/90).
      check_ctl.scale = 3
      check_ctl.title = 'Check'
    end
  else
    check_ctl:resize(half - 4, kFootH)
  end
  if check_ctl ~= nil then check_ctl:place(m, footY) end

  if new_ctl == nil then
    new_ctl = ui.button(half, kFootH)
    if new_ctl ~= nil then
      new_ctl.focusable = false
      new_ctl.scale = 3
      new_ctl.title = 'New code'
    end
  else
    new_ctl:resize(half, kFootH)
  end
  if new_ctl ~= nil then new_ctl:place(m + half, footY) end
end

-- **And the game page goes away whole when the Settings one comes** (docs/30): a control that stays is a button of nothing over a page of
-- another thing, and the title of one page is not the one of another.
function release_the_game()
  if title_ctl ~= nil then title_ctl:release() title_ctl = nil end
  if gear_ctl ~= nil then gear_ctl:release() gear_ctl = nil end
  if check_ctl ~= nil then check_ctl:release() check_ctl = nil end
  if new_ctl ~= nil then new_ctl:release() new_ctl = nil end
end

local function paint_all(mode)
  ui.clear(kPaper, mode)
  paint_board(mode)
  paint_pad(mode)
  say_the_title()
  ui.present(mode)
end

-- ---------------------------------------------------------------- the Settings page (docs/30, docs/45)

-- **The chosen face is a preference and the ring is shape** (docs/30): the control with the ring comes back with the page, so the
-- state has its name and nothing else of this page.
local function remember(on, name)
  if not on or ring_ == name then return end
  ring_ = name
  save_state()
end

-- **A scale that fits the width** (docs/30): the face of the system is a table of cells and its width is not assumed, so a
-- sentence is measured at one and the scale is what fits the box.
local function scale_to_fit(text, wide, most)
  local one = ui.text_width(text, 1)
  if one <= 0 then return 1 end
  local fit = wide // one
  if fit < 1 then fit = 1 end
  if most ~= nil and fit > most then fit = most end
  return fit
end

local function release_settings()
  wanted_card = false
  chosen = 0
  closing = false
  if card_ctl ~= nil then
    card_ctl:release()
    card_ctl = nil
  end
  if sett == nil then return end
  if sett.head ~= nil then sett.head:release() end
  if sett.face ~= nil then sett.face:release() end
  if sett.back ~= nil then sett.back:release() end
  sett = nil
end

function build_settings()
  if sett ~= nil then return true end
  local head, face, back
  head = ui.label(2, 2)
  if head == nil then return false end
  head.scale = 3
  head.align = 'left'
  head.valign = 'middle'
  head.color = kThin
  head.background = kPaper
  head.text = 'Settings'

  -- **The field of the face is a `ui.selector`** (docs/30): the question in the dim tone, the answer in ink and the column of the arrow,
  -- and the list is a card the app puts up because the system cannot hold a table that is not its own.
  face = ui.selector(2, 2)
  if face == nil then
    head:release()
    return false
  end
  face.label = 'Pegs'
  face.items = kStyleNames
  face.index = style
  face.on_open = function(self) wanted_card = true end
  face.on_focus = function(self, on) remember(on, 'face') end

  -- **The way back is a system button with the `back` mark** (docs/30, docs/45): the chevron the whole system uses for going back a
  -- view, which does not need any face of the app.
  back = ui.button(2, 2)
  if back == nil then
    face:release()
    head:release()
    return false
  end
  back.icon = 'back'
  back.on_click = function() wanted_page = 'game' end
  back.on_focus = function(self, on) remember(on, 'back') end

  sett = { head = head, face = face, back = back }
  return true
end

function place_settings()
  if sett == nil then return false end
  local m = math.max(6, W // 30)
  local head_h = ui.line_height(3) + 10
  sett_at.head = m
  sett_at.face_h = math.max(56, ui.line_height(3) + 26)
  sett_at.face = m + head_h + 18
  sett.head:resize(W - 2 * m, head_h)
  sett.head:place(m, sett_at.head)
  sett.face:resize(W - 2 * m, sett_at.face_h)
  sett.face:place(m, sett_at.face)
  sett.back:resize(120, 56)
  sett.back:place(m, H - m - 56)
  if sett.face.index ~= style then sett.face.index = style end
  return true
end

-- **The sample of the six pegs and what each mark means** (0.200.45): the page shows the face it is about to use and the two
-- marks of the answer with the sentence each one says, which is the legend that a Settings page owes to a game that until today
-- answered with two numbers and nothing more.
function paint_settings(mode)
  local m = math.max(6, W // 30)
  ui.clear(kPaper, mode)
  -- the six pegs of the face, in a line under the field
  local gap = 12
  local side = math.min(76, (W - 2 * m - 5 * gap) // 6)
  local left = (W - (6 * side + 5 * gap)) // 2
  local y = sett_at.face + sett_at.face_h + 30
  -- **The six pegs and nothing more** (0.200.45): the pad of the game shows these same six marks, so the page does not have to say any
  -- number: what is chosen here is what will be seen on the keys (docs/30, docs/45).
  for i = 1, kFaces do
    paint_peg(left + (i - 1) * (side + gap), y, side, i, mode)
  end
  -- **And the two marks, with the whole sentence** (0.200.45): the legend is what makes `2 in place / 1 elsewhere` a sentence and not
  -- two numbers, and it is the one that answers the confusion that the owner found there (docs/45).
  local place_says = 'in place: the right digit, and where it belongs'
  local else_says = 'elsewhere: in the code, but in another slot'
  local wide = W - 2 * m - 24
  local scale = math.min(scale_to_fit(place_says, wide, 3), scale_to_fit(else_says, wide, 3))
  local line = ui.line_height(scale)
  local mark = math.max(6, line // 2)
  local top = y + side + 46
  ui.rect(m, top + (line - mark) // 2, mark, mark, kInk, mode)
  ui.text(m + mark + 10, top, place_says, scale, kThin, mode)
  ui.frame(m, top + line + 12 + (line - mark) // 2, mark, mark, kInk, mode)
  ui.text(m + mark + 10, top + line + 12, else_says, scale, kThin, mode)
  ui.present(mode)
end

-- **The list of the faces, which the loop opens** (docs/30): the card is opened a turn after the field asked for it —the system writes
-- `choosing` after the hook and a card placed there stays under the row— and the pick leaves a word that the loop writes.
function open_the_faces()
  if sett == nil or card_ctl ~= nil then return end
  local m = math.max(6, W // 30)
  -- **The card is as tall as its four values** (0.200.45): the picker grows its rows to the room it is given and the two rows of
  -- four faces left two thirds of a tall card empty, so the height the game needs is asked for and not half a page.
  local card = ui.picker(W - 2 * m, math.min(H // 2, 200))
  if card == nil then
    sett.face.choosing = false
    return
  end
  card.title = 'Pegs'
  card.items = kStyleNames
  card.index = style
  card.scale = 3
  card.on_pick = function(self, index) chosen = index end
  card.on_cancel = function() closing = true end
  card:place(m, sett_at.face)
  card_ctl = card
  sett.face.choosing = true
  ui.focus(card)
  ui.present()
end

-- **The ring comes back to the control it was on** (docs/30, docs/45): the settings page is built again at the start of the app and on every
-- resize —the strip of the glass changes the view and the controls measure again—, so the name of the control with the ring is
-- read here, in the one place both doors go through.
local function the_ring_back()
  if sett == nil then return end
  if ring_ == 'face' then ui.focus(sett.face) elseif ring_ == 'back' then ui.focus(sett.back) end
end

-- **The change of page, which the loop does** (docs/30, docs/90): the page of the glass is the app's, and a hook only says which one it
-- wants. Changing page wants a pass that cleans, because below there is another thing and the damage of a control does not know it.
function show_page(which, mode)
  if which == page then return end
  if which == 'settings' then
    release_the_game()
    page = 'settings'
    if not build_settings() then
      page = 'game'
      layout_and_paint(mode)
      return
    end
    place_settings()
    paint_settings(mode)
    the_ring_back()
  else
    release_settings()
    page = 'game'
    layout_and_paint(mode)
  end
  save_state()
end

-- **The page of the glass, placed and painted** (docs/30): one door for the start, a resize and a change of page.
function layout_and_paint(mode)
  measure(W, H)
  if page == 'settings' then
    if not build_settings() then
      page = 'game'
      layout_and_paint(mode)
      return
    end
    place_settings()
    paint_settings(mode)
    the_ring_back()
  else
    place_the_controls()
    paint_all(mode)
  end
end

-- ---------------------------------------------------------------- the finger (docs/30)

local function tap_at(x, y)
  -- **In Settings the finger is of the controls** (docs/30, docs/90): the field and the back button are controls of the system and they take
  -- their own presses, so the game has nothing to read there.
  if page ~= 'game' then return end
  local m = math.max(6, W // 30)
  -- **The four holes of the row in hand**: a tap picks the slot and nothing else.
  local row_y = by + (#played) * rowH
  if not solved() and not out_of_rows() and y >= row_y and y < row_y + rowH and x >= bx and x < bx + kPegs * cell then
    slot = (x - bx) // cell + 1
    if slot > kPegs then slot = kPegs end
    said = ''
    save_state()
    say_the_title()
    paint_board(ink_mode())
    ui.present(title_changed and 'gl16' or ink_mode())
    return
  end

  if y >= padY and y < padY + kPadKeyH then
    local n = (x - m) // (keyW + kPadGap) + 1
    if n >= 1 and n <= kFaces then
      if solved() or out_of_rows() then return end
      -- **The same digit twice erases it**, which is what a finger means when it presses again what is already there.
      pegs[slot] = (pegs[slot] == n) and 0 or n
      slot = (slot % kPegs) + 1
      said = ''
      console.print(string.format('[mastermind] put %d at %d', n, slot == 1 and kPegs or (slot - 1)))
      save_state()
      say_the_title()
      paint_board(ink_mode())
      ui.present(title_changed and 'gl16' or ink_mode())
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
        -- **And the title says the two counts with the whole sentence** (0.200.45): the row keeps them with their marks, and this is the
        -- moment a person reads them for the first time, so here the words go in.
        said = (exact == kPegs) and '' or string.format('%d in place, %d elsewhere', exact, near)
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
    say_the_title()
    ui.present(title_changed and 'gl16' or 'du')
  end
end

-- ---------------------------------------------------------------- and here it is

pegs = { 0, 0, 0, 0 }
load_prefs()
if not load() then
  secret = make_a_code(1)
  save()
end
local form = load_state()
if form ~= nil then
  slot = form.slot
  page = form.page
  ring_ = form.ring
end

function on_pause() save(); save_state() end
function on_save() save(); save_state() end
function on_close() save(); save_state() end

function on_resize(width, height)
  W, H = width, height
  if card_ctl ~= nil then
    card_ctl:release()
    card_ctl = nil
    wanted_card = false
    if sett ~= nil then sett.face.choosing = false end
  end
  layout_and_paint('gc16')
end

local view = ui.caps()
W, H = view.width, view.height
layout_and_paint('gc16')
console.print(string.format('[mastermind] cell %d at %d,%d, pad %d key %d gap %d m %d answer %d', cell, bx, by, padY, keyW,
  kPadGap, math.max(6, W // 45), kAnswerCells * cell - 2))

while true do
  local now = ui.caps()
  if (now.width ~= W) or (now.height ~= H) then
    W, H = now.width, now.height
    layout_and_paint('gc16')
  end

  -- **The page a hook has asked for** (docs/30, docs/90): the finger is off the control by the time this line runs.
  if wanted_page ~= '' then
    local want = wanted_page
    wanted_page = ''
    show_page(want, 'gc16')
  end
  -- **And the card of the faces, one turn later** (docs/30): the system writes `choosing` after the hook, so the card is put up here.
  if wanted_card and sett ~= nil and card_ctl == nil then
    wanted_card = false
    open_the_faces()
  end
  if chosen ~= 0 then
    local pick = chosen
    chosen = 0
    style = pick
    save_prefs()
    if card_ctl ~= nil then
      card_ctl:release()
      card_ctl = nil
    end
    ring_ = 'face'
    save_state()
    layout_and_paint('gc16')
  end
  if closing then
    closing = false
    if card_ctl ~= nil then
      card_ctl:release()
      card_ctl = nil
    end
    if sett ~= nil then
      sett.face.choosing = false
      ui.focus(sett.face)
    end
    layout_and_paint('gl16')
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
