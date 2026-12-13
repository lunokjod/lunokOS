-- picross: nonograms, with a finger and that is all (docs/45).
--
-- **The numbers are the rule and the picture is the answer**: each row and each column carries the lengths of its runs of filled
-- cells, in order, and the person fills the grid until the picture appears. One tap fills the cell, the second crosses it and the
-- third leaves it as it was —three states in one finger, which is all this glass has— (docs/30, docs/45).
--
-- **The pictures are of the file and are not generated**: a handful of ten by ten drawings written here as `#` and `.`, because a
-- nonogram generated blindly is a page not worth looking at and a drawn one is what a person hangs on the wall.
-- The clues of each row and of each column are counted from the picture, so adding one is writing ten lines.
--
-- **The drawing is data and the number of the picture is the shape** (docs/30, docs/45): the cells and the picture live in
-- `fs.data('game.txt')` and come back where they were; the picture that was open —and the last cell a finger touched— is the
-- shape of the page and goes to `sys.session('state', 1024)`.

-- **The three taps do not close a game** (0.190.254): the page reads every tap, so the gesture is hers.
if touch ~= nil and touch.triple_tap_close ~= nil then touch.triple_tap_close(false) end

local kSide = 10
local kPaper = 15
local kInk = 0
local kThin = 8
local kMark = 12
local kUnknown = 0
local kFilled = 1
local kCrossed = 2
local kFootH = 46
local kStateBytes = 1024
local kLayout = 'v1'
local kFileName = 'game.txt'

-- **The pictures**, ten by ten and with `#` for a filled cell: the heart, the house, the Christmas tree and the star.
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

-- **What the picture asks for, counted and not written by hand**: the runs of each row and of each column, in order. An empty row has one
-- clue that is zero, and the zero is not painted.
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
  -- **The lines are separated with a break** (0.200.36): `table.concat` without a separator wrote `v111010…` and `load()` never found
  -- the `v1`, so the drawing never came back where it was (docs/30).
  local body = { 'v1', tostring(picture) }
  for i = 1, kSide * kSide do body[#body + 1] = tostring(cells[i]) end
  local written = fs.write(fs.data(kFileName), table.concat(body, '\n'))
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
  -- **A block the system has taken cannot be used** (0.192.55): a `clear()` on a block that is gone raises and ends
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

-- **The doors of the foot and the line of the title are controls and not drawings** (0.200.36, the owner: *«the new apps do not use UI, I see many
-- fake buttons made by hand»*): `ui.button` and `ui.label`, so the system gives them the weight of the frame, the relief of the pressed one and
-- their own face, and the band of the title erases itself when the word changes. **It is `focusable = false`** as in the Snake and the Tetris:
-- the page reads the finger at `tap_at` and the dial has nothing to do (docs/30, docs/45, docs/90).
local title_ctl, next_ctl, clear_ctl = nil, nil, nil
-- **The placement goes up here and the body down here** (and that is why the declaration goes first): in Lua a `local function` that comes later
-- does not exist for the one that calls it before, and what would come out is `attempt to call a nil value` on the first page (docs/30).
local place_the_controls

local function say(x, y, w, text, scale, level, mode)
  ui.text(x + (w - ui.text_width(text, scale)) // 2, y, text, scale, level, mode)
end

local function measure(w, h)
  local m = math.max(6, w // 30)
  local title = ui.line_height(2) + m
  -- **The width of the clues is commanded by the longest clue** (docs/90): a picture whose rows need four numbers is a picture with
  -- four columns of digits on its left, and one of five does not fit if the number has not been measured before.
  local wide, tall, numH = 1, 1, ui.text_width('0', 2)
  for r = 1, kSide do
    if #row_clues[r] > wide then wide = #row_clues[r] end
  end
  for c = 1, kSide do
    if #col_clues[c] > tall then tall = #col_clues[c] end
  end
  -- **Two numbers that touch are one number** (0.200.30): `2 2` and `22` are two distinct clues and the first version drew them
  -- stuck together (`22`), so the most important clue of the row could not be read. The air of a whole number is what
  -- separates them, and the column of the clues is what this separation costs (docs/90).
  local gap = math.max(5, numH // 2)
  clueW = wide * numH + (wide - 1) * gap + 6
  clueH = tall * (ui.line_height(2) + 2) + 6
  local room_w = w - 2 * m - clueW
  local room_h = h - title - kFootH - 2 * m - clueH
  cell = math.max(6, math.min(room_w, room_h) // kSide)
  bx = m + clueW
  by = title + m + clueH
  footY = by + kSide * cell + m
  place_the_controls()
end

local function cell_at(i)
  local row = (i - 1) // kSide
  local col = (i - 1) % kSide
  return bx + col * cell, by + row * cell
end

-- **How many cells the picture has**, which is what the title says on the right: a picture that does not say how many are missing is a page
-- where the person does not know if it is going well or if it is going too fast.
local function count_of_the_picture()
  local n = 0
  for i = 1, kSide * kSide do
    if solution_at(i) then n = n + 1 end
  end
  return n
end

-- **What the title says, in the label** (0.200.36): the words are the control's and a label repaints its whole frame when they change, so
-- the word from before does not stay under the new one —which is what happened drawing it (docs/30, docs/50, docs/92).
-- **A shorter word leaves the tail of the previous one on the band** (0.200.52): the label paints its whole frame but goes out with
-- the cheap pass, and `Picross - Heart - 26 of 54` → `Picross - Heart - Cleared` left the tail of the first. The function says if the word
-- has changed and the one that calls it paints it with `gl16`, which cleans the band with a single blink (docs/30, docs/50).
local title_said = ''
local title_changed = false

local function say_the_title()
  if title_ctl == nil then return false end
  local word = solved() and 'Solved!' or string.format('%d of %d', how_many_filled(), count_of_the_picture())
  if said ~= '' then word = said end
  title_ctl.text = string.format('Picross - %s - %s', kPictures[picture].name, word)
  title_ctl.color = solved() and kInk or kThin
  title_changed = (title_ctl.text ~= title_said)
  title_said = title_ctl.text
  return title_changed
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

-- **The two doors of the foot, made and placed** (0.200.36): one call on the first page and another on every resize; the system
-- paints the frame and the press, and the finger is read by `tap_at` as before (docs/30, docs/90).
function place_the_controls()
  local m = math.max(6, W // 30)
  local half = (W - 2 * m) // 2
  if title_ctl == nil then
    title_ctl = ui.label(W, by - clueH - m)
    if title_ctl ~= nil then
      title_ctl.align = 'center'
      title_ctl.valign = 'middle'
      title_ctl.scale = 2
      title_ctl.background = kPaper
      title_ctl.color = kThin
    end
  else
    title_ctl:resize(W, by - clueH - m)
  end
  if title_ctl ~= nil then title_ctl:place(0, 0) end

  if next_ctl == nil then
    next_ctl = ui.button(half - 4, kFootH)
    if next_ctl ~= nil then
      next_ctl.focusable = false
      next_ctl.scale = 2
      next_ctl.title = 'Next'
    end
  else
    next_ctl:resize(half - 4, kFootH)
  end
  if next_ctl ~= nil then next_ctl:place(m, footY) end

  if clear_ctl == nil then
    clear_ctl = ui.button(half, kFootH)
    if clear_ctl ~= nil then
      clear_ctl.focusable = false
      clear_ctl.scale = 2
      clear_ctl.title = 'Clear'
    end
  else
    clear_ctl:resize(half, kFootH)
  end
  if clear_ctl ~= nil then clear_ctl:place(m + half, footY) end
end

local function paint_all(mode)
  ui.clear(kPaper, mode)
  paint_board(mode)
  paint_clues(mode)
  say_the_title()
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
  say_the_title()
  paint_board('du')
  ui.present(title_changed and 'gl16' or 'du')
end

local function tap_at(x, y)
  local m = math.max(6, W // 30)
  if x >= bx and x < bx + kSide * cell and y >= by and y < by + kSide * cell then
    local col = (x - bx) // cell
    local row = (y - by) // cell
    local i = row * kSide + col + 1
    -- **One tap fills and the second undoes it; the cross is a long press** (0.200.30, and this is what a real nonogram does):
    -- a single finger that goes through the three states forces two taps to go back, and the cross is an annotation and not a state of the
    -- cell. A tap on a cross means «this one yes» (docs/45).
    if cells[i] == kFilled then
      cells[i] = kUnknown
    else
      cells[i] = kFilled
    end
    sel = i
    said = ''
    save()
    save_state()
    say_the_title()
    paint_board('du')
    ui.present(title_changed and 'gl16' or 'du')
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
    -- **The picture of the shape commands over the one of the file when it is another** (docs/30): the page a person left behind is the one
    -- that comes back, and the drawing that was there is the one of that page.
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
