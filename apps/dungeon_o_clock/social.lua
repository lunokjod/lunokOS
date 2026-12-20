-- The social panel and the signposts of the forest crossroads.
local M = {}

local kMargin, kMini, kGap = 16, 224, 8
local kScale = 4

local probe = (app ~= nil and app.args ~= nil) and
  tostring(app.args.path or ''):find('probe', 1, true) ~= nil
local function note(line)
  if probe then console.print('[dungeon_o_clock] ' .. line) end
end

M.signs = {
  { title = 'Village', text = 'The road to the village.' },
  { title = 'Abbey', text = 'The abbey of the monks.' },
  { title = 'Castle', text = 'The gate of the castle.' },
  { title = 'Dungeons', text = 'Stairs down in the ruins.' },
  { title = 'Forest', text = 'Garden and deep wood.' },
}

local kNpc = {
  farmer = { 'Farmer', 'The market opens at Terce.' },
  farmwoman = { 'Farmwife', 'The harvest is coming in.' },
  town_guard = { 'Guard', 'Keep to the paths, traveller.' },
  monk = { 'Monk', 'The office is kept at the abbey.' },
  nobleman = { 'Noble', 'The castle keeps its doors.' },
  gardener = { 'Gardener', 'The beds want watering.' },
  merchant = { 'Merchant', 'Goods come up the road.' },
  blacksmith = { 'Smith', 'The forge is still hot.' },
  carpenter = { 'Carpenter', 'The fence needs a post.' },
  tavern_keeper = { 'Keeper', 'The tavern is open at Vespers.' },
  cat = { 'Cat', 'The cat blinks and walks on.' },
  dog = { 'Dog', 'The dog wags its tail.' },
  sheep = { 'Sheep', 'The sheep bleats softly.' },
  horse = { 'Horse', 'The horse stamps the ground.' },
  castle_knight = { 'Knight', 'The hall is watched tonight.' },
}

function M.forest(E)
  if E.areas == nil then return end
  local road = E.areas.crossroads
  if road == nil then return end
  local r0, c0 = road[1], road[2]
  local offs = { { -1, -1 }, { -1, 1 }, { 1, -1 }, { 1, 1 }, { -2, 2 } }
  local signs = {}
  E.areas.signs = signs
  local function put(def, r, c)
    if not E.place(r, c, 'signpost') then return false end
    signs[#signs + 1] = { r = r, c = c, wx = (c - r) * 64, wy = (c + r - 2) * 32,
                          title = def.title, text = def.text }
    return true
  end
  for i = 1, #M.signs do
    local off = offs[i]
    local placed = put(M.signs[i], r0 + off[1], c0 + off[2])
    if not placed then
      for _, cell in ipairs(E.near(r0, c0)) do
        if put(M.signs[i], cell.r, cell.c) then break end
      end
    end
  end
end

function M.look(obj)
  if obj == nil then return nil, nil end
  if obj.title ~= nil then return obj.title, obj.text or '' end
  local name = tostring(obj.variant or ''):match('^npc_(.+)$') or tostring(obj.variant or '?')
  local info = kNpc[name]
  if info ~= nil then return info[1], info[2] end
  return (name:gsub('_', ' ')), 'Nothing to say just now.'
end

local panel = nil

local function text_w(s)
  local w = ui.text_width and ui.text_width(s, kScale)
  return w or (#s * 24)
end

local function wrap(text, maxw, maxlines)
  local out = {}
  for para in (text .. '\n'):gmatch('(.-)\n') do
    local line = ''
    for word in para:gmatch('%S+') do
      local trial = (line == '') and word or (line .. ' ' .. word)
      if text_w(trial) <= maxw then
        line = trial
      else
        if line ~= '' then out[#out + 1] = line end
        line = word
        if #out >= maxlines then return out end
      end
    end
    if line ~= '' then out[#out + 1] = line end
    if #out >= maxlines then break end
  end
  return out
end

function M.paint(canvas)
  local w, h = M.w, M.h
  if w == nil or h == nil then return end
  canvas:clear(15)
  canvas:rect(0, 0, w, 2, 0)
  canvas:rect(0, h - 2, w, 2, 0)
  canvas:rect(0, 0, 2, h, 0)
  canvas:rect(w - 2, 0, 2, h, 0)
  local pad = 6
  local l4 = M.l4 or 28
  canvas:text(pad, pad, M.title or '', kScale, 0)
  local maxlines = math.floor((h - 2 * pad - l4) / l4)
  if maxlines < 1 then maxlines = 1 end
  local lines = wrap(M.text or '', w - 2 * pad, maxlines)
  for i = 1, #lines do
    canvas:text(pad, pad + i * l4, lines[i], kScale, 0)
  end
end

function M.is_open()
  return panel ~= nil
end

function M.open(obj)
  local title, text = M.look(obj)
  if title == nil then return end
  local caps = ui.caps()
  local W = (caps ~= nil and caps.width) or 540
  local H = (caps ~= nil and caps.height) or 892
  local l4 = ui.line_height(kScale) or 28
  local w = W - 2 * kMargin - kMini - kGap
  if w < 120 then w = W - 2 * kMargin end
  w = w - (w % 2)
  local h = 6 * l4
  h = h - (h % 2)
  M.title, M.text, M.w, M.h, M.l4 = title, text, w, h, l4
  if panel == nil then
    panel = ui.canvas(w, h)
    if panel == nil then return end
    panel:place(kMargin, H - kMargin - h)
    panel.on_draw = function(canvas) M.paint(canvas) end
  end
  panel:invalidate()
  note('social open ' .. title)
  ui.present('du')
end

function M.close(silent)
  if panel == nil then return end
  panel:release()
  panel = nil
  M.title, M.text = nil, nil
  if not silent then
    note('social close')
    ui.present('du')
  end
end

return M
