-- Entity silhouette drawing, the entity registry and visual-box padding for Dungeon o'clock.

local tile_anchors

local M = {}

local kEntity = {
  '^chest$', '^weapon_rack', '^armor_stand', '^map_unrolled', '^potion', '^scroll_rolled',
  '^keys_ring$', '^coins$', '^mortar_pestle', '^item_',
}

local settings, failed, log, tag

-- Probe-only count of the pictures drawn (docs/96).
M.stats = { images = 0 }

function M.setup(s, f, l, t)
  settings, failed, log, tag = s, f, l, t
end

function M.entity(name)
  if name == nil then return false end
  for i = 1, #kEntity do
    if name:find(kEntity[i]) ~= nil then return true end
  end
  return false
end

function M.draw(canvas, x, y, name, w, h, entity)
  tile_anchors = tile_anchors or require('tile_anchors')
  local path = tile_anchors.path(name)
  -- A picture that failed once in this run is not asked again: nothing brings it back before the app changes.
  if failed[path] then return end
  local sil = entity and settings.thickness or 0
  M.stats.images = M.stats.images + 1
  local ok, why = canvas:image(x, y, path, w or 0, h or 0, nil, true, sil, 15)
  if ok == nil then
    failed[path] = true
    local said = (type(why) == 'table') and (why.message or why.code) or why
    log(tag .. 'the picture ' .. name .. ' was not drawn: ' .. tostring(said))
  end
end

function M.box(name)
  tile_anchors = tile_anchors or require('tile_anchors')
  local g = tile_anchors.box(name)
  if g == nil and not failed[name] then
    failed[name] = true
    log(tag .. 'the tile ' .. tostring(name) .. ' has no box and is not drawn')
  end
  return g
end

function M.place_box(cx, cy, name, w, h)
  local g = M.box(name)
  if g == nil then return nil end
  local x, y = cx - g[3], cy - g[4]
  if x + g[1] <= 0 or x >= w or y + g[2] <= 0 or y >= h then return nil end
  return x, y, g
end

function M.tile(canvas, cx, cy, name, w, h)
  local x, y = M.place_box(cx, cy, name, w, h)
  if x == nil then return false end
  M.draw(canvas, x, y, name)
  return true
end

function M.pad_box(box, pad)
  if box == nil or pad == 0 then return box end
  return { box[1] - pad, box[2] - pad, box[3] + 2 * pad, box[4] + 2 * pad }
end

-- **The box of the picture as it is painted** (docs/96): the pack's own picture size and anchor at the feet
-- of the character, grown by the silhouette ring the picture is drawn with.
function M.sprite_box(name, wx, wy, cam_x, cam_y)
  tile_anchors = tile_anchors or require('tile_anchors')
  local g = tile_anchors.box(name)
  if g == nil then return nil end
  local grow = settings ~= nil and settings.thickness or 0
  return M.pad_box({ wx - cam_x - g[3], wy - cam_y - g[4], g[1], g[2] }, grow)
end

function M.clip_touches(x, y, g, clip, thickness)
  if clip == nil then return true end
  local grow = thickness or 0
  return x + g[1] + grow > clip[1] and x - grow < clip[3] and
         y + g[2] + grow > clip[2] and y - grow < clip[4]
end

return M
