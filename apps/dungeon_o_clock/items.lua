-- Coins, the four-slot drawer, floor pickups and the shops of the town NPCs.

local M = {}

local kSlots = 4
local fmt = string.format

local kCatalog = {
  potion = { label = 'Potion', sprite = 'potion', buy = 12, sell = 5 },
  scroll = { label = 'Scroll', sprite = 'scroll_rolled', buy = 10, sell = 4 },
  key = { label = 'Iron key', sprite = 'keys_ring', buy = 8, sell = 3 },
  goblet = { label = 'Goblet', sprite = 'goblet_ornate', buy = 14, sell = 6 },
  hourglass = { label = 'Hourglass', sprite = 'hourglass_wood', buy = 18, sell = 8 },
  bread = { label = 'Bread', sprite = 'plate_bread_nw_se', buy = 4, sell = 1 },
  ale = { label = 'Ale', sprite = 'tankard_wood', buy = 3, sell = 1 },
  cheese = { label = 'Cheese', sprite = 'castle_table_cheese_nw_se', buy = 5, sell = 2 },
  jewel = { label = 'Jewel', sprite = 'castle_table_jewel_box_nw_se', buy = 25, sell = 12 },
}

local kOrder = { 'potion', 'scroll', 'key', 'goblet', 'hourglass', 'bread', 'ale', 'cheese', 'jewel' }
local kShops = {
  merchant = { 'potion', 'scroll', 'hourglass', 'jewel' },
  blacksmith = { 'key', 'goblet' },
  tavern_keeper = { 'bread', 'ale', 'cheese', 'goblet' },
}
local kShopCoins = { merchant = 60, blacksmith = 40, tavern_keeper = 35 }
local kShopOrder = { 'merchant', 'blacksmith', 'tavern_keeper' }

local state = { coins = 0, bag = {}, collected = {}, active = {}, shops = {} }
local on_change = nil

local function default_shops()
  local shops = {}
  for i = 1, #kShopOrder do
    local kind = kShopOrder[i]
    shops[kind] = { coins = kShopCoins[kind] }
  end
  return shops
end

state.shops = default_shops()

function M.on_change(fn)
  on_change = fn
end

local function notify()
  if on_change ~= nil then on_change() end
end

local function hash(seed, r, c)
  local h = ((seed or 0) % 2147483647) * 17 + r * 131 + c * 7919
  return (h * 1103515245 + 12345) % 2147483647
end

local function invalidate(ctx)
  local combat = ctx.combat
  if combat ~= nil then combat.build_serial = (combat.build_serial or 0) + 1 end
end

local function cell_free(E, idx)
  local combat = E.combat
  return E.floor_at[idx] ~= nil and not E.blocked[idx] and not E.protected_cells[idx] and
    (E.portal_at == nil or E.portal_at[idx] == nil) and E.cell_obj[idx] == nil and
    (combat == nil or ((combat.at == nil or combat.at[idx] == nil) and
      (combat.pickup_at == nil or combat.pickup_at[idx] == nil)))
end

function M.populate(E)
  if E == nil or E.cell_obj == nil or E.floor_at == nil then return end
  if E.combat ~= nil then E.combat.item_at = {} end
  local item_at = E.combat ~= nil and E.combat.item_at or nil
  local seed = E.seed or 0
  local here = {}
  local cells = {}
  local oy, ox, rw, rh = E.oy or 0, E.ox or 0, E.rw or 0, E.rh or 0
  for r = oy + 1, oy + rh do
    for c = ox + 1, ox + rw do
      local idx = E.index_of(r, c)
      if cell_free(E, idx) then
        cells[#cells + 1] = { r = r, c = c, idx = idx, h = hash(seed, r, c) }
      end
    end
  end
  table.sort(cells, function(a, b)
    if a.h ~= b.h then return a.h < b.h end
    if a.r ~= b.r then return a.r < b.r end
    return a.c < b.c
  end)
  local want = (E.theme == 'corridor' or E.theme == 'trail') and 1 or 2
  for i = 1, math.min(want, #cells) do
    local cell = cells[i]
    local key = tostring(seed) .. ':' .. tostring(cell.r) .. ',' .. tostring(cell.c)
    if not state.collected[key] then
      local record
      if i == 1 then
        record = { kind = 'coins', amount = 2 + (hash(seed + 7, cell.r, cell.c) % 5), key = key }
        E.cell_obj[cell.idx] = 'coins'
      else
        local id = kOrder[(hash(seed + 13, cell.r, cell.c) % #kOrder) + 1]
        record = { kind = 'item', id = id, key = key }
        E.cell_obj[cell.idx] = kCatalog[id].sprite
      end
      if item_at ~= nil then item_at[cell.idx] = true end
      here[cell.idx] = record
    end
  end
  state.active[seed] = here
end

function M.collect(ctx)
  if ctx == nil or ctx.seed == nil or ctx.cell_obj == nil then return false end
  local here = state.active[ctx.seed]
  if here == nil then return false end
  local idx = ctx.index_of(ctx.player_r, ctx.player_c)
  local record = here[idx]
  if record == nil then return false end
  if record.kind == 'coins' then
    state.coins = state.coins + record.amount
  else
    if #state.bag >= kSlots then return false end
    state.bag[#state.bag + 1] = record.id
  end
  here[idx] = nil
  state.collected[record.key] = true
  ctx.cell_obj[idx] = nil
  if ctx.combat ~= nil and ctx.combat.item_at ~= nil then ctx.combat.item_at[idx] = nil end
  invalidate(ctx)
  notify()
  return true
end

function M.coins()
  return state.coins
end

function M.bag()
  return state.bag
end

function M.slots()
  return kSlots
end

function M.label(id)
  local item = kCatalog[id]
  return item ~= nil and item.label or tostring(id)
end

function M.sell_value(id)
  local item = kCatalog[id]
  return item ~= nil and item.sell or 0
end

function M.buy_value(id)
  local item = kCatalog[id]
  return item ~= nil and item.buy or 0
end

function M.sprite(id)
  local item = kCatalog[id]
  return item ~= nil and item.sprite or nil
end

function M.shop(kind)
  return kShops[kind]
end

function M.shop_coins(kind)
  local shop = state.shops[kind]
  return shop ~= nil and shop.coins or 0
end

function M.trade_quote(kind, you, npc)
  local stock = kShops[kind]
  local quote = { ok = false, give = 0, take = 0, player_pay = 0, npc_pay = 0,
                  player_count = 0, npc_count = 0, reason = nil }
  if stock == nil then
    quote.reason = 'No shop here.'
    return quote
  end
  you = you or {}
  npc = npc or {}
  local bag = state.bag
  for slot = 1, kSlots do
    if you[slot] and bag[slot] ~= nil then
      quote.give = quote.give + M.sell_value(bag[slot])
      quote.player_count = quote.player_count + 1
    end
  end
  for i = 1, #stock do
    if npc[i] then
      quote.take = quote.take + M.buy_value(stock[i])
      quote.npc_count = quote.npc_count + 1
    end
  end
  local diff = quote.give - quote.take
  if diff < 0 then quote.player_pay = -diff else quote.npc_pay = diff end
  if quote.player_count == 0 and quote.npc_count == 0 then
    quote.reason = 'Choose items from either side.'
  elseif quote.player_pay > state.coins then
    quote.reason = 'Not enough coins.'
  elseif quote.npc_count > kSlots - (#bag - quote.player_count) then
    quote.reason = 'The drawer is full.'
  elseif quote.npc_pay > M.shop_coins(kind) then
    quote.reason = 'The shopkeeper cannot pay.'
  else
    quote.ok = true
  end
  return quote
end

function M.trade(kind, you, npc)
  you = you or {}
  npc = npc or {}
  local quote = M.trade_quote(kind, you, npc)
  if not quote.ok then return false, quote.reason end
  local stock = kShops[kind]
  local take_ids = {}
  for i = 1, #stock do
    if npc[i] then take_ids[#take_ids + 1] = stock[i] end
  end
  local bag = state.bag
  for slot = kSlots, 1, -1 do
    if you[slot] and bag[slot] ~= nil then table.remove(bag, slot) end
  end
  for i = 1, #take_ids do bag[#bag + 1] = take_ids[i] end
  state.coins = state.coins - quote.player_pay + quote.npc_pay
  local shop = state.shops[kind]
  if shop ~= nil then shop.coins = shop.coins + quote.player_pay - quote.npc_pay end
  notify()
  return true, 'Trade done.'
end

function M.menu(kind, mode, root, message)
  local stock = kShops[kind]
  local options = {}
  local text
  if stock == nil then
    text = 'No shop here.'
  elseif mode == 'buy' then
    for i = 1, #stock do
      local id = stock[i]
      local item = kCatalog[id]
      options[#options + 1] = { label = fmt('%s %dc', item.label, item.buy), buy = id }
    end
    text = message or 'Choose something to buy.'
  else
    if #state.bag == 0 then
      text = message or 'Nothing to sell.'
    else
      for i = 1, #state.bag do
        local id = state.bag[i]
        options[#options + 1] = { label = fmt('%s %dc', M.label(id), M.sell_value(id)), sell = i }
      end
      text = message or 'Choose something to sell.'
    end
  end
  options[#options + 1] = { label = 'Back', next = root }
  if message ~= nil and stock ~= nil then text = message .. ' ' .. tostring(state.coins) .. 'c.' end
  return { text = text, options = options }
end

function M.buy(kind, id)
  local stock = kShops[kind]
  local item = kCatalog[id]
  if stock == nil or item == nil then return false, 'Not for sale.' end
  local found = false
  for i = 1, #stock do
    if stock[i] == id then found = true end
  end
  if not found then return false, 'Not for sale.' end
  if state.coins < item.buy then return false, 'Not enough coins.' end
  if #state.bag >= kSlots then return false, 'The drawer is full.' end
  state.coins = state.coins - item.buy
  state.bag[#state.bag + 1] = id
  notify()
  return true, 'Bought ' .. item.label .. '.'
end

function M.sell(slot)
  local id = state.bag[slot]
  if id == nil then return false, 'Nothing there.' end
  local item = kCatalog[id]
  local value = item ~= nil and item.sell or 0
  table.remove(state.bag, slot)
  state.coins = state.coins + value
  notify()
  return true, 'Sold ' .. M.label(id) .. ' for ' .. tostring(value) .. ' coins.'
end

function M.save_line()
  local keys = {}
  for key in pairs(state.collected) do keys[#keys + 1] = key end
  table.sort(keys)
  local shops = {}
  for i = 1, #kShopOrder do
    local kind = kShopOrder[i]
    shops[i] = kind .. ':' .. tostring(M.shop_coins(kind))
  end
  return 'coins=' .. tostring(state.coins) .. '\nbag=' .. table.concat(state.bag, ',') ..
    '\ncollected=' .. table.concat(keys, ';') .. '\nshops=' .. table.concat(shops, ';')
end

function M.load_save(v)
  if v == nil then return end
  state.coins = math.max(0, math.floor(tonumber(v.coins) or 0))
  state.bag = {}
  for id in tostring(v.bag or ''):gmatch('[%a]+') do
    if kCatalog[id] ~= nil and #state.bag < kSlots then state.bag[#state.bag + 1] = id end
  end
  state.collected = {}
  for key in tostring(v.collected or ''):gmatch('[^;]+') do state.collected[key] = true end
  state.active = {}
  state.shops = default_shops()
  for kind, value in tostring(v.shops or ''):gmatch('([%a_]+):(%d+)') do
    if state.shops[kind] ~= nil then
      state.shops[kind].coins = math.max(0, math.floor(tonumber(value) or 0))
    end
  end
  notify()
end

function M.new_run()
  state.coins = 0
  state.bag = {}
  state.collected = {}
  state.active = {}
  state.shops = default_shops()
  notify()
end

return M
