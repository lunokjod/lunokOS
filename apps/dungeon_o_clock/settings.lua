-- The settings page and the gear key that opens it over the paused game.

local M = {}
local kDifficulty = require('difficulty')
local kItems = require('items')

local kPrefs = '/cfg/dungeon_o_clock.txt'
local kThicknessMin, kThicknessMax = 0, 5

M.thickness = 0
M.drawer = false

local function line_height()
  local h = ui.line_height(4) or 0
  return (h > 0) and h or 44
end

local function clamp(value)
  value = math.floor(tonumber(value) or 0)
  if value < kThicknessMin then value = kThicknessMin end
  if value > kThicknessMax then value = kThicknessMax end
  return value
end

local function save_settings()
  local body = 'silhouette=' .. tostring(M.thickness) .. '\ndifficulty=' .. kDifficulty.current() .. '\n'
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
end

load_settings()

function M.main_button(keep, mini, w, margin, y, ready)
  local key = ui.button(mini.button_w, mini.button_h)
  if key == nil then return end
  key.background = 15
  key.border = 0
  key.color = 0
  key.icon = 'settings'
  key.on_click = function()
    if ready == nil or ready() then
      M.drawer = false
      mini.swallow = true
      mini.open_settings = true
    end
  end
  key:place(w - margin - mini.button_w, y)
  keep(key)
  local bag = ui.button(mini.button_w, mini.button_h)
  if bag == nil then return end
  bag.background = 15
  bag.border = 0
  bag.color = 0
  bag.scale = 4
  bag.title = 'Bag'
  bag.on_click = function()
    if ready == nil or ready() then
      M.drawer = true
      mini.swallow = true
      mini.open_settings = true
    end
  end
  local caps = ui.caps()
  local H = (caps ~= nil and caps.height) or 892
  local line = line_height()
  local bag_y = H - margin - (mini.hint_lines or 3) * line - mini.gap - mini.button_h
  bag:place(margin, bag_y)
  keep(bag)
end

local function close_card()
  if M.card ~= nil then
    M.card:release()
    M.card = nil
  end
  if M.selector ~= nil then M.selector.choosing = false end
  M.cancel_difficulty = false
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

local function show_drawer(keep, mini, W, margin, top, full, line)
  local coins = ui.label(full, line)
  if coins ~= nil then
    coins.text = 'Coins ' .. tostring(kItems.coins())
    coins.scale = 4
    coins.align, coins.valign = 'left', 'middle'
    coins.color, coins.background = 0, 15
    coins:place(margin, top)
    keep(coins)
  end
  local bag = kItems.bag()
  local slot_y = top + line + mini.gap
  for i = 1, kItems.slots() do
    local id = bag[i]
    local slot = ui.button(full, mini.button_h)
    if slot ~= nil then
      slot.background = 15
      slot.border = 0
      slot.color = 0
      slot.scale = 4
      slot.title = id ~= nil and string.format('%d %s  %dc', i, kItems.label(id), kItems.sell_value(id)) or
        string.format('Empty slot %d', i)
      slot:place(margin, slot_y + (i - 1) * (mini.button_h + mini.gap))
      keep(slot)
    end
  end
  local hint = ui.label(full, 2 * line)
  if hint ~= nil then
    hint.text = 'Buy and sell at shopkeepers.'
    hint.scale = 4
    hint.lines = 2
    hint.align, hint.valign = 'left', 'top'
    hint.color, hint.background = 0, 15
    hint:place(margin, slot_y + kItems.slots() * (mini.button_h + mini.gap) + mini.gap)
    keep(hint)
  end
end

function M.show(keep, mini, W, H, margin)
  ui.clear(15)
  M.selector = nil
  M.want_difficulty = false
  local top = header(keep, mini, W, margin, M.drawer and 'Drawer' or 'Settings')
  local full = W - 2 * margin
  local line = line_height()
  if M.drawer then
    show_drawer(keep, mini, W, margin, top, full, line)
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
  local selector = ui.selector(full, mini.button_h)
  if selector ~= nil then
    selector.label = 'Difficulty'
    selector.items = kDifficulty.labels
    selector.index = kDifficulty.index_of(kDifficulty.current())
    selector.on_open = function() M.want_difficulty = true end
    selector:place(margin, diff_y)
    keep(selector)
    M.selector, M.selector_y = selector, diff_y
  end
end

function M.tick(mini)
  if mini == nil or not mini.settings_view or M.drawer then return end
  if M.want_difficulty and M.selector ~= nil and M.card == nil then
    M.want_difficulty = false
    local caps = ui.caps()
    local W = (caps ~= nil and caps.width) or 540
    local H = (caps ~= nil and caps.height) or 892
    local h = math.min(H - 32, 500)
    local card = ui.picker(W - 64, h)
    if card ~= nil then
      card.title = 'Difficulty'
      card.items = kDifficulty.labels
      card.index = kDifficulty.index_of(kDifficulty.current())
      card.on_pick = function(_, index) M.pick_difficulty = index end
      card.on_cancel = function() M.cancel_difficulty = true end
      local y = M.selector_y or 16
      if y + h > H - 16 then y = H - 16 - h end
      card:place(32, math.max(16, y))
      M.card = card
      M.selector.choosing = true
      ui.focus(card)
      ui.present()
    end
  end
  if M.pick_difficulty ~= nil and M.card ~= nil then
    local index = M.pick_difficulty
    M.pick_difficulty = nil
    close_card()
    kDifficulty.set_current(kDifficulty.value_at(index))
    if M.selector ~= nil then M.selector.index = kDifficulty.index_of(kDifficulty.current()) end
    save_settings()
    ui.present()
  elseif M.cancel_difficulty then
    close_card()
    ui.present()
  end
end

function M.open(mini, W, H, margin, keep, save, fast, wait, release, quiet, probe, state)
  close_card()
  release()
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
  close_card()
  M.selector = nil
  M.drawer = false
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

return M
