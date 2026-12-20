-- Entity silhouette drawing, the entity registry and visual-box padding for Dungeon o'clock.

local tile_anchors

local M = {}

local kEntity = {
  '^chest$', '^weapon_rack', '^armor_stand', '^map_unrolled', '^potion', '^scroll_rolled',
  '^keys_ring$', '^coins$', '^mortar_pestle',
}

local settings, failed, log, tag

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
  local sil = entity and settings.thickness or 0
  local ok, why = canvas:image(x, y, path, w or 0, h or 0, nil, true, sil, 15)
  if ok == nil and not failed[path] then
    failed[path] = true
    local said = (type(why) == 'table') and (why.message or why.code) or why
    log(tag .. 'the picture ' .. name .. ' was not drawn: ' .. tostring(said))
  end
end

function M.pad_box(box, pad)
  if box == nil or pad == 0 then return box end
  return { box[1] - pad, box[2] - pad, box[3] + 2 * pad, box[4] + 2 * pad }
end

function M.damage_pad(thickness)
  return (thickness or 0) * 2
end

function M.clip_touches(x, y, g, clip, thickness)
  if clip == nil then return true end
  local grow = thickness or 0
  return x + g[1] + grow > clip[1] and x - grow < clip[3] and
         y + g[2] + grow > clip[2] and y - grow < clip[4]
end

return M
