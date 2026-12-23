-- The NPC dialogues, their talk hours and the story locations of the rooms, read from res/dialogues.txt.

local M = {}

local kRoots = { '/res/dialogues.txt', '/sd/data/dungeon_o_clock/dialogues.txt' }

local places = {}
local speakers = {}

local kAlias = { monk_fat = 'monk', monk_old = 'monk' }
local function alias(kind)
  return kAlias[kind] or kind
end

local function trim(text)
  return (text:gsub('^%s+', ''):gsub('%s+$', ''))
end

local function tokens(text)
  local out = {}
  for word in tostring(text or ''):gmatch('%S+') do out[#out + 1] = word end
  return out
end

local function append_text(text, line)
  if text == nil or text == '' then return line end
  if line == nil or line == '' then return text end
  return text .. ' ' .. line
end

local function parse_option(rest)
  local label, target = rest:match('^(.-)%s*%-%>%s*(%S+)%s*$')
  if label == nil then
    label, target = rest, 'end'
  end
  label = trim(label)
  if label == '' then return nil end
  return { label = label, target = target }
end

local function new_speaker(id)
  return { kind = 'speaker', id = id, entries = {}, nodes = {}, tree = {} }
end

local function merge_speaker(into, from)
  for i = 1, #from.entries do into.entries[#into.entries + 1] = from.entries[i] end
  for name, node in pairs(from.nodes) do into.nodes[name] = node end
  if into.title == nil then into.title = from.title end
  if into.say == nil then into.say = from.say end
end

local function parse(text)
  places, speakers = {}, {}
  local stack = {}
  local function top() return stack[#stack] end
  local function close_block()
    local block = table.remove(stack)
    if block == nil then return end
    local parent = stack[#stack]
    if block.kind == 'place' then
      if block.id ~= nil and block.id ~= '' then places[#places + 1] = block end
    elseif block.kind == 'speaker' then
      if block.id ~= nil and block.id ~= '' then
        if speakers[block.id] == nil then speakers[block.id] = block
        else merge_speaker(speakers[block.id], block) end
      end
    elseif block.kind == 'entry' and parent ~= nil and parent.kind == 'speaker' then
      if block.id ~= nil and block.id ~= '' then parent.entries[#parent.entries + 1] = block end
    elseif block.kind == 'node' and parent ~= nil and parent.kind == 'speaker' then
      if block.id ~= nil and block.id ~= '' then parent.nodes[block.id] = block end
    end
  end
  for raw in (text .. '\n'):gmatch('(.-)\n') do
    local cut = raw:find('#', 1, true)
    local line = trim((cut ~= nil) and raw:sub(1, cut - 1) or raw)
    if line ~= '' then
      local key, rest = line:match('^(%S+)%s*(.*)$')
      rest = trim(rest or '')
      local block = top()
      if key == 'place' and block == nil then
        stack[#stack + 1] = { kind = 'place', id = (rest:match('^(%S+)') or ''), themes = {}, find = {} }
      elseif key == 'speaker' and block == nil then
        stack[#stack + 1] = new_speaker(rest:match('^(%S+)') or '')
      elseif key == 'entry' and block ~= nil and block.kind == 'speaker' then
        stack[#stack + 1] = { kind = 'entry', id = (rest:match('^(%S+)') or ''),
                              hours = nil, themes = nil, place = nil, text = nil, options = {} }
      elseif key == 'node' and block ~= nil and block.kind == 'speaker' then
        stack[#stack + 1] = { kind = 'node', id = (rest:match('^(%S+)') or ''), text = nil, options = {} }
      elseif key == 'end' then
        close_block()
      elseif block ~= nil and block.kind == 'place' then
        if key == 'label' then block.label = rest
        elseif key == 'themes' then block.themes = tokens(rest)
        elseif key == 'find' then block.find = tokens(rest)
        elseif key == 'area' then block.area = rest:match('^(%S+)') end
      elseif block ~= nil and block.kind == 'speaker' then
        if key == 'title' then block.title = rest
        elseif key == 'say' then block.say = rest end
      elseif block ~= nil and (block.kind == 'entry' or block.kind == 'node') then
        if key == 'hours' then
          block.hours = {}
          for word in rest:gmatch('%d+') do block.hours[#block.hours + 1] = tonumber(word) end
        elseif key == 'theme' or key == 'themes' then
          block.themes = tokens(rest)
        elseif key == 'place' then
          block.place = rest:match('^(%S+)')
        elseif key == 'text' then
          block.text = append_text(block.text, rest)
        elseif key == 'option' then
          local opt = parse_option(rest)
          if opt ~= nil then block.options[#block.options + 1] = opt end
        end
      end
    end
  end
  while #stack > 0 do close_block() end
  local function build(sp, resolved, name)
    if name == nil or name == '' or name == 'end' then return nil end
    if resolved[name] ~= nil then return resolved[name] end
    local raw = sp.nodes[name]
    if raw == nil then return nil end
    local node = { text = raw.text or '', options = {} }
    resolved[name] = node
    for i = 1, #raw.options do
      local opt = raw.options[i]
      node.options[#node.options + 1] = { label = opt.label, next = build(sp, resolved, opt.target) }
    end
    return node
  end
  for _, sp in pairs(speakers) do
    local resolved = {}
    for name in pairs(sp.nodes) do build(sp, resolved, name) end
    sp.tree = {}
    for i = 1, #sp.entries do
      local entry = sp.entries[i]
      local node = { text = entry.text or sp.say or '', options = {} }
      for j = 1, #entry.options do
        local opt = entry.options[j]
        node.options[#node.options + 1] = { label = opt.label, next = build(sp, resolved, opt.target) }
      end
      if #node.options == 0 then node.options[1] = { label = 'Farewell' } end
      sp.tree[#sp.tree + 1] = { spec = entry, node = node }
    end
  end
end

local function load()
  if fs == nil or fs.read == nil then return end
  for i = 1, #kRoots do
    local text = fs.read(kRoots[i])
    if type(text) == 'string' and #text > 0 then
      parse(text)
      return
    end
  end
end

load()

local function hour_match(spec, hour)
  if spec.hours == nil or #spec.hours == 0 then return true end
  if hour == nil then return true end
  for i = 1, #spec.hours do
    if spec.hours[i] == hour then return true end
  end
  return false
end

local function theme_match(spec, ctx)
  if spec.themes == nil or #spec.themes == 0 then return true end
  local theme = (ctx ~= nil) and ctx.theme or nil
  if theme == nil then return true end
  for i = 1, #spec.themes do
    if spec.themes[i] == theme then return true end
  end
  return false
end

local function place_match(spec, ctx)
  if spec.place == nil or spec.place == '' then return true end
  if ctx == nil or ctx.areas == nil then return true end
  local map = ctx.areas.places
  if map == nil then return false end
  return map[spec.place] ~= nil
end

local function matches(spec, hour, ctx)
  return hour_match(spec, hour) and theme_match(spec, ctx) and place_match(spec, ctx)
end

function M.title(kind)
  local sp = speakers[alias(kind)]
  return (sp ~= nil) and sp.title or nil
end

function M.say(kind)
  local sp = speakers[alias(kind)]
  return (sp ~= nil) and sp.say or nil
end

function M.talks_at(kind, hour, ctx)
  local sp = speakers[alias(kind)]
  if sp == nil or #sp.tree == 0 then return false end
  for i = 1, #sp.tree do
    if matches(sp.tree[i].spec, hour, ctx) then return true end
  end
  return false
end

function M.root(kind, ctx)
  local sp = speakers[alias(kind)]
  if sp == nil then return nil end
  local hour = (ctx ~= nil) and ctx.hour or nil
  if #sp.tree > 0 then
    if ctx == nil then return sp.tree[1].node end
    for i = 1, #sp.tree do
      if matches(sp.tree[i].spec, hour, ctx) then return sp.tree[i].node end
    end
  end
  if sp.say ~= nil and sp.say ~= '' then
    return { text = sp.say, options = { { label = 'Farewell' } } }
  end
  return nil
end

function M.places_for(theme)
  local out = {}
  for i = 1, #places do
    local place = places[i]
    local ok = (place.themes == nil or #place.themes == 0)
    if not ok then
      for j = 1, #place.themes do
        if place.themes[j] == theme then ok = true; break end
      end
    end
    if ok then out[#out + 1] = place end
  end
  return out
end

local function name_matches(name, tokens_list)
  if name == nil or tokens_list == nil then return false end
  for i = 1, #tokens_list do
    if name:find(tokens_list[i], 1, true) then return true end
  end
  return false
end

local function is_free(E, r, c, used)
  if E.inside ~= nil and not E.inside(r, c) then return false end
  local idx = E.index_of(r, c)
  if idx == nil or used[idx] then return false end
  if E.free_cell ~= nil then
    if E.free_cell(r, c) == nil then return false end
  elseif E.floor_at[idx] == nil or E.blocked[idx] or E.protected_cells[idx] or
         (E.cell_obj ~= nil and E.cell_obj[idx] ~= nil) then
    return false
  end
  if E.portal_at ~= nil and E.portal_at[idx] ~= nil then return false end
  return true
end

local function nearest_free(E, at_r, at_c, used, box)
  local r0, r1 = E.room.y, E.room.y + E.room.h - 1
  local c0, c1 = E.room.x, E.room.x + E.room.w - 1
  if box ~= nil then r0, c0, r1, c1 = box[1], box[2], box[3], box[4] end
  local best, distance = nil, nil
  for r = r0, r1 do
    for c = c0, c1 do
      if is_free(E, r, c, used) then
        local d = math.abs(r - at_r) + math.abs(c - at_c)
        if distance == nil or d < distance then best, distance = { r = r, c = c }, d end
      end
    end
  end
  return best
end

local function landmarks(E, spec)
  local props, floors = {}, {}
  if spec.find == nil or #spec.find == 0 then return props end
  local r0, r1 = E.room.y, E.room.y + E.room.h - 1
  local c0, c1 = E.room.x, E.room.x + E.room.w - 1
  for r = r0, r1 do
    for c = c0, c1 do
      local idx = E.index_of(r, c)
      if E.floor_at[idx] ~= nil then
        local obj = E.cell_obj and E.cell_obj[idx] or nil
        local prop = E.cell_wallprop and E.cell_wallprop[idx] or nil
        local wall = (E.cell_wall_ne and E.cell_wall_ne[idx]) or (E.cell_wall_nw and E.cell_wall_nw[idx])
        if name_matches(obj, spec.find) or name_matches(prop, spec.find) or name_matches(wall, spec.find) then
          props[#props + 1] = { r = r, c = c }
        elseif name_matches(E.floor_at[idx], spec.find) then
          floors[#floors + 1] = { r = r, c = c }
        end
      end
    end
  end
  for i = 1, #floors do props[#props + 1] = floors[i] end
  return props
end

function M.place_room(E)
  if E == nil or E.room == nil or E.areas == nil then return end
  local theme = E.room.role
  local defs = M.places_for(theme)
  if #defs == 0 then return end
  local map = E.areas.places
  if map == nil then map = {}; E.areas.places = map end
  local order = E.areas.place_order
  if order == nil then order = {}; E.areas.place_order = order end
  local used = {}
  local cr, cc = E.room.cx or (E.room.y + math.floor(E.room.h / 2)), E.room.cy or (E.room.x + math.floor(E.room.w / 2))
  for i = 1, #defs do
    local spec = defs[i]
    local best = nil
    local found = landmarks(E, spec)
    for j = 1, #found do
      best = nearest_free(E, found[j].r, found[j].c, used)
      if best ~= nil then break end
    end
    if best == nil and spec.area ~= nil and E.areas[spec.area] ~= nil then
      local box = E.areas[spec.area]
      if type(box) == 'table' and box[1] ~= nil then
        best = nearest_free(E, math.floor((box[1] + box[3]) / 2), math.floor((box[2] + box[4]) / 2), used, box)
      end
    end
    if best == nil then best = nearest_free(E, cr, cc, used) end
    if best ~= nil then
      map[spec.id] = { r = best.r, c = best.c }
      order[#order + 1] = spec.id
      used[E.index_of(best.r, best.c)] = true
    end
  end
end

return M
