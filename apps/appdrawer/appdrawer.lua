-- appdrawer: **the apps of the phone in a grid of pictures and names** (26/12/2026).
--
-- The owner: *«Fes una app lua que llisti les apps android, obtingui les seves icones i les mostri en una graella UI,
-- aquesta app només serà compatible amb la compilació android»*.
--
-- **The list is the phone's** (`launcher.apps()`): one cell per app that has a launcher entry, with the name Android
-- calls it and the picture it draws for it (`launcher.icon`). A finger on a cell starts that app (`launcher.run`), which
-- is what a drawer is for (docs/30, docs/50).
--
-- **The pictures are packed once** in this app's own ground (`/data/appdrawer/icons/<id>.ics`): the phone hands a PNG
-- over, `fs.write` puts it in the flash and `fs.pack` turns it into the four-bit picture that the grid draws without
-- decoding anything (docs/30, docs/70). An app whose picture cannot be had draws its first letter, which is what the
-- launcher of the glass does, and the console says so once.
--
-- **This app exists only on the phone** (`boards: ["android-device"]`): the table `launcher` is not on any other board.

local kLayout = 'v1'
local kStateBytes = 256

local view = ui.caps()

-- **Every size is a millimetre first** (docs/93): the page of the phone keeps the 9.2 pixels a millimetre of the
-- system, so the margin of two millimetres is twenty pixels, a picture of the drawer is 108 px (11.7 mm) and a cell of
-- **three columns** is two hundred wide (21 mm), which is a finger with room to spare and a name that fits: four columns
-- broke «Settings» in two lines of six letters (seen in the emulator).
local kMargin = 20
local kTop = 12
local kTitleH = 56
local kColumns = 3
local kIcon = 108
-- **The name of an app goes at scale 3**, which is the size the launcher of the glass gives it on this phone
-- (`home_eink` asks for 33 px of line) and it is what makes four columns of names fit (docs/93).
local kLabelScale = 3
local kLabelLines = 2
-- **A cell is new ink over paper and does not flash**: what the grid paints of a cell is a picture on a clean box
-- (docs/30, docs/50).
local kCellMode = 'gld16'
-- **The finger that opened the drawer is not a launch** (docs/30, docs/90): the tap that pressed the cell of the
-- launcher is still in the air when this page is built, and its lift lands on the cell that happens to be under it —
-- the drawer opened and, under the finger, an app started (seen on the phone: Play Store). A second of silence.
local kSettle = 1000
local built_at = 0
-- **The pages of the drawer are this app's** (26/12/2026): a grid of the system holds sixty-four cells and the phone has
-- two hundred apps, so a page of cells is built at a time and the finger that walks sideways turns it here —the same
-- gesture, the same distance as the viewer of pictures (docs/30, docs/90)—.
local kSwipe = 60

local function fresh()
  return (sys.time_ms() or 0) < built_at + kSettle
end

local title, count_label, note, grid, count_w
local cells = {}
local drawer = {}
local total = 0
local pages = 1
local page_now = 1
local state_block = nil
local focus_id = nil
local said = {}

local function the_state()
  -- **A block the system has taken back cannot be used** (0.192.55, docs/30): it is asked again, and if there is no room
  -- the page is built as if it were the first time.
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
  local lines = { kLayout, string.format('page=%d', page_now) }
  if focus_id ~= nil then lines[#lines + 1] = 'focus=' .. focus_id end
  block:write(0, table.concat(lines, '\n'))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return end
  local text = block:read(0, kStateBytes) or ''
  local zero = text:find('\0', 1, true)
  if zero ~= nil then text = text:sub(1, zero - 1) end
  if (text:match('^([^\n]*)') or '') ~= kLayout then return end
  local page = tonumber(text:match('\npage=(%-?%d+)') or '')
  if page ~= nil and page >= 1 and page <= 1024 then page_now = page end
  focus_id = text:match('\nfocus=([^\n]+)')
end

-- ---------------------------------------------------------------- the pictures

-- **The picture of one app, packed where this app can draw it**: the phone's PNG is written, packed to the side of a
-- cell and the PNG thrown away, so the second time the page opens costs a `stat` and no Java at all (docs/30, docs/70).
local function the_picture(id)
  local folder = fs.data('icons')
  local packed = folder .. '/' .. id .. '.ics'
  local there = fs.stat(packed)
  if there ~= nil and (there.size or 0) > 8 then return packed end
  local png = launcher.icon(id)
  if png == nil then return nil end
  fs.mkdir(folder)
  local temp = folder .. '/' .. id .. '.png'
  if fs.write(temp, png) == nil then return nil end
  local bytes = fs.pack(temp, packed, kIcon)
  fs.remove(temp)
  if bytes == nil then return nil end
  return packed
end

local function say_the_fault(id)
  if said[id] then return end
  said[id] = true
  console.print('appdrawer: ' .. id .. ' has no picture')
end

-- ---------------------------------------------------------------- the page

local function give_back()
  for i = 1, #cells do
    local one = cells[i]
    if one.cell ~= nil then one.cell:release() end
  end
  cells = {}
  if grid ~= nil then
    grid:release()
    grid = nil
  end
  if title ~= nil then
    title:release()
    title = nil
  end
  if count_label ~= nil then
    count_label:release()
    count_label = nil
  end
  if note ~= nil then
    note:release()
    note = nil
  end
end

-- **One cell: the picture, the name and the finger**: the box is a `ui.grid_entry` and what is inside is this app's —
-- a canvas with the packed picture and a label with the name (docs/30, docs/90).
local function add_cell(cell_w, cell_h, name_w, label_h, one)
  local cell = ui.grid_entry(cell_w, cell_h)
  if cell == nil then return end
  cell.background = 15

  local picture = ui.canvas(kIcon, kIcon)
  if picture ~= nil then
    local face = the_picture(one.id)
    if face == nil then say_the_fault(one.id) end
    local letter = string.upper(string.sub(one.label ~= '' and one.label or one.id, 1, 1))
    picture:place((cell_w - kIcon) // 2, 4)
    -- **The picture paints itself and hears whether the cell is on ink** (docs/30, docs/92): a canvas with no `on_draw`
    -- cannot turn over and would compose a white box on the block of the focused cell.
    picture.on_draw = function(self, inverted)
      self:clear(15, kCellMode)
      if face ~= nil then
        self:image(0, 0, face, kIcon, kIcon, kCellMode)
      elseif letter ~= '' then
        local wide = ui.text_width(letter, 5)
        local high = ui.line_height(5)
        self:text((kIcon - wide) // 2, (kIcon - high) // 2, letter, 5, 0, kCellMode)
      end
      if inverted then self:invert(0, 0, kIcon, kIcon, kCellMode) end
    end
    cell:add(picture)
  end

  local name = ui.label(name_w, label_h)
  if name ~= nil then
    name:place((cell_w - name_w) // 2, 4 + kIcon + 4)
    name.text = one.label
    name.scale = kLabelScale
    name.lines = kLabelLines
    name.align = 'center'
    name.color = 0
    name.background = 15
    cell:add(name)
  end

  -- **The ring of the dial and the finger both come here** (docs/30): the click of a cell is the click of a control.
  cell.on_focus = function(self, on)
    if not on then return end
    focus_id = one.id
    save_state()
  end

  cell.on_click = function()
    if fresh() then return end
    local ok, err = launcher.run(one.id)
    if ok then
      console.print('appdrawer: ' .. one.id)
    else
      console.print('appdrawer: ' .. one.id .. ' cannot start: ' .. tostring(err and err.message or err))
    end
  end

  grid:add(cell)
  cells[#cells + 1] = { cell = cell, picture = picture, name = name }
end

local function read_the_apps()
  drawer = {}
  if launcher == nil then return end
  local list = launcher.apps()
  if list == nil then return end
  for i = 1, #list do
    local one = list[i]
    if one ~= nil and (one.id or '') ~= '' then
      local label = one.label
      if label == nil or label == '' then label = one.id end
      drawer[#drawer + 1] = { id = one.id, label = label }
    end
  end
  -- **The names in order**: the order the phone gives is the one it lists them in, which is nobody's order, and a drawer
  -- is looked for by the name of what is being opened.
  table.sort(drawer, function(a, b)
    local left, right = string.lower(a.label), string.lower(b.label)
    if left == right then return a.id < b.id end
    return left < right
  end)
  local c = launcher.caps()
  total = (c ~= nil and c.count) or #drawer
end

-- **How many cells fit in a page**: the rows of the box the grid has, which is what makes a page of the drawer this
-- app's and not the widget's (docs/30, docs/93).
local function measure()
  local width = view.width - 2 * kMargin
  local label_h = kLabelLines * ui.line_height(kLabelScale)
  local cell_h = 4 + kIcon + 4 + label_h + 4
  local cell_w = width // kColumns
  local height = view.height - kTop - kTitleH - kMargin
  local rows = height // cell_h
  if rows < 1 then rows = 1 end
  local per_page = rows * kColumns
  pages = (#drawer + per_page - 1) // per_page
  if pages < 1 then pages = 1 end
  return width, height, cell_w, cell_h, label_h, per_page
end

local function build()
  give_back()
  cells = {}

  local width, height, cell_w, cell_h, label_h, per_page = measure()
  if page_now > pages then page_now = pages end
  if page_now < 1 then page_now = 1 end

  ui.clear(15)
  -- **The place before the words**: a label paints its text where it is at the moment the words arrive, and one that is
  -- given its text while it is still at (0, 0) leaves that ink on the page for ever —the ghost of `Apps` under the bar of
  -- the phone—. And the two words of the header do not step on each other: a label paints its own box, so the count
  -- takes the width it needs and the title is given the rest.
  -- **Right the page, and left the count**: the drawer has as many pages as the phone's apps need and a person who does
  -- not know how many there are turns one and finds the end (26/12/2026).
  local count_text = string.format('%d / %d', page_now, pages)
  count_w = ui.text_width(count_text, 4) + 8
  if count_w > view.width // 2 then count_w = view.width // 2 end
  title = ui.label(view.width - 2 * kMargin - count_w, kTitleH)
  if title ~= nil then
    title:place(kMargin, kTop + 8)
    title.text = 'Apps'
    title.scale = 5
    title.align = 'left'
    title.color = 0
    title.background = 15
  end
  count_label = ui.label(count_w, kTitleH)
  if count_label ~= nil then
    count_label:place(view.width - kMargin - count_w, kTop + 8)
    count_label.text = count_text
    count_label.scale = 4
    count_label.align = 'right'
    count_label.valign = 'middle'
    count_label.color = 0
    count_label.background = 15
  end

  if launcher == nil or sys.caps().launcher ~= true then
    note = ui.label(view.width - 2 * kMargin, 2 * ui.line_height(4))
    if note ~= nil then
      note.text = 'This board is not a phone: there are no apps to draw.'
      note.scale = 4
      note.lines = 0
      note.color = 0
      note.background = 15
      console.print('appdrawer: this board is not a phone')
      note:place(kMargin, kTop + kTitleH + 12)
    end
    return
  end

  local name_w = cell_w - 8
  if width < 200 or height < cell_h then
    console.print('appdrawer: the glass is too small for a grid in it')
    return
  end

  grid = ui.icon_grid(width, height)
  if grid == nil then
    console.print('appdrawer: there is no room for the grid of the drawer')
    return
  end
  grid.columns = kColumns
  grid.scale = kLabelScale
  grid.index = 1
  grid:place(kMargin, kTop + kTitleH)

  -- **A page of cells at a time**: the apps that fall on this page of the phone's list.
  local first = (page_now - 1) * per_page + 1
  local last = first + per_page - 1
  if last > #drawer then last = #drawer end
  for i = first, last do
    add_cell(cell_w, cell_h, name_w, label_h, drawer[i])
  end

  -- **Where the person was**: the ring on the cell of the app that was being looked at when it is on this page, and the
  -- first one when it is not (docs/30, docs/90).
  local start = 1
  for i = first, last do
    if drawer[i].id == focus_id then
      start = i - first + 1
      break
    end
  end
  grid.index = start
  if cells[start] ~= nil and cells[start].cell ~= nil then ui.focus(cells[start].cell) end

  built_at = sys.time_ms() or 0
  console.print(string.format('appdrawer: %d of %d apps, page %d of %d', #drawer, total, page_now, pages))
end

local function layout()
  if count_w == nil then count_w = 0 end
  if title ~= nil then
    title:resize(view.width - 2 * kMargin - count_w, kTitleH)
    title:place(kMargin, kTop + 8)
  end
  if count_label ~= nil then
    count_label:place(view.width - kMargin - count_w, kTop + 8)
  end
end

-- ------------------------------------------------------------------ the app

load_state()
read_the_apps()
build()
layout()
ui.present()
save_state()

-- **The pages are the grid's** and the finger that walks sideways turns them (docs/30, docs/90): this file reads no
-- gesture at all. The only thing it does in its turns is look every ten seconds whether the phone has one more app
-- than when the page was built, which is the only change a drawer that is open can see.
function on_resize(w, h)
  view = ui.caps()
  ui.clear(15)
  read_the_apps()
  build()
  layout()
  ui.present()
end

function on_pause() save_state() end
function on_save() save_state() end
function on_close()
  save_state()
  give_back()
end

-- **The finger that walks sideways turns the page of the drawer**: the grid of a page is one page long, so the gesture is
-- this app's, with the same distance and the same sides as the viewer of the pictures (`images`) and of the widget it
-- would be if a grid could hold the two hundred apps of a phone (docs/30, docs/90).
local function turn_the_page(step)
  local want = page_now + step
  if want < 1 or want > pages then return end
  page_now = want
  focus_id = nil
  build()
  layout()
  ui.present()
  save_state()
end

local built_total = total
local last_look = sys.time_ms() or 0
while true do
  local gesture = touch.gesture()
  while gesture do
    if gesture.kind == 'drag' and math.abs(gesture.dx) >= kSwipe and math.abs(gesture.dx) > math.abs(gesture.dy) then
      turn_the_page((gesture.dx < 0) and 1 or -1)
    end
    gesture = touch.gesture()
  end
  sys.delay(100):await()
  local now = sys.time_ms() or 0
  if now - last_look >= 10000 then
    last_look = now
    local c = (launcher ~= nil) and launcher.caps() or nil
    local count = (c ~= nil and c.count) or 0
    if count ~= built_total then
      built_total = count
      read_the_apps()
      build()
      layout()
      ui.present()
    end
  end
end
