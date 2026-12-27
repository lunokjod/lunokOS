-- Where the tiles of the game are and the box each one stands in.
--
-- **The boxes live in the tile packs** (`TPK2` version 2, docs/30, docs/75): every sprite of a pack carries its
-- width, height and anchor in the directory entry, and the kernel answers them with `ui.sprite_box(path)`. This
-- module only says which pack a name is in and remembers the boxes of the zone on screen, so a tile drawn again
-- asks nothing.

local M = {}
M.zone = 'forest'

local kApp = '/res/tiles/'
local kCard = '/sd/data/dungeon_o_clock/'
local kCreatures = 'creatures.tpk'
local kItems = 'items.tpk'
-- **The trees and the ground of the wood**: the sixteen trees of `prompt_trees.png` and the fallen log and the stump
-- of the forest sheet, which the pack carries for every zone (the cloister, the orchard and the forest).
local kTrees = 'trees.tpk'
local kTreeExtra = { log = true, stump = true }
-- **The oaks of the seasons pack** (`seasons.tpk`): four oaks of the deep wood, each one drawn in the four seasons
-- of the year (`ver`, `aestas`, `autumnus`, `hiems`). A room asks the oak by its bare name and the season of the
-- run — `M.season`, the word the sign of the hour shows — goes on the name of the sprite. The season is the one
-- `aestas` until the app says another, and a board that does not carry the pack draws the oak of the trees pack.
local kSeasons = 'seasons.tpk'
local kOaks = { tree_oak_young = true, tree_oak_mature = true, tree_oak_great = true, tree_oak_ancient = true }
M.season = nil

local function is_tree(name)
  return name:sub(1, 5) == 'tree_' or kTreeExtra[name] == true
end
-- **The bushes are a pack of their own** (`bushes.tpk`): the bush of the forest sheet and the lilac and the rose of
-- the garden sheet, so a room of any zone draws the same shrubs. The zone sheets drew other things in the slot (the
-- catacombs its crossed bones, the throne a whole tree), so no zone pack carries a bush any more.
local kBushes = 'bushes.tpk'
local kBushNames = { bush = true, bush_lilac = true, bush_rose = true }
-- **The arches are one pack for every room**: the bays of the cloister arcade and the stone and rose arches of the
-- garden (see `ARCH_SLOTS` of the tile builder), asked for a name the zone of the room has not.
local kArches = 'arches.tpk'
-- **The benches are one pack for every room**: the plain bench and the one turned the other way, for the zone
-- packs carry neither (see `BENCH_SLOTS` of the tile builder).
local kBenches = 'benches.tpk'
local packs = {
  forest = 'forest.tpk', castle = 'castle.tpk', abbey = 'abbey.tpk', catacombs = 'catacombs.tpk',
  throne = 'throne.tpk', feast = 'feast.tpk', kitchen = 'kitchen.tpk', barracks = 'barracks.tpk',
  stable = 'stable.tpk', alchemy = 'alchemy.tpk', dorm = 'dorm.tpk', courtyard = 'courtyard.tpk',
  trees = 'trees.tpk', bushes = 'bushes.tpk', arches = 'arches.tpk', benches = 'benches.tpk',
}
local kBase = {}
local zone_name, zone_boxes, zone_missing = nil, {}, {}
local cboxes, itemboxes = {}, {}
local tboxes, tmissing = {}, {}
local sboxes, smissing = {}, {}
local bushboxes, bushmising = {}, {}
local aboxes, amissing = {}, {}
local bboxes, bmissing = {}, {}
-- **A prop of another zone** (26/12/2026, the owner: *«els items de la cuadrícula desapareixen al redibuixar»*): the bread and the
-- ale of the drawer are pictures of the feast pack and the cheese one of the castle, so a room of the wood —whose pack carries
-- none of them— left the cells of the drawer empty and a loaf lying on the forest floor with no drawing at all. What is not
-- in the pack of the zone is looked for in the packs of the other zones, in a fixed order so the same name always finds the
-- same picture, and the one that has it is kept until the app ends (docs/75).
local kOtherZones = { 'feast', 'kitchen', 'castle', 'stable', 'alchemy', 'dorm', 'barracks', 'throne',
                      'catacombs', 'abbey', 'courtyard', 'forest' }
local elsewhere, elsewhere_pack, elsewhere_missing = {}, {}, {}

-- **Only the current zone's names are kept** (docs/75): the boxes of a zone are asked again when it is entered
-- again, so visiting all twelve zones does not grow the heap.
local function zone_cache()
  if zone_name ~= M.zone then
    zone_name = M.zone
    zone_boxes, zone_missing = {}, {}
  end
  return zone_boxes
end

-- **A pack is the app's own `res/tiles` or the card's `/sd/data/dungeon_o_clock`**: the directory is asked once
-- for each pack and kept in `kBase`.
local function pack_dir(pack)
  local dir = kBase[pack]
  if dir == nil then
    dir = kApp
    if fs == nil or fs.stat == nil or fs.stat(dir .. pack) == nil then dir = kCard end
    kBase[pack] = dir
  end
  return dir
end

local function pack_of(zone)
  return packs[zone] or (zone .. '.tpk')
end

local function box_in(pack, name)
  if ui == nil or ui.sprite_box == nil then return nil end
  return ui.sprite_box(pack_dir(pack) .. pack .. '#' .. name)
end

-- **The pack, the box and the sprite of a name**: the shared trees pack wins for a tree the card carries, then the
-- zone's pack, the shared arches, the characters and the items. A name that no pack carries is remembered as
-- missing for the zone, so it is not asked again until another zone opens. The sprite is the name itself except
-- for the four oaks of the seasons pack, which carry the season of the run.
local function locate(name)
  local g = cboxes[name]
  if g ~= nil then return kCreatures, g, name end
  g = itemboxes[name]
  if g ~= nil then return kItems, g, name end
  if kOaks[name] then
    local sprite = name .. '_' .. (M.season or 'aestas')
    g = sboxes[sprite]
    if g == nil and not smissing[sprite] then
      g = box_in(kSeasons, sprite)
      if g ~= nil then sboxes[sprite] = g else smissing[sprite] = true end
    end
    if g ~= nil then return kSeasons, g, sprite end
    name = 'tree_oak'
  end
  if is_tree(name) then
    g = tboxes[name]
    if g ~= nil then return kTrees, g, name end
    if not tmissing[name] then
      g = box_in(kTrees, name)
      if g ~= nil then tboxes[name] = g; return kTrees, g, name end
      tmissing[name] = true
    end
  end
  if kBushNames[name] then
    g = bushboxes[name]
    if g ~= nil then return kBushes, g, name end
    if not bushmising[name] then
      g = box_in(kBushes, name)
      if g ~= nil then bushboxes[name] = g; return kBushes, g, name end
      bushmising[name] = true
    end
  end
  local boxes = zone_cache()
  g = boxes[name]
  if g ~= nil then return pack_of(M.zone), g, name end
  g = aboxes[name]
  if g ~= nil then return kArches, g, name end
  if zone_missing[name] then return nil end
  local pack = pack_of(M.zone)
  g = box_in(pack, name)
  if g ~= nil then boxes[name] = g; return pack, g, name end
  if not amissing[name] then
    g = box_in(kArches, name)
    if g ~= nil then aboxes[name] = g; return kArches, g, name end
    amissing[name] = true
  end
  g = bboxes[name]
  if g ~= nil then return kBenches, g, name end
  if not bmissing[name] then
    g = box_in(kBenches, name)
    if g ~= nil then bboxes[name] = g; return kBenches, g, name end
    bmissing[name] = true
  end
  g = box_in(kCreatures, name)
  if g ~= nil then cboxes[name] = g; return kCreatures, g, name end
  g = box_in(kItems, name)
  if g ~= nil then itemboxes[name] = g; return kItems, g, name end
  -- **And the packs of the other zones**: a picture of the feast that the wood does not carry.
  if elsewhere[name] ~= nil then return elsewhere_pack[name], elsewhere[name], name end
  if not elsewhere_missing[name] then
    for i = 1, #kOtherZones do
      local file = pack_of(kOtherZones[i])
      if file ~= pack_of(M.zone) then
        g = box_in(file, name)
        if g ~= nil then
          elsewhere[name], elsewhere_pack[name] = g, file
          return file, g, name
        end
      end
    end
    elsewhere_missing[name] = true
  end
  zone_missing[name] = true
  return nil
end

-- **Is the pack of a zone on the board**: its `res/tiles` first, the card after it; a board without a pack has
-- no tiles, and a room whose theme wants a pack it does not carry falls back to the pack of its area.
function M.has(zone)
  if packs[zone] == nil or fs == nil or fs.stat == nil then return false end
  return fs.stat(pack_dir(packs[zone]) .. packs[zone]) ~= nil
end

function M.path(name)
  local pack, _, sprite = locate(name)
  if pack == nil then pack = pack_of(M.zone) end
  return pack_dir(pack) .. pack .. '#' .. (sprite or name)
end

function M.box(name)
  local _, g = locate(name)
  return g
end

return M
