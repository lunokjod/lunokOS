-- **The gaol of the run** (30/12/2026, the owner: *«Que els presoners es puguin alliberar i marxin corrents per
-- fugir de la sala a la porta mes propera. Cada presoner alliberat es trobarà als jardins del castell»*): the knight
-- frees a prisoner in the conversation and the man runs for the nearest door of the room —the flight is the one of
-- `script.step`, which takes a fugitive to the door of his room and out of it—. He is gone for good, and the day the
-- knight walks into the castle garden he finds him there, with the name he was given the hour he was freed.

local kNames = require('names')
local kMinimap = require('minimap')

local M = {}

local state = { freed = {} }

function M.new_run()
  state.freed = {}
end

-- **The freed of the run**, in the order they were set free.
function M.freed()
  return state.freed
end

function M.count()
  return #state.freed
end

local function hash(a, b)
  local h = ((tonumber(a) or 0) % 2147483647) * 17 + 7
  h = (h + (tonumber(b) or 0) * 131) % 2147483647
  return (h * 1103515245 + 12345) % 2147483647
end

-- **The name of the place he was chained in**, in the words of the game: the theme of the room the knight freed him
-- in, so the man set free speaks of the cellar or of the deep catacombs and not of a table of themes.
local kWhere = {
  prison = 'the cells', cellblock = 'the cells', catacombs = 'the catacombs',
  deep_catacomb = 'the deep catacombs', crypt_hall = 'the crypt', torture = 'the torture room',
}

function M.where_of(ctx)
  local theme = ctx ~= nil and ctx.theme or nil
  if theme == nil then return 'the cells' end
  if kWhere[theme] ~= nil then return kWhere[theme] end
  return 'the ' .. tostring(theme):gsub('_', ' ')
end

-- **What the man set free tells of it** (30/12/2026, the owner: *«que no tingui rutines ok, però si que vull que
-- expliqui el que li ha passat»*): three lines of conversation in the garden — where the chains were, the hour the
-- knight broke them, and the run to the door — chosen by his name so two freed men do not tell it the same way.
local kFirst = {
  'They shut me in {where} and turned the key.',
  'I had the chains on, down in {where}.',
  'In {where} I counted the bread and the hours.',
  '{where} had a bench, a barred door and chains.',
}
local kSecond = {
  'At {hour} the knight came and broke the chains.',
  '{hour}: the chains fell and the knight said run.',
  'The knight broke them at {hour} and pointed out.',
}
local kSecondNoHour = {
  'The knight came down and broke the chains.',
  'The chains fell and the knight said run.',
  'The knight broke them and pointed out.',
}
local kThird = {
  'I ran for the nearest door and did not stop.',
  'I came out by the door and walked here.',
  'In the garden I pull weeds and no one bars the door.',
}

local function fill(line, where, hour)
  return (tostring(line):gsub('{where}', where):gsub('{hour}', hour or ''))
end

-- **The story of one freed man**: the first node of the three, or `nil` for a man the gaol does not know.
function M.story(obj)
  if obj == nil or obj.name == nil then return nil end
  local one = nil
  for i = 1, #state.freed do
    if state.freed[i].name == obj.name then one = state.freed[i] end
  end
  if one == nil then return nil end
  local salt = hash(#tostring(one.name), (string.byte(tostring(one.name), 1) or 0) * 7)
  local where = one.where or 'the cells'
  local hour = (one.hour ~= nil) and kMinimap.hours[one.hour] or nil
  local second = (hour ~= nil) and kSecond or kSecondNoHour
  local third = {
    text = fill(kThird[(salt % #kThird) + 1], where, hour),
    options = { { label = 'Farewell' } },
  }
  local two = {
    text = fill(second[(hash(salt, 11) % #second) + 1], where, hour),
    options = { { label = 'And now?', next = third } },
  }
  return {
    text = fill(kFirst[(hash(salt, 5) % #kFirst) + 1], where, hour),
    options = { { label = 'And then?', next = two } },
  }
end

-- **The offer of the conversation**: a prisoner of the cells that is still in his chains, and for a man already set
-- free the story of what happened to him. The reply says what the knight has just done, and `gaol_free` is the mark
-- `script.social.tick` calls `M.free` on.
function M.option(kind, ctx, obj)
  if kind ~= 'prisoner' or obj == nil then return nil end
  if obj.freed == true then
    local story = M.story(obj)
    if story == nil then return nil end
    return { label = 'What happened to you?', gaol_story = true, next = story }
  end
  return {
    label = 'Break his chains',
    gaol_free = true,
    next = {
      text = 'The chains fall. He looks at the door, and he is gone across the room.',
      options = { { label = 'Farewell' } },
    },
  }
end

-- **The freeing**: the man is given a name of his own —the prisoners of the cells carry none—, the flight of a
-- fugitive takes him to the nearest door, and the book of the run keeps who was set free.
function M.free(obj, ctx)
  if obj == nil or obj.freed == true then return false, 'He is already free.' end
  local room = obj.room_ref or 0
  local salt = hash(room, (obj.r or 0) * 31 + (obj.c or 0))
  local name = obj.name
  if name == nil or name == '' then
    -- **No other prisoner of the room nor freed man keeps the same name**: the gaol finds them by name (`mark`,
    -- `story`), so a name already taken would hide the wrong man of the cells (30/12/2026).
    local taken, surnames = {}, {}
    local enemies = (ctx ~= nil and ctx.enemies) or nil
    for i = 1, #(enemies or {}) do
      local e = enemies[i]
      if e ~= obj and e.name ~= nil and e.name ~= '' then taken[e.name] = true end
      if e ~= obj and e.surname ~= nil and e.surname ~= '' then surnames[e.surname] = true end
    end
    for i = 1, #state.freed do
      taken[state.freed[i].name] = true
      if state.freed[i].surname ~= nil then surnames[state.freed[i].surname] = true end
    end
    name = kNames.for_npc(salt, 'prisoner', taken)
    obj.name = name
    obj.surname = kNames.surname(salt, surnames)
  end
  obj.freed = true
  obj.fleeing = true
  obj.flee_player = nil
  obj.flee_from = nil
  obj.want_talk, obj.bubble_text, obj.mission_offer = false, nil, false
  local known = false
  for i = 1, #state.freed do
    if state.freed[i].name == obj.name then known = true end
  end
  if not known then
    state.freed[#state.freed + 1] = { name = obj.name, surname = obj.surname,
      hour = ctx ~= nil and ctx.hour or nil, where = M.where_of(ctx) }
  end
  return true, string.format('%s is free: he runs for the door of the room.', obj.name)
end

-- **The mark of the freed in a room read again**: the record of the room keeps his name and that he is not seen, so
-- the man of the cells whose name is in the book of the freed stays out of his cell for good.
function M.mark(E)
  local enemies = (E ~= nil and E.combat ~= nil) and E.combat.enemies or nil
  if enemies == nil or #state.freed == 0 then return 0 end
  local seen, out = {}, 0
  for i = 1, #state.freed do seen[state.freed[i].name] = true end
  for i = 1, #enemies do
    local e = enemies[i]
    if e.variant == 'npc_prisoner' and e.name ~= nil and seen[e.name] and e.freed ~= true then
      e.freed = true
      e.visible = false
      e.gone_hour = 0
      out = out + 1
    end
  end
  return out
end

function M.save_line()
  local rows = {}
  for i = 1, #state.freed do
    local one = state.freed[i]
    rows[i] = tostring(one.name or '') .. '|' .. tostring(one.surname or '') .. '|' ..
              tostring(one.hour or '') .. '|' .. tostring(one.where or '')
  end
  return 'freed=' .. table.concat(rows, ';')
end

function M.load_save(v)
  state.freed = {}
  if v == nil then return end
  for row in tostring(v.freed or ''):gmatch('[^;]+') do
    local name, surname, hour, where = row:match('^([^|]*)|([^|]*)|?([^|]*)|?(.*)$')
    if name ~= nil and name ~= '' then
      state.freed[#state.freed + 1] = {
        name = name, surname = (surname ~= nil and surname ~= '') and surname or nil,
        hour = (hour ~= nil and hour ~= '') and tonumber(hour) or nil,
        where = (where ~= nil and where ~= '') and where or nil,
      }
    end
  end
end

return M
