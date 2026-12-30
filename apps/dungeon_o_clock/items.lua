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
  -- **The goods of the stories** (28/12/2026): what the missions of the people ask for and what their chests give,
  -- all of them out of the same sheet of the pack (`items.tpk`). They are not in `kOrder`, which is the draw of the
  -- floor, so the pickups of a room and the shops keep the goods they always had and the mill of the missions is
  -- where these come from.
  amulet = { label = 'Amulet', sprite = 'item_amulet', type = 'valuable', buy = 22, sell = 10 },
  apple = { label = 'Apple', sprite = 'item_apple', type = 'consumable', heal = 1, buy = 3, sell = 1 },
  barley_sack = { label = 'Barley sack', sprite = 'item_barley_sack', type = 'valuable', buy = 12, sell = 5 },
  bellows_patch = { label = 'Bellows patch', sprite = 'item_bellows_patch', type = 'valuable', buy = 8, sell = 3 },
  bone = { label = 'Old bone', sprite = 'item_bone', type = 'valuable', buy = 4, sell = 1 },
  book_bestiary = { label = 'Book of beasts', sprite = 'item_book_bestiary', type = 'valuable', buy = 30, sell = 12 },
  book_grimoire = { label = 'Grimoire', sprite = 'item_book_grimoire', type = 'valuable', buy = 34, sell = 14 },
  book_journal = { label = 'Journal', sprite = 'item_book_journal', type = 'valuable', buy = 18, sell = 8 },
  book_open = { label = 'Open book', sprite = 'item_book_open', type = 'valuable', buy = 16, sell = 6 },
  book_prayer = { label = 'Prayer book', sprite = 'item_book_prayer', type = 'valuable', buy = 20, sell = 9 },
  books_stack = { label = 'Stack of books', sprite = 'item_books_stack', type = 'valuable', buy = 26, sell = 11 },
  bottle_empty = { label = 'Empty bottle', sprite = 'item_bottle_empty', type = 'valuable', buy = 3, sell = 1 },
  bottle_perfume = { label = 'Perfume', sprite = 'item_bottle_perfume', type = 'valuable', buy = 20, sell = 9 },
  bucket = { label = 'Bucket', sprite = 'item_bucket', type = 'valuable', buy = 6, sell = 2 },
  candle_tallow = { label = 'Tallow candle', sprite = 'item_candle_tallow', type = 'valuable', buy = 5, sell = 2 },
  censer = { label = 'Censer', sprite = 'item_censer', type = 'valuable', buy = 24, sell = 10 },
  chalice = { label = 'Chalice', sprite = 'item_chalice', type = 'valuable', buy = 32, sell = 14 },
  charm_bag = { label = 'Charm bag', sprite = 'item_charm_bag', type = 'valuable', buy = 14, sell = 6 },
  charter = { label = 'Charter', sprite = 'item_charter', type = 'valuable', buy = 28, sell = 12 },
  chisel = { label = 'Chisel', sprite = 'item_chisel', type = 'valuable', buy = 9, sell = 4 },
  coffer = { label = 'Coffer', sprite = 'item_coffer', type = 'valuable', buy = 30, sell = 13 },
  coin_pouch = { label = 'Coin pouch', sprite = 'item_coin_pouch', type = 'valuable', buy = 18, sell = 8 },
  coin_stack = { label = 'Stack of coins', sprite = 'item_coin_stack', type = 'valuable', buy = 24, sell = 11 },
  compass = { label = 'Compass', sprite = 'item_compass', type = 'valuable', buy = 26, sell = 11 },
  contract = { label = 'Contract', sprite = 'item_contract', type = 'valuable', buy = 22, sell = 9 },
  crystal = { label = 'Crystal', sprite = 'item_crystal', type = 'valuable', buy = 36, sell = 15 },
  deed = { label = 'Deed', sprite = 'item_deed', type = 'valuable', buy = 32, sell = 14 },
  flour_sack = { label = 'Flour sack', sprite = 'item_flour_sack', type = 'valuable', buy = 10, sell = 4 },
  gold_ingot = { label = 'Gold ingot', sprite = 'item_gold_ingot', type = 'valuable', buy = 55, sell = 26 },
  gold_ring = { label = 'Gold ring', sprite = 'item_gold_ring', type = 'valuable', buy = 30, sell = 13 },
  hammer = { label = 'Hammer', sprite = 'item_hammer', type = 'valuable', buy = 10, sell = 4 },
  herb_pouch = { label = 'Herb pouch', sprite = 'item_herb_pouch', type = 'valuable', buy = 11, sell = 5 },
  idol = { label = 'Idol', sprite = 'item_idol', type = 'valuable', buy = 40, sell = 18 },
  inkwell_quill = { label = 'Inkwell and quill', sprite = 'item_inkwell_quill', type = 'valuable', buy = 14, sell = 6 },
  lantern = { label = 'Lantern', sprite = 'item_lantern', type = 'valuable', buy = 15, sell = 6 },
  leather_roll = { label = 'Leather roll', sprite = 'item_leather_roll', type = 'valuable', buy = 12, sell = 5 },
  ledger = { label = 'Ledger', sprite = 'item_ledger', type = 'valuable', buy = 24, sell = 10 },
  letter_folded = { label = 'Folded letter', sprite = 'item_letter_folded', type = 'valuable', buy = 6, sell = 2 },
  letter_sealed = { label = 'Sealed letter', sprite = 'item_letter_sealed', type = 'valuable', buy = 9, sell = 4 },
  lockpick_set = { label = 'Lockpick set', sprite = 'item_lockpick_set', type = 'valuable', buy = 26, sell = 12 },
  map_fragment = { label = 'Map fragment', sprite = 'item_map_fragment', type = 'valuable', buy = 16, sell = 7 },
  map_rolled = { label = 'Rolled map', sprite = 'item_map_rolled', type = 'valuable', buy = 20, sell = 9 },
  medallion = { label = 'Medallion', sprite = 'item_medallion', type = 'valuable', buy = 28, sell = 12 },
  oak_plank = { label = 'Oak plank', sprite = 'item_oak_plank', type = 'valuable', buy = 9, sell = 4 },
  onion_bunch = { label = 'Onion bunch', sprite = 'item_onion_bunch', type = 'consumable', heal = 1, buy = 4, sell = 1 },
  orb = { label = 'Orb', sprite = 'item_orb', type = 'valuable', buy = 38, sell = 17 },
  orb_royal = { label = 'Royal orb', sprite = 'item_orb_royal', type = 'valuable', buy = 70, sell = 32 },
  parchment_folded = { label = 'Folded parchment', sprite = 'item_parchment_folded', type = 'valuable', buy = 7, sell = 3 },
  powder_pouch = { label = 'Powder pouch', sprite = 'item_powder_pouch', type = 'valuable', buy = 8, sell = 3 },
  relic_bone = { label = 'Relic bone', sprite = 'item_relic_bone', type = 'valuable', buy = 30, sell = 13 },
  reliquary = { label = 'Reliquary', sprite = 'item_reliquary', type = 'valuable', buy = 48, sell = 22 },
  retort_small = { label = 'Small retort', sprite = 'item_retort_small', type = 'valuable', buy = 18, sell = 8 },
  ring_royal = { label = 'Royal ring', sprite = 'item_ring_royal', type = 'valuable', buy = 64, sell = 29 },
  saint_medal = { label = 'Saint medal', sprite = 'item_saint_medal', type = 'valuable', buy = 18, sell = 8 },
  saw = { label = 'Saw', sprite = 'item_saw', type = 'valuable', buy = 11, sell = 5 },
  scepter = { label = 'Sceptre', sprite = 'item_scepter', type = 'valuable', buy = 75, sell = 34 },
  scroll_blank = { label = 'Blank scroll', sprite = 'item_scroll_blank', type = 'valuable', buy = 5, sell = 2 },
  scroll_case = { label = 'Scroll case', sprite = 'item_scroll_case', type = 'valuable', buy = 12, sell = 5 },
  scroll_sealed = { label = 'Sealed scroll', sprite = 'item_scroll_sealed', type = 'valuable', buy = 14, sell = 6 },
  seal_impression = { label = 'Seal impression', sprite = 'item_seal_impression', type = 'valuable', buy = 12, sell = 5 },
  seal_royal = { label = 'Royal seal', sprite = 'item_seal_royal', type = 'valuable', buy = 44, sell = 20 },
  seal_wax = { label = 'Wax seal', sprite = 'item_seal_wax', type = 'valuable', buy = 6, sell = 2 },
  sigil_stone = { label = 'Sigil stone', sprite = 'item_sigil_stone', type = 'valuable', buy = 34, sell = 15 },
  smelling_salts = { label = 'Smelling salts', sprite = 'item_smelling_salts', type = 'consumable', heal = 1, buy = 9, sell = 4 },
  spyglass = { label = 'Spyglass', sprite = 'item_spyglass', type = 'valuable', buy = 30, sell = 13 },
  staff = { label = 'Staff', sprite = 'item_staff', type = 'valuable', buy = 12, sell = 5 },
  stew_bowl = { label = 'Bowl of stew', sprite = 'item_stew_bowl', type = 'consumable', heal = 2, buy = 8, sell = 3 },
  strongbox = { label = 'Strongbox', sprite = 'item_strongbox', type = 'valuable', buy = 40, sell = 18 },
  sword = { label = 'Sword', sprite = 'item_sword', type = 'valuable', buy = 34, sell = 15 },
  talisman = { label = 'Talisman', sprite = 'item_talisman', type = 'valuable', buy = 28, sell = 12 },
  timber_beam = { label = 'Timber beam', sprite = 'item_timber_beam', type = 'valuable', buy = 10, sell = 4 },
  tinderbox = { label = 'Tinderbox', sprite = 'item_tinderbox', type = 'valuable', buy = 7, sell = 3 },
  token_abbey = { label = 'Abbey token', sprite = 'item_token_abbey', type = 'valuable', buy = 16, sell = 7 },
  token_guard = { label = 'Guard token', sprite = 'item_token_guard', type = 'valuable', buy = 16, sell = 7 },
  token_merchant = { label = 'Merchant token', sprite = 'item_token_merchant', type = 'valuable', buy = 16, sell = 7 },
  vial_poison = { label = 'Vial of poison', sprite = 'item_vial_poison', type = 'valuable', buy = 22, sell = 10 },
  wand = { label = 'Wand', sprite = 'item_wand', type = 'valuable', buy = 32, sell = 14 },
  wax_stick = { label = 'Wax stick', sprite = 'item_wax_stick', type = 'valuable', buy = 5, sell = 2 },
  writ = { label = 'Writ', sprite = 'item_writ', type = 'valuable', buy = 18, sell = 8 },
}

-- **The manuscripts do things** (30/12/2026, the owner: *«Els pergamins poden fer coses. Transportar al jugador,
-- fer-lo tenir una visió. Matar tots els enemics de la sala. Omplir de vida... Cada manuscrit te un "use" i un "read"
-- que explica que fa»*): each scroll carries its effect and the sentence that says what it does when it is read.
local kManuscript = {
  scroll = { read = 'It opens the map of the dungeon.' },
  spell_scroll_light = { use = 'vision', read = 'It shows a vision of what happens elsewhere in the dungeon.' },
  spell_scroll_heal = { read = 'It mends three points of health.' },
  spell_scroll_time = { read = 'It freezes the room for fifteen seconds.' },
  spell_scroll_way = { read = 'It opens the map of the dungeon.' },
  spell_scroll_fire = { use = 'fire', read = 'It burns every enemy of the room.' },
  spell_scroll_frost = { use = 'freeze', ms = 30000, read = 'It freezes the room for thirty seconds.' },
  spell_scroll_storm = { use = 'carry', read = 'It carries the knight to the nearest door or stair.' },
  spell_scroll_ward = { use = 'ward', read = 'It mends the knight to his full health.' },
  scroll_sealed = { use = 'vision', read = 'It shows a vision of what happens elsewhere in the dungeon.' },
  scroll_blank = { read = 'A skin with nothing written on it yet.' },
}

-- **And the books are read**: `books.lua` writes their passages, and the diary opens them as a book of pages.
local kBook = {
  book_chronicle = true, book_bestiary = true, book_grimoire = true, book_journal = true,
  book_open = true, book_prayer = true, books_stack = true,
}

for id, extra in pairs(kManuscript) do
  local item = kCatalog[id]
  if item ~= nil then
    for key, value in pairs(extra) do item[key] = value end
  end
end
for id in pairs(kBook) do
  local item = kCatalog[id]
  if item ~= nil then item.book = true end
end

local kOrder = {
  'potion', 'scroll', 'key', 'goblet', 'hourglass', 'bread', 'ale', 'cheese', 'jewel',
  'tonic', 'elixir', 'salve', 'gem', 'water_flask', 'seed_pouch', 'herb_bundle', 'lamp_oil',
  'salt_pouch', 'rope_coil', 'bell_hand', 'wheat_sheaf', 'candle_blessed', 'prayer_beads',
  'holy_water', 'incense_bundle', 'signet_ring', 'spell_scroll_light', 'spell_scroll_heal',
  'spell_scroll_time',
  -- **The books lie in the rooms** (30/12/2026): the seven books are loot of the floor like any valuable, so every
  -- book of the catalogue is read in a run and not only the three the missions hand out.
  'book_chronicle', 'book_bestiary', 'book_grimoire', 'book_journal', 'book_open', 'book_prayer',
  'books_stack',
  -- **And the manuscripts that do things** (30/12/2026): the scrolls of fire, frost, storm, ward, wayfinding and
  -- the sealed one lie in the rooms too, because the effects the owner asked for —burning the room, carrying the
  -- knight, mending him, a vision— live on them and not only on the three of the draw of before.
  'spell_scroll_fire', 'spell_scroll_frost', 'spell_scroll_storm', 'spell_scroll_ward',
  'spell_scroll_way', 'scroll_sealed',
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

-- **The things of the ring around the knight are picked too** (30/12/2026, the owner: *«Els objectes de la vora (1
-- quadrat) es recullen automàticament, no cal passar just per sobre»*): his own cell first and then the four at a
-- square of distance, one per call, and only a cell that is floor and in his own room. **What the knight himself
-- dropped is not of the ring**: it lies where it was left until he stands on it again.
function M.collect(ctx)
  if ctx == nil or ctx.seed == nil or ctx.cell_obj == nil then return false end
  local previous = state.last_player
  if ctx.player_r ~= nil and ctx.player_c ~= nil then
    state.last_player = { r = ctx.player_r, c = ctx.player_c }
  end
  local here = state.active[ctx.seed]
  if here == nil then return false end
  local pr, pc = ctx.player_r, ctx.player_c
  if pr == nil or pc == nil then return false end
  -- A dropped item stays until the knight steps away: neither the drop nor a save loaded on it picks it up.
  local moved = previous ~= nil and (previous.r ~= pr or previous.c ~= pc)
  local cells = { { pr, pc }, { pr - 1, pc }, { pr + 1, pc }, { pr, pc - 1 }, { pr, pc + 1 } }
  local around = ctx.room_at ~= nil and ctx.room_at[ctx.index_of(pr, pc)] or nil
  for i = 1, #cells do
    local r, c = cells[i][1], cells[i][2]
    local inside = (ctx.rows == nil or (r >= 1 and r <= ctx.rows)) and
                   (ctx.cols == nil or (c >= 1 and c <= ctx.cols))
    local idx = inside and ctx.index_of(r, c) or nil
    local record = idx ~= nil and here[idx] or nil
    if record ~= nil and record.dropped and (i > 1 or not moved) then record = nil end
    if record ~= nil and around ~= nil and
       (ctx.floor_at == nil or ctx.floor_at[idx] == nil or
        (ctx.room_at ~= nil and ctx.room_at[idx] ~= around)) then
      record = nil
    end
    if record ~= nil then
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
  end
  return false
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

-- **Whether there is something to read in it**: a manuscript that says what it does (`read`) or a book, which is
-- opened as the book of pages it is (`book`, `read` -> `books.lua` and the diary).
function M.readable(id)
  local item = item_of(id)
  return item ~= nil and (item.read ~= nil or item.book == true)
end

-- **Reading**: a book is not eaten and it opens as a book; a scroll answers with the sentence of what it does. The
-- fourth answer is the id of the book, which is what the diary needs to write the pages of it.
function M.read(slot, ctx)
  local id = state.bag[slot]
  if id == nil then return false, 'Nothing there.' end
  local item = item_of(id)
  if item == nil then return false, 'Nothing there.' end
  if item.book == true then
    return true, 'You open the ' .. item.label .. '.', 'book', id
  end
  if item.read == nil then return false, 'There is nothing written on it.' end
  return true, item.read, 'read'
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

-- **The fire of a scroll** (30/12/2026, the owner: *«Matar tots els enemics de la sala»*): every enemy of the room
-- the knight stands in that is not a person of the house is burnt where it stands, and the callars of the room forget
-- its cell. It is `nil` when there is nobody to burn, which is what says the scroll stays in the drawer.
local function burn_room(ctx)
  local combat = ctx ~= nil and ctx.combat or nil
  local enemies = ctx ~= nil and ctx.enemies or nil
  if combat == nil or enemies == nil or ctx.index_of == nil then return nil end
  local here = nil
  if ctx.room_at ~= nil and ctx.player_r ~= nil and ctx.player_c ~= nil then
    here = ctx.room_at[ctx.index_of(ctx.player_r, ctx.player_c)]
  end
  local burnt = 0
  for i = 1, #enemies do
    local e = enemies[i]
    if e.alive and e.neutral ~= true and e.variant ~= nil then
      local idx = ctx.index_of(e.r, e.c)
      if here == nil or ctx.room_at == nil or ctx.room_at[idx] == here then
        e.hp, e.alive, e.want_talk, e.bubble_text, e.alerted = 0, false, false, nil, false
        e.slain = true
        if combat.at ~= nil then combat.at[idx] = nil end
        if ctx.blocked ~= nil then ctx.blocked[idx] = false end
        if ctx.combat.item_at ~= nil then ctx.combat.item_at[idx] = nil end
        burnt = burnt + 1
      end
    end
  end
  if burnt == 0 then return nil end
  -- **And the burnt are slain of the run** (30/12/2026): `kills` is the counter of the app, given to the room as
  -- `combat.count_slain`, so the fire counts like the blow of the knight (docs/30).
  if combat.count_slain ~= nil then combat.count_slain(burnt) end
  return burnt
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
  elseif item.use == 'ward' then
    local combat = ctx ~= nil and ctx.combat or nil
    if combat == nil or combat.hp == nil then return false, 'There is no one to use it on.' end
    local max = combat.max_hp or combat.hp
    if combat.hp >= max then return false, 'Already at full health.' end
    said, combat.hp, combat.hurt = 'The scroll mends every wound of the knight.', max, 0
  elseif item.use == 'fire' then
    local n = burn_room(ctx)
    if n == nil then return false, 'There is nothing here to burn.' end
    said = string.format('The fire takes the room: %d enemies burn.', n)
  elseif item.use == 'carry' then
    local combat = ctx ~= nil and ctx.combat or nil
    if combat == nil or combat.carry == nil or not combat.carry(ctx) then
      return false, 'There is no way out of this room to be carried to.'
    end
    said = 'The storm lifts the knight and carries him to the way out.'
  elseif item.use == 'vision' then
    said, effect = 'The scroll shows a vision of what happens elsewhere.', 'vision'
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
