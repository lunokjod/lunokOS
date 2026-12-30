-- The NPC dialogues, their talk hours and the story locations of the rooms, read from res/dialogues.txt.

local M = {}

-- **The news is asked of any person** (`news.lua`): the answers are built when the person is spoken to, from the
-- day, the hour and the task in hand, so the option is placed here and not written out in the text file.
local news_ok, kNews = pcall(require, 'news')
if not news_ok then kNews = nil end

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
  return { kind = 'speaker', id = id, entries = {}, nodes = {}, tree = {}, says = {} }
end

local function merge_speaker(into, from)
  for i = 1, #from.entries do into.entries[#into.entries + 1] = from.entries[i] end
  for name, node in pairs(from.nodes) do into.nodes[name] = node end
  if into.title == nil then into.title = from.title end
  if into.say == nil then into.say = from.say end
  for i = 1, #(from.says or {}) do into.says[#into.says + 1] = from.says[i] end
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
                              hours = nil, themes = nil, place = nil, text = nil, texts = {}, options = {} }
      elseif key == 'node' and block ~= nil and block.kind == 'speaker' then
        stack[#stack + 1] = { kind = 'node', id = (rest:match('^(%S+)') or ''), text = nil, texts = {},
                              options = {} }
      elseif key == 'end' then
        close_block()
      elseif block ~= nil and block.kind == 'place' then
        if key == 'label' then block.label = rest
        elseif key == 'themes' then block.themes = tokens(rest)
        elseif key == 'find' then block.find = tokens(rest)
        elseif key == 'area' then block.area = rest:match('^(%S+)') end
      elseif block ~= nil and block.kind == 'speaker' then
        if key == 'title' then block.title = rest
        elseif key == 'say' then
          -- **A speaker may have many `say` lines**: they are the ways he has of saying who he is, and the person
          -- picks one by his own number (`M.voice`). The first is what he says when nobody asks for one.
          block.says[#block.says + 1] = rest
          block.say = block.say or rest
        end
      elseif block ~= nil and (block.kind == 'entry' or block.kind == 'node') then
        if key == 'hours' then
          block.hours = {}
          for word in rest:gmatch('%d+') do block.hours[#block.hours + 1] = tonumber(word) end
        elseif key == 'theme' or key == 'themes' then
          block.themes = tokens(rest)
        elseif key == 'place' then
          block.place = rest:match('^(%S+)')
        elseif key == 'text' then
          -- **And many `text` lines of a block are his ways of saying the same thing** (26/12/2026, the owner: *«the
          -- phrases of the NPCs are very repetitive, everybody speaks the same way»*): the first is the text of the
          -- entry when no number is asked for, and the person's own number chooses among them all.
          block.texts[#block.texts + 1] = rest
          block.text = block.text or rest
        elseif key == 'option' then
          local opt = parse_option(rest)
          if opt ~= nil then block.options[#block.options + 1] = opt end
        end
      end
    end
  end
  while #stack > 0 do close_block() end
  local build
  local function option_of(sp, resolved, opt)
    if opt.target == 'news' then return { label = opt.label, news = true } end
    return { label = opt.label, next = build(sp, resolved, opt.target) }
  end
  build = function(sp, resolved, name)
    if name == nil or name == '' or name == 'end' then return nil end
    if resolved[name] ~= nil then return resolved[name] end
    local raw = sp.nodes[name]
    if raw == nil then return nil end
    local node = { text = raw.text or '', texts = raw.texts, options = {} }
    resolved[name] = node
    for i = 1, #raw.options do
      node.options[#node.options + 1] = option_of(sp, resolved, raw.options[i])
    end
    return node
  end
  for _, sp in pairs(speakers) do
    local resolved = {}
    for name in pairs(sp.nodes) do build(sp, resolved, name) end
    sp.tree = {}
    for i = 1, #sp.entries do
      local entry = sp.entries[i]
      local node = { text = entry.text or sp.say or '', texts = entry.texts, options = {} }
      for j = 1, #entry.options do
        node.options[#node.options + 1] = option_of(sp, resolved, entry.options[j])
      end
      if #node.options == 0 then node.options[1] = { label = 'Farewell' } end
      -- **The table of the file is let go once the tree is built** (30/12/2026): the words are the ones of the
      -- built nodes and the options of the entry are no longer read, so keeping both copies of every entry and
      -- every node spent a third of the arena on the Paper for nothing (`mem lua`, 2 MB on the 4 MB of that board).
      entry.options, entry.text, entry.texts = nil, nil, nil
      sp.tree[#sp.tree + 1] = { spec = entry, node = node }
    end
    sp.entries, sp.nodes = nil, nil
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

-- **The number of a person**, drawn from his name and his seat: the same person says the same words every time he is
-- spoken to, and two people of the same trade do not say the same thing. It is not the dice of the machine.
function M.voice(name, uid)
  local text = tostring(name or '') .. '|' .. tostring(uid or '')
  local h = 7
  for i = 1, #text do h = (h * 131 + text:byte(i)) % 2147483647 end
  return h
end

local function one_of(list, pick)
  if list == nil or #list == 0 then return nil end
  local n = tonumber(pick) or 1
  if n < 1 then n = 1 end
  return list[((n - 1) % #list) + 1]
end

function M.say(kind, pick)
  local sp = speakers[alias(kind)]
  if sp == nil then return nil end
  return one_of(sp.says, pick) or sp.say or nil
end

function M.talks_at(kind, hour, ctx)
  local sp = speakers[alias(kind)]
  if sp == nil or #sp.tree == 0 then return false end
  for i = 1, #sp.tree do
    if matches(sp.tree[i].spec, hour, ctx) then return true end
  end
  return false
end

-- **The option of the news**, with its branch built now: nil when the app carries no `news.lua`, so a dialogue
-- still opens without an answer it cannot give.
function M.news_option(kind, ctx, pick)
  if kNews == nil or kNews.node == nil then return nil end
  local node = kNews.node(kind, ctx, pick)
  if node == nil then return nil end
  return { label = kNews.label or 'Ask the news', next = node }
end

-- **Every conversation may be asked the news**: the option is put before the farewell, or where the text file
-- marks it with `-> news`, and its branch is built for the person and the hour being spoken to.
local function with_news(kind, ctx, pick, node)
  if node == nil then return nil end
  local out, farewell, placed = {}, nil, false
  local opts = node.options or {}
  for i = 1, #opts do
    local opt = opts[i]
    if opt.news then
      local live = M.news_option(kind, ctx, pick)
      if live ~= nil then
        out[#out + 1], placed = live, true
      end
    elseif opt.next == nil and i == #opts then
      farewell = opt
    else
      out[#out + 1] = opt
    end
  end
  if not placed then
    local live = M.news_option(kind, ctx, pick)
    if live ~= nil then out[#out + 1] = live end
  end
  if farewell ~= nil then out[#out + 1] = farewell end
  return { text = node.text, options = out }
end

function M.root(kind, ctx, pick)
  local sp = speakers[alias(kind)]
  if sp == nil then return nil end
  local hour = (ctx ~= nil) and ctx.hour or nil
  local function said(node)
    if node == nil then return nil end
    return with_news(kind, ctx, pick,
                     { text = one_of(node.texts, pick) or node.text, options = node.options })
  end
  if #sp.tree > 0 then
    if ctx == nil then return said(sp.tree[1].node) end
    for i = 1, #sp.tree do
      if matches(sp.tree[i].spec, hour, ctx) then return said(sp.tree[i].node) end
    end
  end
  local line = one_of(sp.says, pick) or sp.say
  if line ~= nil and line ~= '' then
    local options = {}
    local news = M.news_option(kind, ctx, pick)
    if news ~= nil then options[#options + 1] = news end
    options[#options + 1] = { label = 'Farewell' }
    return { text = line, options = options }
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

-- **The many ways of saying who one is** (26/12/2026, the owner: *«more phrases, especially of presentation, which
-- seems to be only one ... I want unique conversations and many patterns so as not to fall into repetition»*): the
-- first time the knight speaks with a named person he hears the name, and there is not one sentence for that. The
-- number of the person (`M.voice`) chooses the pattern, so he always introduces himself the same way.
local kPresent = {
  'I am {name}, the {kind}.',
  'They call me {name}. I am the {kind} here.',
  '{name} is my name, and I am the {kind} of this house.',
  'Well met, sir knight. {name}, the {kind}.',
  'You have found {name}, the {kind} of this place.',
  '{name} they call me. A {kind}, as you see.',
  'My name is {name}. I keep to the work of a {kind} here.',
  'God keep you. I am {name}, the {kind}.',
  '{name}, the {kind}, at your service.',
  'I am known as {name}, the {kind} of this hall.',
  'Peace on you. {name} is my name, the {kind} of these parts.',
  'And who are you? {name}, the {kind} — that is my answer.',
}

-- **And the ways of a plain good day**: a person with no line of the hour still greets the knight.
local kHello = {
  'A good day to you, sir knight.',
  'Peace be on you, traveller.',
  'God keep you on the road.',
  'Well met, sir knight.',
  'Good morrow to you.',
  'You are welcome here, if you come in peace.',
  'The hour is quiet, sir knight.',
  'Come nearer, and no ill will.',
  'A traveller, is it? Rest a moment.',
  'The bells keep us all, friend.',
  'God give you a good hour.',
  'Say your errand and go gently.',
}

local function a_pattern(list, name, kind, pick)
  local line = one_of(list, pick)
  if line == nil then return nil end
  local out = line
  if name ~= nil then out = out:gsub('{name}', function() return tostring(name) end) end
  if kind ~= nil then out = out:gsub('{kind}', function() return tostring(kind) end) end
  return out
end

-- **The presentation of a person**, said once when the name is learned.
function M.present(name, kind, pick)
  return a_pattern(kPresent, name, kind, pick)
end

-- **A good day**, for a person with nothing of the hour to say.
function M.hello(pick)
  return a_pattern(kHello, nil, nil, pick) or kHello[1]
end

return M
