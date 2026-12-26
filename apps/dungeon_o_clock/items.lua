-- Coins, the four-slot drawer, floor pickups and the shops of the town NPCs.

local M = {}

local kSlots = 4
local fmt = string.format

local kCatalog = {
  potion = { label = 'Potion', sprite = 'item_potion_round', type = 'consumable', heal = 2, buy = 12, sell = 5 },
  scroll = { label = 'Scroll', sprite = 'item_scroll_rolled', type = 'tool', use = 'map', buy = 10, sell = 4 },
  key = { label = 'Iron key', sprite = 'item_key_iron', type = 'tool', use = 'coins', amount = 12, buy = 8, sell = 3 },
  goblet = { label = 'Goblet', sprite = 'item_goblet', type = 'valuable', buy = 14, sell = 6 },
  hourglass = { label = 'Hourglass', sprite = 'item_hourglass', type = 'tool', use = 'freeze', ms = 15000, buy = 18, sell = 8 },
  bread = { label = 'Bread', sprite = 'plate_bread_nw_se', type = 'consumable', heal = 1, buy = 4, sell = 1 },
  ale = { label = 'Ale', sprite = 'tankard_wood', type = 'consumable', heal = 1, buy = 3, sell = 1 },
  cheese = { label = 'Cheese', sprite = 'castle_table_cheese_nw_se', type = 'consumable', heal = 1, buy = 5, sell = 2 },
  jewel = { label = 'Jewel', sprite = 'item_jewel_box', type = 'valuable', buy = 25, sell = 12 },
  tonic = { label = 'Tonic', sprite = 'item_potion_tall', type = 'consumable', heal = 3, buy = 18, sell = 8 },
  elixir = { label = 'Elixir', sprite = 'item_elixir', type = 'consumable', heal = 4, buy = 28, sell = 12 },
  salve = { label = 'Salve', sprite = 'item_salve_jar', type = 'consumable', heal = 1, buy = 6, sell = 2 },
  gem = { label = 'Gem', sprite = 'item_gem', type = 'valuable', buy = 30, sell = 14 },
  crown = { label = 'Crown', sprite = 'item_crown', type = 'valuable', buy = 60, sell = 30 },
  silver_ingot = { label = 'Silver ingot', sprite = 'item_silver_ingot', type = 'valuable', buy = 40, sell = 18 },
  water_flask = { label = 'Water flask', sprite = 'item_flask_water', type = 'valuable', buy = 8, sell = 3 },
  seed_pouch = { label = 'Seed pouch', sprite = 'item_seed_pouch', type = 'valuable', buy = 7, sell = 3 },
  herb_bundle = { label = 'Herb bundle', sprite = 'item_herb_bundle', type = 'valuable', buy = 9, sell = 4 },
  lamp_oil = { label = 'Lamp oil', sprite = 'item_lamp_oil', type = 'valuable', buy = 10, sell = 4 },
  salt_pouch = { label = 'Salt pouch', sprite = 'item_salt_pouch', type = 'valuable', buy = 6, sell = 2 },
  rope_coil = { label = 'Rope coil', sprite = 'item_rope_coil', type = 'valuable', buy = 8, sell = 3 },
  bell_hand = { label = 'Hand bell', sprite = 'item_bell_hand', type = 'valuable', buy = 11, sell = 5 },
  wheat_sheaf = { label = 'Wheat sheaf', sprite = 'item_wheat_sheaf', type = 'valuable', buy = 8, sell = 3 },
  candle_blessed = { label = 'Blessed candle', sprite = 'item_candle_blessed', type = 'valuable', buy = 9, sell = 4 },
  prayer_beads = { label = 'Prayer beads', sprite = 'item_prayer_beads', type = 'valuable', buy = 12, sell = 5 },
  holy_water = { label = 'Holy water', sprite = 'item_holy_water', type = 'valuable', buy = 14, sell = 6 },
  incense_bundle = { label = 'Incense bundle', sprite = 'item_incense_bundle', type = 'valuable', buy = 10, sell = 4 },
  book_chronicle = { label = 'Abbey chronicle', sprite = 'item_book_chronicle', type = 'valuable', buy = 35, sell = 15 },
  signet_ring = { label = 'Signet ring', sprite = 'item_signet_ring', type = 'valuable', buy = 24, sell = 10 },
  spell_scroll_light = { label = 'Scroll of Light', sprite = 'item_scroll_spell_light', type = 'valuable', buy = 22, sell = 9 },
  spell_scroll_heal = { label = 'Scroll of Healing', sprite = 'item_scroll_spell_heal', type = 'consumable', heal = 3, buy = 24, sell = 10 },
  spell_scroll_time = { label = 'Scroll of Time', sprite = 'item_scroll_spell_time', type = 'tool', use = 'freeze', ms = 15000, buy = 24, sell = 10 },
  spell_scroll_way = { label = 'Scroll of Wayfinding', sprite = 'item_scroll_spell_way', type = 'tool', use = 'map', buy = 20, sell = 8 },
  spell_scroll_fire = { label = 'Scroll of Fire', sprite = 'item_scroll_spell_fire', type = 'valuable', buy = 22, sell = 9 },
  spell_scroll_frost = { label = 'Scroll of Frost', sprite = 'item_scroll_spell_frost', type = 'valuable', buy = 22, sell = 9 },
  spell_scroll_storm = { label = 'Scroll of Storm', sprite = 'item_scroll_spell_storm', type = 'valuable', buy = 22, sell = 9 },
  spell_scroll_ward = { label = 'Scroll of Ward', sprite = 'item_scroll_spell_ward', type = 'valuable', buy = 22, sell = 9 },
}

local kOrder = {
  'potion', 'scroll', 'key', 'goblet', 'hourglass', 'bread', 'ale', 'cheese', 'jewel',
  'tonic', 'elixir', 'salve', 'gem', 'water_flask', 'seed_pouch', 'herb_bundle', 'lamp_oil',
  'salt_pouch', 'rope_coil', 'bell_hand', 'wheat_sheaf', 'candle_blessed', 'prayer_beads',
  'holy_water', 'incense_bundle', 'signet_ring', 'spell_scroll_light', 'spell_scroll_heal',
  'spell_scroll_time',
}

-- **The floor feeds the knight more than it trinkets him** (26/12/2026, the owner: *«Posa més menjar quan generis
-- una nova partida perquè el jugador pugui recuperar vida»*): a food is one point of health on a knight of six, so
-- the three of the catalogue repeat in the draw of the second pickup of a room (`kDraw`) and a loaf comes up more
-- often than a goblet. The provisions of a new run are the first mouthful (`kProvisions`, `new_run`).
local kProvisions = { 'bread', 'ale' }
local kFood = { 'bread', 'ale', 'cheese' }
local kDraw = {}
for i = 1, #kOrder do kDraw[i] = kOrder[i] end
for _ = 1, 3 do
  for i = 1, #kFood do kDraw[#kDraw + 1] = kFood[i] end
end
local dynamic = {}

local function item_of(id)
  return kCatalog[id] or dynamic[id]
end

local anchors = nil

-- **An item the room can draw**: the sprite of an item lives in the packs of the rooms that carry it, and the
-- pack of the wood carries none of the tableware, so a pickup is only laid out when the pack of the room has its
-- box. A board with no pack at all — the probe apps of the tests — has no coins either and asks nothing.
local function drawable(id)
  local one = item_of(id)
  if one == nil then return false end
  anchors = anchors or require('tile_anchors')
  if anchors.box('coins') == nil then return true end
  return anchors.box(one.sprite) ~= nil
end
local kShops = {
  merchant = { 'potion', 'scroll', 'hourglass', 'jewel' },
  blacksmith = { 'key', 'goblet' },
  tavern_keeper = { 'bread', 'ale', 'cheese', 'goblet' },
}
local kShopCoins = { merchant = 60, blacksmith = 40, tavern_keeper = 35 }
local kShopOrder = { 'merchant', 'blacksmith', 'tavern_keeper' }

local state = { coins = 0, bag = {}, collected = {}, active = {}, shops = {}, dropped = {}, last_player = nil }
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
    (E.cell_wall_se == nil or E.cell_wall_se[idx] == nil) and
    (E.cell_wall_sw == nil or E.cell_wall_sw[idx] == nil) and
    (combat == nil or ((combat.at == nil or combat.at[idx] == nil) and
      (combat.pickup_at == nil or combat.pickup_at[idx] == nil)))
end

function M.populate(E, forced)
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
  if forced ~= nil and want < 2 then want = 2 end
  for i = 1, math.min(want, #cells) do
    local cell = cells[i]
    local key = tostring(seed) .. ':' .. tostring(cell.r) .. ',' .. tostring(cell.c)
    if not state.collected[key] then
      local record
      if i == 1 then
        record = { kind = 'coins', amount = 2 + (hash(seed + 7, cell.r, cell.c) % 5), key = key }
        E.cell_obj[cell.idx] = 'coins'
      else
        local id = (forced ~= nil and item_of(forced) ~= nil) and forced or nil
        if id == nil then
          local at = hash(seed + 13, cell.r, cell.c) % #kDraw
          for k = 0, #kDraw - 1 do
            local one = kDraw[((at + k) % #kDraw) + 1]
            if drawable(one) then id = one; break end
          end
        end
        if id ~= nil then
          record = { kind = 'item', id = id, key = key }
          E.cell_obj[cell.idx] = item_of(id).sprite
        end
      end
      if record ~= nil then
        if item_at ~= nil then item_at[cell.idx] = true end
        here[cell.idx] = record
      end
    end
  end
  state.active[seed] = here
  local dropped = state.dropped[seed]
  if dropped ~= nil then
    local list = {}
    for idx, one in pairs(dropped) do list[#list + 1] = { idx = idx, id = one.id } end
    for i = 1, #list do
      local one = list[i]
      local id = one.id
      if item_of(id) ~= nil then
        local at = one.idx
        local free = E.floor_at[at] ~= nil and not E.blocked[at] and
          (E.portal_at == nil or E.portal_at[at] == nil) and E.cell_obj[at] == nil and
          (item_at == nil or item_at[at] == nil) and here[at] == nil
        if not free then
          at = nil
          for j = 1, #cells do
            local c = cells[j].idx
            if here[c] == nil and E.cell_obj[c] == nil and (item_at == nil or item_at[c] == nil) then
              at = c
              break
            end
          end
        end
        if at ~= nil then
          here[at] = { kind = 'item', id = id, dropped = true }
          E.cell_obj[at] = item_of(id).sprite
          if item_at ~= nil then item_at[at] = true end
          if at ~= one.idx then dropped[one.idx], dropped[at] = nil, one end
        end
      end
    end
  end
end

function M.collect(ctx)
  if ctx == nil or ctx.seed == nil or ctx.cell_obj == nil then return false end
  local previous = state.last_player
  if ctx.player_r ~= nil and ctx.player_c ~= nil then
    state.last_player = { r = ctx.player_r, c = ctx.player_c }
  end
  local here = state.active[ctx.seed]
  if here == nil then return false end
  local idx = ctx.index_of(ctx.player_r, ctx.player_c)
  local record = here[idx]
  if record == nil then return false end
  -- A dropped item stays until the knight steps away: neither the drop nor a save loaded on it picks it up.
  if record.dropped and (previous == nil or
     (previous.r == ctx.player_r and previous.c == ctx.player_c)) then
    return false
  end
  if record.kind == 'coins' then
    state.coins = state.coins + record.amount
  else
    if #state.bag >= kSlots then return false end
    state.bag[#state.bag + 1] = record.id
  end
  here[idx] = nil
  if record.dropped then
    local dropped = state.dropped[ctx.seed]
    if dropped ~= nil then dropped[idx] = nil end
  else
    state.collected[record.key] = true
  end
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

function M.register(id, def)
  if type(id) ~= 'string' or id == '' or type(def) ~= 'table' or kCatalog[id] ~= nil then return false end
  dynamic[id] = def
  return true
end

function M.type(id)
  local item = item_of(id)
  return item ~= nil and (item.type or 'valuable') or nil
end

function M.usable(id)
  local item = item_of(id)
  return item ~= nil and (item.heal ~= nil or item.use ~= nil)
end

function M.droppable(id)
  local item = item_of(id)
  return item ~= nil and item.quest ~= true
end

function M.space()
  return kSlots - #state.bag
end

function M.count(id)
  local count = 0
  for i = 1, #state.bag do
    if state.bag[i] == id then count = count + 1 end
  end
  return count
end

function M.give(id)
  local item = item_of(id)
  if item == nil then return false, 'Nothing there.' end
  if #state.bag >= kSlots then return false, 'The drawer is full.' end
  state.bag[#state.bag + 1] = id
  notify()
  return true, 'Received ' .. item.label .. '.'
end

function M.take(id)
  for i = 1, #state.bag do
    if state.bag[i] == id then
      table.remove(state.bag, i)
      notify()
      return true
    end
  end
  return false
end

function M.add_coins(amount)
  amount = math.max(0, math.floor(tonumber(amount) or 0))
  state.coins = state.coins + amount
  notify()
  return state.coins
end

function M.use(slot, ctx)
  local id = state.bag[slot]
  if id == nil then return false, 'Nothing there.' end
  local item = item_of(id)
  if item == nil then return false, 'Nothing there.' end
  if item.quest then
    if item.use == 'quest' and item.where ~= nil then
      return false, string.format('%s: the chest of the %s.', item.label, item.where)
    end
    return false, 'That is needed for a task.'
  end
  local said, effect
  if item.type == 'consumable' and item.heal ~= nil then
    local combat = ctx ~= nil and ctx.combat or nil
    if combat == nil or combat.hp == nil then return false, 'There is no one to use it on.' end
    local max = combat.max_hp or combat.hp
    if combat.hp >= max then return false, 'Already at full health.' end
    local before = combat.hp
    combat.hp = math.min(max, combat.hp + item.heal)
    combat.hurt = 0
    said = string.format('%s restores %d health.', item.label, combat.hp - before)
  elseif item.use == 'map' then
    said, effect = 'The scroll opens the map.', 'map'
  elseif item.use == 'freeze' then
    local combat = ctx ~= nil and ctx.combat or nil
    if combat == nil then return false, 'There is no one to use it on.' end
    local ms = item.ms or 15000
    local now = (sys ~= nil and sys.time_ms ~= nil) and sys.time_ms() or 0
    local until_ = now + ms
    if combat.freeze_until == nil or combat.freeze_until < until_ then combat.freeze_until = until_ end
    said = string.format('The hourglass freezes the room for %d seconds.', ms / 1000)
  elseif item.use == 'coins' then
    local coins = item.amount or 0
    state.coins = state.coins + coins
    said = string.format('The key opens a hidden strongbox: %d coins.', coins)
  else
    return false, 'That is only worth coins.'
  end
  table.remove(state.bag, slot)
  notify()
  return true, said, effect
end

function M.drop(slot, ctx)
  local id = state.bag[slot]
  if id == nil then return false, 'Nothing there.' end
  if not M.droppable(id) then return false, 'That is needed for a task.' end
  if ctx == nil or ctx.index_of == nil or ctx.player_r == nil or ctx.player_c == nil then
    return false, 'There is nowhere to drop it.'
  end
  local idx = ctx.index_of(ctx.player_r, ctx.player_c)
  local combat = ctx.combat
  local here = state.active[ctx.seed]
  local taken = (ctx.blocked ~= nil and ctx.blocked[idx]) or
    (ctx.portal_at ~= nil and ctx.portal_at[idx] ~= nil) or
    (ctx.cell_obj ~= nil and ctx.cell_obj[idx] ~= nil) or
    (combat ~= nil and combat.pickup_at ~= nil and combat.pickup_at[idx] ~= nil) or
    (here ~= nil and here[idx] ~= nil)
  if taken then return false, 'There is no room to drop it here.' end
  table.remove(state.bag, slot)
  if ctx.seed ~= nil then
    state.dropped[ctx.seed] = state.dropped[ctx.seed] or {}
    state.dropped[ctx.seed][idx] = { id = id }
    state.active[ctx.seed] = here or {}
    state.active[ctx.seed][idx] = { kind = 'item', id = id, dropped = true }
  end
  if ctx.cell_obj ~= nil then ctx.cell_obj[idx] = item_of(id).sprite end
  if combat ~= nil and combat.item_at ~= nil then combat.item_at[idx] = true end
  state.last_player = { r = ctx.player_r, c = ctx.player_c }
  invalidate(ctx)
  notify()
  return true, 'Dropped ' .. M.label(id) .. '.'
end

function M.label(id)
  local item = item_of(id)
  return item ~= nil and item.label or tostring(id)
end

function M.sell_value(id)
  local item = item_of(id)
  return item ~= nil and not item.quest and item.sell or 0
end

function M.buy_value(id)
  local item = item_of(id)
  return item ~= nil and item.buy or 0
end

function M.sprite(id)
  local item = item_of(id)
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
      local item = item_of(bag[slot])
      if item ~= nil and item.quest then
        quote.reason = 'That is needed for a task.'
        return quote
      end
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
        if M.droppable(id) then
          options[#options + 1] = { label = fmt('%s %dc', M.label(id), M.sell_value(id)), sell = i }
        end
      end
      text = message or (#options == 0 and 'Nothing to sell.' or 'Choose something to sell.')
    end
  end
  options[#options + 1] = { label = 'Back', next = root }
  if message ~= nil and stock ~= nil then text = message .. ' ' .. tostring(state.coins) .. 'c.' end
  return { text = text, options = options }
end

function M.buy(kind, id)
  local stock = kShops[kind]
  local item = item_of(id)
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
  local item = item_of(id)
  if item ~= nil and item.quest then return false, 'That is needed for a task.' end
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
  local dropped = {}
  for seed, list in pairs(state.dropped) do
    for idx, one in pairs(list) do
      dropped[#dropped + 1] = string.format('%s,%d,%s', tostring(seed), idx, tostring(one.id))
    end
  end
  table.sort(dropped)
  local line = 'coins=' .. tostring(state.coins) .. '\nbag=' .. table.concat(state.bag, ',') ..
    '\ncollected=' .. table.concat(keys, ';') .. '\nshops=' .. table.concat(shops, ';')
  if #dropped > 0 then line = line .. '\ndropped=' .. table.concat(dropped, ';') end
  return line
end

function M.load_save(v)
  if v == nil then return end
  state.coins = math.max(0, math.floor(tonumber(v.coins) or 0))
  state.bag = {}
  for id in tostring(v.bag or ''):gmatch('[^,]+') do
    id = id:gsub('^%s+', ''):gsub('%s+$', '')
    if item_of(id) ~= nil and #state.bag < kSlots then state.bag[#state.bag + 1] = id end
  end
  state.collected = {}
  for key in tostring(v.collected or ''):gmatch('[^;]+') do state.collected[key] = true end
  state.active = {}
  state.dropped = {}
  state.last_player = nil
  for seed, idx, id in tostring(v.dropped or ''):gmatch('(%d+),(%d+),([^;,]+)') do
    local s, i = tonumber(seed), tonumber(idx)
    if s ~= nil and i ~= nil and item_of(id) ~= nil then
      state.dropped[s] = state.dropped[s] or {}
      state.dropped[s][i] = { id = id }
    end
  end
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
  for i = 1, #kProvisions do state.bag[i] = kProvisions[i] end
  state.collected = {}
  state.active = {}
  state.dropped = {}
  state.last_player = nil
  state.shops = default_shops()
  dynamic = {}
  notify()
end

return M
