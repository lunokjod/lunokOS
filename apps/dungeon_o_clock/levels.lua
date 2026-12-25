-- The file of the rooms the dungeon has found (`levels.txt`, format 12): the entry keeps the table in memory and
-- this module reads and writes the text of it.
local enemy_ai = require('enemy')
local fmt = string.format
local kHeader = 'dungeon_o_clock_levels 12'
local M = {}

function M.load(fs, path)
  local levels = {}
  local text = fs.read(path)
  if type(text) ~= 'string' then return levels, nil end
  local first = true
  for line in (text .. '\n'):gmatch('([^\n]*)\n') do
    if line ~= '' then
      if first then
        first = false
        if line ~= kHeader then return {}, nil end
      else
        local fields = {}
        for field in (line .. '|'):gmatch('([^|]*)|') do fields[#fields + 1] = field end
        local seed, room = tonumber(fields[1]), tonumber(fields[2])
        local w, h, room_seed = tonumber(fields[4]), tonumber(fields[5]), tonumber(fields[6])
        if seed ~= nil and room ~= nil and fields[3] ~= nil and w ~= nil and h ~= nil and room_seed ~= nil then
          local shape, stair = fields[9], nil
          if type(shape) == 'string' then
            local base_shape, skind, su, sv = shape:match('^(.-);s([a-z]+),([%d%.]+),([%d%.]+)$')
            if base_shape ~= nil then
              shape = base_shape
              stair = { kind = skind, u = tonumber(su) or 0.5, v = tonumber(sv) or 0.5 }
            end
          end
          local rec = { seed = seed, room = room, theme = fields[3], w = w, h = h,
                        room_seed = room_seed, shape = shape, stair = stair, enemies = {}, hearts = {} }
          for item in tostring(fields[7] or ''):gmatch('[^;]+') do
            enemy_ai.unpack(item, rec.enemies)
          end
          for item in tostring(fields[8] or ''):gmatch('[^;]+') do
            local r, c = item:match('^(%d+),(%d+)$')
            if r ~= nil then rec.hearts[#rec.hearts + 1] = { r = tonumber(r), c = tonumber(c) } end
          end
          levels[tostring(seed) .. ':' .. tostring(room)] = rec
        end
      end
    end
  end
  return levels, text
end

function M.text(levels, before)
  before()
  local list = {}
  for _, rec in pairs(levels) do list[#list + 1] = rec end
  table.sort(list, function(a, b)
    if a.seed == b.seed then return a.room < b.room end
    return a.seed < b.seed
  end)
  local lines = { kHeader }
  for i = 1, #list do
    local rec = list[i]
    local pack, pack_hearts = {}, {}
    local enemies = rec.enemies or {}
    for j = 1, #enemies do pack[#pack + 1] = enemy_ai.pack(enemies[j]) end
    local hearts = rec.hearts or {}
    for j = 1, #hearts do pack_hearts[#pack_hearts + 1] = fmt('%d,%d', hearts[j].r, hearts[j].c) end
    local shape = rec.shape or ''
    if rec.stair ~= nil then
      shape = fmt('%s;s%s,%.3f,%.3f', shape, rec.stair.kind,
                            rec.stair.u or 0.5, rec.stair.v or 0.5)
    end
    lines[#lines + 1] = fmt('%d|%d|%s|%d|%d|%d|%s|%s|%s', rec.seed, rec.room, rec.theme,
                                      rec.w, rec.h, rec.room_seed, table.concat(pack, ';'),
                                      table.concat(pack_hearts, ';'), shape)
  end
  return table.concat(lines, '\n') .. '\n'
end

return M
