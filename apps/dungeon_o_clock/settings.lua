-- The settings page and the gear key that opens it over the paused game.

local M = {}
local kDifficulty = require('difficulty')
local kItems = require('items')
local minimap = require('minimap')
local tile_anchors = require('tile_anchors')
local kDiary = require('diary')
local kBooks = require('books')

local kPrefs = '/cfg/dungeon_o_clock.txt'
local kThicknessMin, kThicknessMax = 0, 5
local kGridCols = 2
local kGridCellMax = 84
local kGridCellMin = 65
-- **Three replies are three rows of a finger** (30/12/2026): Read, Use and Drop are 86 px (9.3 mm) each under the
-- title of the card; a card of 240 px put the three of them at 59 px, under the 9 mm of docs/93, and side by side
-- cut their words.
local kItemMenuW, kItemMenuH = 260, 320
-- **The two settings of the clock**: how long a day of the game lasts on the wall clock and how many days a season
-- takes. `minimap` reads them at every tick, so a change is in force the moment it is made.
local kClocks = {
  { key = 'day_hours', label = 'Day length', values = { 3, 6, 9 }, words = { '3 h', '6 h', '9 h' } },
  { key = 'season_days', label = 'Season length', values = { 5, 10, 20 },
    words = { '5 days', '10 days', '20 days' } },
}

M.thickness = 0
M.selectors = {}
M.mini = nil
M.grid = nil
M.grid_rect = nil
M.grid_cells = nil
M.item_menu = nil
M.item_action = nil
M.trade = nil
M.trade_rect = nil
M.trade_cells = nil
M.trade_coins = nil
M.trade_status = nil
M.trade_pick = nil
M.trade_confirm = false

local function line_height()
  local h = ui.line_height(4) or 0
  return (h > 0) and h or 44
end

kItems.on_change(function()
  if M.grid_cells ~= nil then
    local bag = kItems.bag()
    for i = 1, #M.grid_cells do
      local cell = M.grid_cells[i]
      if cell ~= nil then
        cell.focusable = bag[i] ~= nil
        cell:invalidate()
      end
    end
  elseif M.grid ~= nil then
    M.grid:invalidate()
  end
  if M.trade ~= nil then M.refresh_trade() end
end)

local function draw_sprite(canvas, sprite, x, y, w, h)
  local g = tile_anchors.box(sprite)
  local dw, dh = w, h
  if g ~= nil and g[1] > 0 and g[2] > 0 then
    local s = math.min(w / g[1], h / g[2])
    dw = math.max(1, math.floor(g[1] * s + 0.5))
    dh = math.max(1, math.floor(g[2] * s + 0.5))
  end
  local ix = x + (w - dw) // 2
  local iy = y + (h - dh) // 2
  canvas:image(ix, iy, tile_anchors.path(sprite), dw, dh, nil, true)
end

local function grid_metrics(mini, W, H, margin, line)
  local gap = mini.gap or 8
  local cols = kGridCols
  local rows = (kItems.slots() + cols - 1) // cols
  local size = mini.size or 224
  local mini_x = mini.x or (W - margin - size)
  local mini_y = mini.y or (H - margin - size)
  local hint_top = H - margin - (mini.hint_lines or 3) * line
  local map_bottom = math.min(mini_y - line - 14, hint_top - 12) - 8
  local bottom = hint_top - gap
  local top = map_bottom + gap
  local avail_w = mini_x - margin - gap
  local avail_h = bottom - top
  local cell_w = (avail_w - (cols - 1) * gap) // cols
  local cell_h = (avail_h - (rows - 1) * gap) // rows
  local cell = math.min(cell_w, cell_h)
  if cell > kGridCellMax then cell = kGridCellMax end
  if cell < kGridCellMin then cell = kGridCellMin end
  local w = cols * cell + (cols - 1) * gap
  local h = rows * cell + (rows - 1) * gap
  return { x = margin, y = bottom - h, w = w, h = h, cell = cell, gap = gap, cols = cols, rows = rows }
end

local function draw_grid_cell(canvas, index)
  local caps = canvas:caps()
  local rect = M.grid_rect
  local w = (caps ~= nil and caps.width) or ((rect ~= nil and rect.cell) or 0)
  local h = (caps ~= nil and caps.height) or w
  if w <= 2 or h <= 2 then return end
  canvas:clear(15)
  canvas:frame(0, 0, w, h, 0)
  canvas:frame(1, 1, w - 2, h - 2, 0)
  local id = kItems.bag()[index]
  local sprite = id ~= nil and kItems.sprite(id) or nil
  if sprite ~= nil then
    local pad = math.max(8, math.min(w, h) // 7)
    draw_sprite(canvas, sprite, pad, pad, w - 2 * pad, h - 2 * pad)
  end
end

local function draw_trade_cell(canvas, cell, sprite, selected)
  canvas:clear(15)
  local edge = selected and 4 or 2
  for i = 0, edge - 1 do canvas:frame(i, i, cell - 2 * i, cell - 2 * i, 0) end
  if sprite ~= nil then
    local pad = math.max(8, cell // 7)
    draw_sprite(canvas, sprite, pad, pad, cell - 2 * pad, cell - 2 * pad)
  end
end

local function draw_coin_cell(canvas, width, height, amount, highlighted)
  canvas:clear(15)
  local edge = highlighted and 4 or 2
  for i = 0, edge - 1 do canvas:frame(i, i, width - 2 * i, height - 2 * i, 0) end
  local icon = math.min(56, height - 16)
  local pad = 12
  draw_sprite(canvas, 'coins', pad, (height - icon) // 2, icon, icon)
  local line = ui.line_height(4) or 28
  canvas:text(pad + icon + 10, (height - line) // 2, tostring(amount) .. 'c', 4, 0)
end

local function clamp(value)
  value = math.floor(tonumber(value) or 0)
  if value < kThicknessMin then value = kThicknessMin end
  if value > kThicknessMax then value = kThicknessMax end
  return value
end

-- **The row of the clock a key names and the index of its value**: `minimap` keeps the numbers of the run and the
-- page only shows them as words, so the option writes through `minimap` and the day, the hour and the season follow.
local function clock_row(key)
  for i = 1, #kClocks do
    if kClocks[i].key == key then return kClocks[i] end
  end
  return nil
end

local function clock_index(key)
  local row, now = clock_row(key), minimap[key]
  for i = 1, #row.values do
    if row.values[i] == now then return i end
  end
  return 1
end

local function clock_set(key, value, mini)
  local row = clock_row(key)
  for i = 1, #row.values do
    if row.values[i] == value then
      if key == 'day_hours' then
        minimap.set_day_hours(value, mini)
      else
        minimap.set_season_days(value, mini)
      end
      return true
    end
  end
  return false
end

local function save_settings()
  local body = 'silhouette=' .. tostring(M.thickness) .. '\ndifficulty=' .. kDifficulty.current() ..
    '\nday_hours=' .. tostring(minimap.day_hours) .. '\nseason_days=' .. tostring(minimap.season_days) ..
    '\nalways_daylight=' .. (minimap.always_daylight and '1' or '0') .. '\n'
  local written, why = fs.write(kPrefs, body)
  if written == nil then
    local said = (type(why) == 'table') and (why.code or why.message) or why
    console.print('[dungeon_o_clock] could not save the settings: ' .. tostring(said))
  end
end

local function load_settings()
  local text = fs.read(kPrefs)
  if type(text) ~= 'string' then return end
  local value = tonumber(text:match('silhouette=(%d+)'))
  if value ~= nil then M.thickness = clamp(value) end
  local level = text:match('difficulty=([%a]+)')
  if level ~= nil then kDifficulty.set_current(level) end
  local hours = tonumber(text:match('day_hours=(%d+)'))
  if hours ~= nil then clock_set('day_hours', hours, nil) end
  local days = tonumber(text:match('season_days=(%d+)'))
  if days ~= nil then clock_set('season_days', days, nil) end
  minimap.set_always_daylight(text:match('always_daylight=1') ~= nil)
end

load_settings()

local function close_item_menu()
  local card = M.item_menu
  M.item_menu = nil
  if card ~= nil and M.mini ~= nil and M.mini.dialog == card then
    M.mini.dialog = nil
    card:release()
  end
end

local function open_item_menu(mini, index, x, y)
  local id = kItems.bag()[index]
  if id == nil then return end
  close_item_menu()
  local opts = {}
  -- **A manuscript or a book has a Read first** (30/12/2026, the owner: *«Els llibres es poden llegir... Cada
  -- manuscrit te un "use" i un "read" que explica que fa»*).
  if kItems.readable(id) then opts[#opts + 1] = 'Read' end
  if kItems.usable(id) then opts[#opts + 1] = 'Use' end
  if kItems.droppable(id) then opts[#opts + 1] = 'Drop' end
  if #opts == 0 then return end
  local menu = ui.menu(kItemMenuW, kItemMenuH)
  if menu == nil then return end
  menu.title = kItems.label(id)
  menu.items = opts
  menu.index = 1
  local caps = ui.caps()
  local W = (caps ~= nil and caps.width) or 540
  local H = (caps ~= nil and caps.height) or 892
  local mx = x
  if mx + kItemMenuW > W - 12 then mx = W - 12 - kItemMenuW end
  if mx < 12 then mx = 12 end
  local my = y - kItemMenuH - 8
  if my < 12 then my = 12 end
  if my + kItemMenuH > H - 12 then my = H - 12 - kItemMenuH end
  if my < 12 then my = 12 end
  menu:place(mx, my)
  ui.present()
  menu.on_pick = function(self, which)
    local pick = opts[which]
    self:release()
    M.item_menu = nil
    if mini.dialog == self then mini.dialog = nil end
    if pick == 'Read' then
      M.item_action = { action = 'read', slot = index }
    elseif pick == 'Use' then
      M.item_action = { action = 'use', slot = index }
    elseif pick == 'Drop' then
      M.item_action = { action = 'drop', slot = index }
    end
    mini.swallow = true
  end
  menu.on_cancel = function(self)
    if mini.dialog == self then mini.dialog = nil end
    M.item_menu = nil
  end
  M.item_menu = menu
  mini.dialog = menu
  mini.swallow = true
end

function M.main_button(keep, mini, w, margin, y, ready)
  M.mini = mini
  close_item_menu()
  M.grid = nil
  M.grid_rect = nil
  M.grid_cells = nil
  -- **The gear has no frame** (docs/92): the smallest key a finger finds is 7 mm (65 px, docs/93) and a key without
  -- edges is its mark in ink on the paper of the page, with no box and no shadow around it.
  local gear = mini.gear or mini.button_w
  local key = ui.button(gear, gear)
  if key == nil then return end
  key.framed = false
  key.background = 15
  key.border = 0
  key.color = 0
  key.icon = 'settings'
  key.on_click = function()
    if ready == nil or ready() then
      M.trade = nil
      mini.swallow = true
      mini.open_settings = true
    end
  end
  key:place(w - margin - gear, y)
  keep(key)
  -- **The diary is the key to the left of the gear** (26/12/2026, the owner: *«A l'esquerra del botó de settings, vull
  -- unaltre botó amb un llibre»*): the same unframed key of 9 mm, with the mark of an open book, and it opens the page
  -- of the days of the run (`diary.lua`).
  local book = ui.button(gear, gear)
  if book ~= nil then
    book.framed = false
    book.background = 15
    book.border = 0
    book.color = 0
    book.icon = 'book'
    book.on_click = function()
      if ready == nil or ready() then
        M.trade = nil
        mini.swallow = true
        mini.open_diary = true
      end
    end
    book:place(w - margin - 2 * gear - mini.gap, y)
    keep(book)
  end
  local caps = ui.caps()
  local H = (caps ~= nil and caps.height) or 892
  local line = line_height()
  local rect = grid_metrics(mini, w, H, margin, line)
  M.grid_rect = rect
  M.grid_cells = {}
  for i = 1, kItems.slots() do
    local slot = i
    local col = (i - 1) % rect.cols
    local row = (i - 1) // rect.cols
    local cx = rect.x + col * (rect.cell + rect.gap)
    local cy = rect.y + row * (rect.cell + rect.gap)
    local cell = ui.canvas(rect.cell, rect.cell)
    if cell ~= nil then
      cell:place(cx, cy)
      cell.focusable = kItems.bag()[i] ~= nil
      cell.on_draw = function(canvas) draw_grid_cell(canvas, slot) end
      cell.on_click = function()
        mini.swallow = true
        open_item_menu(mini, slot, cx, cy)
      end
      keep(cell)
      M.grid_cells[i] = cell
    end
  end
  M.grid = M.grid_cells[1]
end

local function close_card()
  close_item_menu()
  if M.card ~= nil then
    M.card:release()
    M.card = nil
  end
  for _, row in pairs(M.selectors) do row.widget.choosing = false end
  M.cancel_pick = false
end

local function header(keep, mini, W, margin, text)
  local back = ui.button(mini.button_w, mini.button_h)
  if back ~= nil then
    back.framed = false
    back.background = 15
    back.color = 0
    back.icon = 'back'
    back.on_click = function() mini.close_settings = true end
    back:place(margin, margin)
    keep(back)
  end
  local title_w = W - 2 * margin - mini.button_w - mini.gap
  if title_w < 1 then title_w = 1 end
  local title = ui.label(title_w, mini.button_h)
  if title ~= nil then
    title.text = text
    title.scale = 4
    title.align, title.valign = 'left', 'middle'
    title.color, title.background = 0, 15
    title:place(margin + mini.button_w + mini.gap, margin)
    keep(title)
  end
  return margin + mini.button_h + mini.gap
end

local function trade_text(t)
  if t.message ~= nil then return t.message end
  local quote = kItems.trade_quote(t.kind, t.you, t.npc)
  if not quote.ok then return quote.reason or 'No trade.' end
  if quote.player_pay > 0 then return 'You pay ' .. quote.player_pay .. ' coins.' end
  if quote.npc_pay > 0 then
    return (t.title or 'The shopkeeper') .. ' pays ' .. quote.npc_pay .. ' coins.'
  end
  return 'Even exchange.'
end

function M.refresh_trade()
  local t = M.trade
  if t == nil then return end
  local cells = M.trade_cells
  if cells ~= nil then
    local bag = kItems.bag()
    local stock = kItems.shop(t.kind) or {}
    for i = 1, kItems.slots() do
      local you_cell = cells.you[i]
      if you_cell ~= nil then
        you_cell.focusable = bag[i] ~= nil
        you_cell:invalidate()
      end
      local npc_cell = cells.npc[i]
      if npc_cell ~= nil then
        npc_cell.focusable = stock[i] ~= nil
        npc_cell:invalidate()
      end
    end
  end
  if M.trade_coins ~= nil then
    if M.trade_coins.you ~= nil then M.trade_coins.you:invalidate() end
    if M.trade_coins.npc ~= nil then M.trade_coins.npc:invalidate() end
  end
  if M.trade_status ~= nil then
    M.trade_status.text = trade_text(t)
    M.trade_status:invalidate()
  end
end

function M.open_trade(kind, title, mode)
  close_item_menu()
  if kItems.shop(kind) == nil then return false end
  local mini = M.mini
  if mini == nil then return false end
  M.trade = { kind = kind, title = title, mode = mode, you = {}, npc = {}, message = nil }
  M.trade_pick, M.trade_confirm = nil, false
  mini.swallow = true
  mini.open_settings = true
  return true
end

local function show_trade(keep, mini, W, H, margin, top, full, line)
  local t = M.trade
  local col_gap = 16
  local col_w = (full - col_gap) // 2
  local cell = (col_w - mini.gap) // 2
  if cell > kGridCellMax then cell = kGridCellMax end
  if cell < kGridCellMin then cell = kGridCellMin end
  local grid_w = 2 * cell + mini.gap
  local grid_h = 2 * cell + mini.gap
  local you_x = margin
  local npc_x = margin + col_w + col_gap
  local label_y = top
  local coins_y = top + line + mini.gap
  local grid_y = coins_y + mini.button_h + mini.gap
  local you_grid_x = you_x + (col_w - grid_w) // 2
  local npc_grid_x = npc_x + (col_w - grid_w) // 2
  local status_y = grid_y + grid_h + 2 * mini.gap
  local trade_y = H - margin - mini.button_h
  M.trade_rect = { col_w = col_w, col_gap = col_gap, cell = cell, gap = mini.gap,
                   you_x = you_x, npc_x = npc_x, coins_y = coins_y, grid_y = grid_y,
                   you_grid_x = you_grid_x, npc_grid_x = npc_grid_x, status_y = status_y,
                   trade_y = trade_y }
  M.trade_cells = { you = {}, npc = {} }
  M.trade_coins = { you = nil, npc = nil }
  M.trade_status = nil
  local function side_label(x, text)
    local label = ui.label(col_w, line)
    if label == nil then return end
    label.text = text
    label.scale = 4
    label.align, label.valign = 'left', 'middle'
    label.color, label.background = 0, 15
    label:place(x, label_y)
    keep(label)
  end
  side_label(you_x, 'You')
  side_label(npc_x, t.title or 'Shopkeeper')
  local you_coins = ui.canvas(col_w, mini.button_h)
  if you_coins ~= nil then
    you_coins:place(you_x, coins_y)
    you_coins.on_draw = function(canvas)
      local quote = kItems.trade_quote(t.kind, t.you, t.npc)
      draw_coin_cell(canvas, col_w, mini.button_h, kItems.coins(), quote.player_pay > 0)
    end
    keep(you_coins)
    M.trade_coins.you = you_coins
  end
  local npc_coins = ui.canvas(col_w, mini.button_h)
  if npc_coins ~= nil then
    npc_coins:place(npc_x, coins_y)
    npc_coins.on_draw = function(canvas)
      local quote = kItems.trade_quote(t.kind, t.you, t.npc)
      draw_coin_cell(canvas, col_w, mini.button_h, kItems.shop_coins(t.kind), quote.npc_pay > 0)
    end
    keep(npc_coins)
    M.trade_coins.npc = npc_coins
  end
  local stock = kItems.shop(t.kind) or {}
  local function make_cell(side, index, x, y)
    local canvas = ui.canvas(cell, cell)
    if canvas == nil then return end
    local function item_id()
      if side == 'you' then return kItems.bag()[index] end
      return stock[index]
    end
    canvas:place(x, y)
    canvas.focusable = item_id() ~= nil
    canvas.on_draw = function(cv)
      local id = item_id()
      local sprite = id ~= nil and kItems.sprite(id) or nil
      draw_trade_cell(cv, cell, sprite, t[side][index] == true)
    end
    canvas.on_click = function()
      if item_id() == nil then return end
      M.trade_pick = { side = side, index = index }
    end
    keep(canvas)
    M.trade_cells[side][index] = canvas
  end
  for i = 1, kItems.slots() do
    local col = (i - 1) % kGridCols
    local row = (i - 1) // kGridCols
    local dx = col * (cell + mini.gap)
    local dy = row * (cell + mini.gap)
    make_cell('you', i, you_grid_x + dx, grid_y + dy)
    make_cell('npc', i, npc_grid_x + dx, grid_y + dy)
  end
  local status = ui.label(full, 2 * line)
  if status ~= nil then
    status.scale = 4
    status.lines = 2
    status.align, status.valign = 'left', 'top'
    status.color, status.background = 0, 15
    status:place(margin, status_y)
    keep(status)
    M.trade_status = status
  end
  local trade = ui.button(full, mini.button_h)
  if trade ~= nil then
    trade.background = 15
    trade.border = 0
    trade.color = 0
    trade.scale = 4
    trade.primary = true
    trade.title = 'Trade'
    trade.on_click = function() M.trade_confirm = true end
    trade:place(margin, trade_y)
    keep(trade)
  end
  M.refresh_trade()
end

function M.show(keep, mini, W, H, margin)
  ui.clear(15)
  M.selectors = {}
  M.want_selector = nil
  local t = M.trade
  local top = header(keep, mini, W, margin, t ~= nil and 'Drawer' or 'Settings')
  local full = W - 2 * margin
  local line = line_height()
  if t ~= nil then
    M.trade_pick, M.trade_confirm = nil, false
    M.trade_cells, M.trade_coins, M.trade_status = nil, nil, nil
    show_trade(keep, mini, W, H, margin, top, full, line)
    return
  end
  local new_game = ui.button(full, mini.button_h)
  if new_game ~= nil then
    new_game.background = 15
    new_game.border = 0
    new_game.color = 0
    new_game.scale = 4
    new_game.icon = 'reboot'
    new_game.icon_side = 'left'
    new_game.title = 'New game'
    new_game.on_click = function()
      mini.swallow = true
      mini.ask_new = true
    end
    new_game:place(margin, top)
    keep(new_game)
  end
  local label_y = top + mini.button_h + mini.gap
  local label = ui.label(full, line)
  if label ~= nil then
    label.text = 'Entity silhouette'
    label.scale = 4
    label.align, label.valign = 'left', 'middle'
    label.color, label.background = 0, 15
    label:place(margin, label_y)
    keep(label)
  end
  local slider = ui.slider(full, mini.button_h)
  if slider ~= nil then
    slider.min, slider.max, slider.step = kThicknessMin, kThicknessMax, 1
    slider.scale = 4
    slider.value = M.thickness
    slider.on_change = function(_, value)
      M.thickness = clamp(value)
      save_settings()
    end
    slider:place(margin, label_y + line + mini.gap)
    keep(slider)
  end
  local diff_y = label_y + line + mini.gap + mini.button_h + mini.gap
  -- **The three lists of the page**: the difficulty and the two lengths of the clock, one under the other, each one a
  -- door to the picker the tick puts up (`on_open`).
  local function add_selector(key, label, words, index, y)
    local sel = ui.selector(full, mini.button_h)
    if sel == nil then return y end
    sel.label = label
    sel.items = words
    sel.index = index
    sel.on_open = function() M.want_selector = key end
    sel:place(margin, y)
    keep(sel)
    M.selectors[key] = { widget = sel, y = y }
    return y + mini.button_h + mini.gap
  end
  local y = add_selector('difficulty', 'Difficulty', kDifficulty.labels,
    kDifficulty.index_of(kDifficulty.current()), diff_y)
  for i = 1, #kClocks do
    local row = kClocks[i]
    y = add_selector(row.key, row.label, row.words, clock_index(row.key), y)
  end
  -- **The switch of the day** (26/12/2026): the system's `ui.checkbox` with its word inside, 84 px (9 mm, docs/93),
  -- the same row as the settings of the system. The hour still turns; the night stops turning the paper.
  local box = ui.checkbox(full, mini.button_h)
  if box ~= nil then
    box.background = 15
    box.border = 0
    box.checked = minimap.always_daylight == true
    box.on_change = function(self, on)
      minimap.set_always_daylight(on)
      save_settings()
      ui.present()
    end
    box:place(margin, y)
    local words = ui.label(full, line)
    if words ~= nil then
      words.text = 'Always daylight'
      words.scale = 4
      words.align, words.valign = 'left', 'middle'
      words.color, words.background = 0, 15
      box:add(words)
      local left = box:box() + 16
      words:resize(math.max(0, full - left - 8), line)
      words:place(left, (mini.button_h - line) // 2)
    end
    keep(box)
  end
end

function M.tick(mini)
  if mini == nil then return end
  -- **The visions of the dungeon** (30/12/2026, the owner: *«Si el jugador es queda quiet 60 segons, pot tenir visions
  -- de coses que passen al mapa. Al canviar d'hora canónica, pots veure en una visió algun dels canvis de rutina dels
  -- NPC»*): the page is looked at every turn, which is where a vision comes in and where it closes itself.
  local kVisions = require('visions')
  if kVisions.active() then
    kVisions.tick(mini, nil)
  elseif mini.dialog == nil and mini.item_ctx ~= nil then
    local ctx_now = mini.item_ctx()
    local script_ok, kScript = pcall(require, 'script')
    local social_open = script_ok and kScript ~= nil and kScript.social ~= nil and kScript.social.is_open()
    if ctx_now ~= nil and not social_open then kVisions.tick(mini, ctx_now) end
  end
  if M.item_action ~= nil then
    local req = M.item_action
    M.item_action = nil
    local ctx = mini.item_ctx ~= nil and mini.item_ctx() or nil
    local ok, said, effect
    if req.action == 'use' then
      ok, said, effect = kItems.use(req.slot, ctx)
    elseif req.action == 'drop' then
      ok, said = kItems.drop(req.slot, ctx)
    elseif req.action == 'read' then
      local book
      ok, said, effect, book = kItems.read(req.slot, ctx)
      -- **A book opens as a book of pages** in the view of the diary: the book is not spent and its pages come from
      -- the id of the manuscript and the run's own clock (`books.pages`).
      if ok and effect == 'book' then
        kDiary.open_book(kBooks.pages(book, (mini.day_at ~= nil) and mini.day_at or 0))
        mini.settings_view = false
        mini.open_diary = true
        effect = nil
      end
    end
    if ok and effect == 'map' then
      mini.settings_view = false
      mini.open_map = true
    end
    if ok and effect == 'vision' then
      require('visions').play(mini, ctx)
    end
    if said ~= nil and mini.item_changed ~= nil then mini.item_changed(said) end
  end
  if not mini.settings_view then return end
  if M.trade ~= nil then
    local t = M.trade
    if M.trade_pick ~= nil then
      local pick = M.trade_pick
      M.trade_pick = nil
      local present = false
      if pick.side == 'you' then
        present = kItems.bag()[pick.index] ~= nil
      else
        local stock = kItems.shop(t.kind) or {}
        present = stock[pick.index] ~= nil
      end
      if present and t[pick.side] ~= nil then
        local set = t[pick.side]
        if set[pick.index] then set[pick.index] = nil else set[pick.index] = true end
        t.message = nil
        M.refresh_trade()
        ui.present()
      end
    end
    if M.trade_confirm then
      M.trade_confirm = false
      local ok, said = kItems.trade(t.kind, t.you, t.npc)
      if ok then t.you, t.npc = {}, {} end
      t.message = said
      M.refresh_trade()
      ui.present()
    end
    return
  end
  local want = M.want_selector
  if want ~= nil and M.selectors[want] ~= nil and M.card == nil then
    M.want_selector = nil
    local row, words, index, title = M.selectors[want], nil, 1, 'Difficulty'
    if want == 'difficulty' then
      words, index = kDifficulty.labels, kDifficulty.index_of(kDifficulty.current())
    else
      local clock = clock_row(want)
      words, index, title = clock.words, clock_index(want), clock.label
    end
    local caps = ui.caps()
    local W = (caps ~= nil and caps.width) or 540
    local H = (caps ~= nil and caps.height) or 892
    local h = math.min(H - 32, 500)
    local card = ui.picker(W - 64, h)
    if card ~= nil then
      card.title = title
      card.items = words
      card.index = index
      card.on_pick = function(_, picked)
        M.pick_selector, M.pick_index = want, picked
      end
      card.on_cancel = function() M.cancel_pick = true end
      local y = row.y
      if y + h > H - 16 then y = H - 16 - h end
      card:place(32, math.max(16, y))
      M.card = card
      row.widget.choosing = true
      ui.focus(card)
      ui.present()
    end
  end
  if M.pick_selector ~= nil and M.card ~= nil then
    local key, index = M.pick_selector, M.pick_index
    M.pick_selector = nil
    close_card()
    if key == 'difficulty' then
      kDifficulty.set_current(kDifficulty.value_at(index))
      M.selectors[key].widget.index = kDifficulty.index_of(kDifficulty.current())
    else
      clock_set(key, clock_row(key).values[index], mini)
      M.selectors[key].widget.index = clock_index(key)
    end
    save_settings()
    ui.present()
  elseif M.cancel_pick then
    close_card()
    ui.present()
  end
end

function M.open(mini, W, H, margin, keep, save, fast, wait, release, quiet, probe, state)
  M.mini = mini
  close_card()
  release()
  M.grid = nil
  M.grid_rect = nil
  M.grid_cells = nil
  local caps = ui.caps()
  if caps ~= nil then W, H = caps.width, caps.height end
  mini.settings_view = true
  save()
  M.show(keep, mini, W, H, margin)
  if quiet then
    ui.forget_damage()
    if probe then console.print('[dungeon_o_clock] quiet return: the page is composed and not presented') end
  else
    ui.present(fast)
    wait()
  end
  return W, H
end

function M.close(mini, save, build, sync, show)
  M.mini = mini
  close_card()
  M.grid_cells = nil
  M.selectors = {}
  M.trade = nil
  M.trade_pick = nil
  M.trade_confirm = false
  M.trade_rect = nil
  M.trade_cells = nil
  M.trade_coins = nil
  M.trade_status = nil
  mini.settings_view = false
  save()
  build()
  sync()
  show()
end

function M.confirm_new(mini, W, H, margin, fast, wait)
  if mini.dialog ~= nil then return end
  local h = math.min(320, H - 2 * margin)
  local card = ui.dialog(W - 2 * margin, h)
  if card == nil then
    console.print('[dungeon_o_clock] the new game card was not made')
    return
  end
  card.title = 'Are you sure?'
  card.text = 'The current dungeon and its saved rooms will be lost.'
  card.accept = 'New game'
  card.cancel = 'Keep'
  card.emphasis = 1
  card.choice = 1
  card:place(margin, math.max(margin, (H - h) // 2))
  card.on_accept = function(self)
    self:release()
    mini.dialog = nil
    mini.start_new = true
    mini.dialog_closed = true
    mini.swallow = true
  end
  card.on_cancel = function(self)
    self:release()
    mini.dialog = nil
    mini.dialog_closed = true
    mini.swallow = true
  end
  ui.root():add(card)
  mini.dialog = card
  ui.present(fast)
  wait()
end

-- **The end of the run** (26/12/2026): the knight has fallen and the run is over. The card says so and has one door
-- across the whole card —a new run, with a new dungeon—; the card is the dialog of the page, so the game is paused
-- while it is up, and a run that comes back with no heart left shows it again. It answers whether it took the
-- dialog, so the app knows the words were shown.
function M.death_card(mini, W, H, margin, fast, wait, words)
  if mini.dialog ~= nil then return false end
  local h = math.min(320, H - 2 * margin)
  local card = ui.dialog(W - 2 * margin, h)
  if card == nil then
    console.print('[dungeon_o_clock] the death card was not made')
    return false
  end
  card.title = 'You fell'
  card.text = words or 'The knight has fallen and the run is over.'
  card.accept = 'New game'
  -- **An empty `cancel` is one door across the card** (docs/30, docs/90): what happened has nothing to cancel.
  card.cancel = ''
  card.emphasis = 2
  card.choice = 2
  card:place(margin, math.max(margin, (H - h) // 2))
  card.on_accept = function(self)
    self:release()
    mini.dialog = nil
    mini.start_new = true
    mini.dialog_closed = true
    mini.swallow = true
  end
  card.on_cancel = card.on_accept
  ui.root():add(card)
  mini.dialog = card
  ui.present(fast)
  wait()
  return true
end

return M
